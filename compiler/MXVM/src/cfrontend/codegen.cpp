#include "codegen.hpp"
#include "imports.hpp"
#include <algorithm>
#include <bit>
#include <charconv>
#include <cstdint>
#include <set>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace lsc {
namespace {
    using namespace mx;
    using std::string;
    using std::to_string;
    using Model = ScalarDataModel;
    using K = TypeKind;
    using S = ScalarKind;

    [[noreturn]] void fail(const ASTNode &node, const string &message) {
        throw SemanticException(message, node.location);
    }

    bool floating(const TypePtr &t) {
        const auto &type = t->unqualified();
        return type.kind == K::Scalar && type.scalar >= S::Float;
    }

    bool isVoid(const TypePtr &t) {
        return t->unqualified().kind == K::Scalar && t->unqualified().scalar == S::Void;
    }

    bool structure(const TypePtr &t) {
        return t->unqualified().kind == K::Tagged && t->unqualified().tag == TagKind::Struct;
    }

    bool pointer(const TypePtr &t) {
        return t->unqualified().kind == K::Pointer || t->unqualified().kind == K::Array;
    }

    bool unsignedType(const TypePtr &t) {
        const auto &type = t->unqualified();
        if (type.kind != K::Scalar)
            return false;
        return type.scalar == S::UnsignedChar || type.scalar == S::UnsignedShort ||
               type.scalar == S::UnsignedInt || type.scalar == S::UnsignedLong ||
               type.scalar == S::UnsignedLongLong;
    }

    // MXParser reports integer constants as bits in their original C width.
    int64_t integer(const ExpressionInfo &info) {
        uint64_t bits = info.integer_constant.value();
        const auto width = Model::size_of(info.type) * 8;
        if (width < 64 && !unsignedType(info.type) && (bits & (uint64_t{1} << (width - 1))))
            bits |= UINT64_MAX << width;
        return std::bit_cast<int64_t>(bits);
    }

    // MXParser has already validated the escapes. Adjacent tokens retain their quotes.
    string decode(const LiteralNode &literal) {
        const auto &text = literal.value.get_token();
        string result;
        bool quoted = false;
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '"') {
                quoted = !quoted;
            } else if (quoted && text[i] != '\\') {
                result += text[i];
            } else if (quoted) {
                const char escape = text.at(++i);
                constexpr std::string_view chars = "abfnrtv\\'\"?";
                const auto index = chars.find(escape);
                if (index != string::npos) {
                    result += "\a\b\f\n\r\t\v\\'\"?"[index];
                } else {
                    const bool hex = escape == 'x';
                    if (hex)
                        ++i;
                    const char *begin = text.data() + i;
                    const char *end = text.data() + (hex ? text.size() : std::min(text.size(), i + 3));
                    unsigned value = 0;
                    auto parsed = std::from_chars(begin, end, value, hex ? 16 : 8);
                    if (parsed.ec != std::errc{} || value > 255)
                        fail(literal, "Invalid string escape");
                    result += static_cast<char>(value);
                    i += parsed.ptr - begin - 1;
                }
            }
        }
        return result;
    }

    // Decide storage by semantic identity, including uses after the declaration
    // and in other functions. Shadowed declarations can have different storage.
    struct Uses {
        const SemanticAnalyzer &sem;
        std::unordered_set<const SemanticSymbol *> referenced, addressed;
        std::unordered_map<const SemanticSymbol *, size_t> writes;
        const SemanticSymbol *initializing = nullptr;

        explicit Uses(const SemanticAnalyzer &sem) : sem(sem) {}

        const SemanticSymbol *variable(const ExprNode &e) const {
            return dynamic_cast<const VariableNode *>(&e) ? sem.info(e).symbol.get() : nullptr;
        }

        void inspect(const ASTNode *node) {
            if (!node)
                return;
            if (auto fn = dynamic_cast<const FunctionNode *>(node)) {
                inspect(fn->body.get());
            } else if (auto block = dynamic_cast<const BlockNode *>(node)) {
                for (auto &s : block->statements)
                    inspect(s.get());
            } else if (auto group = dynamic_cast<const DeclarationNode *>(node)) {
                for (auto &d : group->declarators) {
                    if (!d.initializer)
                        continue;
                    initializing = &sem.symbol(d);
                    inspect(d.initializer.get());
                    initializing = nullptr;
                }
            } else if (auto list = dynamic_cast<const InitializerListNode *>(node)) {
                for (auto &item : list->elements)
                    inspect(item.get());
            } else if (auto var = dynamic_cast<const VariableNode *>(node)) {
                auto symbol = variable(*var);
                referenced.insert(symbol);
                if (symbol == initializing)
                    addressed.insert(symbol); // Retain uninitialized-read checks.
            } else if (auto op = dynamic_cast<const UnaryNode *>(node)) {
                auto token = op->op.get_token();
                if (token == "&")
                    addressed.insert(variable(*op->value));
                if (token == "++" || token == "--")
                    ++writes[variable(*op->value)];
                inspect(op->value.get());
            } else if (auto op = dynamic_cast<const BinaryNode *>(node)) {
                const auto &token = op->op.get_token();
                if (assignment(token))
                    ++writes[variable(*op->left)];
                inspect(op->left.get());
                inspect(op->right.get());
            } else if (auto call = dynamic_cast<const CallNode *>(node)) {
                for (auto &arg : call->arguments)
                    inspect(arg.get());
            } else if (auto sub = dynamic_cast<const SubscriptNode *>(node)) {
                inspect(sub->base.get());
                inspect(sub->subscript.get());
            } else if (auto member = dynamic_cast<const MemberNode *>(node)) {
                inspect(member->base.get());
            } else if (auto cast = dynamic_cast<const CastNode *>(node)) {
                inspect(cast->value.get());
            } else if (auto cond = dynamic_cast<const ConditionalNode *>(node)) {
                inspect(cond->condition.get());
                inspect(cond->then_expr.get());
                inspect(cond->else_expr.get());
            } else if (auto ret = dynamic_cast<const ReturnNode *>(node)) {
                inspect(ret->expression.get());
            } else if (auto cond = dynamic_cast<const IfNode *>(node)) {
                inspect(cond->condition.get());
                inspect(cond->then_statement.get());
                inspect(cond->else_statement.get());
            } else if (auto loop = dynamic_cast<const ForNode *>(node)) {
                inspect(loop->initializer.get());
                inspect(loop->condition.get());
                inspect(loop->update.get());
                inspect(loop->body.get());
            } else if (auto loop = dynamic_cast<const WhileNode *>(node)) {
                inspect(loop->condition.get());
                inspect(loop->body.get());
            } else if (auto loop = dynamic_cast<const DoWhileNode *>(node)) {
                inspect(loop->condition.get());
                inspect(loop->body.get());
            } else if (auto sw = dynamic_cast<const SwitchNode *>(node)) {
                inspect(sw->condition.get());
                inspect(sw->body.get());
            } else if (auto item = dynamic_cast<const CaseNode *>(node)) {
                inspect(item->statement.get());
            } else if (auto item = dynamic_cast<const DefaultNode *>(node)) {
                inspect(item->statement.get());
            }
        }

        static bool assignment(const string &token) {
            return token.ends_with('=') && token != "==" && token != "!=" && token != "<=" && token != ">=";
        }
    };

    // Only quote bytes which survive both the MXVM scanner and native backends.
    // Embedded zeroes and unusual escapes retain byte-exact initialization.
    string quotedText(const string &bytes) {
        string result = "\"";
        for (unsigned char c : bytes) {
            if (c == '\n') result += "\\n";
            else if (c == '\t') result += "\\t";
            else if (c == '\r') result += "\\r";
            else if (c < 32 || c >= 127 || c == '"' || c == '\\') return {};
            else result += char(c);
        }
        return result + '"';
    }

    class Generator {
      public:
        Generator(const SemanticAnalyzer &semantics, const FormatCalls &formats) : sem(semantics), formats(formats), uses(semantics) {}
        string run(const ProgramNode &program, const string &name);

      private:
        const SemanticAnalyzer &sem;
        const FormatCalls &formats;
        Uses uses;
        string data, code, literals;
        std::unordered_set<string> direct, names;
        size_t allocations = 0, nextLabel = 0;
        bool checked = false, bounds = false, saved = false;
        struct Scratch {
            std::vector<string> integers, reals, pointers;
            struct Cursor { size_t i = 0, f = 0, p = 0; } used;
        } scratch;
        const ExprNode *ignored = nullptr;
        size_t next = 0;
        std::unordered_map<string, string> constants;
        std::unordered_map<string, const FunctionNode *> functions;
        std::vector<string> temporaries;
        TypePtr resultType;
        string returnLabel, resultAddress;
        struct Routine {
            string name, body;
            std::vector<string> slots;
        };
        std::vector<Routine> routines;
        std::unordered_map<string, std::vector<string>> callees;
        string current;
        bool recursive(const string &name) const;

        std::unordered_map<const SemanticSymbol *, string> objects;
        std::set<string> modules;
        std::vector<string> breaks, continues;
        struct Switch {
            string value, dispatch, fallback;
            TypePtr type;
            string mark, setup;
        };
        std::vector<Switch> switches;

        string unique(const string &prefix) { return prefix + "_" + to_string(nextLabel++); }
        void emit(const string &line) { code += "        " + line + "\n"; }
        void label(const string &name) { code += "    " + name + ":\n"; }
        TypePtr type(const ExprNode &e) const { return sem.info(e).type; }

        string constant(const string &kind, const string &value) {
            auto &id = constants[kind + value];
            if (id.empty()) {
                id = (kind == "string" ? "str_" : "lit_") + to_string(constants.size() - 1);
                data += "        " + kind + " " + id + " = " + value + "\n";
            }
            return id;
        }

        // The MXVM scanner cannot represent every ls-C byte escape.
        // Use one hex string for binary data, including embedded NULs.
        std::pair<string, string> characterData(const string &bytes) {
            auto text = quotedText(bytes);
            bool encoded = text.empty();
            if (encoded) {
                constexpr char hex[] = "0123456789abcdef";
                text += '"';
                for (unsigned char byte : bytes) {
                    text += hex[byte >> 4];
                    text += hex[byte & 15];
                }
                text += '"';
            }
            return {constant("string", text), number(encoded)};
        }

        string number(int64_t n) {
            return n >= INT32_MIN && n <= INT32_MAX ? to_string(n) : constant("int", to_string(n));
        }

        string slot(string name, const string &kind = "int") {
            while (!names.insert(name).second)
                name += "_" + to_string(next++);
            data += "        " + kind + " " + name + (kind == "float" ? " = 0.0\n" : kind == "ptr" ? " = null\n" : " = 0\n");
            if (!current.empty() && kind != "ptr")
                temporaries.push_back(name);
            return name;
        }

        // Scratch slots belong to the current routine. Only values that can
        // outlive a statement (locals, addresses and scope marks) get a fixed slot.
        string temp(bool real = false, bool ptr = false) {
            auto &pool = ptr ? scratch.pointers : real ? scratch.reals : scratch.integers;
            auto &index = ptr ? scratch.used.p : real ? scratch.used.f : scratch.used.i;
            if (index == pool.size()) {
                auto prefix = ptr ? "ptr_" : real ? "real_" : "tmp_";
                pool.push_back(slot(prefix + current + "_" + to_string(index), ptr ? "ptr" : real ? "float" : "int"));
            }
            return pool[index++];
        }

        string capture(string value, const TypePtr &t) {
            if (!direct.contains(value))
                return value;
            auto copy = temp(floating(t));
            emit("mov " + copy + ", " + value);
            return copy;
        }

        void discard(const ExprNode &expr) {
            auto previous = std::exchange(ignored, &expr);
            expression(expr);
            ignored = previous;
        }

        string op(const string &name, const string &a, const string &b, bool real = false) {
            auto out = temp(real);
            emit(name + " " + out + ", " + a + ", " + b);
            return out;
        }

        string offset(const string &base, size_t n) {
            return n ? op("add", base, number(n)) : base;
        }

        static int storage(const TypePtr &t) {
            if (pointer(t))
                return 9;
            if (floating(t))
                return t->unqualified().scalar == S::Float ? 32 : t->unqualified().scalar == S::Double ? 64 : 80;
            return int(Model::size_of(t)) * (unsignedType(t) ? -1 : 1);
        }

        void checkRuntime() {
            checked = true;
            emit("call LSC_CHECK");
        }

        string invoke(const string &name, const std::vector<string> &args, const string &kind = "int", string result = {}) {
            if (name.starts_with("lsc_"))
                modules.insert("lsc");
            string line = "invoke " + name;
            for (const auto &arg : args) {
                // Some legacy module adapters look up every argument by name.
                bool immediate = !arg.empty() && (arg.front() == '-' || (arg.front() >= '0' && arg.front() <= '9'));
                line += ", " + (immediate && !name.starts_with("lsc_") ? constant("int", arg) : arg);
            }
            emit(line);
            if (kind != "void") {
                if (result.empty())
                    result = temp(kind == "float", kind == "ptr");
                emit("return " + result);
            }
            if (name.starts_with("lsc_") && name != "lsc_mark")
                checkRuntime();
            return result;
        }

        string allocate(size_t size, bool zero, const ASTNode &node, string dest = {}) {
            if (!size || size > 1024 * 1024)
                fail(node, "Object exceeds the ls-C storage limit");
            ++allocations;
            return invoke("lsc_alloc", {number(size), number(zero)}, "int", dest);
        }

        string read(const string &index, const TypePtr &t) {
            if (direct.contains(index) || structure(t) || t->unqualified().kind == K::Array)
                return index;
            bool real = floating(t);
            return invoke(real ? "lsc_read_real" : "lsc_read", {index, number(storage(t))}, real ? "float" : "int");
        }

        void store(const string &index, const string &value, const TypePtr &t) {
            if (direct.contains(index)) {
                if (index != value)
                    emit("mov " + index + ", " + value);
                return;
            }
            invoke(floating(t) ? "lsc_write_real" : "lsc_write", {index, number(storage(t)), value}, "void");
        }

        void copy(const string &dest, const string &source, size_t count) {
            invoke("lsc_copy", {dest, source, number(count)}, "void");
        }

        void initialize(const string &dest, const TypePtr &t, const ExprNode &e);
        void declaration(const DeclarationNode &node, bool global);
        string lvalue(const ExprNode &e, bool access = true);
        string compare(const string &jump, const string &a, const string &b, bool real);
        string operand(const ExprNode &left, const ExprNode &right);
        bool countedStep(const ForNode &loop);
        bool simplePrint(const CallNode &node, size_t skip);
        string narrow(string value, const TypePtr &t);
        string convert(string value, const TypePtr &from, const TypePtr &to);
        string arithmetic(const BinaryNode &node, string token, string a, string b);
        string binary(const BinaryNode &node);
        string unary(const UnaryNode &node);
        string expression(const ExprNode &e);
        string print(const CallNode &node);
        string call(const CallNode &node);
        string native(const CallNode &node, string name, std::vector<string> args);
        void branch(const ExprNode &condition, const string &target, bool whenTrue = false);
        void statement(const ASTNode &node);
        void function(const FunctionNode &node);
    };

    void Generator::initialize(const string &dest, const TypePtr &t, const ExprNode &e) {
        const auto &base = t->unqualified();
        auto list = dynamic_cast<const InitializerListNode *>(&e);
        if (base.kind == K::Array) {
            const auto *literal = dynamic_cast<const LiteralNode *>(list && list->elements.size() == 1
                ? list->elements.front().get() : &e);
            if (literal && literal->value.get_type() == TOKEN_TYPE::STRING_VALUE &&
                base.element->unqualified().kind == K::Scalar) {
                auto [data, encoded] = characterData(decode(*literal));
                invoke("lsc_init_chars", {dest, data, encoded}, "void");
            } else if (list) {
                auto cursor = scratch.used;
                for (size_t i = 0; i < list->elements.size(); ++i) {
                    initialize(offset(dest, i * Model::size_of(base.element)), base.element, *list->elements[i]);
                    scratch.used = cursor;
                }
            } else {
                fail(e, "Expected array initializer");
            }
        } else if (structure(t) && list) {
            auto cursor = scratch.used;
            const auto &members = sem.members(t);
            for (size_t i = 0; i < list->elements.size(); ++i) {
                const auto &member = members.at(i);
                initialize(offset(dest, member.offset), member.type, *list->elements[i]);
                scratch.used = cursor;
            }
        } else {
            const auto &value = list ? *list->elements.at(0) : e;
            store(dest, convert(expression(value), type(value), t), t);
        }
    }

    void Generator::declaration(const DeclarationNode &node, bool global) {
        if (node.is_typedef)
            return;
        for (const auto &decl : node.declarators) {
            if (decl.type && decl.type->unqualified().kind == K::Function)
                continue;
            const auto &symbol = sem.symbol(decl);
            if (!decl.initializer && !node.storage.empty() && node.storage.front() == "extern")
                continue;
            const bool aggregate = structure(symbol.type) || symbol.type->unqualified().kind == K::Array;
            const bool observable = symbol.type->top_qualifiers().is_volatile;
            if (global && !observable && !aggregate && !uses.referenced.contains(&symbol))
                continue;
            if (!objects.contains(&symbol)) {
                const auto &name = decl.name.get_token();
                // A case can jump past a local's initializer. Such locals, as
                // well as addressable and uninitialized objects, stay checked.
                bool plain = !aggregate && !observable && (global || decl.initializer) &&
                             switches.empty() && !uses.addressed.contains(&symbol);
                auto dest = slot((global ? "global_" : "local_" + current + "_") + name,
                                 plain && floating(symbol.type) ? "float" : "int");
                objects[&symbol] = dest;
                if (plain)
                    direct.insert(dest);
                else
                    allocate(Model::size_of(symbol.type), global || (aggregate && decl.initializer), node, dest);
            }
            const auto dest = objects.at(&symbol);
            if (decl.initializer)
                initialize(dest, symbol.type, *decl.initializer);
            if (!direct.contains(dest) && symbol.type->top_qualifiers().is_const)
                invoke("lsc_freeze", {dest}, "void");
        }
    }

    string Generator::lvalue(const ExprNode &e, bool access) {
        if (auto var = dynamic_cast<const VariableNode *>(&e)) {
            auto it = objects.find(sem.info(e).symbol.get());
            if (it == objects.end())
                fail(e, "No definition for " + var->var.get_token());
            return it->second;
        }
        string index;
        if (auto sub = dynamic_cast<const SubscriptNode *>(&e)) {
            auto a = operand(*sub->base, *sub->subscript);
            auto b = expression(*sub->subscript);
            auto baseType = type(*sub->base);
            if (!pointer(baseType)) {
                std::swap(a, b);
                baseType = type(*sub->subscript);
            }
            const auto &base = baseType->unqualified();
            if (base.kind == K::Array && base.bound) {
                bounds = true;
                emit("cmp " + b + ", 0");
                emit("jl lscBounds");
                emit("cmp " + b + ", " + to_string(*base.bound));
                // Taking the address immediately past the last element is valid.
                emit(access ? "jge lscBounds" : "jg lscBounds");
            }
            index = invoke("lsc_offset", {a, b, number(Model::size_of(type(e)))});
            if (access && type(e)->unqualified().kind == K::Array)
                index = invoke("lsc_view", {index, number(Model::size_of(type(e)))});
        } else if (auto member = dynamic_cast<const MemberNode *>(&e)) {
            auto base = expression(*member->base);
            index = invoke("lsc_offset", {base, number(sem.info(e).member_offset.value()), number(1)});
            index = invoke("lsc_view", {index, number(Model::size_of(type(e)))});
        } else if (auto deref = dynamic_cast<const UnaryNode *>(&e); deref && deref->op.get_token() == "*") {
            index = capture(expression(*deref->value), type(*deref->value));
        } else {
            fail(e, "Unsupported lvalue");
        }
        return index;
    }

    string Generator::compare(const string &jump, const string &a, const string &b, bool real) {
        auto result = temp(), end = unique("cmpEnd");
        emit("mov " + result + ", 1");
        emit((real ? "fcmp " : "cmp ") + a + ", " + b);
        emit(jump + " " + end);
        emit("mov " + result + ", 0");
        label(end);
        return result;
    }

    string Generator::narrow(string value, const TypePtr &t) {
        if (floating(t) || pointer(t) || structure(t))
            return value;
        if (t->unqualified().scalar == S::Bool)
            return compare("jne", value, number(0), false);
        auto width = Model::size_of(t) * 8;
        if (width < 64) {
            auto sign = int64_t{1} << (width - 1);
            value = op("and", value, number(2 * sign - 1));
            if (!unsignedType(t))
                value = op("sub", op("xor", value, number(sign)), number(sign));
        }
        return value;
    }

    string Generator::convert(string value, const TypePtr &from, const TypePtr &to) {
        if (isVoid(to))
            return {};
        if (to->unqualified().scalar == S::Bool && to->unqualified().kind == K::Scalar)
            return compare("jne", value, floating(from) ? constant("float", "0.0") : number(0), floating(from));
        if (floating(to)) {
            if (!floating(from))
                value = invoke("lsc_real", {value, number(storage(from))}, "float");
            if (to->unqualified().scalar == S::Float)
                value = invoke("lsc_float32", {value}, "float");
            return value;
        }
        if (floating(from))
            return invoke("lsc_truncate", {value, number(storage(to))});
        if (to->unqualified().equals(from->unqualified()))
            return value;
        return narrow(value, to);
    }

    // A later operand may change the first operand (including via a call).
    // Snapshot direct slots only when evaluating a nontrivial right side.
    string Generator::operand(const ExprNode &left, const ExprNode &right) {
        auto value = expression(left);
        if (dynamic_cast<const VariableNode *>(&right) || sem.info(right).constant_expression)
            return value;
        return capture(value, type(left));
    }

    void Generator::branch(const ExprNode &condition, const string &target, bool whenTrue) {
        if (auto test = dynamic_cast<const BinaryNode *>(&condition)) {
            static const std::unordered_map<string, std::pair<string, string>> jumps{
                {"==", {"je", "jne"}}, {"!=", {"jne", "je"}}, {"<", {"jl", "jge"}},
                {"<=", {"jle", "jg"}}, {">", {"jg", "jle"}}, {">=", {"jge", "jl"}}};
            auto jump = jumps.find(test->op.get_token());
            auto left = type(*test->left), right = type(*test->right);
            if (jump != jumps.end() && !floating(left) && !floating(right) && !pointer(left) && !pointer(right) &&
                left->unqualified().equals(right->unqualified()) && !(unsignedType(left) && Model::size_of(left) == 8)) {
                auto a = operand(*test->left, *test->right);
                auto b = expression(*test->right);
                emit("cmp " + a + ", " + b);
                emit((whenTrue ? jump->second.first : jump->second.second) + " " + target);
                return;
            }
        }
        auto value = expression(condition);
        if (floating(type(condition)))
            emit("fcmp " + value + ", " + constant("float", "0.0"));
        else
            emit("cmp " + value + ", 0");
        emit((whenTrue ? "jne " : "je ") + target);
    }

    string Generator::arithmetic(const BinaryNode &node, string token, string a, string b) {
        static const std::unordered_map<string, string> jumps{
            {"==", "je"}, {"!=", "jne"}, {"<", "jl"}, {"<=", "jle"}, {">", "jg"}, {">=", "jge"}};
        static const std::unordered_map<string, string> ops{
            {"+", "add"}, {"-", "sub"}, {"*", "mul"}, {"/", "div"}, {"%", "mod"},
            {"&", "and"}, {"|", "or"}, {"^", "xor"}};
        auto left = type(*node.left), right = type(*node.right);
        if (pointer(left) || pointer(right)) {
            if (jumps.contains(token)) {
                auto lhs = invoke("lsc_identity", {a});
                auto rhs = invoke("lsc_identity", {b});
                return compare(jumps.at(token), lhs, rhs, false);
            }
            if (!pointer(left)) {
                std::swap(left, right);
                std::swap(a, b);
            }
            auto stride = number(Model::size_of(left->unqualified().element));
            if (pointer(right))
                return invoke("lsc_distance", {a, b, stride});
            return invoke("lsc_offset", {a, b, token == "-" ? op("sub", number(0), stride) : stride});
        }

        const bool shift = token == "<<" || token == ">>";
        auto common = shift ? Model::integer_promotion(left) : Model::arithmetic_type(left, right);
        a = convert(a, left, common);
        if (!shift)
            b = convert(b, right, common);
        bool real = floating(common);
        bool wideUnsigned = unsignedType(common) && Model::size_of(common) == 8;
        if (jumps.contains(token)) {
            if (wideUnsigned) {
                a = op("xor", a, number(INT64_MIN));
                b = op("xor", b, number(INT64_MIN));
            }
            return compare(jumps.at(token), a, b, real);
        }
        string result;
        if (real) {
            if (token == "/") {
                emit("fcmp " + b + ", " + constant("float", "0.0"));
                emit("je lscFault");
            }
            result = op(ops.at(token), a, b, true);
        } else if (token == "&" || token == "|" || token == "^") {
            result = narrow(op(ops.at(token), a, b), common);
        } else {
            result = invoke("lsc_integer", {a, b, number(storage(common)), number(token.front())});
        }
        return convert(result, common, type(node));
    }

    string Generator::binary(const BinaryNode &node) {
        auto token = node.op.get_token();
        if (token == ",") {
            expression(*node.left);
            return expression(*node.right);
        }
        if (token == "&&" || token == "||") {
            bool either = token == "||";
            auto result = temp(), end = unique("logicEnd");
            emit("mov " + result + (either ? ", 1" : ", 0"));
            branch(*node.left, end, either);
            branch(*node.right, end, either);
            emit("mov " + result + (either ? ", 0" : ", 1"));
            label(end);
            return result;
        }
        if (Uses::assignment(token)) {
            auto dest = lvalue(*node.left);
            auto rhs = expression(*node.right);
            if (structure(type(node))) {
                copy(dest, rhs, Model::size_of(type(node)));
                return dest;
            }
            auto value = token == "=" ? convert(rhs, type(*node.right), type(node))
                : arithmetic(node, token.substr(0, token.size() - 1), read(dest, type(node)), rhs);
            store(dest, value, type(node));
            return value;
        }
        auto left = operand(*node.left, *node.right);
        auto right = expression(*node.right);
        return arithmetic(node, token, left, right);
    }

    string Generator::unary(const UnaryNode &node) {
        auto token = node.op.get_token();
        auto t = type(node);
        if (token == "&")
            return lvalue(*node.value, false);
        if (token == "*")
            return read(lvalue(node), t);
        if (token == "++" || token == "--") {
            auto dest = lvalue(*node.value);
            auto old = read(dest, t);
            if (node.postfix && ignored != &node)
                old = capture(old, t);
            bool inc = token == "++";
            string value;
            if (pointer(t)) {
                value = invoke("lsc_offset", {old, number(inc ? 1 : -1), number(Model::size_of(t->unqualified().element))});
            } else if (floating(t)) {
                value = convert(op(inc ? "add" : "sub", old, constant("float", "1.0"), true), t, t);
            } else {
                auto promoted = Model::integer_promotion(t);
                value = invoke("lsc_integer", {old, number(1), number(storage(promoted)), number(inc ? '+' : '-')});
                if (storage(promoted) != storage(t))
                    value = narrow(value, t);
            }
            store(dest, value, t);
            return node.postfix ? old : value;
        }
        auto value = expression(*node.value);
        bool real = floating(type(*node.value));
        auto zero = real ? constant("float", "0.0") : number(0);
        if (token == "!")
            return compare("je", value, zero, real);
        if (token == "~")
            return narrow(op("xor", value, number(-1)), t);
        if (token == "-")
            return real ? op("sub", zero, value, true) : invoke("lsc_integer", {zero, value, number(storage(t)), number('-')});
        if (token == "+")
            return value;
        fail(node, "Unsupported unary operator " + token);
    }

    string Generator::expression(const ExprNode &e) {
        auto &info = sem.info(e);
        if (info.constant_expression && info.integer_constant && !pointer(info.type))
            return number(integer(info));
        if (auto literal = dynamic_cast<const LiteralNode *>(&e)) {
            if (literal->value.get_type() == TOKEN_TYPE::FLOAT_VALUE) {
                char buffer[768];
                auto result = std::to_chars(buffer, buffer + sizeof(buffer),
                    std::stod(literal->value.get_token()), std::chars_format::fixed);
                if (result.ec != std::errc{})
                    fail(e, "Cannot represent floating literal");
                string value(buffer, result.ptr);
                if (value.find('.') == string::npos)
                    value += ".0";
                return convert(constant("float", value), info.type, info.type);
            }
            if (literal->value.get_type() != TOKEN_TYPE::STRING_VALUE)
                fail(e, "Unsupported character literal");
            auto [data, encoded] = characterData(decode(*literal));
            // A distinct address per source literal survives all call frames.
            auto body = std::exchange(code, {});
            auto owner = std::exchange(current, {});
            auto start = slot("literal_" + to_string(next++));
            invoke("lsc_literal", {data, encoded}, "int", start);
            literals += std::exchange(code, std::move(body));
            current = std::move(owner);
            return start;
        }
        if (info.lvalue || dynamic_cast<const MemberNode *>(&e))
            return read(lvalue(e), info.type);
        if (auto bin = dynamic_cast<const BinaryNode *>(&e))
            return binary(*bin);
        if (auto un = dynamic_cast<const UnaryNode *>(&e))
            return unary(*un);
        if (auto cast = dynamic_cast<const CastNode *>(&e))
            return convert(expression(*cast->value), type(*cast->value), info.type);
        if (auto cond = dynamic_cast<const ConditionalNode *>(&e)) {
            auto other = unique("otherwise"), end = unique("condEnd");
            auto result = isVoid(info.type) ? string{} : temp(floating(info.type));
            auto arm = [&](const ExprNode &value) {
                auto selected = convert(expression(value), type(value), info.type);
                if (!result.empty())
                    emit("mov " + result + ", " + selected);
            };
            branch(*cond->condition, other);
            arm(*cond->then_expr);
            emit("jmp " + end);
            label(other);
            arm(*cond->else_expr);
            label(end);
            return result;
        }
        if (auto fn = dynamic_cast<const CallNode *>(&e))
            return sem.info(*fn->callee).symbol->builtin ? print(*fn) : call(*fn);
        fail(e, "Unsupported expression");
    }

    // Keep pointee types for %n. An ls-C address must never reach host printf.
    int formatType(const TypePtr &t) {
        if (pointer(t)) {
            const auto &target = t->unqualified().element;
            int code = 100;
            if (target->unqualified().kind == K::Scalar) {
                switch (target->unqualified().scalar) {
                    case S::Char: code = 101; break;
                    case S::SignedChar: code = 102; break;
                    case S::Short: code = 103; break;
                    case S::Int: code = 104; break;
                    case S::Long: code = 105; break;
                    case S::LongLong: code = 106; break;
                    case S::UnsignedChar: code = 107; break;
                    case S::UnsignedShort: code = 108; break;
                    case S::UnsignedInt: code = 109; break;
                    case S::UnsignedLong: code = 110; break;
                    case S::UnsignedLongLong: code = 111; break;
                    case S::Float: code = 112; break;
                    case S::Double: code = 113; break;
                    case S::LongDouble: code = 114; break;
                    default: break;
                }
            }
            return code + (target->top_qualifiers().is_const ? 20 : 0);
        }
        if (floating(t))
            return t->unqualified().scalar == S::LongDouble ? 80 : 64;
        return (unsignedType(t) && Model::size_of(t) >= 4 ? -1 : 1) *
               (Model::size_of(t) > 4 ? 8 : 4);
    }

    // MXVM print uses 64-bit integer arguments. Restrict this path to
    // checked literal formats with no return value, width or pointer semantics.
    bool Generator::simplePrint(const CallNode &node, size_t skip) {
        auto literal = dynamic_cast<const LiteralNode *>(node.arguments[skip].get());
        if (!literal || literal->value.get_type() != TOKEN_TYPE::STRING_VALUE)
            return false;
        string format = decode(*literal);
        const auto count = node.arguments.size() - skip - 1;
        // Native backends print an argument-free string verbatim, so let
        // the checked formatter expand literal percent signs in this case.
        if (!count && format.find('%') != string::npos)
            return false;
        if (format.size() + count * 24 > 1024 * 1024)
            return false;
        size_t arg = skip + 1;
        for (size_t at = 0; (at = format.find('%', at)) != string::npos;) {
            if (format.compare(at, 2, "%%") == 0) {
                at += 2;
                continue;
            }
            if (arg == node.arguments.size())
                return false;
            auto &value = *node.arguments[arg++];
            if (!dynamic_cast<const VariableNode *>(&value) || sem.info(value).integer_constant)
                return false;
            size_t end = at + 1;
            while (end < format.size() && format[end] == 'l' && end < at + 3)
                ++end;
            if (end == format.size() || (format[end] != 'd' && format[end] != 'i' && format[end] != 'u'))
                return false;
            bool sign = format[end] != 'u';
            int bytes = end == at + 1 ? 4 : 8;
            if (formatType(type(value)) != (sign ? bytes : -bytes))
                return false;
            format.replace(at, end - at + 1, sign ? "%lld" : "%llu");
            at += 4;
        }
        auto text = quotedText(format);
        if (text.empty() || arg != node.arguments.size())
            return false;
        string line = "print " + constant("string", text);
        for (size_t i = skip + 1; i < arg; ++i)
            line += ", " + expression(*node.arguments[i]);
        emit(line);
        return true;
    }

    string Generator::print(const CallNode &node) {
        const auto found = formats.find({node.location.line, node.location.column});
        const size_t skip = found == formats.end() ? 0 : 1;
        const string name = skip ? found->second : "printf";
        const bool scan = name.ends_with("scanf");
        const bool file = name == "cstd_fscanf" || name == "cstd_fprintf";
        const bool bounded = name == "cstd_snprintf";
        const size_t format = bounded ? 2 : (file || name == "cstd_sprintf" || name == "cstd_sscanf" ? 1 : 0);
        auto argType = [&](size_t i) { return type(*node.arguments[i + skip]); };
        auto stringArg = [&](size_t i) { return formatType(argType(i)) == 101 || formatType(argType(i)) == 121; };
        auto integerArg = [&](size_t i) {
            auto t = argType(i);
            return !floating(t) && !pointer(t) && !structure(t) && !isVoid(t);
        };
        if (node.arguments.size() <= skip + format || !stringArg(format) ||
            (file && !integerArg(0)) || (bounded && !integerArg(1)) ||
            (name == "cstd_sscanf" && !stringArg(0)) ||
            ((bounded || name == "cstd_sprintf") && formatType(argType(0)) != 101 &&
             !(bounded && sem.info(*node.arguments[skip]).integer_constant == 0)))
            fail(node, "Invalid " + name + " arguments");

        if (ignored == &node && !scan && !format && simplePrint(node, skip))
            return {};

        // Finish nested calls before queuing this call's variadic arguments.
        std::vector<string> args;
        for (size_t i = skip; i < node.arguments.size(); ++i) {
            const auto &arg = *node.arguments[i];
            if (structure(type(arg)) || isVoid(type(arg)))
                fail(arg, "Invalid format argument");
            if (scan && i > format + skip && (!pointer(type(arg)) || formatType(type(arg)) >= 120))
                fail(arg, "Expected a writable scanf destination");
            auto value = expression(arg);
            args.push_back(i + 1 < node.arguments.size() ? capture(value, type(arg)) : value);
        }
        for (size_t i = format + 1; i < args.size(); ++i) {
            const auto t = argType(i);
            invoke(floating(t) ? "lsc_arg_real" : "lsc_arg", {number(formatType(t)), args[i]}, "void");
        }
        const string result = ignored == &node ? "void" : "int";
        if (scan)
            return invoke("lsc_scan", {format ? args[0] : number(-1), args[format], number(name == "cstd_sscanf")}, result);
        if (file)
            return invoke("lsc_fprintf", {args[0], args[1]}, result);
        if (bounded) {
            emit("cmp " + args[1] + ", 0");
            emit("jl lscFault");
            return invoke("lsc_printf", {args[2], args[0], args[1]}, result);
        }
        if (name == "cstd_sprintf")
            return invoke("lsc_printf", {args[1], args[0], number(-2)}, result);
        return invoke("lsc_printf", {args[0], number(0), number(-1)}, result);
    }

    string Generator::native(const CallNode &node, string name, std::vector<string> args) {
        if (name == "cstd_eval")
            fail(node, "cstd_eval requires a live ls-C interpreter and cannot be compiled to MXVM");
        if (name.starts_with("cstd_") && !imports().contains(name))
            name.erase(0, 5);
        auto it = imports().find(name);
        if (it == imports().end())
            fail(node, "No ls-C definition or compatible MXVM import for " + name);
        const auto &entry = it->second;
        const auto &symbol = entry.symbol;
        auto matches = [](const TypePtr &t, const string &expected) {
            if (expected == "void")
                return isVoid(t);
            if (expected == "void *" || expected == "const void *" || expected == "char *" || expected == "const char *") {
                if (!pointer(t))
                    return false;
                const auto &target = t->unqualified().element;
                return expected.ends_with("void *") ? isVoid(target) :
                    target->unqualified().kind == K::Scalar && target->unqualified().scalar == S::Char;
            }
            if (expected == "double" || expected == "float")
                return floating(t) && ((expected == "float") == (t->unqualified().scalar == S::Float));
            return !isVoid(t) && !pointer(t) && !structure(t) && !floating(t);
        };
        if (args.size() != entry.parameters.size() || !matches(type(node), entry.result))
            fail(node, "Incompatible MXVM prototype for " + name);
        const auto &parameters = type(*node.callee)->parameters;
        for (size_t i = 0; i < args.size(); ++i)
            if (!matches(parameters[i], entry.parameters[i]))
                fail(node, "Invalid parameter " + to_string(i + 1) + " for " + name);

        if (name == "malloc")
            return invoke("lsc_alloc", {args[0], number(2)});
        if (name == "calloc")
            return invoke("lsc_calloc", args);
        if (name == "free")
            return invoke("lsc_free", args, "void");
        if (name == "fopen")
            return invoke("lsc_fopen", args);

        if (entry.module == "lsc")
            return invoke(symbol, args, ignored == &node ? "void" : "int");
        modules.insert(entry.module);
        if (name == "cstd_dir_path") {
            auto path = invoke("cstd_dir_path_text", {args[0], args[1]}, "ptr");
            auto result = temp(), done = unique("dirPathEnd");
            emit("mov " + result + ", -1");
            emit("cmp " + path + ", 0");
            emit("je " + done);
            auto length = invoke("lsc_dir_path", {args[2], args[3], path});
            emit("mov " + result + ", " + length);
            label(done);
            return result;
        }
        if (name == "mxvk_open") {
            args.push_back(number(0)); // windowed
            args.push_back(number(1)); // vsync
        }
        if (name == "rand_number") {
            emit("cmp " + args[0] + ", 0");
            emit("jle lscFault");
        }
        if (name == "fseek") {
            emit("cmp " + args[2] + ", 0");
            emit("jl lscFault");
            emit("cmp " + args[2] + ", 2");
            emit("jg lscFault");
        }
        if (name == "toupper" || name == "tolower" || name == "isalpha" ||
            name == "isdigit" || name == "isspace")
            args[0] = invoke("lsc_ctype", {args[0]});
        if (name == "fclose" || name == "fputs" || name == "fsize" || name == "feof" || name == "fseek") {
            auto &handle = args[name == "fputs" ? 1 : 0];
            handle = invoke("lsc_file", {handle, number(name == "fclose")}, "ptr");
        }
        bool text = false;
        for (size_t i = 0; i < entry.parameters.size(); ++i) {
            if (entry.parameters[i] == "const char *") {
                args[i] = invoke("lsc_text", {args[i]}, "ptr");
                text = true;
            }
        }
        const bool stringResult = entry.result == "char *";
        auto result = invoke(symbol, args, stringResult ? "ptr" :
                             ignored == &node || isVoid(type(node)) ? "void" : floating(type(node)) ? "float" : "int");
        if (stringResult) {
            // The string module transfers ownership. SDL, MXVK and argv
            // return borrowed text. Copy either form into the ls-C heap.
            auto address = temp(), done = unique("stringEnd");
            emit("mov " + address + ", 0");
            emit("cmp " + result + ", 0");
            emit("je " + done);
            emit("invoke lsc_string, " + result);
            emit("return " + address);
            if (entry.module == "string")
                emit("free " + result);
            checkRuntime();
            label(done);
            result = address;
        }
        if (text)
            invoke("lsc_clear_text", {}, "void");
        if (ignored == &node || isVoid(type(node)))
            return {};
        if (name == "isalpha" || name == "isdigit" || name == "isspace" || name == "feof")
            return compare("jne", result, number(0), false);
        return narrow(result, type(node));
    }

    string Generator::call(const CallNode &node) {
        const auto &name = static_cast<const VariableNode &>(*node.callee).var.get_token();
        auto signature = type(*node.callee);
        if (signature->parameters.size() != node.arguments.size())
            fail(node, "Expected a matching prototype for " + name);
        std::vector<string> args;
        // Finish nested calls before touching the callee's incoming slots.
        for (size_t i = 0; i < node.arguments.size(); ++i) {
            auto &arg = *node.arguments[i];
            auto parameter = signature->parameters.at(i);
            auto value = convert(expression(arg), type(arg), parameter);
            args.push_back(i + 1 < node.arguments.size() ? capture(value, parameter) : value);
        }
        if (!functions.contains(name))
            return native(node, name, std::move(args));
        callees[current].push_back(name);
        string result;
        if (structure(type(node))) {
            result = allocate(Model::size_of(type(node)), true, node);
            emit("mov out_" + name + ", " + result);
        }
        for (size_t i = 0; i < args.size(); ++i)
            emit("mov arg" + to_string(i) + "_" + name + ", " + args[i]);
        emit(string(isVoid(type(node)) ? "call PROC_" : "call FUNC_") + name);
        if (ignored != &node && !isVoid(type(node)) && !structure(type(node))) {
            result = temp(floating(type(node)));
            emit("mov " + result + ", out_" + name);
        }
        return result;
    }

    // A strict bound in the counter's own signed type guarantees that
    // this single increment/decrement cannot overflow. No other writes
    // or aliases may change the counter between the test and the step.
    bool Generator::countedStep(const ForNode &loop) {
        auto init = dynamic_cast<const DeclarationNode *>(loop.initializer.get());
        auto test = dynamic_cast<const BinaryNode *>(loop.condition.get());
        auto step = dynamic_cast<const UnaryNode *>(loop.update.get());
        if (!init || !test || !step || init->declarators.size() != 1 || !switches.empty())
            return false;
        auto symbol = &sem.symbol(init->declarators.front());
        if (uses.variable(*test->left) != symbol || uses.variable(*step->value) != symbol ||
            uses.writes[symbol] != 1 || !direct.contains(objects.at(symbol)) ||
            symbol->type->unqualified().kind != K::Scalar || symbol->type->unqualified().scalar != S::Int ||
            !symbol->type->unqualified().equals(type(*test->right)->unqualified()))
            return false;
        bool inc = step->op.get_token() == "++" && test->op.get_token() == "<";
        bool dec = step->op.get_token() == "--" && test->op.get_token() == ">";
        if (inc || dec)
            emit(string(inc ? "add " : "sub ") + objects.at(symbol) + ", 1");
        return inc || dec;
    }

    void Generator::statement(const ASTNode &node) {
        auto cursor = scratch.used;
        struct Scope {
            size_t position, count;
            string mark;
        };
        auto scope = [&]() { return Scope{code.size(), allocations, {}}; };
        auto leave = [&](Scope &s) {
            if (s.mark.empty()) {
                if (s.count == allocations && switches.empty())
                    return;
                s.mark = slot("mark_" + to_string(next++));
                code.insert(s.position, "        invoke lsc_mark\n        return " + s.mark + "\n");
                // Case dispatch can jump over a block's opening brace.
                if (!switches.empty()) {
                    auto &sw = switches.back();
                    sw.setup += "        mov " + s.mark + ", " + sw.mark + "\n";
                }
            }
            invoke("lsc_leave", {s.mark}, "void");
        };
        auto loop = [&](const ASTNode &body, const ExprNode *test, const ExprNode *update, bool post) {
            string prefix = dynamic_cast<const ForNode *>(&node) ? "FOR" : post ? "DO" : "WHILE";
            auto begin = unique(prefix), step = unique(prefix + "_CONTINUE"), end = unique("END" + prefix);
            breaks.push_back(end);
            continues.push_back(step);
            auto mark = scope();
            label(begin);
            if (!post && test)
                branch(*test, end);
            statement(body);
            label(step);
            leave(mark);
            if (update && !countedStep(static_cast<const ForNode &>(node)))
                discard(*update);
            if (post)
                branch(*test, begin, true);
            else
                emit("jmp " + begin);
            label(end);
            leave(mark);
            continues.pop_back();
            breaks.pop_back();
        };

        if (auto expr = dynamic_cast<const ExprNode *>(&node)) {
            discard(*expr);
        } else if (auto decl = dynamic_cast<const DeclarationNode *>(&node)) {
            declaration(*decl, false);
        } else if (auto block = dynamic_cast<const BlockNode *>(&node)) {
            auto mark = scope();
            for (auto &stmt : block->statements)
                statement(*stmt);
            leave(mark);
        } else if (auto ret = dynamic_cast<const ReturnNode *>(&node)) {
            if (ret->expression) {
                auto value = convert(expression(*ret->expression), type(*ret->expression), resultType);
                if (structure(resultType))
                    copy(resultAddress, value, Model::size_of(resultType));
                else
                    emit("mov " + resultAddress + ", " + value);
            }
            emit("jmp " + returnLabel);
        } else if (auto cond = dynamic_cast<const IfNode *>(&node)) {
            auto other = unique("otherwise"), end = unique("ifEnd");
            branch(*cond->condition, other);
            statement(*cond->then_statement);
            if (cond->else_statement)
                emit("jmp " + end);
            label(other);
            if (cond->else_statement) {
                statement(*cond->else_statement);
                label(end);
            }
        } else if (auto stmt = dynamic_cast<const WhileNode *>(&node)) {
            loop(*stmt->body, stmt->condition.get(), nullptr, false);
        } else if (auto stmt = dynamic_cast<const DoWhileNode *>(&node)) {
            loop(*stmt->body, stmt->condition.get(), nullptr, true);
        } else if (auto stmt = dynamic_cast<const ForNode *>(&node)) {
            auto mark = scope();
            if (stmt->initializer)
                statement(*stmt->initializer);
            loop(*stmt->body, stmt->condition.get(), stmt->update.get(), false);
            leave(mark);
        } else if (auto jump = dynamic_cast<const JumpNode *>(&node)) {
            emit("jmp " + (jump->is_break ? breaks.back() : continues.back()));
        } else if (auto sw = dynamic_cast<const SwitchNode *>(&node)) {
            auto mark = invoke("lsc_mark", {});
            auto end = unique("switchEnd");
            auto value = expression(*sw->condition);
            auto before = std::exchange(code, {});
            breaks.push_back(end);
            switches.push_back({value, {}, end, Model::integer_promotion(type(*sw->condition)), mark, {}});
            statement(*sw->body);
            auto &selection = switches.back();
            code = before + selection.setup + selection.dispatch + "        jmp " + selection.fallback + "\n" + code;
            label(end);
            invoke("lsc_leave", {mark}, "void");
            switches.pop_back();
            breaks.pop_back();
        } else if (auto item = dynamic_cast<const CaseNode *>(&node)) {
            auto target = unique("caseLabel");
            auto &selection = switches.back();
            std::swap(code, selection.dispatch);
            auto key = convert(expression(*item->value), type(*item->value), selection.type);
            emit("cmp " + selection.value + ", " + key);
            emit("je " + target);
            std::swap(code, selection.dispatch);
            label(target);
            statement(*item->statement);
        } else if (auto item = dynamic_cast<const DefaultNode *>(&node)) {
            switches.back().fallback = unique("defaultLabel");
            label(switches.back().fallback);
            statement(*item->statement);
        } else {
            fail(node, "Unsupported statement");
        }
        scratch.used = cursor;
    }

    bool Generator::recursive(const string &name) const {
        std::unordered_set<string> visited;
        std::vector<string> pending{name};
        while (!pending.empty()) {
            auto fn = pending.back();
            pending.pop_back();
            if (!visited.insert(fn).second || !callees.contains(fn))
                continue;
            for (auto &target : callees.at(fn)) {
                if (target == name)
                    return true;
                pending.push_back(target);
            }
        }
        return false;
    }

    void Generator::function(const FunctionNode &node) {
        const auto &name = node.name.get_token();
        resultType = sem.symbols().lookup(name)->type->element;
        current = name;
        temporaries.clear();
        scratch = {};
        auto count = allocations;
        returnLabel = string(isVoid(resultType) ? "PROC_END_" : "FUNC_END_") + name;
        resultAddress = "out_" + name;
        if (!isVoid(resultType)) {
            data += (floating(resultType) ? "        float " : "        int ") + resultAddress +
                    (floating(resultType) ? " = 0.0\n" : " = 0\n");
            if (structure(resultType)) {
                resultAddress = temp();
                emit("mov " + resultAddress + ", out_" + name);
            }
        }
        for (size_t i = 0; i < node.parameters.size(); ++i) {
            const auto &symbol = sem.symbol(node.parameters[i]);
            auto size = Model::size_of(symbol.type);
            bool plain = !structure(symbol.type) && !symbol.type->top_qualifiers().is_volatile &&
                         !uses.addressed.contains(&symbol);
            auto dest = slot("local_" + name + "_" + node.parameters[i].name.get_token(),
                             plain && floating(symbol.type) ? "float" : "int");
            if (plain)
                direct.insert(dest);
            else
                allocate(size, false, node, dest);
            objects[&symbol] = dest;
            auto arg = "arg" + to_string(i) + "_" + name;
            data += (floating(symbol.type) ? "        float " : "        int ") + arg +
                    (floating(symbol.type) ? " = 0.0\n" : " = 0\n");
            if (structure(symbol.type))
                copy(dest, arg, size);
            else
                store(dest, arg, symbol.type);
        }
        for (auto &stmt : node.body->statements)
            statement(*stmt);
        const string lastJump = "        jmp " + returnLabel + "\n";
        if (code.ends_with(lastJump))
            code.resize(code.size() - lastJump.size());
        else if (!isVoid(resultType))
            emit(name == "main" ? "mov out_main, 0" : "jmp lscFault");
        label(returnLabel);
        if (allocations != count) {
            auto frame = slot("frame_" + name);
            code.insert(0, "        invoke lsc_mark\n        return " + frame + "\n");
            invoke("lsc_leave", {frame}, "void");
        }
        routines.push_back({name, std::exchange(code, {}), std::move(temporaries)});
    }

    string Generator::run(const ProgramNode &program, const string &name) {
        for (const auto &decl : program.declarations)
            uses.inspect(decl.get());
        for (const auto &decl : program.declarations) {
            if (auto fn = dynamic_cast<const FunctionNode *>(decl.get()); fn && fn->body)
                functions.emplace(fn->name.get_token(), fn);
            if (auto group = dynamic_cast<const DeclarationNode *>(decl.get()))
                declaration(*group, true);
        }
        if (!functions.contains("main"))
            fail(program, "Expected a definition of main");
        auto &main = *functions.at("main");
        auto result = sem.symbols().lookup("main")->type->element;
        if (!isVoid(result) && (floating(result) || pointer(result) || structure(result)))
            fail(main, "main must return an integer or void");
        if (!main.parameters.empty()) {
            const auto &params = sem.symbols().lookup("main")->type->parameters;
            auto argvType = Type::pointer(Type::pointer(Type::scalar_type(S::Char)));
            if (params.size() != 2 || !params[0]->unqualified().equals(*Type::scalar_type(S::Int)) ||
                !params[1]->unqualified().equals(*argvType))
                fail(main, "Expected main(void) or main(int argc, char **argv)");
        }
        auto init = std::exchange(code, {});
        auto startup = std::exchange(scratch, {});
        for (const auto &decl : program.declarations)
            if (auto fn = dynamic_cast<const FunctionNode *>(decl.get()); fn && fn->body)
                function(*fn);

        current.clear();
        scratch = std::move(startup);
        for (const auto &fn : routines) {
            const bool save = recursive(fn.name);
            const auto cost = std::max<size_t>(1, fn.slots.size());
            auto type = sem.symbols().lookup(fn.name)->type->element;
            label(string(isVoid(type) ? "function PROC_" : "function FUNC_") + fn.name);
            if (save) {
                saved = true;
                // The generic C backend has a 4096-word operand stack.
                // Bound recursive calls even if no locals need saving.
                emit("add lscSaved, " + to_string(cost));
                emit("cmp lscSaved, 4096");
                emit("jg lscFault");
                for (auto &slot : fn.slots)
                    emit("push " + slot);
            }
            code += fn.body;
            if (save) {
                for (auto it = fn.slots.rbegin(); it != fn.slots.rend(); ++it)
                    emit("pop " + *it);
                emit("sub lscSaved, " + to_string(cost));
            }
            emit("ret");
        }
        auto bodies = std::exchange(code, {});
        label("start");
        if (!main.parameters.empty() || checked)
            modules.insert("lsc");
        bool runtime = modules.contains("lsc");
        if (runtime)
            emit("invoke lsc_begin");
        if (modules.contains("cstd")) {
            emit("invoke cstd_ready");
            emit("return lscStatus");
            emit("cmp lscStatus, 0");
            emit("je lscFault");
        }
        code += literals + init;
        if (!main.parameters.empty()) {
            // Copy mxx's program arguments into writable, null-terminated ls-C storage.
            modules.insert("std");
            auto count = invoke("argc", {});
            auto size = op("mul", op("add", count, number(1)), number(8));
            auto args = invoke("lsc_alloc", {size, number(1)});
            auto index = temp();
            emit("mov " + index + ", 0");
            label("lscArgs");
            emit("cmp " + index + ", " + count);
            emit("jge lscArgsDone");
            auto text = invoke("argv", {index}, "ptr");
            auto value = invoke("lsc_string", {text});
            emit("cmp " + value + ", 0");
            emit("je lscFault");
            auto dest = invoke("lsc_offset", {args, index, number(8)});
            invoke("lsc_write", {dest, number(9), value}, "void");
            emit("add " + index + ", 1");
            emit("jmp lscArgs");
            label("lscArgsDone");
            emit("mov arg0_main, " + count);
            emit("mov arg1_main, " + args);
        }
        emit(isVoid(result) ? "call PROC_main" : "call FUNC_main");
        if (runtime)
            emit("invoke lsc_end");
        bool fault = checked || bounds || code.find("lscFault") != string::npos || bodies.find("lscFault") != string::npos;
        if (!isVoid(result))
            emit("exit out_main");
        else if (fault)
            emit("jmp lscEnd");
        if (bounds) {
            label("lscBounds");
            emit("print " + constant("string", "\"ls-C: array index out of bounds\\n\""));
        }
        if (fault) {
            label("lscFault");
            if (runtime)
                emit("invoke lsc_end");
            emit("exit 1");
            label("lscEnd");
        }
        emit("done");
        if (checked) {
            label("function LSC_CHECK");
            emit("invoke lsc_ok");
            emit("return lscStatus");
            emit("cmp lscStatus, 0");
            emit("je lscFault");
            emit("ret");
        }
        string imports;
        for (const auto &module : modules)
            imports += (imports.empty() ? "" : ", ") + module;
        string registers = "        int rax = 0\n";
        if (checked || modules.contains("cstd"))
            registers += "        int lscStatus = 0\n";
        if (saved)
            registers += "        int lscSaved = 0\n";
        return "program " + name + " {\n    section module { " + imports + " }\n    section data {\n" +
               registers + data + "    }\n    section code {\n" + code + bodies + "    }\n}\n";
    }
} // namespace

    std::string generate(const mx::ProgramNode &program, const mx::SemanticAnalyzer &semantics,
                         const std::string &sourceStem, const FormatCalls &formats) {
        // mxvmc's generic backend writes <program>.c by default. Keep it
        // distinct from the input even when compiling in the source directory.
        std::string name = "lsc_";
        for (char c : sourceStem)
            name += (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') ? c : '_';
        return Generator(semantics, formats).run(program, name);
    }
} // namespace lsc
