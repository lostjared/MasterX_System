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
            "\tmovq $1, %rax\n"
            ".live:\n"
            "\tret\n";
        const std::string output = program.gen_optimize(input, mxvm::Platform::LINUX);
        return check(not_contains(output, "movq $1, %rax"),
                     "instruction after unconditional jump was retained") &&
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

}

int main() {
    mxvm::Program program;
    bool passed = true;
    passed = test_control_flow_cleanup(program) && passed;
    passed = test_unreachable_code_cleanup(program) && passed;
    passed = test_conditional_branch_inversion(program) && passed;
    passed = test_redundant_register_move_and_store(program) && passed;
    passed = test_windows_stack_adjustment_cleanup(program) && passed;
    passed = test_darwin_prefixed_symbols(program) && passed;
    passed = test_generic_native_prototype() && passed;
    if (passed)
        std::cout << "MXVM optimizer regression tests passed\n";
    return passed ? 0 : 1;
}
