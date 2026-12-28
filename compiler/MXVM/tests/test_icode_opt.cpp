#include "mxvm/icode.hpp"

#include <iostream>
#include <sstream>
#include <string>

namespace {

    bool contains(const std::string &text, const std::string &needle) {
        return text.find(needle) != std::string::npos;
    }

    bool not_contains(const std::string &text, const std::string &needle) {
        return !contains(text, needle);
    }

    bool check(bool condition, const char *message) {
        if (!condition)
            std::cerr << "FAIL: " << message << '\n';
        return condition;
    }

    bool test_control_flow_cleanup(mxvm::Program &program) {
        const std::string input =
            "\tjmp .chain\n"
            ".chain:\n"
            "\tjmp .target\n"
            ".target:\n"
            "\tret\n";
        const std::string output = program.gen_optimize(input, mxvm::Platform::LINUX);
        return check(contains(output, "\tjmp .target"), "jump chain was not threaded") &&
               check(not_contains(output, ".chain:"), "redundant local label was retained");
    }

    bool test_unreachable_code_cleanup(mxvm::Program &program) {
        const std::string input =
            "\tjmp .live\n"
            ".dead:\n"
            "\tmovq $1, %rax\n"
            "\tjmp .other\n"
            ".live:\n"
            "\tje 1f\n"
            "\tjmp .other\n"
            "1:\n"
            "\tmovq $2, %rax\n"
            ".other:\n"
            "\tret\n";
        const std::string output = program.gen_optimize(input, mxvm::Platform::LINUX);
        return check(not_contains(output, "movq $1, %rax"),
                     "instruction after unconditional jump was retained") &&
               check(contains(output, "movq $2, %rax"), "numeric branch target lost its instructions") &&
               check(contains(output, ".live:"), "live target label was removed");
    }

    bool test_conditional_branch_inversion(mxvm::Program &program) {
        const std::string input =
            "\tje .taken\n"
            "\tjmp .other\n"
            ".taken:\n"
            "\tret\n"
            ".other:\n"
            "\tret\n";
        const std::string output = program.gen_optimize(input, mxvm::Platform::LINUX);
        return check(contains(output, "\tjne .other"),
                     "conditional branch was not inverted") &&
               check(not_contains(output, "\tjmp .other"),
                     "redundant unconditional branch was retained") &&
               check(contains(output, ".taken:"), "conditional target label was removed");
    }

    bool test_redundant_register_move_and_store(mxvm::Program &program) {
        const std::string input =
            "\tmovq value(%rip), %rax\n"
            "\tmovq %rax, %rbx\n"
            "\tmovq %rbx, %rcx\n"
            "\tmovq %rax, %rcx\n"
            "\tmovq %rax, result\n"
            "\tmovq %rax, result\n";
        const std::string output = program.gen_optimize(input, mxvm::Platform::LINUX);
        return check(output.find("\tmovq %rax, %rcx") == std::string::npos,
                     "redundant register move was retained") &&
               check(output.find("\tmovq %rax, result") == output.rfind("\tmovq %rax, result"),
                     "duplicate store was retained");
    }

    bool test_windows_stack_adjustment_cleanup(mxvm::Program &program) {
        const std::string input =
            "\tsubq $8, %rsp\n"
            "\tsubq $16, %rsp\n"
            "\taddq $24, %rsp\n";
        const std::string output = program.gen_optimize(input, mxvm::Platform::WINX64);
        return check(not_contains(output, "%rsp"),
                     "balanced Windows stack adjustments were not removed");
    }

    bool test_windows_difference_forwarding(mxvm::Program &program) {
        const auto optimize = [&](const std::string &input) {
            return program.gen_optimize(input, mxvm::Platform::WINX64);
        };
        const std::string input =
            "\tmovq $33, remaining(%rip)\n"
            "\tmovq remaining(%rip), %rax\n"
            "\tsubq %r13, %rax\n"
            "\tmovq %rax, remaining(%rip)\n"
            "\tcmpq $0, remaining(%rip)\n"
            "\tjle .skip\n"
            "\tmovq remaining(%rip), %rcx\n"
            "\tcall delay\n"
            ".skip:\n"
            "\taddq %rcx, %r13\n";
        const std::string expected =
            "\tmovq $33, %rax\n"
            "\tsubq %r13, %rax\n"
            "\tmovq %rax, remaining(%rip)\n"
            "\ttestq %rax, %rax\n"
            "\tjle .skip\n"
            "\tmovq %rax, %rcx\n"
            "\tcall delay\n"
            ".skip:\n"
            "\taddq %rcx, %r13";
        const std::string alias =
            "\tmovq $17, value(%rip)\n"
            "\tmovq value(%rip), %rax\n"
            "\tsubq (%rdx), %rax\n"
            "\tmovq %rax, value(%rip)";
        const std::string different =
            "\tmovq %rcx, value(%rip)\n"
            "\tcmpq $0, value(%rip)\n"
            "\tjle .skip\n"
            "\tmovq other(%rip), %rcx";
        return check(optimize(input) == expected, "forwarding must preserve live registers on the taken branch") &&
               check(optimize(alias) == alias, "an indirect operand may read the initializer") &&
               check(optimize(different) == different, "a different call argument must still be loaded");
    }

    bool test_native_lowering_scope() {
        mxvm::Program program;
        program.name = "Lowering";
        program.add_variable("Lowering.temp", mxvm::Variable("temp", mxvm::VarType::VAR_INTEGER, {}));
        mxvm::Instruction store{};
        store.instruction = MOV;
        store.op1.op = "temp";
        store.op1.type = mxvm::OperandType::OP_VARIABLE;
        store.op2.op = "54321";
        program.add_instruction(store);
        program.add_label("finish", 1, false);
        mxvm::Instruction done{};
        done.instruction = DONE;
        program.add_instruction(done);
        const auto original = program.labels;
        for (auto target : {mxvm::Platform::WINX64, mxvm::Platform::LINUX}) {
            std::ostringstream assembly;
            program.generateCode(target, false, assembly);
            if (!check(not_contains(assembly.str(), "$54321"), "dead private move survived lowering") ||
                !check(program.inc.size() == 2 && program.inc.front().instruction == MOV &&
                       program.labels == original, "native lowering changed the reusable VM program"))
                return false;
        }
        return true;
    }

    bool test_darwin_prefixed_symbols(mxvm::Program &program) {
        const std::string input =
            "\t.globl _main\n"
            "_main:\n"
            "\tcall _helper\n"
            "\tret\n"
            "\t.globl _helper\n"
            "_helper:\n"
            "\tret\n";
        const auto output = program.gen_optimize(input, mxvm::Platform::DARWIN);
        return check(contains(output, "\t.globl _main\n_main:"), "Darwin entry point was renamed") &&
               check(contains(output, "\t.globl _helper\n_helper:"), "Darwin function was renamed") &&
               check(contains(output, "\tcall _helper"), "Darwin call target was renamed");
    }

    bool test_native_mxvk_arguments() {
        mxvm::Program program;
        program.add_variable("probe.real_arg", mxvm::Variable("real_arg", mxvm::VarType::VAR_FLOAT, {}));
        mxvm::Operand real;
        real.op = "probe.real_arg";
        real.type = mxvm::OperandType::OP_VARIABLE;
        mxvm::Operand handle;
        handle.op = "1";
        std::vector<mxvm::Operand> args{handle, real, real, real, real};

        std::ostringstream draw;
        program.x64_generateFunctionCall(draw, "mxvk_sprite_draw", args);
        const auto draw_assembly = draw.str();
        std::ostringstream color;
        program.x64_generateFunctionCall(color, "mxvk_sprite_params", args);
        const auto color_assembly = color.str();
        const bool windows = check(contains(draw_assembly, "cvttsd2si %xmm4, %rdx") &&
                     contains(draw_assembly, "cvttsd2si %xmm4, %r8") &&
                     contains(draw_assembly, "cvttsd2si %xmm4, %rax\n\tmovq %rax, 32(%rsp)"),
                     "Win64 MXVK integer arguments must convert reals in registers and on the stack") &&
               check(contains(color_assembly, "cvtsd2ss %xmm1, %xmm1") &&
                     contains(color_assembly, "movss %xmm5, 32(%rsp)"),
                     "Win64 MXVK float arguments must narrow to float using volatile registers");

        std::ostringstream sysv;
        program.generateFunctionCall(sysv, "mxvk_sprite_draw", args);
        std::vector<mxvm::Operand> background{handle, real, real, real};
        program.generateFunctionCall(sysv, "mxvk_console_background_draw", background);
        const auto sysv_assembly = sysv.str();
        const bool sysv_ok = check(contains(sysv_assembly, "cvttsd2si probe_real_arg(%rip), %rsi") &&
                                   contains(sysv_assembly, "cvttsd2si probe_real_arg(%rip), %rdx") &&
                                   contains(sysv_assembly, "cvtsd2ss %xmm0, %xmm0\n"
                                                           "\tcvttsd2si probe_real_arg(%rip), %rsi"),
                                   "System V MXVK calls must use independent integer and float registers");

        mxvm::Instruction invoke{};
        invoke.instruction = INVOKE;
        invoke.op1.op = "mxvk_sprite_draw";
        invoke.vop = args;
        program.add_instruction(invoke);
        invoke.op1.op = "mxvk_camera";
        invoke.vop.assign(9, real);
        program.add_instruction(invoke);
        mxvm::Instruction done{};
        done.instruction = DONE;
        program.add_instruction(done);
        program.platform = mxvm::Platform::DARWIN;
        std::ostringstream arm;
        program.arm64_generateCode(program.platform, false, arm);
        const auto arm_assembly = arm.str();
        const bool macos = check(contains(arm_assembly, "fcvtzs x1, d16") &&
                                 contains(arm_assembly, "fcvtzs x2, d16") &&
                                 contains(arm_assembly, "fcvt s7, d7") &&
                                 contains(arm_assembly, "str s16, [sp, #0]"),
                                 "Darwin ARM64 MXVK calls must convert reals and spill float arguments");
        return windows && sysv_ok && macos;
    }

    bool test_generic_native_prototype() {
        mxvm::Program program;
        mxvm::Instruction invoke{};
        invoke.instruction = INVOKE;
        invoke.op1.op = "render_texture";
        invoke.vop.resize(10);
        for (auto &operand : invoke.vop) {
            operand.op = "-1";
            operand.type = mxvm::OperandType::OP_CONSTANT;
        }
        program.add_instruction(invoke);

        const std::string prototype = "extern void render_texture(int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t);";
        const auto verify = [&]() {
            std::ostringstream generated;
            program.generic_generateCode(true, generated);
            const auto source = generated.str();
            const auto declaration = source.find(prototype);
            const auto call = source.find("render_texture(-1, -1");
            return check(declaration != std::string::npos && declaration < call &&
                         call != std::string::npos && declaration == source.rfind(prototype),
                         "generated SDL call needs exactly one complete C prototype before use");
        };

        const bool inherited = verify();
        program.add_extern("sdl", "render_texture", true);
        return verify() && inherited;
    }

    bool test_generic_text_pointer_conversion() {
        mxvm::Program program;
        program.name = "TextCall";
        for (const auto &name : {"renderer", "font", "text"}) {
            mxvm::Variable variable{};
            variable.type = mxvm::VarType::VAR_INTEGER;
            variable.obj_name = program.name;
            variable.var_name = name;
            variable.var_value.int_value = 0;
            program.add_variable(program.name + "." + name, variable);
        }

        mxvm::Instruction invoke{};
        invoke.instruction = INVOKE;
        invoke.op1.op = "draw_text";
        invoke.op2.op = "renderer";
        invoke.op3.op = "font";
        for (const auto &value : {"text", "1", "2", "255", "255", "255", "255"}) {
            mxvm::Operand operand;
            operand.op = value;
            invoke.vop.push_back(operand);
        }
        program.add_instruction(invoke);

        std::ostringstream generated;
        program.generic_generateCode(true, generated);
        return check(contains(generated.str(),
                              "draw_text(mxv_TextCall_renderer, mxv_TextCall_font, "
                              "(const char *)(uintptr_t)mxv_TextCall_text"),
                     "text parameters must cast integer-carried VM pointers at the C ABI boundary");
    }

    bool test_generic_module_and_libc_calls() {
        mxvm::Program program;
        program.add_extern("sdl", "lock_texture", true);
        program.add_extern("io", "fsize", true);
        program.add_extern("std", "argv", true);
        program.add_extern("string", "delete", true);
        program.add_extern("std", "argc", true);

        mxvm::Instruction invoke{};
        invoke.instruction = INVOKE;
        invoke.op1.op = "argv";
        invoke.op2.op = "1";
        program.add_instruction(invoke);
        invoke.op1.op = "toupper";
        invoke.op2.op = "97";
        program.add_instruction(invoke);
        invoke.op1.op = "int_to_float";
        program.add_instruction(invoke);
        invoke.op1.op = "fsize";
        invoke.op2.op = "0";
        program.add_instruction(invoke);
        invoke.op1.op = "lock_texture";
        invoke.op3.op = "0";
        invoke.vop.push_back(invoke.op2);
        program.add_instruction(invoke);
        invoke.op1.op = "delete";
        invoke.op2.op = "\"abc\"";
        program.add_instruction(invoke);

        std::ostringstream generated;
        program.generic_generateCode(true, generated);
        const auto source = generated.str();
        return check(contains(source, "extern int64_t lock_texture(int64_t, void **, int64_t *);") &&
                     contains(source, "extern int64_t fsize(FILE *);") &&
                     contains(source, "extern const char * argv(int);") &&
                     contains(source, "extern char * delete_str(const char *, int64_t, int64_t);"),
                     "bundled modules must use the C prototypes of their actual link symbols") &&
               check(contains(source, "mxv_rax_i = (int64_t)(intptr_t)argv(1);") &&
                     contains(source, "mxv_rax_i = toupper(97);") &&
                     contains(source, "mxv_rax_f = int_to_float(97);") &&
                     not_contains(source, "extern void toupper") &&
                     not_contains(source, "extern int argc("),
                     "native calls must use their declared return type directly");
    }

    bool test_generic_local_lowering() {
        mxvm::Program program;
        program.name = "LocalTest";
        for (const std::string name : {"rbx", "rax", "index", "cells"}) {
            mxvm::Variable variable{};
            variable.type = name == "cells" ? mxvm::VarType::VAR_POINTER : mxvm::VarType::VAR_INTEGER;
            variable.obj_name = program.name;
            variable.var_name = name;
            variable.var_value.int_value = 0;
            program.add_variable(program.name + "." + name, variable);
        }
        const auto emit = [&](Inc op, std::string a = {}, std::string b = {}, std::string c = {}) {
            mxvm::Instruction ins{};
            ins.instruction = op;
            ins.op1.op = a;
            ins.op2.op = b;
            ins.op3.op = c;
            program.add_instruction(ins);
        };
        emit(ALLOC, "cells", "8", "4");
        emit(MOV, "index", "2");
        emit(PUSH, "index");
        emit(MOV, "rbx", "index");
        emit(CALL, "twice");
        emit(POP, "index");
        emit(STORE, "rax", "cells", "index");
        emit(LOAD, "rbx", "cells", "index");
        emit(EXIT, "rbx");
        program.add_label("twice", 9, false);
        emit(MOV, "rax", "rbx");
        emit(ADD, "rax", "rbx");
        emit(RET);
        std::ostringstream generated;
        program.generic_generateCode(false, generated);
        const auto source = generated.str();
        return check(contains(source, "static int64_t mxv_LocalTest_cells[4];") &&
                     contains(source, "static inline int64_t mxv_run_9(int64_t mxv_LocalTest_rbx)") &&
                     not_contains(source, "mxv_stack") && not_contains(source, "mxv_flags") &&
                     not_contains(source, "calloc(") && not_contains(source, "memcpy("),
                     "private arrays and balanced calls should use native C storage and signatures");
    }

    bool test_generic_unknown_signature() {
        mxvm::Program program;
        program.add_extern("custom", "unknown_signature", true);
        std::ostringstream generated;
        program.generic_generateCode(true, generated);
        if (!check(not_contains(generated.str(), "extern void unknown_signature"),
                   "unused imports without a known ABI must not get invented prototypes"))
            return false;
        mxvm::Instruction invoke{};
        invoke.instruction = INVOKE;
        invoke.op1.op = "unknown_signature";
        program.add_instruction(invoke);
        try {
            program.generic_generateCode(true, generated);
        } catch (const mx::Exception &error) {
            return check(contains(error.what(), "no native C signature for unknown_signature"),
                         "missing ABI diagnostic must identify the symbol");
        }
        return check(false, "invoked imports without a known ABI must be diagnosed");
    }

}

int main() {
    mxvm::Program program;
    bool passed = true;
    passed = test_control_flow_cleanup(program) && passed;
    passed = test_unreachable_code_cleanup(program) && passed;
    passed = test_conditional_branch_inversion(program) && passed;
    passed = test_redundant_register_move_and_store(program) && passed;
    passed = test_windows_stack_adjustment_cleanup(program) && passed;
    passed = test_windows_difference_forwarding(program) && passed;
    passed = test_native_lowering_scope() && passed;
    passed = test_darwin_prefixed_symbols(program) && passed;
    passed = test_native_mxvk_arguments() && passed;
    passed = test_generic_native_prototype() && passed;
    passed = test_generic_text_pointer_conversion() && passed;
    passed = test_generic_module_and_libc_calls() && passed;
    passed = test_generic_local_lowering() && passed;
    passed = test_generic_unknown_signature() && passed;
    if (passed)
        std::cout << "MXVM optimizer regression tests passed\n";
    return passed ? 0 : 1;
}
