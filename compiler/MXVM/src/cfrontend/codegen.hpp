#pragma once

#include <MXParser/semantic.hpp>
#include <set>
#include <string>
#include <utility>

namespace lsc {
    using BufferCalls = std::set<std::pair<size_t, size_t>>;
    std::string generate(const mx::ProgramNode &program, const mx::SemanticAnalyzer &semantics,
                         const std::string &sourceStem, const BufferCalls &buffers = {});
}
