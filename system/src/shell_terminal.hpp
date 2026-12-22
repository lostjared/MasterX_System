/**
 * @file shell_terminal.hpp
 * @brief Declares shell terminal functionality for the MasterX project.
 */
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
/** @brief Manages a child shell process and its terminal input and output. */
class ShellTerminal {
public:
  /** @brief Writes data to the underlying file or stream. */
  void write(std::string_view bytes);
  /** @brief Reads data from the underlying file or stream. */
  std::string read(std::stop_token stop);
  /** @brief Consumes pending input from the terminal input queue. */
  std::string takeInput() {
    /** @brief Locks access while shared state is updated. */
    std::lock_guard lock(mutex);
    return std::exchange(input, {});
  }
  /** @brief Updates the object to the requested size. */
  void resize(int cols, int rows);
  /** @brief Returns the number of stored entries. */
  std::pair<int, int> size();

private:
  std::mutex mutex;
  std::condition_variable_any inputReady;
  std::string input;
  std::pair<int, int> dimensions{80, 24};
};

/** @brief Writes data to the underlying file or stream. */
inline void ShellTerminal::write(std::string_view bytes) {
  {
    std::lock_guard lock(mutex);
    input.append(bytes);
  }
  inputReady.notify_one();
}

/** @brief Reads data from the underlying file or stream. */
inline std::string ShellTerminal::read(std::stop_token stop) {
  std::unique_lock lock(mutex);
  inputReady.wait(lock, stop, [this] { return !input.empty(); });
  return stop.stop_requested() ? std::string{} : std::exchange(input, {});
}

/** @brief Updates the object to the requested size. */
inline void ShellTerminal::resize(int cols, int rows) {
  std::lock_guard lock(mutex);
  dimensions = {std::clamp(cols, 1, 32767), std::clamp(rows, 1, 32767)};
}

/** @brief Returns the number of stored entries. */
inline std::pair<int, int> ShellTerminal::size() {
  std::lock_guard lock(mutex);
  return dimensions;
}

} // namespace mx
