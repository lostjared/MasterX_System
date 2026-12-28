#include "codegen.hpp"
#include <algorithm>
#include <bit>
#include <charconv>
#include <cstdint>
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

    class Generator {
      public:
        explicit Generator(const SemanticAnalyzer &semantics) : sem(semantics) {}
        string run(const ProgramNode &program, const string &name);

      private:
        const SemanticAnalyzer &sem;
        string data, code, literals;
        size_t next = 0;
        std::unordered_map<string, string> constants;
        std::unordered_map<string, const FunctionNode *> functions;
        std::vector<string> temporaries;
        TypePtr resultType;
        string returnLabel, frame, resultAddress;
        struct Routine {
            string name, body;
            size_t size;
            std::vector<string> slots;
        };
        std::vector<Routine> routines;
        std::unordered_map<string, std::vector<string>> callees;
        string current;
        bool recursive(const string &name) const;

        // Pointers are LP64 byte offsets, never host addresses. Each logical byte
        // has a word-sized slot so MXVM's 64-bit load/store can also hold char/int.
        static constexpr size_t capacity = 1024 * 1024;
        size_t globals = 1, locals = 0;
        struct Object { size_t offset; bool global; };
        std::unordered_map<const SemanticSymbol *, Object> objects;
        std::vector<string> breaks, continues;
        struct Switch {
            string value, dispatch, fallback;
            TypePtr type;
        };
        std::vector<Switch> switches;

        string unique(const string &prefix) { return prefix + to_string(next++); }
        void emit(const string &line) { code += "        " + line + "\n"; }
        void label(const string &name) { code += "    " + name + ":\n"; }
        TypePtr type(const ExprNode &e) const { return sem.info(e).type; }

        string constant(const string &kind, const string &value) {
            auto &id = constants[kind + value];
            if (id.empty()) {
                id = unique("lit");
                data += "        " + kind + " " + id + " = " + value + "\n";
            }
            return id;
        }

        string number(int64_t n) { return constant("int", to_string(n)); }
        string temp(bool real = false) {
            auto id = unique("v");
            data += (real ? "        float " : "        int ") + id + (real ? " = 0.0\n" : " = 0\n");
            temporaries.push_back(id);
            return id;
        }

        string op(const string &name, const string &a, const string &b, bool real = false) {
            auto out = temp(real);
            emit(name + " " + out + ", " + a + ", " + b);
            return out;
        }

        string offset(const string &base, size_t n) {
            return n ? op("add", base, number(n)) : base;
        }

        size_t reserve(size_t &used, size_t count, const ASTNode &node) {
            if (count > capacity - used)
                fail(node, "Object storage exceeds the ls-C frontend limit");
            return std::exchange(used, used + count);
        }

        string address(const Object &obj) {
            return obj.global ? number(obj.offset) : offset(frame, obj.offset);
        }

        void check(const string &index) {
            emit("cmp " + index + ", 1");
            emit("jl lscFault");
            emit("cmp " + index + ", lscTop");
            emit("jge lscFault");
        }

        string read(const string &index, const TypePtr &t) {
            if (structure(t) || t->unqualified().kind == K::Array)
                return index;
            return op("load", "lscMemory", index, floating(t));
        }

        void store(const string &index, const string &value) {
            emit("store " + value + ", lscMemory, " + index);
        }

        void copy(const string &dest, const string &source, size_t count);
        void initialize(const string &dest, const TypePtr &t, const ExprNode &e);
        void declaration(const DeclarationNode &node, bool global);
        string lvalue(const ExprNode &e, bool access = true);
        string compare(const string &jump, const string &a, const string &b, bool real);
        string narrow(string value, const TypePtr &t);
        string convert(string value, const TypePtr &from, const TypePtr &to);
        string arithmetic(const BinaryNode &node, string token, string a, string b);
        string binary(const BinaryNode &node);
        string unary(const UnaryNode &node);
        string expression(const ExprNode &e, bool used = true);
        string print(const CallNode &node, bool used);
        string call(const CallNode &node);
        void branch(const ExprNode &condition, const string &target, bool whenTrue = false);
        void statement(const ASTNode &node);
        void function(const FunctionNode &node);
    };

    // Copy all slots including padding. An empty source requests zero initialization.
    void Generator::copy(const string &dest, const string &source, size_t count) {
        check(offset(dest, count - 1));
        if (!source.empty())
            check(offset(source, count - 1));
        auto index = temp(), loop = unique("copy");
        emit("mov " + index + ", 0");
        label(loop);
        auto value = source.empty() ? number(0) : op("load", "lscMemory", op("add", source, index));
        store(op("add", dest, index), value);
        emit("add " + index + ", 1");
        emit("cmp " + index + ", " + to_string(count));
        emit("jl " + loop);
    }

    void Generator::initialize(const string &dest, const TypePtr &t, const ExprNode &e) {
        const auto &base = t->unqualified();
        auto list = dynamic_cast<const InitializerListNode *>(&e);
        if (base.kind == K::Array) {
            const auto *literal = dynamic_cast<const LiteralNode *>(list && list->elements.size() == 1
                ? list->elements.front().get() : &e);
            if (literal && literal->value.get_type() == TOKEN_TYPE::STRING_VALUE &&
                base.element->unqualified().kind == K::Scalar) {
                auto bytes = decode(*literal);
                for (size_t i = 0; i < bytes.size(); ++i) {
                    auto byte = static_cast<unsigned char>(bytes[i]);
                    store(offset(dest, i), number(unsignedType(base.element) ? byte : std::bit_cast<int8_t>(byte)));
                }
            } else if (list) {
                for (size_t i = 0; i < list->elements.size(); ++i)
                    initialize(offset(dest, i * Model::size_of(base.element)), base.element, *list->elements[i]);
            } else {
                fail(e, "Expected array initializer");
            }
        } else if (structure(t) && list) {
            const auto &members = sem.members(t);
            for (size_t i = 0; i < list->elements.size(); ++i) {
                const auto &member = members.at(i);
                initialize(offset(dest, member.offset), member.type, *list->elements[i]);
            }
        } else {
            const auto &value = list ? *list->elements.at(0) : e;
            store(dest, convert(expression(value), type(value), t));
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
            auto size = Model::size_of(symbol.type);
            if (!objects.contains(&symbol))
                objects[&symbol] = {reserve(global ? globals : locals, size, node), global};
            auto dest = address(objects.at(&symbol));
            if (!global && (structure(symbol.type) || symbol.type->unqualified().kind == K::Array))
                copy(dest, "", size);
            if (decl.initializer)
                initialize(dest, symbol.type, *decl.initializer);
            else if (!global && !structure(symbol.type) && symbol.type->unqualified().kind != K::Array)
                store(dest, number(0));
        }
    }

    string Generator::lvalue(const ExprNode &e, bool access) {
        if (auto var = dynamic_cast<const VariableNode *>(&e)) {
            auto it = objects.find(sem.info(e).symbol.get());
            if (it == objects.end())
                fail(e, "No definition for " + var->var.get_token());
            return address(it->second);
        }
        string index;
        if (auto sub = dynamic_cast<const SubscriptNode *>(&e)) {
            auto a = expression(*sub->base);
            auto b = expression(*sub->subscript);
            auto baseType = type(*sub->base);
            if (!pointer(baseType)) {
                std::swap(a, b);
                baseType = type(*sub->subscript);
            }
            const auto &base = baseType->unqualified();
            if (base.kind == K::Array && base.bound) {
                emit("cmp " + b + ", 0");
                emit("jl lscBounds");
                emit("cmp " + b + ", " + to_string(*base.bound));
                // Taking the address immediately past the last element is valid.
                emit(access ? "jge lscBounds" : "jg lscBounds");
            }
            index = op("add", a, op("mul", b, number(Model::size_of(type(e)))));
        } else if (auto member = dynamic_cast<const MemberNode *>(&e)) {
            auto base = expression(*member->base);
            check(base);
            index = offset(base, sem.info(e).member_offset.value());
        } else if (auto deref = dynamic_cast<const UnaryNode *>(&e); deref && deref->op.get_token() == "*") {
            index = expression(*deref->value);
        } else {
            fail(e, "Unsupported lvalue");
        }
        if (access)
            check(index);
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
        if (floating(from) != floating(to)) {
            auto dest = temp(floating(to));
            // Win64's to_int parses a string. Typed MOV converts numeric operands.
            if (floating(from)) {
                emit("fcmp " + value + ", " + constant("float", "-9223372036854775808.0"));
                emit("jl lscFault");
                emit("fcmp " + value + ", " + constant("float", "9223372036854775808.0"));
                emit("jge lscFault");
            }
            emit("mov " + dest + ", " + value);
            value = dest;
        } else if (to->unqualified().equals(from->unqualified())) {
            return value;
        }
        return narrow(value, to);
    }

    void Generator::branch(const ExprNode &condition, const string &target, bool whenTrue) {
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
            if (jumps.contains(token))
                return compare(jumps.at(token), a, b, false);
            if (!pointer(left)) {
                std::swap(left, right);
                std::swap(a, b);
            }
            auto stride = number(Model::size_of(left->unqualified().element));
            if (pointer(right))
                return op("div", op("sub", a, b), stride);
            return op(ops.at(token), a, op("mul", b, stride));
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
        if (shift) {
            // MXVM has no shift opcode. For a signed right shift, round down.
            result = temp();
            auto count = temp(), loop = unique("shift"), end = unique("shiftEnd");
            emit("mov " + result + ", " + a);
            emit("mov " + count + ", " + b);
            emit("cmp " + count + ", 0");
            emit("jl lscFault");
            emit("cmp " + count + ", " + to_string(Model::size_of(common) * 8));
            emit("jge lscFault");
            label(loop);
            emit("cmp " + count + ", 0");
            emit("je " + end);
            if (token == "<<") {
                emit("mul " + result + ", 2");
            } else {
                auto low = op("and", result, number(1));
                auto negative = compare("jl", result, number(0), false);
                emit("div " + result + ", 2");
                emit("sub " + result + ", " + op("and", negative, low));
                if (wideUnsigned)
                    emit("and " + result + ", " + number(INT64_MAX));
            }
            emit("sub " + count + ", 1");
            emit("jmp " + loop);
            label(end);
        } else {
            if (token == "/" || token == "%") {
                emit(real ? "fcmp " + b + ", " + constant("float", "0.0") : "cmp " + b + ", 0");
                emit("je lscFault");
                if (wideUnsigned) {
                    emit("jl lscFault");
                    emit("cmp " + a + ", 0");
                    emit("jl lscFault");
                } else if (!real && Model::size_of(common) == 8) {
                    auto ok = unique("divOk");
                    emit("cmp " + b + ", " + number(-1));
                    emit("jne " + ok);
                    emit("cmp " + a + ", " + number(INT64_MIN));
                    emit("je lscFault");
                    label(ok);
                }
            }
            result = op(ops.at(token), a, b, real);
        }
        return convert(narrow(result, common), common, type(node));
    }

    string Generator::binary(const BinaryNode &node) {
        auto token = node.op.get_token();
        if (token == ",") {
            expression(*node.left, false);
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
        if (token.ends_with('=') && token != "==" && token != "!=" && token != "<=" && token != ">=") {
            auto dest = lvalue(*node.left);
            auto rhs = expression(*node.right);
            if (structure(type(node))) {
                copy(dest, rhs, Model::size_of(type(node)));
                return dest;
            }
            auto value = token == "=" ? convert(rhs, type(*node.right), type(node))
                : arithmetic(node, token.substr(0, token.size() - 1), read(dest, type(node)), rhs);
            store(dest, value);
            return value;
        }
        auto left = expression(*node.left);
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
            auto step = floating(t) ? constant("float", "1.0") :
                number(pointer(t) ? Model::size_of(t->unqualified().element) : 1);
            auto value = narrow(op(token == "++" ? "add" : "sub", old, step, floating(t)), t);
            store(dest, value);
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
            return narrow(op("sub", zero, value, real), t);
        if (token == "+")
            return value;
        fail(node, "Unsupported unary operator " + token);
    }

    string Generator::expression(const ExprNode &e, bool used) {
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
                return constant("float", value);
            }
            if (literal->value.get_type() != TOKEN_TYPE::STRING_VALUE)
                fail(e, "Unsupported character literal");
            auto text = decode(*literal);
            auto start = reserve(globals, text.size() + 1, e);
            for (size_t i = 0; i < text.size(); ++i)
                literals += "        store " + number(std::bit_cast<int8_t>(text[i])) +
                            ", lscMemory, " + to_string(start + i) + "\n";
            return number(start);
        }
        if (info.lvalue || dynamic_cast<const MemberNode *>(&e))
            return read(lvalue(e), info.type);
        if (auto bin = dynamic_cast<const BinaryNode *>(&e))
            return binary(*bin);
        if (auto un = dynamic_cast<const UnaryNode *>(&e))
            return unary(*un);
        if (auto cast = dynamic_cast<const CastNode *>(&e))
            return convert(expression(*cast->value, !isVoid(info.type)), type(*cast->value), info.type);
        if (auto cond = dynamic_cast<const ConditionalNode *>(&e)) {
            auto other = unique("otherwise"), end = unique("condEnd");
            auto result = isVoid(info.type) ? string{} : temp(floating(info.type));
            auto arm = [&](const ExprNode &value) {
                auto selected = convert(expression(value, used), type(value), info.type);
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
            return sem.info(*fn->callee).symbol->builtin ? print(*fn, used) : call(*fn);
        fail(e, "Unsupported expression");
    }

    string Generator::print(const CallNode &node, bool used) {
        auto literal = dynamic_cast<const LiteralNode *>(node.arguments.front().get());
        if (!literal || literal->value.get_type() != TOKEN_TYPE::STRING_VALUE)
            fail(node, "lsprintf requires a literal format");
        auto format = decode(*literal);
        if (auto end = format.find('\0'); end != string::npos)
            format.resize(end);
        std::vector<string> args;
        for (size_t i = 1; i < node.arguments.size(); ++i)
            args.push_back(expression(*node.arguments[i]));
        size_t arg = 0;
        auto count = used ? temp() : string{};
        if (used)
            emit("mov " + count + ", 0");
        auto addCount = [&](size_t n) {
            if (used && n)
                emit("add " + count + ", " + to_string(n));
        };
        auto text = [&](const string &s) { return constant("string", "\"" + s + "\""); };
        auto character = [&](const string &value) {
            emit("print " + text("%c") + ", " + value);
            addCount(1);
        };

        for (size_t i = 0; i < format.size();) {
            if (format[i] != '%') {
                string part;
                while (i < format.size() && format[i] != '%') {
                    unsigned char c = format[i];
                    if (c == '"' || c == '\\' || c < 32 || c >= 127)
                        break;
                    part += format[i++];
                }
                if (!part.empty()) {
                    emit("print " + text("%s") + ", " + text(part));
                    addCount(part.size());
                } else {
                    character(number(static_cast<unsigned char>(format[i++])));
                }
                continue;
            }
            if (++i < format.size() && format[i] == '%') {
                character(number('%'));
                ++i;
                continue;
            }
            if (arg >= args.size())
                fail(node, "Missing lsprintf argument");
            auto value = args[arg++];
            auto t = type(*node.arguments[arg]);
            const auto start = i;
            while (i < format.size() && string("-+ #0").find(format[i]) != string::npos)
                ++i;
            auto digits = [&] {
                unsigned n = 0;
                while (i < format.size() && format[i] >= '0' && format[i] <= '9') {
                    n = 10 * n + (format[i++] - '0');
                    if (n > 2048)
                        fail(node, "lsprintf width or precision exceeds 2048");
                }
            };
            digits();
            if (i < format.size() && format[i] == '.') {
                ++i;
                digits();
            }
            string spec = "%" + format.substr(start, i - start);
            string length;
            if (i < format.size() && string("hljztL").find(format[i]) != string::npos) {
                length += format[i++];
                if (i < format.size() && (length == "h" || length == "l") && format[i] == length.front())
                    length += format[i++];
            }
            if (i == format.size())
                fail(node, "Incomplete lsprintf conversion");
            char c = format[i++];
            if (c == 's' && spec == "%" && length.empty()) {
                if (!pointer(t) || Model::size_of(t->unqualified().element) != 1)
                    fail(node, "Expected character pointer for %s");
                auto cursor = temp(), loop = unique("strLoop"), end = unique("strEnd");
                emit("mov " + cursor + ", " + value);
                label(loop);
                check(cursor);
                auto byte = op("load", "lscMemory", cursor);
                emit("cmp " + byte + ", 0");
                emit("je " + end);
                character(byte);
                emit("add " + cursor + ", 1");
                emit("jmp " + loop);
                label(end);
                continue;
            }
            if (string("diouxX").find(c) != string::npos) {
                const bool wide = !length.empty() && length.front() != 'h';
                if (pointer(t) || floating(t) || length == "L" || wide != (Model::size_of(t) == 8))
                    fail(node, "Invalid integer argument or length in lsprintf");
                if (length == "h" || length == "hh") {
                    const bool sign = c == 'd' || c == 'i';
                    value = narrow(value, Type::scalar_type(length == "hh" ?
                        (sign ? S::SignedChar : S::UnsignedChar) : (sign ? S::Short : S::UnsignedShort)));
                } else if (!wide && c != 'd' && c != 'i') {
                    value = narrow(value, Type::scalar_type(S::UnsignedInt));
                }
                spec += "ll";
            } else if (string("fFeEgGaA").find(c) != string::npos) {
                if (!floating(t) || !(length.empty() || length == "l" || length == "L"))
                    fail(node, "Invalid floating argument or length in lsprintf");
            } else if (c != 'c' || !length.empty() || floating(t) || pointer(t)) {
                fail(node, "Unsupported lsprintf conversion or argument");
            }
            auto fmt = text(spec + c);
            if (!used) {
                emit("print " + fmt + ", " + value);
            } else {
                // PRINT does not return a length. Format one bounded field, then
                // count its bytes without requiring a native string module.
                auto buffer = unique("field"), byte = unique("byteValue");
                data += "        string " + buffer + ", 4096\n        byte " + byte + " = 0\n";
                emit("string_print " + buffer + ", " + fmt + ", " + value);
                emit("print " + text("%s") + ", " + buffer);
                auto index = temp(), loop = unique("countLoop"), end = unique("countEnd");
                emit("mov " + index + ", 0");
                label(loop);
                emit("load " + byte + ", " + buffer + ", " + index + ", 1");
                emit("cmp " + byte + ", 0");
                emit("je " + end);
                emit("add " + index + ", 1");
                emit("jmp " + loop);
                label(end);
                emit("add " + count + ", " + index);
            }
        }
        return count;
    }

    string Generator::call(const CallNode &node) {
        const auto &name = static_cast<const VariableNode &>(*node.callee).var.get_token();
        if (!functions.contains(name))
            fail(node, "No ls-C definition for " + name + " (native imports are unsupported)");
        callees[current].push_back(name);
        auto signature = type(*node.callee);
        std::vector<string> args;
        // Finish nested calls before touching the callee's incoming slots.
        for (size_t i = 0; i < node.arguments.size(); ++i) {
            auto &arg = *node.arguments[i];
            args.push_back(convert(expression(arg), type(arg), signature->parameters.at(i)));
        }
        string result;
        if (structure(type(node))) {
            result = offset(frame, reserve(locals, Model::size_of(type(node)), node));
            emit("mov out_" + name + ", " + result);
        }
        for (size_t i = 0; i < args.size(); ++i)
            emit("mov arg" + to_string(i) + "_" + name + ", " + args[i]);
        emit("call fn_" + name);
        if (!isVoid(type(node)) && !structure(type(node))) {
            result = temp(floating(type(node)));
            emit("mov " + result + ", out_" + name);
        }
        return result;
    }

    void Generator::statement(const ASTNode &node) {
        auto loop = [&](const ASTNode &body, const ExprNode *test, const ExprNode *update, bool post) {
            auto begin = unique("loop"), step = unique("step"), end = unique("loopEnd");
            breaks.push_back(end);
            continues.push_back(step);
            label(begin);
            if (!post && test)
                branch(*test, end);
            statement(body);
            label(step);
            if (update)
                expression(*update, false);
            if (post)
                branch(*test, begin, true);
            else
                emit("jmp " + begin);
            label(end);
            continues.pop_back();
            breaks.pop_back();
        };

        if (auto expr = dynamic_cast<const ExprNode *>(&node)) {
            expression(*expr, false);
        } else if (auto decl = dynamic_cast<const DeclarationNode *>(&node)) {
            declaration(*decl, false);
        } else if (auto block = dynamic_cast<const BlockNode *>(&node)) {
            for (auto &stmt : block->statements)
                statement(*stmt);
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
            if (stmt->initializer)
                statement(*stmt->initializer);
            loop(*stmt->body, stmt->condition.get(), stmt->update.get(), false);
        } else if (auto jump = dynamic_cast<const JumpNode *>(&node)) {
            emit("jmp " + (jump->is_break ? breaks.back() : continues.back()));
        } else if (auto sw = dynamic_cast<const SwitchNode *>(&node)) {
            auto end = unique("switchEnd");
            auto value = expression(*sw->condition);
            auto before = std::exchange(code, {});
            breaks.push_back(end);
            switches.push_back({value, {}, end, Model::integer_promotion(type(*sw->condition))});
            statement(*sw->body);
            auto &selection = switches.back();
            code = before + selection.dispatch + "        jmp " + selection.fallback + "\n" + code;
            label(end);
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
        locals = 0;
        current = name;
        temporaries.clear();
        frame = temp();
        returnLabel = unique("epilogue");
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
            objects[&symbol] = {reserve(locals, size, node), false};
            auto arg = "arg" + to_string(i) + "_" + name;
            data += (floating(symbol.type) ? "        float " : "        int ") + arg +
                    (floating(symbol.type) ? " = 0.0\n" : " = 0\n");
            auto dest = address(objects.at(&symbol));
            if (structure(symbol.type))
                copy(dest, arg, size);
            else
                store(dest, arg);
        }
        statement(*node.body);
        if (!isVoid(resultType))
            emit(name == "main" ? "mov out_main, 0" : "jmp lscFault");
        label(returnLabel);
        emit("mov lscTop, " + frame);

        routines.push_back({name, std::exchange(code, {}), locals, std::move(temporaries)});
    }

    string Generator::run(const ProgramNode &program, const string &name) {
        for (const auto &decl : program.declarations) {
            if (auto fn = dynamic_cast<const FunctionNode *>(decl.get()); fn && fn->body)
                functions.emplace(fn->name.get_token(), fn);
            if (auto group = dynamic_cast<const DeclarationNode *>(decl.get()))
                declaration(*group, true);
        }
        if (!functions.contains("main"))
            fail(program, "Expected a definition of main(void)");
        auto &main = *functions.at("main");
        auto result = sem.symbols().lookup("main")->type->element;
        if (!main.parameters.empty() || (!isVoid(result) && (floating(result) || pointer(result) || structure(result))))
            fail(main, "main must take no arguments and return an integer or void");
        auto init = std::exchange(code, {});
        for (const auto &decl : program.declarations)
            if (auto fn = dynamic_cast<const FunctionNode *>(decl.get()); fn && fn->body)
                function(*fn);

        // Without recursion the sum of frame sizes bounds all live storage.
        size_t slots = globals;
        for (const auto &fn : routines) {
            const bool save = recursive(fn.name);
            slots = save ? capacity : std::min(capacity, slots + fn.size);
            label("function fn_" + fn.name);
            if (save) {
                // The generic C backend has a 4096-word operand stack.
                emit("add lscSaved, " + to_string(fn.slots.size()));
                emit("cmp lscSaved, 4096");
                emit("jg lscFault");
                for (auto &slot : fn.slots)
                    emit("push " + slot);
            }
            emit("mov " + fn.slots.front() + ", lscTop");
            emit("add lscTop, " + to_string(fn.size));
            emit("cmp lscTop, " + to_string(capacity));
            emit("jg lscFault");
            code += fn.body;
            if (save) {
                for (auto it = fn.slots.rbegin(); it != fn.slots.rend(); ++it)
                    emit("pop " + *it);
                emit("sub lscSaved, " + to_string(fn.slots.size()));
            }
            emit("ret");
        }
        auto bodies = std::exchange(code, {});
        label("start");
        emit("alloc lscMemory, 8, " + to_string(slots));
        emit("mov lscTop, " + to_string(globals));
        code += literals + init;
        emit("call fn_main");
        emit("free lscMemory");
        if (!isVoid(result))
            emit("exit out_main");
        else
            emit("jmp lscEnd");
        label("lscBounds");
        emit("print " + constant("string", "\"ls-C: array index out of bounds\\n\""));
        label("lscFault");
        emit("free lscMemory");
        emit("exit 1");
        label("lscEnd");
        emit("done");
        return "program " + name + " {\n    section data {\n"
               "        int rax = 0\n        ptr lscMemory = null\n        int lscTop = 0\n        int lscSaved = 0\n" +
               data + "    }\n    section code {\n" + code + bodies + "    }\n}\n";
    }
} // namespace

    std::string generate(const mx::ProgramNode &program, const mx::SemanticAnalyzer &semantics,
                         const std::string &sourceStem) {
        // mxvmc's generic backend writes <program>.c by default. Keep it
        // distinct from the input even when compiling in the source directory.
        std::string name = "lsc_";
        for (char c : sourceStem)
            name += (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') ? c : '_';
        return Generator(semantics).run(program, name);
    }
} // namespace lsc
