#include "windows_shell.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <memory>
#include <system_error>
#include <thread>
#include <vector>
#include <windows.h>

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
  ProcessAttributes() {
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    storage.resize(size);
    auto value = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(value, 1, 0, &size))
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

Handle startCommand(const std::wstring &command, const std::filesystem::path &directory,
                    bool unicodeOutput, STARTUPINFOEXW &startup, bool inheritHandles,
                    DWORD flags, HANDLE job) {
  wchar_t systemDirectory[MAX_PATH];
  const UINT length = GetSystemDirectoryW(systemDirectory, MAX_PATH);
  if (length == 0 || length >= MAX_PATH)
    shellError("Locate cmd.exe");
  const auto executable = std::filesystem::path(systemDirectory) / "cmd.exe";
  const auto options = unicodeOutput ? L"cmd.exe /d /s /u /c \"" : L"cmd.exe /d /s /c \"";
  auto commandLine = options + command + L"\"";

  PROCESS_INFORMATION processInfo{};
  startup.StartupInfo.cb = sizeof(startup);
  if (!CreateProcessW(executable.c_str(), commandLine.data(), nullptr, nullptr,
                      inheritHandles, flags | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT,
                      nullptr, directory.c_str(), &startup.StartupInfo, &processInfo))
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

int runCommand(const std::wstring &command, const std::filesystem::path &directory,
               bool unicodeOutput, const std::atomic<bool> &interrupted,
               const std::function<void(std::string_view)> &output) {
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

  HANDLE nullInput = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 &inheritable, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (nullInput == INVALID_HANDLE_VALUE)
    shellError("Open command input");
  Handle input(nullInput, CloseHandle);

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
  auto process = startCommand(command, directory, unicodeOutput, startup, true,
                              CREATE_NO_WINDOW, job.get());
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

void WindowsShellTerminal::write(std::string_view bytes) {
  {
    std::lock_guard lock(mutex);
    input.append(bytes);
  }
  inputReady.notify_one();
}

std::string WindowsShellTerminal::read(std::stop_token stop) {
  std::unique_lock lock(mutex);
  inputReady.wait(lock, stop, [this] { return !input.empty(); });
  return stop.stop_requested() ? std::string{} : std::exchange(input, {});
}

void WindowsShellTerminal::resize(int cols, int rows) {
  std::lock_guard lock(mutex);
  dimensions = {std::clamp(cols, 1, 32767), std::clamp(rows, 1, 32767)};
}

std::pair<int, int> WindowsShellTerminal::size() {
  std::lock_guard lock(mutex);
  return dimensions;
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
  for (const auto name : {"vim", "vim.exe", "edit", "edit.exe"}) {
    if (command.size() == std::strlen(name) &&
        _strnicmp(command.data(), name, command.size()) == 0)
      return true;
  }
  return false;
}

int runWindowsTerminalEditor(const std::string &command,
                             const std::filesystem::path &directory,
                             const std::atomic<bool> &interrupted,
                             WindowsShellTerminal &terminal,
                             const std::function<void(std::string_view)> &output) {
  auto job = createCommandJob();
  const auto wideCommand = std::filesystem::path(
      std::u8string(command.begin(), command.end())).native();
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

    ProcessAttributes attributes;
    if (!UpdateProcThreadAttribute(attributes.get(), 0,
            PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, console, sizeof(console), nullptr, nullptr))
      shellError("Attach Windows pseudoconsole");
    STARTUPINFOEXW startup{};
    // Null standard handles let the pseudoconsole supply its console handles
    // even when MasterX was launched with redirected standard streams.
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.lpAttributeList = attributes.get();
    auto process = startCommand(wideCommand, directory, false, startup, false, 0, job.get());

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

    while (!interrupted) {
      const DWORD wait = WaitForSingleObject(process.get(), 20);
      if (wait == WAIT_OBJECT_0) {
        status = exitStatus(process.get());
        break;
      }
      if (wait == WAIT_FAILED)
        shellError("Wait for editor");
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

int runWindowsShell(const std::string &command, std::filesystem::path &directory,
                    const std::atomic<bool> &interrupted,
                    const std::function<void(std::string_view)> &output) {
  const auto wideCommand = std::filesystem::path(
      std::u8string(command.begin(), command.end())).native();
  const auto path = directoryArgument(wideCommand);
  if (path.empty())
    return runCommand(wideCommand, directory, false, interrupted, output);

  // Let cmd resolve quotes, environment variables and drive changes. Read
  // the resulting path in UTF-16 so it survives non-ASCII directory names.
  std::string bytes;
  const auto change = L"cd /d " + std::wstring(path) + L" && cd";
  const int status = runCommand(change, directory, true, interrupted,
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
