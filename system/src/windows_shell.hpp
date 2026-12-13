#pragma once

#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <functional>
#include <mutex>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>

namespace mx {
void addBundledBinToPath(const std::filesystem::path &executableDirectory);

class WindowsShellTerminal {
public:
  void write(std::string_view bytes);
  std::string read(std::stop_token stop);
  void resize(int cols, int rows);
  std::pair<int, int> size();

private:
  std::mutex mutex;
  std::condition_variable_any inputReady;
  std::string input;
  std::pair<int, int> dimensions{80, 24};
};

bool isWindowsTerminalEditor(std::string_view command);
int runWindowsTerminalEditor(const std::string &command,
                             const std::filesystem::path &directory,
                             const std::atomic<bool> &interrupted,
                             WindowsShellTerminal &terminal,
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
