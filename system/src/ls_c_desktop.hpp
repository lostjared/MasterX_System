#pragma once

#include <atomic>
#include <deque>
#include <filesystem>
#include <future>
#include <memory>
#include <mutex>

namespace mx {

class Dimension;
class Interpreter;
struct mxApp;

class LsCDesktop {
public:
  void bind(Interpreter &interpreter, const std::atomic<bool> &interrupted,
            const std::filesystem::path &workingDirectory);
  void process(mxApp &app, Dimension &desktop);

private:
  using Command = std::packaged_task<int(mxApp &, Dimension &)>;
  struct PendingCommand {
    Command action;
    std::shared_ptr<std::atomic<bool>> cancelled;
  };
  int submit(Command command, const std::atomic<bool> &interrupted);

  std::mutex mutex;
  std::deque<PendingCommand> commands;
  int nextWindowId = 1;
};

} // namespace mx
