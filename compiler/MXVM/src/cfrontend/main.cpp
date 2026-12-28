#include "codegen.hpp"
#include "imports.hpp"
#include <MXParser/parser.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

// Use the SDK lexer so import markers in strings and comments stay untouched.
static std::string readImports(std::istream &input, bool &printfAlias, bool &snprintfAlias) {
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
            else if (statement.find(" cstd_printf ") != std::string::npos)
                printfAlias = true;
            else if (statement.find(" cstd_snprintf ") != std::string::npos)
                snprintfAlias = true;
            statement.clear();
            variadic = false;
        }
    }
    if (!statement.empty() || input.bad())
        throw std::runtime_error("incomplete import declaration");
    return declarations;
}

// Resolve leading "using module;" directives and the two cstd variadic
// aliases before MXParser validation. Retain the location of each buffer
// call because both aliases use the SDK's built-in printf signature.
static std::string prepare(std::string source, std::string declarations, bool printfAlias,
                           bool snprintfAlias, lsc::BufferCalls &buffers) {
    if (!printfAlias && !snprintfAlias && source.find("using") == std::string::npos)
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
        const auto &module = tokens[i + 1].get_token();
        declarations += lsc::declarations(module);
        printfAlias |= module == "cstd";
        snprintfAlias |= module == "cstd";
        i += 3;
    }
    size_t line = 1, start = 0;
    for (; i < tokens.size(); ++i) {
        const auto &token = tokens[i];
        if (token.get_line() > line) {
            declarations.append(token.get_line() - line, '\n');
            start = declarations.size();
            line = token.get_line();
        }
        const auto &word = token.get_token();
        if (snprintfAlias && word == "cstd_snprintf") {
            buffers.emplace(line, declarations.size() - start + 1);
            declarations += "lsprintf";
        } else {
            declarations += printfAlias && word == "cstd_printf" ? "lsprintf" : word;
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
        bool printfAlias = false, snprintfAlias = false;
        for (int i = 2; i < argc; i += 2) {
            const std::string_view option = argv[i];
            if (option == "-o" && destination.empty()) {
                destination = argv[i + 1];
            } else if (option == "--module") {
                declarations += lsc::declarations(argv[i + 1]);
                if (std::string_view(argv[i + 1]) == "cstd")
                    printfAlias = snprintfAlias = true;
            } else if (option == "--imports") {
                std::ifstream header(argv[i + 1]);
                if (!header)
                    throw std::runtime_error("cannot open " + std::string(argv[i + 1]));
                declarations += readImports(header, printfAlias, snprintfAlias);
            } else {
                throw std::runtime_error(usage);
            }
        }
        const bool fromStdin = input == "-";
        std::ifstream fileInput;
        if (!fromStdin) {
            fileInput.open(input);
            if (!fileInput)
                throw std::runtime_error("cannot open input");
        }
        std::istream &source = fromStdin ? std::cin : fileInput;
        lsc::BufferCalls buffers;
        std::string contents(std::istreambuf_iterator<char>(source), {});
        std::istringstream combined(prepare(std::move(contents), std::move(declarations),
                                           printfAlias, snprintfAlias, buffers));
        mx::Parser parser(combined);
        auto program = parser.parse_program();
        if (source.bad() || !program)
            throw std::runtime_error("could not read translation unit");
        mx::SemanticAnalyzer semantics;
        semantics.validate(*program);
        const auto ir = lsc::generate(*program, semantics, fromStdin ? "stdin" : input.stem().string(), buffers);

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
