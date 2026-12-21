#ifndef MXVM_BYTECODE_HPP
#define MXVM_BYTECODE_HPP

#include "mxvm/icode.hpp"
#include <filesystem>
#include <memory>

namespace mxvm {

// Save/load the flattened, interpreter-ready MXVM IR format (.mx).
bool write_bytecode(const Program &program, const std::filesystem::path &path, std::string &error);
std::unique_ptr<Program> read_bytecode(const std::filesystem::path &path, std::string &error,
                                       std::string_view module_path = {});

}

#endif
