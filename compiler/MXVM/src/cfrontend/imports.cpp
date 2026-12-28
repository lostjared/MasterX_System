#include "imports.hpp"
#include "../native_math.hpp"
#include "../native_signatures.hpp"
#include <set>
#include <sstream>
#include <stdexcept>

namespace lsc {
    using std::string;

    // Keep the C backend and frontend on the same ABI. MXVK prototypes
    // include parameter names, whereas the other modules use bare types.
    static string sourceType(string type) {
        if (type == "int64_t")
            return "long long";
        if (type == "uint64_t" || type == "FILE *")
            return "unsigned long long";
        if (type.starts_with("const char *"))
            return "const char *";
        if (auto end = type.rfind(' '); end != string::npos &&
            type != "unsigned long long" && type != "long long" && type != "unsigned int")
            type.erase(end);
        return type;
    }

    static std::map<string, Import> buildImports() {
        using namespace mxvm::native;
        std::map<string, Import> table;
        auto add = [&](const string &module, const string &symbol, const string &result,
                       const std::vector<string> &params) {
            const auto name = module == "sdl" ? "sdl_" + symbol : symbol;
            table.emplace(name, Import{module, symbol, result, params});
        };

        const std::set<string> exposed = {
#define LSC_MXVK_NAME(name) #name,
            MXVK_VM_FUNCTIONS(LSC_MXVK_NAME)
#undef LSC_MXVK_NAME
        };
        for (const auto &[name, sig] : native_signatures) {
            const string module = sig.module;
            if (name == "create_rgb_surface" || name == "free_surface" || name == "blit_surface")
                continue; // The SDL module uses native pointers for surfaces.
            if (module == "mxvk" && !exposed.contains(name))
                continue;
            if (module != "mxvk" && module != "gfx" && module != "sdl" && module != "string" &&
                name != "argc" && name != "argv" && name != "int_to_float" &&
                name != "seed_random" && name != "rand_number" && name != "fsize")
                continue;
            if (name == "delete_str")
                continue;
            string params = sig.parameters;
            if (params.starts_with('('))
                params = params.substr(1, params.size() - 2);
            std::istringstream stream(params);
            std::vector<string> types;
            bool supported = true;
            for (string t; std::getline(stream >> std::ws, t, ',') && t != "void";) {
                // Never pass a virtual address to a native output parameter.
                if (t.find('*') != string::npos && !t.starts_with("const char *") && t != "FILE *")
                    supported = false;
                types.push_back(sourceType(t));
            }
            if (supported)
                add(module, name, string(sig.result).find('*') == string::npos ? sourceType(sig.result) : "char *", types);
        }
        for (const auto &name : c_math_functions) {
            bool binary = name == "pow" || name == "atan2" || name == "hypot" || name == "fmod";
            add("std", name, "double", std::vector<string>(binary ? 2 : 1, "double"));
        }
        for (const auto &name : {"abs", "toupper", "tolower", "isalpha", "isdigit", "isspace"})
            add("std", name, "int", {"int"});
        add("std", "atoi", "int", {"const char *"});
        add("std", "atof", "double", {"const char *"});
        add("std", "rand", "int", {});
        add("std", "srand", "void", {"unsigned int"});
        add("string", "strlen", "unsigned long long", {"const char *"});
        add("string", "strcmp", "int", {"const char *", "const char *"});
        const string handle = "unsigned long long";
        add("io", "fopen", handle, {"const char *", "const char *"});
        add("io", "fclose", "int", {handle});
        add("io", "fseek", "int", {handle, "long", "int"});
        add("io", "feof", "int", {handle});
        add("io", "fputs", "int", {"const char *", handle});
        // The mxx wrapper exposes the five-argument form of mxvk_open.
        table.emplace("mxvk_open", Import{"mxvk", "mxvk_open_window", "int", {"const char *", "int", "int"}});
        add("lsc", "malloc", "void *", {"unsigned long"});
        add("lsc", "calloc", "void *", {"unsigned long", "unsigned long"});
        add("lsc", "free", "void", {"void *"});
        return table;
    }

    const std::map<string, Import> &imports() {
        static const auto table = buildImports();
        return table;
    }

    string declarations(const string &requested) {
        const string module = requested == "graphics" ? "gfx" : requested;
        string source;
        for (const auto &[name, entry] : imports()) {
            if (module == "cstd" ? entry.module == "sdl" || entry.module == "mxvk" || entry.module == "gfx" :
                module != entry.module && !(module == "std" && entry.module == "lsc"))
                continue;
            const string result = module == "cstd" && name == "abs" ? "unsigned int" : entry.result;
            source += result + " " + (module == "cstd" ? "cstd_" : "") + name + "(";
            if (entry.parameters.empty())
                source += "void";
            for (size_t i = 0; i < entry.parameters.size(); ++i)
                source += (i ? ", " : "") + entry.parameters[i] + " p" + std::to_string(i);
            source += "); ";
        }
        if (source.empty())
            throw std::runtime_error("unknown MXVM module " + module);
        return source;
    }
} // namespace lsc
