#include "linux_shell.hpp"

#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <signal.h>
#include <stdexcept>
#include <sys/wait.h>
#include <system_error>
#include <unistd.h>
#include <vector>

#ifdef __APPLE__
#include <util.h>
#endif

extern char **environ;

namespace mx {
namespace {

[[noreturn]] void processError(const char *operation) {
  throw std::system_error(errno, std::generic_category(), operation);
}

struct Child {
  pid_t pid = -1;
  int output = -1;
  bool pty = false;

  void stop() const {
    if (pty) {
      const pid_t foreground = tcgetpgrp(output);
      if (foreground > 0 && foreground != pid)
        kill(-foreground, SIGKILL);
    }
    if (pid > 0) {
      kill(-pid, SIGKILL);
      // The child may still be setting up its process group.
      kill(pid, SIGKILL);
    }
  }

  ~Child() {
    if (pid > 0) {
      stop();
      while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {}
    }
    if (output >= 0)
      close(output);
  }
};

winsize terminalSize(std::pair<int, int> dimensions) {
  winsize size{};
  size.ws_col = static_cast<unsigned short>(dimensions.first);
  size.ws_row = static_cast<unsigned short>(dimensions.second);
  return size;
}

int openShellPty(int &master, winsize &size) {
#ifdef __APPLE__
  int slave = -1;
  if (openpty(&master, &slave, nullptr, nullptr, &size) < 0)
    processError("Create shell pseudoterminal");
  if (fcntl(master, F_SETFD, FD_CLOEXEC) < 0 ||
      fcntl(slave, F_SETFD, FD_CLOEXEC) < 0) {
    const int error = errno;
    close(slave);
    errno = error;
    processError("Configure shell pseudoterminal");
  }
#else
  master = posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC);
  if (master < 0)
    processError("Create shell pseudoterminal");
  if (grantpt(master) < 0 || unlockpt(master) < 0 || ioctl(master, TIOCSWINSZ, &size) < 0)
    processError("Configure shell pseudoterminal");
  char name[128];
  const int error = ptsname_r(master, name, sizeof(name));
  if (error)
    throw std::system_error(error, std::generic_category(), "Find shell pseudoterminal");
  const int slave = open(name, O_RDWR | O_NOCTTY | O_CLOEXEC);
  if (slave < 0)
    processError("Open shell pseudoterminal");
#endif
  return slave;
}

int createCloexecPipe(int (&fds)[2]) {
#if defined(__linux__)
  return pipe2(fds, O_CLOEXEC);
#else
  if (pipe(fds) < 0)
    return -1;
  if (fcntl(fds[0], F_SETFD, FD_CLOEXEC) < 0 ||
      fcntl(fds[1], F_SETFD, FD_CLOEXEC) < 0) {
    const int error = errno;
    close(fds[0]);
    close(fds[1]);
    errno = error;
    return -1;
  }
  return 0;
#endif
}

bool redirect(int source, int target) {
  // dup2 leaves FD_CLOEXEC alone when source and target are the same.
  return source == target ? fcntl(target, F_SETFD, 0) == 0 : dup2(source, target) >= 0;
}

bool standaloneCd(std::string_view command) {
  const auto start = command.find_first_not_of(" \t");
  if (start == std::string_view::npos)
    return false;
  command.remove_prefix(start);
  if (command != "cd" && !command.starts_with("cd ") && !command.starts_with("cd\t"))
    return false;

  char quote = 0;
  for (size_t i = 2; i < command.size(); ++i) {
    const char c = command[i];
    if (c == '\\' && quote != '\'') {
      if (++i == command.size() || command[i] == '\n')
        return false;
    } else if (quote && c == quote) {
      quote = 0;
    } else if (!quote && (c == '\'' || c == '"')) {
      quote = c;
    } else if (quote != '\'' && (c == '$' || c == '`')) {
      return false;
    } else if (!quote && std::string_view(";&|<>()\r\n#").find(c) != std::string_view::npos) {
      return false;
    }
  }
  return quote == 0;
}

int runProcess(const std::string &command, const std::filesystem::path &directory,
               const std::atomic<bool> &interrupted,
               const std::function<void(std::string_view)> &output,
               LinuxShellMode mode, ShellTerminal *terminal) {
  const bool interactive = mode == LinuxShellMode::interactive;
  if (interactive && !terminal)
    throw std::invalid_argument("Interactive Bash needs a terminal");
  Child child;
  child.pty = mode != LinuxShellMode::capture;
  std::vector<std::string> environment;
  for (char **entry = environ; *entry; ++entry) {
    const std::string_view value(*entry);
    if (!value.starts_with("TERM=") && !value.starts_with("COLORTERM=") &&
        !value.starts_with("COLUMNS=") && !value.starts_with("LINES="))
      environment.emplace_back(value);
  }
  environment.emplace_back(child.pty ? "TERM=xterm-256color" : "TERM=dumb");
  if (child.pty)
    environment.emplace_back("COLORTERM=truecolor");
  std::vector<const char *> env;
  for (const auto &entry : environment)
    env.push_back(entry.c_str());
  env.push_back(nullptr);

  const char *args[] = {"bash", "--noprofile", "--norc", "-c", command.c_str(), nullptr};
  // Pass the script as an argument so Bash does not interpret PowerShell syntax.
  const char *psArgs[] = {"bash", "--noprofile", "--norc", "-c",
      "exec pwsh -NoLogo -NoProfile -NonInteractive -Command \"$1\"", "pwsh", command.c_str(), nullptr};
  const auto argv = mode == LinuxShellMode::powershell ? psArgs : args;
  const char *cwd = directory.c_str();

  auto dimensions = terminal ? terminal->size() : std::pair{80, 24};
  auto size = terminalSize(dimensions);
  int childFd;
  if (child.pty) {
    childFd = openShellPty(child.output, size);
  } else {
    int pipeFd[2];
    if (createCloexecPipe(pipeFd) < 0)
      processError("Create shell output pipe");
    child.output = pipeFd[0];
    childFd = pipeFd[1];
  }
  child.pid = fork();

  if (child.pid == 0) {
    close(child.output);
    if (child.pty) {
      if (setsid() < 0 || ioctl(childFd, TIOCSCTTY, 0) < 0)
        _exit(126);
    } else if (setpgid(0, 0) < 0) {
      _exit(126);
    }
    if (!redirect(childFd, STDOUT_FILENO) || !redirect(childFd, STDERR_FILENO))
      _exit(126);
    if (interactive) {
      if (!redirect(childFd, STDIN_FILENO))
        _exit(126);
    } else {
      const int nullInput = open("/dev/null", O_RDONLY | O_CLOEXEC);
      if (nullInput < 0 || !redirect(nullInput, STDIN_FILENO))
        _exit(126);
      if (nullInput > STDERR_FILENO)
        close(nullInput);
    }
    if (childFd > STDERR_FILENO)
      close(childFd);
    if (chdir(cwd) < 0) {
      constexpr char error[] = "Could not open the shell working directory.\n";
      (void)write(STDERR_FILENO, error, sizeof(error) - 1);
      _exit(126);
    }
    execve("/bin/bash", const_cast<char *const *>(argv), const_cast<char *const *>(env.data()));
    _exit(127);
  }

  const int forkError = errno;
  close(childFd);
  if (child.pid < 0) {
    errno = forkError;
    processError("Start Bash");
  }
  if (fcntl(child.output, F_SETFL, O_NONBLOCK) < 0)
    processError("Configure shell output");

  std::string input;
  bool ended = false;
  int status = 0;
  for (;;) {
    if (interrupted)
      return 130;
    if (interactive) {
      input += terminal->takeInput();
      const auto latest = terminal->size();
      if (latest != dimensions) {
        dimensions = latest;
        size = terminalSize(dimensions);
        ioctl(child.output, TIOCSWINSZ, &size);
      }
      if (!input.empty()) {
        const auto count = write(child.output, input.data(), input.size());
        if (count > 0)
          input.erase(0, static_cast<size_t>(count));
      }
    }

    // Limit each read burst so a busy command can still be interrupted.
    char buffer[4096];
    for (int reads = 0; reads < 32; ++reads) {
      const auto count = read(child.output, buffer, sizeof(buffer));
      if (count <= 0)
        break;
      output(std::string_view(buffer, static_cast<size_t>(count)));
    }

    if (ended)
      break;
    const auto waited = waitpid(child.pid, &status, WNOHANG);
    if (waited < 0 && errno != EINTR)
      processError("Wait for shell command");
    if (waited == child.pid) {
      child.pid = -1;
      ended = true;
      continue;
    }
    pollfd ready{child.output, POLLIN, 0};
    if (poll(&ready, 1, 20) > 0 && (ready.revents & POLLHUP))
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

} // namespace

bool isLinuxTerminalEditor(std::string_view command) {
  const auto name = command.substr(0, command.find_first_of(" \t"));
  return name == "vim" || name == "vi" || name == "nvim" || name == "nano" || name == "edit";
}

int runLinuxShell(const std::string &command, std::filesystem::path &directory,
                  const std::atomic<bool> &interrupted,
                  const std::function<void(std::string_view)> &output,
                  LinuxShellMode mode, ShellTerminal *terminal) {
  if (mode == LinuxShellMode::capture && standaloneCd(command)) {
    std::string result;
    const int status = runProcess("unset CDPATH\n{ " + command + " >/dev/null; } && printf '%s\\0' \"$PWD\"",
        directory, interrupted, [&](std::string_view bytes) { result.append(bytes); }, mode, nullptr);
    if (status == 0 && !result.empty() && result.back() == '\0') {
      result.pop_back();
      directory = std::filesystem::path(result);
    } else if (!result.empty()) {
      output(result);
    }
    return status;
  }
  return runProcess(command, directory, interrupted, output, mode, terminal);
}
}
