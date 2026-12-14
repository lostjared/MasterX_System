#pragma once

#include "shell_terminal.hpp"

namespace mx {
enum class LinuxShellMode { capture, color, interactive, powershell };

bool isLinuxTerminalEditor(std::string_view command);
int runLinuxShell(const std::string &command, std::filesystem::path &directory,
                  const std::atomic<bool> &interrupted,
                  const std::function<void(std::string_view)> &output,
                  LinuxShellMode mode = LinuxShellMode::capture,
                  ShellTerminal *terminal = nullptr);
}
