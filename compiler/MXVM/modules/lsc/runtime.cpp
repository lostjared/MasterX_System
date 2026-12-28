#include "runtime.hpp"
#include "scan.hpp"
#include <cerrno>
#include <charconv>
#include <cstdlib>
#include <limits>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <list>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
    using I = int64_t;
    using U = uint64_t;
    using std::string;
    constexpr I limit = 1024 * 1024;

    struct Cell {
        I bits = 0;
        I type = 0;
    };
    constexpr I zeroInitialized = 10;
    struct Object {
        std::vector<Cell> cells;
        bool heap, frozen = false;
        std::map<std::pair<I, I>, I> views;
    };
    struct Region {
        I owner, start, length;
    };

    // Virtual addresses never alias host pointers and aren't recycled during
    // a run. A pointer to a dead frame cannot target a later invocation.
    struct Run {
        using File = std::unique_ptr<FILE, decltype(&std::fclose)>;
        std::map<I, File> files;
        I nextFile = 1;
        std::map<I, Object> objects;
        std::map<I, Region> regions;
        std::vector<I> locals;
        std::vector<Cell> arguments;
        std::list<string> strings;
        I next = 0x10000;
        I used = 0;
        bool failed = false;
    };
    thread_local Run state;

    void require(bool condition, const char *message) {
        if (!condition)
            throw std::runtime_error(message);
    }

    // All failures are reported through lsc_ok. Never exit the VM host or
    // propagate a C++ exception through a module's C entry point.
    template<class F> auto checked(F fn) noexcept -> decltype(fn()) {
        try {
            if (!state.failed)
                return fn();
        } catch (const std::exception &error) {
            std::fprintf(stderr, "ls-C: %s\n", error.what());
            state.failed = true;
        } catch (...) {
            std::fputs("ls-C: runtime failure\n", stderr);
            state.failed = true;
        }
        return decltype(fn())();
    }

    // A member or a row of a multidimensional array shares its owner's
    // cells, but pointer arithmetic is confined to that subobject.
    struct Location {
        Object &object;
        const Region &region;
        I offset;
    };

    Location locate(I address, I width = 0, bool write = false) {
        auto it = state.regions.upper_bound(address);
        require(it != state.regions.begin(), "null or expired pointer");
        const auto &[base, region] = *--it;
        const I relative = address - base;
        require(width >= 0 && relative <= region.length - width, "expired pointer or object bounds exceeded");
        auto &obj = state.objects.at(region.owner);
        require(!write || !obj.frozen, "write to read-only object");
        return {obj, region, region.start + relative};
    }

    I newRegion(I length, I owner = 0, I start = 0) {
        require(state.next <= INT64_MAX - length - 16, "virtual address limit exceeded");
        I id = state.next;
        state.regions.emplace(id, Region{owner ? owner : id, start, length});
        state.next += length + 16;
        return id;
    }

    // Signed and unsigned integer types use positive and negative byte
    // widths. Other codes distinguish pointers, float, double and long double.
    I width(I type) {
        switch (type) {
        case 1: case -1: return 1;
        case 2: case -2: return 2;
        case 4: case -4: case 32: return 4;
        case 8: case -8: case 9: case 64: case 80: return 8;
        default: throw std::runtime_error("invalid storage type");
        }
    }

    Cell &cell(I address, I type, bool write) {
        auto [obj, region, at] = locate(address, width(type), write);
        auto &slot = obj.cells[at];
        require(write || slot.type, "read of uninitialized object");
        require(!slot.type || slot.type == zeroInitialized || slot.type == type || (type != 9 && type >= -8 && type <= 8 && slot.type == -type),
                "incompatible object access");
        if (write)
            slot.type = type;
        return slot;
    }

    string text(I pointer, I precision = -1) {
        string result;
        while (precision < 0 || I(result.size()) < precision) {
            require(result.size() < limit, "unterminated string");
            char c = static_cast<char>(cell(pointer, 1, false).bits);
            ++pointer;
            if (!c)
                break;
            result += c;
        }
        return result;
    }

    I allocate(I size, I flags) {
        const bool heap = flags & 2;
        if (heap && (size <= 0 || size > limit - state.used))
            return 0;
        require(size > 0 && size <= limit - state.used, "object storage limit exceeded");
        Object obj{std::vector<Cell>(size_t(size), Cell{0, flags & 1 ? zeroInitialized : 0}), heap, false, {}};
        I id = newRegion(size);
        state.objects.emplace(id, std::move(obj));
        if (!heap)
            state.locals.push_back(id);
        state.used += size;
        return id;
    }

    void release(I id, bool heap) {
        auto it = state.objects.find(id);
        require(it != state.objects.end() && it->second.heap == heap, "invalid or repeated free");
        state.used -= I(it->second.cells.size());
        for (const auto &[range, view] : it->second.views)
            state.regions.erase(view);
        state.regions.erase(id);
        state.objects.erase(it);
    }
}

void lsc_begin() { lsc_end(); }
void lsc_end() {
    state.files.clear();
    state.nextFile = 1;
    state.objects.clear();
    state.regions.clear();
    state.locals.clear();
    state.arguments.clear();
    state.strings.clear();
    state.next = 0x10000;
    state.used = 0;
    state.failed = false;
}
I lsc_ok() { return !state.failed; }
I lsc_mark() { return I(state.locals.size()); }
void lsc_leave(I mark) {
    checked([&] {
        require(mark >= 0 && mark <= I(state.locals.size()), "invalid scope marker");
        while (I(state.locals.size()) > mark) {
            release(state.locals.back(), false);
            state.locals.pop_back();
        }
    });
}
I lsc_alloc(I size, I flags) { return checked([&] { return allocate(size, flags); }); }
I lsc_calloc(I count, I bytes) {
    return checked([&] {
        if (count <= 0 || bytes <= 0 || count > limit / bytes)
            return I(0);
        return allocate(count * bytes, 3);
    });
}
void lsc_free(I id) { checked([&] { if (id) release(id, true); }); }
void lsc_freeze(I id) { checked([&] { locate(id).object.frozen = true; }); }

I lsc_view(I address, I length) {
    return checked([&] {
        require(length > 0, "empty subobject");
        auto [object, region, offset] = locate(address, length);
        if (length == region.length)
            return address;
        auto &id = object.views[{offset, length}];
        if (!id)
            id = newRegion(length, region.owner, offset);
        return id;
    });
}
I lsc_identity(I address) {
    return checked([&] {
        if (!address)
            return I(0);
        const auto location = locate(address);
        return location.region.owner + location.offset;
    });
}

I lsc_offset(I base, I count, I stride) {
    return checked([&] {
        const auto location = locate(base);
        I at = location.offset - location.region.start;
        require(stride && stride >= -limit && stride <= limit && count >= -limit && count <= limit,
                "pointer offset out of range");
        I offset = count * stride;
        require(offset >= -at && offset <= location.region.length - at, "pointer outside object");
        return base + offset;
    });
}

I lsc_distance(I a, I b, I stride) {
    return checked([&] {
        require(stride > 0 && &locate(a).region == &locate(b).region && (a - b) % stride == 0,
                "pointer subtraction requires the same array");
        return (a - b) / stride;
    });
}

I lsc_read(I address, I type) {
    return checked([&]() -> I {
        const I bits = cell(address, type, false).bits;
        // Access through the corresponding signed or unsigned type is legal.
        switch (type) {
        case 1: return int8_t(bits);
        case -1: return uint8_t(bits);
        case 2: return int16_t(bits);
        case -2: return uint16_t(bits);
        case 4: return int32_t(bits);
        case -4: return uint32_t(bits);
        default: return bits;
        }
    });
}
double lsc_read_real(I address, I type) { return std::bit_cast<double>(lsc_read(address, type)); }
void lsc_write(I address, I type, I value) {
    checked([&] { cell(address, type, true).bits = value; });
}
void lsc_write_real(I address, I type, double value) {
    lsc_write(address, type, std::bit_cast<I>(value));
}
void lsc_copy(I dest, I source, I size) {
    checked([&] {
        auto dst = locate(dest, size, true);
        auto src = locate(source, size);
        if (size)
            std::memmove(dst.object.cells.data() + dst.offset, src.object.cells.data() + src.offset, size * sizeof(Cell));
    });
}

namespace {
    I integer(I a, I b, I type, I op) {
        require(type == 4 || type == -4 || type == 8 || type == -8, "invalid promoted integer width");
        const bool sign = type > 0;
        const I bits = width(type) * 8;
        const I lo = bits == 64 ? INT64_MIN : INT32_MIN;
        const I hi = bits == 64 ? INT64_MAX : INT32_MAX;
        require(!sign || (a >= lo && a <= hi && b >= lo && b <= hi), "signed operand out of range");
        U x = U(a), y = U(b), result;
        if (op == '/' || op == '%') {
            require(b != 0, "division by zero");
            if (sign) {
                require(a != lo || b != -1, "signed division overflow");
                return op == '/' ? a / b : a % b;
            }
            return std::bit_cast<I>(op == '/' ? x / y : x % y);
        }
        if (op == '<' || op == '>') {
            require(b >= 0 && b < bits, "invalid shift count");
            if (op == '>')
                return sign ? a >> b : I(x >> b);
            require(!sign || (a >= 0 && a <= (hi >> b)), "signed shift overflow");
            result = x << b;
        } else if (op == '+') {
            require(!sign || (b >= 0 ? a <= hi - b : a >= lo - b), "signed addition overflow");
            result = x + y;
        } else if (op == '-') {
            require(!sign || (b >= 0 ? a >= lo + b : a <= hi + b), "signed subtraction overflow");
            result = x - y;
        } else {
            require(op == '*', "invalid arithmetic operation");
            if (sign && b) {
                U magnitude = a < 0 ? 0 - x : x;
                U bound = (a < 0) != (b < 0) ? 0 - U(lo) : U(hi);
                require(magnitude <= bound / (b < 0 ? 0 - y : y), "signed multiplication overflow");
            }
            result = x * y;
        }
        if (bits == 32 && !sign)
            result &= UINT32_MAX;
        return std::bit_cast<I>(result);
    }
}

I lsc_integer(I a, I b, I type, I op) { return checked([&] { return integer(a, b, type, op); }); }
double lsc_real(I value, I type) { return type < 0 ? double(U(value)) : double(value); }
double lsc_float32(double value) {
    return checked([&]() -> double {
        float result = static_cast<float>(value);
        require(std::isfinite(result), "floating conversion overflow");
        return result;
    });
}
I lsc_truncate(double value, I type) {
    return checked([&] {
        double n = std::trunc(value);
        double bound = std::ldexp(1.0, int(width(type) * 8 - (type > 0)));
        require(n >= (type > 0 ? -bound : 0.0) && n < bound, "floating conversion out of range");
        return type > 0 ? I(n) : std::bit_cast<I>(U(n));
    });
}

const char *lsc_text(I pointer) {
    return checked([&] { return state.strings.emplace_back(text(pointer)).c_str(); });
}
I lsc_string(const char *value) {
    return checked([&]() -> I {
        if (!value)
            return 0;
        I size = 0;
        while (size < limit && value[size])
            ++size;
        require(size < limit, "native string exceeds storage limit");
        I id = allocate(size + 1, 3);
        if (id) {
            auto &cells = state.objects.at(id).cells;
            for (I i = 0; i < size; ++i)
                cells[i] = Cell{int8_t(value[i]), 1};
        }
        return id;
    });
}
void lsc_clear_text() { state.strings.clear(); }
I lsc_ctype(I value) {
    return checked([&] {
        require(value >= -1 && value <= 255, "invalid character argument");
        return value;
    });
}

// Only opaque IDs cross into ls-C. The io module borrows a stream for
// one call, or takes ownership when it is about to call fclose.
namespace {
    bool validMode(const string &mode) {
        return mode.find_first_of("rwa") == 0 && mode.find_first_of("rwa", 1) == string::npos &&
               mode.find_first_not_of("rwa+b") == string::npos &&
               std::count(mode.begin(), mode.end(), '+') <= 1 &&
               std::count(mode.begin(), mode.end(), 'b') <= 1;
    }

    FILE *stream(I id) {
        if (id == -1) return stdin;
        if (id == -2) return stdout;
        if (id == -3) return stderr;
        auto it = state.files.find(id);
        return it != state.files.end() ? it->second.get() : nullptr;
    }

    void storeBytes(I dest, std::string_view data, bool terminate) {
        locate(dest, I(data.size()) + terminate, true);
        for (char c : data)
            cell(dest++, 1, true).bits = int8_t(c);
        if (terminate)
            cell(dest, 1, true).bits = 0;
    }
}

namespace {
    std::string_view literalBytes(const char *value, I encoded, string &decoded) {
        require(value != nullptr, "invalid string literal");
        std::string_view bytes(value);
        if (!encoded)
            return bytes;
        require(bytes.size() % 2 == 0 && bytes.size() / 2 <= limit, "invalid encoded literal size");
        decoded.reserve(bytes.size() / 2);
        while (!bytes.empty()) {
            unsigned char byte = 0;
            auto end = bytes.data() + 2;
            auto result = std::from_chars(bytes.data(), end, byte, 16);
            require(result.ec == std::errc{} && result.ptr == end, "invalid encoded literal");
            decoded += char(byte);
            bytes.remove_prefix(2);
        }
        return decoded;
    }
}

// Literal storage precedes the first call frame and cannot be freed by ls-C.
I lsc_literal(const char *value, I encoded) {
    return checked([&] {
        string decoded;
        auto bytes = literalBytes(value, encoded, decoded);
        require(bytes.size() < limit, "string literal exceeds storage limit");
        auto address = allocate(I(bytes.size()) + 1, 1);
        storeBytes(address, bytes, true);
        state.objects.at(address).frozen = true;
        return address;
    });
}

void lsc_init_chars(I dest, const char *value, I encoded) {
    checked([&] {
        string decoded;
        // The array is already zero-filled. Exact-fit arrays omit the terminator.
        storeBytes(dest, literalBytes(value, encoded, decoded), false);
    });
}

I lsc_dir_path(I dest, I capacity, const char *path) {
    return checked([&]() -> I {
        if (!path || capacity < 0)
            return -1;
        std::string_view value(path);
        if (I(value.size()) < capacity)
            storeBytes(dest, value, true);
        return I(value.size());
    });
}

// The SDK returns an error status for closed IDs. Plain io imports keep
// their existing diagnostic via lsc_file and share the same table.
I lsc_fclose(I id) {
    return checked([&] {
        auto it = state.files.find(id);
        if (it == state.files.end())
            return -1;
        int result = std::fclose(it->second.release());
        state.files.erase(it);
        return result ? -1 : 0;
    });
}
I lsc_fseek(I id, I offset, I origin) {
    return checked([&] {
        constexpr int origins[] = {SEEK_SET, SEEK_CUR, SEEK_END};
        auto *file = stream(id);
        if (!file || origin < 0 || origin > 2 || !std::in_range<long>(offset))
            return -1;
        return std::fseek(file, long(offset), origins[origin]) ? -1 : 0;
    });
}

namespace {
    template<class F> I withFile(I id, F function) {
        return checked([&]() -> I {
            if (auto *file = stream(id))
                return function(file);
            return -1;
        });
    }
}
I lsc_fgetc(I id) { return withFile(id, std::fgetc); }
I lsc_fputc(I c, I id) { return withFile(id, [&](FILE *f) { return std::fputc(int(c), f); }); }
I lsc_fputs(I source, I id) { return withFile(id, [&](FILE *f) { return std::fputs(text(source).c_str(), f); }); }
I lsc_fflush(I id) { return id == -1 ? -1 : withFile(id, std::fflush); }
I lsc_feof(I id) { return withFile(id, [](FILE *f) { return std::feof(f) != 0; }); }
I lsc_ferror(I id) { return withFile(id, [](FILE *f) { return std::ferror(f) != 0; }); }
I lsc_ftell(I id) { return withFile(id, std::ftell); }

I lsc_fgets(I dest, I capacity, I id) {
    return checked([&]() -> I {
        auto *file = stream(id);
        if (!file || capacity <= 0)
            return 0;
        locate(dest, capacity, true);
        I n = 0;
        while (n < capacity - 1) {
            const int c = std::fgetc(file);
            if (c == EOF) {
                if (!n || std::ferror(file))
                    return 0;
                break;
            }
            cell(dest + n++, 1, true).bits = int8_t(c);
            if (c == '\n')
                break;
        }
        cell(dest + n, 1, true).bits = 0;
        return dest;
    });
}

namespace {
    I transfer(I buffer, I size, I count, I id, bool reading) {
        if (!size || !count)
            return 0;
        require(size > 0 && count > 0 && size <= limit / count, "invalid file transfer size");
        const auto bytes = size * count;
        auto *file = stream(id);
        if (!file)
            return 0;
        locate(buffer, bytes, reading);
        string data(size_t(bytes), '\0');
        if (reading) {
            data.resize(std::fread(data.data(), 1, data.size(), file));
            storeBytes(buffer, data, false);
            return I(data.size()) / size;
        }
        for (char &c : data)
            c = char(cell(buffer++, 1, false).bits);
        return I(std::fwrite(data.data(), size_t(size), size_t(count), file));
    }
}
I lsc_fread(I buffer, I size, I count, I id) {
    return checked([&] { return transfer(buffer, size, count, id, true); });
}
I lsc_fwrite(I buffer, I size, I count, I id) {
    return checked([&] { return transfer(buffer, size, count, id, false); });
}

I lsc_readfile(I path) {
    return checked([&]() -> I {
        Run::File file(std::fopen(text(path).c_str(), "r"), &std::fclose);
        if (!file)
            return 0;
        string data;
        for (int c; (c = std::fgetc(file.get())) != EOF;) {
            if (I(data.size()) + 1 >= limit - state.used)
                return 0;
            data += char(c);
        }
        if (std::ferror(file.get()))
            return 0;
        I dest = allocate(I(data.size()) + 1, 2);
        if (dest)
            storeBytes(dest, data, true);
        return dest;
    });
}

I lsc_writefile(I path, I mode, I source) {
    return checked([&] {
        const auto flags = text(mode);
        if (!validMode(flags) || flags.front() == 'r')
            return -1;
        const auto data = text(source);
        Run::File file(std::fopen(text(path).c_str(), flags.c_str()), &std::fclose);
        if (!file || std::fwrite(data.data(), 1, data.size(), file.get()) != data.size())
            return -1;
        return std::fclose(file.release());
    });
}

static I openFile(I path, I mode, bool strict) {
    return checked([&]() -> I {
        const auto flags = text(mode);
        if (!validMode(flags)) {
            require(!strict, "invalid file mode");
            return 0;
        }
        require(state.nextFile < INT64_MAX, "too many file handles");
        Run::File file(std::fopen(text(path).c_str(), flags.c_str()), &std::fclose);
        if (!file)
            return 0;
        const I id = state.nextFile++;
        state.files.emplace(id, std::move(file));
        return id;
    });
}
I lsc_fopen(I path, I mode) { return openFile(path, mode, true); }
I lsc_try_fopen(I path, I mode) { return openFile(path, mode, false); }

void *lsc_file(I id, I close) {
    return checked([&]() -> void * {
        auto it = state.files.find(id);
        require(it != state.files.end(), "invalid or closed file handle");
        if (!close)
            return it->second.get();
        auto *file = it->second.release();
        state.files.erase(it);
        return file;
    });
}
void lsc_arg(I type, I value) {
    checked([&] {
        require(state.arguments.size() < 65536, "too many formatted arguments");
        state.arguments.push_back({value, type});
    });
}
void lsc_arg_real(I type, double value) { lsc_arg(type, std::bit_cast<I>(value)); }

namespace {
    class Formatter {
        const string format;
        size_t pos = 0, arg = 0;
        string output;

        bool take(char c) {
            if (pos == format.size() || format[pos] != c)
                return false;
            ++pos;
            return true;
        }
        Cell next() {
            require(arg < state.arguments.size(), "missing format argument");
            return state.arguments[arg++];
        }
        I numeric(I size) {
            auto v = next();
            require(v.type == size || v.type == -size, "integer format width mismatch");
            return v.bits;
        }
        I field() {
            if (take('*')) {
                auto n = numeric(4);
                require(n >= -limit && n <= limit, "field width exceeds limit");
                return n;
            }
            I n = 0;
            while (pos < format.size() && format[pos] >= '0' && format[pos] <= '9') {
                n = n * 10 + format[pos++] - '0';
                require(n <= limit, "field width exceeds limit");
            }
            return n;
        }
        // Only reconstructed specifications reach libc. In particular %n
        // never receives a native address, even for a runtime format string.
        template<class T> void append(const string &spec, T value) {
            int count = std::snprintf(nullptr, 0, spec.c_str(), value);
            require(count >= 0 && output.size() + count <= limit, "formatted output exceeds limit");
            size_t old = output.size();
            output.resize(old + count + 1);
            require(std::snprintf(output.data() + old, count + 1, spec.c_str(), value) == count,
                    "formatting failed");
            output.pop_back();
        }
        void conversion() {
            string spec = "%";
            const auto start = pos;
            while (pos < format.size() && std::strchr("-+ #0", format[pos]))
                spec += format[pos++];
            auto w = field();
            if (w < 0)
                spec += '-';
            if (w)
                spec += std::to_string(w < 0 ? -w : w);
            I precision = -1;
            if (take('.')) {
                precision = field();
                if (precision >= 0)
                    spec += "." + std::to_string(precision);
            }
            const bool modified = pos != start;
            string length;
            if (pos < format.size() && std::strchr("hljztL", format[pos])) {
                length += format[pos++];
                if ((length == "l" || length == "h") && take(length[0]))
                    length += length[0];
            }
            require(pos < format.size(), "incomplete format");
            char c = format[pos++];
            if (std::strchr("diouxXn", c)) {
                require(length != "L", "invalid integer length");
                I bytes = length == "hh" ? 1 : length == "h" ? 2 : length.empty() ? 4 : 8;
                if (c == 'n') {
                    auto target = next();
                    I code = bytes == 1 ? 102 : bytes == 2 ? 103 : bytes == 4 ? 104 : length == "ll" ? 106 : 105;
                    require(!modified && target.type == code, "invalid %n destination or modifiers");
                    require(output.size() <= (U(INT64_MAX) >> (64 - bytes * 8)), "%n count out of range");
                    cell(target.bits, bytes, true).bits = I(output.size());
                } else {
                    auto value = numeric(std::max<I>(4, bytes));
                    if (c == 'd' || c == 'i') {
                        I n = bytes == 1 ? int8_t(value) : bytes == 2 ? int16_t(value) : bytes == 4 ? int32_t(value) : value;
                        append(spec + "ll" + c, static_cast<long long>(n));
                    } else {
                        U n = U(value) & (UINT64_MAX >> (64 - bytes * 8));
                        append(spec + "ll" + c, static_cast<unsigned long long>(n));
                    }
                }
            } else if (std::strchr("fFeEgGaA", c)) {
                auto value = next();
                require((length == "L" && value.type == 80) ||
                        ((length.empty() || length == "l") && value.type == 64), "floating format mismatch");
                append(spec + c, std::bit_cast<double>(value.bits));
            } else if (c == 'c') {
                require(length.empty() && precision < 0, "invalid character format");
                append(spec + c, int(numeric(4)));
            } else if (c == 's') {
                auto p = next();
                require(length.empty() && (p.type == 101 || p.type == 121), "expected character pointer");
                append(spec + c, text(p.bits, precision).c_str());
            } else if (c == 'p') {
                auto p = next();
                require(length.empty() && precision < 0 && p.type >= 100, "invalid pointer format");
                I address = 0;
                if (p.bits) {
                    auto location = locate(p.bits);
                    address = location.region.owner + location.offset;
                }
                append(spec + c, reinterpret_cast<void *>(uintptr_t(address)));
            } else {
                throw std::runtime_error("unsupported format conversion");
            }
        }

      public:
        explicit Formatter(I pointer) : format(text(pointer)) {}
        string render() {
            while (pos < format.size()) {
                if (!take('%'))
                    output += format[pos++];
                else if (take('%'))
                    output += '%';
                else
                    conversion();
                require(output.size() <= limit, "formatted output exceeds limit");
            }
            return std::move(output);
        }
    };
}

I lsc_fprintf(I id, I format) {
    return checked([&]() -> I {
        auto *file = stream(id);
        auto output = Formatter(format).render();
        state.arguments.clear();
        return file && std::fwrite(output.data(), 1, output.size(), file) == output.size() ? I(output.size()) : -1;
    });
}

I lsc_printf(I format, I dest, I capacity) {
    if (capacity == -1)
        return lsc_fprintf(-2, format);
    return checked([&]() -> I {
        auto output = Formatter(format).render();
        state.arguments.clear();
        if (capacity == -2)
            capacity = I(output.size()) + 1;
        require(capacity >= 0, "negative buffer capacity");
        if (capacity)
            storeBytes(dest, std::string_view(output).substr(0, size_t(capacity - 1)), true);
        return I(output.size());
    });
}

I lsc_scan(I source, I format, I fromString) {
    return checked([&] {
        FILE *file = fromString ? nullptr : stream(source);
        if (!fromString && !file) {
            state.arguments.clear();
            return -1;
        }
        lsc::ScanInput input(file, fromString ? text(source) : string{}, limit);
        size_t arg = 0;
        auto destination = [&](I code) {
            require(arg < state.arguments.size(), "missing scanf destination");
            const auto target = state.arguments[arg++];
            require(target.type == code, "incompatible scanf destination");
            return target.bits;
        };
        int result = input.scan(text(format), [&](char c, std::string_view length, const string &item, bool skip) {
            if (c == 'c' || c == 's' || c == '[') {
                if (!skip)
                    storeBytes(destination(101), item, c != 'c');
                return true;
            }
            char *end = nullptr;
            errno = 0;
            if (std::strchr("fFeEgGaA", c)) {
                double value = std::strtod(item.c_str(), &end);
                if (end != item.data() + item.size() || errno == ERANGE || !std::isfinite(value))
                    return false;
                if (length.empty()) {
                    if (std::abs(value) > std::numeric_limits<float>::max())
                        return false;
                    value = float(value);
                }
                if (!skip) {
                    I code = length.empty() ? 112 : length == "l" ? 113 : 114;
                    cell(destination(code), code == 112 ? 32 : code == 113 ? 64 : 80, true).bits = std::bit_cast<I>(value);
                }
                return true;
            }
            const int base = c == 'i' ? 0 : c == 'o' ? 8 : c == 'x' || c == 'X' ? 16 : 10;
            const bool isSigned = c == 'd' || c == 'i' || c == 'n';
            I bytes = length == "hh" ? 1 : length == "h" ? 2 : length.empty() ? 4 : 8;
            I code = bytes == 1 ? 102 : bytes == 2 ? 103 : bytes == 4 ? 104 : length == "ll" ? 106 : 105;
            bool negative = item.front() == '-';
            auto digits = item.c_str() + (negative || item.front() == '+');
            U magnitude = std::strtoull(digits, &end, base);
            if (end == digits || end != item.data() + item.size() || errno == ERANGE)
                return false;
            U mask = UINT64_MAX >> (64 - bytes * 8);
            if (!skip) {
                if (magnitude > (isSigned ? (mask >> 1) + negative : mask))
                    return false;
                I value = I(negative ? U(0) - magnitude : magnitude);
                cell(destination(isSigned ? code : code + 5), isSigned ? bytes : -bytes, true).bits = value;
            }
            return true;
        });
        state.arguments.clear();
        return result;
    });
}
