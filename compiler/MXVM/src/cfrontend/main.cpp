#include "codegen.hpp"
#include "imports.hpp"
#include <MXParser/parser.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

using Aliases = std::set<std::string>;
static const Aliases formattedFunctions = {
    "cstd_printf", "cstd_sprintf", "cstd_snprintf", "cstd_fprintf",
    "cstd_scanf", "cstd_sscanf", "cstd_fscanf"
};

// Use the SDK lexer so import markers in strings and comments stay untouched.
static std::string readImports(std::istream &input, Aliases &aliases) {
    mx::Scanner lexer(input);
    std::string declarations, statement;
    bool variadic = false;
    for (const auto &token : lexer.lex()) {
        if (token.get_type() == mx::TOKEN_TYPE::TOKEN_NULL)
            break;
        const auto &word = token.get_token();
        if (token.get_type() == mx::TOKEN_TYPE::TOKEN_ERROR || word == "{" || word == "}")
            throw std::runtime_error("invalid import at line " + std::to_string(token.get_line()));
        if (word == "__import__")
            continue;
        statement += word + " ";
        variadic |= word == "...";
        if (word == ";") {
            if (!variadic)
                declarations += statement;
            else
                for (const auto &name : formattedFunctions)
                    if (statement.find(" " + name + " ") != std::string::npos)
                        aliases.insert(name);
            statement.clear();
            variadic = false;
        }
    }
    if (!statement.empty() || input.bad())
        throw std::runtime_error("incomplete import declaration");
    return declarations;
}

// A full cstd header has already supplied the fixed-width typedefs. MXParser
// rejects repeated typedefs, even if both definitions are identical.
static void addModule(const std::string &module, std::string &declarations, Aliases &aliases) {
    if (module == "cstd") {
        if (aliases == formattedFunctions)
            return;
        aliases = formattedFunctions;
    }
    declarations += lsc::declarations(module);
}

// MXParser only grants variadic syntax to its built-in printf. Keep the
// original operation by source position, and supply a dummy first format
// so file handles and writable buffers are validated by our own lowering.
static std::string prepare(std::string source, std::string declarations, Aliases aliases,
                           lsc::FormatCalls &formats) {
    if (aliases.empty() && source.find("using") == std::string::npos)
        return declarations + source;

    std::istringstream stream(source);
    mx::Scanner lexer(stream);
    std::vector<mx::Token> tokens;
    for (const auto &token : lexer.lex()) {
        if (token.get_type() == mx::TOKEN_TYPE::TOKEN_NULL)
            break;
        if (token.get_type() == mx::TOKEN_TYPE::TOKEN_ERROR)
            throw std::runtime_error("invalid token at line " + std::to_string(token.get_line()));
        tokens.push_back(token);
    }
    size_t i = 0;
    while (i + 2 < tokens.size() && tokens[i].get_token() == "using" &&
           tokens[i + 1].get_type() == mx::TOKEN_TYPE::IDENTIFIER && tokens[i + 2].get_token() == ";") {
        addModule(tokens[i + 1].get_token(), declarations, aliases);
        i += 3;
    }
    if (!aliases.empty())
        declarations += "const unsigned long long stdin = ~0ULL, stdout = ~1ULL, stderr = ~2ULL; ";
    size_t line = 1, start = 0;
    for (; i < tokens.size(); ++i) {
        const auto &token = tokens[i];
        if (token.get_line() > line) {
            declarations.append(token.get_line() - line, '\n');
            start = declarations.size();
            line = token.get_line();
        }
        const auto &word = token.get_token();
        if (aliases.contains(word) && i + 1 < tokens.size() && tokens[i + 1].get_token() == "(") {
            formats.emplace(std::make_pair(line, declarations.size() - start + 1), word);
            declarations += "lsprintf ( \"\" ,";
            ++i;
        } else {
            declarations += word;
        }
        declarations += ' ';
    }
    return declarations;
}

int main(int argc, char **argv) {
    const auto usage = "Usage: lsc2mxvm input.c|- [--module name] [--imports file.ls-h] [-o output.mxvm|-]\n";
    if (argc == 2 && (std::string_view(argv[1]) == "--help" || std::string_view(argv[1]) == "-h")) {
        std::cout << usage;
        return 0;
    }
    if (argc < 2 || argc % 2 != 0) {
        std::cerr << usage;
        return 1;
    }

    try {
        const fs::path input(argv[1]);
        fs::path destination;
        std::string declarations;
        Aliases aliases;
        std::vector<std::string> modules;
        for (int i = 2; i < argc; i += 2) {
            const std::string_view option = argv[i];
            if (option == "-o" && destination.empty()) {
                destination = argv[i + 1];
            } else if (option == "--module") {
                modules.emplace_back(argv[i + 1]);
            } else if (option == "--imports") {
                std::ifstream header(argv[i + 1]);
                if (!header)
                    throw std::runtime_error("cannot open " + std::string(argv[i + 1]));
                declarations += readImports(header, aliases);
            } else {
                throw std::runtime_error(usage);
            }
        }
        for (const auto &module : modules)
            addModule(module, declarations, aliases);
        const bool fromStdin = input == "-";
        std::ifstream fileInput;
        if (!fromStdin) {
            fileInput.open(input);
            if (!fileInput)
                throw std::runtime_error("cannot open input");
        }
        std::istream &source = fromStdin ? std::cin : fileInput;
        lsc::FormatCalls formats;
        std::string contents(std::istreambuf_iterator<char>(source), {});
        std::istringstream combined(prepare(std::move(contents), std::move(declarations),
                                           std::move(aliases), formats));
        mx::Parser parser(combined);
        auto program = parser.parse_program();
        if (source.bad() || !program)
            throw std::runtime_error("could not read translation unit");
        mx::SemanticAnalyzer semantics;
        semantics.validate(*program);
        const auto ir = lsc::generate(*program, semantics, fromStdin ? "stdin" : input.stem().string(), formats);

        if (destination.empty() ? fromStdin : destination == "-") {
            if (!(std::cout << ir << std::flush))
                throw std::runtime_error("cannot write standard output");
        } else {
            auto output = input;
            output.replace_extension(".mxvm");
            if (!destination.empty())
                output = destination;
            if (!fromStdin && fs::exists(output) && fs::equivalent(input, output))
                throw std::runtime_error("refusing to overwrite the source file");
            std::ofstream file(output);
            file << ir;
            file.close();
            if (!file)
                throw std::runtime_error("cannot write " + output.string());
        }
        return 0;
    } catch (const mx::ParserEOF &) {
        std::cerr << argv[1] << ": unexpected end of input\n";
    } catch (const std::exception &error) {
        std::cerr << argv[1] << ": " << error.what() << '\n';
    }
    return 1;
}
