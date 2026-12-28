/**
 * @file windows_shell.hpp
 * @brief Declares windows shell functionality for the MasterX project.
 */
#pragma once

#include "shell_terminal.hpp"

namespace mx {
/** @brief Adds bundled bin to path. */
void addBundledBinToPath(const std::filesystem::path &executableDirectory);

/** @brief Reports whether windows terminal editor. */
bool isWindowsTerminalEditor(std::string_view command);
/** @brief Runs windows terminal editor. */
int runWindowsTerminalEditor(const std::string &command,
                             const std::filesystem::path &directory,
                             const std::atomic<bool> &interrupted,
                             ShellTerminal &terminal,
                             const std::function<void(std::string_view)> &output);

/** @brief Launches mxcmd-cli on the tab's interactive pseudoconsole. */
int runWindowsMxcmd(const std::filesystem::path &directory,
                    const std::atomic<bool> &interrupted, ShellTerminal &terminal,
                    const std::function<void(std::string_view)> &output);

/** @brief Runs windows interactive shell. */
int runWindowsInteractiveShell(const std::filesystem::path &directory,
                               const std::atomic<bool> &interrupted,
                               ShellTerminal &terminal,
                               const std::function<void(std::string_view)> &output);

/** @brief Runs windows color command. */
int runWindowsColorCommand(const std::string &command, const std::filesystem::path &directory,
                           const std::atomic<bool> &interrupted, std::pair<int, int> dimensions,
                           const std::function<void(std::string_view)> &output);

/** @brief Runs windows power shell. */
int runWindowsPowerShell(std::string_view command, const std::filesystem::path &directory,
                         const std::atomic<bool> &interrupted, std::pair<int, int> dimensions,
                         const std::function<void(std::string_view)> &output);

/** @brief Runs windows wsl bash. */
int runWindowsWslBash(std::string_view command, const std::filesystem::path &directory,
                      const std::atomic<bool> &interrupted,
                      const std::function<void(std::string_view)> &output);

/** @brief Runs windows shell. */
int runWindowsShell(const std::string &command, std::filesystem::path &directory,
                    const std::atomic<bool> &interrupted,
                    const std::function<void(std::string_view)> &output);
}
