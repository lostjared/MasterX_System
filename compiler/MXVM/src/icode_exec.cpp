/**
 * @file icode_exec.cpp
 * @brief MXVM interpreter — executes intermediate code instructions at runtime
 * @author Jared Bruni
 */
#include "mxvm/icode.hpp"
#include <algorithm>
#include <cstring>
#include <deque>
#include <iomanip>
#include <iostream>

namespace mxvm {

    void Program::releaseOwnedPointer(Variable &dest) {
        // Keep an allocation alive when an assignment overwrites its owner.
        if (dest.type == VarType::VAR_POINTER && dest.var_value.ptr_value && dest.var_value.owns) {
            void *old_ptr = dest.var_value.ptr_value;
            Variable *new_owner = nullptr;
            for (auto &kv : vars) {
                if (&kv.second != &dest &&
                    kv.second.type == VarType::VAR_POINTER &&
                    kv.second.var_value.ptr_value == old_ptr) {
                    new_owner = &kv.second;
                    // String copies return a borrowed alias in %rax. Prefer a
                    // named variable since the next native call can replace %rax.
                    if (kv.first != "%rax")
                        break;
                }
            }
            if (new_owner) {
                new_owner->var_value.owns = true;
            } else {
                stored_strings.erase(reinterpret_cast<uintptr_t>(old_ptr));
                std::free(old_ptr);
            }
            dest.var_value.ptr_value = nullptr;
            dest.var_value.owns = false;
            dest.var_value.ptr_size = 0;
            dest.var_value.ptr_count = 0;
        }
    }

    static size_t accessWidth(VarType type) {
        switch (type) {
        case VarType::VAR_BYTE: return 1;
        case VarType::VAR_FLOAT: return sizeof(double);
        case VarType::VAR_STRING:
        case VarType::VAR_POINTER: return sizeof(void *);
        default: return sizeof(int64_t);
        }
    }

    static size_t checkedOffset(const char *operation, size_t index, size_t stride,
                                size_t width, size_t allocated) {
        if (!stride || stride > PTRDIFF_MAX || index > PTRDIFF_MAX / stride)
            throw mx::Exception(std::string(operation) + ": invalid index or stride");
        const auto offset = index * stride;
        // Stride controls spacing, not the number of bytes copied.
        if (allocated && (offset > allocated || width > allocated - offset))
            throw mx::Exception(std::string(operation) + ": index out of bounds, offset " +
                                std::to_string(offset) + " + width " + std::to_string(width) +
                                " exceeds allocated size " + std::to_string(allocated));
        return offset;
    }

    void Program::stop() {
        running = false;
    }

    void Program::flatten_inc(Program *root, Instruction &i) {
        if (root != this) {
            auto qualifyVar = [&](Operand &op) {
                if (op.op.empty())
                    return;
                if (op.type != OperandType::OP_VARIABLE)
                    return;
                if (!op.object.empty())
                    return;
                if (op.op.find('.') != std::string::npos)
                    return;

                std::string qualified = this->name + "." + op.op;
                if (vars.find(qualified) != vars.end()) {
                    op.object = this->name;
                    op.label = op.op;
                    op.op = qualified;
                }
            };
            auto qualifyLabel = [&](Operand &op) {
                if (op.op.empty())
                    return;
                if (op.op.find('.') != std::string::npos)
                    return;
                if (labels.find(op.op) != labels.end()) {
                    op.object = this->name;
                    op.label = op.op;
                    op.op = this->name + "." + op.op;
                }
            };
            Instruction ci = i;
            qualifyVar(ci.op1);
            qualifyVar(ci.op2);
            qualifyVar(ci.op3);
            for (auto &vo : ci.vop)
                qualifyVar(vo);
            switch (ci.instruction) {
            case CALL:
            case JMP:
            case JE:
            case JNE:
            case JL:
            case JLE:
            case JG:
            case JGE:
            case JZ:
            case JNZ:
            case JA:
            case JB:
                qualifyLabel(ci.op1);
                break;
            default:
                break;
            }
            root->add_instruction(ci);
            return;
        }
        root->add_instruction(i);
    }

    void Program::flatten_label(Program *root, int64_t offset, const std::string &label, bool func) {

        if (root != this) {
            root->add_label(this->name + "." + label, offset, func);
            return;
        }
        root->add_label(label, offset, func);
    }

    void Program::flatten_external(Program *root, const std::string &e, RuntimeFunction &r) {
        if (root->external_functions.find(e) == root->external_functions.end()) {
            root->external_functions[e] = r;
        }
    }

    void Program::flatten(Program *program) {
        if (program != this) {
            int64_t size = program->inc.size();
            for (auto &i : inc) {
                flatten_inc(program, i);
            }
            for (auto &lbl : labels) {
                flatten_label(program, lbl.second.first + size, lbl.first, lbl.second.second);
            }
            for (auto &e : external_functions) {
                flatten_external(program, e.first, e.second);
            }
        }

        for (auto &obj : objects) {
            if (obj.get() != program)
                obj->flatten(program);
        }
    }

    int Program::exec() {

        this->add_standard();

        if (inc.empty()) {
            std::cerr << "No instructions to execute\n";
            return EXIT_FAILURE;
        }
        exec_label_targets.clear();
        exec_label_targets.reserve(labels.size());
        for (const auto &[label, location] : labels) {
            if (location.first >= inc.size())
                throw mx::Exception("Label points outside instruction stream: " + label);
            exec_label_targets.emplace(label, static_cast<size_t>(location.first));
        }
        exec_variable_cache.clear();
        exec_variable_cache.reserve(vars.size());
        // Bind on first execution so unreachable operands never raise errors.
        // Keep bindings local to this run, including for flattened objects.
        struct Binding {
            Variable *dest = nullptr;
            Variable *left = nullptr;
            Variable *right = nullptr;
            VarType type = VarType::VAR_NULL;
            bool immediate = false;
        };
        std::vector<Binding> bindings(inc.size());
        std::deque<Variable> constants; // stable addresses as more literals are decoded
        auto resolve = [&](const Operand &op, VarType type) -> Variable * {
            if (isVariable(op.op))
                return &getVariable(op.op);
            return &constants.emplace_back(createTempVariable(type, op.op));
        };
        auto bind = [&](Binding &b, const Instruction &i) {
            if (!isVariable(i.op1.op))
                return;
            b.dest = &getVariable(i.op1.op);
            b.type = b.dest->type;
            if (b.type != VarType::VAR_INTEGER && b.type != VarType::VAR_FLOAT)
                return;
            if (i.instruction == MOV) {
                b.immediate = !isVariable(i.op2.op);
                b.right = resolve(i.op2, b.type);
            } else if (i.op3.op.empty()) {
                b.left = b.dest;
                b.right = resolve(i.op2, b.type);
            } else {
                b.left = resolve(i.op2, b.type);
                b.right = resolve(i.op3, b.type);
            }
        };
        // A move can change the destination type. In that case the original
        // handlers must interpret literals according to the current type.
        auto numeric = [&](Binding &b, const Instruction &i) {
            if (!b.dest)
                bind(b, i);
            return b.right && b.dest->type == b.type;
        };
        std::vector<size_t> targets(inc.size(), inc.size());
        auto branch = [&](bool taken, const Instruction &i) {
            if (!taken) {
                ++pc;
                return;
            }
            auto &target = targets[pc];
            if (target == inc.size()) {
                exec_jmp(i);
                target = pc;
            } else {
                pc = target;
            }
        };
        pc = 0;
        running = true;

        while (running && pc < inc.size()) {
            const Instruction &instr = inc[pc];
            auto &b = bindings[pc];
            if (mxvm::instruct_mode)
                std::cout << instr << "\n";

            switch (instr.instruction) {
            case MOV:
                if (!numeric(b, instr) || b.right->type != b.type) {
                    exec_mov(instr);
                } else if (!b.immediate) {
                    b.dest->var_value = b.right->var_value;
                } else {
                    if (b.type == VarType::VAR_INTEGER)
                        b.dest->var_value.int_value = b.right->var_value.int_value;
                    else
                        b.dest->var_value.float_value = b.right->var_value.float_value;
                    b.dest->var_value.type = b.type;
                }
                break;
            case ADD:
                if (numeric(b, instr))
                    addVariables(*b.dest, *b.left, *b.right);
                else
                    exec_add(instr);
                break;
            case SUB:
                if (numeric(b, instr))
                    subVariables(*b.dest, *b.left, *b.right);
                else
                    exec_sub(instr);
                break;
            case MUL:
                if (numeric(b, instr))
                    mulVariables(*b.dest, *b.left, *b.right);
                else
                    exec_mul(instr);
                break;
            case DIV:
                if (numeric(b, instr))
                    divVariables(*b.dest, *b.left, *b.right);
                else
                    exec_div(instr);
                break;
            case CMP:
            case FCMP:
                if (!b.left) {
                    auto type = instr.instruction == CMP ? VarType::VAR_INTEGER : VarType::VAR_FLOAT;
                    b.left = resolve(instr.op1, type);
                    b.right = resolve(instr.op2, type);
                }
                if (instr.instruction == CMP && b.left->type == VarType::VAR_INTEGER &&
                    b.right->type == VarType::VAR_INTEGER) {
                    auto x = b.left->var_value.int_value, y = b.right->var_value.int_value;
                    zero_flag = x == y;
                    less_flag = x < y;
                    greater_flag = x > y;
                } else if (b.left->type == VarType::VAR_FLOAT && b.right->type == VarType::VAR_FLOAT) {
                    double x = b.left->var_value.float_value, y = b.right->var_value.float_value;
                    zero_flag = x == y;
                    less_flag = x < y;
                    greater_flag = !zero_flag && !less_flag;
                } else if (instr.instruction == CMP) {
                    exec_cmp(instr);
                } else {
                    exec_fcmp(instr);
                }
                break;
            case JMP:
                branch(true, instr);
                continue;
            case JE:
            case JZ:
                branch(zero_flag, instr);
                continue;
            case JNE:
            case JNZ:
                branch(!zero_flag, instr);
                continue;
            case JL:
            case JB:
                branch(less_flag, instr);
                continue;
            case JLE:
            case JBE:
                branch(less_flag || zero_flag, instr);
                continue;
            case JG:
            case JA:
                branch(greater_flag, instr);
                continue;
            case JGE:
            case JAE:
                branch(greater_flag || zero_flag, instr);
                continue;
            case JC:
                exec_jc(instr);
                continue;
            case JNC:
                exec_jnc(instr);
                continue;
            case JP:
                exec_jp(instr);
                continue;
            case JNP:
                exec_jnp(instr);
                continue;
            case JO:
                exec_jo(instr);
                continue;
            case JNO:
                exec_jno(instr);
                continue;
            case JS:
                exec_js(instr);
                continue;
            case JNS:
                exec_jns(instr);
                continue;
            case LOAD:
                exec_load(instr);
                break;
            case STORE:
                exec_store(instr);
                break;
            case OR:
                exec_or(instr);
                break;
            case AND:
                exec_and(instr);
                break;
            case XOR:
                exec_xor(instr);
                break;
            case NOT:
                exec_not(instr);
                break;
            case MOD:
                exec_mod(instr);
                break;
            case PRINT:
                exec_print(instr);
                break;
            case ALLOC:
                exec_alloc(instr);
                break;
            case FREE:
                exec_free(instr);
                break;
            case EXIT:
                exec_exit(instr);
                return getExitCode();
            case GETLINE:
                exec_getline(instr);
                break;
            case PUSH:
                exec_push(instr);
                break;
            case POP:
                exec_pop(instr);
                break;
            case STACK_LOAD:
                exec_stack_load(instr);
                break;
            case STACK_STORE:
                exec_stack_store(instr);
                break;
            case STACK_SUB:
                exec_stack_sub(instr);
                break;
            case CALL: {
                auto &target = targets[pc];
                if (target == inc.size()) {
                    exec_call(instr);
                    target = pc;
                } else {
                    stack.push(static_cast<int64_t>(pc + 1));
                    pc = target;
                }
                continue;
            }
            case RET:
                exec_ret(instr);
                break;
            case STRING_PRINT:
                exec_string_print(instr);
                break;
            case DONE:
                exec_done(instr);
                return EXIT_SUCCESS;
            case TO_INT:
                exec_to_int(instr);
                break;
            case TO_FLOAT:
                exec_to_float(instr);
                break;
            case INVOKE:
                exec_invoke(instr);
                break;
            case RETURN:
                exec_return(instr);
                break;
            case NEG:
                exec_neg(instr);
                break;
            case LEA:
                exec_lea(instr);
                break;
            case REALLOC:
                exec_realloc(instr);
                break;
            default:
                throw mx::Exception("Unknown instruction: " + std::to_string(instr.instruction));
                break;
            }
            pc++;
        }
        return getExitCode();
    }

    void Program::exec_mov(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            std::cerr << "Error: MOV destination: " + instr.op1.op + "  must be a variable, not a constant\n";
            return;
        }
        Variable &dest = getVariable(instr.op1.op);

        if (isVariable(instr.op2.op)) {
            Variable &src = getVariable(instr.op2.op);
            if (&src == &dest)
                return;
            releaseOwnedPointer(dest);

            if (dest.type == VarType::VAR_INTEGER && src.type == VarType::VAR_FLOAT) {
                dest.var_value.int_value = static_cast<int64_t>(src.var_value.float_value);
                dest.var_value.type = VarType::VAR_INTEGER;
                return;
            } else if (dest.type == VarType::VAR_FLOAT && src.type == VarType::VAR_INTEGER) {
                dest.var_value.float_value = static_cast<double>(src.var_value.int_value);
                dest.var_value.type = VarType::VAR_FLOAT;
                return;
            }

            dest.var_value = src.var_value;
            dest.type = src.type;
            if (dest.type == VarType::VAR_POINTER || dest.type == VarType::VAR_EXTERN) {
                dest.var_value.owns = false;
            }
        } else {

            if (dest.type == VarType::VAR_POINTER) {
                const auto &v = instr.op2.op;
                const uintptr_t addr = (v == "null" || v == "NULL") ? 0 : std::stoull(v, nullptr, 0);
                releaseOwnedPointer(dest);
                dest.var_value.ptr_value = reinterpret_cast<void *>(addr);
                dest.var_value.ptr_size = dest.var_value.ptr_count = 0;
                dest.var_value.type = VarType::VAR_POINTER;
                dest.var_value.owns = false;
            } else {
                setVariableFromConstant(dest, instr.op2.op);
            }
        }
    }

    void Program::exec_add(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            std::cerr << "Error: ADD destination: " + instr.op1.op + " must be a variable, not a constant\n";
            return;
        }
        Variable &dest = getVariable(instr.op1.op);
        Variable *src1 = nullptr, *src2 = nullptr;
        Variable temp1, temp2;

        {
            VarType constType = (dest.type == VarType::VAR_POINTER) ? VarType::VAR_INTEGER : dest.type;
            if (instr.op3.op.empty()) {
                src1 = &dest;
                if (isVariable(instr.op2.op)) {
                    src2 = &getVariable(instr.op2.op);
                } else {
                    temp2 = createTempVariable(constType, instr.op2.op);
                    src2 = &temp2;
                }
            } else {
                if (isVariable(instr.op2.op)) {
                    src1 = &getVariable(instr.op2.op);
                } else {
                    temp1 = createTempVariable(constType, instr.op2.op);
                    src1 = &temp1;
                }
                if (isVariable(instr.op3.op)) {
                    src2 = &getVariable(instr.op3.op);
                } else {
                    temp2 = createTempVariable(constType, instr.op3.op);
                    src2 = &temp2;
                }
            }
        }

        addVariables(dest, *src1, *src2);
    }

    void Program::exec_sub(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            std::cerr << "Error: SUB destination must be a variable, not a constant\n";
            return;
        }
        Variable &dest = getVariable(instr.op1.op);

        Variable *src1 = nullptr, *src2 = nullptr;
        Variable temp1, temp2;

        {
            VarType constType = (dest.type == VarType::VAR_POINTER) ? VarType::VAR_INTEGER : dest.type;
            if (instr.op3.op.empty()) {
                src1 = &dest;
                if (isVariable(instr.op2.op)) {
                    src2 = &getVariable(instr.op2.op);
                } else {
                    temp2 = createTempVariable(constType, instr.op2.op);
                    src2 = &temp2;
                }
            } else {
                if (isVariable(instr.op2.op)) {
                    src1 = &getVariable(instr.op2.op);
                } else {
                    temp1 = createTempVariable(constType, instr.op2.op);
                    src1 = &temp1;
                }
                if (isVariable(instr.op3.op)) {
                    src2 = &getVariable(instr.op3.op);
                } else {
                    temp2 = createTempVariable(constType, instr.op3.op);
                    src2 = &temp2;
                }
            }
        }

        subVariables(dest, *src1, *src2);
    }

    void Program::exec_mul(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            std::cerr << "Error: MUL destination must be a variable, not a constant\n";
            return;
        }
        Variable &dest = getVariable(instr.op1.op);

        Variable *src1 = nullptr, *src2 = nullptr;
        Variable temp1, temp2;

        if (instr.op3.op.empty()) {
            src1 = &dest;
            if (isVariable(instr.op2.op)) {
                src2 = &getVariable(instr.op2.op);
            } else {
                temp2 = createTempVariable(dest.type, instr.op2.op);
                src2 = &temp2;
            }
        } else {
            if (isVariable(instr.op2.op)) {
                src1 = &getVariable(instr.op2.op);
            } else {
                temp1 = createTempVariable(dest.type, instr.op2.op);
                src1 = &temp1;
            }
            if (isVariable(instr.op3.op)) {
                src2 = &getVariable(instr.op3.op);
            } else {
                temp2 = createTempVariable(dest.type, instr.op3.op);
                src2 = &temp2;
            }
        }

        mulVariables(dest, *src1, *src2);
    }

    void Program::exec_div(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            std::cerr << "Error: DIV destination must be a variable, not a constant\n";
            return;
        }
        Variable &dest = getVariable(instr.op1.op);

        Variable *src1 = nullptr, *src2 = nullptr;
        Variable temp1, temp2;

        if (instr.op3.op.empty()) {
            src1 = &dest;
            if (isVariable(instr.op2.op)) {
                src2 = &getVariable(instr.op2.op);
            } else {
                temp2 = createTempVariable(dest.type, instr.op2.op);
                src2 = &temp2;
            }
        } else {
            if (isVariable(instr.op2.op)) {
                src1 = &getVariable(instr.op2.op);
            } else {
                temp1 = createTempVariable(dest.type, instr.op2.op);
                src1 = &temp1;
            }
            if (isVariable(instr.op3.op)) {
                src2 = &getVariable(instr.op3.op);
            } else {
                temp2 = createTempVariable(dest.type, instr.op3.op);
                src2 = &temp2;
            }
        }

        divVariables(dest, *src1, *src2);
    }

    void Program::exec_cmp(const Instruction &instr) {
        Variable *var1 = nullptr;
        Variable *var2 = nullptr;
        Variable temp1, temp2;

        if (isVariable(instr.op1.op)) {
            var1 = &getVariable(instr.op1.op);
        } else {
            temp1 = createTempVariable(VarType::VAR_INTEGER, instr.op1.op);
            var1 = &temp1;
        }
        if (isVariable(instr.op2.op)) {
            var2 = &getVariable(instr.op2.op);
        } else {
            temp2 = createTempVariable(VarType::VAR_INTEGER, instr.op2.op);
            var2 = &temp2;
        }
        zero_flag = false;
        less_flag = false;
        greater_flag = false;
        if ((var1->type == VarType::VAR_INTEGER || var1->type == VarType::VAR_BYTE) &&
            (var2->type == VarType::VAR_INTEGER || var2->type == VarType::VAR_BYTE)) {
            int64_t val1 = var1->var_value.int_value;
            int64_t val2 = var2->var_value.int_value;
            if (val1 == val2)
                zero_flag = true;
            else if (val1 < val2)
                less_flag = true;
            else
                greater_flag = true;
        } else if (var1->type == VarType::VAR_FLOAT && var2->type == VarType::VAR_FLOAT) {
            double val1 = var1->var_value.float_value;
            double val2 = var2->var_value.float_value;
            if (val1 == val2)
                zero_flag = true;
            else if (val1 < val2)
                less_flag = true;
            else
                greater_flag = true;
        } else if (var1->type == VarType::VAR_FLOAT && (var2->type == VarType::VAR_INTEGER || var2->type == VarType::VAR_BYTE)) {
            double val1 = var1->var_value.float_value;
            double val2 = static_cast<double>(var2->var_value.int_value);
            if (val1 == val2)
                zero_flag = true;
            else if (val1 < val2)
                less_flag = true;
            else
                greater_flag = true;
        } else if ((var1->type == VarType::VAR_INTEGER || var1->type == VarType::VAR_BYTE) && var2->type == VarType::VAR_FLOAT) {
            double val1 = static_cast<double>(var1->var_value.int_value);
            double val2 = var2->var_value.float_value;
            if (val1 == val2)
                zero_flag = true;
            else if (val1 < val2)
                less_flag = true;
            else
                greater_flag = true;
        } else if (var1->type == VarType::VAR_POINTER && var2->type == VarType::VAR_POINTER) {
            uintptr_t val1 = reinterpret_cast<uintptr_t>(var1->var_value.ptr_value);
            uintptr_t val2 = reinterpret_cast<uintptr_t>(var2->var_value.ptr_value);
            if (val1 == val2)
                zero_flag = true;
            else if (val1 < val2)
                less_flag = true;
            else
                greater_flag = true;
        } else if (var1->type == VarType::VAR_POINTER && (var2->type == VarType::VAR_INTEGER || var2->type == VarType::VAR_BYTE)) {
            uintptr_t val1 = reinterpret_cast<uintptr_t>(var1->var_value.ptr_value);
            uint64_t val2 = var2->var_value.int_value;
            if (val1 == val2)
                zero_flag = true;
            else if (val1 < val2)
                less_flag = true;
            else
                greater_flag = true;
        } else if ((var1->type == VarType::VAR_INTEGER || var1->type == VarType::VAR_BYTE) && var2->type == VarType::VAR_POINTER) {
            uint64_t val1 = var1->var_value.int_value;
            uintptr_t val2 = reinterpret_cast<uintptr_t>(var2->var_value.ptr_value);
            if (val1 == val2)
                zero_flag = true;
            else if (val1 < val2)
                less_flag = true;
            else
                greater_flag = true;
        } else {
            throw mx::Exception("cmp: unsupported type combination: " +
                                var1->toString() + " vs " + var2->toString());
        }
    }

    void Program::exec_jmp(const Instruction &instr) {
        auto it = exec_label_targets.find(instr.op1.op);
        if (it != exec_label_targets.end()) {
            pc = it->second;
        } else {
            throw mx::Exception("Label not found: " + instr.op1.op);
        }
    }

    void Program::exec_print(const Instruction &instr) {
        std::string format;
        std::vector<Variable> tempArgs;
        std::vector<Variable *> args;
        if (isVariable(instr.op1.op)) {
            Variable &fmt = getVariable(instr.op1.op);
            if (fmt.type != VarType::VAR_STRING)
                throw mx::Exception("PRINT format must be a string variable");
            format = fmt.var_value.str_value;
        } else {
            format = instr.op1.op;
        }
        auto getArgVariable = [&](const Operand &op, VarType type = VarType::VAR_INTEGER) -> Variable * {
            if (isVariable(op.op)) {
                return &getVariable(op.op);
            } else {
                if (op.type == OperandType::OP_VARIABLE) {
                    throw mx::Exception("Instruction variable not defined: " + op.op);
                }
                tempArgs.push_back(createTempVariable(type, op.op));
                return &tempArgs.back();
            }
        };
        if (!instr.op2.op.empty()) {
            args.push_back(getArgVariable(instr.op2));
        }
        if (!instr.op3.op.empty()) {
            args.push_back(getArgVariable(instr.op3));
        }
        for (const auto &vop : instr.vop) {
            if (!vop.op.empty()) {
                args.push_back(getArgVariable(vop));
            }
        }
        printFormatted(format, args);
    }

    void Program::exec_exit(const Instruction &instr) {
        int exit_code = 0;
        if (!instr.op1.op.empty()) {
            if (isVariable(instr.op1.op)) {
                exit_code = getVariable(instr.op1.op).var_value.int_value;
            } else {
                exit_code = std::stoll(instr.op1.op, nullptr, 0);
            }
        }
        exitCode = exit_code;
        stop();
    }

    Variable &Program::getVariable(const std::string &n) {
        if (auto *variable = findVariable(n))
            return *variable;
        throw mx::Exception("Variable not found: " + name + "." + n);
    }

    Variable *Program::findVariable(const std::string &n) {
        auto cached = exec_variable_cache.find(n);
        if (cached != exec_variable_cache.end())
            return cached->second;

        auto cache = [&](Variable &v) -> Variable * {
            exec_variable_cache[n] = &v;
            return &v;
        };
        auto rax_pos = n.find("%");
        if (rax_pos != std::string::npos) {
            auto dot = n.find(".");
            if (dot != std::string::npos) {
                std::string n_ = n.substr(dot + 1);
                auto e = vars.find(n_);
                if (e != vars.end())
                    return cache(e->second);
            } else {
                auto e = vars.find(n);
                if (e != vars.end())
                    return cache(e->second);
            }
        }
        auto pos = n.find(".");
        if (pos == std::string::npos) {
            auto it = vars.find(name + "." + n);
            if (it != vars.end()) {
                return cache(it->second);
            }
        } else {
            auto it = vars.find(n);
            if (it != vars.end())
                return cache(it->second);
        }

        if (Program::base != nullptr) {
            for (auto &obj : Base::base->object_map) {
                if (pos == std::string::npos) {
                    auto it = obj.second->vars.find(name + "." + n);
                    if (it != obj.second->vars.end())
                        return cache(it->second);
                } else {
                    auto it = obj.second->vars.find(n);
                    if (it != obj.second->vars.end())
                        return cache(it->second);
                }
            }
        }
        return nullptr;
    }

    bool Program::isVariable(const std::string &n) {
        if (exec_variable_cache.contains(n))
            return true;

        auto rax_pos = n.find("%");

        if (rax_pos != std::string::npos) {
            return true;
        }

        if (Program::base != nullptr) {
            for (auto &obj : Base::base->object_map) {
                auto it = obj.second->vars.find(n);
                if (it != obj.second->vars.end()) {
                    return true;
                }

                it = obj.second->vars.find(name + "." + n);
                if (it != obj.second->vars.end())
                    return true;
            }
        }

        if (vars.find(name + "." + n) != vars.end())
            return true;

        if (vars.find(n) != vars.end())
            return true;

        return false;
    }

    bool Program::validateNames(Validator &v) {
        for (auto &variable : v.var_names) {
            auto it = vars.find(variable.second->getTokenValue());
            if (it == vars.end()) {
                for (auto &o : objects) {
                    if (o->name == variable.first && !o->isVariable(variable.second->getTokenValue())) {
                        throw mx::Exception("Syntax Error: Argument variable not defined: Object: " +
                                            variable.first + " variable: " +
                                            variable.second->getTokenValue() +
                                            " at line " + std::to_string(variable.second->getLine()));
                    }
                }
            }
        }
        return true;
    }

    void Program::setVariableFromString(Variable &var, const std::string &value) {
        if (var.type == VarType::VAR_INTEGER) {
            if (value.starts_with("0x") || value.starts_with("0X")) {
                var.var_value.int_value = std::stoll(value, nullptr, 16);
            } else {
                var.var_value.int_value = std::stoll(value);
            }
            var.var_value.type = VarType::VAR_INTEGER;
        } else if (var.type == VarType::VAR_FLOAT) {
            var.var_value.float_value = std::stod(value);
            var.var_value.type = VarType::VAR_FLOAT;
        } else if (var.type == VarType::VAR_STRING) {
            var.var_value.str_value = value;
            var.var_value.type = VarType::VAR_STRING;
        }
    }
    void Program::addVariables(Variable &dest, Variable &src1, Variable &src2) {
        if (dest.type == VarType::VAR_POINTER) {
            char *base = static_cast<char *>(src1.var_value.ptr_value);
            int64_t offset = (src2.type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src2.var_value.float_value) : src2.var_value.int_value;
            dest.var_value.ptr_value = base + offset;
            dest.var_value.type = VarType::VAR_POINTER;
            dest.var_value.owns = false;
        } else if (dest.type == VarType::VAR_INTEGER) {
            int64_t v1 = (src1.type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src1.var_value.float_value) : src1.var_value.int_value;
            int64_t v2 = (src2.type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src2.var_value.float_value) : src2.var_value.int_value;
            dest.var_value.int_value = v1 + v2;
            dest.var_value.type = VarType::VAR_INTEGER;
        } else if (dest.type == VarType::VAR_FLOAT) {
            double v1 = (src1.type == VarType::VAR_INTEGER) ? static_cast<double>(src1.var_value.int_value) : src1.var_value.float_value;
            double v2 = (src2.type == VarType::VAR_INTEGER) ? static_cast<double>(src2.var_value.int_value) : src2.var_value.float_value;
            dest.var_value.float_value = v1 + v2;
            dest.var_value.type = VarType::VAR_FLOAT;
        }
    }

    void Program::subVariables(Variable &dest, Variable &src1, Variable &src2) {
        if (dest.type == VarType::VAR_POINTER) {
            char *base = static_cast<char *>(src1.var_value.ptr_value);
            int64_t offset = (src2.type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src2.var_value.float_value) : src2.var_value.int_value;
            dest.var_value.ptr_value = base - offset;
            dest.var_value.type = VarType::VAR_POINTER;
            dest.var_value.owns = false;
        } else if (dest.type == VarType::VAR_INTEGER) {
            int64_t v1 = (src1.type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src1.var_value.float_value) : src1.var_value.int_value;
            int64_t v2 = (src2.type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src2.var_value.float_value) : src2.var_value.int_value;
            dest.var_value.int_value = v1 - v2;
            dest.var_value.type = VarType::VAR_INTEGER;
        } else if (dest.type == VarType::VAR_FLOAT) {
            double v1 = (src1.type == VarType::VAR_INTEGER) ? static_cast<double>(src1.var_value.int_value) : src1.var_value.float_value;
            double v2 = (src2.type == VarType::VAR_INTEGER) ? static_cast<double>(src2.var_value.int_value) : src2.var_value.float_value;
            dest.var_value.float_value = v1 - v2;
            dest.var_value.type = VarType::VAR_FLOAT;
        }
    }

    void Program::mulVariables(Variable &dest, Variable &src1, Variable &src2) {
        if (dest.type == VarType::VAR_INTEGER) {
            int64_t v1 = (src1.type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src1.var_value.float_value) : src1.var_value.int_value;
            int64_t v2 = (src2.type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src2.var_value.float_value) : src2.var_value.int_value;
            dest.var_value.int_value = v1 * v2;
            dest.var_value.type = VarType::VAR_INTEGER;
        } else if (dest.type == VarType::VAR_FLOAT) {
            double v1 = (src1.type == VarType::VAR_INTEGER) ? static_cast<double>(src1.var_value.int_value) : src1.var_value.float_value;
            double v2 = (src2.type == VarType::VAR_INTEGER) ? static_cast<double>(src2.var_value.int_value) : src2.var_value.float_value;
            dest.var_value.float_value = v1 * v2;
            dest.var_value.type = VarType::VAR_FLOAT;
        }
    }

    void Program::divVariables(Variable &dest, Variable &src1, Variable &src2) {
        if (dest.type == VarType::VAR_INTEGER) {
            int64_t v1 = (src1.type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src1.var_value.float_value) : src1.var_value.int_value;
            int64_t v2 = (src2.type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src2.var_value.float_value) : src2.var_value.int_value;
            if (v2 == 0) {
                throw mx::Exception("DIV: integer division by zero");
            }
            if (v1 == INT64_MIN && v2 == -1) {
                throw mx::Exception("DIV: signed integer overflow (INT64_MIN / -1)");
            }
            dest.var_value.int_value = v1 / v2;
            dest.var_value.type = VarType::VAR_INTEGER;
        } else if (dest.type == VarType::VAR_FLOAT) {
            double v1 = (src1.type == VarType::VAR_INTEGER) ? static_cast<double>(src1.var_value.int_value) : src1.var_value.float_value;
            double v2 = (src2.type == VarType::VAR_INTEGER) ? static_cast<double>(src2.var_value.int_value) : src2.var_value.float_value;
            if (v2 == 0.0) {
                throw mx::Exception("DIV: floating-point division by zero");
            }
            dest.var_value.float_value = v1 / v2;
            dest.var_value.type = VarType::VAR_FLOAT;
        }
    }

    void Program::exec_load(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("LOAD destination must be a variable");
        }
        Variable &dest = getVariable(instr.op1.op);
        void *ptr = nullptr;
        size_t allocated_size = 0;

        bool is_string_source = false;

        if (isVariable(instr.op2.op)) {
            Variable &ptrVar = getVariable(instr.op2.op);
            if (ptrVar.type != VarType::VAR_POINTER && ptrVar.type != VarType::VAR_STRING) {
                throw mx::Exception("LOAD source must be a valid pointer/string buffer");
            }
            if (ptrVar.type == VarType::VAR_POINTER) {
                ptr = ptrVar.var_value.ptr_value;
                allocated_size = ptrVar.var_value.ptr_size * ptrVar.var_value.ptr_count;
            } else {

                ptr = (void *)ptrVar.var_value.str_value.data();
                allocated_size = ptrVar.var_value.str_value.size() + 1;
                is_string_source = true;
            }
        } else {
            throw mx::Exception("LOAD source must be a pointer variable");
        }

        if (ptr == nullptr) {

            switch (dest.type) {
            case VarType::VAR_INTEGER:
            case VarType::VAR_BYTE:
                dest.var_value.int_value = 0;
                break;
            case VarType::VAR_FLOAT:
                dest.var_value.float_value = 0.0;
                break;
            case VarType::VAR_POINTER:
                releaseOwnedPointer(dest);
                dest.var_value.ptr_value = nullptr;
                dest.var_value.ptr_size = dest.var_value.ptr_count = 0;
                break;
            case VarType::VAR_STRING:
                dest.var_value.str_value = "";
                break;
            default:

                break;
            }
            dest.var_value.type = dest.type;
            return;
        }

        size_t index = 0;
        if (!instr.op3.op.empty()) {
            if (isVariable(instr.op3.op)) {
                index = static_cast<size_t>(getVariable(instr.op3.op).var_value.int_value);
            } else {
                index = static_cast<size_t>(std::stoll(instr.op3.op, nullptr, 0));
            }
        }

        size_t stride = 8;
        if (!instr.vop.empty() && !instr.vop[0].op.empty()) {
            const auto &sizeOp = instr.vop[0];
            if (isVariable(sizeOp.op)) {
                stride = static_cast<size_t>(getVariable(sizeOp.op).var_value.int_value);
            } else {
                stride = static_cast<size_t>(std::stoll(sizeOp.op, nullptr, 0));
            }
        }

        const auto width = is_string_source && dest.type == VarType::VAR_STRING ? 1 : accessWidth(dest.type);
        const auto offset = checkedOffset("LOAD", index, stride, width, allocated_size);

        try {
            char *base = static_cast<char *>(ptr) + offset;

            switch (dest.type) {
            case VarType::VAR_INTEGER:
                std::memcpy(&dest.var_value.int_value, base, sizeof(int64_t));
                dest.var_value.type = VarType::VAR_INTEGER;
                break;
            case VarType::VAR_BYTE:
                dest.var_value.int_value = 0;
                std::memcpy(&dest.var_value.int_value, base, 1);
                dest.var_value.type = VarType::VAR_BYTE;
                break;
            case VarType::VAR_FLOAT:
                std::memcpy(&dest.var_value.float_value, base, sizeof(double));
                dest.var_value.type = VarType::VAR_FLOAT;
                break;
            case VarType::VAR_POINTER: {
                void *loaded = nullptr;
                std::memcpy(&loaded, base, sizeof(loaded));
                if (loaded != dest.var_value.ptr_value) {
                    releaseOwnedPointer(dest);
                    dest.var_value.ptr_value = loaded;
                    dest.var_value.ptr_size = dest.var_value.ptr_count = 0;
                    dest.var_value.owns = false;
                }
                dest.var_value.type = VarType::VAR_POINTER;
                break;
            }
            case VarType::VAR_STRING:
                if (is_string_source) {

                    dest.var_value.str_value = std::string(1, *(base));
                } else {

                    const char *str_ptr = nullptr;
                    std::memcpy(&str_ptr, base, sizeof(str_ptr));
                    if (str_ptr != nullptr) {

                        dest.var_value.str_value = str_ptr;
                    } else {
                        dest.var_value.str_value = "";
                    }
                }
                dest.var_value.type = VarType::VAR_STRING;
                break;
            default:
                throw mx::Exception("LOAD: unsupported destination type");
            }
        } catch (const std::exception &e) {
            throw mx::Exception(std::string("LOAD: memory access error: ") + e.what());
        } catch (...) {
            throw mx::Exception("LOAD: unknown memory access error");
        }
    }

    /**
     * @brief Execute a STORE instruction — write a value into a pointer at a given offset.
     *
     * Supports integer, float, pointer, byte, and string source types.
     * For constants the full 8-byte integer representation is always stored,
     * regardless of the stride operand, to prevent partial-write corruption
     * when storing values larger than one byte.
     *
     * @param instr  Instruction with op1 = source, op2 = destination pointer,
     *               op3 = index, vop[0] = stride.
     */
    void Program::exec_store(const Instruction &instr) {
        void *ptr = nullptr;
        size_t allocated_size = 0;
        bool is_owned = false;

        if (!isVariable(instr.op2.op)) {
            throw mx::Exception("STORE destination must be a variable or register");
        }

        Variable &ptrVar = getVariable(instr.op2.op);

        if (ptrVar.type == VarType::VAR_POINTER) {
            if (ptrVar.var_value.ptr_value == nullptr) {
                throw mx::Exception("STORE destination pointer is null: " + ptrVar.var_name);
            }
            ptr = ptrVar.var_value.ptr_value;
            allocated_size = ptrVar.var_value.ptr_size * ptrVar.var_value.ptr_count;
            is_owned = ptrVar.var_value.owns;
        } else if (ptrVar.type == VarType::VAR_INTEGER) {
            if (ptrVar.var_value.int_value == 0) {
                throw mx::Exception("STORE destination contains null pointer: " + ptrVar.var_name);
            }
            ptr = reinterpret_cast<void *>(static_cast<uintptr_t>(ptrVar.var_value.int_value));

        } else {
            throw mx::Exception("STORE destination must be a pointer or integer containing a pointer address");
        }

        size_t index = 0;
        if (!instr.op3.op.empty()) {
            if (isVariable(instr.op3.op)) {
                index = static_cast<size_t>(getVariable(instr.op3.op).var_value.int_value);
            } else {
                index = static_cast<size_t>(std::stoll(instr.op3.op, nullptr, 0));
            }
        }

        size_t stride = 8;
        if (!instr.vop.empty() && !instr.vop[0].op.empty()) {
            const auto &sizeOp = instr.vop[0];
            if (isVariable(sizeOp.op)) {
                stride = static_cast<size_t>(getVariable(sizeOp.op).var_value.int_value);
            } else {
                stride = static_cast<size_t>(std::stoll(sizeOp.op, nullptr, 0));
            }
        }

        const auto type = instr.op1.type == OperandType::OP_CONSTANT
            ? VarType::VAR_INTEGER : getVariable(instr.op1.op).type;
        const auto offset = checkedOffset("STORE", index, stride, accessWidth(type), allocated_size);
        char *base = static_cast<char *>(ptr) + offset;

        if (instr.op1.type == OperandType::OP_CONSTANT) {
            int64_t cval = std::stoll(instr.op1.op, nullptr, 0);
            std::memcpy(base, &cval, sizeof(int64_t));
        } else {
            Variable &src = getVariable(instr.op1.op);
            switch (src.type) {
            case VarType::VAR_INTEGER:
                std::memcpy(base, &src.var_value.int_value, sizeof(int64_t));
                break;
            case VarType::VAR_BYTE: {
                uint8_t byte_val = static_cast<uint8_t>(src.var_value.int_value & 0xFF);
                std::memcpy(base, &byte_val, 1);
                break;
            }
            case VarType::VAR_FLOAT:
                std::memcpy(base, &src.var_value.float_value, sizeof(double));
                break;
            case VarType::VAR_POINTER:
                std::memcpy(base, &src.var_value.ptr_value, sizeof(src.var_value.ptr_value));
                break;
            case VarType::VAR_STRING: {

                const char *text = src.var_value.str_value.c_str();
                if (is_owned || allocated_size) {
                    auto &copy = stored_strings[reinterpret_cast<uintptr_t>(ptr)][offset];
                    copy = src.var_value.str_value;
                    text = copy.c_str();
                }
                std::memcpy(base, &text, sizeof(text));
                break;
            }
            default:
                throw mx::Exception("STORE: unsupported source type");
            }
        }
    }
    void Program::exec_and(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("AND destination must be a variable");
        }
        Variable &dest = getVariable(instr.op1.op);
        int64_t v1, v2;
        if (instr.op3.op.empty()) {
            v1 = dest.var_value.int_value;
            v2 = isVariable(instr.op2.op) ? getVariable(instr.op2.op).var_value.int_value : std::stoll(instr.op2.op, nullptr, 0);
        } else {
            v1 = isVariable(instr.op2.op) ? getVariable(instr.op2.op).var_value.int_value : std::stoll(instr.op2.op, nullptr, 0);
            v2 = isVariable(instr.op3.op) ? getVariable(instr.op3.op).var_value.int_value : std::stoll(instr.op3.op, nullptr, 0);
        }
        dest.var_value.int_value = v1 & v2;
        dest.var_value.type = VarType::VAR_INTEGER;
    }

    void Program::exec_or(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("OR destination must be a variable");
        }
        Variable &dest = getVariable(instr.op1.op);
        int64_t v1, v2;
        if (instr.op3.op.empty()) {
            v1 = dest.var_value.int_value;
            v2 = isVariable(instr.op2.op) ? getVariable(instr.op2.op).var_value.int_value : std::stoll(instr.op2.op, nullptr, 0);
        } else {
            v1 = isVariable(instr.op2.op) ? getVariable(instr.op2.op).var_value.int_value : std::stoll(instr.op2.op, nullptr, 0);
            v2 = isVariable(instr.op3.op) ? getVariable(instr.op3.op).var_value.int_value : std::stoll(instr.op3.op, nullptr, 0);
        }
        dest.var_value.int_value = v1 | v2;
        dest.var_value.type = VarType::VAR_INTEGER;
    }

    void Program::exec_xor(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("XOR destination must be a variable");
        }
        Variable &dest = getVariable(instr.op1.op);
        int64_t v1, v2;
        if (instr.op3.op.empty()) {
            v1 = dest.var_value.int_value;
            v2 = isVariable(instr.op2.op) ? getVariable(instr.op2.op).var_value.int_value : std::stoll(instr.op2.op, nullptr, 0);
        } else {
            v1 = isVariable(instr.op2.op) ? getVariable(instr.op2.op).var_value.int_value : std::stoll(instr.op2.op, nullptr, 0);
            v2 = isVariable(instr.op3.op) ? getVariable(instr.op3.op).var_value.int_value : std::stoll(instr.op3.op, nullptr, 0);
        }
        dest.var_value.int_value = v1 ^ v2;
        dest.var_value.type = VarType::VAR_INTEGER;
    }

    void Program::exec_alloc(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("ALLOC destination must be a variable");
        }
        Variable &dest = getVariable(instr.op1.op);
        int64_t size = 0;
        int64_t count = 1;

        if (!instr.op2.op.empty()) {
            if (isVariable(instr.op2.op)) {
                size = getVariable(instr.op2.op).var_value.int_value;
            } else {
                size = std::stoll(instr.op2.op, nullptr, 0);
            }
        }

        if (!instr.op3.op.empty()) {
            if (isVariable(instr.op3.op)) {
                count = getVariable(instr.op3.op).var_value.int_value;
            } else {
                count = std::stoll(instr.op3.op, nullptr, 0);
            }
        }
        if (size <= 0 || count <= 0) {
            throw mx::Exception("ALLOC: size and count must be positive");
        }
        if (static_cast<uint64_t>(count) > SIZE_MAX / static_cast<uint64_t>(size))
            throw mx::Exception("ALLOC: allocation size overflow");
        void *data = std::calloc(static_cast<size_t>(count), static_cast<size_t>(size));
        if (!data)
            throw mx::Exception("ALLOC failed: calloc returned nullptr");
        releaseOwnedPointer(dest);
        dest.type = VarType::VAR_POINTER;
        dest.var_value.type = VarType::VAR_POINTER;
        dest.var_value.ptr_value = data;
        dest.var_value.ptr_size = size;
        dest.var_value.ptr_count = count;
        dest.var_value.owns = true;
    }
    void Program::exec_free(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("FREE argument must be a variable");
        }
        Variable &var = getVariable(instr.op1.op);
        if (var.type == VarType::VAR_POINTER && var.var_value.ptr_value != nullptr) {
            void *ptr_to_free = var.var_value.ptr_value;
            // LEA addresses point into VM variables, never into malloc storage.
            for (const auto &[key, candidate] : vars) {
                if (ptr_to_free == &candidate.var_value.int_value)
                    throw mx::Exception("FREE: cannot free the address of a variable");
            }
            stored_strings.erase(reinterpret_cast<uintptr_t>(ptr_to_free));
            // Clear this variable
            var.var_value.ptr_value = nullptr;
            var.var_value.owns = false;
            var.var_value.ptr_size = 0;
            var.var_value.ptr_count = 0;
            // Clear any other variables pointing to the same address to prevent double-free
            for (auto &kv : vars) {
                if (&kv.second != &var &&
                    kv.second.type == VarType::VAR_POINTER &&
                    kv.second.var_value.ptr_value == ptr_to_free) {
                    kv.second.var_value.ptr_value = nullptr;
                    kv.second.var_value.owns = false;
                    kv.second.var_value.ptr_size = 0;
                    kv.second.var_value.ptr_count = 0;
                }
            }
            std::free(ptr_to_free);
        }
    }

    void Program::exec_lea(const Instruction &instr) {
        if (!isVariable(instr.op1.op))
            throw mx::Exception("LEA destination must be a variable");
        if (!isVariable(instr.op2.op))
            throw mx::Exception("LEA source must be a variable");

        Variable &dest = getVariable(instr.op1.op);
        Variable &src = getVariable(instr.op2.op);

        releaseOwnedPointer(dest);
        dest.type = VarType::VAR_POINTER;
        dest.var_value.type = VarType::VAR_POINTER;

        switch (src.type) {
        case VarType::VAR_INTEGER:
        case VarType::VAR_BYTE:
            dest.var_value.ptr_value = &src.var_value.int_value;
            dest.var_value.ptr_size = sizeof(int64_t);
            break;
        case VarType::VAR_FLOAT:
            dest.var_value.ptr_value = &src.var_value.float_value;
            dest.var_value.ptr_size = sizeof(double);
            break;
        case VarType::VAR_POINTER:
            dest.var_value.ptr_value = &src.var_value.ptr_value;
            dest.var_value.ptr_size = sizeof(void *);
            break;
        default:
            dest.var_value.ptr_value = &src.var_value.int_value;
            dest.var_value.ptr_size = sizeof(int64_t);
            break;
        }
        dest.var_value.ptr_count = 1;
        dest.var_value.owns = false;
    }

    void Program::exec_not(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("NOT destination must be a variable");
        }
        Variable &dest = getVariable(instr.op1.op);
        if (dest.var_value.type != VarType::VAR_INTEGER) {
            throw mx::Exception("Error NOT bitwise operation must be on integer value");
        }
        dest.var_value.int_value = (dest.var_value.int_value == 0) ? 1 : 0;
        dest.var_value.type = VarType::VAR_INTEGER;
    }

    void Program::exec_mod(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            std::cerr << "Error: MOD destination must be a variable, not a constant\n";
            return;
        }
        Variable &dest = getVariable(instr.op1.op);

        Variable *src1 = nullptr, *src2 = nullptr;
        Variable temp1, temp2;

        if (instr.op3.op.empty()) {
            src1 = &dest;
            if (isVariable(instr.op2.op)) {
                src2 = &getVariable(instr.op2.op);
            } else {
                temp2 = createTempVariable(dest.type, instr.op2.op);
                src2 = &temp2;
            }
        } else {
            if (isVariable(instr.op2.op)) {
                src1 = &getVariable(instr.op2.op);
            } else {
                temp1 = createTempVariable(dest.type, instr.op2.op);
                src1 = &temp1;
            }
            if (isVariable(instr.op3.op)) {
                src2 = &getVariable(instr.op3.op);
            } else {
                temp2 = createTempVariable(dest.type, instr.op3.op);
                src2 = &temp2;
            }
        }

        if (dest.type == VarType::VAR_INTEGER || dest.type == VarType::VAR_BYTE) {
            int64_t v1 = (src1->type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src1->var_value.float_value) : src1->var_value.int_value;
            int64_t v2 = (src2->type == VarType::VAR_FLOAT) ? static_cast<int64_t>(src2->var_value.float_value) : src2->var_value.int_value;
            if (v2 == 0) {
                throw mx::Exception("MOD: integer modulo by zero");
            } else {
                dest.var_value.int_value = v1 % v2;
            }
            dest.var_value.type = VarType::VAR_INTEGER;
        } else {
            std::cerr << "MOD only supports integer types\n";
        }
    }

    void Program::exec_je(const Instruction &instr) {
        if (zero_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jne(const Instruction &instr) {
        if (!zero_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jl(const Instruction &instr) {
        if (less_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jle(const Instruction &instr) {
        if (less_flag || zero_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jg(const Instruction &instr) {
        if (greater_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jge(const Instruction &instr) {
        if (greater_flag || zero_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jz(const Instruction &instr) {
        if (zero_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jnz(const Instruction &instr) {
        if (!zero_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_ja(const Instruction &instr) {
        if (greater_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jb(const Instruction &instr) {
        if (less_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_string_print(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("STRING_PRINT destination must be a variable");
        }
        Variable &dest = getVariable(instr.op1.op);

        if (dest.type != VarType::VAR_STRING) {
            throw mx::Exception("STRING_PRINT destination must be a string variable");
        }

        std::string format;
        std::vector<Variable> tempArgs;
        tempArgs.reserve(instr.vop.size() + 1);
        std::vector<Variable *> args;
        if (isVariable(instr.op2.op)) {
            Variable &fmtVar = getVariable(instr.op2.op);
            if (fmtVar.type != VarType::VAR_STRING)
                throw mx::Exception("STRING_PRINT format must be a string variable");
            format = fmtVar.var_value.str_value;
        } else {
            format = instr.op2.op;
        }

        auto getArgVariable = [&](const Operand &op, VarType type = VarType::VAR_INTEGER) -> Variable * {
            if (isVariable(op.op)) {
                return &getVariable(op.op);
            } else {
                if (op.type == OperandType::OP_VARIABLE) {
                    throw mx::Exception("string_print instruction variable not defined: " + op.op);
                }
                tempArgs.push_back(createTempVariable(type, op.op));
                return &tempArgs.back();
            }
        };

        if (!instr.op3.op.empty()) {
            args.push_back(getArgVariable(instr.op3));
        }
        for (const auto &vop : instr.vop) {
            if (!vop.op.empty()) {
                args.push_back(getArgVariable(vop));
            }
        }

        std::ostringstream oss;
        size_t argIndex = 0;
        const char *fmt = format.c_str();
        char buffer[4096];

        for (size_t i = 0; i < format.length(); ++i) {
            if (fmt[i] == '%' && i + 1 < format.length()) {
                size_t start = i;
                size_t j = i + 1;
                while (j < format.length() &&
                       (fmt[j] == '-' || fmt[j] == '+' || fmt[j] == ' ' || fmt[j] == '#' || fmt[j] == '0' ||
                        (fmt[j] >= '0' && fmt[j] <= '9') || fmt[j] == '.' ||
                        fmt[j] == 'l' || fmt[j] == 'h' || fmt[j] == 'z' || fmt[j] == 'j' || fmt[j] == 't')) {
                    ++j;
                }
                if (j < format.length() && fmt[j] == '%') {
                    oss << '%';
                    i = j;
                    continue;
                }
                if (j >= format.length())
                    break;
                if (!std::isalpha(fmt[j])) {
                    oss << fmt[i];
                    continue;
                }
                std::string spec(fmt + start, fmt + j + 1);
                if (argIndex < args.size()) {
                    Variable *arg = args[argIndex++];
                    if (arg->type == VarType::VAR_INTEGER) {
                        std::snprintf(buffer, sizeof(buffer), spec.c_str(), arg->var_value.int_value);
                    } else if (arg->type == VarType::VAR_POINTER || arg->var_value.type == VarType::VAR_EXTERN) {
                        if (spec.find("%s") != std::string::npos) {
                            std::snprintf(buffer, sizeof(buffer), spec.c_str(), static_cast<char *>(arg->var_value.ptr_value));
                        } else {
                            std::snprintf(buffer, sizeof(buffer), spec.c_str(), arg->var_value.ptr_value);
                        }
                    } else if (arg->type == VarType::VAR_FLOAT) {
                        std::snprintf(buffer, sizeof(buffer), spec.c_str(), arg->var_value.float_value);
                    } else if (arg->type == VarType::VAR_STRING) {
                        std::snprintf(buffer, sizeof(buffer), spec.c_str(), arg->var_value.str_value.c_str());
                    } else if (arg->type == VarType::VAR_BYTE) {
                        std::snprintf(buffer, sizeof(buffer), spec.c_str(), arg->var_value.int_value);
                    } else {
                        std::snprintf(buffer, sizeof(buffer), "%s", "(unsupported)");
                    }
                    oss << buffer;
                } else {
                    oss << spec;
                }
                i = j;
            } else {
                oss << fmt[i];
            }
        }

        dest.var_value.str_value = oss.str();
        dest.var_value.type = VarType::VAR_STRING;
    }

    std::string Program::printFormatted(const std::string &format, const std::vector<Variable *> &args, bool output) {
        std::ostringstream oss;
        size_t argIndex = 0;
        const char *fmt = format.c_str();
        char buffer[4096];
        for (size_t i = 0; i < format.length(); ++i) {
            if (fmt[i] == '%' && i + 1 < format.length()) {
                size_t start = i;
                size_t j = i + 1;
                while (j < format.length() &&
                       (fmt[j] == '-' || fmt[j] == '+' || fmt[j] == ' ' || fmt[j] == '#' || fmt[j] == '0' ||
                        (fmt[j] >= '0' && fmt[j] <= '9') || fmt[j] == '.' ||
                        fmt[j] == 'l' || fmt[j] == 'h' || fmt[j] == 'z' || fmt[j] == 'j' || fmt[j] == 't')) {
                    ++j;
                }
                if (j < format.length() && fmt[j] == '%') {
                    oss << '%';
                    i = j;
                    continue;
                }
                if (j >= format.length())
                    break;
                if (!std::isalpha(fmt[j])) {
                    oss << fmt[i];
                    continue;
                }
                std::string spec(fmt + start, fmt + j + 1);
                if (argIndex < args.size()) {

                    Variable *arg = args[argIndex++];
                    if (arg->type == VarType::VAR_INTEGER) {
                        std::snprintf(buffer, sizeof(buffer), spec.c_str(), arg->var_value.int_value);
                    } else if (arg->type == VarType::VAR_POINTER || arg->var_value.type == VarType::VAR_EXTERN) {
                        if (spec.find("%s") != std::string::npos) {
                            std::snprintf(buffer, sizeof(buffer), spec.c_str(), static_cast<char *>(arg->var_value.ptr_value));
                        } else {
                            std::snprintf(buffer, sizeof(buffer), spec.c_str(), arg->var_value.ptr_value);
                        }
                    } else if (arg->type == VarType::VAR_FLOAT) {
                        std::snprintf(buffer, sizeof(buffer), spec.c_str(), arg->var_value.float_value);
                    } else if (arg->type == VarType::VAR_STRING) {
                        std::snprintf(buffer, sizeof(buffer), spec.c_str(), arg->var_value.str_value.c_str());
                    } else if (arg->type == VarType::VAR_BYTE) {
                        std::snprintf(buffer, sizeof(buffer), spec.c_str(), arg->var_value.int_value);
                    } else {
                        std::snprintf(buffer, sizeof(buffer), "%s", "(unsupported)");
                    }
                    oss << buffer;
                } else {
                    oss << spec;
                }
                i = j;
            } else {
                oss << fmt[i];
            }
        }
        if (output)
            std::cout << oss.str();
        return oss.str();
    }
    void Program::exec_getline(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("GETLINE destination must be a variable");
        }
        Variable &dest = getVariable(instr.op1.op);
        std::string input;
        std::getline(std::cin, input);

        switch (dest.type) {
        case VarType::VAR_STRING:
            dest.var_value.str_value = input;
            dest.var_value.type = VarType::VAR_STRING;
            break;
        default:
            throw mx::Exception("GETLINE: unsupported variable type");
        }
    }

    /**
     * @brief Execute a PUSH instruction — save a variable or constant onto the VM stack.
     *
     * Handles integer/byte, pointer/extern, float, and string variable types.
     * Float variables are pushed as native doubles so that POP can restore
     * them correctly using std::get<double>.
     *
     * @param instr  Instruction whose op1 is the value to push.
     */
    void Program::exec_push(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            try {
                int64_t int_val = std::stoll(instr.op1.op, nullptr, 0);
                stack.push(int_val);
                return;
            } catch (...) {
                throw mx::Exception("PUSH argument must be a variable or integer constant");
            }
        }
        Variable &var = getVariable(instr.op1.op);
        if (var.var_value.type == VarType::VAR_INTEGER || var.var_value.type == VarType::VAR_BYTE) {
            stack.push(var.var_value.int_value);
        } else if (var.var_value.type == VarType::VAR_POINTER || var.var_value.type == VarType::VAR_EXTERN) {
            stack.push(var.var_value.ptr_value);
        } else if (var.var_value.type == VarType::VAR_FLOAT) {
            stack.push(var.var_value.float_value);
        } else if (var.var_value.type == VarType::VAR_STRING) {
            stack.push(var.var_value.str_value);
        } else {
            throw mx::Exception("PUSH: unsupported variable type");
        }
    }

    /**
     * @brief Execute a POP instruction — restore a value from the VM stack into a variable.
     *
     * Matches the pushed type via std::holds_alternative and writes back
     * into the correct union member.  Float variables are restored from
     * std::get<double> to preserve IEEE 754 representation.
     *
     * @param instr  Instruction whose op1 is the destination variable.
     */
    void Program::exec_pop(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("POP destination must be a variable");
        }
        Variable &var = getVariable(instr.op1.op);

        if (stack.empty()) {
            throw mx::Exception("POP from empty stack");
        }

        StackValue value = stack.pop();
        if (var.type == VarType::VAR_INTEGER || var.type == VarType::VAR_BYTE) {
            if (!std::holds_alternative<int64_t>(value)) {
                throw mx::Exception("POP type mismatch: expected integer");
            }
            var.var_value.int_value = std::get<int64_t>(value);
            var.var_value.type = var.type;
        } else if (var.type == VarType::VAR_POINTER || var.type == VarType::VAR_EXTERN) {
            if (!std::holds_alternative<void *>(value)) {
                throw mx::Exception("POP type mismatch: expected pointer");
            }
            var.var_value.ptr_value = std::get<void *>(value);
            var.var_value.type = var.type;
        } else if (var.type == VarType::VAR_FLOAT) {
            if (!std::holds_alternative<double>(value)) {
                throw mx::Exception("POP type mismatch: expected float");
            }
            var.var_value.float_value = std::get<double>(value);
            var.var_value.type = VarType::VAR_FLOAT;
        } else if (var.type == VarType::VAR_STRING) {
            if (!std::holds_alternative<std::string>(value)) {
                throw mx::Exception("POP type mismatch: expected string");
            }
            var.var_value.str_value = std::get<std::string>(value);
            var.var_value.type = VarType::VAR_STRING;
        } else {
            throw mx::Exception("POP: unsupported variable type");
        }
    }

    void Program::exec_stack_load(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("STACK_LOAD destination must be a variable");
        }
        Variable &dest = getVariable(instr.op1.op);

        size_t index = 0;
        if (!instr.op2.op.empty()) {
            if (isVariable(instr.op2.op)) {
                index = static_cast<size_t>(getVariable(instr.op2.op).var_value.int_value);
            } else {
                index = static_cast<size_t>(std::stoll(instr.op2.op, nullptr, 0));
            }
        }

        if (index >= stack.size()) {
            throw mx::Exception("STACK_LOAD: index out of bounds");
        }

        StackValue &value = stack[index];
        if (dest.type == VarType::VAR_INTEGER || dest.type == VarType::VAR_BYTE) {
            if (!std::holds_alternative<int64_t>(value)) {
                throw mx::Exception("STACK_LOAD type mismatch: expected integer");
            }
            dest.var_value.int_value = std::get<int64_t>(value);
            dest.var_value.type = dest.type;
        } else if (dest.type == VarType::VAR_POINTER || dest.type == VarType::VAR_EXTERN) {
            if (!std::holds_alternative<void *>(value)) {
                throw mx::Exception("STACK_LOAD type mismatch: expected pointer");
            }
            dest.var_value.ptr_value = std::get<void *>(value);
            dest.var_value.type = dest.type;
        } else if (dest.type == VarType::VAR_FLOAT) {
            if (!std::holds_alternative<double>(value)) {
                throw mx::Exception("STACK_LOAD type mismatch: expected float");
            }
            dest.var_value.float_value = std::get<double>(value);
            dest.var_value.type = VarType::VAR_FLOAT;
        } else if (dest.type == VarType::VAR_STRING) {
            if (!std::holds_alternative<std::string>(value)) {
                throw mx::Exception("STACK_LOAD type mismatch: expected string");
            }
            dest.var_value.str_value = std::get<std::string>(value);
            dest.var_value.type = VarType::VAR_STRING;
        } else {
            throw mx::Exception("STACK_LOAD: unsupported variable type");
        }
    }

    void Program::exec_stack_store(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("STACK_STORE source must be a variable");
        }
        Variable &src = getVariable(instr.op1.op);

        size_t index = 0;
        if (!instr.op2.op.empty()) {
            if (isVariable(instr.op2.op)) {
                index = static_cast<size_t>(getVariable(instr.op2.op).var_value.int_value);
            } else {
                index = static_cast<size_t>(std::stoll(instr.op2.op, nullptr, 0));
            }
        }

        if (index >= stack.size()) {
            throw mx::Exception("STACK_STORE: index out of bounds");
        }
        StackValue &value = stack[index];
        if (src.type == VarType::VAR_INTEGER || src.type == VarType::VAR_BYTE) {
            value = src.var_value.int_value;
        } else if (src.type == VarType::VAR_POINTER || src.type == VarType::VAR_EXTERN) {
            value = src.var_value.ptr_value;
        } else if (src.type == VarType::VAR_FLOAT) {
            value = src.var_value.float_value;
        } else if (src.type == VarType::VAR_STRING) {
            value = src.var_value.str_value;
        } else {
            throw mx::Exception("STACK_STORE: unsupported variable type");
        }
    }

    void Program::exec_stack_sub(const Instruction &instr) {
        size_t count = 1;
        if (!instr.op1.op.empty()) {
            if (isVariable(instr.op1.op)) {
                count = static_cast<size_t>(getVariable(instr.op1.op).var_value.int_value);
            } else {
                count = static_cast<size_t>(std::stoll(instr.op1.op, nullptr, 0));
            }
        }
        if (count > stack.size()) {
            throw mx::Exception("STACK_SUB: not enough values on stack to pop " + std::to_string(count));
        }
        for (size_t i = 0; i < count; ++i) {
            (void)stack.pop();
        }
    }

    void Program::exec_call(const Instruction &instr) {
        if (instr.op1.op.empty()) {
            throw mx::Exception("CALL requires a label operand");
        }
        auto it = exec_label_targets.find(instr.op1.op);
        if (it != exec_label_targets.end()) {
            stack.push(static_cast<int64_t>(pc + 1));
            pc = it->second;
        } else {
            throw mx::Exception("CALL Label not found: " + instr.op1.op);
        }
    }

    void Program::exec_ret(const Instruction &instr) {
        if (stack.empty()) {
            throw mx::Exception("RET: stack is empty, no return address");
        }
        StackValue value = stack.pop();
        if (!std::holds_alternative<int64_t>(value)) {
            throw mx::Exception("RET: return address on stack is not an integer");
        }
        pc = static_cast<size_t>(std::get<int64_t>(value)) - 1;
    }

    void Program::exec_done(const Instruction &i) {
        exitCode = 0;
        stop();
    }

    void Program::exec_to_int(const Instruction &instr) {
        if (!instr.op1.op.empty() && isVariable(instr.op1.op)) {
            Variable &v = getVariable(instr.op1.op);
            if (v.type == VarType::VAR_INTEGER) {
                if (isVariable(instr.op2.op)) {
                    Variable &s = getVariable(instr.op2.op);
                    if (s.type == VarType::VAR_STRING) {
                        try {
                            v.var_value.int_value = std::stoll(s.var_value.str_value, nullptr, 0);
                        } catch (...) {
                            v.var_value.int_value = 0;
                        }
                    } else if (s.type == VarType::VAR_FLOAT) {
                        v.var_value.int_value = static_cast<int64_t>(s.var_value.float_value);
                    }
                } else {
                    throw mx::Exception("to_int second argument must be a variable");
                }
            } else {
                throw mx::Exception("to_int first argument must be an integer variable");
            }
        } else {
            throw mx::Exception("to_int first argument must be a variable");
        }
    }

    void Program::exec_to_float(const Instruction &instr) {
        if (!instr.op1.op.empty() && isVariable(instr.op1.op)) {
            Variable &v = getVariable(instr.op1.op);
            if (v.type == VarType::VAR_FLOAT) {
                if (isVariable(instr.op2.op)) {
                    Variable &s = getVariable(instr.op2.op);
                    if (s.type == VarType::VAR_STRING) {
                        try {
                            v.var_value.float_value = std::stod(s.var_value.str_value);
                            v.var_value.type = VarType::VAR_FLOAT;
                        } catch (...) {
                            v.var_value.float_value = 0.0;
                            v.var_value.type = VarType::VAR_FLOAT;
                        }
                    } else if (s.type == VarType::VAR_INTEGER || s.type == VarType::VAR_BYTE) {
                        v.var_value.float_value = static_cast<double>(s.var_value.int_value);
                        v.var_value.type = VarType::VAR_FLOAT;
                    } else if (s.type == VarType::VAR_FLOAT) {
                        v.var_value.float_value = s.var_value.float_value;
                        v.var_value.type = VarType::VAR_FLOAT;
                    } else if (s.type == VarType::VAR_POINTER || s.type == VarType::VAR_EXTERN) {
                        v.var_value.float_value = static_cast<double>(reinterpret_cast<uintptr_t>(s.var_value.ptr_value));
                        v.var_value.type = VarType::VAR_FLOAT;
                    } else {
                        throw mx::Exception("to_float second argument must be a variable");
                    }
                } else {
                    v.var_value.float_value = static_cast<double>(std::stoll(instr.op2.op, nullptr, 0));
                    v.var_value.type = VarType::VAR_FLOAT;
                }
            } else {
                throw mx::Exception("to_float first argument must be a float variable");
            }
        } else {
            throw mx::Exception("to_float first argument must be a variable");
        }
    }

    std::string toStringFromVarType(const VarType &v) {
        switch (v) {
        case VarType::VAR_BYTE:
            return "Byte";
        case VarType::VAR_INTEGER:
            return "Integer";
        case VarType::VAR_FLOAT:
            return "Float";
        case VarType::VAR_STRING:
            return "String";
        case VarType::VAR_POINTER:
            return "Pointer";
        case VarType::VAR_EXTERN:
            return "Extern";
        default:
            return "Unknown";
        }
        return "Unknown";
    }

    void Program::exec_return(const Instruction &instr) {
        if (!instr.op1.op.empty() && isVariable(instr.op1.op)) {
            Variable &v = getVariable(instr.op1.op);
            std::string name = v.var_name;
            Variable &r = getVariable(result.op);
            if (&v == &r)
                return;
            releaseOwnedPointer(v);
            v = r;
            v.var_name = name;
            if (r.type == VarType::VAR_POINTER) {
                r.var_value.owns = false;
            }
        }
    }
    void Program::exec_neg(const Instruction &instr) {
        if (!instr.op1.op.empty() && isVariable(instr.op1.op)) {
            Variable &v = getVariable(instr.op1.op);
            switch (v.type) {
            case VarType::VAR_INTEGER:
            case VarType::VAR_BYTE:
                v.var_value.int_value = -v.var_value.int_value;
                break;
            case VarType::VAR_FLOAT:
                v.var_value.float_value = -v.var_value.float_value;
                break;
            default:
                throw mx::Exception("NEG: unsupported variable type");
            }
        }
    }

    /**
     * @brief Execute the REALLOC instruction
     *
     * Resizes the heap block of a pointer variable using C realloc().
     * Operands: op1 = destination ptr variable, op2 = element size,
     * op3 = new element count.  Zero-fills newly allocated bytes.
     * A count of zero frees the block.
     */
    void Program::exec_realloc(const Instruction &instr) {
        if (!isVariable(instr.op1.op)) {
            throw mx::Exception("REALLOC destination must be a variable");
        }
        Variable &dest = getVariable(instr.op1.op);
        int64_t size = 0;
        int64_t count = 1;

        if (!instr.op2.op.empty()) {
            if (isVariable(instr.op2.op)) {
                size = getVariable(instr.op2.op).var_value.int_value;
            } else {
                size = std::stoll(instr.op2.op, nullptr, 0);
            }
        }

        if (!instr.op3.op.empty()) {
            if (isVariable(instr.op3.op)) {
                count = getVariable(instr.op3.op).var_value.int_value;
            } else {
                count = std::stoll(instr.op3.op, nullptr, 0);
            }
        }
        if (size <= 0 || count < 0) {
            throw mx::Exception("REALLOC: size must be positive, count must be non-negative");
        }

        if (static_cast<uint64_t>(size) > SIZE_MAX ||
            static_cast<uint64_t>(count) > SIZE_MAX / static_cast<uint64_t>(size))
            throw mx::Exception("REALLOC: allocation size overflow");
        const auto newBytes = static_cast<size_t>(count) * static_cast<size_t>(size);
        void *oldPtr = dest.type == VarType::VAR_POINTER ? dest.var_value.ptr_value : nullptr;
        Variable *owner = nullptr;
        std::vector<Variable *> aliases;
        if (oldPtr) {
            for (auto &[key, var] : vars) {
                if (var.type != VarType::VAR_POINTER || var.var_value.ptr_value != oldPtr)
                    continue;
                if (var.var_value.owns)
                    owner = &var;
                if (&var != &dest)
                    aliases.push_back(&var);
            }
            if (!owner)
                throw mx::Exception("REALLOC: expected a VM allocation or an alias");
        }
        const auto oldBytes = owner ? owner->var_value.ptr_count * owner->var_value.ptr_size : 0;

        if (count == 0) {
            exec_free(instr);
            dest.var_value.ptr_value = nullptr;
            dest.var_value.ptr_size = size;
            dest.var_value.ptr_count = 0;
            dest.var_value.owns = true;
            dest.type = VarType::VAR_POINTER;
            dest.var_value.type = VarType::VAR_POINTER;
            return;
        }

        const auto address = reinterpret_cast<uintptr_t>(oldPtr);
        void *newPtr = std::realloc(oldPtr, newBytes);
        if (!newPtr)
            throw mx::Exception("REALLOC failed: realloc returned nullptr");

        for (auto *alias : aliases) {
            alias->var_value.owns = false;
            alias->var_value.ptr_value = newPtr;
            alias->var_value.ptr_size = size;
            alias->var_value.ptr_count = count;
        }
        if (auto strings = stored_strings.extract(address); !strings.empty()) {
            auto &slots = strings.mapped();
            auto firstRemoved = slots.lower_bound(newBytes < sizeof(char *) ? 0 : newBytes - sizeof(char *) + 1);
            if (firstRemoved != slots.end() && firstRemoved->first < newBytes)
                std::memset(static_cast<char *>(newPtr) + firstRemoved->first, 0, newBytes - firstRemoved->first);
            slots.erase(firstRemoved, slots.end());
            strings.key() = reinterpret_cast<uintptr_t>(newPtr);
            stored_strings.insert(std::move(strings));
        }

        // Zero-initialize newly allocated portion
        if (newBytes > oldBytes) {
            std::memset(static_cast<char *>(newPtr) + oldBytes, 0, newBytes - oldBytes);
        }

        dest.type = VarType::VAR_POINTER;
        dest.var_value.type = VarType::VAR_POINTER;
        dest.var_value.ptr_value = newPtr;
        dest.var_value.ptr_size = size;
        dest.var_value.ptr_count = count;
        dest.var_value.owns = true;
    }

    Variable Program::createTempVariable(VarType type, const std::string &value) {
        Variable temp;
        temp.type = type;
        temp.var_name = "";
        if (type == VarType::VAR_INTEGER) {
            if (value.empty())
                throw mx::Exception("empty integer constant: " + value);
            temp.var_value.int_value = std::stoll(value, nullptr, 0);
            temp.var_value.type = VarType::VAR_INTEGER;
        } else if (type == VarType::VAR_FLOAT) {
            temp.var_value.float_value = std::stod(value);
            temp.var_value.type = VarType::VAR_FLOAT;
        } else if (type == VarType::VAR_STRING) {
            temp.var_value.str_value = value;
            temp.var_value.type = VarType::VAR_STRING;
        }
        return temp;
    }

    void Program::setVariableFromConstant(Variable &var, const std::string &value) {
        if (var.type == VarType::VAR_INTEGER) {
            var.var_value.int_value = std::stoll(value, nullptr, 0);
            var.var_value.type = VarType::VAR_INTEGER;
        } else if (var.type == VarType::VAR_FLOAT) {
            var.var_value.float_value = std::stod(value);
            var.var_value.type = VarType::VAR_FLOAT;
        } else if (var.type == VarType::VAR_STRING) {
            var.var_value.str_value = value;
            var.var_value.type = VarType::VAR_STRING;
        } else if (var.type == VarType::VAR_POINTER) {
            if (value == "null" || value == "NULL" || value == "0") {
                var.var_value.ptr_value = nullptr;
            } else {
                uintptr_t addr = std::stoull(value, nullptr, 0);
                var.var_value.ptr_value = reinterpret_cast<void *>(addr);
            }
            var.var_value.type = VarType::VAR_POINTER;
            var.var_value.owns = false;
        }
    }

    void Program::print(std::ostream &out) {
        out << "Debug Information..\n";
        out << "=== INSTRUCTIONS ===\n";
        if (inc.empty()) {
            out << "  (no instructions)\n";
        } else {
            out << std::left << std::setw(10) << "Addr"
                << std::setw(20) << "Instruction"
                << std::setw(25) << "Operand1"
                << std::setw(25) << "Operand2"
                << std::setw(25) << "Operand3"
                << std::setw(30) << "Extra Operands" << "\n";
            out << std::string(130, '-') << "\n";

            for (size_t i = 0; i < inc.size(); ++i) {
                const auto &instr = inc[i];
                out << std::setw(10) << i;
                if (instr.instruction >= 0 && instr.instruction < static_cast<int>(IncType.size())) {
                    out << std::setw(12) << IncType[instr.instruction];
                } else {
                    out << std::setw(12) << "UNKNOWN";
                }
                out << std::setw(25) << (instr.op1.op.empty() ? "-" : instr.op1.op);
                out << std::setw(25) << (instr.op2.op.empty() ? "-" : instr.op2.op);
                out << std::setw(25) << (instr.op3.op.empty() ? "-" : instr.op3.op);
                if (!instr.vop.empty()) {
                    std::string extraOps;
                    for (size_t j = 0; j < instr.vop.size(); ++j) {
                        if (j > 0)
                            extraOps += ", ";
                        extraOps += instr.vop[j].op;
                    }
                    out << std::setw(30) << extraOps;
                } else {
                    out << std::setw(30) << "-";
                }

                out << "\n";
            }
        }
        out << "\n";
    }

    void Program::exec_invoke(const Instruction &instr) {
        result.op = "%rax";
        auto [returnIt, insertedReturn] = vars.try_emplace("%rax");
        if (insertedReturn)
            returnIt->second.var_name = "%rax";
        const auto &functionName = instr.op1.op;
        if (functionName == "strlen" || functionName == "strncpy" || functionName == "strncat") {
            auto stringValue = [&](const Operand &operand) -> const char * {
                if (!isVariable(operand.op))
                    return operand.op.c_str();
                const Variable &value = getVariable(operand.op);
                if (value.type == VarType::VAR_STRING)
                    return value.var_value.str_value.c_str();
                if (value.type == VarType::VAR_POINTER || value.type == VarType::VAR_EXTERN)
                    return value.var_value.ptr_value
                        ? static_cast<const char *>(value.var_value.ptr_value) : "";
                return "";
            };
            auto integerValue = [&](const Operand &operand) -> size_t {
                if (isVariable(operand.op))
                    return static_cast<size_t>(std::max<int64_t>(0, getVariable(operand.op).var_value.int_value));
                return static_cast<size_t>(std::stoull(operand.op, nullptr, 0));
            };

            if (functionName == "strlen") {
                Variable &ret = getVariable(result.op);
                ret.type = VarType::VAR_INTEGER;
                ret.var_value.type = VarType::VAR_INTEGER;
                ret.var_value.int_value = static_cast<int64_t>(std::strlen(stringValue(instr.op2)));
            } else {
                if (!isVariable(instr.op2.op) || instr.vop.empty())
                    throw mx::Exception("INVOKE: " + functionName + " requires destination, source, and length");
                Variable &destination = getVariable(instr.op2.op);
                if (destination.type != VarType::VAR_POINTER || !destination.var_value.ptr_value)
                    throw mx::Exception("INVOKE: " + functionName + " destination is not allocated");
                const char *source = stringValue(instr.op3);
                const size_t length = integerValue(instr.vop.front());
                char *target = static_cast<char *>(destination.var_value.ptr_value);
                if (functionName == "strncpy")
                    std::strncpy(target, source, length);
                else
                    std::strncat(target, source, length);
                Variable &ret = getVariable(result.op);
                ret.type = VarType::VAR_POINTER;
                ret.var_value.type = VarType::VAR_POINTER;
                ret.var_value.ptr_value = target;
                ret.var_value.owns = false;
            }
            return;
        }

        auto it = external_functions.find(instr.op1.op);
        if (it == external_functions.end()) {
            throw mx::Exception("INVOKE: external function not found: " + instr.op1.op);
        }
        if (it->second.native_invoke) {
            it->second.native_invoke(*this, instr, returnIt->second);
            return;
        }

        std::vector<Operand> args;

        auto process_operand = [&](Operand op) {
            if (op.op.empty())
                return;

            if (isVariable(op.op)) {
                Variable &v = getVariable(op.op);
                if ((v.type == VarType::VAR_POINTER || v.type == VarType::VAR_EXTERN)) {
                    if (v.var_value.ptr_value == nullptr) {
                        if (instr.op1.op == "strlen" || instr.op1.op == "strncpy" ||
                            instr.op1.op == "strncat" || instr.op1.op == "draw_text") {
                            op.op = "";
                            op.type = OperandType::OP_CONSTANT;
                        }
                    }
                }
            }
            args.push_back(op);
        };

        process_operand(instr.op2);
        process_operand(instr.op3);
        for (const auto &vop : instr.vop) {
            process_operand(vop);
        }

        it->second.call(this, args);
        result.op = "%rax";
    }

    void Program::post(std::ostream &out) {
        if (stack.empty()) {
            out << "Stack aligned.\n";
        } else {
            out << "Stack unaligned. {\n";
            for (size_t i = 0; i < stack.size(); ++i) {
                out << "\tAddress: [" << i << "] = ";
                const StackValue &value = stack[i];
                if (std::holds_alternative<int64_t>(value)) {
                    out << std::get<int64_t>(value);
                } else if (std::holds_alternative<void *>(value)) {
                    void *ptr = std::get<void *>(value);
                    if (ptr == nullptr) {
                        out << "null";
                    } else {
                        out << "0x" << std::hex << reinterpret_cast<uintptr_t>(ptr) << std::dec;
                    }
                } else if (std::holds_alternative<double>(value)) {
                    out << std::get<double>(value);
                } else if (std::holds_alternative<std::string>(value)) {
                    out << "\"" << std::get<std::string>(value) << "\"";
                } else {
                    out << "(unknown)";
                }
                out << "\n";
            }
            out << "}\n";
        }
    }

    Variable Program::variableFromOperand(const Operand &op) {
        if (isVariable(op.op)) {
            return getVariable(op.op);
        } else if (op.type == OperandType::OP_CONSTANT) {
            return createTempVariable(VarType::VAR_INTEGER, op.op);
        }
        throw mx::Exception("Could not create variable from operand: " + op.op);
    }

    void Program::exec_fcmp(const Instruction &instr) {
        Variable *var1 = nullptr;
        Variable *var2 = nullptr;
        Variable temp1, temp2;

        if (isVariable(instr.op1.op)) {
            var1 = &getVariable(instr.op1.op);
        } else {
            temp1 = createTempVariable(VarType::VAR_FLOAT, instr.op1.op);
            var1 = &temp1;
        }
        if (isVariable(instr.op2.op)) {
            var2 = &getVariable(instr.op2.op);
        } else {
            temp2 = createTempVariable(VarType::VAR_FLOAT, instr.op2.op);
            var2 = &temp2;
        }

        zero_flag = false;
        less_flag = false;
        greater_flag = false;

        double val1, val2;
        if (var1->type == VarType::VAR_FLOAT) {
            val1 = var1->var_value.float_value;
        } else if (var1->type == VarType::VAR_INTEGER || var1->type == VarType::VAR_BYTE) {
            val1 = static_cast<double>(var1->var_value.int_value);
        } else {
            throw mx::Exception("FCMP: unsupported operand type for var1");
        }

        if (var2->type == VarType::VAR_FLOAT) {
            val2 = var2->var_value.float_value;
        } else if (var2->type == VarType::VAR_INTEGER || var2->type == VarType::VAR_BYTE) {
            val2 = static_cast<double>(var2->var_value.int_value);
        } else {
            throw mx::Exception("FCMP: unsupported operand type for var2");
        }

        if (val1 == val2) {
            zero_flag = true;
        } else if (val1 < val2) {
            less_flag = true;
        } else {
            greater_flag = true;
        }
    }

    void Program::exec_jae(const Instruction &instr) {
        if (greater_flag || zero_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jbe(const Instruction &instr) {
        if (less_flag || zero_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jc(const Instruction &instr) {
        if (carry_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jnc(const Instruction &instr) {
        if (!carry_flag)
            exec_jmp(instr);
        else
            pc++;
    }

    void Program::exec_jp(const Instruction &instr) {
        pc++;
    }

    void Program::exec_jnp(const Instruction &instr) {
        exec_jmp(instr);
    }

    void Program::exec_jo(const Instruction &instr) {
        pc++;
    }

    void Program::exec_jno(const Instruction &instr) {
        exec_jmp(instr);
    }

    void Program::exec_js(const Instruction &instr) {
        pc++;
    }

    void Program::exec_jns(const Instruction &instr) {
        exec_jmp(instr);
    }

} // namespace mxvm
