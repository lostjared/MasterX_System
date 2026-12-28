#include "windows_shell.hpp"
#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <memory>
#include <system_error>
#include <thread>
#include <vector>
#include <windows.h>
#include <wincrypt.h>

namespace mx {
namespace {
using Handle = std::unique_ptr<void, decltype(&CloseHandle)>;

[[noreturn]] void shellError(const char *operation) {
  throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
                          operation);
}

struct DeleteAttributeList {
  void operator()(LPPROC_THREAD_ATTRIBUTE_LIST list) const {
    DeleteProcThreadAttributeList(list);
  }
};

class ProcessAttributes {
public:
  explicit ProcessAttributes(DWORD count = 1) {
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, count, 0, &size);
    storage.resize(size);
    auto value = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(value, count, 0, &size))
      shellError("Initialize command attributes");
    list.reset(value);
  }

  LPPROC_THREAD_ATTRIBUTE_LIST get() const { return list.get(); }

private:
  std::vector<std::byte> storage;
  std::unique_ptr<std::remove_pointer_t<LPPROC_THREAD_ATTRIBUTE_LIST>,
                  DeleteAttributeList> list;
};

Handle createCommandJob() {
  Handle job(CreateJobObjectW(nullptr, nullptr), CloseHandle);
  if (!job)
    shellError("Create command job");
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  if (!SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation,
                               &limits, sizeof(limits)))
    shellError("Configure command job");
  return job;
}

std::filesystem::path systemExecutable(const wchar_t *name) {
  wchar_t systemDirectory[MAX_PATH];
  const UINT length = GetSystemDirectoryW(systemDirectory, MAX_PATH);
  if (length == 0 || length >= MAX_PATH)
    shellError("Locate Windows system directory");
  return std::filesystem::path(systemDirectory) / name;
}

std::wstring cmdCommandLine(const std::wstring &command, bool unicodeOutput = false) {
  const auto prefix = unicodeOutput ? L"cmd.exe /d /s /u /c \"" : L"cmd.exe /d /s /c \"";
  return prefix + command + L"\"";
}

Handle startCommand(const std::filesystem::path &executable, std::wstring commandLine,
                    const std::filesystem::path &directory, STARTUPINFOEXW &startup,
                    bool inheritHandles, DWORD flags, HANDLE job, wchar_t *environment = nullptr) {
  PROCESS_INFORMATION processInfo{};
  startup.StartupInfo.cb = sizeof(startup);
  if (environment)
    flags |= CREATE_UNICODE_ENVIRONMENT;
  if (!CreateProcessW(executable.c_str(), commandLine.data(), nullptr, nullptr,
                      inheritHandles, flags | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT,
                      environment, directory.c_str(), &startup.StartupInfo, &processInfo))
    shellError("Start command");

  Handle process(processInfo.hProcess, CloseHandle);
  Handle thread(processInfo.hThread, CloseHandle);
  if (!AssignProcessToJobObject(job, process.get())) {
    const DWORD error = GetLastError();
    TerminateProcess(process.get(), 1);
    SetLastError(error);
    shellError("Attach command to job");
  }
  if (ResumeThread(thread.get()) == static_cast<DWORD>(-1))
    shellError("Resume command");
  return process;
}

int exitStatus(HANDLE process) {
  DWORD status = 0;
  if (!GetExitCodeProcess(process, &status))
    shellError("Get command exit status");
  return static_cast<int>(status);
}

Handle openNullInput() {
  SECURITY_ATTRIBUTES inheritable{sizeof(inheritable), nullptr, TRUE};
  HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             &inheritable, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (input == INVALID_HANDLE_VALUE)
    shellError("Open command input");
  return Handle(input, CloseHandle);
}

int runCommand(const std::filesystem::path &executable, std::wstring commandLine,
               const std::filesystem::path &directory, const std::atomic<bool> &interrupted,
               const std::function<void(std::string_view)> &output, wchar_t *environment = nullptr) {
  auto job = createCommandJob();

  SECURITY_ATTRIBUTES inheritable{sizeof(inheritable), nullptr, TRUE};
  HANDLE readEnd = nullptr;
  HANDLE writeEnd = nullptr;
  if (!CreatePipe(&readEnd, &writeEnd, &inheritable, 0))
    shellError("Create command output pipe");
  Handle reader(readEnd, CloseHandle);
  Handle writer(writeEnd, CloseHandle);
  if (!SetHandleInformation(reader.get(), HANDLE_FLAG_INHERIT, 0))
    shellError("Configure command output pipe");

  auto input = openNullInput();

  ProcessAttributes attributes;
  HANDLE inherited[] = {writer.get(), input.get()};
  if (!UpdateProcThreadAttribute(attributes.get(), 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                 inherited, sizeof(inherited), nullptr, nullptr))
    shellError("Set command handles");

  STARTUPINFOEXW startup{};
  startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  startup.StartupInfo.hStdInput = input.get();
  startup.StartupInfo.hStdOutput = writer.get();
  startup.StartupInfo.hStdError = writer.get();
  startup.lpAttributeList = attributes.get();
  auto process = startCommand(executable, std::move(commandLine), directory, startup, true,
                              CREATE_NO_WINDOW, job.get(), environment);
  writer.reset();

  char buffer[4096];
  bool exited = false;
  while (!interrupted) {
    DWORD available = 0;
    if (!PeekNamedPipe(reader.get(), nullptr, 0, nullptr, &available, nullptr) &&
        GetLastError() != ERROR_BROKEN_PIPE)
      shellError("Read command output");
    if (available != 0) {
      DWORD read = 0;
      if (!ReadFile(reader.get(), buffer,
                    std::min(available, static_cast<DWORD>(sizeof(buffer))),
                    &read, nullptr))
        shellError("Read command output");
      output(std::string_view(buffer, read));
    } else if (exited)
      return exitStatus(process.get());
    if (!exited) {
      const DWORD wait = WaitForSingleObject(process.get(), available ? 0 : 10);
      if (wait == WAIT_FAILED)
        shellError("Wait for command");
      exited = wait == WAIT_OBJECT_0;
      if (exited)
        job.reset();
    }
  }
  return 130;
}

std::filesystem::path findExecutableOnPath(const wchar_t *name) {
  wchar_t *value = nullptr;
  size_t size = 0;
  if (_wdupenv_s(&value, &size, L"PATH") == 0) {
    const std::unique_ptr<wchar_t, decltype(&std::free)> path(value, std::free);
    if (size > 1) {
      const DWORD capacity = SearchPathW(path.get(), name, nullptr, 0, nullptr, nullptr);
      if (capacity) {
        std::wstring executable(capacity, L'\0');
        const DWORD length = SearchPathW(path.get(), name, nullptr, capacity,
                                          executable.data(), nullptr);
        if (length && length < capacity) {
          executable.resize(length);
          return executable;
        }
      }
    }
  }
  return {};
}

std::filesystem::path powerShellExecutable() {
  if (auto executable = findExecutableOnPath(L"pwsh.exe"); !executable.empty())
    return executable;
  return systemExecutable(L"WindowsPowerShell\\v1.0\\powershell.exe");
}

std::wstring encodePowerShellCommand(std::wstring_view script) {
  // -EncodedCommand passes the UTF-16LE script without re-parsing its quotes.
  const auto *bytes = reinterpret_cast<const BYTE *>(script.data());
  const auto size = static_cast<DWORD>(script.size() * sizeof(wchar_t));
  constexpr DWORD flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
  DWORD length = 0;
  if (!CryptBinaryToStringW(bytes, size, flags, nullptr, &length))
    shellError("Size PowerShell command");
  std::wstring encoded(length, L'\0');
  if (!CryptBinaryToStringW(bytes, size, flags, encoded.data(), &length))
    shellError("Encode PowerShell command");
  encoded.resize(length);
  return encoded;
}

std::wstring quoteWindowsArgument(std::wstring_view argument) {
  std::wstring quoted = L"\"";
  size_t backslashes = 0;
  for (wchar_t c : argument) {
    if (c == L'\\') {
      ++backslashes;
      continue;
    }
    quoted.append(c == L'"' ? backslashes * 2 + 1 : backslashes, L'\\');
    quoted += c;
    backslashes = 0;
  }
  quoted.append(backslashes * 2, L'\\');
  quoted += L'"';
  return quoted;
}

std::vector<wchar_t> wslEnvironment() {
  using Environment = std::unique_ptr<wchar_t, decltype(&FreeEnvironmentStringsW)>;
  const Environment inherited(GetEnvironmentStringsW(), FreeEnvironmentStringsW);
  if (!inherited)
    shellError("Read command environment");

  // Limit UTF-8 diagnostics to the WSL launcher. Linux output is already UTF-8.
  const std::wstring_view setting = L"WSL_UTF8=1";
  std::vector<wchar_t> environment;
  auto append = [&](std::wstring_view entry) {
    environment.insert(environment.end(), entry.begin(), entry.end());
    environment.push_back(L'\0');
  };
  bool added = false;
  for (const wchar_t *entry = inherited.get(); *entry;) {
    const std::wstring_view value(entry);
    entry += value.size() + 1;
    const int order = _wcsnicmp(value.data(), setting.data(), 9);
    if (!added && order >= 0) {
      append(setting);
      added = true;
    }
    if (order != 0)
      append(value);
  }
  if (!added)
    append(setting);
  environment.push_back(L'\0');
  return environment;
}

std::wstring_view trim(std::wstring_view text) {
  const auto begin = text.find_first_not_of(L" \t");
  if (begin == std::wstring_view::npos)
    return {};
  return text.substr(begin, text.find_last_not_of(L" \t") - begin + 1);
}

std::wstring_view directoryArgument(std::wstring_view command) {
  command = trim(command);
  const auto end = command.find_first_of(L" \t");
  const auto verb = command.substr(0, end);
  if (verb.size() == 2 && _wcsnicmp(verb.data(), L"cd", 2) == 0) {
    command.remove_prefix(2);
  } else if (verb.size() == 5 && _wcsnicmp(verb.data(), L"chdir", 5) == 0) {
    command.remove_prefix(5);
  } else if (command.size() > 2 && _wcsnicmp(command.data(), L"cd", 2) == 0 &&
             (command[2] == L'\\' || command.substr(2) == L"." ||
              command.substr(2) == L"..")) {
    command.remove_prefix(2);
  } else {
    return {};
  }

  command = trim(command);
  if (command.size() > 2 && _wcsnicmp(command.data(), L"/d", 2) == 0 &&
      (command[2] == L' ' || command[2] == L'\t'))
    command = trim(command.substr(2));
  else if (command.size() == 2 && _wcsnicmp(command.data(), L"/d", 2) == 0)
    return {};

  bool quoted = false;
  for (size_t i = 0; i < command.size(); ++i) {
    const wchar_t c = command[i];
    if (c == L'\r' || c == L'\n')
      return {};
    if (c == L'"')
      quoted = !quoted;
    else if (!quoted && c == L'^' && i + 1 < command.size())
      ++i;
    else if (!quoted && (c == L'&' || c == L'|' || c == L'<' || c == L'>'))
      return {};
  }
  return quoted ? std::wstring_view{} : command;
}
} // namespace

void addBundledBinToPath(const std::filesystem::path &executableDirectory) {
  if (executableDirectory.empty())
    return;
  const auto bin = executableDirectory / L"bin";
  std::error_code error;
  if (!std::filesystem::is_directory(bin, error))
    return;

  wchar_t *existingPath = nullptr;
  size_t existingSize = 0;
  if (_wdupenv_s(&existingPath, &existingSize, L"PATH") != 0)
    return;
  const std::unique_ptr<wchar_t, decltype(&std::free)> previousPath(existingPath, std::free);
  auto path = bin.native();
  if (existingSize > 1) {
    path += L';';
    path += previousPath.get();
  }
  _wputenv_s(L"PATH", path.c_str());
}

static void addWingetNanoToPath() {
  wchar_t *localAppData = nullptr;
  size_t size = 0;
  if (_wdupenv_s(&localAppData, &size, L"LOCALAPPDATA") != 0 || !localAppData)
    return;
  const std::unique_ptr<wchar_t, decltype(&std::free)> local(localAppData, std::free);
  const auto packages = std::filesystem::path(local.get()) / L"Microsoft" / L"WinGet" / L"Packages";
  std::error_code error;
  if (!std::filesystem::is_directory(packages, error))
    return;
  for (const auto &entry : std::filesystem::directory_iterator(packages, error)) {
    if (error || !entry.is_directory(error))
      continue;
    auto name = entry.path().filename().wstring();
    std::transform(name.begin(), name.end(), name.begin(), towlower);
    if (name.find(L"nano") == std::wstring::npos)
      continue;
    const auto bin = entry.path() / L"bin";
    if (!std::filesystem::is_directory(bin, error))
      continue;
    wchar_t *existingPath = nullptr;
    size_t existingSize = 0;
    if (_wdupenv_s(&existingPath, &existingSize, L"PATH") != 0)
      return;
    const std::unique_ptr<wchar_t, decltype(&std::free)> previous(existingPath, std::free);
    auto path = bin.native();
    if (existingSize > 1) {
      path += L';';
      path += previous.get();
    }
    _wputenv_s(L"PATH", path.c_str());
    return;
  }
}

bool isWindowsTerminalEditor(std::string_view command) {
  const auto first = command.find_first_not_of(" \t");
  if (first == std::string_view::npos)
    return false;
  command.remove_prefix(first);
  std::string_view arguments;
  if (command.front() == '"') {
    command.remove_prefix(1);
    const auto end = command.find('"');
    if (end == std::string_view::npos)
      return false;
    arguments = command.substr(end + 1);
    command = command.substr(0, end);
  } else {
    const auto end = command.find_first_of(" \t");
    if (end != std::string_view::npos) {
      arguments = command.substr(end);
      command = command.substr(0, end);
    }
  }
  const auto begin = arguments.find_first_not_of(" \t");
  if (begin != std::string_view::npos) {
    arguments.remove_prefix(begin);
    const auto option = arguments.substr(0, arguments.find_first_of(" \t"));
    if (option == "-h" || option == "--help" || option == "--version")
      return false;
  }
  const auto separator = command.find_last_of("/\\");
  if (separator != std::string_view::npos)
    command.remove_prefix(separator + 1);
  for (const auto name : {"vim", "vim.exe", "nano", "nano.exe", "edit", "edit.exe"}) {
    if (command.size() == std::strlen(name) &&
        _strnicmp(command.data(), name, command.size()) == 0)
      return true;
  }
  return false;
}

static int runConsoleCommand(const std::filesystem::path &executable, std::wstring commandLine,
                             const std::filesystem::path &directory, const std::atomic<bool> &interrupted,
                             ShellTerminal &terminal, bool interactive,
                             const std::function<void(std::string_view)> &output) {
  auto job = createCommandJob();
  HANDLE readEnd = nullptr;
  HANDLE writeEnd = nullptr;
  if (!CreatePipe(&readEnd, &writeEnd, nullptr, 0))
    shellError("Create terminal input pipe");
  Handle consoleInput(readEnd, CloseHandle);
  Handle input(writeEnd, CloseHandle);
  if (!CreatePipe(&readEnd, &writeEnd, nullptr, 0))
    shellError("Create terminal output pipe");
  Handle reader(readEnd, CloseHandle);
  Handle consoleOutput(writeEnd, CloseHandle);

  auto dimensions = terminal.size();
  auto coordinate = [](std::pair<int, int> size) {
    return COORD{static_cast<SHORT>(size.first), static_cast<SHORT>(size.second)};
  };
  HPCON console = nullptr;
  const HRESULT created = CreatePseudoConsole(coordinate(dimensions),
      consoleInput.get(), consoleOutput.get(), 0, &console);
  if (FAILED(created))
    throw std::system_error(static_cast<int>(created), std::system_category(),
                            "Create Windows pseudoconsole");
  consoleInput.reset();
  consoleOutput.reset();

  std::thread outputThread;
  std::jthread inputThread;
  std::exception_ptr outputError;
  auto close = [&] {
    job.reset();
    inputThread.request_stop();
    if (!outputThread.joinable())
      reader.reset();
    // Older Windows versions can block in ClosePseudoConsole until the
    // output pipe drains. Keep the reader alive through the close.
    ClosePseudoConsole(console);
    if (outputThread.joinable())
      outputThread.join();
    if (inputThread.joinable())
      inputThread.join();
  };

  int status = 130;
  try {
    outputThread = std::thread([&] {
      char buffer[4096];
      DWORD count = 0;
      while (ReadFile(reader.get(), buffer, sizeof(buffer), &count, nullptr) && count) {
        if (!outputError) {
          try {
            output(std::string_view(buffer, count));
          } catch (...) {
            outputError = std::current_exception();
          }
        }
      }
    });

    Handle nullInput(nullptr, CloseHandle);
    ProcessAttributes attributes(interactive ? 1 : 2);
    if (!UpdateProcThreadAttribute(attributes.get(), 0,
            PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, console, sizeof(console), nullptr, nullptr))
      shellError("Attach Windows pseudoconsole");
    STARTUPINFOEXW startup{};
    // Null standard handles let the pseudoconsole supply its console handles
    // even when MasterX was launched with redirected standard streams.
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.lpAttributeList = attributes.get();
    HANDLE inheritedInput = nullptr;
    if (!interactive) {
      nullInput = openNullInput();
      inheritedInput = nullInput.get();
      startup.StartupInfo.hStdInput = inheritedInput;
      if (!UpdateProcThreadAttribute(attributes.get(), 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                     &inheritedInput, sizeof(inheritedInput), nullptr, nullptr))
        shellError("Set terminal command input handle");
    }
    auto process = startCommand(executable, std::move(commandLine), directory, startup,
                                !interactive, 0, job.get());

    if (interactive) {
      inputThread = std::jthread([&](std::stop_token stop) {
        while (!stop.stop_requested()) {
          const auto bytes = terminal.read(stop);
          if (bytes.empty())
            return;
          size_t offset = 0;
          while (offset < bytes.size() && !stop.stop_requested()) {
            DWORD written = 0;
            const auto count = static_cast<DWORD>(std::min<size_t>(4096, bytes.size() - offset));
            if (!WriteFile(input.get(), bytes.data() + offset, count, &written, nullptr) ||
                written == 0)
              return;
            offset += written;
          }
        }
      });
    }

    while (!interrupted) {
      const DWORD wait = WaitForSingleObject(process.get(), 20);
      if (wait == WAIT_OBJECT_0) {
        status = exitStatus(process.get());
        break;
      }
      if (wait == WAIT_FAILED)
        shellError("Wait for console command");
      const auto nextSize = terminal.size();
      if (nextSize != dimensions) {
        if (SUCCEEDED(ResizePseudoConsole(console, coordinate(nextSize))))
          dimensions = nextSize;
      }
    }
  } catch (...) {
    close();
    throw;
  }
  close();
  if (outputError)
    std::rethrow_exception(outputError);
  return status;
}

int runWindowsTerminalEditor(const std::string &command,
                             const std::filesystem::path &directory,
                             const std::atomic<bool> &interrupted,
                             ShellTerminal &terminal,
                             const std::function<void(std::string_view)> &output) {
  addWingetNanoToPath();
  const auto wide = std::filesystem::path(std::u8string(command.begin(), command.end())).native();
  return runConsoleCommand(systemExecutable(L"cmd.exe"), cmdCommandLine(wide), directory, interrupted,
                           terminal, true, output);
}

int runWindowsMxcmd(const std::filesystem::path &directory,
                    const std::atomic<bool> &interrupted, ShellTerminal &terminal,
                    const std::function<void(std::string_view)> &output) {
  const auto executable = findExecutableOnPath(L"mxcmd-cli.exe");
  if (executable.empty())
    return 127;
  return runConsoleCommand(executable, quoteWindowsArgument(executable.native()), directory,
                           interrupted, terminal, true, output);
}

int runWindowsInteractiveShell(const std::filesystem::path &directory,
                               const std::atomic<bool> &interrupted,
                               ShellTerminal &terminal,
                               const std::function<void(std::string_view)> &output) {
  const auto executable = powerShellExecutable();
  std::error_code error;
  std::filesystem::path shellExecutable = executable;
  std::wstring commandLine;
  if (std::filesystem::is_regular_file(executable, error)) {
    commandLine = quoteWindowsArgument(executable.native()) + L" -NoLogo -NoProfile";
  } else {
    shellExecutable = systemExecutable(L"cmd.exe");
    commandLine = quoteWindowsArgument(shellExecutable.native());
  }
  return runConsoleCommand(shellExecutable, commandLine, directory, interrupted, terminal, true,
                           output);
}

static int runColorTranscript(const std::filesystem::path &executable, std::wstring commandLine,
                              const std::filesystem::path &directory, const std::atomic<bool> &interrupted,
                              std::pair<int, int> dimensions,
                              const std::function<void(std::string_view)> &output) {
  ShellTerminal terminal;
  terminal.resize(dimensions.first, dimensions.second);
  std::string pending;
  const auto status = runConsoleCommand(executable, std::move(commandLine), directory, interrupted,
                                        terminal, false,
      [&](std::string_view chunk) {
        pending.append(chunk);
        std::string transcript;
        size_t offset = 0;
        while (offset < pending.size()) {
          const auto escape = pending.find('\x1b', offset);
          if (escape == std::string::npos) {
            transcript.append(pending, offset);
            offset = pending.size();
            break;
          }
          transcript.append(pending, offset, escape - offset);
          offset = escape;
          if (escape + 1 >= pending.size())
            break;

          const char next = pending[escape + 1];
          if (next == '[') {
            const auto begin = escape + 2;
            auto end = begin;
            while (end < pending.size() && (pending[end] < '@' || pending[end] > '~'))
              ++end;
            if (end == pending.size())
              break;

            // ConPTY initializes its own screen. Keep text styling and horizontal
            // edits without letting the child clear or reposition the REPL.
            if (std::string_view("mCDGK").find(pending[end]) != std::string_view::npos &&
                pending[begin] != '?')
              transcript.append(pending, escape, end - escape + 1);
            offset = end + 1;
          } else if (std::string_view("]PX^_").find(next) != std::string_view::npos) {
            const auto bell = next == ']' ? pending.find('\a', escape + 2) : std::string::npos;
            const auto terminator = pending.find("\x1b\\", escape + 2);
            const auto end = std::min(bell, terminator);
            if (end == std::string::npos)
              break;
            offset = end + (end == bell ? 1 : 2);
          } else {
            offset = escape + 2;
          }
        }
        pending.erase(0, offset);
        if (pending.size() > 4096)
          pending.clear();
        if (!transcript.empty())
          output(transcript);
      });
  output("\x1b[0m");
  return status;
}

int runWindowsColorCommand(const std::string &command, const std::filesystem::path &directory,
                           const std::atomic<bool> &interrupted, std::pair<int, int> dimensions,
                           const std::function<void(std::string_view)> &output) {
  const auto wide = std::filesystem::path(std::u8string(command.begin(), command.end())).native();
  return runColorTranscript(systemExecutable(L"cmd.exe"), cmdCommandLine(wide), directory, interrupted,
                            dimensions, output);
}

int runWindowsPowerShell(std::string_view command, const std::filesystem::path &directory,
                         const std::atomic<bool> &interrupted, std::pair<int, int> dimensions,
                         const std::function<void(std::string_view)> &output) {
  const auto executable = powerShellExecutable();
  std::error_code error;
  if (!std::filesystem::is_regular_file(executable, error)) {
    output("PowerShell is unavailable. Install PowerShell or add pwsh.exe to PATH.\r\n");
    return 127;
  }

  const auto script = std::filesystem::path(std::u8string(command.begin(), command.end())).native();
  auto commandLine = quoteWindowsArgument(executable.native()) +
                     L" -NoLogo -NoProfile -NonInteractive -EncodedCommand " +
                     encodePowerShellCommand(script);
  return runColorTranscript(executable, std::move(commandLine), directory, interrupted, dimensions, output);
}

int runWindowsWslBash(std::string_view command, const std::filesystem::path &directory,
                      const std::atomic<bool> &interrupted,
                      const std::function<void(std::string_view)> &output) {
  const auto executable = systemExecutable(L"wsl.exe");
  std::error_code error;
  if (!std::filesystem::is_regular_file(executable, error)) {
    output("WSL is unavailable. Install WSL and a Linux distribution to use sh --wsl.\r\n");
    return 127;
  }
  const auto script = std::filesystem::path(std::u8string(command.begin(), command.end())).native();
  auto environment = wslEnvironment();
  return runCommand(executable, L"wsl.exe --exec /bin/bash -c " + quoteWindowsArgument(script),
                    directory, interrupted, output, environment.data());
}

int runWindowsShell(const std::string &command, std::filesystem::path &directory,
                    const std::atomic<bool> &interrupted,
                    const std::function<void(std::string_view)> &output) {
  const auto wideCommand = std::filesystem::path(
      std::u8string(command.begin(), command.end())).native();
  const auto path = directoryArgument(wideCommand);
  if (path.empty())
    return runCommand(systemExecutable(L"cmd.exe"), cmdCommandLine(wideCommand),
                      directory, interrupted, output);

  // Let cmd resolve quotes, environment variables and drive changes. Read
  // the resulting path in UTF-16 so it survives non-ASCII directory names.
  std::string bytes;
  const auto change = L"cd /d " + std::wstring(path) + L" && cd";
  const int status = runCommand(systemExecutable(L"cmd.exe"), cmdCommandLine(change, true),
                                directory, interrupted,
      [&bytes](std::string_view chunk) { bytes.append(chunk); });
  std::wstring response(bytes.size() / sizeof(wchar_t), L'\0');
  if (!response.empty())
    std::memcpy(response.data(), bytes.data(), response.size() * sizeof(wchar_t));
  if (status != 0) {
    const auto message = std::filesystem::path(response).u8string();
    output(std::string_view(reinterpret_cast<const char *>(message.data()), message.size()));
    return status;
  }

  const auto end = response.find_first_of(L"\r\n");
  std::filesystem::path next(response.substr(0, end));
  std::error_code error;
  if (!next.is_absolute() || !std::filesystem::is_directory(next, error)) {
    output("Could not determine the new working directory.\r\n");
    return 1;
  }
  directory = std::move(next);
  return 0;
}
} // namespace mx
