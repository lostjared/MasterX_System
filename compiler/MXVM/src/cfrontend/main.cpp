#include "codegen.hpp"
#include <MXParser/parser.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>

namespace fs = std::filesystem;

int main(int argc, char **argv) {
    const auto usage = "Usage: lsc2mxvm input.c [-o output.mxvm | -]\n";
    if (argc == 2 && (std::string_view(argv[1]) == "--help" || std::string_view(argv[1]) == "-h")) {
        std::cout << usage;
        return 0;
    }
    if (argc != 2 && !(argc == 4 && std::string_view(argv[2]) == "-o")) {
        std::cerr << usage;
        return 1;
    }

    try {
        const fs::path input(argv[1]);
        std::ifstream source(input);
        if (!source)
            throw std::runtime_error("cannot open input");
        mx::Parser parser(source);
        auto program = parser.parse_program();
        if (source.bad() || !program)
            throw std::runtime_error("could not read translation unit");
        mx::SemanticAnalyzer semantics;
        semantics.validate(*program);
        const auto ir = lsc::generate(*program, semantics, input.stem().string());

        if (argc == 4 && std::string_view(argv[3]) == "-") {
            if (!(std::cout << ir << std::flush))
                throw std::runtime_error("cannot write standard output");
        } else {
            auto output = input;
            output.replace_extension(".mxvm");
            if (argc == 4)
                output = argv[3];
            if (fs::exists(output) && fs::equivalent(input, output))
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
