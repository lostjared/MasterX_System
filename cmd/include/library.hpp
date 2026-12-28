#ifndef __LIBRARY_HPP
#define __LIBRARY_HPP

#include <string>
#include "3rdparty/dylib.hpp"

namespace cmd {
    class Library {
    public:
        Library(const std::string& path) : lib(open(path)) {}
        ~Library() {}
        template<typename FuncType>
        FuncType getFunction(const std::string& name) {
            return reinterpret_cast<FuncType>(lib.get_symbol(name));
        }
        bool hasSymbol(const std::string& name) {
            return lib.has_symbol(name);
        }
    private:
        static dylib open(const std::string &name) {
#ifdef __APPLE__
            // The bundled SDL module lives beside libmxcmd in Frameworks.
            if (name == "sdl-mod") {
                try {
                    return dylib("@loader_path", name);
                } catch (const dylib::load_error &) {
                    // Custom module installations use dyld's search path.
                }
            }
#endif
            return dylib(name);
        }

        dylib lib;
    };
}

#endif
