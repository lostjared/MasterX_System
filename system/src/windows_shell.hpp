#pragma once

#include "shell_terminal.hpp"

namespace mx {
void addBundledBinToPath(const std::filesystem::path &executableDirectory);

bool isWindowsTerminalEditor(std::string_view command);
int runWindowsTerminalEditor(const std::string &command,
                             const std::filesystem::path &directory,
                             const std::atomic<bool> &interrupted,
                             ShellTerminal &terminal,
                             const std::function<void(std::string_view)> &output);

int runWindowsInteractiveShell(const std::filesystem::path &directory,
                               const std::atomic<bool> &interrupted,
                               ShellTerminal &terminal,
                               const std::function<void(std::string_view)> &output);

int runWindowsColorCommand(const std::string &command, const std::filesystem::path &directory,
                           const std::atomic<bool> &interrupted, std::pair<int, int> dimensions,
                           const std::function<void(std::string_view)> &output);

int runWindowsPowerShell(std::string_view command, const std::filesystem::path &directory,
                         const std::atomic<bool> &interrupted, std::pair<int, int> dimensions,
                         const std::function<void(std::string_view)> &output);

int runWindowsWslBash(std::string_view command, const std::filesystem::path &directory,
                      const std::atomic<bool> &interrupted,
                      const std::function<void(std::string_view)> &output);

int runWindowsShell(const std::string &command, std::filesystem::path &directory,
                    const std::atomic<bool> &interrupted,
                    const std::function<void(std::string_view)> &output);
}
