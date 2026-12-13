#include "ls_c_desktop.hpp"
#include "dimension.hpp"
#include "mx_controls.hpp"
#include "mx_system_bar.hpp"
#include "mx_window.hpp"
#include <MXParser/interpreter.hpp>
#include <chrono>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

namespace mx {
namespace {

enum DrawKind { fillRect = 1, outlineRect, line, text };
constexpr int keyReset = -1;

class ScriptWindow final : public Window {
public:
  ScriptWindow(mxApp &app, int id) : Window(app), id(id) {}
  bool event(mxApp &app, SDL_Event &event) override {
#ifdef MASTERX_SDL3
    const bool focusLost = event.type == SDL_EVENT_WINDOW_FOCUS_LOST;
#else
    const bool focusLost = event.type == SDL_WINDOWEVENT &&
                           event.window.event == SDL_WINDOWEVENT_FOCUS_LOST;
#endif
    if (focusLost || keys.size() >= 128) {
      keys.clear();
      keys.push_back(keyReset);
    }
    if (isDraw() && (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP)) {
      const auto key = mx::eventKey(event);
      if (!event.key.repeat && key > 1 && std::in_range<int>(key)) {
        const int value = static_cast<int>(key);
        keys.push_back(event.type == SDL_KEYDOWN ? value : -value);
      }
      return true;
    }
    return Window::event(app, event);
  }

  const int id;
  std::deque<int> keys;
  bool hadFocus = false;
};

class ScriptButton final : public Button {
public:
  explicit ScriptButton(mxApp &app) : Button(app) {
    setCallback([this](mxApp &, Window *, SDL_Event &) {
      if (clicks < std::numeric_limits<int>::max())
        ++clicks;
      return true;
    });
  }

  int clicks = 0;
};

struct DrawCommand {
  int kind;
  SDL_Rect geometry;
  SDL_Color color;
  std::string content;
};

class ScriptCanvas final : public Control {
public:
  ScriptCanvas(mxApp &app, Window &window, SDL_Rect bounds)
      : bounds(bounds), texture(app.ren->createTarget(bounds.w, bounds.h), SDL_DestroyTexture) {
    parent = &window;
    SDL_SetTextureBlendMode(texture.get(), SDL_BLENDMODE_BLEND);
  }

  void setWindowPos(int x, int y) override {
    windowX = x;
    windowY = y;
  }

  bool event(mxApp &, SDL_Event &) override { return false; }

  void draw(mxApp &app) override {
    if (!show)
      return;
    const SDL_Rect destination{windowX + bounds.x, windowY + kTitleBarHeight + bounds.y,
                               bounds.w, bounds.h};
    SDL_RenderCopy(app.ren, texture.get(), nullptr, &destination);
  }

  void present(mxApp &app, const std::vector<DrawCommand> &commands) {
    auto *renderer = app.ren;
    auto *previous = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, texture.get());
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for (const auto &command : commands) {
      const auto &[r, g, b, a] = command.color;
      const auto &geometry = command.geometry;
      SDL_SetRenderDrawColor(renderer, r, g, b, a);
      switch (command.kind) {
      case fillRect:
        SDL_RenderFillRect(renderer, &geometry);
        break;
      case outlineRect:
        SDL_RenderDrawRect(renderer, &geometry);
        break;
      case line:
        SDL_RenderDrawLine(renderer, geometry.x, geometry.y, geometry.w, geometry.h);
        break;
      case text: {
        if (command.content.empty())
          break;
        std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> surface(
            mx::blendedText(app.font, command.content.c_str(), command.color), SDL_FreeSurface);
        if (!surface)
          break;
        std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> glyphs(
            SDL_CreateTextureFromSurface(renderer, surface.get()), SDL_DestroyTexture);
        const SDL_Rect destination{geometry.x, geometry.y, surface->w, surface->h};
        if (glyphs)
          SDL_RenderCopy(renderer, glyphs.get(), nullptr, &destination);
        break;
      }
      }
    }
    SDL_SetRenderTarget(renderer, previous);
  }

private:
  SDL_Rect bounds;
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture;
  int windowX = 0, windowY = 0;
};

constexpr SDL_Color labelColor{25, 25, 25, 255};

DimensionContainer &getDimension(Dimension &desktop, int id) {
  if (id <= 0 || static_cast<size_t>(id) > desktop.dimensions.size())
    throw std::runtime_error("Invalid MasterX dimension handle");
  return static_cast<DimensionContainer &>(*desktop.dimensions[id - 1]);
}

ScriptWindow *findWindow(Dimension &desktop, int id) {
  for (const auto &screen : desktop.dimensions) {
    const auto &dimension = static_cast<const DimensionContainer &>(*screen);
    for (const auto &object : dimension.objects) {
      auto *window = dynamic_cast<ScriptWindow *>(object.get());
      if (window && window->id == id)
        return window;
    }
  }
  return nullptr;
}

ScriptWindow &getWindow(Dimension &desktop, int id) {
  if (auto *window = findWindow(desktop, id))
    return *window;
  throw std::runtime_error("Invalid or closed MasterX window handle");
}

Control &getControl(ScriptWindow &window, int id) {
  if (id <= 0 || static_cast<size_t>(id) > window.children.size())
    throw std::runtime_error("Invalid MasterX control handle for this window");
  return *window.children[id - 1];
}

void checkPosition(int x, int y) {
  if (x < -32768 || x > 32767 || y < -32768 || y > 32767)
    throw std::runtime_error("MasterX coordinates must fit in a signed 16-bit integer");
}

void checkSize(int width, int height, int minWidth, int minHeight) {
  if (width < minWidth || width > 32767 || height < minHeight || height > 32767)
    throw std::runtime_error("Invalid MasterX width or height");
}

template <typename T> T readArgument(const NativeObject &argument) {
  if constexpr (std::is_same_v<T, std::string>)
    return argument.string();
  else
    return argument.as<T>();
}

std::string readCanvasText(const NativeObject &characters) {
  std::string content;
  for (size_t i = 0; i < 96; ++i) {
    const auto byte = static_cast<char>(characters.at(i).as<int>());
    if (byte == '\0')
      return content;
    content += byte;
  }
  throw std::runtime_error("MasterX canvas text must be NUL-terminated within 96 bytes");
}

std::vector<DrawCommand> readFrame(const NativeObject &array, int count) {
  if (count < 0 || count > 1024)
    throw std::runtime_error("A MasterX canvas frame supports up to 1024 drawing commands");

  std::vector<DrawCommand> frame;
  frame.reserve(count);
  for (int i = 0; i < count; ++i) {
    const auto item = array.at(i);
    const int kind = item.member("kind").as<int>();
    if (kind < fillRect || kind > text)
      throw std::runtime_error("Invalid MasterX canvas drawing command");
    SDL_Rect geometry{item.member("x").as<int>(), item.member("y").as<int>(), 0, 0};
    checkPosition(geometry.x, geometry.y);
    if (kind != text) {
      geometry.w = item.member("w").as<int>();
      geometry.h = item.member("h").as<int>();
      if (kind == line)
        checkPosition(geometry.w, geometry.h);
      else
        checkSize(geometry.w, geometry.h, 1, 1);
    }
    SDL_Color color{item.member("red").as<Uint8>(), item.member("green").as<Uint8>(),
                    item.member("blue").as<Uint8>(), item.member("alpha").as<Uint8>()};
    frame.push_back({kind, geometry, color,
                     kind == text ? readCanvasText(item.member("text")) : std::string{}});
  }
  return frame;
}

} // namespace

void LsCDesktop::process(mxApp &app, Dimension &desktop) {
  std::deque<PendingCommand> pending;
  {
    std::lock_guard lock(mutex);
    pending.swap(commands);
  }
  for (auto &command : pending)
    if (!command.cancelled->load())
      command.action(app, desktop);
}

int LsCDesktop::submit(Command command, const std::atomic<bool> &interrupted) {
  // The terminal can be closed on the desktop thread while a script is waiting.
  // A cancelled operation holds no references to its terminal or interpreter.
  auto cancelled = std::make_shared<std::atomic<bool>>(false);
  auto result = command.get_future();
  {
    std::lock_guard lock(mutex);
    if (!interrupted)
      commands.push_back({std::move(command), cancelled});
  }
  while (!interrupted) {
    if (result.wait_for(std::chrono::milliseconds(10)) == std::future_status::ready)
      return result.get();
  }
  cancelled->store(true);
  throw std::runtime_error("MasterX desktop operation interrupted");
}

void LsCDesktop::bind(Interpreter &interpreter, const std::atomic<bool> &interrupted) {
  const auto bindCommand = [this, &interpreter, &interrupted]<typename... Args>(
                               const char *name, const char *parameters,
                               int (*action)(LsCDesktop &, mxApp &, Dimension &, Args...)) {
    interpreter.register_function(name, NativeCallback(
        [this, &interrupted, action](const auto &arguments) -> ExecutionValue {
          auto values = [&]<size_t... I>(std::index_sequence<I...>) {
            return std::tuple{readArgument<Args>(arguments.at(I))...};
          }(std::index_sequence_for<Args...>{});
          const int result = submit(Command(
              [this, action, values = std::move(values)](mxApp &app, Dimension &desktop) mutable {
                return std::apply([&](auto &&...args) {
                  return action(*this, app, desktop, std::move(args)...);
                }, std::move(values));
              }), interrupted);
          return static_cast<int64_t>(result);
        }));
    interpreter.submit(std::string("int ") + name + '(' + parameters + ");");
  };

  bindCommand("mx_dimension_current", "void",
      +[](LsCDesktop &, mxApp &, Dimension &desktop) {
        return desktop.getCurrentDimension() + 1;
      });
  bindCommand("mx_dimension_create", "const char *name",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, std::string name) {
        if (name.empty())
          throw std::runtime_error("A MasterX dimension needs a name");
        auto *wallpaper = loadTexture(app, app.config.itemAtKey("desktop", "wallpaper").value);
        desktop.createDimension(app, name, false, false, wallpaper, nullptr);
        return static_cast<int>(desktop.dimensions.size());
      });
  bindCommand("mx_dimension_show", "int dimension",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id) {
        getDimension(desktop, id);
        desktop.setCurrentDimension(id - 1);
        desktop.system_bar->activateDimension(id - 1);
        return 1;
      });
  bindCommand("mx_window_create", "int dimension, const char *title, int x, int y, int width, int height",
      +[](LsCDesktop &api, mxApp &app, Dimension &desktop, int id, std::string title,
          int x, int y, int width, int height) {
        auto &dimension = getDimension(desktop, id);
        checkPosition(x, y);
        checkSize(width, height, 160, 80);
        if (title.empty())
          throw std::runtime_error("A MasterX window needs a title");
        if (api.nextWindowId == std::numeric_limits<int>::max())
          throw std::runtime_error("MasterX window handles exhausted");
        auto window = std::make_unique<ScriptWindow>(app, api.nextWindowId++);
        auto *created = window.get();
        created->create(&dimension, title, x, y, width, height);
        created->setRect({x, y, width, height});
        created->setSystemBar(desktop.system_bar);
        created->removeAtClose(true);
        created->show(true);
        dimension.objects.push_back(std::move(window));
        dimension.events.addWindow(created);
        dimension.events.setFocus(created);
        return created->id;
      });
  bindCommand("mx_window_is_open", "int window",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id) {
        return findWindow(desktop, id) ? 1 : 0;
      });
  bindCommand("mx_window_close", "int window",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id) {
        if (auto *window = findWindow(desktop, id)) {
          window->destroyWindow();
          return 1;
        }
        return 0;
      });
  bindCommand("mx_window_next_key", "int window",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        const auto &current = getDimension(desktop, desktop.getCurrentDimension() + 1);
        const bool focus = window->dim == &current && window->isDraw() &&
            window->dim->events.currentWindow() == window &&
            (SDL_GetWindowFlags(app.win) & SDL_WINDOW_INPUT_FOCUS);
        if (!focus) {
          window->keys.clear();
          return std::exchange(window->hadFocus, false) ? keyReset : 0;
        }
        window->hadFocus = true;
        if (window->keys.empty())
          return 0;
        const int key = window->keys.front();
        window->keys.pop_front();
        return key;
      });
  bindCommand("mx_label_create", "int window, const char *text, int x, int y",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id, std::string text, int x, int y) {
        auto &window = getWindow(desktop, id);
        checkPosition(x, y);
        auto label = std::make_unique<Label>(app);
        label->loadFont(app.system_font, 14);
        label->create(&window, text, labelColor, x, y);
        window.children.push_back(std::move(label));
        return static_cast<int>(window.children.size());
      });
  bindCommand("mx_button_create", "int window, const char *text, int x, int y, int width, int height",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id, std::string text,
          int x, int y, int width, int height) {
        auto &window = getWindow(desktop, id);
        checkPosition(x, y);
        checkSize(width, height, 1, 1);
        auto button = std::make_unique<ScriptButton>(app);
        button->create(&window, text, x, y + kTitleBarHeight, width, height);
        window.children.push_back(std::move(button));
        return static_cast<int>(window.children.size());
      });
  bindCommand("mx_control_set_text", "int window, int control, const char *text",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, std::string text) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        auto &widget = getControl(*window, control);
        if (auto *label = dynamic_cast<Label *>(&widget))
          label->setText(text, labelColor);
        else if (auto *button = dynamic_cast<ScriptButton *>(&widget))
          button->setText(text);
        else
          throw std::runtime_error("MasterX control has no label or button text");
        return 1;
      });
  bindCommand("mx_button_clicked", "int window, int button",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        auto *button = dynamic_cast<ScriptButton *>(&getControl(*window, control));
        if (!button)
          throw std::runtime_error("MasterX control is not a button");
        if (button->clicks == 0)
          return 0;
        --button->clicks;
        return 1;
      });
  bindCommand("mx_canvas_create", "int window, int x, int y, int width, int height",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id,
          int x, int y, int width, int height) {
        auto &window = getWindow(desktop, id);
        checkPosition(x, y);
        if (width <= 0 || height <= 0 || width > 4096 || height > 4096)
          throw std::runtime_error("MasterX canvas dimensions must be between 1 and 4096");
        window.children.push_back(std::make_unique<ScriptCanvas>(
            app, window, SDL_Rect{x, y, width, height}));
        return static_cast<int>(window.children.size());
      });
  interpreter.submit(
      "enum { MX_DRAW_FILL_RECT = 1, MX_DRAW_RECT = 2, MX_DRAW_LINE = 3, MX_DRAW_TEXT = 4 };"
      "enum { MX_KEY_RESET = -1, MX_KEY_ESCAPE = 27, MX_KEY_RIGHT = 1073741903,"
      " MX_KEY_LEFT = 1073741904, MX_KEY_DOWN = 1073741905, MX_KEY_UP = 1073741906 };"
      "struct mx_draw_command { int kind, x, y, w, h, red, green, blue, alpha; char text[96]; };");
  interpreter.register_function("mx_canvas_present", NativeCallback(
      [this, &interrupted](const std::vector<NativeObject> &arguments) -> ExecutionValue {
        const int windowId = arguments.at(0).as<int>();
        const int controlId = arguments.at(1).as<int>();
        auto frame = readFrame(arguments.at(2), arguments.at(3).as<int>());
        const int result = submit(Command(
            [windowId, controlId, frame = std::move(frame)](mxApp &app, Dimension &desktop) {
              auto *window = findWindow(desktop, windowId);
              if (!window)
                return 0;
              auto *canvas = dynamic_cast<ScriptCanvas *>(&getControl(*window, controlId));
              if (!canvas)
                throw std::runtime_error("MasterX control is not a canvas");
              canvas->present(app, frame);
              return 1;
            }), interrupted);
        return static_cast<int64_t>(result);
      }));
  interpreter.submit("int mx_canvas_present(int window, int canvas,"
                     " const struct mx_draw_command *commands, int count);");
  interpreter.register_function("mx_ui_ticks", NativeCallback(
      [](const std::vector<NativeObject> &) -> ExecutionValue {
#ifdef MASTERX_SDL3
        return static_cast<uint64_t>(SDL_GetTicks());
#else
        return static_cast<uint64_t>(SDL_GetTicks64());
#endif
      }));
  interpreter.submit("unsigned long long mx_ui_ticks(void);");
}

} // namespace mx
