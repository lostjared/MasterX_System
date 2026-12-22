/**
 * @file cmd_shell.h
 * @brief Declares cmd shell functionality for the MasterX project.
 */
#ifndef CMD_SHELL_H
#define CMD_SHELL_H

#include <string>
#include <functional>

/** @brief Parses and executes a command in the embedded shell. */
std::string executeCmd(const std::string& command);
/** @brief Registers commands and initializes the embedded shell. */
void initCmdShell();


/** @brief Sets cmd update callback. */
void setCmdUpdateCallback(std::function<void(const std::string&)> callback);
/** @brief Sets cmd input callback. */
void setCmdInputCallback(std::function<std::string()> callback);
/** @brief Sets cmd flush callback. */
void setCmdFlushCallback(std::function<void(const std::string&)> callback);

/** @brief Represents the multi line state component. */
struct MultiLineState {
    bool needsMoreInput;
    int blockDepth;
    bool lineContinuation;
};

/** @brief Checks multi line state. */
MultiLineState checkMultiLineState(const std::string& input);

#endif
