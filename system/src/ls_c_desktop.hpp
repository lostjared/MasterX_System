/**
 * @file ls_c_desktop.hpp
 * @brief Coordinates script workers and their desktop dimensions.
 */
#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace mx {

class Dimension;
class DimensionContainer;
class Interpreter;
struct mxApp;
using TerminalScriptReport = std::function<void(std::string)>;

/** @brief Connects the ls-c interpreter to desktop windows and resources. */
class LsCDesktop {
public:
  /** @brief Represents the run component. */
  struct Run {
    /** @brief Reports whether cel. */
    void cancel();
    /** @brief Waits for pending work or input to complete. */
    void wait(int milliseconds);

    std::atomic<bool> interrupted{false};
    std::atomic<bool> finished{false};

  private:
    friend class LsCDesktop;
    std::string configSection;
    std::filesystem::path program;
    int previousDimension = 0;
    std::vector<int> dimensions;
    std::function<void()> interruptTerminal;
    std::function<void()> cancelMessage;
    std::thread worker;
    std::string error;
    std::mutex waitMutex;
    std::condition_variable waitCondition;
  };
  using CurrentRun = std::function<std::shared_ptr<Run>()>;

  /** @brief Releases resources held by the ls cdesktop object. */
  ~LsCDesktop();
  /** @brief Shuts down the object and releases its resources. */
  void shutdown();
  /** @brief Joins worker for this component. */
  void joinWorker(std::thread &worker, const std::atomic<bool> &finished);
#ifndef _WIN32
  /** @brief Runs graphics call. */
  void runGraphicsCall(std::function<void()> call);
#endif
  /** @brief Starts an interpreter run associated with a terminal session. */
  std::shared_ptr<Run> beginTerminalRun(std::function<void()> interrupt);
  /**
   * @brief Searches live runs newest first by lexically normalized program path.
   * @return True if a dimension was activated or a matching run has no dimensions
   * yet. In either case the caller should skip launching a duplicate.
   */
  bool restore(const std::filesystem::path &program, Dimension &desktop);
  /**
   * @brief Starts an ls-C script or runs MXVM bytecode on a worker thread.
   * @param program Script or bytecode path used to identify the run.
   * @param directory Working directory. For bytecode it must contain the .mx
   * file because mxvmc receives only its filename.
   * @param configSection Launcher section supplying workspace settings.
   */
  void launch(const std::filesystem::path &program, const std::filesystem::path &directory,
              const std::string &configSection = {});
  /** @brief Stops the script running in the terminal workspace. */
  bool interruptTerminalDimension(int dimension);
  /** @brief Closes running dimension. */
  bool closeRunningDimension(DimensionContainer &dimension, int index);
  /** @brief Binds this object to its graphics or callback target. */
  void bind(Interpreter &interpreter, const std::filesystem::path &workingDirectory,
            CurrentRun currentRun);
  /** @brief Processes pending data and updates this object. */
  void process(mxApp &app, Dimension &desktop);

  /** @brief Runs file. */
  int runFile(const std::vector<std::string> &arguments,
                     const std::filesystem::path &directory,
                     const std::function<void(Interpreter &)> &configure,
                     const std::vector<std::pair<std::string, std::string>> *inheritedModules = nullptr,
                     CurrentRun currentRun = {});
  /** @brief Represents the syntax diagnostic component. */
  struct SyntaxDiagnostic {
    std::string message;
    size_t line;
    size_t column;
  };
  /** @brief Checks syntax. */
  static std::optional<SyntaxDiagnostic> checkSyntax(std::string source);

private:
  friend class Terminal;
  using Command = std::packaged_task<int(mxApp &, Dimension &)>;
  /** @brief Represents the pending command component. */
  struct PendingCommand {
    Command action;
    std::shared_ptr<Run> run;
  };
  /** @brief Commits the current input or selection. */
  int submit(Command command, const std::shared_ptr<Run> &run);
  /** @brief Opens message. */
  static std::future<int> openMessage(mxApp &app, Dimension &desktop, const std::shared_ptr<Run> &run,
                                      const std::string &title, const std::string &message, bool confirm);
  /** @brief Waits for for message for this component. */
  static int waitForMessage(std::future<int> &answer, const std::shared_ptr<Run> &run);
  /** @brief Posts an event for later processing. */
  void post(Command command, const std::shared_ptr<Run> &run);
  /** @brief Creates script window. */
  int createScriptWindow(mxApp &app, Dimension &desktop, int id,
                         const std::string &title, int x, int y, int width, int height,
                         bool visible = true);

  /** @brief Loads standard io. */
  static void loadStandardIO(Interpreter &interpreter);
  /** @brief Finds run. */
  Run *findRun(int dimension);
  std::vector<std::shared_ptr<Run>> runs;
  std::mutex mutex;
  std::deque<PendingCommand> commands;
#ifndef _WIN32
  /** @brief Processes graphics calls. */
  void processGraphicsCalls();
  std::mutex graphicsMutex;
  std::deque<std::packaged_task<void()>> graphicsCalls;
#endif
  int nextWindowId = 1;
};

} // namespace mx
