/**
 * @file std.cpp
 * @brief Standard library module C++ runtime bindings for the MXVM interpreter
 * @author Jared Bruni
 */
#include "mx_std.h"
#include "../native_call.hpp"
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

using mxvm::native::call_c;

// Random number functions
// Memory functions
static void mxvm_std_malloc(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 1) {
        throw mx::Exception("malloc requires 1 argument (size).");
    }

    int64_t size = program->isVariable(operand[0].op) ? program->getVariable(operand[0].op).var_value.int_value : operand[0].op_value;

    void *result = call_c(&std::malloc, static_cast<size_t>(size));
    if (result == nullptr) {
        throw mx::Exception("malloc failed to allocate " + std::to_string(size) + " bytes");
    }
    mxvm::native::set_pointer_result(program->vars["%rax"], result, static_cast<size_t>(size), 1, true);
}

static void mxvm_std_calloc(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 2) {
        throw mx::Exception("calloc requires 2 arguments (count, size).");
    }

    int64_t count = program->isVariable(operand[0].op) ? program->getVariable(operand[0].op).var_value.int_value : operand[0].op_value;
    int64_t size = program->isVariable(operand[1].op) ? program->getVariable(operand[1].op).var_value.int_value : operand[1].op_value;

    void *result = call_c(&std::calloc, static_cast<size_t>(count), static_cast<size_t>(size));
    if (result == nullptr) {
        throw mx::Exception("calloc failed to allocate " + std::to_string(count) + " * " + std::to_string(size) + " bytes");
    }
    mxvm::native::set_pointer_result(program->vars["%rax"], result, static_cast<size_t>(size), static_cast<size_t>(count), true);
}

static void mxvm_std_release(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 1) {
        throw mx::Exception("free requires 1 argument (pointer).");
    }

    if (!program->isVariable(operand[0].op)) {
        throw mx::Exception("free argument must be a variable.");
    }

    mxvm::Variable &var = program->getVariable(operand[0].op);
    if (var.type != mxvm::VarType::VAR_POINTER) {
        throw mx::Exception("free argument must be a pointer variable.");
    }

    call_c(&release, var.var_value.ptr_value);
    var.var_value.ptr_value = nullptr;
    var.var_value.owns = false;
    var.var_value.ptr_size = 0;
    var.var_value.ptr_count = 0;
}

// Character functions
// String conversion functions
// Utility functions
static void mxvm_std_exit(mxvm::Program *program, const mxvm::native::Operands &operand) {
    int64_t exit_code = 0;
    if (!operand.empty()) {
        exit_code = program->isVariable(operand[0].op) ? program->getVariable(operand[0].op).var_value.int_value : operand[0].op_value;
    }

    call_c(&std::exit, static_cast<int>(exit_code));
}


static void mxvm_std_memcpy(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3) {
        throw mx::Exception("memcpy requires 3 arguments (dest, src, size).");
    }

    if (!program->isVariable(operand[0].op) || !program->isVariable(operand[1].op)) {
        throw mx::Exception("memcpy dest and src must be pointer variables.");
    }

    mxvm::Variable &dest = program->getVariable(operand[0].op);
    mxvm::Variable &src = program->getVariable(operand[1].op);

    if (dest.type != mxvm::VarType::VAR_POINTER || src.type != mxvm::VarType::VAR_POINTER) {
        throw mx::Exception("memcpy dest and src must be pointer variables.");
    }

    mxvm::except_assert("memcpy: dest pointer is null", dest.var_value.ptr_value != nullptr);
    mxvm::except_assert("memcpy: src pointer is null", src.var_value.ptr_value != nullptr);

    size_t n = 0;
    if (program->isVariable(operand[2].op)) {
        mxvm::Variable &size_var = program->getVariable(operand[2].op);
        n = static_cast<size_t>(size_var.var_value.int_value);
    } else {
        n = static_cast<size_t>(operand[2].op_value);
    }

    if (n > 0) {
        call_c(&memcpy, dest.var_value.ptr_value, src.var_value.ptr_value, n);
    }

    // Return dest pointer in %rax
    program->vars["%rax"].type = mxvm::VarType::VAR_POINTER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_POINTER;
    program->vars["%rax"].var_value.ptr_value = dest.var_value.ptr_value;
}

static void mxvm_std_memcmp(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3) {
        throw mx::Exception("memcmp requires 3 arguments (ptr1, ptr2, size).");
    }

    if (!program->isVariable(operand[0].op) || !program->isVariable(operand[1].op)) {
        throw mx::Exception("memcmp ptr1 and ptr2 must be pointer variables.");
    }

    mxvm::Variable &ptr1 = program->getVariable(operand[0].op);
    mxvm::Variable &ptr2 = program->getVariable(operand[1].op);

    if (ptr1.type != mxvm::VarType::VAR_POINTER || ptr2.type != mxvm::VarType::VAR_POINTER) {
        throw mx::Exception("memcmp ptr1 and ptr2 must be pointer variables.");
    }

    mxvm::except_assert("memcmp: ptr1 is null", ptr1.var_value.ptr_value != nullptr);
    mxvm::except_assert("memcmp: ptr2 is null", ptr2.var_value.ptr_value != nullptr);

    size_t n = 0;
    if (program->isVariable(operand[2].op)) {
        mxvm::Variable &size_var = program->getVariable(operand[2].op);
        n = static_cast<size_t>(size_var.var_value.int_value);
    } else {
        n = static_cast<size_t>(operand[2].op_value);
    }

    int result = 0;
    if (n > 0) {
        result = call_c(&memcmp, ptr1.var_value.ptr_value, ptr2.var_value.ptr_value, n);
    }

    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = static_cast<int64_t>(result);
}

static void mxvm_std_memmove(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3) {
        throw mx::Exception("memmove requires 3 arguments (dest, src, size).");
    }

    if (!program->isVariable(operand[0].op) || !program->isVariable(operand[1].op)) {
        throw mx::Exception("memmove dest and src must be pointer variables.");
    }

    mxvm::Variable &dest = program->getVariable(operand[0].op);
    mxvm::Variable &src = program->getVariable(operand[1].op);

    if (dest.type != mxvm::VarType::VAR_POINTER || src.type != mxvm::VarType::VAR_POINTER) {
        throw mx::Exception("memmove dest and src must be pointer variables.");
    }

    mxvm::except_assert("memmove: dest pointer is null", dest.var_value.ptr_value != nullptr);
    mxvm::except_assert("memmove: src pointer is null", src.var_value.ptr_value != nullptr);

    size_t n = 0;
    if (program->isVariable(operand[2].op)) {
        mxvm::Variable &size_var = program->getVariable(operand[2].op);
        n = static_cast<size_t>(size_var.var_value.int_value);
    } else {
        n = static_cast<size_t>(operand[2].op_value);
    }

    if (n > 0) {
        call_c(&memmove, dest.var_value.ptr_value, src.var_value.ptr_value, n);
    }

    // Return dest pointer in %rax
    program->vars["%rax"].type = mxvm::VarType::VAR_POINTER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_POINTER;
    program->vars["%rax"].var_value.ptr_value = dest.var_value.ptr_value;
}

static void mxvm_std_memset(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3) {
        throw mx::Exception("memset requires 3 arguments (dest, value, size).");
    }

    if (!program->isVariable(operand[0].op)) {
        throw mx::Exception("memset dest must be a pointer variable.");
    }

    mxvm::Variable &dest = program->getVariable(operand[0].op);

    if (dest.type != mxvm::VarType::VAR_POINTER) {
        throw mx::Exception("memset dest must be a pointer variable.");
    }

    mxvm::except_assert("memset: dest pointer is null", dest.var_value.ptr_value != nullptr);

    int value = 0;
    if (program->isVariable(operand[1].op)) {
        mxvm::Variable &val_var = program->getVariable(operand[1].op);
        value = static_cast<int>(val_var.var_value.int_value);
    } else {
        value = static_cast<int>(operand[1].op_value);
    }

    size_t n = 0;
    if (program->isVariable(operand[2].op)) {
        mxvm::Variable &size_var = program->getVariable(operand[2].op);
        n = static_cast<size_t>(size_var.var_value.int_value);
    } else {
        n = static_cast<size_t>(operand[2].op_value);
    }

    if (n > 0) {
        call_c(&memset, dest.var_value.ptr_value, value, n);
    }

    program->vars["%rax"].type = mxvm::VarType::VAR_POINTER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_POINTER;
    program->vars["%rax"].var_value.ptr_value = dest.var_value.ptr_value;
}

static void mxvm_std_set_program_args(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 2) {
        throw mx::Exception("set_program_args requires 2 arguments (argc, argv)");
    }

    if (!program->isVariable(operand[0].op) || !program->isVariable(operand[1].op)) {
        throw mx::Exception("set_program_args arguments must be variables");
    }

    mxvm::Variable &argc_var = program->getVariable(operand[0].op);
    mxvm::Variable &argv_var = program->getVariable(operand[1].op);

    if (argc_var.type != mxvm::VarType::VAR_INTEGER) {
        throw mx::Exception("set_program_args first argument (argc) must be an integer");
    }

    if (argv_var.type != mxvm::VarType::VAR_POINTER) {
        throw mx::Exception("set_program_args second argument (argv) must be a pointer");
    }

    int argc = (int)argc_var.var_value.int_value;
    const char **argv = (const char **)argv_var.var_value.ptr_value;

    if (argv == nullptr && argc > 0) {
        throw mx::Exception("set_program_args: argv pointer is null but argc > 0");
    }

    call_c(&set_program_args, argc, argv);
}

static void mxvm_std_float_to_int(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 1) {
        throw mx::Exception("float_to_int requires 1 argument (float value).");
    }

    double value = 0.0;
    if (program->isVariable(operand[0].op)) {
        mxvm::Variable &var = program->getVariable(operand[0].op);
        if (var.type == mxvm::VarType::VAR_FLOAT) {
            value = var.var_value.float_value;
        } else if (var.type == mxvm::VarType::VAR_INTEGER) {
            value = static_cast<double>(var.var_value.int_value);
        } else {
            throw mx::Exception("float_to_int argument must be a float or integer variable.");
        }
    } else {
        value = static_cast<double>(operand[0].op_value);
    }

    constexpr double upper = 0x1p63;
    if (!(value >= -upper && value < upper))
        throw mx::Exception("float_to_int argument is outside the range of a signed 64-bit integer.");
    int64_t result = call_c(&float_to_int, value);
    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

extern "C" mxvm::NativeInvoke mxvm_native_lookup_v1(const char *name) noexcept {
    using namespace mxvm::native;
    static constexpr Export exports[] = {
        bind<static_cast<double (*)(double)>(&std::fabs)>("mxvm_std_fabs"),
        bind<static_cast<double (*)(double)>(&std::sqrt)>("mxvm_std_sqrt"),
        bind<static_cast<double (*)(double)>(&std::sin)>("mxvm_std_sin"),
        bind<static_cast<double (*)(double)>(&std::cos)>("mxvm_std_cos"),
        bind<static_cast<double (*)(double)>(&std::tan)>("mxvm_std_tan"),
        bind<static_cast<double (*)(double)>(&std::floor)>("mxvm_std_floor"),
        bind<static_cast<double (*)(double)>(&std::ceil)>("mxvm_std_ceil"),
        bind<static_cast<double (*)(double)>(&std::exp)>("mxvm_std_exp"),
        bind<static_cast<double (*)(double)>(&std::exp2)>("mxvm_std_exp2"),
        bind<static_cast<double (*)(double)>(&std::log)>("mxvm_std_log"),
        bind<static_cast<double (*)(double)>(&std::log10)>("mxvm_std_log10"),
        bind<static_cast<double (*)(double)>(&std::log2)>("mxvm_std_log2"),
        bind<static_cast<double (*)(double)>(&std::asin)>("mxvm_std_asin"),
        bind<static_cast<double (*)(double)>(&std::acos)>("mxvm_std_acos"),
        bind<static_cast<double (*)(double)>(&std::atan)>("mxvm_std_atan"),
        bind<static_cast<double (*)(double)>(&std::sinh)>("mxvm_std_sinh"),
        bind<static_cast<double (*)(double)>(&std::cosh)>("mxvm_std_cosh"),
        bind<static_cast<double (*)(double)>(&std::tanh)>("mxvm_std_tanh"),
        bind<static_cast<double (*)(double)>(&std::round)>("mxvm_std_round"),
        bind<static_cast<double (*)(double)>(&std::trunc)>("mxvm_std_trunc"),
        bind<static_cast<double (*)(double, double)>(&std::pow)>("mxvm_std_pow"),
        bind<static_cast<double (*)(double, double)>(&std::fmod)>("mxvm_std_fmod"),
        bind<static_cast<double (*)(double, double)>(&std::atan2)>("mxvm_std_atan2"),
        bind<static_cast<double (*)(double, double)>(&std::hypot)>("mxvm_std_hypot"),
        bind<&std::rand>("mxvm_std_rand"),
        bind<&std::srand>("mxvm_std_srand"),
        bind<&std::atoi>("mxvm_std_atoi"),
        bind<&std::atof>("mxvm_std_atof"),
        bind<&std::system>("mxvm_std_system"),
        bind<&std::llabs>("mxvm_std_abs"),
        bind<&argc>("mxvm_std_argc"),
        bind<&argv>("mxvm_std_argv"),
        bind<&free_program_args>("mxvm_std_free_program_args"),
        bind<&int_to_float>("mxvm_std_int_to_float"),
        bind<static_cast<int (*)(int)>(&std::toupper)>("mxvm_std_toupper"),
        bind<static_cast<int (*)(int)>(&std::tolower)>("mxvm_std_tolower"),
        bind<static_cast<int (*)(int)>(&std::isalpha), Arguments::typed, Result::boolean>("mxvm_std_isalpha"),
        bind<static_cast<int (*)(int)>(&std::isdigit), Arguments::typed, Result::boolean>("mxvm_std_isdigit"),
        bind<static_cast<int (*)(int)>(&std::isspace), Arguments::typed, Result::boolean>("mxvm_std_isspace"),
        bind_adapter<&mxvm_std_malloc>("mxvm_std_malloc"),
        bind_adapter<&mxvm_std_calloc>("mxvm_std_calloc"),
        bind_adapter<&mxvm_std_release>("mxvm_std_release"),
        bind_adapter<&mxvm_std_exit>("mxvm_std_exit"),
        bind_adapter<&mxvm_std_memcpy>("mxvm_std_memcpy"),
        bind_adapter<&mxvm_std_memcmp>("mxvm_std_memcmp"),
        bind_adapter<&mxvm_std_memmove>("mxvm_std_memmove"),
        bind_adapter<&mxvm_std_memset>("mxvm_std_memset"),
        bind_adapter<&mxvm_std_set_program_args>("mxvm_std_set_program_args"),
        bind_adapter<&mxvm_std_float_to_int>("mxvm_std_float_to_int"),
    };
    return find_export(name, exports);
}
