#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace mx {
int runWindowsShell(const std::string &command, std::filesystem::path &directory,
                    const std::atomic<bool> &interrupted,
                    const std::function<void(std::string_view)> &output);
}
