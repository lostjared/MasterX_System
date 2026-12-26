/**
 * @file io.cpp
 * @brief I/O module C++ runtime bindings for the MXVM interpreter
 * @author Jared Bruni
 */
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <memory>
#include "../native_call.hpp"
#include "mx_io.h"
#include <string>
#include <vector>

using mxvm::native::call_c;

static void mxvm_io_fprintf(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() < 2) {
        throw mx::Exception("Requires at least two arguments for fprintf.");
    }
    if (program->isVariable(operand[0].op)) {
        std::vector<mxvm::Variable> constants;
        constants.reserve(operand.size() - 2);
        std::vector<mxvm::Variable *> v;
        v.reserve(operand.size() - 2);
        for (size_t i = 2; i < operand.size(); ++i) {
            if (program->isVariable(operand[i].op)) {
                mxvm::Variable &varval = program->getVariable(operand[i].op);
                v.push_back(&varval);
            } else {
                if (operand[i].type == mxvm::OperandType::OP_CONSTANT) {
                    constants.push_back(program->createTempVariable(mxvm::VarType::VAR_INTEGER, operand[i].op));
                    v.push_back(&constants.back());
                }
            }
        }
        if (program->isVariable(operand[1].op)) {
            mxvm::Variable &fmtv = program->getVariable(operand[1].op);
            if (fmtv.type != mxvm::VarType::VAR_STRING) {
                throw mx::Exception("fprintf requires format to be a string.");
            }
            std::string value = program->printFormatted(fmtv.var_value.str_value, v, false);
            mxvm::Variable &vx = program->getVariable(operand[0].op);
            if (vx.type == mxvm::VarType::VAR_POINTER || vx.type == mxvm::VarType::VAR_EXTERN) {
                FILE *fptr = reinterpret_cast<FILE *>(vx.var_value.ptr_value);
                if (!fptr)
                    throw mx::Exception("fprintf requires a non-null file pointer.");
                call_c(&fputs, value.c_str(), fptr);
            }
        } else {
            throw mx::Exception("fprintf requires format to be a variable");
        }
    } else {
        throw mx::Exception("fprintf requires first argument to be valid variable found: " + operand[0].op);
    }
}

static void validate_transfer(const mxvm::Variable &buffer, int64_t size, int64_t count,
                              FILE *file, const char *operation) {
    const auto &value = buffer.var_value;
    if (!file || !value.ptr_value || size < 0 || count < 0)
        throw mx::Exception(std::string(operation) + " requires valid pointers and nonnegative sizes.");

    const auto item_size = static_cast<uint64_t>(size);
    const auto item_count = static_cast<uint64_t>(count);
    if (item_count && item_size > std::numeric_limits<size_t>::max() / item_count)
        throw mx::Exception(std::string(operation) + " byte count is too large.");
    if (value.ptr_size && value.ptr_count &&
        item_size * item_count > value.ptr_size * value.ptr_count)
        throw mx::Exception(std::string(operation) + " exceeds the buffer size.");
}

static void mxvm_io_fread(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 4) {
        throw mx::Exception("fread requires four arguments.");
    }
    const std::string &buf_var = operand[0].op;
    if (!program->isVariable(buf_var)) {
        throw mx::Exception("fread argument must be a variable pointer.");
    }
    mxvm::Variable &buf_v = program->getVariable(buf_var);
    if (buf_v.type != mxvm::VarType::VAR_POINTER) {
        throw mx::Exception("fread argument must be a pointer variable.");
    }

    mxvm::Variable vsize, vcount, file_ptr;
    vsize = program->variableFromOperand(operand[1]);
    vcount = program->variableFromOperand(operand[2]);
    file_ptr = program->variableFromOperand(operand[3]);

    if (vsize.type != mxvm::VarType::VAR_INTEGER || vcount.type != mxvm::VarType::VAR_INTEGER) {
        throw mx::Exception("Argument type mismatch expected integer for fread");
    }
    if (file_ptr.type != mxvm::VarType::VAR_POINTER && file_ptr.type != mxvm::VarType::VAR_EXTERN) {
        throw mx::Exception("Final argument for fread requires pointer");
    }
    FILE *fptr = reinterpret_cast<FILE *>(file_ptr.var_value.ptr_value);
    validate_transfer(buf_v, vsize.var_value.int_value, vcount.var_value.int_value, fptr, "fread");
    size_t result = call_c(&fread, buf_v.var_value.ptr_value, vsize.var_value.int_value, vcount.var_value.int_value, fptr);
    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

static void mxvm_io_fwrite(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 4) {
        throw mx::Exception("fwrite requires four arguments.");
    }
    const std::string &buf_var = operand[0].op;
    if (!program->isVariable(buf_var)) {
        throw mx::Exception("fwrite argument must be a variable pointer.");
    }
    mxvm::Variable &buf_v = program->getVariable(buf_var);
    if (buf_v.type != mxvm::VarType::VAR_POINTER) {
        throw mx::Exception("fwrite argument must be a pointer variable.");
    }

    mxvm::Variable vsize, vcount, file_ptr;
    vsize = program->variableFromOperand(operand[1]);
    vcount = program->variableFromOperand(operand[2]);
    file_ptr = program->variableFromOperand(operand[3]);

    if (vsize.type != mxvm::VarType::VAR_INTEGER || vcount.type != mxvm::VarType::VAR_INTEGER) {
        throw mx::Exception("Argument type mismatch expected integer for fwrite");
    }
    if (file_ptr.type != mxvm::VarType::VAR_POINTER && file_ptr.type != mxvm::VarType::VAR_EXTERN) {
        throw mx::Exception("Final argument for fwrite requires pointer");
    }
    FILE *fptr = reinterpret_cast<FILE *>(file_ptr.var_value.ptr_value);
    validate_transfer(buf_v, vsize.var_value.int_value, vcount.var_value.int_value, fptr, "fwrite");
    size_t result = call_c(&fwrite, buf_v.var_value.ptr_value, vsize.var_value.int_value, vcount.var_value.int_value, fptr);
    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

static void mxvm_io_rand_number(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 1) {
        throw mx::Exception("rand_number requires one argument (size).");
    }
    int64_t rsize = 1;
    if (program->isVariable(operand[0].op)) {
        mxvm::Variable &vsize = program->getVariable(operand[0].op);
        if (vsize.type != mxvm::VarType::VAR_INTEGER) {
            throw mx::Exception("rand_number argument must be integer (size).");
        }
        rsize = vsize.var_value.int_value;
    } else {

        if (operand[0].type == mxvm::OperandType::OP_CONSTANT)
            rsize = std::stoll(operand[0].op, nullptr, 0);
        else
            throw mx::Exception("rand_number expected variable or constant: " + operand[0].op);
    }
    if (rsize <= 0) {
        throw mx::Exception("rand_number: size must be positive, got " + std::to_string(rsize));
    }
    int64_t result = call_c(&rand_number, rsize);
    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

static void mxvm_io_seed_random(mxvm::Program *program, const mxvm::native::Operands &operand) {
    auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    uint64_t mixed = static_cast<uint64_t>(now) ^ reinterpret_cast<uintptr_t>(program);
    mixed ^= mixed >> 33;
    mixed *= 0xff51afd7ed558ccdULL;
    mixed ^= mixed >> 33;
    mixed *= 0xc4ceb9fe1a85ec53ULL;
    mixed ^= mixed >> 33;
    call_c(&std::srand, static_cast<unsigned int>(mixed));
    auto &result = program->vars["%rax"];
    result.type = result.var_value.type = mxvm::VarType::VAR_INTEGER;
    result.var_value.int_value = 0;
}

static void mxvm_io_feof(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 1) {
        throw mx::Exception("feof requires one file pointer argument.");
    }
    const std::string &file_var = operand[0].op;
    if (!program->isVariable(file_var)) {
        throw mx::Exception("feof argument must be a variable (file pointer).");
    }
    mxvm::Variable &file_v = program->getVariable(file_var);
    if (file_v.type != mxvm::VarType::VAR_POINTER) {
        throw mx::Exception("feof argument must be a pointer variable.");
    }
    FILE *fp = reinterpret_cast<FILE *>(file_v.var_value.ptr_value);
    if (!fp)
        throw mx::Exception("feof requires a non-null file pointer.");
    int result = call_c(&feof, fp) ? 1 : 0;
    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

static void mxvm_io_mxvm_fgets(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 1) {
        throw mx::Exception("mxvm_fgets requires one file pointer argument.");
    }
    const std::string &file_var = operand[0].op;
    if (!program->isVariable(file_var)) {
        throw mx::Exception("fgets argument must be a variable (file pointer).");
    }
    mxvm::Variable &file_v = program->getVariable(file_var);
    if (file_v.type != mxvm::VarType::VAR_POINTER) {
        throw mx::Exception("fgets argument must be a pointer variable.");
    }
    FILE *fp = reinterpret_cast<FILE *>(file_v.var_value.ptr_value);
    if (!fp)
        throw mx::Exception("mxvm_fgets requires a non-null file pointer.");
    std::unique_ptr<char, decltype(&std::free)> text(call_c(&mxvm_fgets, fp), &std::free);
    auto &result = program->vars["%rax"];
    mxvm::native::clear_pointer_result(result);
    result.type = result.var_value.type = mxvm::VarType::VAR_STRING;
    result.var_value.str_value = text ? text.get() : "";
}

extern "C" mxvm::NativeInvoke mxvm_native_lookup_v1(const char *name) noexcept {
    using namespace mxvm::native;
    static constexpr Export exports[] = {
        bind<&fopen>("mxvm_io_fopen"),
        bind<&fclose>("mxvm_io_fclose"),
        bind<&fsize>("mxvm_io_fsize"),
        bind<&fseek>("mxvm_io_fseek"),
        bind<&fputs>("mxvm_io_fputs"),
        bind_adapter<&mxvm_io_fprintf>("mxvm_io_fprintf"),
        bind_adapter<&mxvm_io_fread>("mxvm_io_fread"),
        bind_adapter<&mxvm_io_fwrite>("mxvm_io_fwrite"),
        bind_adapter<&mxvm_io_rand_number>("mxvm_io_rand_number"),
        bind_adapter<&mxvm_io_seed_random>("mxvm_io_seed_random"),
        bind_adapter<&mxvm_io_feof>("mxvm_io_feof"),
        bind_adapter<&mxvm_io_mxvm_fgets>("mxvm_io_mxvm_fgets"),
    };
    return find_export(name, exports);
}
