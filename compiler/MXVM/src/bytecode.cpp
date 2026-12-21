#include "mxvm/bytecode.hpp"
#include <fstream>
#include <limits>
#include <cstring>

namespace mxvm {
namespace {

constexpr char magic[] = {'M', 'X', 'I', 'R'};
constexpr uint32_t version = 1;
constexpr uint64_t max_items = 10'000'000;

template <typename T> bool put(std::ostream &out, const T &value) {
    out.write(reinterpret_cast<const char *>(&value), sizeof(value));
    return static_cast<bool>(out);
}
template <typename T> bool get(std::istream &in, T &value) {
    in.read(reinterpret_cast<char *>(&value), sizeof(value));
    return static_cast<bool>(in);
}
bool put_string(std::ostream &out, const std::string &value) {
    const auto size = static_cast<uint64_t>(value.size());
    return put(out, size) && (size == 0 || (out.write(value.data(), static_cast<std::streamsize>(size)), static_cast<bool>(out)));
}
bool get_string(std::istream &in, std::string &value) {
    uint64_t size = 0;
    if (!get(in, size) || size > max_items)
        return false;
    value.resize(static_cast<size_t>(size));
    return size == 0 || (in.read(value.data(), static_cast<std::streamsize>(size)), static_cast<bool>(in));
}
bool put_bool(std::ostream &out, bool value) { const uint8_t v = value ? 1 : 0; return put(out, v); }
bool get_bool(std::istream &in, bool &value) { uint8_t v = 0; if (!get(in, v) || v > 1) return false; value = v != 0; return true; }

bool put_operand(std::ostream &out, const Operand &op) {
    const uint8_t type = static_cast<uint8_t>(op.type);
    return put_string(out, op.label) && put_string(out, op.op) && put(out, op.op_value) &&
           put(out, type) && put_string(out, op.object);
}
bool get_operand(std::istream &in, Operand &op) {
    uint8_t type = 0;
    if (!get_string(in, op.label) || !get_string(in, op.op) || !get(in, op.op_value) || !get(in, type) || !get_string(in, op.object)) {
        return false;
    }
    if (type > static_cast<uint8_t>(OperandType::OP_VARIABLE)) return false;
    op.type = static_cast<OperandType>(type);
    return true;
}
bool put_instruction(std::ostream &out, const Instruction &instruction) {
    const auto opcode = static_cast<int32_t>(instruction.instruction);
    const auto count = static_cast<uint64_t>(instruction.vop.size());
    if (count > max_items || !put(out, opcode) || !put_string(out, instruction.label) ||
        !put_operand(out, instruction.op1) || !put_operand(out, instruction.op2) || !put_operand(out, instruction.op3) || !put(out, count))
        return false;
    for (const auto &operand : instruction.vop)
        if (!put_operand(out, operand)) return false;
    return true;
}
bool get_instruction(std::istream &in, Instruction &instruction) {
    int32_t opcode = 0;
    uint64_t count = 0;
    if (!get(in, opcode) || opcode < 0 || opcode > REALLOC)
        return false;
    if (!get_string(in, instruction.label) || !get_operand(in, instruction.op1) ||
        !get_operand(in, instruction.op2) || !get_operand(in, instruction.op3) || !get(in, count) || count > max_items) {
        return false;
    }
    instruction.instruction = static_cast<Inc>(opcode);
    instruction.vop.resize(static_cast<size_t>(count));
    for (auto &operand : instruction.vop)
        if (!get_operand(in, operand)) return false;
    return true;
}

bool put_variable(std::ostream &out, const std::string &name, const Variable &variable) {
    const uint8_t type = static_cast<uint8_t>(variable.type);
    const auto &value = variable.var_value;
    if (!put_string(out, name) || !put(out, type) || !put_string(out, variable.var_name) ||
        !put_bool(out, variable.is_global) || !put_string(out, variable.obj_name) ||
        !put(out, value.ptr_size) || !put(out, value.ptr_count) || !put(out, value.buffer_size) ||
        !put_bool(out, value.owns) || !put_bool(out, value.released) || !put_string(out, value.str_value) || !put_string(out, value.label_value))
        return false;
    switch (variable.type) {
    case VarType::VAR_FLOAT: return put(out, value.float_value);
    case VarType::VAR_STRING:
    case VarType::VAR_LABEL: return true;
    default: {
        const int64_t v = variable.type == VarType::VAR_POINTER || variable.type == VarType::VAR_EXTERN ? 0 : value.int_value;
        return put(out, v);
    }
    }
}
bool get_variable(std::istream &in, std::string &name, Variable &variable) {
    uint8_t type = 0;
    if (!get_string(in, name) || !get(in, type) || type > static_cast<uint8_t>(VarType::VAR_BYTE) ||
        !get_string(in, variable.var_name) || !get_bool(in, variable.is_global) || !get_string(in, variable.obj_name) ||
        !get(in, variable.var_value.ptr_size) || !get(in, variable.var_value.ptr_count) || !get(in, variable.var_value.buffer_size) ||
        !get_bool(in, variable.var_value.owns) || !get_bool(in, variable.var_value.released) ||
        !get_string(in, variable.var_value.str_value) || !get_string(in, variable.var_value.label_value))
        return false;
    variable.type = static_cast<VarType>(type);
    variable.var_value.type = variable.type;
    variable.var_value.owns = false; // raw addresses are deliberately never persisted
    if (variable.type == VarType::VAR_FLOAT)
        return get(in, variable.var_value.float_value);
    if (variable.type == VarType::VAR_STRING || variable.type == VarType::VAR_LABEL)
        return true;
    int64_t value = 0;
    if (!get(in, value)) return false;
    if (variable.type != VarType::VAR_POINTER && variable.type != VarType::VAR_EXTERN)
        variable.var_value.int_value = value;
    else
        variable.var_value.ptr_value = nullptr;
    return true;
}

}

bool write_bytecode(const Program &program, const std::filesystem::path &path, std::string &error) {
    std::ofstream out(path, std::ios::binary);
    if (!out) { error = "could not open output file: " + path.string(); return false; }
    const uint32_t flags = (program.generic_target ? 1u : 0u) | (program.arm64_target ? 2u : 0u);
    if (!out.write(magic, sizeof(magic)) || !put(out, version) || !put(out, flags) || !put_string(out, program.name) ||
        !put_string(out, program.filename)) { error = "could not write bytecode header"; return false; }
    const auto label_count = static_cast<uint64_t>(program.labels.size());
    const auto variable_count = static_cast<uint64_t>(program.vars.size());
    const auto instruction_count = static_cast<uint64_t>(program.inc.size());
    const auto external_count = static_cast<uint64_t>(program.external_functions.size());
    if (label_count > max_items || variable_count > max_items || instruction_count > max_items || external_count > max_items ||
        !put(out, label_count) || !put(out, variable_count) || !put(out, instruction_count) || !put(out, external_count)) {
        error = "invalid bytecode sizes"; return false;
    }
    for (const auto &[name, label] : program.labels)
        if (!put_string(out, name) || !put(out, label.first) || !put_bool(out, label.second)) { error = "could not write labels"; return false; }
    for (const auto &[name, variable] : program.vars)
        if (!put_variable(out, name, variable)) { error = "could not write variables"; return false; }
    for (const auto &instruction : program.inc)
        if (!put_instruction(out, instruction)) { error = "could not write instructions"; return false; }
    for (const auto &[name, function] : program.external_functions)
        if (!put_string(out, name) || !put_string(out, function.mod_name) || !put_string(out, function.library_name) || !put_string(out, function.fname)) { error = "could not write external functions"; return false; }
    if (!out) { error = "could not finish writing bytecode"; return false; }
    return true;
}

std::unique_ptr<Program> read_bytecode(const std::filesystem::path &path, std::string &error, std::string_view module_path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) { error = "could not open bytecode file: " + path.string(); return {}; }
    char header[sizeof(magic)]; uint32_t file_version = 0, flags = 0;
    if (!in.read(header, sizeof(header)) || std::memcmp(header, magic, sizeof(magic)) != 0 || !get(in, file_version) || file_version != version || !get(in, flags)) {
        error = "invalid or unsupported MXVM bytecode file"; return {};
    }
    auto program = std::make_unique<Program>();
    if (!get_string(in, program->name) || !get_string(in, program->filename)) { error = "truncated bytecode header"; return {}; }
    program->generic_target = (flags & 1u) != 0;
    program->arm64_target = (flags & 2u) != 0;
    program->setMainBase(program.get());
    uint64_t labels = 0, variables = 0, instructions = 0, externals = 0;
    if (!get(in, labels) || !get(in, variables) || !get(in, instructions) || !get(in, externals) || labels > max_items || variables > max_items || instructions > max_items || externals > max_items) {
        error = "invalid bytecode table sizes"; return {};
    }
    for (uint64_t i = 0; i < labels; ++i) {
        std::string name; uint64_t address = 0; bool function = false;
        if (!get_string(in, name) || !get(in, address) || !get_bool(in, function)) { error = "truncated label table"; return {}; }
        program->add_label(name, address, function);
    }
    for (uint64_t i = 0; i < variables; ++i) {
        std::string name; Variable variable;
        if (!get_variable(in, name, variable)) { error = "truncated variable table"; return {}; }
        program->add_variable(name, variable);
    }
    for (uint64_t i = 0; i < instructions; ++i) {
        Instruction instruction;
        if (!get_instruction(in, instruction)) { error = "truncated instruction stream at instruction " + std::to_string(i); return {}; }
        program->add_instruction(instruction);
    }
    for (uint64_t i = 0; i < externals; ++i) {
        std::string name, module, library, symbol;
        if (!get_string(in, name) || !get_string(in, module) || !get_string(in, library) || !get_string(in, symbol)) { error = "truncated external table"; return {}; }
        if (!module_path.empty()) {
            const auto directory = std::filesystem::path(module_path) / "modules" / module;
            std::vector<std::filesystem::path> candidates;
#ifdef _WIN32
#ifdef _MSC_VER
            // MSVC installs the unprefixed runtime DLL.  MinGW/UCRT installs
            // the GNU-style lib-prefixed DLL; keep the two ABIs separate when
            // both toolchains have been installed into the same prefix.
            candidates = {directory / ("mxvm_" + module + ".dll"),
                          directory / ("libmxvm_" + module + ".dll")};
#else
            candidates = {directory / ("libmxvm_" + module + ".dll"),
                          directory / ("mxvm_" + module + ".dll")};
#endif
#elif defined(__APPLE__)
            candidates = {directory / ("libmxvm_" + module + ".dylib"), directory / ("mxvm_" + module + ".dylib")};
#else
            candidates = {directory / ("libmxvm_" + module + ".so"), directory / ("mxvm_" + module + ".so")};
#endif
            for (const auto &candidate : candidates) {
                if (std::filesystem::is_regular_file(candidate)) {
                    library = candidate.string();
                    break;
                }
            }
        }
        try { program->add_runtime_extern(module, library, symbol, name); }
        catch (const std::exception &e) { error = e.what(); return {}; }
    }
    Base::root_name = program->name;
    return program;
}

}
