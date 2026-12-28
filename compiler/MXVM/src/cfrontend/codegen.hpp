#pragma once

#include <MXParser/semantic.hpp>
#include <map>
#include <string>
#include <utility>

namespace lsc {
    using FormatCalls = std::map<std::pair<size_t, size_t>, std::string>;
    std::string generate(const mx::ProgramNode &program, const mx::SemanticAnalyzer &semantics,
                         const std::string &sourceStem, const FormatCalls &formats = {});
}
