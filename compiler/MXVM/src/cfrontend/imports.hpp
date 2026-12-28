#pragma once

#include <map>
#include <string>
#include <vector>

namespace lsc {
    struct Import {
        std::string module, symbol, result;
        std::vector<std::string> parameters;
    };
    const std::map<std::string, Import> &imports();
    std::string declarations(const std::string &module);
}
