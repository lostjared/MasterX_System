/**
 * @file icode_gen_arm64.cpp
 * @brief Darwin AArch64 native code generator.
 *
 * This backend deliberately uses the Darwin AArch64 calling convention:
 * x0-x7 carry integer/pointer arguments, x29/x30 are the frame/link pair,
 * and symbols use the leading underscore required by the Mach-O assembler.
 */
#include "mxvm/icode.hpp"
#include "mxvk_native_signature.hpp"

#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <sstream>
#include <algorithm>
#include <unordered_set>
#include <unordered_map>
#include <utility>

namespace mxvm {
namespace {

using native::RealType;

void emit_call_result(std::ostream &out, const native::MxvkSignature *signature) {
    if (signature && signature->float_result)
        out << "\tfcvt d0, s0\n";
    else if (signature && signature->int_result)
        out << "\tsxtw x0, w0\n";
}

std::string arm_symbol(Program &program, const Operand &operand) {
    return program.getPlatformSymbolName(program.getMangledName(operand));
}

void emit_imm(std::ostream &out, const std::string &reg, const std::string &text) {
    int64_t value = 0;
    try {
        value = std::stoll(text, nullptr, 0);
    } catch (...) {
        throw mx::Exception("ARM64: invalid integer constant: " + text);
    }
    const uint64_t bits = static_cast<uint64_t>(value);
    if (value >= -65536 && value <= 4095) {
        out << "\tmov " << reg << ", #" << value << "\n";
        return;
    }
    out << "\tmovz " << reg << ", #" << (bits & 0xffffu) << "\n";
    for (unsigned shift = 16; shift < 64; shift += 16) {
        const uint64_t part = (bits >> shift) & 0xffffu;
        if (part != 0)
            out << "\tmovk " << reg << ", #" << part << ", lsl #" << shift << "\n";
    }
}

void emit_address(std::ostream &out, const std::string &reg, const std::string &symbol) {
    out << "\tadrp " << reg << ", " << symbol << "@PAGE\n";
    out << "\tadd " << reg << ", " << reg << ", " << symbol << "@PAGEOFF\n";
}

void emit_load(Program &program, std::ostream &out, const std::string &reg, const Operand &operand,
               bool address = false) {
    if (!program.isVariable(operand.op)) {
        if (operand.type != OperandType::OP_CONSTANT)
            throw mx::Exception("ARM64: expected a constant or variable operand");
        emit_imm(out, reg, operand.op);
        return;
    }
    const Variable &variable = program.getVariable(operand.op);
    const std::string symbol = arm_symbol(program, operand);
    if (address || variable.type == VarType::VAR_STRING) {
        emit_address(out, reg, symbol);
    } else {
        emit_address(out, "x16", symbol);
        if (variable.type == VarType::VAR_BYTE)
            out << "\tldrb w" << reg.substr(1) << ", [x16]\n";
        else
            out << "\tldr " << reg << ", [x16]\n";
    }
}

void emit_store(Program &program, std::ostream &out, const std::string &reg, const Operand &operand) {
    if (!program.isVariable(operand.op))
        throw mx::Exception("ARM64: store destination must be a variable: " + operand.op);
    emit_address(out, "x16", arm_symbol(program, operand));
    if (program.getVariable(operand.op).type == VarType::VAR_BYTE)
        out << "\tstrb w" << reg.substr(1) << ", [x16]\n";
    else
        out << "\tstr " << reg << ", [x16]\n";
}

void emit_float_load(Program &program, std::ostream &out, const std::string &reg, const Operand &operand) {
    if (!program.isVariable(operand.op)) {
        double value = 0.0;
        try {
            value = std::stod(operand.op);
        } catch (...) {
            throw mx::Exception("ARM64: invalid floating-point constant: " + operand.op);
        }
        uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        emit_imm(out, "x16", std::to_string(static_cast<int64_t>(bits)));
        out << "\tfmov " << reg << ", x16\n";
        return;
    }
    const auto type = program.getVariable(operand.op).type;
    if (type == VarType::VAR_INTEGER || type == VarType::VAR_BYTE) {
        // Mixed arithmetic and comparisons require a numeric conversion.
        // Loading the integer bits into a floating-point register changes
        // values such as the screen width into tiny subnormal numbers.
        emit_load(program, out, "x17", operand);
        out << "\tscvtf " << reg << ", x17\n";
    } else {
        emit_address(out, "x16", arm_symbol(program, operand));
        out << "\tldr " << reg << ", [x16]\n";
    }
}

void emit_float_store(Program &program, std::ostream &out, const std::string &reg, const Operand &operand) {
    if (!program.isVariable(operand.op))
        throw mx::Exception("ARM64: floating-point destination must be a variable");
    emit_address(out, "x16", arm_symbol(program, operand));
    out << "\tstr " << reg << ", [x16]\n";
}

void emit_float_argument(Program &program, std::ostream &out, size_t reg,
                         const Operand &operand, RealType real) {
    const std::string n = std::to_string(reg);
    if (!program.isVariable(operand.op) || program.getVariable(operand.op).type == VarType::VAR_FLOAT) {
        emit_float_load(program, out, "d" + n, operand);
    } else {
        emit_load(program, out, "x17", operand);
        out << "\tscvtf d" << n << ", x17\n";
    }
    if (real == RealType::single)
        out << "\tfcvt s" << n << ", d" << n << "\n";
}

void emit_integer_argument(Program &program, std::ostream &out,
                           const std::string &reg, const Operand &operand) {
    if (program.isVariable(operand.op) && program.getVariable(operand.op).type == VarType::VAR_FLOAT) {
        emit_float_load(program, out, "d16", operand);
        out << "\tfcvtzs " << reg << ", d16\n";
    } else {
        emit_load(program, out, reg, operand);
    }
}

unsigned stride_shift(const Operand &operand) {
    const auto stride = std::stoll(operand.op, nullptr, 0);
    if (stride == 1) return 0;
    if (stride == 2) return 1;
    if (stride == 4) return 2;
    if (stride == 8) return 3;
    return 99;
}

void adjust_stack(std::ostream &out, const char *op, size_t bytes) {
    if (bytes <= 4095)
        out << "\t" << op << " sp, sp, #" << bytes << "\n";
    else {
        emit_imm(out, "x16", std::to_string(bytes));
        out << "\t" << op << " sp, sp, x16\n";
    }
}

void emit_prologue(std::ostream &out) {
    out << "\tstp x29, x30, [sp, #-32]!\n\tmov x29, sp\n\tstr x19, [sp, #16]\n";
}

void emit_epilogue(std::ostream &out) {
    out << "\tldr x19, [sp, #16]\n\tldp x29, x30, [sp], #32\n\tret\n";
}

// Reserve x9-x15 and d17-d23 for repeated scalar accesses. The instruction
// emitter uses x0-x7/d0-d7 for arguments and x16/x17/d16 for scratch.
// Only fold the exact address/load and address/store sequences emitted above.
void allocate_local_registers(std::ostream &out, const std::string &body,
                              const std::unordered_set<std::string> &aligned) {
    struct Access {
        size_t line;
        std::string reg;
        bool store;
    };
    std::vector<std::string> lines;
    std::unordered_map<std::string, std::vector<Access>> uses;
    auto finish_block = [&] {
        unsigned integer = 9, floating = 17;
        // Visit in source order so allocation is deterministic.
        for (size_t i = 0; i < lines.size(); ++i) {
            if (!lines[i].starts_with("\tadrp x16, "))
                continue;
            auto it = uses.find(lines[i]);
            if (it == uses.end() || it->second.front().line != i)
                continue;
            const auto &accesses = it->second;
            if (accesses.size() < 2 || (accesses.size() == 2 &&
                !accesses.front().store && accesses.back().store))
                continue;
            const bool real = accesses.front().reg.front() == 'd';
            unsigned &next = real ? floating : integer;
            if (next > (real ? 23u : 15u))
                continue;
            const std::string slot = (real ? "d" : "x") + std::to_string(next++);
            const std::string move = real ? "\tfmov " : "\tmov ";
            const Access *last_store = nullptr;
            for (const auto &a : accesses)
                if (a.store) last_store = &a;
            for (const auto &a : accesses) {
                // Keep the first read and final write in memory. Intermediate
                // writes stay in the register until overwritten.
                if (&a == &accesses.front() && !a.store) {
                    lines[a.line + 2] += "\n" + move + slot + ", " + a.reg;
                } else if (&a == last_store) {
                    if (&a != &accesses.back())
                        lines[a.line + 2] += "\n" + move + slot + ", " + a.reg;
                } else {
                    lines[a.line].clear();
                    lines[a.line + 1].clear();
                    lines[a.line + 2] = move + (a.store ? slot + ", " + a.reg : a.reg + ", " + slot);
                }
            }
        }
        // Darwin's scaled 64-bit PAGEOFF relocation requires 8-byte
        // alignment. Only fold definitions whose layout we control here.
        for (const auto &[address, accesses] : uses) {
            const auto symbol = address.substr(11, address.size() - 16);
            if (!aligned.contains(symbol))
                continue;
            for (const auto &access : accesses) {
                const size_t i = access.line;
                if (lines[i].empty())
                    continue;
                lines[i + 1].clear();
                auto &memory = lines[i + 2];
                memory.insert(memory.find(']'), ", " + symbol + "@PAGEOFF");
            }
        }
        for (const auto &line : lines)
            if (!line.empty()) out << line << '\n';
        lines.clear();
        uses.clear();
    };

    std::istringstream input(body);
    for (std::string line; std::getline(input, line);) {
        const size_t n = lines.size();
        if (n >= 2 && lines[n - 2].starts_with("\tadrp x16, ") &&
            lines[n - 2].ends_with("@PAGE") &&
            lines[n - 1] == "\tadd x16, x16, " + lines[n - 2].substr(11) + "OFF" &&
            (line.starts_with("\tldr ") || line.starts_with("\tstr ")) &&
            line.ends_with(", [x16]")) {
            const auto reg = line.substr(5, line.find(',') - 5);
            if (reg.size() == 2 && (reg[0] == 'x' || reg[0] == 'd') &&
                reg[1] >= '0' && reg[1] <= '7') {
                auto &list = uses[lines[n - 2]];
                if (list.empty() || list.front().reg.front() == reg.front()) {
                    list.push_back({n - 2, reg, line.starts_with("\tstr ")});
                    lines.push_back(line);
                    continue;
                }
            }
        }
        // Calls clobber volatile registers. Indirect memory operations can
        // alias any variable. Never carry assignments across control flow.
        if (!line.starts_with('\t') || line.starts_with("\tb") ||
            line.starts_with("\tcb") || line.starts_with("\ttb") ||
            line.starts_with("\tret") || line.find('[') != std::string::npos) {
            finish_block();
            out << line << '\n';
        } else {
            lines.push_back(line);
        }
    }
    finish_block();
}

// Operate on the backend's own canonical assembly, before assembly by clang.
// Local register-cache moves have no users beyond their basic block.
void finish_arm64(std::ostream &out, const std::string &body, bool private_slots,
                  const std::string &unit) {
    std::vector<std::string> code;
    std::unordered_map<std::string, unsigned> refs;
    std::istringstream input(body);
    for (std::string line; std::getline(input, line);) {
        if (line.starts_with("\tb") || line.starts_with("\tcb") || line.starts_with("\ttb"))
            ++refs[line.substr(line.rfind(' ') + 1)];
        code.push_back(line);
    }
    auto compact = [&] { std::erase(code, std::string{}); };
    // A branch diamond with two tests and a shared true/false arm.
    // The second operand is an ordinary private integer, so loading it
    // unconditionally is safe. CCMP supplies the skipped test's Z flag.
    for (size_t i = 0; private_slots && i+13 < code.size(); ++i) {
        auto *a = code.data()+i;
        if (!a[0].starts_with("\tb.") || !a[1].starts_with("\tadrp x16, _" + unit + "_") ||
            !a[2].starts_with("\tldr x0, [x16, ") || a[3] != "\tcmp x0, #0" ||
            !(a[4].starts_with("\tb.eq ") || a[4].starts_with("\tb.ne ")) ||
            !a[6].starts_with("\tadrp x16, _" + unit + "_") || !a[7].starts_with("\tstr x0, [x16, ") ||
            !a[8].starts_with("\tb .") || a[6] != a[11] || a[7] != a[12]) continue;
        const auto arm = a[4].substr(6);
        if (a[0].substr(6) != arm || refs[arm] != 2 || a[9] != arm + ":" ||
            a[13] != a[8].substr(3) + ":") continue;
        if (!arm.starts_with(".AND_ZERO_") && !arm.starts_with(".OR_ONE_")) continue;
        bool replaces_flags = false;
        for (size_t j = i+14; j < code.size(); ++j) {
            const auto &line = code[j];
            if (line.starts_with("\tcmp ") || line.starts_with("\tfcmp ") ||
                line.starts_with("\tbl ") || line == "\tret") {
                replaces_flags = true;
                break;
            }
            if (line.starts_with("\tb") || line.starts_with("\tc") || line.starts_with("\ttb")) break;
        }
        if (!replaces_flags) continue;
        const bool is_or = a[4].starts_with("\tb.ne ");
        if (a[5] != (is_or ? "\tmov x0, #0" : "\tmov x0, #1") ||
            a[10] != (is_or ? "\tmov x0, #1" : "\tmov x0, #0")) continue;
        const std::string cond = a[0].substr(3,2);
        const char *inverse = cond == "eq" ? "ne" : cond == "ne" ? "eq" :
                              cond == "lt" ? "ge" : cond == "gt" ? "le" : nullptr;
        if (!inverse) continue;
        --refs[a[8].substr(3)];
        a[0].clear();
        a[3] = std::string("\tccmp x0, #0, #") + (is_or ? "0, " : "4, ") + inverse;
        a[4] = "\tcset x0, ne";
        a[5].clear();
        for (int j = 8; j <= 12; ++j) a[j].clear();
    }
    for (auto &line : code)
        if (line.starts_with(".") && line.ends_with(':') && !refs.contains(line.substr(0,line.size()-1)))
            line.clear();
    compact();
    // Forward an immediately stored value to the following load.
    for (size_t i = 0; i+3 < code.size(); ++i) {
        auto *a = code.data()+i;
        if (a[0].starts_with("\tadrp x16, _" + unit + "_") && a[0] == a[2] &&
            a[1].starts_with("\tstr x0, [x16, ") && a[3] == "\tldr" + a[1].substr(4)) {
            a[2].clear();
            a[3].clear();
        }
    }
    compact();
    // Follow both successors when checking whether a private scratch value
    // can reach a read. Returns and calls into this unit are conservative
    // barriers. Only scalar slots with no address escape are candidates.
    std::unordered_map<std::string, size_t> targets;
    for (size_t i = 0; i < code.size(); ++i)
        if (code[i].ends_with(':')) targets[code[i].substr(0, code[i].size()-1)] = i;
    auto dead_after = [&](size_t first, const std::string &symbol) {
        std::vector<size_t> todo{first};
        std::unordered_set<size_t> seen;
        while (!todo.empty()) {
            const size_t j = todo.back();
            todo.pop_back();
            if (j >= code.size()) return false;
            if (!seen.insert(j).second) continue;
            const auto &line = code[j];
            if (line == "\tbl _exit") continue;
            if (line == "\tret" || (line.starts_with("\tbl ") && targets.contains(line.substr(4))))
                return false;
            if (line.find(symbol + "@") != std::string::npos && !line.starts_with("\tadrp ")) {
                if (line.starts_with("\tstr ") && line.ends_with(", " + symbol + "@PAGEOFF]"))
                    continue;
                return false;
            }
            if (line.starts_with("\tb ") || line.starts_with("\tb.") ||
                line.starts_with("\tcb") || line.starts_with("\ttb")) {
                const auto target = targets.find(line.substr(line.rfind(' ')+1));
                if (target == targets.end()) return false;
                todo.push_back(target->second);
                if (line.starts_with("\tb ")) continue;
            }
            todo.push_back(j+1);
        }
        return true;
    };
    if (private_slots) {
        std::unordered_set<std::string> scratch;
        for (const auto *reg : {"rax","rbx","rcx","rdx","rsi","rdi","r8","r9","r10","r11"})
            scratch.insert("_" + unit + "_" + reg);
        std::unordered_set<std::string> read;
        for (const auto &line : code) {
            // A load into an argument register can use ADD @PAGEOFF followed
            // by LDR [x16]. Treat address materialization as a potential read,
            // just as dead_after does for the individual control-flow paths.
            for (const auto &symbol : scratch) {
                if (line.find(symbol + "@PAGEOFF") != std::string::npos &&
                    !(line.starts_with("\tstr ") && line.ends_with(", " + symbol + "@PAGEOFF]")))
                    read.insert(symbol);
            }
        }
        for (size_t i = 0; i+1 < code.size(); ++i) {
            auto &a = code[i];
            if (!a.starts_with("\tadrp x16, ") || !a.ends_with("@PAGE")) continue;
            const auto symbol = a.substr(11,a.size()-16);
            if (scratch.contains(symbol) && code[i+1] == "\tstr x0, [x16, " + symbol + "@PAGEOFF]" &&
                (!read.contains(symbol) || dead_after(i+2, symbol))) {
                a.clear();
                code[i+1].clear();
            }
        }
    }
    compact();
    // Iterate backwards so dropping one copy can expose an earlier pair.
    for (size_t i = code.size(); i-- > 0;) {
        auto &a = code[i];
        if (!a.starts_with("\tmov x") || !a.ends_with(", x0")) continue;
        const auto reg = a.substr(5, a.find(',')-5);
        if (reg != "x9" && !(reg.size() == 3 && reg[1] == '1' && reg[2] <= '5')) continue;
        for (size_t j = i+1; j < code.size(); ++j) {
            auto &line = code[j];
            if (line.empty() || line.starts_with("\tadrp x16, ") ||
                line.starts_with("\tstr x0, [x16, ")) continue;
            if (line != "\tmov x0, " + reg) break;
            line.clear();
        }
        bool needed = false;
        for (size_t j = i+1; j < code.size(); ++j) {
            const auto &line = code[j];
            if (line.empty()) continue;
            if (line.ends_with(':') || line.starts_with("\tb") || line.starts_with("\tcb") ||
                line.starts_with("\ttb") || line == "\tret" || line.starts_with("\tmov " + reg + ", ")) break;
            if (line.find(reg) != std::string::npos) { needed = true; break; }
        }
        if (!needed) a.clear();
    }
    compact();
    for (size_t i = 0; i+1 < code.size(); ++i) {
        auto &a = code[i], &b = code[i+1];
        if (a == "\tcmp x0, #0" && (b.starts_with("\tb.eq ") || b.starts_with("\tb.ne "))) {
            // Only replace CMP when both successors overwrite flags first.
            auto flags_dead = [&](size_t j) {
                std::unordered_set<size_t> visited;
                for (; j < code.size(); ++j) {
                    const auto &line = code[j];
                    if (line.starts_with("\tb ")) {
                        if (!visited.insert(j).second) return false;
                        const auto label = std::find(code.begin(), code.end(), line.substr(3)+":");
                        if (label == code.end()) return false;
                        j = label-code.begin();
                        continue;
                    }
                    if (line.starts_with("\tcmp ") || line.starts_with("\tfcmp ") ||
                        line == "\tret" || line.starts_with("\tbl ")) return true;
                    if (line.starts_with("\tb") || line.starts_with("\tcb") ||
                        line.starts_with("\tc") || line.starts_with("\ttb")) return false;
                }
                return false;
            };
            const auto target = std::find(code.begin(), code.end(), b.substr(6)+":");
            if (flags_dead(i+2) && flags_dead(target-code.begin())) {
                const bool negate = i >= 2 && code[i-1] == "\tcset x0, eq" && code[i-2] == "\tcmp x0, #0";
                const bool zero = b.starts_with("\tb.eq ") != negate;
                b = std::string(zero ? "\tcbz x0, " : "\tcbnz x0, ") + b.substr(6);
                a.clear();
                if (negate) { code[i-1].clear(); code[i-2].clear(); }
            }
        }
    }
    compact();
    // x8 is unused by this scalar backend (no indirect structure returns).
    // Cache one proven page per straight-line region, without assuming that
    // different symbols share a page at link time.
    std::unordered_map<std::string, size_t> pages;
    for (size_t i = 0; i+1 < code.size(); ++i) {
        auto &line = code[i];
        if (line.ends_with(':') || line.starts_with("\tb") || line.starts_with("\tcb") ||
            line.starts_with("\ttb") || line == "\tret" || line.find("x8") != std::string::npos ||
            line.find("w8") != std::string::npos) {
            pages.clear();
            continue;
        }
        if (!line.starts_with("\tadrp x16, _" + unit + "_") || !line.ends_with("@PAGE") ||
            !(code[i+1].starts_with("\tldr ") || code[i+1].starts_with("\tstr ")) ||
            !code[i+1].ends_with("[x16, " + line.substr(11) + "OFF]")) continue;
        const auto [it, inserted] = pages.emplace(line, i);
        if (!inserted) {
            const auto first = it->second;
            code[first].replace(6, 3, "x8");
            for (size_t access : {first+1, i+1}) {
                auto &memory = code[access];
                memory.replace(memory.find("[x16")+1, 3, "x8");
            }
            line.clear();
            pages.clear();
        }
    }
    // A scaled access leaves the page base in x16 intact.
    for (size_t i = 2; i < code.size(); ++i)
        if (code[i].starts_with("\tadrp x16, ") && code[i] == code[i-2] &&
            (code[i-1].starts_with("\tldr x0, [x16, ") || code[i-1].starts_with("\tstr x0, [x16, ")))
            code[i].clear();
    for (const auto &line : code)
        if (!line.empty()) out << line << '\n';
}

} // namespace

void Program::arm64_generateCode(const Platform &, bool, std::ostream &output) {
    std::ostringstream out;
    add_standard();
    std::unordered_set<std::string> aligned;
    const bool needs_parity = std::any_of(inc.begin(), inc.end(), [](const Instruction &op) {
        return op.instruction == JP || op.instruction == JNP;
    });
    bool uses_std_module = false;
    for (const auto &ext : external)
        uses_std_module |= ext.module && ext.mod == "std";

    out << ".section __DATA, __data\n";
    for (const auto &[name, variable] : vars) {
        const std::string symbol = getPlatformSymbolName(getMangledName(name));
        if (object && (variable.type == VarType::VAR_INTEGER || variable.type == VarType::VAR_EXTERN ||
                       variable.type == VarType::VAR_BYTE || variable.type == VarType::VAR_FLOAT ||
                       variable.type == VarType::VAR_POINTER || variable.type == VarType::VAR_STRING))
            out << "\t.globl " << symbol << "\n";
        if (variable.type == VarType::VAR_INTEGER || variable.type == VarType::VAR_EXTERN ||
            variable.type == VarType::VAR_FLOAT) {
            aligned.insert(symbol);
            out << "\t.p2align 3\n";
        }
        switch (variable.type) {
        case VarType::VAR_INTEGER:
        case VarType::VAR_EXTERN:
            out << symbol << ": .quad " << variable.var_value.int_value << "\n";
            break;
        case VarType::VAR_POINTER:
            break;
        case VarType::VAR_BYTE:
            out << symbol << ": .byte " << variable.var_value.int_value << "\n";
            break;
        case VarType::VAR_FLOAT: {
            std::ostringstream value;
            value << std::setprecision(std::numeric_limits<double>::max_digits10)
                  << variable.var_value.float_value;
            out << symbol << ": .double " << value.str() << "\n";
            break;
        }
        case VarType::VAR_STRING:
            if (variable.var_value.buffer_size == 0)
                out << symbol << ": .asciz \"" << escapeNewLines(variable.var_value.str_value) << "\"\n";
            break;
        default:
            break;
        }
    }

    out << ".section __DATA,__bss\n";
    for (const auto &[name, variable] : vars) {
        const std::string symbol = getPlatformSymbolName(getMangledName(name));
        if (variable.type == VarType::VAR_POINTER)
            out << "\t.comm " << symbol << ", 8\n";
        else if (variable.type == VarType::VAR_STRING && variable.var_value.buffer_size > 0)
            out << "\t.comm " << symbol << ", " << variable.var_value.buffer_size << "\n";
    }

    out << ".section __TEXT,__text\n";
    for (const auto &ext : external)
        out << "\t.extern " << getPlatformSymbolName(ext.module ? ext.name : ext.mod + "_" + ext.name) << "\n";

    if (!object) {
        out << "\t.globl _main\n_main:\n";
        emit_prologue(out);
        if (uses_std_module)
            out << "\tbl _set_program_args\n";
    }

    // Labels are entry points, including exported procedures. Never consume
    // one in a multi-instruction rewrite unless it is a private diamond arm.
    std::unordered_set<size_t> entries;
    std::unordered_map<std::string, size_t> references;
    for (const auto &[label, info] : labels)
        entries.insert(info.first);
    bool private_slots = !object;
    for (const auto &op : inc) {
        ++references[op.op1.op];
        if (op.instruction == LEA || op.instruction == STACK_LOAD ||
            op.instruction == STACK_STORE || op.instruction == STACK_SUB)
            private_slots = false;
    }
    auto local_int = [&](const Operand &op) {
        return op.op.find('.') == std::string::npos && isVariable(op.op) &&
               getVariable(op.op).type == VarType::VAR_INTEGER &&
               vars.contains(name + "." + op.op);
    };
    auto plain_range = [&](size_t first, size_t last) {
        for (size_t i = first; i <= last; ++i)
            if (entries.contains(i)) return false;
        return true;
    };
    std::vector<bool> omit(inc.size());
    // A separate module receives values in its own named slots. Private
    // non-address-taken integers other than the CALL result cannot change.
    if (private_slots) {
        for (size_t i = 0; i < inc.size(); ++i) {
            if (inc[i].instruction != CALL || inc[i].op1.op.find('.') == std::string::npos ||
                inc[i].op1.op.starts_with(name + "."))
                continue;
            size_t first = i;
            while (first && inc[first-1].instruction == MOV &&
                   inc[first-1].op1.op.find('.') != std::string::npos &&
                   !inc[first-1].op1.op.starts_with(name + "."))
                --first;
            for (size_t j = i + 1; first && j < inc.size(); ++j) {
                const auto &save = inc[--first];
                if (save.instruction != PUSH || inc[j].instruction != POP ||
                    save.op1.op != inc[j].op1.op || !plain_range(first+1, j))
                    break;
                if (save.op1.op != "rax" && local_int(save.op1))
                    omit[first] = omit[j] = true;
            }
        }
    }
    // In a private root, a balanced local save/restore is also redundant
    // when the slot has no later consumers, including on loop back edges.
    // Include the called procedure in the scan. Reject other stack users.
    if (private_slots) {
        for (size_t i = 0; i < inc.size(); ++i) {
            if (inc[i].instruction != CALL || !labels.contains(inc[i].op1.op)) continue;
            if (std::any_of(labels.begin(), labels.end(), [&](const auto &l) {
                    return l.second.second && l.second.first <= i;
                })) continue;
            for (size_t k = 1; k <= i && i+k < inc.size(); ++k) {
                const auto &save = inc[i-k];
                const auto &slot = save.op1.op;
                if (save.instruction != PUSH || inc[i+k].instruction != POP ||
                    inc[i+k].op1.op != slot || !plain_range(i-k+1, i+k)) break;
                if (!local_int(save.op1) || slot == "rax") continue;
                bool used = false;
                std::vector<size_t> pending{i+k+1};
                std::unordered_set<size_t> seen;
                while (!pending.empty() && !used) {
                    const auto j = pending.back();
                    pending.pop_back();
                    if (j >= inc.size() || !seen.insert(j).second) continue;
                    const auto code = inc[j].instruction;
                    if (code == RET) continue;
                    if (code != JMP && code != DONE && code != EXIT)
                        pending.push_back(j+1);
                    if ((code >= JMP && code <= JB) || (code >= JAE && code <= JNS) || code == CALL) {
                        const auto target = labels.find(inc[j].op1.op);
                        if (target != labels.end()) pending.push_back(target->second.first);
                        else if (code != CALL) used = true;
                    }
                    if (omit[j] || j == i-k || j == i+k) continue;
                    const auto &op = inc[j];
                    auto reads = [&](const Operand &arg) {
                        return arg.op == slot || arg.op == name + "." + slot;
                    };
                    if ((op.instruction == MOV || op.instruction == RETURN) &&
                        reads(op.op1) && !reads(op.op2) && !reads(op.op3)) {
                        pending.pop_back(); // This definition kills the incoming value.
                        continue;
                    }
                    if (reads(op.op2) || reads(op.op3) ||
                        std::any_of(op.vop.begin(), op.vop.end(), reads) ||
                        (reads(op.op1) && op.instruction != MOV && op.instruction != RETURN))
                        used = true;
                }
                if (!used) omit[i-k] = omit[i+k] = true;
            }
        }
    }
    // Pack consecutive, balanced scalar saves immediately surrounding an
    // MXVM procedure call. Preserve reverse restore order. Values are raw
    // 64-bit words, including doubles. Leave indexed VM stack frames alone.
    struct SpillGroup { size_t count = 0; bool restore = false; };
    std::unordered_map<size_t, SpillGroup> groups;
    if (std::none_of(inc.begin(), inc.end(), [](const Instruction &op) {
            return op.instruction == STACK_LOAD || op.instruction == STACK_STORE ||
                   op.instruction == STACK_SUB;
        })) {
        for (size_t i = 0; i < inc.size(); ++i) {
            if (inc[i].instruction != CALL || !labels.contains(inc[i].op1.op)) continue;
            size_t count = 0;
            while (count < 62 && count < i && i+count+1 < inc.size()) {
                const size_t left = i-count-1, right = i+count+1;
                const auto &slot = inc[left].op1;
                if (omit[left] || omit[right] || inc[left].instruction != PUSH ||
                    inc[right].instruction != POP || slot.op != inc[right].op1.op ||
                    !plain_range(left+1, right) || slot.op.find('.') != std::string::npos ||
                    !vars.contains(name + "." + slot.op)) break;
                const auto type = getVariable(slot.op).type;
                if (type != VarType::VAR_INTEGER && type != VarType::VAR_FLOAT) break;
                ++count;
            }
            if (count >= 2) {
                groups[i-count] = {count, false};
                groups[i+1] = {count, true};
            }
        }
    }
    bool done_found = false;
    for (size_t pc = 0; pc < inc.size(); ++pc) {
        const Instruction &instruction = inc[pc];
        for (const auto &[label, info] : labels) {
            if (info.first != static_cast<uint64_t>(pc))
                continue;
            if (info.second) {
                out << "\t.globl " << getPlatformSymbolName(name + "_" + label) << "\n"
                    << getPlatformSymbolName(name + "_" + label) << ":\n";
                emit_prologue(out);
            } else {
                out << "." << label << ":\n";
            }
        }

        if (omit[pc]) continue;
        if (instruction.instruction == DONE && pc && inc[pc-1].instruction == EXIT &&
            !entries.contains(pc)) {
            done_found = true;
            continue;
        }
        // Collapse a single-entry branch diamond assigning opposite booleans.
        if (pc + 4 < inc.size() && (instruction.instruction == JE || instruction.instruction == JNE) &&
            inc[pc+1].instruction == MOV && inc[pc+2].instruction == JMP &&
            inc[pc+3].instruction == MOV && plain_range(pc+1, pc+2)) {
            const auto &a = inc[pc+1], &b = inc[pc+3];
            const auto arm = labels.find(instruction.op1.op);
            const auto end = labels.find(inc[pc+2].op1.op);
            if (arm != labels.end() && arm->second.first == pc+3 && !arm->second.second &&
                references[arm->first] == 1 && end != labels.end() && end->second.first == pc+4 &&
                a.op1.op == b.op1.op && local_int(a.op1) &&
                ((a.op2.op == "0" && b.op2.op == "1") || (a.op2.op == "1" && b.op2.op == "0")) &&
                std::count_if(labels.begin(), labels.end(), [&](const auto &item) {
                    return item.second.first == pc+3;
                }) == 1) {
                const bool eq = (instruction.instruction == JE) == (b.op2.op == "1");
                out << "\tcset x0, " << (eq ? "eq" : "ne") << "\n";
                emit_store(*this, out, "x0", a.op1);
                pc += 3;
                continue;
            }
        }
        // t = n; t /= k; q = t; t = n; t %= k. The quotient
        // remains in x0 across the two stores (only x16 is scratch).
        if (pc + 4 < inc.size() && instruction.instruction == MOV &&
            inc[pc+1].instruction == DIV && inc[pc+2].instruction == MOV &&
            inc[pc+3].instruction == MOV && inc[pc+4].instruction == MOD &&
            plain_range(pc+1, pc+4)) {
            const auto &t = instruction.op1, &n = instruction.op2;
            const auto &div = inc[pc+1], &q = inc[pc+2], &reload = inc[pc+3], &mod = inc[pc+4];
            if (local_int(t) && local_int(n) && local_int(q.op1) &&
                n.op != t.op && n.op != q.op1.op && div.op1.op == t.op &&
                q.op2.op == t.op && reload.op1.op == t.op && reload.op2.op == n.op &&
                mod.op1.op == t.op && div.op3.op.empty() && mod.op3.op.empty() &&
                div.op2.type == OperandType::OP_CONSTANT && div.op2.op == mod.op2.op) {
                emit_load(*this, out, "x2", n);
                emit_load(*this, out, "x1", div.op2);
                out << "\tsdiv x0, x2, x1\n";
                emit_store(*this, out, "x0", q.op1);
                out << "\tmsub x0, x0, x1, x2\n";
                emit_store(*this, out, "x0", t);
                pc += 4;
                continue;
            }
        }
        if (auto group = groups.find(pc); group != groups.end()) {
            const auto [count, restore] = group->second;
            const size_t bytes = (count*8 + 15) & ~size_t(15);
            // Layout follows pop order. Fold allocation into the first STP
            // and release into the last LDP when there is a single pair.
            if (!restore && count > 2) adjust_stack(out, "sub", bytes);
            for (size_t k = 0; k < count;) {
                const bool pair = count-k >= 2;
                const size_t offset = (restore ? k : count-k-(pair ? 2 : 1))*8;
                const auto &first = inc[pc+k].op1;
                if (restore) {
                    if (count == 2) out << "\tldp x1, x0, [sp], #16\n";
                    else out << (pair ? "\tldp x1, x0" : "\tldr x0") << ", [sp, #" << offset << "]\n";
                    emit_store(*this, out, pair ? "x1" : "x0", first);
                    if (pair) emit_store(*this, out, "x0", inc[pc+k+1].op1);
                } else {
                    emit_load(*this, out, "x0", first);
                    if (pair) emit_load(*this, out, "x1", inc[pc+k+1].op1);
                    if (count == 2) out << "\tstp x1, x0, [sp, #-16]!\n";
                    else out << (pair ? "\tstp x1, x0" : "\tstr x0") << ", [sp, #" << offset << "]\n";
                }
                k += pair ? 2 : 1;
            }
            if (restore && count > 2) adjust_stack(out, "add", bytes);
            pc += count-1;
            continue;
        }
        switch (instruction.instruction) {
        case MOV:
            if (!isVariable(instruction.op1.op))
                throw mx::Exception("ARM64: MOV destination must be a variable");
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                if (!isVariable(instruction.op2.op) || getVariable(instruction.op2.op).type == VarType::VAR_FLOAT)
                    emit_float_load(*this, out, "d0", instruction.op2);
                else {
                    emit_load(*this, out, "x0", instruction.op2);
                    out << "\tscvtf d0, x0\n";
                }
                emit_float_store(*this, out, "d0", instruction.op1);
                break;
            }
            if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op2);
                out << "\tfcvtzs x0, d0\n";
            } else if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_STRING)
                emit_load(*this, out, "x0", instruction.op2, true);
            else
                emit_load(*this, out, "x0", instruction.op2);
            emit_store(*this, out, "x0", instruction.op1);
            break;
        case ADD:
        case SUB:
        case MUL:
        case AND:
        case OR:
        case XOR: {
            const Operand &lhs = instruction.op3.op.empty() ? instruction.op1 : instruction.op2;
            const Operand &rhs = instruction.op3.op.empty() ? instruction.op2 : instruction.op3;
            const Operand &dst = instruction.op3.op.empty() ? instruction.op1 : instruction.op1;
            if (isVariable(dst.op) && getVariable(dst.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", lhs);
                emit_float_load(*this, out, "d1", rhs);
                const char *op = instruction.instruction == ADD ? "fadd" : instruction.instruction == SUB ? "fsub" :
                                 instruction.instruction == MUL ? "fmul" : instruction.instruction == DIV ? "fdiv" : nullptr;
                if (op == nullptr)
                    throw mx::Exception("ARM64: bitwise operation requires an integer destination");
                out << "\t" << op << " d0, d0, d1\n";
                emit_float_store(*this, out, "d0", dst);
            } else {
                emit_load(*this, out, "x0", lhs);
                if ((instruction.instruction == ADD || instruction.instruction == SUB) &&
                    rhs.type == OperandType::OP_CONSTANT && !isVariable(rhs.op)) {
                    const auto amount = std::stoll(rhs.op, nullptr, 0);
                    if (amount >= 0 && amount <= 4095) {
                        out << (instruction.instruction == ADD ? "\tadd" : "\tsub")
                            << " x0, x0, #" << amount << "\n";
                        emit_store(*this, out, "x0", dst);
                        break;
                    }
                }
                emit_load(*this, out, "x1", rhs);
                const char *op = instruction.instruction == ADD ? "add" : instruction.instruction == SUB ? "sub" :
                                 instruction.instruction == MUL ? "mul" : instruction.instruction == AND ? "and" :
                                 instruction.instruction == OR ? "orr" : "eor";
                out << "\t" << op << " x0, x0, x1\n";
                emit_store(*this, out, "x0", dst);
            }
            break;
        }
        case NEG:
            emit_load(*this, out, "x0", instruction.op1);
            out << "\tneg x0, x0\n";
            emit_store(*this, out, "x0", instruction.op1);
            break;
        case NOT:
            emit_load(*this, out, "x0", instruction.op1);
            out << "\tcmp x0, #0\n\tcset x0, eq\n";
            emit_store(*this, out, "x0", instruction.op1);
            break;
        case PRINT:
        case STRING_PRINT: {
            std::vector<Operand> args;
            if (!instruction.op2.op.empty()) args.push_back(instruction.op2);
            if (!instruction.op3.op.empty()) args.push_back(instruction.op3);
            for (const Operand &arg : instruction.vop) if (!arg.op.empty()) args.push_back(arg);
            // Darwin ARM64 passes variadic arguments on the stack.
            const size_t stack_bytes = (args.size() * 8 + 15) & ~size_t(15);
            if (stack_bytes != 0) {
                adjust_stack(out, "sub", stack_bytes);
                for (size_t i = 0; i < args.size(); ++i) {
                    if (isVariable(args[i].op) && getVariable(args[i].op).type == VarType::VAR_FLOAT) {
                        emit_float_load(*this, out, "d0", args[i]);
                        out << "\tstr d0, [sp, #" << i * 8 << "]\n";
                    } else {
                        emit_load(*this, out, "x17", args[i]);
                        out << "\tstr x17, [sp, #" << i * 8 << "]\n";
                    }
                }
            }
            emit_load(*this, out, "x0", instruction.op1, true);
            out << "\tbl _printf\n";
            if (stack_bytes != 0) {
                adjust_stack(out, "add", stack_bytes);
            }
            break;
        }
        case DIV:
        case MOD:
            if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op3.op.empty() ? instruction.op1 : instruction.op2);
                emit_float_load(*this, out, "d1", instruction.op3.op.empty() ? instruction.op2 : instruction.op3);
                if (instruction.instruction == MOD)
                    throw mx::Exception("ARM64: floating-point modulo is not supported");
                out << "\tfdiv d0, d0, d1\n";
                emit_float_store(*this, out, "d0", instruction.op1);
            } else {
                emit_load(*this, out, "x0", instruction.op3.op.empty() ? instruction.op1 : instruction.op2);
                emit_load(*this, out, "x1", instruction.op3.op.empty() ? instruction.op2 : instruction.op3);
                if (instruction.instruction == MOD)
                    out << "\tmov x2, x0\n";
                out << "\tsdiv x0, x0, x1\n";
                if (instruction.instruction == MOD)
                    out << "\tmsub x0, x0, x1, x2\n";
                emit_store(*this, out, "x0", instruction.op1);
            }
            break;
        case CMP:
            if ((isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) ||
                (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_FLOAT)) {
                emit_float_load(*this, out, "d0", instruction.op1);
                emit_float_load(*this, out, "d1", instruction.op2);
                out << "\tfcmp d0, d1\n";
            } else {
                emit_load(*this, out, "x0", instruction.op1);
                if (!needs_parity && instruction.op2.type == OperandType::OP_CONSTANT &&
                    !isVariable(instruction.op2.op)) {
                    const auto immediate = std::stoll(instruction.op2.op, nullptr, 0);
                    if (immediate >= 0 && immediate <= 4095) {
                        out << "\tcmp x0, #" << immediate << "\n";
                        break;
                    }
                }
                emit_load(*this, out, "x1", instruction.op2);
                out << "\tcmp x0, x1\n";
                if (!needs_parity)
                    break;
                // Keep the x86 parity-flag equivalent in x19 for JP/JNP.
                // ARM has no parity flag, so calculate parity of the low byte
                // of the subtraction result explicitly.
                out << "\tsub x17, x0, x1\n\tand x17, x17, #255\n"
                    << "\teor x17, x17, x17, lsr #4\n\teor x17, x17, x17, lsr #2\n"
                    << "\teor x17, x17, x17, lsr #1\n\tand x19, x17, #1\n";
            }
            break;
        case FCMP:
            emit_float_load(*this, out, "d0", instruction.op1);
            emit_float_load(*this, out, "d1", instruction.op2);
            out << "\tfcmp d0, d1\n";
            break;
        case JMP:
            out << "\tb ." << instruction.op1.op << "\n";
            break;
        case JE:
        case JZ:
            out << "\tb.eq ." << instruction.op1.op << "\n";
            break;
        case JNE:
        case JNZ:
            out << "\tb.ne ." << instruction.op1.op << "\n";
            break;
        case JL: out << "\tb.lt ." << instruction.op1.op << "\n"; break;
        case JLE: out << "\tb.le ." << instruction.op1.op << "\n"; break;
        case JG: out << "\tb.gt ." << instruction.op1.op << "\n"; break;
        case JGE: out << "\tb.ge ." << instruction.op1.op << "\n"; break;
        case JA: out << "\tb.hi ." << instruction.op1.op << "\n"; break;
        case JAE: out << "\tb.hs ." << instruction.op1.op << "\n"; break;
        case JB: out << "\tb.lo ." << instruction.op1.op << "\n"; break;
        case JBE: out << "\tb.ls ." << instruction.op1.op << "\n"; break;
        case JC: out << "\tb.cs ." << instruction.op1.op << "\n"; break;
        case JNC: out << "\tb.cc ." << instruction.op1.op << "\n"; break;
        case JO: out << "\tb.vs ." << instruction.op1.op << "\n"; break;
        case JNO: out << "\tb.vc ." << instruction.op1.op << "\n"; break;
        case JS: out << "\tb.mi ." << instruction.op1.op << "\n"; break;
        case JNS: out << "\tb.pl ." << instruction.op1.op << "\n"; break;
        case JP: out << "\tcbz x19, ." << instruction.op1.op << "\n"; break;
        case JNP: out << "\tcbnz x19, ." << instruction.op1.op << "\n"; break;
        case CALL:
            if (!isFunctionValid(instruction.op1.op))
                throw mx::Exception("ARM64: function not found: " + instruction.op1.op);
            out << "\tbl " << getPlatformSymbolName(getMangledName(instruction.op1)) << "\n";
            emit_call_result(out, native::find_mxvk_signature(instruction.op1.op));
            if (isVariable("rax")) {
                Operand result;
                result.op = "rax";
                if (getVariable("rax").type == VarType::VAR_FLOAT) {
                    emit_float_store(*this, out, "d0", result);
                } else {
                    emit_store(*this, out, "x0", result);
                }
            }
            break;
        case INVOKE: {
            const auto &name = instruction.op1.op;
            if (name.empty())
                throw mx::Exception("ARM64: invoke requires a function name");
            const auto *mxvk = native::find_mxvk_signature(name);
            std::vector<Operand> args;
            if (!instruction.op2.op.empty()) args.push_back(instruction.op2);
            if (!instruction.op3.op.empty()) args.push_back(instruction.op3);
            for (const Operand &arg : instruction.vop) if (!arg.op.empty()) args.push_back(arg);
            struct StackArgument {
                const Operand &operand;
                native::MxvkParameter parameter;
                size_t offset;
            };
            std::vector<StackArgument> stack_args;
            size_t integer_register = 0;
            size_t float_register = 0;
            size_t stack_size = 0;
            for (size_t index = 0; index < args.size(); ++index) {
                const Operand &arg = args[index];
                native::MxvkParameter parameter{
                    isVariable(arg.op) && getVariable(arg.op).type == VarType::VAR_FLOAT
                        ? RealType::double_precision : RealType::none, 8};
                if (mxvk && index < mxvk->parameters.size())
                    parameter = mxvk->parameters[index];
                const bool floating = parameter.real != RealType::none;
                if (floating && float_register < 8) {
                    emit_float_argument(*this, out, float_register++, arg, parameter.real);
                } else if (!floating && integer_register < 8) {
                    emit_integer_argument(*this, out, "x" + std::to_string(integer_register++), arg);
                } else {
                    // Darwin packs fixed stack arguments at their natural size and alignment.
                    stack_size = (stack_size + parameter.size - 1) & ~(parameter.size - 1);
                    stack_args.push_back({arg, parameter, stack_size});
                    stack_size += parameter.size;
                }
            }
            const size_t stack_bytes = (stack_size + 15) & ~size_t(15);
            if (stack_bytes != 0) {
                adjust_stack(out, "sub", stack_bytes);
                for (const auto &arg : stack_args) {
                    if (arg.parameter.real != RealType::none) {
                        emit_float_argument(*this, out, 16, arg.operand, arg.parameter.real);
                        out << "\tstr " << (arg.parameter.real == RealType::single ? "s16" : "d16");
                    } else {
                        emit_integer_argument(*this, out, "x17", arg.operand);
                        out << "\tstr " << (arg.parameter.size == 4 ? "w17" : "x17");
                    }
                    out << ", [sp, #" << arg.offset << "]\n";
                }
            }
            if (name == "abs" && args.size() == 1 && integer_register == 1) {
                out << "\tcmp x0, #0\n\tcneg x0, x0, lt\n";
                break;
            }
            out << "\tbl " << getPlatformSymbolName(name == "abs" ? "llabs" : name) << "\n";
            emit_call_result(out, mxvk);
            if (stack_bytes != 0) {
                adjust_stack(out, "add", stack_bytes);
            }
            break;
        }
        case TO_INT:
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_INTEGER)
                throw mx::Exception("ARM64: to_int destination must be an integer variable");
            if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op2);
                out << "\tfcvtzs x0, d0\n";
            } else if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_STRING) {
                emit_load(*this, out, "x0", instruction.op2, true);
                out << "\tbl _atol\n";
            } else {
                emit_load(*this, out, "x0", instruction.op2);
            }
            emit_store(*this, out, "x0", instruction.op1);
            break;
        case TO_FLOAT:
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_FLOAT)
                throw mx::Exception("ARM64: to_float destination must be a float variable");
            if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op2);
            } else if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_STRING) {
                emit_load(*this, out, "x0", instruction.op2, true);
                out << "\tbl _atof\n";
            } else {
                if (!isVariable(instruction.op2.op)) emit_float_load(*this, out, "d0", instruction.op2);
                else {
                    emit_load(*this, out, "x0", instruction.op2);
                    out << "\tscvtf d0, x0\n";
                }
            }
            emit_float_store(*this, out, "d0", instruction.op1);
            break;
        case RETURN:
            if (!isVariable(instruction.op1.op)) throw mx::Exception("ARM64: return value must be a variable");
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT)
                emit_float_store(*this, out, "d0", instruction.op1);
            else if (getVariable(instruction.op1.op).type == VarType::VAR_BYTE)
                emit_store(*this, out, "w0", instruction.op1);
            else
                emit_store(*this, out, "x0", instruction.op1);
            break;
        case RET:
            if (isVariable("rax")) {
                Operand result;
                result.op = "rax";
                if (getVariable("rax").type == VarType::VAR_FLOAT)
                    emit_float_load(*this, out, "d0", result);
                else
                    emit_load(*this, out, "x0", result);
            }
            emit_epilogue(out);
            break;
        case DONE:
            if (!object && uses_std_module)
                out << "\tbl _free_program_args\n";
            out << "\tmov x0, #0\n";
            done_found = true;
            emit_epilogue(out);
            break;
        case EXIT:
            if (!object && uses_std_module) {
                emit_load(*this, out, "x19", instruction.op1);
                out << "\tbl _free_program_args\n\tmov x0, x19\n";
            } else {
                emit_load(*this, out, "x0", instruction.op1);
            }
            out << "\tbl _exit\n";
            break;
        case ALLOC:
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_POINTER)
                throw mx::Exception("ARM64: alloc destination must be a pointer variable");
            if (!instruction.op3.op.empty()) emit_load(*this, out, "x0", instruction.op3);
            else emit_imm(out, "x0", "1");
            if (!instruction.op2.op.empty()) emit_load(*this, out, "x1", instruction.op2);
            else emit_imm(out, "x1", "8");
            out << "\tbl _calloc\n";
            emit_store(*this, out, "x0", instruction.op1);
            break;
        case REALLOC: {
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_POINTER)
                throw mx::Exception("ARM64: realloc destination must be a pointer variable");
            emit_load(*this, out, "x0", instruction.op1);
            if (!instruction.op3.op.empty()) emit_load(*this, out, "x1", instruction.op3);
            else emit_imm(out, "x1", "1");
            if (!instruction.op2.op.empty()) emit_load(*this, out, "x2", instruction.op2);
            else emit_imm(out, "x2", "8");
            const auto done = ".arm64_realloc_done_" + std::to_string(pc);
            const auto zero = ".arm64_realloc_zero_" + std::to_string(pc);
            out << "\tcmp x2, #0\n\tb.le " << done << "\n";
            out << "\tcmp x1, #0\n\tb.lt " << done << "\n\tb.eq " << zero << "\n";
            out << "\tumulh x3, x1, x2\n\tcbnz x3, " << done << "\n";
            out << "\tmul x1, x1, x2\n\ttbnz x1, #63, " << done << "\n";
            out << "\tbl _realloc\n\tcbz x0, " << done << "\n";
            emit_store(*this, out, "x0", instruction.op1);
            out << "\tb " << done << "\n" << zero << ":\n\tbl _free\n";
            emit_store(*this, out, "xzr", instruction.op1);
            out << done << ":\n";
            break;
        }
        case FREE:
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_POINTER)
                throw mx::Exception("ARM64: free requires a pointer variable");
            emit_load(*this, out, "x0", instruction.op1);
            out << "\tcbz x0, .arm64_free_done_" << pc << "\n\tbl _free\n.arm64_free_done_" << pc << ":\n";
            emit_store(*this, out, "xzr", instruction.op1);
            break;
        case LOAD: {
            if (!isVariable(instruction.op1.op) || !isVariable(instruction.op2.op))
                throw mx::Exception("ARM64: load requires destination and pointer operands");
            if (getVariable(instruction.op2.op).type == VarType::VAR_STRING)
                emit_load(*this, out, "x0", instruction.op2, true);
            else
                emit_load(*this, out, "x0", instruction.op2);
            if (!instruction.op3.op.empty()) emit_load(*this, out, "x1", instruction.op3);
            else emit_imm(out, "x1", "0");
            const Operand *stride = instruction.vop.empty() || instruction.vop[0].op.empty() ? nullptr : &instruction.vop[0];
            if (stride == nullptr) out << "\tadd x0, x0, x1, lsl #3\n";
            else if (!isVariable(stride->op) && stride_shift(*stride) != 99) out << "\tadd x0, x0, x1, lsl #" << stride_shift(*stride) << "\n";
            else { emit_load(*this, out, "x2", *stride); out << "\tmul x1, x1, x2\n\tadd x0, x0, x1\n"; }
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                out << "\tldr d0, [x0]\n";
                emit_float_store(*this, out, "d0", instruction.op1);
            } else {
                if (getVariable(instruction.op1.op).type == VarType::VAR_BYTE) out << "\tldrb w2, [x0]\n";
                else out << "\tldr x2, [x0]\n";
                emit_store(*this, out, "x2", instruction.op1);
            }
            break;
        }
        case STORE: {
            if (!isVariable(instruction.op2.op))
                throw mx::Exception("ARM64: store requires a pointer destination");
            if (getVariable(instruction.op2.op).type == VarType::VAR_STRING)
                emit_load(*this, out, "x0", instruction.op2, true);
            else emit_load(*this, out, "x0", instruction.op2);
            if (!instruction.op3.op.empty()) emit_load(*this, out, "x1", instruction.op3);
            else emit_imm(out, "x1", "0");
            const Operand *stride = instruction.vop.empty() || instruction.vop[0].op.empty() ? nullptr : &instruction.vop[0];
            if (stride == nullptr) out << "\tadd x0, x0, x1, lsl #3\n";
            else if (!isVariable(stride->op) && stride_shift(*stride) != 99) out << "\tadd x0, x0, x1, lsl #" << stride_shift(*stride) << "\n";
            else { emit_load(*this, out, "x3", *stride); out << "\tmul x1, x1, x3\n\tadd x0, x0, x1\n"; }
            if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op1);
                out << "\tstr d0, [x0]\n";
            } else {
                if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_STRING)
                    emit_load(*this, out, "x2", instruction.op1, true);
                else emit_load(*this, out, "x2", instruction.op1);
                if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_BYTE)
                    out << "\tstrb w2, [x0]\n";
                else out << "\tstr x2, [x0]\n";
            }
            break;
        }
        case PUSH:
            if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op1);
                out << "\tstr d0, [sp, #-16]!\n";
            } else {
                emit_load(*this, out, "x0", instruction.op1, isVariable(instruction.op1.op) &&
                         getVariable(instruction.op1.op).type == VarType::VAR_STRING);
                out << "\tstr x0, [sp, #-16]!\n";
            }
            break;
        case POP:
            if (!isVariable(instruction.op1.op)) throw mx::Exception("ARM64: pop destination must be a variable");
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                out << "\tldr d0, [sp], #16\n";
                emit_float_store(*this, out, "d0", instruction.op1);
            } else {
                out << "\tldr x0, [sp], #16\n";
                emit_store(*this, out, "x0", instruction.op1);
            }
            break;
        case STACK_LOAD:
            if (!isVariable(instruction.op1.op)) throw mx::Exception("ARM64: stack_load destination must be a variable");
            emit_load(*this, out, "x0", instruction.op2);
            out << "\tlsl x0, x0, #1\n\tldr x1, [sp, x0, lsl #3]\n";
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                out << "\tfmov d0, x1\n";
                emit_float_store(*this, out, "d0", instruction.op1);
            } else emit_store(*this, out, "x1", instruction.op1);
            break;
        case STACK_STORE:
            if (!isVariable(instruction.op1.op)) throw mx::Exception("ARM64: stack_store source must be a variable");
            emit_load(*this, out, "x0", instruction.op2);
            out << "\tlsl x0, x0, #1\n";
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op1);
                out << "\tstr d0, [sp, x0, lsl #3]\n";
            } else {
                emit_load(*this, out, "x1", instruction.op1, getVariable(instruction.op1.op).type == VarType::VAR_STRING);
                out << "\tstr x1, [sp, x0, lsl #3]\n";
            }
            break;
        case STACK_SUB:
            if (!instruction.op1.op.empty()) emit_load(*this, out, "x0", instruction.op1);
            else emit_imm(out, "x0", "1");
            out << "\tlsl x0, x0, #4\n\tadd sp, sp, x0\n";
            break;
        case GETLINE: {
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_STRING ||
                getVariable(instruction.op1.op).var_value.buffer_size == 0)
                throw mx::Exception("ARM64: getline destination must be a string buffer variable");
            const std::string skip = ".arm64_getline_done_" + std::to_string(pc);
            emit_load(*this, out, "x0", instruction.op1, true);
            emit_imm(out, "x1", std::to_string(getVariable(instruction.op1.op).var_value.buffer_size));
            out << "\tadrp x16, ___stdinp@GOTPAGE\n\tldr x16, [x16, ___stdinp@GOTPAGEOFF]\n";
            out << "\tldr x2, [x16]\n\tbl _fgets\n\tcbz x0, " << skip << "\n";
            out << "\tbl _strlen\n\tcbz x0, " << skip << "\n\tsub x2, x0, #1\n";
            emit_load(*this, out, "x1", instruction.op1, true);
            out << "\tldrb w3, [x1, x2]\n\tcmp w3, #10\n\tb.ne " << skip
                << "\n\tstrb wzr, [x1, x2]\n" << skip << ":\n";
            break;
        }
        case LEA:
            emit_load(*this, out, "x0", instruction.op2, true);
            emit_store(*this, out, "x0", instruction.op1);
            break;
        default:
            throw mx::Exception("ARM64: unsupported instruction " + std::to_string(static_cast<unsigned>(instruction.instruction)) +
                                "; use --target macos for the existing x86-64 backend");
        }
    }

    if (!object && !done_found)
        throw mx::Exception("Program missing done to signal completion.");
    std::ostringstream allocated;
    allocate_local_registers(allocated, out.str(), aligned);
    finish_arm64(output, allocated.str(), private_slots, name);
    std::cout << Col("MXVM: Compiled: ", mx::Color::BRIGHT_BLUE) << name << ".s"
              << Col(" platform: ", mx::Color::BRIGHT_CYAN) << "macOS ARM64\n";
}

} // namespace mxvm
