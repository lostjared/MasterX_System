#pragma once

#include <bitset>
#include <cctype>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace lsc {
    // Consume only the matched prefix, including on non-seekable input.
    // Never give libc an unchecked format string or an ls-C destination.
    class ScanInput {
        FILE *file;
        std::string source;
        size_t consumed = 0;
        const size_t limit;

        int peek() const {
            if (!file)
                return consumed < source.size() ? int(static_cast<unsigned char>(source[consumed])) : EOF;
            int c = std::fgetc(file);
            if (c != EOF && std::ungetc(c, file) == EOF)
                throw std::runtime_error("scanf pushback failed");
            return c;
        }

        char get() {
            if (consumed == limit)
                throw std::runtime_error("scanf input exceeds limit");
            if (!file)
                return source[consumed++];
            ++consumed;
            return char(std::fgetc(file));
        }

        void spaces() {
            while (std::isspace(peek()))
                get();
        }

        static std::bitset<256> scanset(std::string_view fmt, size_t &pos) {
            std::bitset<256> set;
            bool invert = pos < fmt.size() && fmt[pos] == '^';
            pos += invert;
            size_t end = fmt.find(']', pos + (pos < fmt.size() && fmt[pos] == ']'));
            if (end == fmt.npos)
                throw std::runtime_error("unterminated scanf scanset");
            while (pos < end) {
                int first = static_cast<unsigned char>(fmt[pos++]);
                int last = first;
                if (pos + 1 < end && fmt[pos] == '-') {
                    last = static_cast<unsigned char>(fmt[pos + 1]);
                    pos += 2;
                    if (last < first)
                        throw std::runtime_error("invalid scanf range");
                }
                for (int c = first; c <= last; ++c)
                    set.set(c);
            }
            pos = end + 1;
            return invert ? ~set : set;
        }

        std::string number(char conversion, size_t width, bool real) {
            std::string item;
            auto next = [&] { return item.size() < width ? peek() : EOF; };
            auto take = [&](char a, char b) {
                int c = next();
                if (c != a && c != b)
                    return false;
                item += get();
                return true;
            };
            take('+', '-');
            bool hex = conversion == 'x' || conversion == 'X';
            bool octal = conversion == 'o';
            if ((hex || real || conversion == 'i') && take('0', '0')) {
                if (take('x', 'X'))
                    hex = true;
                else if (conversion == 'i')
                    octal = true;
            }
            auto digits = [&] {
                for (int c = next(); c != EOF; c = next()) {
                    if (hex ? !std::isxdigit(c) : !std::isdigit(c) || (octal && c > '7'))
                        break;
                    item += get();
                }
            };
            digits();
            if (real && take('.', '.'))
                digits();
            if (real && (hex ? take('p', 'P') : take('e', 'E'))) {
                take('+', '-');
                while (std::isdigit(next()))
                    item += get();
            }
            return item;
        }

      public:
        ScanInput(FILE *file, std::string source, size_t limit)
            : file(file), source(std::move(source)), limit(limit) {}

        template<class Store>
        int scan(std::string_view format, Store store) {
            int assigned = 0;
            for (size_t pos = 0; pos < format.size();) {
                char c = format[pos++];
                if (std::isspace(static_cast<unsigned char>(c))) {
                    spaces();
                    continue;
                }
                auto take = [&](char ch) {
                    if (pos == format.size() || format[pos] != ch)
                        return false;
                    ++pos;
                    return true;
                };
                if (c != '%' || take('%')) {
                    if (c == '%')
                        spaces();
                    int input = peek();
                    if (input != static_cast<unsigned char>(c))
                        return !assigned && input == EOF ? -1 : assigned;
                    get();
                    continue;
                }
                bool skip = take('*');
                size_t width = 0, start = pos;
                while (pos < format.size() && format[pos] >= '0' && format[pos] <= '9') {
                    width = width * 10 + format[pos++] - '0';
                    if (width > limit)
                        throw std::runtime_error("scanf width exceeds limit");
                }
                if (pos != start && !width)
                    throw std::runtime_error("invalid scanf width");
                start = pos;
                if (take('h')) take('h');
                else if (take('l')) take('l');
                else if (pos < format.size() && std::string_view("jztL").find(format[pos]) != format.npos) ++pos;
                auto length = format.substr(start, pos - start);
                if (pos == format.size())
                    throw std::runtime_error("incomplete scanf format");
                c = format[pos++];
                bool chars = c == 'c' || c == 's' || c == '[';
                bool real = std::string_view("aAeEfFgG").find(c) != format.npos;
                bool integer = std::string_view("diouxXn").find(c) != format.npos;
                if ((!chars && !real && !integer) || (chars && !length.empty()) ||
                    (real && !length.empty() && length != "l" && length != "L") ||
                    (integer && length == "L"))
                    throw std::runtime_error("unsupported scanf conversion");
                if (c == 'n') {
                    if (skip || width)
                        throw std::runtime_error("invalid scanf %n");
                    if (!store(c, length, std::to_string(consumed), false))
                        throw std::runtime_error("scanf %n count out of range");
                    continue;
                }
                auto set = c == '[' ? scanset(format, pos) : std::bitset<256>{};
                if (c != 'c' && c != '[')
                    spaces();
                if (peek() == EOF)
                    return assigned ? assigned : -1;
                if (!width)
                    width = c == 'c' ? 1 : limit;
                std::string item;
                if (chars) {
                    while (item.size() < width) {
                        int ch = peek();
                        if (ch == EOF || (c == 's' && std::isspace(ch)) || (c == '[' && !set.test(ch)))
                            break;
                        item += get();
                    }
                    if (c == 'c' && item.size() < width)
                        return assigned ? assigned : -1;
                } else {
                    item = number(c, width, real);
                }
                if (item.empty() || !store(c, length, item, skip))
                    return assigned;
                assigned += !skip;
            }
            return assigned;
        }
    };
}
