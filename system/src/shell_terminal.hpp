#pragma once

#include <algorithm>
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
class ShellTerminal {
public:
  void write(std::string_view bytes);
  std::string read(std::stop_token stop);
  std::string takeInput() {
    std::lock_guard lock(mutex);
    return std::exchange(input, {});
  }
  void resize(int cols, int rows);
  std::pair<int, int> size();

private:
  std::mutex mutex;
  std::condition_variable_any inputReady;
  std::string input;
  std::pair<int, int> dimensions{80, 24};
};

inline void ShellTerminal::write(std::string_view bytes) {
  {
    std::lock_guard lock(mutex);
    input.append(bytes);
  }
  inputReady.notify_one();
}

inline std::string ShellTerminal::read(std::stop_token stop) {
  std::unique_lock lock(mutex);
  inputReady.wait(lock, stop, [this] { return !input.empty(); });
  return stop.stop_requested() ? std::string{} : std::exchange(input, {});
}

inline void ShellTerminal::resize(int cols, int rows) {
  std::lock_guard lock(mutex);
  dimensions = {std::clamp(cols, 1, 32767), std::clamp(rows, 1, 32767)};
}

inline std::pair<int, int> ShellTerminal::size() {
  std::lock_guard lock(mutex);
  return dimensions;
}

} // namespace mx
