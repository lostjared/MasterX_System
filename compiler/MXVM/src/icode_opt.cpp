/**
 * @file icode_opt.cpp
 * @brief Peephole optimizer for generated x86-64 assembly (SysV and Win64)
 * @author Jared Bruni
 */
#include "mxvm/icode.hpp"
#include <cctype>
#include <regex>
#include <sstream>
#include <string>
#include <limits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace mxvm {

    static std::string join_lines(const std::vector<std::string> &v) {
        std::ostringstream os;
        for (size_t i = 0; i < v.size(); ++i) {
            os << v[i];
            if (i + 1 < v.size())
                os << '\n';
        }
        return os.str();
    }

    /*static inline std::string trim(std::string s) {
        auto issp = [](int c){ return std::isspace(c); };
        while (!s.empty() && issp(s.front())) s.erase(s.begin());
        while (!s.empty() && issp(s.back())) s.pop_back();
        return s;
    }*/

    static bool is_label(const std::string &line) {
        static const std::regex re_label(R"(^\s*(?:[A-Za-z_.$][\w.$]*|\d+)\s*:)");
        return std::regex_search(line, re_label);
    }

    static bool parse_branch(const std::string &line, std::string &opcode,
                             std::string &target) {
        static const std::regex re_branch(
            R"(^\s*(j[a-z]+)\s+([A-Za-z_.$][\w.$]*)\s*(?:[#;].*)?$)",
            std::regex::icase);
        std::smatch match;
        if (!std::regex_match(line, match, re_branch))
            return false;
        opcode = match[1].str();
        target = match[2].str();
        return true;
    }

    static bool parse_label(const std::string &line, std::string &label) {
        static const std::regex re_label(
            R"(^\s*([A-Za-z_.$][\w.$]*)\s*:\s*$)");
        std::smatch match;
        if (!std::regex_match(line, match, re_label))
            return false;
        label = match[1].str();
        return true;
    }

    static bool is_unconditional_jump(const std::string &line, std::string &target) {
        std::string opcode;
        if (!parse_branch(line, opcode, target))
            return false;
        return opcode.size() == 3 &&
               (opcode[0] == 'j' || opcode[0] == 'J') &&
               (opcode[1] == 'm' || opcode[1] == 'M') &&
               (opcode[2] == 'p' || opcode[2] == 'P');
    }

    static std::string invert_conditional_jump(const std::string &opcode) {
        std::string lower;
        lower.reserve(opcode.size());
        for (const char c : opcode)
            lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));

        if (lower == "je" || lower == "jz")
            return "jne";
        if (lower == "jne" || lower == "jnz")
            return "je";
        if (lower == "jg")
            return "jle";
        if (lower == "jle")
            return "jg";
        if (lower == "jge")
            return "jl";
        if (lower == "jl")
            return "jge";
        if (lower == "ja")
            return "jbe";
        if (lower == "jbe")
            return "ja";
        if (lower == "jae")
            return "jb";
        if (lower == "jb")
            return "jae";
        if (lower == "jo")
            return "jno";
        if (lower == "jno")
            return "jo";
        if (lower == "js")
            return "jns";
        if (lower == "jns")
            return "js";
        if (lower == "jp" || lower == "jpe")
            return "jnp";
        if (lower == "jnp" || lower == "jpo")
            return "jp";
        if (lower == "jc")
            return "jnc";
        if (lower == "jnc")
            return "jc";
        return {};
    }

    static bool is_ignorable_assembly_line(const std::string &line) {
        const auto first = line.find_first_not_of(" \t\r");
        return first == std::string::npos || line[first] == '#';
    }

    static bool is_assembly_directive(const std::string &line) {
        const auto first = line.find_first_not_of(" \t\r");
        return first != std::string::npos && line[first] == '.';
    }

    // Thread the short jump chains emitted by structured-control-flow lowering
    // and remove branches whose target is already the next label.  This pass is
    // deliberately local: it does not make alias or register-liveness claims.
    static std::vector<std::string> simplify_control_flow(const std::vector<std::string> &lines) {
        std::unordered_map<std::string, size_t> labels;
        for (size_t i = 0; i < lines.size(); ++i) {
            std::string label;
            if (parse_label(lines[i], label))
                labels.emplace(std::move(label), i);
        }

        auto next_code_line = [&](size_t index) {
            ++index;
            while (index < lines.size() && is_ignorable_assembly_line(lines[index]))
                ++index;
            return index;
        };

        std::unordered_map<std::string, std::string> label_aliases;
        for (const auto &[label, index] : labels) {
            if (label.size() < 2 || label.front() != '.')
                continue;
            const size_t next = next_code_line(index);
            if (next >= lines.size())
                continue;
            std::string nextLabel;
            if (parse_label(lines[next], nextLabel) && nextLabel != label)
                label_aliases.emplace(label, std::move(nextLabel));
        }

        auto resolve_jump_target = [&](std::string target) {
            std::unordered_set<std::string> visited;
            for (;;) {
                if (!visited.insert(target).second)
                    break;
                const auto alias = label_aliases.find(target);
                if (alias != label_aliases.end()) {
                    target = alias->second;
                    continue;
                }
                const auto label = labels.find(target);
                if (label == labels.end())
                    break;
                const size_t next = next_code_line(label->second);
                if (next >= lines.size())
                    break;
                std::string chained;
                if (!is_unconditional_jump(lines[next], chained))
                    break;
                target = std::move(chained);
            }
            return target;
        };

        std::unordered_set<std::string> referenced_labels;
        for (const auto &line : lines) {
            std::string opcode;
            std::string target;
            if (parse_branch(line, opcode, target))
                referenced_labels.insert(resolve_jump_target(std::move(target)));
        }

        std::vector<std::string> simplified;
        simplified.reserve(lines.size());
        bool unreachable = false;
        for (size_t i = 0; i < lines.size(); ++i) {
            std::string label;
            if (parse_label(lines[i], label)) {
                unreachable = false;
                if (label_aliases.find(label) != label_aliases.end() ||
                    (label.size() > 1 && label.front() == '.' &&
                     referenced_labels.find(label) == referenced_labels.end()))
                    continue;
                simplified.push_back(lines[i]);
                continue;
            }

            if (unreachable) {
                // Keep assembler metadata intact, but discard instructions in
                // the dead fall-through path until the next basic block.
                if (is_ignorable_assembly_line(lines[i]) ||
                    is_assembly_directive(lines[i])) {
                    simplified.push_back(lines[i]);
                }
                continue;
            }

            std::string opcode;
            std::string target;
            if (!parse_branch(lines[i], opcode, target)) {
                simplified.push_back(lines[i]);
                continue;
            }

            const std::string resolved = resolve_jump_target(target);
            const size_t next = next_code_line(i);

            if (next < lines.size() &&
                invert_conditional_jump(opcode).size() > 0) {
                std::string fallthrough;
                if (is_unconditional_jump(lines[next], fallthrough)) {
                    const size_t landing = next_code_line(next);
                    std::string landingLabel;
                    if (landing < lines.size() && parse_label(lines[landing], landingLabel) &&
                        resolved == landingLabel) {
                        const std::string inverted = invert_conditional_jump(opcode);
                        simplified.push_back("\t" + inverted + " " +
                                             resolve_jump_target(std::move(fallthrough)));
                        i = next;
                        continue;
                    }
                }
            }

            std::string nextLabel;
            const bool targets_next_label =
                next < lines.size() && parse_label(lines[next], nextLabel) &&
                resolved == nextLabel;
            if (targets_next_label)
                continue;

            if (resolved != target) {
                const auto comment = lines[i].find_first_of("#;");
                const std::string suffix = comment == std::string::npos
                    ? std::string{}
                    : lines[i].substr(comment);
                simplified.push_back("\t" + opcode + " " + resolved + suffix);
            } else {
                simplified.push_back(lines[i]);
            }

            if (opcode.size() == 3 &&
                (opcode[0] == 'j' || opcode[0] == 'J') &&
                (opcode[1] == 'm' || opcode[1] == 'M') &&
                (opcode[2] == 'p' || opcode[2] == 'P')) {
                unreachable = true;
            }
        }
        return simplified;
    }

    static std::vector<std::string> opt_core_lines(const std::vector<std::string> &lines) {
        std::regex re_mov_reg(R"(^\s*mov[bwlq]?\s+(%[a-z0-9]+)\s*,\s*(%[a-z0-9]+)\s*(?:[#;].*)?$)", std::regex::icase);
        std::regex re_mem_to_reg(R"(^\s*mov[bwlq]?\s+([A-Za-z0-9_]+(?:\(%rip\))?)\s*,\s*(%[a-z0-9]+)\s*(?:[#;].*)?$)", std::regex::icase);
        std::regex re_reg_to_mem(R"(^\s*mov[bwlq]?\s+(%[a-z0-9]+)\s*,\s*([A-Za-z0-9_]+(?:\(%rip\))?)\s*(?:[#;].*)?$)", std::regex::icase);
        std::regex re_modifies_reg(R"(^\s*(?:add|sub|mul|imul|div|idiv|and|or|xor|shl|shr|sal|sar|not|neg)[a-z]*\s+.*,\s*(%[a-z0-9]+)\s*(?:[#;].*)?$)", std::regex::icase);
        std::regex re_call_or_jmp(R"(^\s*(?:call|jmp|je|jne|jz|jnz|jg|jge|jl|jle|ja|jae|jb|jbe)[a-z]*\s+)", std::regex::icase);
        std::regex re_xor_eax(R"(^\s*xorq?\s+%eax\s*,\s*%eax\s*(?:[#;].*)?$)", std::regex::icase);
        std::regex re_call_func(R"(^\s*call\s+([_A-Za-z][_A-Za-z0-9]*)\s*(?:[#;].*)?$)", std::regex::icase);
        static const std::unordered_set<std::string> variadic_funcs = {
            "printf", "fprintf", "sprintf", "snprintf", "scanf", "fscanf", "sscanf",
            "vprintf", "vfprintf", "vsprintf", "vsnprintf", "vscanf", "vfscanf", "vsscanf"};
        std::vector<std::string> out;
        out.reserve(lines.size());
        struct ValueInfo {
            std::string location;
            bool valid = true;
        };
        std::unordered_map<std::string, ValueInfo> reg_contents;
        std::unordered_map<std::string, ValueInfo> mem_contents;
        auto invalidate_tracking = [&]() {
            reg_contents.clear();
            mem_contents.clear();
        };
        auto clobber_reg = [&](const std::string &reg) {
            reg_contents.erase(reg);
            for (auto it = mem_contents.begin(); it != mem_contents.end();) {
                if (it->second.location == reg)
                    it = mem_contents.erase(it);
                else
                    ++it;
            }
        };
        for (size_t i = 0; i < lines.size(); ++i) {
            const std::string &line = lines[i];

            if (std::regex_match(line, re_xor_eax) && (i + 1 < lines.size())) {
                std::smatch m;
                if (std::regex_match(lines[i + 1], m, re_call_func)) {
                    std::string func_name = m[1].str();
                    if (variadic_funcs.find(func_name) == variadic_funcs.end()) {
                        continue;
                    }
                }
            }
            if (is_label(line) || std::regex_search(line, re_call_or_jmp)) {
                out.push_back(line);
                invalidate_tracking();
                continue;
            }

            {
                std::smatch m;
                if (std::regex_match(line, m, re_modifies_reg)) {
                    clobber_reg(m[1].str());
                    out.push_back(line);
                    continue;
                }
            }

            {
                std::smatch m;
                if (std::regex_match(line, m, re_mem_to_reg)) {
                    const std::string mem = m[1].str();
                    const std::string reg = m[2].str();

                    clobber_reg(reg);

                    auto it = mem_contents.find(mem);
                    if (it != mem_contents.end() && it->second.valid) {
                        const std::string &src_reg = it->second.location;
                        if (src_reg != reg)
                            out.push_back("\tmovq " + src_reg + ", " + reg);
                        reg_contents[reg] = {mem, true};
                        continue;
                    }

                    out.push_back(line);
                    reg_contents[reg] = {mem, true};
                    continue;
                }
            }

            {
                std::smatch m;
                if (std::regex_match(line, m, re_reg_to_mem)) {
                    const std::string reg = m[1].str();
                    const std::string mem = m[2].str();

                    const auto previous = mem_contents.find(mem);
                    if (previous != mem_contents.end() && previous->second.valid &&
                        previous->second.location == reg) {
                        continue;
                    }

                    mem_contents[mem] = {reg, true};
                    out.push_back(line);
                    continue;
                }
            }

            {
                std::smatch m;
                if (std::regex_match(line, m, re_mov_reg)) {
                    const std::string src = m[1].str();
                    const std::string dst = m[2].str();
                    if (src == dst)
                        continue;

                    const auto src_value = reg_contents.find(src);
                    const auto dst_value = reg_contents.find(dst);
                    if (src_value != reg_contents.end() &&
                        dst_value != reg_contents.end() &&
                        src_value->second.valid && dst_value->second.valid &&
                        src_value->second.location == dst_value->second.location) {
                        continue;
                    }

                    clobber_reg(dst);

                    auto it_src = reg_contents.find(src);
                    if (it_src != reg_contents.end())
                        reg_contents[dst] = it_src->second;
                    else
                        reg_contents[dst] = {src, true};

                    out.push_back(line);
                    continue;
                }
            }

            invalidate_tracking();
            out.push_back(line);
        }

        return out;
    }

    static std::vector<std::string> x64_opt_core_lines(const std::vector<std::string> &lines) {
        std::regex re_mov_reg(R"(^\s*movq?\s+(%[a-z0-9]+)\s*,\s*(%[a-z0-9]+)\s*(?:[#;].*)?$)", std::regex::icase);
        std::regex re_mem_to_reg(R"(^\s*movq?\s+([A-Za-z0-9_]+(?:\(%rip\))?)\s*,\s*(%[a-z0-9]+)\s*(?:[#;].*)?$)", std::regex::icase);
        std::regex re_reg_to_mem(R"(^\s*movq?\s+(%[a-z0-9]+)\s*,\s*([A-Za-z0-9_]+(?:\(%rip\))?)\s*(?:[#;].*)?$)", std::regex::icase);
        std::regex re_modifies_reg(R"(^\s*(?:add|sub|mul|imul|div|idiv|and|or|xor|shl|shr|sal|sar|not|neg)[a-z]*\s+.*,\s*(%[a-z0-9]+)\s*(?:[#;].*)?$)", std::regex::icase);
        std::regex re_call_or_jmp(R"(^\s*(?:call|jmp|je|jne|jz|jnz|jg|jge|jl|jle|ja|jae|jb|jbe)[a-z]*\s+)", std::regex::icase);

        std::regex re_xor_eax(R"(^\s*xorq?\s+%eax\s*,\s*%eax\s*(?:[#;].*)?$)", std::regex::icase);
        std::regex re_call_func(R"(^\s*call\s+([_A-Za-z][_A-ZaZ0-9]*)\s*(?:[#;].*)?$)", std::regex::icase);
        static const std::unordered_set<std::string> variadic_funcs = {
            "printf", "fprintf", "sprintf", "snprintf", "scanf", "fscanf", "sscanf",
            "vprintf", "vfprintf", "vsprintf", "vsnprintf", "vscanf", "vfscanf", "vsscanf"};
        auto local_is_label = [](const std::string &s) {
            static const std::regex re(R"(^\s*(?:[A-Za-z_.$][\w.$]*|\d+)\s*:)");
            return std::regex_search(s, re);
        };
        auto has_call_or_ret = [](const std::string &s) {
            return s.find(" call ") != std::string::npos ||
                   s.find("\tcall ") != std::string::npos ||
                   s.find(" ret") != std::string::npos ||
                   s.find("\tret") != std::string::npos;
        };
        auto touches_rsp = [](const std::string &s) {
            return s.find("%rsp") != std::string::npos || s.find("(%rsp") != std::string::npos;
        };

        std::vector<std::string> out;
        out.reserve(lines.size());
        std::vector<int> frame_bytes;

        std::regex re_sub_rsp(R"(^\s*sub\s+\$([0-9]+)\s*,\s*%rsp\s*(?:[#;].*)?$)", std::regex::icase);
        std::regex re_add_rsp(R"(^\s*add\s+\$([0-9]+)\s*,\s*%rsp\s*(?:[#;].*)?$)", std::regex::icase);

        struct ValueInfo {
            std::string location;
            bool valid = true;
        };
        std::unordered_map<std::string, ValueInfo> reg_contents;
        std::unordered_map<std::string, ValueInfo> mem_contents;

        auto invalidate_tracking = [&]() {
            reg_contents.clear();
            mem_contents.clear();
        };

        auto clobber_reg = [&](const std::string &reg) {
            reg_contents.erase(reg);
            for (auto it = mem_contents.begin(); it != mem_contents.end();) {
                if (it->second.location == reg)
                    it = mem_contents.erase(it);
                else
                    ++it;
            }
        };

        for (size_t i = 0; i < lines.size(); ++i) {
            const std::string &line = lines[i];

            if (std::regex_match(line, re_xor_eax) && (i + 1 < lines.size())) {
                std::smatch m;
                if (std::regex_match(lines[i + 1], m, re_call_func)) {
                    std::string func_name = m[1].str();
                    if (!func_name.empty() && func_name[0] == '_') {
                        func_name = func_name.substr(1);
                    }
                    if (variadic_funcs.find(func_name) == variadic_funcs.end()) {
                        continue;
                    }
                }
            }
            if (local_is_label(line)) {
                out.push_back(line);
                invalidate_tracking();
                continue;
            }
            {
                std::smatch m;
                if (std::regex_match(line, m, re_sub_rsp)) {
                    frame_bytes.push_back(std::stoi(m[1].str()));
                    out.push_back(line);
                    continue;
                }
            }
            if (!frame_bytes.empty()) {
                out.push_back(line);
                std::smatch m;
                if (std::regex_match(line, m, re_add_rsp)) {
                    int n = std::stoi(m[1].str());
                    if (!frame_bytes.empty() && frame_bytes.back() == n)
                        frame_bytes.pop_back();
                }
                continue;
            }
            if (has_call_or_ret(line) || touches_rsp(line) || std::regex_search(line, re_call_or_jmp)) {
                out.push_back(line);
                invalidate_tracking();
                continue;
            }

            {
                std::smatch m;
                if (std::regex_match(line, m, re_modifies_reg)) {
                    clobber_reg(m[1].str());
                    out.push_back(line);
                    continue;
                }
            }

            {
                std::smatch m;
                if (std::regex_match(line, m, re_reg_to_mem)) {
                    const std::string reg = m[1].str();
                    const std::string mem = m[2].str();

                    const auto previous = mem_contents.find(mem);
                    if (previous != mem_contents.end() && previous->second.valid &&
                        previous->second.location == reg) {
                        continue;
                    }

                    mem_contents[mem] = {reg, true};
                    out.push_back(line);
                    continue;
                }
            }

            {
                std::smatch m;
                if (std::regex_match(line, m, re_mov_reg)) {
                    const std::string src = m[1].str();
                    const std::string dst = m[2].str();
                    if (src == dst)
                        continue;

                    const auto src_value = reg_contents.find(src);
                    const auto dst_value = reg_contents.find(dst);
                    if (src_value != reg_contents.end() &&
                        dst_value != reg_contents.end() &&
                        src_value->second.valid && dst_value->second.valid &&
                        src_value->second.location == dst_value->second.location) {
                        continue;
                    }

                    clobber_reg(dst);

                    auto it_src = reg_contents.find(src);
                    if (it_src != reg_contents.end())
                        reg_contents[dst] = it_src->second;
                    else
                        reg_contents[dst] = {src, true};

                    out.push_back(line);
                    continue;
                }
            }

            {
                std::smatch m;
                if (std::regex_match(line, m, re_mem_to_reg)) {
                    const std::string mem = m[1].str();
                    const std::string reg = m[2].str();

                    clobber_reg(reg);

                    auto it = mem_contents.find(mem);
                    if (it != mem_contents.end() && it->second.valid) {
                        const std::string &src_reg = it->second.location;
                        if (src_reg != reg)
                            out.push_back("\tmovq " + src_reg + ", " + reg);
                        reg_contents[reg] = {mem, true};
                        continue;
                    }

                    out.push_back(line);
                    reg_contents[reg] = {mem, true};
                    continue;
                }
            }

            invalidate_tracking();
            out.push_back(line);
        }

        return out;
    }

    static std::string darwin_prefix_calls(const std::string &line,
                                           const std::unordered_set<std::string> &macos_functions) {
        static const std::regex re_call(R"(\b(call|jmp)\s+([_A-Za-z][_A-Za-z0-9]*)\b)");
        std::string result;
        result.reserve(line.size() + 16);

        size_t last = 0;
        for (std::sregex_iterator it(line.begin(), line.end(), re_call), end; it != end; ++it) {
            const auto &m = *it;
            const auto pos = static_cast<size_t>(m.position());
            const auto len = static_cast<size_t>(m.length());
            const std::string fn = m[2].str();

            result.append(line, last, pos - last);

            std::string piece = m.str();
            if (fn == "main" || macos_functions.count(fn)) {
                const auto fnpos = piece.rfind(fn);
                if (fnpos != std::string::npos)
                    piece.replace(fnpos, fn.size(), "_" + fn);
            }
            result += piece;

            last = pos + len;
        }
        result.append(line, last, std::string::npos);
        return result;
    }

    static std::vector<std::string> opt_darwin_lines(const std::vector<std::string> &lines) {
        std::vector<std::string> out;
        out.reserve(lines.size());

        std::regex re_stdin_access(R"(movq?\s+stdin\(%rip\)\s*,\s*(%\w+))", std::regex::icase);
        std::regex re_stdout_access(R"(movq?\s+stdout\(%rip\)\s*,\s*(%\w+))", std::regex::icase);
        std::regex re_stderr_access(R"(movq?\s+stderr\(%rip\)\s*,\s*(%\w+))", std::regex::icase);
        std::regex re_global_main(R"(^\s*\.(?:global|globl)\s+main\s*$)");
        std::regex re_main_label(R"(^\s*main\s*:\s*$)");
        std::regex re_global_function(R"(^\s*\.(?:global|globl)\s+([_a-zA-Z][_a-zA-Z0-9]*)(?:\s|$))");
        std::regex re_function_label(R"(^([_a-zA-Z][_a-zA-Z0-9]*)\s*:\s*$)");

        std::unordered_set<std::string> macos_functions;

        for (const auto &raw : lines) {
            std::string line = raw;

            if (std::regex_search(line, re_global_main)) {
                out.push_back("\t.globl _main");
                continue;
            }
            if (std::regex_search(line, re_main_label)) {
                out.push_back("_main:");
                continue;
            }

            std::smatch m_func;
            if (std::regex_search(line, m_func, re_global_function)) {
                std::string fn = m_func[1].str();
                if (fn.front() != '_') {
                    macos_functions.insert(fn);
                    out.push_back("\t.globl _" + fn);
                } else {
                    out.push_back(line);
                }
                continue;
            }
            if (std::regex_search(line, m_func, re_function_label)) {
                std::string fn = m_func[1].str();
                if (fn != "main" && macos_functions.count(fn)) {
                    out.push_back("_" + fn + ":");
                } else {
                    out.push_back(line);
                }
                continue;
            }

            std::smatch m;
            if (std::regex_search(line, m, re_stdin_access)) {
                std::string r = m[1].str();
                out.push_back("\tmovq ___stdinp@GOTPCREL(%rip), %rax");
                out.push_back("\tmovq (%rax), " + r);
                continue;
            }
            if (std::regex_search(line, m, re_stdout_access)) {
                std::string r = m[1].str();
                out.push_back("\tmovq ___stdoutp@GOTPCREL(%rip), %rax");
                out.push_back("\tmovq (%rax), " + r);
                continue;
            }
            if (std::regex_search(line, m, re_stderr_access)) {
                std::string r = m[1].str();
                out.push_back("\tmovq ___stderrp@GOTPCREL(%rip), %rax");
                out.push_back("\tmovq (%rax), " + r);
                continue;
            }

            std::regex re_single_stdout(R"(^\s*movq?\s+_stdout\(%rip\)\s*,\s*(%\w+)\s*(?:[#;].*)?$)", std::regex::icase);
            if (std::regex_search(line, m, re_single_stdout)) {
                std::string r = m[1].str();
                out.push_back("\tmovq ___stdoutp@GOTPCREL(%rip), %rax");
                out.push_back("\tmovq (%rax), " + r);
                continue;
            }
            std::regex re_single_stderr(R"(^\s*movq?\s+_stderr\(%rip\)\s*,\s*(%\w+)\s*(?:[#;].*)?$)", std::regex::icase);
            if (std::regex_search(line, m, re_single_stderr)) {
                std::string r = m[1].str();
                out.push_back("\tmovq ___stderrp@GOTPCREL(%rip), %rax");
                out.push_back("\tmovq (%rax), " + r);
                continue;
            }
            std::regex re_single_stdin(R"(^\s*movq?\s+_stdin\(%rip\)\s*,\s*(%\w+)\s*(?:[#;].*)?$)", std::regex::icase);
            if (std::regex_search(line, m, re_single_stdin)) {
                std::string r = m[1].str();
                out.push_back("\tmovq ___stdinp@GOTPCREL(%rip), %rax");
                out.push_back("\tmovq (%rax), " + r);
                continue;
            }

            line = darwin_prefix_calls(line, macos_functions);
            out.push_back(line);
        }

        return out;
    }

    static std::vector<std::string> opt_x64_windows_lines(const std::vector<std::string> &lines) {
        static const std::regex add_rx(R"(^\s*addq?\s+\$([0-9]+|0x[0-9a-fA-F]+)\s*,\s*%rsp\s*(?:#.*)?$)");
        static const std::regex sub_rx(R"(^\s*subq?\s+\$([0-9]+|0x[0-9a-fA-F]+)\s*,\s*%rsp\s*(?:#.*)?$)");

        auto parse_imm = [](const std::string &s) -> unsigned long long {
            return std::stoull(s, nullptr, 0);
        };

        std::vector<std::string> out;
        out.reserve(lines.size());

        for (size_t i = 0; i < lines.size();) {
            const std::string &a = lines[i];

            std::smatch ma, mb;
            bool a_is_add = std::regex_match(a, ma, add_rx);
            bool a_is_sub = !a_is_add && std::regex_match(a, ma, sub_rx);

            if ((a_is_add || a_is_sub) && (i + 1) < lines.size()) {
                const std::string &b = lines[i + 1];
                bool b_is_add = std::regex_match(b, mb, add_rx);
                bool b_is_sub = !b_is_add && std::regex_match(b, mb, sub_rx);

                if ((a_is_add && b_is_sub) || (a_is_sub && b_is_add)) {
                    unsigned long long ia = parse_imm(ma[1].str());
                    unsigned long long ib = parse_imm(mb[1].str());
                    if (ia == ib) {
                        i += 2;
                        continue;
                    }
                }

                if ((a_is_add && b_is_add) || (a_is_sub && b_is_sub)) {
                    unsigned long long ia = parse_imm(ma[1].str());
                    unsigned long long ib = parse_imm(mb[1].str());
                    if (ia <= std::numeric_limits<unsigned long long>::max() - ib) {
                        const auto total = ia + ib;

                        if ((i + 2) < lines.size()) {
                            std::smatch mc;
                            const std::string &c = lines[i + 2];
                            const bool c_is_add = std::regex_match(c, mc, add_rx);
                            const bool c_is_sub = !c_is_add && std::regex_match(c, mc, sub_rx);
                            if (((a_is_add && c_is_sub) || (a_is_sub && c_is_add)) &&
                                parse_imm(mc[1].str()) == total) {
                                i += 3;
                                continue;
                            }
                        }

                        out.push_back("\t" + std::string(a_is_add ? "addq" : "subq") +
                                      " $" + std::to_string(total) + ", %rsp");
                        i += 2;
                        continue;
                    }
                }
            }

            out.push_back(a);
            ++i;
        }

        return out;
    }

    static std::vector<std::string> opt_linux_lines(const std::vector<std::string> &lines) {
        return lines;
    }

    std::string Program::gen_optimize(const std::string &code, const Platform &platform_name) {
        std::vector<std::string> lines;
        {
            std::istringstream stream(code);
            std::string s;
            while (std::getline(stream, s))
                lines.push_back(s);
        }

        if (platform_name == Platform::WINX64) {
            auto core = x64_opt_core_lines(lines);
            core = simplify_control_flow(core);
            auto win = opt_x64_windows_lines(core);
            return join_lines(win);
        } else {
            auto core = opt_core_lines(lines);
            core = simplify_control_flow(core);
            auto os = (platform_name == Platform::DARWIN) ? opt_darwin_lines(core)
                                                          : opt_linux_lines(core);
            return join_lines(os);
        }
    }
} // namespace mxvm
