// Textual LLVM IR backend for 64-bit targets. Each MXVM call entry becomes
// a function. A branch can reach any block in the same unit, including a
// shared error exit outside the lexical bounds of the calling function.
#include "icode_gen_llvm.hpp"
#include "native_math.hpp"
#include "native_return_moves.hpp"
#include "native_signatures.hpp"

#include <bit>
#include <charconv>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace mxvm {
namespace {
using std::string;
using std::to_string;

struct Value {
    string type, id;
    string typed() const { return type + " " + id; }
};

string floating(double number) {
    std::ostringstream out;
    out << "0x" << std::hex << std::setw(16) << std::setfill('0') << std::bit_cast<uint64_t>(number);
    return out.str();
}

string escape(std::string_view text) {
    std::ostringstream out;
    for (unsigned char c : text) {
        if (c >= 32 && c <= 126 && c != '"' && c != '\\')
            out << c;
        else
            out << '\\' << std::hex << std::setw(2) << std::setfill('0') << unsigned(c);
    }
    return out.str();
}

string type_of(VarType type) {
    switch (type) {
    case VarType::VAR_INTEGER: return "i64";
    case VarType::VAR_BYTE: return "i8";
    case VarType::VAR_FLOAT: return "double";
    case VarType::VAR_STRING: case VarType::VAR_POINTER: case VarType::VAR_EXTERN: return "ptr";
    default: throw std::runtime_error("LLVM: unsupported storage type");
    }
}

struct Signature {
    string result;
    std::vector<string> args;
    bool variadic = false;

    string parameters() const {
        string list;
        for (const auto &arg : args) list += (list.empty() ? "" : ", ") + arg;
        if (variadic) list += ", ...";
        return "(" + list + ")";
    }
};

// libc functions don't appear in the MXVM module signature table.
const std::map<string, Signature> libc = {
    {"printf", {"i32", {"ptr"}, true}}, {"fprintf", {"i32", {"ptr","ptr"}, true}},
    {"snprintf", {"i32", {"ptr","i64","ptr"}, true}},
    {"puts", {"i32", {"ptr"}}}, {"putchar", {"i32", {"i32"}}},
    {"fputs", {"i32", {"ptr","ptr"}}}, {"fputc", {"i32", {"i32","ptr"}}},
    {"fopen", {"ptr", {"ptr","ptr"}}}, {"fgets", {"ptr", {"ptr","i32","ptr"}}},
    {"fclose", {"i32", {"ptr"}}}, {"fgetc", {"i32", {"ptr"}}},
    {"fflush", {"i32", {"ptr"}}}, {"feof", {"i32", {"ptr"}}}, {"ferror", {"i32", {"ptr"}}},
    {"fread", {"i64", {"ptr","i64","i64","ptr"}}}, {"fwrite", {"i64", {"ptr","i64","i64","ptr"}}},
    {"rewind", {"void", {"ptr"}}}, {"clearerr", {"void", {"ptr"}}},
    {"perror", {"void", {"ptr"}}}, {"remove", {"i32", {"ptr"}}}, {"rename", {"i32", {"ptr","ptr"}}},
    {"malloc", {"ptr", {"i64"}}}, {"calloc", {"ptr", {"i64","i64"}}},
    {"realloc", {"ptr", {"ptr","i64"}}}, {"free", {"void", {"ptr"}}},
    {"memcpy", {"ptr", {"ptr","ptr","i64"}}}, {"memmove", {"ptr", {"ptr","ptr","i64"}}},
    {"memset", {"ptr", {"ptr","i32","i64"}}}, {"memcmp", {"i32", {"ptr","ptr","i64"}}},
    {"strlen", {"i64", {"ptr"}}}, {"strcmp", {"i32", {"ptr","ptr"}}},
    {"strncmp", {"i32", {"ptr","ptr","i64"}}}, {"strcspn", {"i64", {"ptr","ptr"}}},
    {"strncpy", {"ptr", {"ptr","ptr","i64"}}}, {"strncat", {"ptr", {"ptr","ptr","i64"}}},
    {"strdup", {"ptr", {"ptr"}}}, {"atoi", {"i32", {"ptr"}}}, {"atoll", {"i64", {"ptr"}}},
    {"atof", {"double", {"ptr"}}}, {"strtod", {"double", {"ptr","ptr"}}},
    {"strtoll", {"i64", {"ptr","ptr","i32"}}}, {"abs", {"i32", {"i32"}}},
    {"llabs", {"i64", {"i64"}}}, {"rand", {"i32", {}}}, {"srand", {"void", {"i32"}}},
    {"toupper", {"i32", {"i32"}}}, {"tolower", {"i32", {"i32"}}},
    {"isalpha", {"i32", {"i32"}}}, {"isdigit", {"i32", {"i32"}}}, {"isspace", {"i32", {"i32"}}},
    {"getenv", {"ptr", {"ptr"}}}, {"system", {"i32", {"ptr"}}}, {"time", {"i64", {"ptr"}}},
    {"exit", {"void", {"i32"}}}, {"__acrt_iob_func", {"ptr", {"i32"}}}
};

class Emitter {
    Program &root;
    Platform platform;
    std::map<string, Program *> units;
    std::map<string, const Variable *> variables;
    std::map<string, string> declarations;
    std::map<string, string> literals;
    std::set<string> managed;
    native::ReturnMoves returns;
    std::ostringstream data, body;
    unsigned next_id = 0;
    Program *unit = nullptr;
    bool uses_std = false;
    bool uses_stack = false;

    string abi_type(std::string_view type) const {
        if (type.find('*') != string::npos) return "ptr";
        const auto start = type.find_first_not_of(" (");
        if (start == std::string_view::npos) throw std::runtime_error("LLVM: missing ABI type");
        type.remove_prefix(start);
        if (type.starts_with("unsigned ")) type.remove_prefix(9);
        if (type.starts_with("long long") || type.starts_with("uint64_t") ||
            type.starts_with("int64_t") || type.starts_with("size_t")) return "i64";
        if (type.starts_with("long")) return platform == Platform::WINX64 ? "i32" : "i64";
        if (type.starts_with("int")) return "i32";
        if (type.starts_with("float")) return "float";
        if (type.starts_with("double")) return "double";
        if (type.starts_with("void")) return "void";
        throw std::runtime_error("LLVM: unrecognized ABI type " + string(type));
    }

    Signature signature(string &name) const {
        if (const auto it = native::native_signatures.find(name); it != native::native_signatures.end()) {
            const auto &spec = it->second;
            if (spec.link_name) name = spec.link_name;
            Signature sig{abi_type(spec.result), {}};
            std::istringstream args(spec.parameters);
            for (string arg; std::getline(args, arg, ',');) {
                auto type = abi_type(arg);
                if (type != "void") sig.args.push_back(type);
            }
            return sig;
        }
        if (native::c_math_functions.contains(name)) {
            const bool two = name == "pow" || name == "atan2" || name == "fmod" || name == "hypot";
            return {"double", std::vector<string>(two ? 2 : 1, "double")};
        }
        const string word = platform == Platform::WINX64 ? "i32" : "i64";
        if (name == "fseek") return {"i32", {"ptr", word, "i32"}};
        if (name == "ftell" || name == "atol") return {word, {"ptr"}};
        if (auto it = libc.find(name); it != libc.end()) return it->second;
        throw std::runtime_error("LLVM: no native signature for " + name);
    }

    void line(const string &text) { body << "  " << text << '\n'; }

    Value emit(const string &type, const string &expression) {
        const auto id = "%v" + to_string(next_id++);
        line(id + " = " + expression);
        return {type, id};
    }

    Value cast(Value v, const string &type) {
        if (type == v.type) return v;
        if (type == "ptr" && v.type != "i64") return cast(cast(v, "i64"), type);
        if (v.type == "ptr" && type != "i64") return cast(cast(v, "i64"), type);
        string op;
        if (type == "ptr") op = "inttoptr";
        else if (v.type == "ptr") op = "ptrtoint";
        else if (v.type == "double" && type == "float") op = "fptrunc";
        else if (v.type == "float" && type == "double") op = "fpext";
        else if (v.type == "double" || v.type == "float") op = "fptosi";
        else if (type == "double" || type == "float") op = v.type == "i8" ? "uitofp" : "sitofp";
        else if (std::stoi(type.substr(1)) < std::stoi(v.type.substr(1))) op = "trunc";
        else op = v.type == "i32" ? "sext" : "zext";
        return emit(type, op + " " + v.typed() + " to " + type);
    }

    Value load(const string &type, const string &address) {
        return emit(type, "load " + type + ", ptr " + address + ", align 1");
    }

    void store(Value v, const string &address) {
        line("store " + v.typed() + ", ptr " + address + ", align 1");
    }

    Value call(string name, std::vector<Value> values) {
        const auto sig = signature(name);
        if (values.size() < sig.args.size() || (!sig.variadic && values.size() != sig.args.size()))
            throw std::runtime_error("LLVM: wrong argument count for " + name);
        declarations[name] = "declare " + sig.result + " @" + name + sig.parameters();
        string args;
        for (size_t i = 0; i < values.size(); ++i) {
            auto v = values[i];
            if (i < sig.args.size()) v = cast(v, sig.args[i]);
            else if (v.type == "i8") v = cast(v, "i32");
            args += (i ? ", " : "") + v.typed();
        }
        const auto text = "call " + sig.result + " " + (sig.variadic ? sig.parameters() + " " : "") +
                          "@" + name + "(" + args + ")";
        if (sig.result == "void") {
            line(text);
            return {"i64", "0"};
        }
        return emit(sig.result, text);
    }

    string literal(const string &text) {
        if (auto it = literals.find(text); it != literals.end()) return it->second;
        const auto symbol = "@.str." + to_string(literals.size());
        data << symbol << " = private unnamed_addr constant [" << text.size() + 1
             << " x i8] c\"" << escape(text) << "\\00\"\n";
        return literals[text] = symbol;
    }

    static string symbol(const string &key) { return "@\"data." + escape(key) + "\""; }

    string key(const Operand &operand) const {
        return operand.op.find('.') == string::npos ? unit->name + "." + operand.op : operand.op;
    }

    const Variable &variable(const Operand &operand) const {
        auto it = variables.find(key(operand));
        if (it == variables.end()) throw std::runtime_error("LLVM: unknown variable " + operand.op);
        return *it->second;
    }

    Value stream(const string &name) {
        if (platform == Platform::WINX64)
            return call("__acrt_iob_func", {{"i32", name == "stdin" ? "0" : name == "stdout" ? "1" : "2"}});
        const string global = platform == Platform::DARWIN ? "__" + name + "p" : name;
        declarations[global] = "@" + global + " = external global ptr";
        return load("ptr", "@" + global);
    }

    Value read(const Operand &operand) {
        const auto &s = operand.op;
        if (auto it = variables.find(key(operand)); it != variables.end()) {
            const auto &v = *it->second;
            if (v.type == VarType::VAR_EXTERN) return stream(s.substr(s.rfind('.') + 1));
            if (v.type == VarType::VAR_STRING && v.var_value.buffer_size)
                return {"ptr", symbol(it->first)};
            return load(type_of(v.type), symbol(it->first));
        }
        if (s == "stdin" || s == "stdout" || s == "stderr") return stream(s);
        if (s == "null" || s == "NULL") return {"ptr", "null"};
        if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
            return {"ptr", literal(s.substr(1, s.size() - 2))};
        int64_t integer;
        auto end = s.data() + s.size();
        if (s.starts_with("0x") || s.starts_with("0X")) {
            uint64_t bits;
            const auto hex = std::from_chars(s.data() + 2, end, bits, 16);
            if (hex.ec == std::errc{} && hex.ptr == end) return {"i64", to_string(bits)};
        }
        auto result = std::from_chars(s.data(), end, integer);
        if (result.ec == std::errc{} && result.ptr == end) return {"i64", to_string(integer)};
        double real;
        result = std::from_chars(s.data(), end, real);
        if (result.ec == std::errc{} && result.ptr == end) return {"double", floating(real)};
        throw std::runtime_error("LLVM: invalid operand '" + s + "'");
    }

    Value integer(const Operand &op, string fallback = "0") {
        return op.op.empty() ? Value{"i64", fallback} : cast(read(op), "i64");
    }

    void write(const Operand &operand, Value v) {
        const auto &dest = variable(operand);
        const auto address = symbol(key(operand));
        if (dest.type == VarType::VAR_STRING && dest.var_value.buffer_size) {
            call("snprintf", {{"ptr", address}, {"i64", to_string(dest.var_value.buffer_size)},
                              {"ptr", literal("%s")}, cast(v, "ptr")});
        } else {
            store(cast(v, type_of(dest.type)), address);
        }
    }

    // Pascal stores borrowed strings and owned heap results in the same
    // word-sized slots. Keep the owned pointer separately so a move from
    // a temporary consumes only a live allocation, never a string literal.
    static string owner(const string &name) { return "@\"owner." + escape(name) + "\""; }

    static bool temporary(const string &name) {
        return std::string_view(name).substr(name.rfind('.') + 1).starts_with("_tmpptr");
    }

    void assign(const Operand &dest, Value v, Value owned = {"ptr", "null"}) {
        if (managed.contains(key(dest))) {
            const auto address = owner(key(dest));
            const auto old = load("ptr", address);
            const auto same = emit("i1", "icmp eq " + old.typed() + ", " + cast(v, "ptr").id);
            call("free", {emit("ptr", "select " + same.typed() + ", ptr null, " + old.typed())});
            store(emit("ptr", "select " + same.typed() + ", " + old.typed() + ", " + owned.typed()), address);
        }
        write(dest, v);
    }

    void move(const Operand &dest, const Operand &source, size_t pc) {
        const auto from = key(source);
        if (from == key(dest)) return;
        const auto v = read(source);
        if (managed.contains(from) && managed.contains(key(dest)) &&
            (temporary(from) || returns.publish[pc] || returns.capture[pc] ||
             (source.op.ends_with("__owned_string") && dest.op.starts_with("__funcret_")))) {
            const auto owned = load("ptr", owner(from));
            assign(dest, v, owned);
            const auto borrowed = emit("i1", "icmp eq " + owned.typed() + ", null");
            const auto zero = v.type == "ptr" ? "null" : "0";
            write(source, emit(v.type, "select " + borrowed.typed() + ", " + v.typed() + ", " + v.type + " " + zero));
            store({"ptr","null"}, owner(from));
        } else {
            assign(dest, v);
        }
    }

    void cleanup() {
        for (const auto &slot : managed) call("free", {load("ptr", owner(slot))});
        if (uses_std) call("free_program_args", {});
    }

    void global(const string &key, const Variable &var) {
        const auto &v = var.var_value;
        if (var.type == VarType::VAR_EXTERN) return;
        const auto type = type_of(var.type);
        string initial;
        if (var.type == VarType::VAR_STRING && v.buffer_size) {
            if (v.str_value.size() >= v.buffer_size) throw std::runtime_error("LLVM: buffer too small for " + key);
            data << symbol(key) << " = internal global [" << v.buffer_size << " x i8] ";
            if (v.str_value.empty()) data << "zeroinitializer\n";
            else data << "c\"" << escape(v.str_value + string(v.buffer_size - v.str_value.size(), '\0')) << "\"\n";
            return;
        }
        if (type == "ptr") initial = var.type == VarType::VAR_STRING ? literal(v.str_value) : "null";
        else if (type == "double") initial = floating(v.float_value);
        else initial = to_string(v.int_value);
        data << symbol(key) << " = internal global " << type << " " << initial << '\n';
    }

    // The interpreter uses the same ordered comparison flags for JL/JB,
    // JG/JA, etc. Materialize them once so intervening moves preserve CMP.
    void compare(const Instruction &ins) {
        auto x = read(ins.op1), y = read(ins.op2);
        const bool fp = ins.instruction == FCMP || x.type == "double" || y.type == "double";
        const string type = fp ? "double" : "i64";
        x = cast(x, type);
        y = cast(y, type);
        const auto operands = " " + x.typed() + ", " + y.id;
        store(emit("i1", (fp ? "fcmp oeq" : "icmp eq") + operands), "@mx.eq");
        store(emit("i1", (fp ? "fcmp olt" : "icmp slt") + operands), "@mx.lt");
        store(emit("i1", (fp ? "fcmp ogt" : "icmp sgt") + operands), "@mx.gt");
    }

    string condition(Inc op) {
        switch (op) {
        case JE: case JZ: return load("i1", "@mx.eq").id;
        case JNE: case JNZ: return emit("i1", "xor i1 " + load("i1", "@mx.eq").id + ", true").id;
        case JL: case JB: return load("i1", "@mx.lt").id;
        case JG: case JA: return load("i1", "@mx.gt").id;
        case JLE: case JBE: case JGE: case JAE: {
            const auto test = load("i1", op == JLE || op == JBE ? "@mx.lt" : "@mx.gt");
            return emit("i1", "or " + test.typed() + ", " + load("i1", "@mx.eq").id).id;
        }
        // These flags are initially clear and not set by MXVM comparisons.
        case JC: case JP: case JO: case JS: return "false";
        case JNC: case JNP: case JNO: case JNS: return "true";
        default: throw std::runtime_error("LLVM: invalid conditional jump");
        }
    }

    void require(Value valid) {
        const string ok = "ok" + to_string(next_id++);
        line("br i1 " + valid.id + ", label %" + ok + ", label %fault");
        body << ok << ":\n";
        needs_fault = true;
    }

    void binary(const Instruction &ins) {
        const auto op = ins.instruction;
        const bool fp = variable(ins.op1).type == VarType::VAR_FLOAT;
        const string type = fp ? "double" : "i64";
        const bool two = ins.op3.op.empty();
        const auto x = cast(read(two ? ins.op1 : ins.op2), type);
        const auto y = cast(read(two ? ins.op2 : ins.op3), type);
        string operation;
        switch (op) {
        case ADD: operation = fp ? "fadd" : "add"; break;
        case SUB: operation = fp ? "fsub" : "sub"; break;
        case MUL: operation = fp ? "fmul" : "mul"; break;
        case DIV: operation = fp ? "fdiv" : "sdiv"; break;
        case MOD: operation = fp ? "frem" : "srem"; break;
        case AND: operation = "and"; break;
        case OR: operation = "or"; break;
        case XOR: operation = "xor"; break;
        default: throw std::runtime_error("LLVM: invalid arithmetic operation");
        }
        if (fp && (op == AND || op == OR || op == XOR))
            throw std::runtime_error("LLVM: bitwise operation on float");
        if (!fp && (op == DIV || op == MOD)) {
            require(emit("i1", "icmp ne " + y.typed() + ", 0"));
            // LLVM signed division overflows for INT64_MIN / -1.
            const auto a = emit("i1", "icmp ne " + x.typed() + ", -9223372036854775808");
            const auto b = emit("i1", "icmp ne " + y.typed() + ", -1");
            require(emit("i1", "or " + a.typed() + ", " + b.id));
        }
        write(ins.op1, emit(type, operation + " " + x.typed() + ", " + y.id));
    }

    void stack(const Instruction &ins) {
        uses_stack = true;
        const auto op = ins.instruction;
        const auto sp = load("i64", "@mx.sp");
        if (op == STACK_SUB) {
            const auto count = integer(ins.op1, "1");
            require(emit("i1", "icmp ule " + count.typed() + ", " + sp.id));
            store(emit("i64", "sub " + sp.typed() + ", " + count.id), "@mx.sp");
            return;
        }
        auto index = sp;
        if (op != PUSH) {
            // Native MXVM stack offsets are relative to the top slot.
            const auto offset = op == POP ? Value{"i64","0"} : integer(ins.op2);
            require(emit("i1", "icmp ult " + offset.typed() + ", " + sp.id));
            const auto top = emit("i64", "sub " + sp.typed() + ", 1");
            index = emit("i64", "sub " + top.typed() + ", " + offset.id);
        } else {
            require(emit("i1", "icmp ult " + index.typed() + ", 65536"));
        }
        const string address = emit("ptr", "getelementptr i64, ptr @mx.stack, " + index.typed()).id;
        if (op == PUSH || op == STACK_STORE) {
            auto v = read(ins.op1);
            if (v.type == "double") v = emit("i64", "bitcast " + v.typed() + " to i64");
            store(cast(v, "i64"), address);
            if (op == PUSH) store(emit("i64", "add " + sp.typed() + ", 1"), "@mx.sp");
        } else {
            auto v = load("i64", address);
            if (variable(ins.op1).type == VarType::VAR_FLOAT)
                v = emit("double", "bitcast " + v.typed() + " to double");
            write(ins.op1, v);
            if (op == POP) store(index, "@mx.sp");
        }
    }

    void memory(const Instruction &ins) {
        const auto base = cast(read(ins.op2), "ptr");
        require(emit("i1", "icmp ne " + base.typed() + ", null"));
        const auto index = integer(ins.op3);
        const auto stride = ins.vop.empty() ? Value{"i64","8"} : integer(ins.vop.front(), "8");
        const auto offset = emit("i64", "mul " + index.typed() + ", " + stride.id);
        const auto address = emit("ptr", "getelementptr i8, " + base.typed() + ", " + offset.typed());
        if (ins.instruction == LOAD)
            write(ins.op1, load(type_of(variable(ins.op1).type), address.id));
        else
            store(read(ins.op1), address.id);
    }

    void resize(const Operand &dest, Value size, Value count) {
        const auto old = cast(read(dest), "ptr");
        const auto id = to_string(next_id++);
        const auto zero = emit("i1", "icmp eq " + count.typed() + ", 0");
        line("br i1 " + zero.id + ", label %release" + id + ", label %resize" + id);
        body << "release" << id << ":\n";
        call("free", {old});
        write(dest, {"ptr","null"});
        if (managed.contains(key(dest))) store({"ptr","null"}, owner(key(dest)));
        line("br label %resized" + id);
        body << "resize" << id << ":\n";
        // Preserve the old allocation on overflow or allocation failure.
        declarations["umul"] = "declare {i64, i1} @llvm.umul.with.overflow.i64(i64, i64)";
        const auto product = emit("{i64, i1}", "call {i64, i1} @llvm.umul.with.overflow.i64(" +
                                  size.typed() + ", " + count.typed() + ")");
        const auto overflow = emit("i1", "extractvalue " + product.typed() + ", 1");
        line("br i1 " + overflow.id + ", label %resized" + id + ", label %allocate" + id);
        body << "allocate" << id << ":\n";
        const auto bytes = emit("i64", "extractvalue " + product.typed() + ", 0");
        const auto ptr = call("realloc", {old, bytes});
        const auto failed = emit("i1", "icmp eq " + ptr.typed() + ", null");
        const auto result = emit("ptr", "select " + failed.typed() + ", " + old.typed() + ", " + ptr.typed());
        write(dest, result);
        if (managed.contains(key(dest))) store(result, owner(key(dest)));
        line("br label %resized" + id);
        body << "resized" << id << ":\n";
    }

    void invoke(const Instruction &ins) {
        std::vector<Value> args;
        const auto op = ins.instruction;
        if (op == PRINT) args.push_back(read(ins.op1));
        if (op == STRING_PRINT) {
            const auto size = variable(ins.op1).var_value.buffer_size;
            args.push_back(read(ins.op1));
            args.push_back({"i64", to_string(size ? size : 4096)});
        }
        if (!ins.op2.op.empty()) args.push_back(read(ins.op2));
        if (!ins.op3.op.empty()) args.push_back(read(ins.op3));
        for (const auto &arg : ins.vop)
            if (!arg.op.empty()) args.push_back(read(arg));
        if (op == PRINT || op == STRING_PRINT) {
            call(op == PRINT ? "printf" : "snprintf", args);
            return;
        }
        const auto &name = ins.op1.op;
        if ((name == "release" || name == "free" || name == "realloc") && managed.contains(key(ins.op2)))
            store({"ptr","null"}, owner(key(ins.op2)));
        const auto result = call(name == "abs" ? "llabs" : name, args);
        if (!managed.empty()) {
            static const std::set<string> heap{"malloc", "calloc", "realloc", "strdup", "inttostr",
                                               "realtostr", "copy", "insert", "delete", "delete_str"};
            store(heap.contains(name) ? result : Value{"ptr","null"}, "@mx.owned");
        }
        if (result.type == "double" || result.type == "float")
            store(cast(result, "double"), "@mx.real");
        else
            store(cast(result, "i64"), "@mx.word");
    }

    void instruction(const Instruction &ins, size_t pc) {
        const auto &a = ins.op1, &b = ins.op2;
        const auto op = ins.instruction;
        switch (op) {
        case MOV: move(a, b, pc); break;
        case ADD: case SUB: case MUL: case DIV: case MOD: case AND: case OR: case XOR:
            binary(ins); break;
        case NEG:
            if (variable(a).type == VarType::VAR_FLOAT)
                write(a, emit("double", "fneg " + read(a).typed()));
            else
                write(a, emit("i64", "sub i64 0, " + integer(a).id));
            break;
        case NOT: {
            const auto v = read(a);
            write(a, emit("i1", v.type == "double" ? "fcmp oeq " + v.typed() + ", 0.0" :
                                "icmp eq " + cast(v, "i64").typed() + ", 0"));
            break;
        }
        case CMP: case FCMP: compare(ins); break;
        case TO_FLOAT: case TO_INT: {
            auto v = read(b);
            if (variables.contains(key(b)) && variable(b).type == VarType::VAR_STRING) {
                std::vector<Value> args{v, {"ptr","null"}};
                if (op == TO_INT) args.push_back({"i32","0"});
                v = call(op == TO_FLOAT ? "strtod" : "strtoll", args);
            }
            write(a, cast(v, op == TO_FLOAT ? "double" : "i64"));
            break;
        }
        case PUSH: case POP: case STACK_SUB: case STACK_STORE: case STACK_LOAD: stack(ins); break;
        case LEA:
            variable(b);
            write(a, {"ptr", symbol(key(b))});
            break;
        case LOAD: case STORE: memory(ins); break;
        case ALLOC: case REALLOC: {
            const auto size = integer(b, "8"), count = integer(ins.op3, "1");
            require(emit("i1", "icmp sgt " + size.typed() + ", 0"));
            if (op == ALLOC) {
                require(emit("i1", "icmp sgt " + count.typed() + ", 0"));
                const auto ptr = call("calloc", {count, size});
                assign(a, ptr, ptr);
            } else {
                require(emit("i1", "icmp sge " + count.typed() + ", 0"));
                resize(a, size, count);
            }
            break;
        }
        case FREE:
            if (managed.contains(key(a))) {
                call("free", {load("ptr", owner(key(a)))});
                store({"ptr","null"}, owner(key(a)));
            } else {
                call("free", {read(a)});
            }
            write(a, {"ptr","null"});
            break;
        case PRINT: case STRING_PRINT: case INVOKE: invoke(ins); break;
        case RETURN:
            if (managed.contains(key(a))) {
                assign(a, load("i64", "@mx.word"), load("ptr", "@mx.owned"));
                store({"ptr","null"}, "@mx.owned");
            } else {
                write(a, variable(a).type == VarType::VAR_FLOAT ? load("double", "@mx.real") : load("i64", "@mx.word"));
            }
            break;
        case GETLINE: {
            const Value buffer{"ptr", "@mx.line"};
            const auto ok = call("fgets", {buffer, {"i32","4096"}, stream("stdin")});
            const auto suffix = to_string(next_id++);
            line("br i1 " + emit("i1", "icmp ne " + ok.typed() + ", null").id +
                 ", label %input" + suffix + ", label %end" + suffix);
            body << "input" << suffix << ":\n";
            auto len = call("strcspn", {buffer, {"ptr", literal("\r\n")}});
            store({"i8","0"}, emit("ptr", "getelementptr i8, ptr @mx.line, " + len.typed()).id);
            write(a, variable(a).var_value.buffer_size ? buffer : call("strdup", {buffer}));
            line("br label %end" + suffix);
            body << "end" << suffix << ":\n";
            break;
        }
        case CALL: {
            const auto [callee, entry] = resolve(a.op);
            // The native calling convention passes the integer accumulator
            // through RAX even though each object declares its own slot.
            const auto from = unit->name + ".rax", to = callee->name + ".rax";
            const bool exchange = unit != callee && variables.contains(from) && variables.contains(to) &&
                variables.at(from)->type == VarType::VAR_INTEGER && variables.at(to)->type == VarType::VAR_INTEGER;
            if (exchange) store(load("i64", symbol(from)), symbol(to));
            line("call void " + function_name(*callee, entry) + "()");
            if (exchange) store(load("i64", symbol(to)), symbol(from));
            break;
        }
        default: throw std::runtime_error("LLVM: unsupported instruction " + ins.toString());
        }
    }

    using Entry = std::pair<Program *, size_t>;
    bool needs_fault = false;

    Entry resolve(const string &label) const {
        auto *owner = unit;
        string local = label;
        if (const auto dot = label.find('.'); dot != string::npos && !unit->labels.contains(label)) {
            auto it = units.find(label.substr(0, dot));
            if (it == units.end()) throw std::runtime_error("LLVM: unknown object in " + label);
            owner = it->second;
            local = label.substr(dot + 1);
        }
        auto it = owner->labels.find(local);
        if (it == owner->labels.end() || it->second.first > owner->inc.size())
            throw std::runtime_error("LLVM: unknown label " + label + " in " + owner->name);
        return {owner, it->second.first};
    }

    static string function_name(const Program &p, size_t pc) {
        string label;
        for (const auto &[name, location] : p.labels)
            if (location.first == pc && (label.empty() || name < label)) label = name;
        return "@\"fn." + escape(p.name) + "." + (label.empty() ? to_string(pc) : escape(label)) + "\"";
    }

    void function(size_t entry) {
        needs_fault = false;
        body << "\ndefine internal void " << function_name(*unit, entry) << "() {\nentry:\n";
        line("br label %b" + to_string(entry));
        std::set<size_t> pending{entry}, emitted;
        while (!pending.empty()) {
            size_t pc = *pending.begin();
            pending.erase(pending.begin());
            if (!emitted.insert(pc).second) continue;
            body << "b" << pc << ":\n";
            for (;; ++pc) {
                if (pc == unit->inc.size()) {
                    line("ret void");
                    break;
                }
                const auto &ins = unit->inc[pc];
                const auto op = ins.instruction;
                if (op == RET || op == DONE) {
                    line("ret void");
                    break;
                }
                if (op == EXIT) {
                    const auto code = integer(ins.op1);
                    cleanup();
                    call("exit", {code});
                    line("unreachable");
                    break;
                }
                if ((op >= JMP && op <= JB) || (op >= JAE && op <= JNS)) {
                    const auto [owner, dest] = resolve(ins.op1.op);
                    if (owner != unit) throw std::runtime_error("LLVM: jump crosses object boundary");
                    pending.insert(dest);
                    const auto target = "label %b" + to_string(dest);
                    if (op == JMP) line("br " + target);
                    else {
                        pending.insert(pc + 1);
                        line("br i1 " + condition(op) + ", " + target + ", label %b" + to_string(pc + 1));
                    }
                    break;
                }
                instruction(ins, pc);
                if (leaders.contains(pc + 1)) {
                    pending.insert(pc + 1);
                    line("br label %b" + to_string(pc + 1));
                    break;
                }
            }
        }
        if (needs_fault) {
            body << "fault:\n";
            call("exit", {{"i32","1"}});
            line("unreachable");
        }
        body << "}\n";
    }

    std::set<size_t> leaders;

    void collect(Program &p) {
        if (!units.emplace(p.name, &p).second) return;
        for (const auto &[name, var] : p.vars) variables.emplace(name, &var);
        for (const auto &ext : p.external)
            if (ext.module && ext.mod == "std") uses_std = true;
        for (const auto &child : p.objects) collect(*child);
    }

public:
    Emitter(Program &program, Platform target) : root(program), platform(target) {}

    string generate() {
        collect(root);
        for (const auto &[name, var] : variables) global(name, *var);
        std::map<string, std::set<size_t>> entries;
        entries[root.name].insert(0);
        for (const auto &[name, p] : units) {
            unit = p;
            for (const auto &ins : p->inc) {
                const auto dest = key(ins.op1);
                if (variables.contains(dest) && (temporary(dest) ||
                    (ins.instruction == MOV && temporary(key(ins.op2))))) {
                    const auto &var = variable(ins.op1);
                    if (var.type == VarType::VAR_POINTER || var.type == VarType::VAR_INTEGER)
                        managed.insert(dest);
                }
                if (ins.instruction == CALL) {
                    const auto [owner, pc] = resolve(ins.op1.op);
                    entries[owner->name].insert(pc);
                }
            }
        }
        if (!managed.empty()) {
            data << "@mx.owned = internal global ptr null\n";
            for (const auto &[name, var] : variables) {
                const auto local = name.substr(name.rfind('.') + 1);
                if ((local == "arg0" || local.starts_with("__funcret_")) &&
                    (var->type == VarType::VAR_POINTER || var->type == VarType::VAR_INTEGER))
                    managed.insert(name);
            }
            for (const auto &slot : managed) data << owner(slot) << " = internal global ptr null\n";
        }
        for (const auto &[name, starts] : entries) {
            unit = units.at(name);
            returns = native::pointer_return_moves(unit->inc, name, [&](const auto &label) {
                return unit->labels.contains(label);
            });
            leaders.clear();
            for (const auto &[label, location] : unit->labels) leaders.insert(location.first);
            for (auto entry : starts) function(entry);
        }
        body << "\ndefine i32 @main(i32 %argc, ptr %argv) {\n";
        if (uses_std) call("set_program_args", {{"i32","%argc"}, {"ptr","%argv"}});
        line("call void " + function_name(root, 0) + "()");
        cleanup();
        line("ret i32 0");
        body << "}\n";
        if (uses_stack)
            data << "@mx.stack = internal global [65536 x i64] zeroinitializer\n"
                    "@mx.sp = internal global i64 0\n";
        for (const auto &[name, text] : declarations) data << text << '\n';
        return "; Generated directly from MXVM instructions\n"
               "@mx.word = internal global i64 0\n"
               "@mx.real = internal global double 0.0\n"
               "@mx.line = internal global [4096 x i8] zeroinitializer\n"
               "@mx.eq = internal global i1 false\n"
               "@mx.gt = internal global i1 false\n"
               "@mx.lt = internal global i1 false\n" + data.str() + body.str();
    }
};
} // namespace

std::string generate_llvm(Program &program, Platform platform) {
    return Emitter(program, platform).generate();
}
} // namespace mxvm
