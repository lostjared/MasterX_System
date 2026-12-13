#include "windows_shell.hpp"
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <memory>
#include <system_error>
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

int runCommand(const std::wstring &command, const std::filesystem::path &directory,
               bool unicodeOutput, const std::atomic<bool> &interrupted,
               const std::function<void(std::string_view)> &output) {
  wchar_t systemDirectory[MAX_PATH];
  const UINT length = GetSystemDirectoryW(systemDirectory, MAX_PATH);
  if (length == 0 || length >= MAX_PATH)
    shellError("Locate cmd.exe");
  const auto executable = std::filesystem::path(systemDirectory) / "cmd.exe";
  const auto options = unicodeOutput ? L"cmd.exe /d /s /u /c \"" : L"cmd.exe /d /s /c \"";
  auto commandLine = options + command + L"\"";

  Handle job(CreateJobObjectW(nullptr, nullptr), CloseHandle);
  if (!job)
    shellError("Create command job");
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  if (!SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation,
                               &limits, sizeof(limits)))
    shellError("Configure command job");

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

  SIZE_T attributeSize = 0;
  InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeSize);
  std::vector<std::byte> attributeStorage(attributeSize);
  auto attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributeStorage.data());
  if (!InitializeProcThreadAttributeList(attributes, 1, 0, &attributeSize))
    shellError("Initialize command handles");
  const std::unique_ptr<std::remove_pointer_t<LPPROC_THREAD_ATTRIBUTE_LIST>,
                        DeleteAttributeList> attributeList(attributes);
  HANDLE inherited[] = {writer.get(), input.get()};
  if (!UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                 inherited, sizeof(inherited), nullptr, nullptr))
    shellError("Set command handles");

  STARTUPINFOEXW startup{};
  startup.StartupInfo.cb = sizeof(startup);
  startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  startup.StartupInfo.hStdInput = input.get();
  startup.StartupInfo.hStdOutput = writer.get();
  startup.StartupInfo.hStdError = writer.get();
  startup.lpAttributeList = attributes;
  PROCESS_INFORMATION processInfo{};
  if (!CreateProcessW(executable.c_str(), commandLine.data(), nullptr, nullptr,
                      TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT,
                      nullptr, directory.c_str(), &startup.StartupInfo, &processInfo))
    shellError("Start command");

  Handle process(processInfo.hProcess, CloseHandle);
  Handle thread(processInfo.hThread, CloseHandle);
  if (!AssignProcessToJobObject(job.get(), process.get())) {
    const DWORD error = GetLastError();
    TerminateProcess(process.get(), 1);
    SetLastError(error);
    shellError("Attach command to job");
  }
  if (ResumeThread(thread.get()) == static_cast<DWORD>(-1))
    shellError("Resume command");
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
    } else if (exited) {
      DWORD status = 0;
      if (!GetExitCodeProcess(process.get(), &status))
        shellError("Get command exit status");
      return static_cast<int>(status);
    }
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
