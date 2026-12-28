#pragma once

#include <MXParser/semantic.hpp>
#include <string>

namespace lsc {
    std::string generate(const mx::ProgramNode &program, const mx::SemanticAnalyzer &semantics,
                         const std::string &sourceStem);
}
