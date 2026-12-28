#include "mxvm/icode.hpp"
#include <iostream>
#include <stdexcept>

namespace {
    void check(bool ok, const char *message) {
        if (!ok)
            throw std::runtime_error(message);
    }

    template<class Action>
    void expectError(Action action) {
        try {
            action();
        } catch (const mx::Exception &) {
            return;
        }
        throw std::runtime_error("Invalid input was accepted");
    }

    void testModuleParser() {
        using namespace mxvm;
        scan::token::Token<> token, copied, moved;
        check(token.getTokenType() == types::TokenType::TT_NULL, "Invalid default token");
        token.setToken(types::TokenType::TT_ID, "example");
        token.set_filename("example.mxvm");
        token.set_pos({4, 7});
        copied = token;
        moved = std::move(copied);
        check(moved.get_pos() == token.get_pos() && moved.get_filename() == token.get_filename(),
              "Token assignment lost the source location");

        ModuleParser parser(Mode::MODE_COMPILE, "example", "module example { extern run }");
        parser.scan();
        auto copy = parser;
        check(parser.parse(), "Valid module rejected");
        parser = copy;
        check(parser.next() && parser.match("module"), "Module assignment lost tokens");
        copy = parser;
        check(copy.next() && copy.match("example") && parser.match("module"), "Shared parser cursor");
        for (const auto source : {"", "module", "module example {", "module example { extern"}) {
            ModuleParser truncated(Mode::MODE_INTERPRET, "example", source);
            truncated.scan();
            expectError([&] { truncated.parse(); });
        }
    }

    mxvm::Instruction operands(std::string a, std::string b = {}, std::string c = {}) {
        mxvm::Instruction instruction{};
        instruction.op1.op = a;
        instruction.op1.type = mxvm::OperandType::OP_VARIABLE;
        instruction.op2.op = b;
        instruction.op3.op = c;
        return instruction;
    }

    void testMemory() {
        using namespace mxvm;
        Program vm;
        vm.name = "Test";
        auto &buffer = vm.vars["Test.buffer"];
        auto &alias = vm.vars["Test.alias"];
        auto &text = vm.vars["Test.text"];
        text.type = text.var_value.type = VarType::VAR_STRING;
        text.var_value.str_value = "stable";
        auto &number = vm.vars["Test.number"];
        number.type = number.var_value.type = VarType::VAR_INTEGER;
        number.var_value.int_value = 42;

        vm.exec_alloc(operands("buffer", "8", "1"));
        vm.exec_mov(operands("buffer", "Test.buffer"));
        check(buffer.var_value.owns && buffer.var_value.ptr_value, "Self assignment lost allocation");
        vm.exec_mov(operands("alias", "buffer"));
        auto access = operands("number", "alias", "1");
        access.vop.push_back(operands("1").op1);
        expectError([&] { vm.exec_store(access); });
        expectError([&] { vm.exec_load(access); });
        access.op3.op = "-1";
        expectError([&] { vm.exec_store(access); });
        expectError([&] { vm.exec_realloc(operands("buffer", "8", "2305843009213693952")); });

        vm.exec_store(operands("number", "buffer"));
        vm.exec_store(operands("text", "buffer"));
        text.var_value.str_value = "changed";
        vm.exec_realloc(operands("buffer", "8", "16"));
        check(alias.var_value.ptr_value == buffer.var_value.ptr_value, "Stale alias after resize");
        vm.exec_load(operands("text", "alias"));
        check(text.var_value.str_value == "stable", "Stored text lost after resize");
        vm.exec_store(operands("text", "buffer", "15"));
        vm.exec_realloc(operands("alias", "8", "1"));
        check(alias.var_value.owns && !buffer.var_value.owns, "Multiple resize owners");
        vm.exec_realloc(operands("buffer", "8", "0"));
        check(!alias.var_value.ptr_value && !buffer.var_value.ptr_value, "Dangling alias after free");
        vm.exec_alloc(operands("buffer", "8", "1"));
        vm.exec_lea(operands("buffer", "number"));
        expectError([&] { vm.exec_free(operands("buffer")); });
        expectError([&] { vm.exec_realloc(operands("buffer", "8", "2")); });
    }
}

int main() {
    try {
        testModuleParser();
        testMemory();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
