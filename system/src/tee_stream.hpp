/**
 * @file tee_stream.hpp
 * @brief Declares tee stream functionality for the MasterX project.
 */
#ifndef __TSTREAM_H__
#define __TSTREAM_H__

#include <chrono>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <streambuf>
#include <string>
#include <string_view>

namespace mx {

/** @brief Duplicates stream buffer writes to two destinations. */
class TeeBuf : public std::streambuf {
public:
  /** @brief Constructs a stream buffer that writes to two destinations. */
  TeeBuf(std::streambuf *buf1, std::streambuf *buf2) : buf1(buf1), buf2(buf2) {}

  /** @brief Reads data from the underlying file or stream. */
  std::string read(long long offset, size_t capacity) const {
    /** @brief Locks access while shared state is updated. */
    std::lock_guard lock(mutex);
    if (offset < firstByte || offset > firstByte + static_cast<long long>(recent.size()))
      return {};
    const auto start = static_cast<size_t>(offset - firstByte);
    const auto count = std::min(capacity, recent.size() - start);
    const auto end = recent.rfind('\n', start + count - (count != 0));
    if (!count || end == std::string::npos || end < start)
      return {};
    return recent.substr(start, end - start + 1);
  }
  /** @brief Returns the oldest stored entry. */
  long long oldest() const {
    /** @brief Locks access while shared state is updated. */
    std::lock_guard lock(mutex);
    return firstByte;
  }

protected:
  /** @brief Reports whether content exceeds the visible region. */
  virtual int overflow(int c) override {
    if (c == EOF) {
      return !EOF;
    } else {
      /** @brief Locks access while shared state is updated. */
      std::lock_guard lock(mutex);
      const auto first = buf1->sputc(c);
      const auto second = buf2->sputc(c);
      recent.push_back(static_cast<char>(c));
      if (recent.size() > 4 * 1024 * 1024) {
        const auto remove = static_cast<size_t>(64 * 1024);
        recent.erase(0, remove);
        firstByte += static_cast<long long>(remove);
      }
      if (first == EOF && second == EOF) {
        return EOF;
      }
      return c;
    }
  }
  /** @brief Synchronizes buffered state with its output. */
  virtual int sync() override {
    /** @brief Locks access while shared state is updated. */
    std::lock_guard lock(mutex);
    const int first = buf1->pubsync();
    const int second = buf2->pubsync();
    if (first == 0 || second == 0) {
      return 0;
    }
    return -1;
  }

private:
  std::streambuf *buf1 = 0;
  std::streambuf *buf2 = 0;
  mutable std::mutex mutex;
  std::string recent;
  long long firstByte = 0;
};

/** @brief Writes stream output to two destinations. */
class TeeStream : public std::ostream {
public:
  /** @brief Constructs a stream that duplicates output. */
  TeeStream(std::ostream &stream1, std::ostream &stream2)
      /** @brief Returns the stream used for output. */
      : std::ostream(&tbuf), tbuf(stream1.rdbuf(), stream2.rdbuf()) {}

  /** @brief Reads data from the underlying file or stream. */
  std::string read(long long offset, size_t capacity) const { return tbuf.read(offset, capacity); }
  /** @brief Returns the oldest stored entry. */
  long long oldest() const { return tbuf.oldest(); }

private:
  TeeBuf tbuf;
};

/** @brief Returns the file or path associated with this object. */
inline std::ofstream file("system.log.txt", std::ios::app);
/** @brief Returns the error stream used for file diagnostics. */
inline std::ofstream file_err("error.log.txt", std::ios::app);
/** @brief Returns the stream used for normal output. */
inline TeeStream system_out(std::cout, file);
/** @brief Returns the stream used for error output. */
inline TeeStream system_err(std::cerr, file_err);
inline std::mutex systemLogWriteMutex;

/** @brief Adds child process output to the terminal log. */
inline void logProcessOutput(std::string_view text, bool isError = false) {
  std::lock_guard lock(systemLogWriteMutex);
  auto &stream = isError ? system_err : system_out;
  stream.write(text.data(), static_cast<std::streamsize>(text.size()));
  stream.flush();
}
} // namespace mx

#endif
