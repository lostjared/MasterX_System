#ifndef __TSTREAM_H__
#define __TSTREAM_H__

#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <streambuf>

namespace mx {

class TeeBuf : public std::streambuf {
public:
  TeeBuf(std::streambuf *buf1, std::streambuf *buf2) : buf1(buf1), buf2(buf2) {}

protected:
  virtual int overflow(int c) override {
    if (c == EOF) {
      return !EOF;
    } else {
      const auto first = buf1->sputc(c);
      const auto second = buf2->sputc(c);
      if (first == EOF && second == EOF) {
        return EOF;
      }
      return c;
    }
  }
  virtual int sync() override {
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
};

class TeeStream : public std::ostream {
public:
  TeeStream(std::ostream &stream1, std::ostream &stream2)
      : std::ostream(&tbuf), tbuf(stream1.rdbuf(), stream2.rdbuf()) {}

private:
  TeeBuf tbuf;
};

inline std::ofstream file("system.log.txt", std::ios::app);
inline std::ofstream file_err("error.log.txt", std::ios::app);
inline TeeStream system_out(std::cout, file);
inline TeeStream system_err(std::cerr, file_err);
} // namespace mx

#endif
