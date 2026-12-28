#include "command.hpp"
#include <cerrno>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <iomanip>
#include <limits>

#ifdef MXCMD_PCRE2
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#endif

namespace cmd {
namespace {
    using Values = std::vector<std::string>;

    // Resolve each argument once, including substitutions with side effects.
    template<class Function>
    void builtin(CommandRegistry &registry, std::string name, size_t count, Function function,
                 bool optionalLast = false) {
        registry.registerTypedCommand(name, [=](const std::vector<Argument> &args, std::istream &, std::ostream &out) {
            if (args.size() != count && !(optionalLast && args.size() == count + 1)) {
                out << name << ": expected " << count << (optionalLast ? " or " + std::to_string(count + 1) : "")
                    << " arguments\n";
                return 1;
            }
            Values values;
            for (const auto &arg : args) {
                // The scanner already decoded escapes. Keep stored regex backslashes intact.
                if (arg.type == ARG_VARIABLE)
                    values.push_back(AstExecutor::getExecutor().getVariable(arg.value).value_or(arg.value));
                else
                    values.push_back(getVar(arg));
            }
            try {
                out << function(values);
                return 0;
            } catch (const std::invalid_argument &e) {
                out << name << ": " << e.what() << '\n';
                return 1;
            }
        });
    }

    double number(const std::string &s, bool prefix = false) {
        char *end = nullptr;
        errno = 0;
        const double result = std::strtod(s.c_str(), &end);
        if (end == s.c_str() || (!prefix && end != s.data() + s.size()) ||
            errno == ERANGE || !std::isfinite(result))
            throw std::invalid_argument("expected a finite number in range");
        return result;
    }

    std::string decimal(double value) {
        if (!std::isfinite(value) || errno == EDOM || errno == ERANGE)
            throw std::invalid_argument("math domain or range error");
        std::ostringstream text;
        text << std::setprecision(std::numeric_limits<double>::digits10) << value;
        return text.str();
    }

    std::string integerPrefix(const std::string &s, int base) {
        char *end = nullptr;
        errno = 0;
        const auto result = std::strtoll(s.c_str(), &end, base);
        if (end == s.c_str() || errno == ERANGE)
            throw std::invalid_argument("expected an integer prefix in range");
        return std::to_string(result);
    }

#ifdef MXCMD_PCRE2
    PCRE2_SPTR bytes(const std::string &text) {
        return reinterpret_cast<PCRE2_SPTR>(text.data());
    }

    std::string regexError(int error) {
        PCRE2_UCHAR buffer[256];
        int size = pcre2_get_error_message(error, buffer, sizeof(buffer));
        return size < 0 ? "PCRE2 error " + std::to_string(error)
                        : std::string(reinterpret_cast<char *>(buffer), size);
    }

    enum class Operation { Search, Capture, FindAll, Count, Substitute };

    std::string perlRegex(Operation op, const Values &args) {
        const bool substitute = op == Operation::Substitute;
        const size_t required = (substitute || op == Operation::Capture) ? 3 : 2;
        const auto &pattern = args[0];
        const auto &subject = args[required - 1];
        uint32_t flags = 0;
        uint32_t options = PCRE2_SUBSTITUTE_OVERFLOW_LENGTH | PCRE2_SUBSTITUTE_UNSET_EMPTY;
        if (args.size() > required) {
            for (char flag : args.back()) {
                switch (flag) {
                case 'i': flags |= PCRE2_CASELESS; break;
                case 'm': flags |= PCRE2_MULTILINE; break;
                case 's': flags |= PCRE2_DOTALL; break;
                case 'x': flags |= PCRE2_EXTENDED; break;
                case 'u': flags |= PCRE2_UTF | PCRE2_UCP; break;
                case 'g':
                    if (!substitute)
                        throw std::invalid_argument("g is only valid for regex_sub");
                    options |= PCRE2_SUBSTITUTE_GLOBAL;
                    break;
                default: throw std::invalid_argument(std::string("unknown flag ") + flag);
                }
            }
        }
        int error;
        PCRE2_SIZE offset;
        std::unique_ptr<pcre2_code, decltype(&pcre2_code_free)> code(
            pcre2_compile(bytes(pattern), pattern.size(), flags, &error, &offset, nullptr), pcre2_code_free);
        if (!code)
            throw std::invalid_argument("pattern at byte " + std::to_string(offset) + ": " + regexError(error));
        pcre2_pattern_info(code.get(), PCRE2_INFO_ALLOPTIONS, &flags);
        if (substitute) {
            const auto &replacement = args[1];
            std::string result(subject.size() + 1, '\0');
            for (;;) {
                PCRE2_SIZE length = result.size();
                const int rc = pcre2_substitute(code.get(), bytes(subject), subject.size(), 0, options,
                    nullptr, nullptr, bytes(replacement), replacement.size(),
                    reinterpret_cast<PCRE2_UCHAR *>(result.data()), &length);
                if (rc == PCRE2_ERROR_NOMEMORY && length > result.size() && length <= result.max_size()) {
                    result.resize(length);
                    continue;
                }
                if (rc < 0)
                    throw std::invalid_argument(regexError(rc));
                result.resize(length);
                return result;
            }
        }
        std::unique_ptr<pcre2_match_data, decltype(&pcre2_match_data_free)> match(
            pcre2_match_data_create_from_pattern(code.get(), nullptr), pcre2_match_data_free);
        if (!match)
            throw std::bad_alloc();
        uint32_t group = 0;
        if (op == Operation::Capture) {
            const auto &key = args[1];
            if (!key.empty() && std::isdigit(static_cast<unsigned char>(key.front()))) {
                const auto index = number(key);
                if (std::trunc(index) != index || index >= pcre2_get_ovector_count(match.get()))
                    throw std::invalid_argument("unknown capture group");
                group = static_cast<uint32_t>(index);
            } else {
                const int index = pcre2_substring_number_from_name(code.get(), bytes(key));
                if (index < 0)
                    throw std::invalid_argument("unknown capture group");
                group = static_cast<uint32_t>(index);
            }
        }
        size_t count = 0;
        std::string result;
        offset = 0;
        const uint32_t utf = flags & PCRE2_UTF;
        uint32_t matchOptions = 0;
        while (offset <= subject.size()) {
            const int rc = pcre2_match(code.get(), bytes(subject), subject.size(), offset,
                                       matchOptions, match.get(), nullptr);
            if (rc == PCRE2_ERROR_NOMATCH) {
                if (!matchOptions || offset == subject.size())
                    break;
                // An empty match can be followed by a nonempty one at the same position.
                // If that failed, advance one character before resuming the search.
                ++offset;
                if (utf) {
                    while (offset < subject.size() && (subject[offset] & 0xc0) == 0x80)
                        ++offset;
                }
                matchOptions = 0;
                continue;
            }
            if (rc < 0)
                throw std::invalid_argument(regexError(rc));
            ++count;
            if (op == Operation::Search)
                return "1";
            const auto *positions = pcre2_get_ovector_pointer(match.get());
            if (op == Operation::Capture) {
                const auto start = positions[2 * group];
                return start == PCRE2_UNSET ? "" : subject.substr(start, positions[2 * group + 1] - start);
            }
            if (op == Operation::FindAll) {
                result.append(subject, positions[0], positions[1] - positions[0]);
                result += '\n';
            }
            offset = positions[1];
            matchOptions = positions[0] == offset ? PCRE2_NOTEMPTY_ATSTART | PCRE2_ANCHORED : 0;
        }
        if (op == Operation::Count || op == Operation::Search)
            return std::to_string(count);
        return result;
    }
#endif
}

void registerStandardCommands(CommandRegistry &registry) {
    builtin(registry, "atoi", 1, [](const Values &v) { return integerPrefix(v[0], 10); });
    builtin(registry, "atof", 1, [](const Values &v) { return decimal(number(v[0], true)); });
    builtin(registry, "strtol", 2, [](const Values &v) {
        const auto base = number(v[1]);
        if (base != 0 && (base < 2 || base > 36 || std::trunc(base) != base))
            throw std::invalid_argument("base must be 0 or an integer from 2 to 36");
        return integerPrefix(v[0], static_cast<int>(base));
    });
    for (const std::string name : {"tolower", "toupper"}) {
        builtin(registry, name, 1, [name](const Values &v) {
            auto text = v[0];
            for (char &c : text) {
                const auto byte = static_cast<unsigned char>(c);
                c = static_cast<char>(name == "tolower" ? std::tolower(byte) : std::toupper(byte));
            }
            return text;
        });
    }
    const auto classify = [&](const char *name, int (*test)(int)) {
        builtin(registry, name, 1, [test](const Values &v) {
            return !v[0].empty() && std::all_of(v[0].begin(), v[0].end(),
                [test](unsigned char c) { return test(c) != 0; }) ? "1" : "0";
        });
    };
    classify("isdigit", std::isdigit);
    classify("isalpha", std::isalpha);
    classify("isalnum", std::isalnum);
    classify("isspace", std::isspace);
    classify("isxdigit", std::isxdigit);
    classify("isupper", std::isupper);
    classify("islower", std::islower);
    builtin(registry, "strspn", 2, [](const Values &v) {
        return std::to_string(std::min(v[0].size(), v[0].find_first_not_of(v[1])));
    });
    builtin(registry, "strcspn", 2, [](const Values &v) {
        return std::to_string(std::min(v[0].size(), v[0].find_first_of(v[1])));
    });
    const auto unary = [&](const char *name, double (*fn)(double)) {
        builtin(registry, name, 1, [fn](const Values &v) { return decimal(fn(number(v[0]))); });
    };
    unary("abs", std::fabs);
    unary("sqrt", std::sqrt);
    unary("ceil", std::ceil);
    unary("floor", std::floor);
    unary("round", std::round);
    unary("sin", std::sin);
    unary("cos", std::cos);
    unary("tan", std::tan);
    unary("log", std::log);
    unary("log10", std::log10);
    unary("exp", std::exp);
    builtin(registry, "pow", 2, [](const Values &v) { return decimal(std::pow(number(v[0]), number(v[1]))); });
    builtin(registry, "fmod", 2, [](const Values &v) { return decimal(std::fmod(number(v[0]), number(v[1]))); });

#ifdef MXCMD_PCRE2
    const auto regex = [&](const char *name, Operation op, size_t count) {
        builtin(registry, name, count, [op](const Values &v) { return perlRegex(op, v); }, true);
    };
    regex("regex_test", Operation::Search, 2);
    regex("regex_capture", Operation::Capture, 3);
    regex("regex_findall", Operation::FindAll, 2);
    regex("regex_count", Operation::Count, 2);
    regex("regex_sub", Operation::Substitute, 3);
#endif
}
}
