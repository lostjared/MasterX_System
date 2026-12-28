#include"ast.hpp"
#include"parser.hpp"
#include"scanner.hpp"
#include"types.hpp"
#include"string_buffer.hpp"
#include"html.hpp"
#include"command.hpp"
#include<algorithm>
#include<iostream>
#include<string>
#include<fstream>
#include<optional>
#include<vector>
#include<memory>
#include<functional>
#include<unordered_map>
#include<sstream>
#include <iomanip>
#ifdef MXCMD_READLINE
#include<readline/readline.h>
#include<readline/history.h>
#endif
#include"version_info.hpp"
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <signal.h>
#include <unistd.h>
#endif
#ifdef _WIN32
#include<windows.h>
#endif
#include<cstdlib>
#include"cmd_argz.hpp"

static std::optional<std::string> readCommandLine(const std::string &prompt) {
#ifdef MXCMD_READLINE
    std::unique_ptr<char, decltype(&std::free)> line(readline(prompt.c_str()), &std::free);
    if (line)
        return std::string(line.get());
#else
    std::cout << prompt << std::flush;
    std::string line;
    if (std::getline(std::cin, line))
        return line;
#endif
    return std::nullopt;
}

struct Args {
    bool debug_output = false;
    bool debug_syntax_highlight = false;
    bool command_proc = false;
    bool stdin_input = false;
    bool debug_tokens = false;
    bool check = false;
    std::string command_text;
    std::string filename;
    std::vector<std::string> arguments;
};

Args proc_custom_args(int &argc, char **argv) {
	Args args;
    // After the script or -c text, switches belong to the script.
    int optionEnd = 1;
    for (; optionEnd < argc; ++optionEnd) {
        const std::string_view word(argv[optionEnd]);
        if (word == "-c" || word == "--command") {
            optionEnd = std::min(argc, optionEnd + 2);
            break;
        }
        if (!word.starts_with('-') || word == "--")
            break;
    }
    Argz<std::string> parser(optionEnd, argv);
    parser.addOptionSingle('h', "Display help message")
        .addOptionDouble('H', "help", "Display help message")
        .addOptionSingle('v', "Display version")
        .addOptionDouble('V', "version", "Display version")     
        .addOptionSingle('n', "Check syntax without executing")
        .addOptionDouble('N', "check", "Check syntax without executing")
        .addOptionSingle('i', "stdin input")
        .addOptionDouble('I', "stdin", "stdin input")
        .addOptionSingle('d', "debug output")
        .addOptionDouble('D', "debug", "debug output")  
        .addOptionSingle('s', "debug syntax highlight")
        .addOptionDouble('S', "syntax", "debug syntax highlight")
        .addOptionSingle('t', "debug tokens")
        .addOptionDouble('T', "tokens", "debug tokens")
        .addOptionSingleValue('c', "command")
        .addOptionDoubleValue('C', "command", "command")
        ;
    Argument<std::string> arg;
    int value = 0;
    try {
        while((value = parser.proc(arg)) != -1) {
            switch(value) {
                case 'h':
                case 'H':
                case 'v':
                case 'V':
                    std::cout << "MXCMD " << version_string << "\n(C) 1999-2026 LostSideDead Software\n\n";
                    parser.help(std::cout);
                    exit(EXIT_SUCCESS);
                    break;
                case 'n':
                case 'N':
                    args.check = true;
                    break;
                case 'i':
                case 'I':
                    args.stdin_input = true;
                    break;
                case 'd':
                case 'D':
                    args.debug_output = true;
                    break;
                case 's':
                case 'S':
                    args.debug_syntax_highlight = true;
                    break;
                case 'c':
                case 'C':
                    args.command_proc = true;
                    args.command_text = arg.arg_value;
                    break;
                case 't':
                case 'T':
                    args.debug_tokens = true;
                    break;
                case '-':
                default:
                    args.arguments.push_back(arg.arg_value);
                    break;

                }
        }
    } catch (const ArgException<std::string>& e) {
        std::cerr << "mxcmd: Argument Exception" << e.text() << std::endl;
		return args;
    }
    if (optionEnd < argc && std::string_view(argv[optionEnd]) == "--")
        ++optionEnd;
    for (int i = optionEnd; i < argc; ++i)
        args.arguments.emplace_back(argv[i]);
    cmd::argv.clear();
    for(size_t i = args.command_proc || args.stdin_input ? 0 : 1; i < args.arguments.size(); ++i) {
        cmd::argv.push_back(args.arguments.at(i));
    }
    return args;
}

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
void sigint_handler(int sig) {
    if (program_running) {
        program_running = 0;
    } else {
        constexpr char message[] = "\nMXCMD: Interrupt signal received. Exiting...\n";
        const auto written = write(STDERR_FILENO, message, sizeof(message) - 1);
        (void)written;
        _exit(130);
    }
}
#endif

void dumpTokens(scan::Scanner &scan, std::ostream& out = std::cout) {
    out << "Idx | Type           | Value\n";
    out << "----+----------------+--------------------------\n";
    for (size_t i = 0; i < scan.size(); ++i) {
        std::ostringstream data;
        types::print_type_TokenType(data,scan[i].getTokenType());
        out << std::setw(3) << i << " | "
            << std::setw(14) << data.str() << " | "
            << scan[i].getTokenValue() << "\n";
    }
}

static void execute_cli(cmd::AstExecutor &executor, const std::shared_ptr<cmd::Node> &ast) {
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    struct RunningCommand {
        RunningCommand() { program_running = 1; }
        ~RunningCommand() { program_running = 0; }
    } running;
#endif
    // Stream once to stdout and let the CLI report any command failure.
    executor.setReturnSignal(false);
    executor.executeDirectly(ast, std::cin, std::cout);
}

void execute_command(const std::string &text, bool check) {
    fflush(stdout);
    try {
        cmd::AstExecutor &executor = cmd::AstExecutor::getExecutor();
        scan::TString string_buffer(text);
        scan::Scanner scanner(string_buffer);
        cmd::Parser parser(scanner);
        auto ast = parser.parse();
        if (check) return;
        execute_cli(executor, ast);
        fflush(stdout);
        exit(executor.getLastExitStatus());
    } catch (const scan::ScanExcept &e) {
        std::cerr << "Scan error: " << e.why() << std::endl;
        exit(EXIT_FAILURE);
    } catch (const cmd::AstFailure &e) {
        std::cerr << e.what() << std::endl;
        exit(e.status());
    } catch (const std::exception &e) {
        std::cerr << "Exception: " << e.what() << std::endl;
        exit(EXIT_FAILURE);
    } catch (const state::StateException &e) {
        std::cerr << "State error: " << e.what() << std::endl;;
        exit(EXIT_FAILURE);
    } catch(const cmd::Exit_Exception  &e) {
        std::cout << "\nExit: " << e.getCode() << std::endl;
        exit(e.getCode());
    }
    catch (...) {
        std::cerr << "Unknown error occurred." << std::endl;
        exit(EXIT_FAILURE);
    }
}

int main(int argc, char **argv) {
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    struct sigaction sa;
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, nullptr);
#endif
    cmd::app_name = argv[0];
    Args args = proc_custom_args(argc, argv);
#ifdef _WIN32
cmd::AstExecutor::getExecutor().getRegistry().registerTypedCommand("exec", 
    [](const std::vector<cmd::Argument>& args, std::istream& input, std::ostream &output) {
        std::ostringstream all_args;
        for(auto &arg : args) {
            try {
                all_args << getVar(arg) << " ";
            } catch(const std::runtime_error &) {
                all_args << arg.value << " ";
            }
        }
        std::string command_str = all_args.str();
        const auto opt = cmd::environmentValue("MSYS2_BASH_PATH");
        
        SECURITY_ATTRIBUTES sa;
        sa.nLength = sizeof(SECURITY_ATTRIBUTES);
        sa.bInheritHandle = TRUE;
        sa.lpSecurityDescriptor = NULL;
        
        HANDLE hStdOutRead, hStdOutWrite;
        if (!CreatePipe(&hStdOutRead, &hStdOutWrite, &sa, 0)) {
            output << "exec: failed to create output pipe" << std::endl;
            return 1;
        }
        SetHandleInformation(hStdOutRead, HANDLE_FLAG_INHERIT, 0); 
        
        HANDLE hStdInRead, hStdInWrite;
        if (!CreatePipe(&hStdInRead, &hStdInWrite, &sa, 0)) {
            CloseHandle(hStdOutRead);
            CloseHandle(hStdOutWrite);
            output << "exec: failed to create input pipe" << std::endl;
            return 1;
        }
        SetHandleInformation(hStdInWrite, HANDLE_FLAG_INHERIT, 0); 
        
        STARTUPINFO si;
        ZeroMemory(&si, sizeof(STARTUPINFO));
        si.cb = sizeof(STARTUPINFO);
        si.hStdInput = hStdInRead;
        si.hStdOutput = hStdOutWrite;
        si.hStdError = hStdOutWrite;
        si.dwFlags |= STARTF_USESTDHANDLES;
        
        PROCESS_INFORMATION pi;
        ZeroMemory(&pi, sizeof(PROCESS_INFORMATION));
        
        std::vector<std::string> envVars;
        
        
        LPCH env = GetEnvironmentStrings();
        if (env) {
            LPCH current = env;
            while (*current) {
                std::string envVar(current);
                
        
                if (!envVar.starts_with("PYTHONUNBUFFERED=") &&
                    !envVar.starts_with("TERM=") &&
                    !envVar.starts_with("COLUMNS=") &&
                    !envVar.starts_with("LINES=") &&
                    !envVar.starts_with("_STDBUF_O=") &&
                    !envVar.starts_with("_STDBUF_E=") &&
                    !envVar.starts_with("MSYS=") &&
                    !envVar.starts_with("CYGWIN=")) {
                    envVars.push_back(envVar);
                }
                current += envVar.length() + 1;
            }
            FreeEnvironmentStrings(env);
        }
        
        
        envVars.push_back("PYTHONUNBUFFERED=1");
        envVars.push_back("TERM=dumb");           // Force dumb terminal
        envVars.push_back("COLUMNS=80");          // Set terminal width
        envVars.push_back("LINES=24");            // Set terminal height
        envVars.push_back("_STDBUF_O=L");         // Force line buffering for stdout
        envVars.push_back("_STDBUF_E=L");         // Force line buffering for stderr
        envVars.push_back("MSYS=enable_pcon");    // Enable pseudo console in MSYS2
        envVars.push_back("CYGWIN=disable_pcon"); // Disable pseudo console buffering in Cygwin
        
        
        std::string envBlock;
        for (const auto& var : envVars) {
            envBlock += var + '\0';
        }
        envBlock += '\0';
        
        
        std::string cmdLine;
        std::string bashPath;

        
        if(cmd::cmd_type.find("wsl.exe") != std::string::npos) {
            cmdLine = "wsl.exe -e bash -c \"" + command_str + "\"";
        } else {
            if (!opt.empty() && std::filesystem::exists(opt)) {
                bashPath = opt;
            } else if (std::filesystem::exists("C:\\msys64\\usr\\bin\\bash.exe")) {
                bashPath = "C:\\msys64\\usr\\bin\\bash.exe";
            } else if (std::filesystem::exists("C:\\msys64\\mingw64\\bin\\bash.exe")) {
                bashPath = "C:\\msys64\\mingw64\\bin\\bash.exe";
            } else if (std::filesystem::exists("C:\\Program Files\\Git\\bin\\bash.exe")) {
                bashPath = "C:\\Program Files\\Git\\bin\\bash.exe";
            }
            
            if (!bashPath.empty() && std::filesystem::exists(bashPath)) {
                cmdLine = "\"" + bashPath + "\" -c \"PATH=/usr/bin:$PATH; " + command_str + "\"";
            } else {
                CloseHandle(hStdOutRead);
                CloseHandle(hStdOutWrite);
                CloseHandle(hStdInRead);
                CloseHandle(hStdInWrite);
                output << "exec: bash not found" << std::endl;
                return 1;
            }
        }
        
        if (!CreateProcess(NULL, cmdLine.data(), NULL, NULL, TRUE,
                        CREATE_NO_WINDOW, 
                        const_cast<LPSTR>(envBlock.c_str()), // Use custom environment
                        NULL, &si, &pi)) {
            CloseHandle(hStdOutRead);
            CloseHandle(hStdOutWrite);
            CloseHandle(hStdInRead);
            CloseHandle(hStdInWrite);
            output << "exec: failed to create process" << std::endl;
            return 1;
        }
        
        CloseHandle(hStdOutWrite);
        CloseHandle(hStdInRead);
        CloseHandle(hStdInWrite);
        
        
        DWORD bytesRead;
        char buffer[64]; 
        DWORD bytesAvailable;
        
        while (true) {
            DWORD exitCode;
            if (GetExitCodeProcess(pi.hProcess, &exitCode) && exitCode != STILL_ACTIVE) {
                while (PeekNamedPipe(hStdOutRead, NULL, 0, NULL, &bytesAvailable, NULL) && bytesAvailable > 0) {
                    DWORD toRead = std::min(bytesAvailable, static_cast<DWORD>(sizeof(buffer) - 1));
                    if (ReadFile(hStdOutRead, buffer, toRead, &bytesRead, NULL) && bytesRead > 0) {
                        output.write(buffer, bytesRead).flush();
                    }
                }
                break;
            }
            
            if (PeekNamedPipe(hStdOutRead, NULL, 0, NULL, &bytesAvailable, NULL) && bytesAvailable > 0) {
                DWORD toRead = std::min(bytesAvailable, static_cast<DWORD>(sizeof(buffer) - 1));
                if (ReadFile(hStdOutRead, buffer, toRead, &bytesRead, NULL) && bytesRead > 0) {
                    output.write(buffer, bytesRead).flush();
                }
            } else {
                Sleep(1); 
            }
        }
        
        DWORD finalExitCode = 0;
        GetExitCodeProcess(pi.hProcess, &finalExitCode);
        CloseHandle(hStdOutRead);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        fflush(stdout);
        
        return static_cast<int>(finalExitCode);
    });
#endif
    if(args.command_proc) {
        if(args.command_text.empty()) {
            std::cerr << "mx: No command provided.\n";
            exit(EXIT_FAILURE);
        }
        execute_command(args.command_text, args.check);
        exit(EXIT_SUCCESS);
    }
    std::cout << "MXCMD " << version_string << "\n(C) 1999-2026 LostSideDead Software\n\n";

    if(argc == 1) {
        std::cout << "Type help for commands and script examples. Type exit to leave.\n\n";
        bool active = true;
        bool debug_cmd = false;
        try {
            cmd::AstExecutor &executor = cmd::AstExecutor::getExecutor();
#ifdef MXCMD_READLINE
            using_history();
            read_history(".cmd_history");
#endif
            std::ostringstream input_stream;
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
            signal(SIGINT, sigint_handler);
#endif
            while(active) {
                try {
                    std::string prompt = executor.getPath() + " $> ";
                    auto line = readCommandLine(prompt);
                    if (!line) {
                        std::cout << std::endl;
                        break;
                    }

                    if (!line->empty()) {
                        if (line->front() == '{') {
                            input_stream.str("");
                            while (true) {
                                auto next = readCommandLine("... ");
                                if (!next) {
                                    std::cerr << "Unexpected end of input, expected '}'\n";
                                    active = false;
                                    break;
                                }
                                const std::string &iline = *next;
                                auto pos = iline.find('}');
                                if (pos != std::string::npos) {
                                    input_stream << iline.substr(0, pos) << "\n";
                                    break;
                                }
#ifdef MXCMD_READLINE
                                add_history(next->c_str());
#endif
                                input_stream << iline << "\n";
                            }
                            if (!active)
                                break;
                            scan::TString string_buffer(input_stream.str());
                            scan::Scanner scanner(string_buffer);
                            cmd::Parser parser(scanner);
                            auto ast = parser.parse();
                            execute_cli(executor, ast);
                            if(debug_cmd) {
                                ast->print(std::cout);
                            }
                            continue;
                        }
#ifdef MXCMD_READLINE
                        add_history(line->c_str());
#endif
                        const std::string &command_data = *line;

                        if(command_data == "wsl_on") {

#ifdef _WIN32
                            if(!std::filesystem::exists("C:\\Windows\\System32\\wsl.exe")) {
                                std::cerr << "WSL executable not found. Please ensure WSL is installed." << std::endl;
                                continue;
                            } else {
                                std::cout << "WSL mode enabled. Use 'wsl_off' to disable." << std::endl;
                                cmd::cmd_type = "wsl.exe";
                                continue;
                            }
#else
                            std::cerr << "WSL mode is not available on this platform." << std::endl;
                            continue;
#endif

                        } else if(command_data == "wsl_off") {
#ifdef _WIN32
                            cmd::cmd_type = "cmd.exe /c ";
                            std::cout << "WSL mode disabled. Using default command shell." << std::endl;
                            continue;
#else
                            std::cerr << "WSL mode is not available on this platform." << std::endl;    
                            continue;
#endif

                        } else if(command_data == "clear" || command_data == "cls") {
                            std::cout << "\033[2J\033[1;1H"; 
                            continue;
                        } else if(command_data == "exit" || command_data == "quit" || command_data == "q") {
                            active = false;
                            continue;
                        } else if(command_data == "@debug_on") {
                            debug_cmd = true;
                            std::cout << "Debugging commands on." << std::endl;
                            continue;
                        } else if(command_data == "@debug_off") {
                            debug_cmd = false;
                            std::cout << "Debugging commands off." << std::endl;
                            continue;
                        }
                    
                        scan::TString string_buffer(command_data);
                        scan::Scanner scanner(string_buffer);
                        cmd::Parser parser(scanner);
                        auto ast = parser.parse();
                        execute_cli(executor, ast);

                        if(debug_cmd) {
                            ast->print(std::cout);
                        }
                    }
                } catch (const scan::ScanExcept &e) {
                    std::cerr << "Scan error: " << e.why() << std::endl;
                } catch (const std::exception &e) {
                    std::cerr << "Exception: " << e.what() << std::endl;
                } catch (const state::StateException &e) {
                    std::cerr << "State error: " << e.what() << std::endl;;
                } catch(const cmd::Exit_Exception  &e) {
                    std::cout << "\nExit: " << e.getCode() << std::endl;
                }
                 catch (...) {
                    std::cerr << "Unknown error occurred." << std::endl;
                }
            }
#ifdef MXCMD_READLINE
            write_history(".cmd_history");
#endif
        } catch (const scan::ScanExcept &e) {
            std::cerr << "Scan error: " << e.why() << std::endl;
        } catch (const std::exception &e) {
            std::cerr << "Exception: " << e.what() << std::endl;
        } catch (...) {
            std::cerr << "Unknown error occurred." << std::endl;
        }

    } else if(argc >= 2  && args.stdin_input == false) {

        cmd::AstExecutor &executor = cmd::AstExecutor::getExecutor();
        bool debug_cmd = false;
        bool debug_html = false;
        bool debug_tokens = false;
            std::ostringstream stream;
            std::fstream file;
            if(args.debug_output) {
                debug_cmd = true;
            }
            if(args.debug_syntax_highlight) {
                debug_html = true;
            }
            if(args.debug_tokens) {
                debug_tokens = true;
            }
            if(args.arguments.size() == 0) {
                std::cerr << "mx: No script file name provided.\n";
                return EXIT_FAILURE;
            }
            const std::string &app_name = args.arguments[0];
            cmd::app_name = app_name;
            file.open(app_name, std::ios::in);
            if(!file.is_open()) {
                std::cerr << "Error loading file: " << app_name << "\n";;
                return EXIT_FAILURE;
            }
            stream << file.rdbuf();
            std::string fileContent = stream.str();
            
            if(!fileContent.empty()) {
                fileContent.erase(
                    std::remove(fileContent.begin(), fileContent.end(), '\r'),
                        fileContent.end()
                );
            }

            if (fileContent.size() >= 2 && fileContent[0] == '#' && fileContent[1] == '!') {
                size_t newlinePos = fileContent.find('\n');
                if (newlinePos != std::string::npos) {
                    fileContent.erase(0, newlinePos);
                }
            }

            std::atomic<bool> exec_interrupt = false;
            executor.setInterrupt(&exec_interrupt);
            try {
                scan::TString string_buffer(fileContent); 
                scan::Scanner scanner(string_buffer);
                cmd::Parser parser(scanner);
                auto ast = parser.parse();

                if(debug_tokens) {
                    std::ofstream out_file("debug.tokens.txt");
                    std::cout << "Debug Tokens Information written to: debug.tokens.txt\n\n";
                    dumpTokens(scanner, out_file);
                }

                if (args.check) return EXIT_SUCCESS;
                executor.setPath(std::filesystem::absolute(app_name).parent_path().string());
                execute_cli(executor, ast);

                std::cout.flush();
                std::cout << std::flush;
                if(debug_cmd)  {
                    std::ofstream html_file("debug.html");
                    html::gen_html(html_file, ast);
                    std::cout << "Debug Information written to: debug.html\n\n";
                }
                if(debug_html) {
                    std::ofstream html_file("debug.syntax.html");
                    html::gen_html_color(html_file, ast);
                    std::cout << "Debug Syntax Information written to: debug.syntax.html\n\n";
                }
                
                return executor.getLastExitStatus();
            } catch(const scan::ScanExcept &e) {
                std::cerr << "Scan Error: " << e.why() << std::endl;
                return EXIT_FAILURE;
            } catch (const cmd::AstFailure &e) {
                std::cerr << e.what() << std::endl;
                return e.status();
            } catch(const std::exception &e) {
                std::cerr << "Exception: " << e.what() << std::endl;
                return EXIT_FAILURE;
            } catch(const state::StateException &e) {
                std::cerr << "State Exception: " << e.what() << std::endl;
                return EXIT_FAILURE;
            } catch(const cmd::Exit_Exception &e) {
                std::cout << "\nExit: " << e.getCode() << std::endl;
                return e.getCode();
            }
            catch(...) {
                std::cerr << "Fatal Error has occoured.\n";
                return EXIT_FAILURE;
            }
        } else if(args.stdin_input) {
            try {
            cmd::AstExecutor &executor = cmd::AstExecutor::getExecutor();
            std::ostringstream stream;
            stream << std::cin.rdbuf();
            scan::TString string_buffer(stream.str());
            scan::Scanner scanner(string_buffer);
            cmd::Parser parser(scanner);
            auto ast = parser.parse();
            if (args.check) return EXIT_SUCCESS;
            execute_cli(executor, ast);
            return executor.getLastExitStatus();
        } catch(const scan::ScanExcept &e) {
            std::cerr << "Scan Error: " << e.why() << std::endl;
            return EXIT_FAILURE;
        } catch (const cmd::AstFailure &e) {
            std::cerr << e.what() << std::endl;
            return e.status();
        } catch(const std::exception &e) {
            std::cerr << "Exception: " << e.what() << std::endl;
            return EXIT_FAILURE;
        } catch(state::StateException &e) {
            std::cerr << "State Exception: " << e.what() << std::endl;
            return EXIT_FAILURE;
        } catch(cmd::Exit_Exception &e) {
            std::cout << "\nExit: " << e.getCode() << std::endl;
            return e.getCode();
        }
        catch(...) {
            std::cerr << "Unknown Error has Occoured..\n";
            return EXIT_FAILURE;
        }
    }
    return EXIT_SUCCESS;
}
