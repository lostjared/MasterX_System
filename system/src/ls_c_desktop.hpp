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

class LsCDesktop {
public:
  struct Run {
    void cancel();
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

  ~LsCDesktop();
  void shutdown();
  void joinWorker(std::thread &worker, const std::atomic<bool> &finished);
#ifndef _WIN32
  void runGraphicsCall(std::function<void()> call);
#endif
  std::shared_ptr<Run> beginTerminalRun(std::function<void()> interrupt);
  bool restore(const std::filesystem::path &program, Dimension &desktop);
  void launch(const std::filesystem::path &program, const std::filesystem::path &directory,
              const std::string &configSection = {});
  bool interruptTerminalDimension(int dimension);
  bool closeRunningDimension(DimensionContainer &dimension, int index);
  void bind(Interpreter &interpreter, const std::filesystem::path &workingDirectory,
            CurrentRun currentRun);
  void process(mxApp &app, Dimension &desktop);

  int runFile(const std::vector<std::string> &arguments,
                     const std::filesystem::path &directory,
                     const std::function<void(Interpreter &)> &configure,
                     const std::vector<std::pair<std::string, std::string>> *inheritedModules = nullptr,
                     CurrentRun currentRun = {});
  struct SyntaxDiagnostic {
    std::string message;
    size_t line;
    size_t column;
  };
  static std::optional<SyntaxDiagnostic> checkSyntax(std::string source);

private:
  friend class Terminal;
  using Command = std::packaged_task<int(mxApp &, Dimension &)>;
  struct PendingCommand {
    Command action;
    std::shared_ptr<Run> run;
  };
  int submit(Command command, const std::shared_ptr<Run> &run);
  static std::future<int> openMessage(mxApp &app, Dimension &desktop, const std::shared_ptr<Run> &run,
                                      const std::string &title, const std::string &message, bool confirm);
  static int waitForMessage(std::future<int> &answer, const std::shared_ptr<Run> &run);
  void post(Command command, const std::shared_ptr<Run> &run);
  int createScriptWindow(mxApp &app, Dimension &desktop, int id,
                         const std::string &title, int x, int y, int width, int height,
                         bool visible = true);

  static void loadStandardIO(Interpreter &interpreter);
  Run *findRun(int dimension);
  std::vector<std::shared_ptr<Run>> runs;
  std::mutex mutex;
  std::deque<PendingCommand> commands;
#ifndef _WIN32
  void processGraphicsCalls();
  std::mutex graphicsMutex;
  std::deque<std::packaged_task<void()>> graphicsCalls;
#endif
  int nextWindowId = 1;
};

} // namespace mx
