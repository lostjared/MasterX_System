/**
 * @file main.cpp
 * @brief MXVM command-line entry point — argument parsing, interpretation, and compilation dispatch
 * @author Jared Bruni
 */
#include "version_info.hpp"
#include "argz.hpp"
#include "../icode_gen_llvm.hpp"
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include "mxvm/dynamic_library.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <mxvm/mxvm.hpp>
#include <mxvm/bytecode.hpp>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

enum class vm_action {
    null_action = 0,
    translate,
    interpret,
    compile
};
enum class vm_target {
    generic,
    llvm_ir,
    bytecode,
    x86_64_linux,
    x86_64_macos,
    x86_64_windows,
    arm64_macos
};

std::ostream &operator<<(std::ostream &out, const vm_action &ae) {
    switch (ae) {
    case vm_action::null_action:
        out << "null action";
        break;
    case vm_action::translate:
        out << "translate";
        break;
    case vm_action::interpret:
        out << "interpret";
        break;
    case vm_action::compile:
        out << "compille";
        break;
    default:
        std::cerr << "Error: ";
        break;
    }
    return out;
}

std::ostream &operator<<(std::ostream &out, const vm_target &t) {
    switch (t) {
    case vm_target::x86_64_linux:
        out << "linux";
        break;
    case vm_target::generic:
        out << "generic";
        break;
    case vm_target::llvm_ir:
        out << "llvm";
        break;
    case vm_target::bytecode:
        out << "bytecode";
        break;
    case vm_target::x86_64_macos:
        out << "macos";
        break;
    case vm_target::x86_64_windows:
        out << "windows";
        break;
    case vm_target::arm64_macos:
        out << "macos-arm";
        break;
    }
    return out;
}

struct Args {
    std::string source_file;
    std::vector<std::string> source_files;
    bool object_path_explicit = false;
    bool include_path_explicit = false;
    std::string output_file;
#ifdef MXVM_MODULE_PATH
    std::string module_path = MXVM_MODULE_PATH;
    std::string include_path = MXVM_MODULE_INCLUDE_PATH;
#else
    std::string module_path = "/usr/local/lib";
    std::string include_path = "/usr/local/include/mxvm/modules";
#endif
    std::string object_path = ".";
    vm_action action = vm_action::null_action;
    vm_target target = vm_target::x86_64_linux;
    std::vector<std::string> argv;
    mxvm::Platform platform = mxvm::Platform::LINUX;
    int platform_argc = 0;
    char **platform_argv = nullptr;
    bool Makefile = false;
    bool only_test = false;
    std::string toolchain;
    std::string opt_level;
    bool vc = false;
    bool run_bytecode = false;
};

template <typename T>
void print_help(T &type) {
    std::cout << Col("MXVM: Compiler/Interpreter ", mx::Color::BRIGHT_CYAN) << "v" << VERSION_INFO << "\n";
    std::cout << "(C) 2026 " << Col("LostSideDead Software", mx::Color::BRIGHT_BLUE) << "\n";
    std::cout << "https://lostsidedead.biz\n";
    type.help(std::cout);
}

int process_arguments(Args *args);
int action_translate(const mxvm::Platform &platform, std::unique_ptr<mxvm::Program> &program, Args *args);
int action_interpret(bool only_test, std::string_view include_path, std::string_view object_path, const std::vector<std::string> &argv, std::string_view input, std::string_view mod_path);
int action_run_bytecode(const Args &args);
int translate_x64(const mxvm::Platform &platform, std::unique_ptr<mxvm::Program> &program, Args *args);
void collectAndRegisterAllExterns(std::unique_ptr<mxvm::Program> &program);
void createMakefile(Args *args);

static std::filesystem::path module_directory(const Args &args, const std::string &module) {
    return std::filesystem::path(args.module_path) / "modules" / module;
}

static std::optional<std::filesystem::path> find_module_archive(const Args &args,
                                                                 const std::string &module,
                                                                 bool msvc) {
    const auto directory = module_directory(args, module);
    const auto name = msvc ? "mxvm_" + module + "_static.lib"
                           : "libmxvm_" + module + "_static.a";
    const auto candidate = directory / name;
    if (std::filesystem::is_regular_file(candidate))
        return candidate;
    return std::nullopt;
}

// Prefer the runtime beside the selected MXVM libraries. A build tree also
// keeps the SDK in a sibling directory of the MXVM install prefix.
#ifdef __APPLE__
static std::optional<std::filesystem::path> find_macos_runtime_dir(const Args &args, const std::string &module) {
    std::error_code error;
    const auto libraries = std::filesystem::weakly_canonical(args.module_path, error);
    if (error)
        return std::nullopt;
    const auto build_sdk = libraries.parent_path().parent_path() / "sdk" / "lib";
    const auto filename = module == "gfx" ? "libls-graphics.dylib" :
                          module == "cstd" ? "libcstd.dylib" : "libls-mxvk.dylib";
    for (const auto &directory : {libraries, module_directory(args, module), build_sdk}) {
        if (std::filesystem::is_regular_file(directory / filename, error))
            return std::filesystem::absolute(directory);
    }
#ifdef MXVK_CONFIGURED_LIBRARY
    const std::filesystem::path configured(MXVK_CONFIGURED_LIBRARY);
    if (module == "mxvk" && std::filesystem::is_regular_file(configured, error))
        return configured.parent_path();
#endif
    return std::nullopt;
}
#endif

static std::string shell_quote_path(const std::filesystem::path &path) {
#ifdef _WIN32
    const auto value = path.string();
    if (value.find_first_of("\"%\r\n") != std::string::npos)
        throw std::runtime_error("unsupported character in compiler path: " + value);
    return "\"" + value + "\"";
#else
    std::string quoted = "'";
    for (char ch : path.string()) {
        if (ch == '\'')
            quoted += "'\\''";
        else
            quoted += ch;
    }
    return quoted + "'";
#endif
}

static void append_module_link_flags(std::ostringstream &command, const Args &args,
                                     const std::set<std::string> &modules, bool msvc,
                                     bool include_sdl_dependencies) {
    for (const auto &module : modules) {
        const auto archive = find_module_archive(args, module, msvc);
        if (!archive) {
            throw std::runtime_error("could not find static archive for module '" + module + "' under " + module_directory(args, module).string());
        }
        command << shell_quote_path(*archive) << " ";
    }
    if (!msvc && (modules.contains("lsc") || modules.contains("gfx") || modules.contains("cstd"))) {
        command << (args.platform == mxvm::Platform::DARWIN ? "-lc++ " : "-lstdc++ ");
    }
#ifdef __APPLE__
    if (!msvc) {
        std::set<std::filesystem::path> runtime_dirs;
        for (const auto &module : modules) {
            if (module == "gfx" || module == "mxvk" || module == "cstd") {
                if (auto dir = find_macos_runtime_dir(args, module))
                    runtime_dirs.insert(*dir);
            }
        }
        for (const auto &dir : runtime_dirs)
            command << "-Xlinker -rpath -Xlinker " << shell_quote_path(dir) << " ";
    }
#endif
    if (include_sdl_dependencies && modules.contains("sdl")) {
#ifdef __APPLE__
        if (!msvc && (args.platform == mxvm::Platform::DARWIN || args.target == vm_target::generic)) {
            std::error_code error;
            const auto libraries = std::filesystem::weakly_canonical(args.module_path, error);
            if (!error) {
                const auto frameworks = libraries.parent_path().parent_path().parent_path() / "Frameworks";
                const auto sdl = frameworks / "libSDL3.0.dylib";
                const auto ttf = frameworks / "libSDL3_ttf.0.dylib";
                if (std::filesystem::is_regular_file(sdl, error) &&
                    std::filesystem::is_regular_file(ttf, error)) {
                    // MXVK in the app already uses this SDL pair. Link the same
                    // copies so dyld registers each Objective-C class only once.
                    command << shell_quote_path(sdl) << ' ' << shell_quote_path(ttf)
                            << " -Xlinker -rpath -Xlinker " << shell_quote_path(frameworks) << ' ';
                    return;
                }
            }
        }
#endif
        const auto directory = module_directory(args, "sdl");
        if (msvc) {
            for (const auto &name : {"SDL3.lib", "SDL3_ttf.lib"}) {
                const auto library = directory / name;
                if (std::filesystem::is_regular_file(library))
                    command << shell_quote_path(library) << " ";
            }
        } else {
#ifdef __APPLE__
            command << "-L" << shell_quote_path(directory) << " -L/opt/homebrew/lib -L/usr/local/lib -lSDL3 -lSDL3_ttf ";
#else
            command << "-L" << shell_quote_path(directory) << " -lSDL3 -lSDL3_ttf ";
#endif
        }
    }
    if (!msvc && args.platform == mxvm::Platform::LINUX &&
        (modules.contains("mxvk") || modules.contains("gfx") || modules.contains("cstd")))
        command << "-ldl ";
}

void discover_module_paths(Args &args, const std::filesystem::path &executable_path) {
    std::error_code error;
    const auto resolved_executable = std::filesystem::weakly_canonical(executable_path, error);
    if (error)
        return;

    const auto install_prefix = resolved_executable.parent_path().parent_path();
#ifdef MXVM_INSTALL_LIBDIR
    const auto libraries = install_prefix / MXVM_INSTALL_LIBDIR;
#else
    const auto libraries = install_prefix / "lib";
#endif
    const auto modules = libraries / "modules";
    if (std::filesystem::is_directory(modules)) {
        args.module_path = libraries.generic_string();
        const auto includes = install_prefix / "include" / "mxvm" / "modules";
        // Bundled installations may keep declarations beside the libraries.
        args.include_path = std::filesystem::is_directory(includes)
            ? includes.generic_string() : modules.generic_string();
        return;
    }

    // A build-tree executable lives in <build>/src/vm.
    const auto build_root = resolved_executable.parent_path().parent_path().parent_path();
    const auto build_modules = build_root / "modules";
    if (std::filesystem::is_directory(build_modules)) {
        args.module_path = build_root.generic_string();
        args.include_path = build_modules.generic_string();
    }
}

Args proc_args(int argc, char **argv) {
    Args args;
    std::string p = "linux";
#ifdef _WIN32
    p = "windows";
    std::wstring executable(32768, L'\0');
    const auto length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (length != 0 && length < executable.size()) {
        executable.resize(length);
        discover_module_paths(args, std::filesystem::path(executable));
    }
#elif defined(__APPLE__)
    // Resolve symlinks so commands installed in a PATH directory find their bundle.
    uint32_t executable_size = 0;
    _NSGetExecutablePath(nullptr, &executable_size);
    std::vector<char> executable(executable_size);
    if (_NSGetExecutablePath(executable.data(), &executable_size) == 0)
        discover_module_paths(args, executable.data());
#elif defined(__linux__)
    std::error_code error;
    const auto executable_path = std::filesystem::canonical("/proc/self/exe", error);
    if (!error)
        discover_module_paths(args, executable_path);
#endif
#ifdef __APPLE__
    p = "macos";
#endif
#ifdef __linux__
    p = "linux";
#endif
    if (p == "macos") {
        args.platform = mxvm::Platform::DARWIN;
        args.target = vm_target::x86_64_macos;
    } else if (p == "linux") {
        args.platform = mxvm::Platform::LINUX;
        args.target = vm_target::x86_64_linux;
    } else if (p == "windows") {
        args.platform = mxvm::Platform::WINX64;
        args.target = vm_target::x86_64_windows;
    }

    // Arguments after `--` belong to the MXVM program, not to mxvmc itself.
    // Keep `--args` as a compatibility alias for existing invocations.
    int separator = argc;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--" || argument == "--args") {
            separator = i;
            break;
        }
    }

    std::vector<char *> v;
    v.reserve(static_cast<size_t>(separator));
    for (int i = 0; i < separator; ++i)
        v.push_back(argv[i]);

    for (int i = separator + 1; i < argc; ++i) {
        args.argv.push_back(argv[i]);
    }
    mx::Argz<std::string> argz(static_cast<int>(v.size()), v.data());
    args.platform_argc = argc;
    args.platform_argv = argv;
    argz.addOptionSingleValue('o', "output file")
        .addOptionSingleValue('a', "action")
        .addOptionDoubleValue(128, "action", "action to take [translate, compile, interpret]")
        .addOptionSingleValue('t', "target")
        .addOptionDoubleValue(129, "target", "output target: [generic, llvm, bytecode, linux, macos, macos-arm, windows]")
        .addOptionSingle('d', "debug mode")
        .addOptionDouble(130, "debug", "debug mode")
        .addOptionSingle('i', "instruction trace mode")
        .addOptionDouble(131, "instruction", "instruction trace on")
        .addOptionSingle('h', "Help")
        .addOptionDouble(132, "help", "Help output")
        .addOptionDouble(133, "html", "debug html")
        .addOptionSingle('D', "print html")
        .addOptionSingleValue('x', "object path")
        .addOptionDoubleValue(136, "object-path", "Object path")
        .addOptionSingleValue('p', "path")
        .addOptionDoubleValue(134, "path", "module path")
        .addOptionSingleValue('I', "include path")
        .addOptionDoubleValue(137, "include", "include path")
        .addOptionSingle('m', "gemerate Makefile")
        .addOptionDouble(140, "makefile", "generate Makefile")
        .addOptionDouble(141, "dry-run", "check for correctness do not execute")
        .addOptionSingleValue('T', "toolchain prefix")
        .addOptionDoubleValue(142, "toolchain", "toolchain prefix, or a 64-bit target triple for LLVM")
        .addOptionDouble(143, "vc", "use MSVC for generic C or the MSVC ABI for LLVM")
        .addOptionDoubleValue(145, "opt-level", "LLVM optimization level [0, 1, 2, 3, s, z] (default 3)")
        .addOptionDouble(144, "run", "run a binary MXVM bytecode file (.mx)");

    if (argc == 1) {
        print_help(argz);
    }
    mx::Argument<std::string> arg;
    int value = 0;
    try {
        while ((value = argz.proc(arg)) != -1) {
            switch (value) {
            case 141:
                args.only_test = true;
                break;
            case 143:
                args.vc = true;
                break;
            case 145:
                args.opt_level = arg.arg_value;
                if (args.opt_level.size() != 1 || args.opt_level.find_first_not_of("0123sz") != std::string::npos)
                    throw mx::ArgException<std::string>("Invalid LLVM optimization level");
                break;
            case 144:
                args.run_bytecode = true;
                args.action = vm_action::interpret;
                break;
            case 'T':
            case 142:
                args.toolchain = arg.arg_value;
                break;
            case 'm':
            case 140:
                args.Makefile = true;
                break;
            case 'I':
            case 137:
                args.include_path = arg.arg_value;
                args.include_path_explicit = true;
                break;
            case 'x':
            case 136:
                args.object_path = arg.arg_value;
                args.object_path_explicit = true;
                break;
            case 134:
            case 'p':
                args.module_path = arg.arg_value;
                break;
            case 133:
            case 'D':
                mxvm::html_mode = true;
                break;
            case 'h':
            case 132:
                print_help(argz);
                break;
            case 'i':
            case 131:
                mxvm::instruct_mode = true;
                break;
            case 'd':
            case 130:
                mxvm::debug_mode = true;
                break;
            case 'o':
                args.output_file = arg.arg_value;
                break;
            case 'a':
            case 128:
                if (arg.arg_value == "translate") {
                    args.action = vm_action::translate;
                } else if (arg.arg_value == "interpret") {
                    args.action = vm_action::interpret;
                } else if (arg.arg_value == "compile") {
                    args.action = vm_action::compile;
                } else {
                    throw mx::ArgException<std::string>("Error invalid action value");
                }
                break;
            case 't':
            case 129:
                if (arg.arg_value == "generic") {
                    // Generic C uses the host C ABI and the same Linux-style
                    // static module archives as the existing compiler path.
                    args.target = vm_target::generic;
                    args.platform = mxvm::Platform::LINUX;
                } else if (arg.arg_value == "llvm") {
                    args.target = vm_target::llvm_ir;
                } else if (arg.arg_value == "bytecode") {
                    args.target = vm_target::bytecode;
                } else if (arg.arg_value == "macos" || arg.arg_value == "macos-arm") {
                    args.platform = mxvm::Platform::DARWIN;
                    args.target = arg.arg_value == "macos-arm" ? vm_target::arm64_macos : vm_target::x86_64_macos;
                } else if (arg.arg_value == "linux") {
                    args.platform = mxvm::Platform::LINUX;
                    args.target = vm_target::x86_64_linux;
                } else if (arg.arg_value == "windows") {
                    args.platform = mxvm::Platform::WINX64;
                    args.target = vm_target::x86_64_windows;
                } else {
                    throw mx::Exception("Error platform unsupported.\n");
                }
                break;
            default:
            case '-':
                args.source_files.push_back(arg.arg_value);
                break;
            }
        }
    } catch (mx::ArgException<std::string> &exec) {
        std::cerr << Col("MXVM: ", mx::Color::RED) << "Command Line Argument Parsing Sytnax Error: " << exec.text() << "\n";
        exit(EXIT_FAILURE);
    } catch (const mx::Exception &e) {
        std::cerr << Col("MXVM: ", mx::Color::RED) << " Exception: " << e.what() << "\n";
    }

    if (!args.source_files.empty()) {
        args.source_file = args.source_files.front();
        const auto root_directory = std::filesystem::absolute(args.source_file).parent_path();
        if (!args.object_path_explicit)
            args.object_path = root_directory.string();
        for (size_t i = 1; i < args.source_files.size(); ++i) {
            auto unit = std::filesystem::path(args.source_files[i]);
            if (unit.extension() != ".mxvm") unit += ".mxvm";
            if (std::filesystem::absolute(unit).parent_path().lexically_normal() !=
                std::filesystem::absolute(args.object_path).lexically_normal())
                throw mx::Exception("Object files must be in the object path: " + unit.string());
            if (!std::filesystem::is_regular_file(unit))
                throw mx::Exception("Object file not found: " + unit.string());
        }
        // Resolve module definitions alongside the libraries selected with --path.
        const auto module_root = std::filesystem::path(args.module_path);
        if (!args.include_path_explicit && std::filesystem::is_directory(module_root / "modules")) {
            const auto build_includes = module_root / "modules";
            const auto installed_includes = module_root.parent_path() / "include/mxvm/modules";
            if (std::filesystem::is_directory(installed_includes))
                args.include_path = installed_includes.string();
            else
                args.include_path = build_includes.string();
        }
    }
    if (!args.source_file.empty()) {
        constexpr std::string_view ir_ext = ".mxvm";
        constexpr std::string_view bytecode_ext = ".mx";
        const bool is_ir = args.source_file.size() >= ir_ext.size() &&
            std::string_view(args.source_file).substr(args.source_file.size() - ir_ext.size()) == ir_ext;
        const bool is_bytecode = args.source_file.size() >= bytecode_ext.size() &&
            std::string_view(args.source_file).substr(args.source_file.size() - bytecode_ext.size()) == bytecode_ext;
        if (!is_ir && !is_bytecode) {
            args.source_file += ir_ext;
        }
    }
    if (args.source_file.empty()) {
        std::cerr << Col("MXVM: Error ", mx::Color::RED) << "source file required..\n";
        exit(EXIT_FAILURE);
    }
    if (args.module_path.empty()) {
        std::cerr << Col("MXVM: Errror: ", mx::Color::RED) << "please set module path.\n";
        exit(EXIT_FAILURE);
    }

    if (!args.opt_level.empty() && (args.target != vm_target::llvm_ir ||
        (args.action != vm_action::compile && !args.Makefile)))
        throw std::runtime_error("--opt-level requires --action compile --target llvm");
    if (args.target == vm_target::llvm_ir && !args.toolchain.empty()) {
        if (args.toolchain.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.") != std::string::npos ||
            !(args.toolchain.starts_with("x86_64-") || args.toolchain.starts_with("aarch64-") ||
              args.toolchain.starts_with("arm64-") || args.toolchain.starts_with("riscv64-")))
            throw std::runtime_error("LLVM --toolchain expects a 64-bit target triple");
        if (args.toolchain.find("windows") != std::string::npos || args.toolchain.find("mingw") != std::string::npos)
            args.platform = mxvm::Platform::WINX64;
        else if (args.toolchain.find("apple") != std::string::npos)
            args.platform = mxvm::Platform::DARWIN;
        else
            args.platform = mxvm::Platform::LINUX;
        if (args.vc && !args.toolchain.ends_with("-msvc"))
            throw std::runtime_error("--vc requires an MSVC target triple");
        if (args.toolchain.ends_with("-msvc")) args.vc = true;
    }
    if (args.target == vm_target::llvm_ir && args.vc && args.platform != mxvm::Platform::WINX64)
        throw std::runtime_error("--vc requires a Windows target for LLVM");
    return args;
}

int main(int argc, char **argv) {
    try {
        Args args = proc_args(argc, argv);
        return process_arguments(&args);
    } catch (const std::exception &error) {
        std::cerr << "MXVM: " << error.what() << "\n";
        return EXIT_FAILURE;
    }
}

static std::string clang_command() {
    const char *clang = std::getenv("CLANG");
    return shell_quote_path(clang && *clang ? clang : "clang");
}

static std::string llvm_driver_target(const Args &args) {
    if (!args.toolchain.empty()) return args.toolchain;
    if (args.platform == mxvm::Platform::WINX64)
        return args.vc ? "x86_64-pc-windows-msvc" : "x86_64-w64-windows-gnu";
#if defined(__linux__) && defined(__x86_64__)
    return "x86_64-unknown-linux-gnu";
#elif defined(__linux__) && defined(__aarch64__)
    return "aarch64-unknown-linux-gnu";
#else
    return {};
#endif
}

static std::string llvm_module_triple(const Args &args) {
    auto triple = llvm_driver_target(args);
#ifdef __APPLE__
    if (!triple.empty()) return triple;

    // The driver triple can say Darwin or omit the patch version. Ask the
    // selected Clang for the exact IR spelling with the current SDK and
    // deployment target, leaving its native target selection unchanged.
    const auto command = clang_command() + " -S -emit-llvm -x c /dev/null -o -";
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(command.c_str(), "r"), pclose);
    if (pipe) {
        constexpr std::string_view prefix = "target triple = \"";
        char buffer[512];
        while (std::fgets(buffer, sizeof(buffer), pipe.get())) {
            std::string_view line(buffer);
            if (!line.starts_with(prefix)) continue;
            line.remove_prefix(prefix.size());
            const auto end = line.find('"');
            if (end == std::string_view::npos) continue;
            const auto target = line.substr(0, end);
            if ((target.starts_with("arm64-apple-macos") || target.starts_with("x86_64-apple-macos")) &&
                target.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_.") == std::string_view::npos)
                triple = target;
        }
        const bool read_error = std::ferror(pipe.get());
        if (pclose(pipe.release()) != 0 || read_error) triple.clear();
    }
    if (triple.empty())
        std::cerr << "MXVM: Could not detect Clang's macOS target. Emitting LLVM IR without a target triple. "
                     "Set CLANG or specify --toolchain to select one.\n";
#endif
    return triple;
}

static int compile_llvm(const Args &args, const mxvm::Program &program) {
    std::ostringstream command;
    command << clang_command()
            << " -O" << (args.opt_level.empty() ? "3" : args.opt_level) << ' ';
    if (const auto triple = llvm_driver_target(args); !triple.empty())
        command << "--target=" << triple << ' ';

    const auto ir = program.name + ".ll";
    auto output = args.output_file;
    if (output.empty())
        output = program.name + (args.platform == mxvm::Platform::WINX64 ? ".exe" : "");
    command << shell_quote_path(std::filesystem::absolute(ir)) << ' ';
    std::set<std::string> modules;
    for (const auto &external : program.external)
        if (external.module && external.mod != "main" && external.name != "strlen")
            modules.insert(external.mod);
    append_module_link_flags(command, args, modules, args.vc, true);
    // MSVC modules use /MD. Bare IR also needs the out-of-line stdio
    // definitions normally provided by the UCRT headers.
    if (args.vc)
        command << "-Xlinker /NODEFAULTLIB:libcmt -Xlinker /DEFAULTLIB:msvcrt "
                   "-Xlinker /DEFAULTLIB:legacy_stdio_definitions ";
    else
        command << "-lm ";
    command << "-o " << shell_quote_path(output);
    std::cout << command.str() << std::endl;
#ifdef _WIN32
    const auto cmd = "\"" + command.str() + "\"";
#else
    const auto cmd = command.str();
#endif
    if (std::system(cmd.c_str()) != 0) {
        std::cerr << "MXVM: LLVM compilation/link failed. Check Clang on PATH or set CLANG to its executable.\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

int process_arguments(Args *args) {
    if (args->Makefile) {
        createMakefile(args);
        return EXIT_SUCCESS;
    }
    int exitCode = 0;
    if (!std::filesystem::is_regular_file(args->source_file) || !std::filesystem::exists(args->source_file)) {
        std::cerr << Col("MXVM: Error: ", mx::Color::RED) << "input file: " << args->source_file << " does not exist or is not regular file.\n";
        return EXIT_FAILURE;
    }

    if (args->run_bytecode)
        return action_run_bytecode(*args);

    std::unique_ptr<mxvm::Program> program(new mxvm::Program());
    program->setMainBase(program.get());
    program->platform = args->platform;
    program->generic_target = args->target == vm_target::generic;
    program->arm64_target = args->target == vm_target::arm64_macos;
    if (args->action == vm_action::compile) {
        exitCode = action_translate(args->platform, program, args);
        if (args->target == vm_target::llvm_ir)
            return exitCode ? exitCode : compile_llvm(*args, *program);
        if (exitCode == 0) {
            if (mxvm::Program::base != nullptr && !mxvm::Program::base->root_name.empty()) {
                if (args->target == vm_target::generic) {
                    // --vc is explicit and always uses cl.exe. Otherwise an
                    // explicitly supplied toolchain takes precedence, with
                    // plain gcc as the default compiler.
                    std::string compiler;
                    if (args->vc)
                        compiler = "cl";
                    else if (!args->toolchain.empty())
                        compiler = args->toolchain + "-gcc";
                    else if (args->platform == mxvm::Platform::DARWIN)
                        compiler = "clang";
                    else
                        compiler = "gcc";
                    std::ostringstream cc_cmd;
                    cc_cmd << compiler << " ";
                    if (args->vc)
                        cc_cmd << "/O2 /MD ";
                    else
                        cc_cmd << "-O3 ";
                    for (const auto &f : mxvm::Program::base->filenames)
                        cc_cmd << '"' << f << '"' << ' ';
                    std::set<std::string> arch;
                    for (const auto &m : mxvm::Program::base->external) {
                        if (m.module && m.mod != "main" && m.name != "strlen")
                            arch.insert(m.mod);
                    }
                    append_module_link_flags(cc_cmd, *args, arch, args->vc, true);
                    if (args->vc)
                        cc_cmd << "/Fe:" << mxvm::Program::base->root_name << ".exe";
                    else
                        cc_cmd << "-lm -o \"" << mxvm::Program::base->root_name << "\"";
                    std::cout << cc_cmd.str() << "\n";
                    if (system(cc_cmd.str().c_str()) != 0) {
                        std::cerr << Col("MXVM: ", mx::Color::RED) << "C compilation/linking failed\n";
                        return EXIT_FAILURE;
                    }
                } else if (args->platform == mxvm::Platform::LINUX || args->platform == mxvm::Platform::WINX64) {
                    std::vector<std::string> object_files;
                    std::string assembler = args->toolchain.empty() ? "as" : args->toolchain + "-as";
                    const char *as_env = getenv("AS");
                    if (as_env != nullptr) {
                        assembler = as_env;
                    }
                    std::string asflags;
                    const char *asf = getenv("ASFLAGS");
                    if (asf != nullptr) {
                        asflags = asf;
                    }

                    for (auto &f : mxvm::Program::base->filenames) {
                        std::string obj_file = f;
                        size_t pos = obj_file.rfind(".s");
                        if (pos != std::string::npos) {
                            obj_file.replace(pos, 2, ".o");
                        } else {
                            obj_file += ".o";
                        }
                        std::ostringstream as_cmd;
                        as_cmd << assembler << " " << asflags << " " << f << " -o " << obj_file;
                        std::cout << as_cmd.str() << "\n";

                        int as_result = system(as_cmd.str().c_str());
                        if (as_result != 0) {
                            std::cerr << Col("MXVM: ", mx::Color::RED) << "Assembly failed\n";
                            return EXIT_FAILURE;
                        }
                        object_files.push_back(obj_file);
                    }

                    std::string linker = args->toolchain.empty()
                        ? (args->platform == mxvm::Platform::WINX64 ? "gcc" : "cc")
                        : args->toolchain + "-gcc";
                    const char *cc_env = getenv("CC");
                    if (cc_env != nullptr) {
                        linker = cc_env;
                    }
                    std::string ldflags;
                    const char *ldf = getenv("LDFLAGS");
                    if (ldf != nullptr) {
                        ldflags = ldf;
                    }
                    ldflags += " -lm ";

                    std::ostringstream modules_archives;
                    std::set<std::string> arch;
                    for (auto &m : mxvm::Program::base->external) {
                        if (m.module == true && m.mod != "main" && m.name != "strlen") {
                            arch.insert(m.mod);
                        }
                    }

                    append_module_link_flags(modules_archives, *args, arch, false, true);

                    std::ostringstream cc_cmd;
                    cc_cmd << linker << " ";

                    for (auto &obj : object_files) {
                        cc_cmd << obj << " ";
                    }

                    cc_cmd << modules_archives.str() << " "
                           << ldflags << " "
                           << "-o " << mxvm::Program::base->root_name;
                    if (args->platform == mxvm::Platform::WINX64)
                        cc_cmd << ".exe";

                    std::cout << cc_cmd.str() << "\n";
                    int cc_result = system(cc_cmd.str().c_str());
                    if (cc_result != 0) {
                        std::cerr << Col("MXVM: ", mx::Color::RED) << "Linking failed\n";
                        return EXIT_FAILURE;
                    }
                } else if (args->platform == mxvm::Platform::DARWIN) {
                    std::vector<std::string> object_files;
                    std::string clang = args->toolchain.empty() ? "clang" : args->toolchain + "-clang";
                    const char *clang_env = getenv("CLANG");
                    if (clang_env != nullptr) {
                        clang = clang_env;
                    }
                    std::string cflags;
                    const char *cflags_env = getenv("CFLAGS");
                    if (cflags_env != nullptr) {
                        cflags = cflags_env;
                    }
                    if (args->target == vm_target::arm64_macos) {
                        // Allow clang on macOS or a cross-clang installation
                        // to assemble/link the AArch64 Darwin output.
                        cflags += " -target arm64-apple-macos";
                    }

                    for (auto &f : mxvm::Program::base->filenames) {
                        std::string obj_file = f;
                        size_t pos = obj_file.rfind(".s");
                        if (pos != std::string::npos) {
                            obj_file.replace(pos, 2, ".o");
                        } else {
                            obj_file += ".o";
                        }
                        std::ostringstream clang_cmd;
                        clang_cmd << clang << " -c " << cflags << " " << f << " -o " << obj_file;
                        std::cout << clang_cmd.str() << "\n";
                        int clang_result = system(clang_cmd.str().c_str());
                        if (clang_result != 0) {
                            std::cerr << Col("MXVM: ", mx::Color::RED) << "Assembly failed\n";
                            return EXIT_FAILURE;
                        }
                        object_files.push_back(obj_file);
                    }

                    std::string ldflags;
                    const char *ldf = getenv("LDFLAGS");
                    if (ldf != nullptr) {
                        ldflags = ldf;
                    }
                    if (args->target == vm_target::arm64_macos)
                        ldflags += " -target arm64-apple-macos";

                    ldflags += " -lm ";

                    std::ostringstream modules_archives;
                    std::set<std::string> arch;
                    for (auto &m : mxvm::Program::base->external) {
                        if (m.module == true && m.mod != "main" && m.name != "strlen") {
                            arch.insert(m.mod);
                        }
                    }
                    append_module_link_flags(modules_archives, *args, arch, false, true);
                    std::ostringstream clang_link_cmd;
                    clang_link_cmd << clang << " ";
                    for (auto &obj : object_files) {
                        clang_link_cmd << obj << " ";
                    }
                    clang_link_cmd << modules_archives.str() << " "
                                   << ldflags << " "
                                   << "-o " << mxvm::Program::base->root_name;
                    std::cout << clang_link_cmd.str() << "\n";
                    int clang_link_result = system(clang_link_cmd.str().c_str());
                    if (clang_link_result != 0) {
                        std::cerr << Col("MXVM: ", mx::Color::RED) << "Linking failed\n";
                        return EXIT_FAILURE;
                    }
                }
            }
        }
    } else if (args->action == vm_action::translate) {
        exitCode = action_translate(args->platform, program, args);
    } else if (args->action == vm_action::interpret && !args->source_file.empty()) {
        exitCode = action_interpret(args->only_test, args->include_path, args->object_path, args->argv, args->source_file, args->module_path);
    } else if (args->action == vm_action::null_action && !args->source_file.empty()) {
        exitCode = action_interpret(args->only_test, args->include_path, args->object_path, args->argv, args->source_file, args->module_path);
    } else {
        std::cerr << Col("MXVM: Error ", mx::Color::RED) << "invalid action/command\n";
        return EXIT_FAILURE;
    }
    return exitCode;
}

int action_translate(const mxvm::Platform &platform, std::unique_ptr<mxvm::Program> &program, Args *args) {
    return translate_x64(platform, program, args);
}

int translate_x64(const mxvm::Platform &platform, std::unique_ptr<mxvm::Program> &program, Args *args) {
    std::string_view include_path = args->include_path;
    std::string_view object_path = args->object_path;
    std::string_view input = args->source_file;
    std::string_view mod_path = args->module_path;
    std::string_view output = args->output_file;
    try {

        std::string input_file(input);
        std::fstream file;
        file.open(input_file, std::ios::in);
        if (!file.is_open()) {
            throw mx::Exception("Error could not open file: " + input_file);
        }
        std::ostringstream stream;
        stream << file.rdbuf();
        file.close();
        mxvm::Parser parser(stream.str());
        parser.platform = platform;
        parser.scan();

        program->filename = input_file;
        parser.module_path = std::string(mod_path);
        parser.object_path = std::string(object_path);
        parser.include_path = include_path;
        const auto mode = args->target == vm_target::bytecode ? mxvm::Mode::MODE_INTERPRET :
                          args->target == vm_target::llvm_ir ? mxvm::Mode::MODE_COMPILE_DEFERRED :
                          mxvm::Mode::MODE_COMPILE;
        if (parser.generateProgramCode(mode, program)) {
            if (args->target == vm_target::bytecode) {
                program->flatten(program.get());
                std::function<void(mxvm::Program *)> copy_variables = [&](mxvm::Program *object) {
                    for (const auto &[name, variable] : object->vars) {
                        if (program->vars.find(name) == program->vars.end())
                            program->vars.emplace(name, variable);
                    }
                    for (const auto &child : object->objects)
                        copy_variables(child.get());
                };
                copy_variables(program.get());
                const std::filesystem::path output_file = args->output_file.empty()
                    ? std::filesystem::path(program->name + ".mx")
                    : std::filesystem::path(args->output_file);
                std::string error;
                if (!mxvm::write_bytecode(*program, output_file, error)) {
                    std::cerr << Col("MXVM: Exception: ", mx::Color::RED) << error << "\n";
                    return EXIT_FAILURE;
                }
                std::cout << Col("MXVM: Generated bytecode: ", mx::Color::BRIGHT_GREEN) << output_file.string() << "\n";
                return EXIT_SUCCESS;
            }
            collectAndRegisterAllExterns(program);
            if (args->target == vm_target::llvm_ir) {
                const std::filesystem::path ir = args->action == vm_action::translate && !output.empty()
                    ? std::string(output) : program->name + ".ll";
                if (args->action == vm_action::compile && !output.empty() &&
                    std::filesystem::absolute(ir).lexically_normal() == std::filesystem::absolute(output).lexically_normal())
                    throw std::runtime_error("LLVM executable and IR must have different filenames");
                for (const auto &path : {ir, std::filesystem::path(output)}) {
                    if (!path.empty() && std::filesystem::exists(path) &&
                        std::filesystem::equivalent(path, args->source_file))
                        throw std::runtime_error("LLVM output would overwrite the input file");
                }
                const auto triple = llvm_module_triple(*args);
                if (!triple.empty()) program->assembly_code = "target triple = \"" + triple + "\"\n";
                program->assembly_code += mxvm::generate_llvm(*program, platform);
                std::ofstream file(ir);
                file << program->assembly_code;
                file.close();
                if (!file) throw std::runtime_error("could not write LLVM IR: " + ir.string());
                std::cout << "MXVM: Generated LLVM IR: " << ir.string() << '\n';
                if (mxvm::html_mode) {
                    std::ofstream html(program->name + ".html");
                    parser.generateDebugHTML(html, program);
                }
                return EXIT_SUCCESS;
            }
            std::string output_file(output);
            const bool generic = args->target == vm_target::generic;
            std::string program_name = output_file.empty() ? program->name + (generic ? ".c" : ".s") : output_file;
            std::fstream file;
            if (program->root_name == program->name)
                program->object = false;
            else
                program->object = true;
            file.open(program_name, std::ios::out);
            if (file.is_open()) {
                std::ostringstream code_v;
                if (generic)
                    program->generic_generateCode(program->object, code_v);
                else
                    program->generateCode(platform, program->object, code_v);
                program->assembly_code = code_v.str();
                // The existing peephole pass is x86-64 syntax aware.  ARM64
                // output is already emitted in its final Darwin syntax and
                // must not pass through x86 register/label rewrites.
                std::string opt_code = generic ? program->assembly_code :
                    (program->arm64_target ? program->assembly_code : program->gen_optimize(program->assembly_code, platform));
                file << opt_code;
                if (mxvm::html_mode) {
                    std::ofstream htmlFile(program->name + ".html");
                    if (htmlFile.is_open()) {
                        parser.generateDebugHTML(htmlFile, program);
                        std::cout << Col("MXVM: Generated Debug HTML for: ", mx::Color::BRIGHT_GREEN) << program->name << "\n";
                    }
                    htmlFile.close();
                }
                file.close();
                if (mxvm::Program::base != nullptr) {
                    mxvm::Program::base->add_filename(generic ? program_name : program->name + ".s");
                }
            }
        } else {
            std::cerr << Col("MXVM: Exception: ", mx::Color::RED) << "Failed to generate intermedaite code" << "\n";
            exit(EXIT_FAILURE);
        }
    } catch (const mx::Exception &e) {
        std::cerr << Col("MXVM: Exception: ", mx::Color::RED) << e.what() << "\n";
        if (mxvm::debug_mode) {
            program->print(std::cerr);
            program->memoryDump(std::cerr);
        }
        return EXIT_FAILURE;
    } catch (const std::runtime_error &e) {
        std::cerr << Col("MXVM: Runtime Error: ", mx::Color::RED) << e.what() << "\n";
        if (mxvm::debug_mode) {
            program->print(std::cerr);
            program->memoryDump(std::cerr);
        }
        return EXIT_FAILURE;
    } catch (const std::exception &e) {
        std::cerr << Col("MXVM: Exception: ", mx::Color::RED) << e.what() << "\n";
        if (mxvm::debug_mode) {
            program->print(std::cerr);
            program->memoryDump(std::cerr);
        }
        return EXIT_FAILURE;
    } catch (...) {
        std::cerr << Col("MXVM: ", mx::Color::RED) << "Unknown Exception.\n";
        if (mxvm::debug_mode) {
            program->print(std::cerr);
            program->memoryDump(std::cerr);
        }
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

int action_run_bytecode(const Args &args) {
    std::string error;
    auto program = mxvm::read_bytecode(args.source_file, error, args.module_path);
    if (!program) {
        std::cerr << Col("MXVM: Exception: ", mx::Color::RED) << error << "\n";
        return EXIT_FAILURE;
    }
    if (args.only_test)
        return EXIT_SUCCESS;
    program->setArgs(args.argv);
    program->setMainBase(program.get());
    // The standard module uses this hook to expose command-line arguments.
    for (const auto &[name, runtime] : program->external_functions) {
        (void)name;
        if (runtime.handle == nullptr)
            continue;
        void *symbol = mxvm::dynamic_library::symbol(runtime.handle, "set_program_args");
        if (symbol == nullptr)
            continue;
        std::vector<const char *> c_args;
        c_args.push_back("mxvmc");
        for (const auto &arg : args.argv)
            c_args.push_back(arg.c_str());
        using set_args_t = void (*)(int, const char **);
        reinterpret_cast<set_args_t>(symbol)(static_cast<int>(c_args.size()), c_args.data());
        break;
    }
    try {
        return program->exec();
    } catch (const std::exception &exception) {
        std::cerr << Col("MXVM: Exception: ", mx::Color::RED) << exception.what() << "\n";
        return EXIT_FAILURE;
    }
}

mxvm::Program *signal_program = nullptr;

#ifndef _WIN32
void signal_action(int signum) {
    if (signum == SIGINT) {
        std::cout << "MXVM: Signal SIGINT Received Exiting...\n";
        if (mxvm::debug_mode) {
            std::cout << "MXVM: Debug Mode Dumping Memory.\n";
            if (signal_program != nullptr)
                signal_program->memoryDump(std::cout);
        }
        exit(EXIT_FAILURE);
    }
}
#else
BOOL WINAPI CtrlHandler(DWORD ctrlType) {
    switch (ctrlType) {
    case CTRL_C_EVENT: {
        std::cout << "MXVM: Signal SIGINT Received Exiting...\n";
        if (mxvm::debug_mode) {
            std::cout << "MXVM: Debug Mode Dumping Memory.\n";
            if (signal_program != nullptr)
                signal_program->memoryDump(std::cout);
        }
        exit(EXIT_FAILURE);
    }
        return TRUE;
    case CTRL_CLOSE_EVENT:
        return TRUE;
    default:
        return FALSE;
    }
}
#endif

int action_interpret(bool only_test, std::string_view include_path, std::string_view object_path, const std::vector<std::string> &argv, std::string_view input, std::string_view mod_path) {
    int exitCode = 0;
    std::unique_ptr<mxvm::Program> program(new mxvm::Program());
    program->setArgs(argv);
    program->setMainBase(program.get());
    std::fstream debug_output;
    if (mxvm::debug_mode) {
        debug_output.open("debug_info.txt", std::ios::out);
        if (!debug_output.is_open()) {
            std::cerr << Col("MXVM: Error ", mx::Color::RED) << "could not open debug_info.txt\n";
        }
    }
    signal_program = program.get();
#ifndef _WIN32
    struct sigaction sa;
    sa.sa_handler = signal_action;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, nullptr);
#else
    SetConsoleCtrlHandler(CtrlHandler, TRUE);
#endif

    try {
        std::string input_file(input);
        std::fstream file;
        file.open(input_file, std::ios::in);
        if (!file.is_open()) {
            throw mx::Exception("Error could not open file: " + input_file);
        }
        program->filename = input_file;
        std::ostringstream stream;
        stream << file.rdbuf();
        file.close();
        mxvm::Parser parser(stream.str());
        parser.scan();
        bool uses_std_module = false;
        parser.module_path = std::string(mod_path);
        parser.object_path = std::string(object_path);
        parser.include_path = std::string(include_path);

        class ArgsRaii {
          public:
            ArgsRaii() = default;
            void init(const std::vector<std::string> &argv, void *handle) {
                std::vector<const char *> c_argv;
                c_argv.push_back("mxvmc");
                for (const auto &arg : argv) {
                    c_argv.push_back(arg.c_str());
                }

                void *set_args = mxvm::dynamic_library::symbol(handle, "set_program_args");
                using set_program_args_t = void (*)(int, const char **);
                if (set_args) {
                    auto func = reinterpret_cast<set_program_args_t>(set_args);
                    func(static_cast<int>(c_argv.size()), c_argv.data());
                    set = true;
                    handle_ = handle;
                }
            }
            ~ArgsRaii() {
                if (handle_ == nullptr)
                    return;
                void *free_args = mxvm::dynamic_library::symbol(handle_, "free_program_args");
                using set_program_args_t = void (*)();
                if (free_args) {
                    auto func = reinterpret_cast<set_program_args_t>(free_args);
                    func();
                    set = false;
                }
            }

            bool set = false;
            void *handle_ = nullptr;
        };

        if (parser.generateProgramCode(mxvm::Mode::MODE_INTERPRET, program)) {
            if (program->object) {
                throw mx::Exception("Requires one program object to execute");
            }
            ArgsRaii args_raii;

            if (mxvm::Program::base != nullptr) {
                void *handle = nullptr;
                for (const auto &ext : mxvm::Program::base->external_functions) {
                    if (ext.second.mod_name == "std") {
                        uses_std_module = true;
                        handle = ext.second.handle;
                        break;
                    }
                }
                if (uses_std_module) {
                    args_raii.init(argv, handle);
                }
            }
            program->flatten(program.get());
            if (only_test == false)
                exitCode = program->exec();

            if (mxvm::debug_mode) {
                if (debug_output.is_open()) {
                    program->print(debug_output);
                    program->post(debug_output);
                    program->memoryDump(debug_output);
                }
            }

            if (mxvm::html_mode) {
                std::cout << Col("MXVM: Generated ", mx::Color::BRIGHT_GREEN) << program->name << ".html\n";
                std::ofstream fout(program->name + ".html");
                parser.generateDebugHTML(fout, program);
                fout.close();
            }
        } else {
            std::cerr << Col("MXVM: Error: ", mx::Color::RED) << "Failed to generate intermediate code.\n";
            return EXIT_FAILURE;
        }
    } catch (const mx::Exception &e) {
        std::cerr << Col("MXVM: Exception: ", mx::Color::RED) << e.what() << "\n";
        if (mxvm::debug_mode) {
            if (debug_output.is_open()) {
                program->print(debug_output);
                program->memoryDump(debug_output);
            }
        }
        return EXIT_FAILURE;
    } catch (const std::runtime_error &e) {
        std::cerr << Col("MXVM: Runtime Error: ", mx::Color::RED) << e.what() << "\n";
        if (mxvm::debug_mode) {
            if (debug_output.is_open()) {
                program->print(debug_output);
                program->memoryDump(debug_output);
            }
        }
        return EXIT_FAILURE;
    } catch (const std::exception &e) {
        std::cerr << Col("MXVM: Exception: ", mx::Color::RED) << e.what() << "\n";
        if (mxvm::debug_mode) {
            if (debug_output.is_open()) {
                program->print(debug_output);
                program->memoryDump(debug_output);
            }
        }
        return EXIT_FAILURE;
    } catch (...) {
        std::cerr << Col("MXVM: ", mx::Color::RED) << "Unknown Exception.\n";
        if (mxvm::debug_mode) {
            if (debug_output.is_open()) {
                program->print(debug_output);
                program->memoryDump(debug_output);
            }
        }
        return EXIT_FAILURE;
    }

    if (mxvm::debug_mode) {
        if (debug_output.is_open()) {
            debug_output.close();
            std::cout << Col("MXVM: Generated: ", mx::Color::BRIGHT_GREEN) << "debug information: debug_info.txt\n";
        }
    }
    if (mxvm::debug_mode) {
        std::cout << Col("MXVM: ", mx::Color::RED) << "Program exited with: " << exitCode << "\n";
    }
    return exitCode;
}

void collectAndRegisterAllExterns(std::unique_ptr<mxvm::Program> &program) {
    for (const auto &obj : program->objects) {
        for (auto &lbl : obj->labels) {
            if (lbl.second.second)
                mxvm::Program::base->add_extern(obj->name, lbl.first, false);
        }
        for (auto &v : obj->vars) {
            mxvm::Program::base->add_extern(obj->name, v.first, false);
        }
    }
}

void createMakefile(Args *args) {

    if(args == nullptr) {
        std::cerr << "Error arguments null.\n";
        return;
    }

    std::ofstream file("Makefile");
    if (!file.is_open()) {
        std::cerr << Col("MXVM Error: ", mx::Color::BRIGHT_RED) << " could not open file\n";
        exit(EXIT_FAILURE);
    }
    char *ldflags = getenv("LDFLAGS");
    std::string ld_flags;
    if (ldflags != nullptr)
        ld_flags = ldflags;

    // Derive program name from source file (strip path and .mxvm extension)
    std::string prog_name = args->source_file;
    {
        size_t slash = prog_name.rfind('/');
        if (slash != std::string::npos)
            prog_name = prog_name.substr(slash + 1);
        size_t dot = prog_name.rfind(".mxvm");
        if (dot != std::string::npos)
            prog_name = prog_name.substr(0, dot);
    }

    // Build the mxvmc compile command with all relevant flags
    std::ostringstream compile_cmd;
    compile_cmd << "mxvmc \"" << args->source_file << "\""
                << " --path \"" << args->module_path << "\""
                << " --object-path \"" << args->object_path << "\""
                << " --action compile"
                << " --target " << args->target;
    if (!args->toolchain.empty())
        compile_cmd << " --toolchain " << args->toolchain;
    if (args->vc)
        compile_cmd << " --vc";
    if (!args->opt_level.empty())
        compile_cmd << " --opt-level " << args->opt_level;
    if (!args->include_path.empty())
        compile_cmd << " --include \"" << args->include_path << "\"";

    file << "### Makefile generated by MXVM\n";
    file << "### Source: " << args->source_file << "\n";
    file << "### Target: " << args->target << "\n";
    if (!args->toolchain.empty())
        file << "### Toolchain: " << args->toolchain << "\n";
    file << "\n";
    file << "PROGRAM = " << prog_name << "\n";
    file << "LDFLAGS = " << ld_flags << "\n";
    file << "\n";
    file << ".PHONY: all run clean\n\n";
    file << "all:\n";
    file << "\tLDFLAGS=\"$(LDFLAGS)\" " << compile_cmd.str() << "\n\n";
    file << "run:\n";
    file << "\tmxvmc \"" << args->source_file << "\""
         << " --path \"" << args->module_path << "\""
         << " --object-path \"" << args->object_path << "\""
         << " --target " << args->target;
    if (!args->toolchain.empty())
        file << " --toolchain " << args->toolchain;
    if (args->vc)
        file << " --vc";
    file << "\n\n";
    file << "clean:\n";
    file << "\trm -f $(PROGRAM) $(PROGRAM).exe *.o *.s\n";
    file.close();
    std::cout << Col("MXVM: ", mx::Color::BRIGHT_GREEN) << "Created Makefile for " << prog_name << "\n";
}
