#include"command_reg.hpp"
#include"ast.hpp"
#include<algorithm>
#include<vector>

namespace cmd {
    static void validateArguments(const std::vector<Argument>& args, std::ostream& output) {
        for (const auto& arg : args) {
            if (arg.type == ARG_STRING_LITERAL || arg.type == ARG_COMMAND_SUBST) {
                continue;
            }
            if (arg.value.find('(') != std::string::npos || 
                arg.value.find(')') != std::string::npos) {
                throw std::runtime_error("Invalid syntax: '" + arg.value + "' - parentheses not allowed in arguments. Use quotes for literals or $() for command substitution.");
            }
        }
    }

    void CommandRegistry::registerCommand(const std::string& name,
                                        CommandFunction func)    {
        commands[name] = func;
    }

    void CommandRegistry::registerTypedCommand(const std::string& name,
                                            TypedCommandFunction func) {
        typedCommands[name] = func;
    }

    void CommandRegistry::registerUserDefinedCommand(
        const std::string& name,
        const UserDefinedCommandInfo& info) {
        userDefinedCommands[name] = info;
    }

    bool CommandRegistry::isUserDefinedCommand(const std::string& name) const {
        return userDefinedCommands.find(name) != userDefinedCommands.end();
    }

    bool CommandRegistry::commandExists(const std::string& name) const {
        return (commands.find(name) != commands.end()) ||
               (typedCommands.find(name) != typedCommands.end()) ||
               (userDefinedCommands.find(name) != userDefinedCommands.end()) ||
               (externCommands.find(name) != externCommands.end());
    }

    int CommandRegistry::executeCommand(const std::string& name,
                                        const std::vector<Argument>& original,
                                        std::istream& input,
                                        std::ostream& output) {
        std::vector<Argument> expanded;
        // exec passes shell source to the host. Let that shell expand its own
        // patterns so matched filenames never become executable shell text.
        const auto &args = expandArguments(original, expanded, name != "exec");
        validateArguments(args, output);
        auto it_typed = typedCommands.find(name);
        if (it_typed != typedCommands.end()) {
            try {
                return it_typed->second(args, input, output);
            } catch (const std::regex_error &e) {
                output << name << ": invalid regex: " << e.what() << '\n';
                return 1;
            }
        }

        auto it_str = commands.find(name);
        if (it_str != commands.end()) {
            std::vector<std::string> argValues;
            argValues.reserve(args.size());
            for (auto const & arg : args) {
                argValues.push_back(arg.value);
            }
            return it_str->second(argValues, input, output);
        }

        auto it_ud = userDefinedCommands.find(name);
        if (it_ud != userDefinedCommands.end()) {
            return executeUserDefinedCommand(name, it_ud->second,
                                            args, input, output);
        }

        auto it_ext = externCommands.find(name);
        if (it_ext != externCommands.end()) {
            return executeExternCommand(name, args, input, output);
        }
        
        output << "Command not found: " << name << "\n";
        return 127;
    }

    void CommandRegistry::registerExternCommand(const std::string& name, const ExternCommandInfo& info) {
        auto it = commands.find(name);
        if (it != commands.end()) {
            throw std::runtime_error("Command " + name + " already registered");
        }
        externCommands[name] = info;
    }
        
    int CommandRegistry::executeExternCommand(const std::string& name, const std::vector<Argument>& args, 
                                std::istream& input, std::ostream& output) {
        auto it = externCommands.find(name);
        if (it != externCommands.end()) {
            const auto& info = it->second;
            if (info.func) {
                return info.func(args, input, output);
            } 
            else {
                output << "Function: " << info.functionName << " not found in library: " << info.libraryPath << "\n";
                return 1;
            }
        }
            return 0;
    }
    
    int CommandRegistry::executeUserDefinedCommand(
        const std::string& name,
        const UserDefinedCommandInfo& info,
        const std::vector<Argument>& args,
        std::istream& input,
        std::ostream& output) {
        
        auto &executor = AstExecutor::getExecutor();
        auto &state = *state::getGameState();
        // Evaluate all arguments in the caller before shadowing any names.
        std::vector<std::string> values;
        for (size_t i = 0; i < info.parameters.size(); ++i)
            values.push_back(i < args.size() ? getVar(args[i]) : "");

        state.enterFunction();
        struct Scope {
            state::GameState &variables;
            AstExecutor &executor;
            bool returning;
            ~Scope() {
                variables.leaveFunction();
                executor.setReturnSignal(returning);
            }
        } scope{state, executor, executor.getReturnSignal()};
        for (size_t i = 0; i < values.size(); ++i) {
            state.declareLocal(info.parameters[i]);
            state.setVariable(info.parameters[i], values[i]);
        }
        executor.setReturnSignal(false);
        executor.executeDirectly(info.body, input, output);
        return executor.getLastExitStatus();
    }

    std::shared_ptr<Library> &CommandRegistry::getLibrary(const std::string& name){
        auto it = libraries.find(name);
        if (it != libraries.end()) {
            return it->second;
        }
        throw std::runtime_error("Library not found: " + name);
    }
    std::shared_ptr<Library> &CommandRegistry::setLibrary(const std::string& name) {
        auto it = libraries.find(name);
        if (it != libraries.end()) {
            return it->second;
        }
        libraries[name] = std::make_shared<cmd::Library>(name);
        return libraries[name];
    }

    std::vector<std::string> CommandRegistry::commandNames() const {
        std::vector<std::string> names;
        const auto collect = [&](const auto &entries) {
            for (const auto &entry : entries)
                names.push_back(entry.first);
        };
        collect(commands);
        collect(typedCommands);
        collect(userDefinedCommands);
        collect(externCommands);
        std::sort(names.begin(), names.end());
        names.erase(std::unique(names.begin(), names.end()), names.end());
        return names;
    }

    void CommandRegistry::printInfo(std::ostream &out) {
        auto listSorted = [](std::ostream  &o, auto &l) -> void {
            std::vector<std::string> lst;
            for(auto &f: l) {
                lst.push_back(f.first);
            }
            std::sort(lst.begin(), lst.end());
            for(auto &i : lst) {
                o << "\t" << i << "\n";
            }
        };
        out << "Commands {\n";
        listSorted(out, this->commands);
        out << "}\n";
        out << "Typed Commands {\n";
        listSorted(out, this->typedCommands);
        out << "}\n";
        out << "User Defined Commands {\n";
        listSorted(out, this->userDefinedCommands);
        out << "}\n";
        out << "Commands from Libraries {\n";
        listSorted(out, this->externCommands);
        out << "}\n";
    }

    bool CommandRegistry::empty() const {
        return commands.empty() && typedCommands.empty() && userDefinedCommands.empty();
    }

}