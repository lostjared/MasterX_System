/**
 * @file linux_shell.hpp
 * @brief Declares linux shell functionality for the MasterX project.
 */
#pragma once

#include "shell_terminal.hpp"

namespace mx {
/** @brief Represents the linux shell mode component. */
enum class LinuxShellMode { capture, color, interactive, powershell };

/** @brief Reports whether linux terminal editor. */
bool isLinuxTerminalEditor(std::string_view command);
/** @brief Runs linux shell. */
int runLinuxShell(const std::string &command, std::filesystem::path &directory,
                  const std::atomic<bool> &interrupted,
                  const std::function<void(std::string_view)> &output,
                  LinuxShellMode mode = LinuxShellMode::capture,
                  ShellTerminal *terminal = nullptr);
}
