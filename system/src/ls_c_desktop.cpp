#include "ls_c_desktop.hpp"
#include "tee_stream.hpp"
#include "dimension.hpp"
#include "loadpng.hpp"
#include "ls_c_text_view.hpp"
#include "messagebox.hpp"
#include "mx_chrome.hpp"
#include "mx_controls.hpp"
#include "mx_item_views.hpp"
#include "mx_system_bar.hpp"
#include "mx_window.hpp"
#include "wallpaper_shader.hpp"
#include "runtime_paths.hpp"
#ifdef _WIN32
#include "windows_shell.hpp"
#include <windows.h>
#else
#include "linux_shell.hpp"
#endif
#include <MXParser/interpreter.hpp>
#include <png.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <limits>
#include <map>
#include <random>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

namespace mx {
namespace {

enum DrawKind { fillRect = 1, outlineRect, line, text };
constexpr int keyReset = -1;
constexpr int closeAction = -1;
enum ControlAnchor { anchorLeft = 1, anchorTop = 2, anchorRight = 4, anchorBottom = 8 };

bool usesStandaloneModule(const std::filesystem::path &path) {
  std::ifstream source(path);
  std::string line;
  while (std::getline(source, line)) {
    if (line.starts_with("\xef\xbb\xbf"))
      line.erase(0, 3);
    const auto first = line.find_first_not_of(" \t\r");
    if (first == std::string::npos)
      continue;
    const std::string_view directive(line.data() + first, line.size() - first);
    for (const auto module : {std::string_view("using graphics;"),
                              std::string_view("using mxvk;")}) {
      if (directive.starts_with(module) &&
          (directive.size() == module.size() || directive[module.size()] == ' ' ||
           directive[module.size()] == '\t' || directive[module.size()] == '\r'))
        return true;
    }
  }
  return false;
}

class ScriptWindow final : public Window {
public:
  ScriptWindow(mxApp &app, int id) : Window(app), id(id) {}
  void postAction(int action) {
    if (actions.size() < 128)
      actions.push_back(action);
  }
  MenuItems &menuItems(int handle) {
    if (const auto submenu = submenus.find(handle); submenu != submenus.end()) {
      const auto &path = submenu->second;
      auto *items = &menu.menu[path.front()].items;
      for (size_t depth = 1; depth < path.size(); ++depth)
        items = &(*items)[path[depth]].children;
      return *items;
    }
    if (handle <= 1 || static_cast<size_t>(handle) > menu.menu.size())
      throw std::runtime_error("Invalid MasterX menu handle");
    return menu.menu[handle - 1].items;
  }
  int addSubmenu(int parent, const std::string &label) {
    auto &items = menuItems(parent);
    const int handle = std::numeric_limits<int>::max() - static_cast<int>(submenus.size());
    if (static_cast<size_t>(handle) <= menu.menu.size())
      throw std::runtime_error("MasterX menu handles exhausted");
    const auto ancestor = submenus.find(parent);
    auto path = ancestor == submenus.end() ? std::vector<size_t>{static_cast<size_t>(parent - 1)}
                                          : ancestor->second;
    const auto item = Menu::addItem(items, -1, create_menu_item(label, nullptr));
    path.push_back(static_cast<size_t>(item));
    submenus.emplace(handle, std::move(path));
    return handle;
  }
  bool interceptClose() override {
    if (!interceptingClose)
      return false;
    postAction(closeAction);
    return true;
  }
  void clearItemViewFocus() {
    for (auto &control : children)
      if (auto *view = dynamic_cast<ItemView *>(control.get()))
        view->clearKeyboardFocus();
  }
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
    if (isDraw() && textView && textView->editor.hasTextPrompt() &&
        (event.type == SDL_TEXTINPUT || event.type == SDL_KEYDOWN))
      return textView->event(app, event);
    if (isDraw() && event.type == SDL_KEYDOWN) {
      const auto modifiers = mx::eventKeyModifiers(event);
      auto key = mx::eventKey(event);
      if (key == SDLK_EQUALS || key == SDLK_KP_PLUS)
        key = SDLK_PLUS;
      else if (key == SDLK_KP_MINUS)
        key = SDLK_MINUS;
      const auto disallowed = key == SDLK_PLUS || key == SDLK_MINUS
          ? KMOD_ALT | KMOD_GUI : KMOD_SHIFT;
      if ((modifiers & KMOD_CTRL) && !(modifiers & disallowed)) {
        const auto shortcut = shortcuts.find(key);
        if (shortcut != shortcuts.end()) {
          if (!event.key.repeat)
            postAction(shortcut->second);
          return true;
        }
      }
    }
    const bool keyEvent = event.type == SDL_KEYDOWN || event.type == SDL_KEYUP;
    if (isDraw() && (keyEvent || event.type == SDL_TEXTINPUT)) {
      const auto focused = std::ranges::find_if(children, [](const auto &control) {
        const auto *view = dynamic_cast<const ItemView *>(control.get());
        return view && view->hasKeyboardFocus();
      });
      if (focused != children.end() && (*focused)->event(app, event))
        return true;
      if (textView && event.type != SDL_KEYUP && focused == children.end())
        return textView->event(app, event);
      if (!keyEvent)
        return false;
      const auto key = mx::eventKey(event);
      if (!event.key.repeat && key > 1 && std::in_range<int>(key)) {
        const int value = static_cast<int>(key);
        keys.push_back(event.type == SDL_KEYDOWN ? value : -value);
      }
      return true;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT)
      clearItemViewFocus();
    return Window::event(app, event);
  }

  const int id;
  std::deque<int> keys;
  std::deque<int> actions;
  std::map<SDL_Keycode, int> shortcuts;
  ScriptTextView *textView = nullptr;
  bool interceptingClose = false;
  bool hadFocus = false;

private:
  // Item indices stay valid when appending siblings reallocates the item vectors.
  std::map<int, std::vector<size_t>> submenus;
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
    const SDL_Rect destination{windowX + 1 + bounds.x,
                               windowY + kTitleBarHeight + 1 + bounds.y, bounds.w, bounds.h};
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

struct ShaderPointerEvent {
  int kind = 0;
  int x = 0;
  int y = 0;
};

class ShaderView final : public Control {
public:
  ShaderView(mxApp &app, Window &window, SDL_Rect bounds, SDL_Surface &image,
             const std::string &fragment, const std::string &vertex)
      : bounds(bounds), texture(app.ren->createFromSurface(&image), SDL_DestroyTexture) {
    if (!texture || !texture->id)
      throw std::runtime_error("Could not create ShaderView image texture");
    parent = &window;
    std::string diagnostic;
    program = app.ren->buildEffectShader(fragment.c_str(), &diagnostic,
                                         vertex.empty() ? nullptr : vertex.c_str());
    if (!program)
      throw std::runtime_error("Could not build ShaderView program: " + diagnostic);
  }

  ~ShaderView() override { GLContext::deleteEffectShader(program); }

  SDL_Rect geometry() const { return bounds; }
  void setGeometry(SDL_Rect rect) { bounds = rect; }
  bool setUniform(mxApp &app, const std::string &name, std::span<const float> values) {
    return app.ren->setEffectUniform(program, name, values);
  }
  bool setFragment(mxApp &app, const std::string &source, std::string &diagnostic) {
    const auto replacement = app.ren->buildEffectShader(source.c_str(), &diagnostic);
    if (!replacement)
      return false;
    GLContext::deleteEffectShader(program);
    program = replacement;
    return true;
  }
  bool setImage(mxApp &app, SDL_Surface &image) {
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> replacement(
        app.ren->createFromSurface(&image), SDL_DestroyTexture);
    if (!replacement || !replacement->id)
      return false;
    texture = std::move(replacement);
    return true;
  }

  void setWindowPos(int, int) override {}

  int takeWheel() {
    wheelEnabled = true;
    const int steps = static_cast<int>(wheelSteps);
    wheelSteps -= steps;
    return steps;
  }

  ShaderPointerEvent takePointerEvent() {
    pointerEnabled = true;
    if (pointerEvents.empty())
      return {};
    const auto event = pointerEvents.front();
    pointerEvents.pop_front();
    return event;
  }

  bool savePng(mxApp &app, const std::filesystem::path &path, int width, int height) {
    std::vector<Uint8> pixels(static_cast<size_t>(width) * height * 4);
    const std::chrono::duration<float> elapsed = std::chrono::steady_clock::now() - started;
    if (!app.ren->captureEffect(texture.get(), program, elapsed.count(), width, height, pixels))
      return false;
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    image.width = width;
    image.height = height;
    image.format = PNG_FORMAT_RGBA;
#ifdef _WIN32
    std::FILE *file = nullptr;
    if (_wfopen_s(&file, path.c_str(), L"wb") != 0)
      return false;
#else
    auto *file = std::fopen(path.c_str(), "wb");
#endif
    if (!file)
      return false;
    const bool written = png_image_write_to_stdio(&image, file, 0, pixels.data(), 0, nullptr) != 0;
    png_image_free(&image);
    return std::fclose(file) == 0 && written;
  }

  bool event(mxApp &, SDL_Event &event) override {
    if (show && pointerEnabled && handlePointer(event))
      return true;
    if (!show || !wheelEnabled || event.type != SDL_MOUSEWHEEL)
      return false;
    const double delta = event.wheel.y;
    if (!std::isfinite(delta) || delta == 0.0)
      return false;
    SDL_Point point{};
#ifdef MASTERX_SDL3
    point = {static_cast<int>(event.wheel.mouse_x), static_cast<int>(event.wheel.mouse_y)};
#else
    mx::getMousePosition(&point.x, &point.y);
#endif
    SDL_Rect client{};
    parent->getDrawRect(client);
    const auto rect = destination();
    if (!SDL_PointInRect(&point, &client) || !SDL_PointInRect(&point, &rect))
      return false;
    constexpr double limit = std::numeric_limits<int>::max();
    wheelSteps = std::clamp(wheelSteps + (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -delta : delta),
                            -limit, limit);
    return true;
  }

  void draw(mxApp &app) override {
    if (!show)
      return;
    const std::chrono::duration<float> elapsed = std::chrono::steady_clock::now() - started;
    app.ren->applyEffect(texture.get(), program, elapsed.count(), destination());
  }

private:
  bool handlePointer(const SDL_Event &event) {
    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
      trackingPointer = false;
      return false;
    }
    if (mx::mouseLeftWindow(event)) {
      trackingPointer = false;
      return false;
    }
    const auto rect = destination();
    if (rect.w <= 0 || rect.h <= 0)
      return false;
    SDL_Point point{};
    int kind = 0;
    if (event.type == SDL_MOUSEBUTTONDOWN &&
        (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT)) {
      point = {static_cast<int>(event.button.x), static_cast<int>(event.button.y)};
      SDL_Rect client{};
      parent->getDrawRect(client);
      if (!SDL_PointInRect(&point, &client) || !SDL_PointInRect(&point, &rect))
        return false;
      trackingPointer = event.button.button == SDL_BUTTON_LEFT;
      kind = trackingPointer ? 1 : 2;
    } else if (event.type == SDL_MOUSEMOTION && trackingPointer) {
      if (!(event.motion.state & SDL_BUTTON_LMASK)) {
        trackingPointer = false;
        return false;
      }
      point = {static_cast<int>(event.motion.x), static_cast<int>(event.motion.y)};
      kind = 3;
    } else {
      return false;
    }
    const auto normalize = [](int position, int start, int length) {
      return static_cast<int>(std::clamp((position - start) / static_cast<double>(length),
                                        -1.0, 2.0) * 10000);
    };
    const ShaderPointerEvent input{kind, normalize(point.x, rect.x, rect.w),
                                        normalize(point.y, rect.y, rect.h)};
    if (kind == 3 && !pointerEvents.empty() && pointerEvents.back().kind == 3) {
      pointerEvents.back() = input;
    } else {
      if (pointerEvents.size() >= 64)
        pointerEvents.pop_front();
      pointerEvents.push_back(input);
    }
    return true;
  }

  SDL_Rect destination() const {
    SDL_Rect frame{};
    parent->getRect(frame);
    return {frame.x + 1 + bounds.x, frame.y + kTitleBarHeight + 1 + bounds.y, bounds.w, bounds.h};
  }

  SDL_Rect bounds;
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture;
  unsigned int program = 0;
  const std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
  bool wheelEnabled = false;
  double wheelSteps = 0.0;
  bool pointerEnabled = false;
  bool trackingPointer = false;
  std::deque<ShaderPointerEvent> pointerEvents;
};

constexpr SDL_Color labelColor{25, 25, 25, 255};

DimensionContainer &getDimension(Dimension &desktop, int id) {
  if (id <= 0 || static_cast<size_t>(id) > desktop.dimensions.size() ||
      !desktop.dimensions[id - 1])
    throw std::runtime_error("Invalid MasterX dimension handle");
  return static_cast<DimensionContainer &>(*desktop.dimensions[id - 1]);
}

ScriptWindow *findWindow(Dimension &desktop, int id) {
  for (const auto &screen : desktop.dimensions) {
    if (!screen)
      continue;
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

ValueControl &getValueControl(ScriptWindow &window, int id) {
  auto *control = dynamic_cast<ValueControl *>(&getControl(window, id));
  if (!control)
    throw std::runtime_error("MasterX control does not have a numeric value");
  return *control;
}

int addActionControl(ScriptWindow &window, std::unique_ptr<Control> control, int action = 0) {
  if (action < 0)
    throw std::runtime_error("MasterX control action must be zero or positive");
  if (action > 0) {
    control->setCallback([action](mxApp &, Window *parent, SDL_Event &) {
      static_cast<ScriptWindow *>(parent)->postAction(action);
      return true;
    });
  }
  window.children.push_back(std::move(control));
  return static_cast<int>(window.children.size());
}

template <typename View = ItemView>
View &getItemView(ScriptWindow &window, int id) {
  auto *view = dynamic_cast<View *>(&getControl(window, id));
  if (!view)
    throw std::runtime_error("MasterX control is not the requested list or tree view");
  return *view;
}

ScriptTextView &getTextView(ScriptWindow &window, int control) {
  auto *view = dynamic_cast<ScriptTextView *>(&getControl(window, control));
  if (!view)
    throw std::runtime_error("MasterX control is not a TextView");
  return *view;
}

template <typename SetGeometry>
void anchorControl(Control &control, const SDL_Rect &geometry, int anchors, SetGeometry setGeometry) {
  SDL_Rect initialWindow{};
  control.parent->getRect(initialWindow);
  control.setResizeCallback([geometry, anchors, initialWindow, setGeometry](Window *, int width, int height) {
    SDL_Rect rect = geometry;
    const int dx = width - initialWindow.w;
    const int dy = height - initialWindow.h;
    if (anchors & anchorRight) {
      if (anchors & anchorLeft)
        rect.w = std::max(1, rect.w + dx);
      else
        rect.x += dx;
    }
    if (anchors & anchorBottom) {
      if (anchors & anchorTop)
        rect.h = std::max(1, rect.h + dy);
      else
        rect.y += dy;
    }
    setGeometry(rect);
  });
}

int createTextView(mxApp &app, ScriptWindow &window, TextEditor::Mode mode,
                   std::optional<SDL_Rect> bounds = std::nullopt) {
  if (window.textView)
    throw std::runtime_error("A MasterX window can have one TextView");
  auto view = std::make_unique<ScriptTextView>(app, window, mode, bounds);
  auto *created = view.get();
  window.children.push_back(std::move(view));
  window.textView = created;
  return static_cast<int>(window.children.size());
}

std::filesystem::path scriptPath(const std::filesystem::path &directory, const std::string &path) {
  if (path.empty())
    return directory;
  const auto relative = std::filesystem::path(std::u8string(path.begin(), path.end()));
  const auto local = directory / relative;
  std::error_code error;
  if (!relative.is_absolute() && relative.begin() != relative.end() &&
      (*relative.begin() == "examples" || *relative.begin() == "assets") &&
      !std::filesystem::exists(local, error)) {
    const auto installed = desktopInstallRoot() / relative;
    if (std::filesystem::exists(installed, error))
      return installed;
  }
  return local;
}

unsigned int dimensionShader(mxApp &app, const std::filesystem::path &directory,
                             const std::string &shader) {
  if (shader.empty() || shader == "default")
    return 0;
  if (shader == "random") {
    std::mt19937 random(std::random_device{}());
    return buildRandomWallpaperShader(*app.ren, utf8Path(getPath(".")), random);
  }

  const auto source = loadGLSLSource(scriptPath(directory, shader));
  if (source.empty())
    throw std::runtime_error("Could not read dimension shader text (1 byte to 1 MiB): " + shader);
  std::string diagnostic;
  const auto program = app.ren->buildEffectShader(source.c_str(), &diagnostic);
  if (!program)
    throw std::runtime_error(shader + ": " +
        (diagnostic.empty() ? "Could not compile dimension shader" : diagnostic));
  return program;
}

void writeString(const NativeObject &destination, int capacity, std::string_view text) {
  if (capacity <= 0 || text.size() >= static_cast<size_t>(capacity))
    throw std::runtime_error("MasterX string output buffer is too small");
  for (size_t i = 0; i < text.size(); ++i)
    destination.at(i).set(static_cast<int64_t>(static_cast<unsigned char>(text[i])));
  destination.at(text.size()).set(int64_t{0});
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

void LsCDesktop::Run::cancel() {
  {
    std::lock_guard lock(waitMutex);
    interrupted = true;
  }
  waitCondition.notify_all();
}

void LsCDesktop::Run::wait(int milliseconds) {
  std::unique_lock lock(waitMutex);
  waitCondition.wait_for(lock, std::chrono::milliseconds(milliseconds),
                         [this] { return interrupted.load(); });
}

LsCDesktop::~LsCDesktop() { shutdown(); }

void LsCDesktop::joinWorker(std::thread &worker, const std::atomic<bool> &finished) {
  if (!worker.joinable())
    return;
#ifdef _WIN32
  // A native graphics call can send a synchronous message to the desktop
  // thread. Service those messages while waiting for the script to unwind.
  (void)finished;
  HANDLE handle = worker.native_handle();
  while (MsgWaitForMultipleObjectsEx(1, &handle, INFINITE, QS_SENDMESSAGE,
                                     MWMO_INPUTAVAILABLE) == WAIT_OBJECT_0 + 1) {
    MSG message;
    PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
  }
#else
  // A cancelled script can still be inside a graphics call or closing its window.
  while (!finished) {
    processGraphicsCalls();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
#endif
  worker.join();
}

#ifndef _WIN32
namespace {

// SDL renderers used by scripts can change the current OpenGL context.
// The desktop uses OpenGL directly and needs its context back before drawing.
class RestoreGLContext {
public:
  ~RestoreGLContext() {
    if (context && (SDL_GL_GetCurrentContext() != context ||
                    SDL_GL_GetCurrentWindow() != window) &&
        !SDL_GL_MakeCurrent(window, context))
      system_err << "Could not restore the MasterX OpenGL context: " << SDL_GetError() << '\n';
  }

private:
  SDL_Window *const window = SDL_GL_GetCurrentWindow();
  const SDL_GLContext context = SDL_GL_GetCurrentContext();
};

} // namespace

void LsCDesktop::runGraphicsCall(std::function<void()> call) {
  if (SDL_IsMainThread()) {
    const RestoreGLContext restore;
    call();
    return;
  }
  std::packaged_task<void()> task(std::move(call));
  auto result = task.get_future();
  {
    std::lock_guard lock(graphicsMutex);
    graphicsCalls.push_back(std::move(task));
  }
  result.get();
}

void LsCDesktop::processGraphicsCalls() {
  std::deque<std::packaged_task<void()>> pending;
  {
    std::lock_guard lock(graphicsMutex);
    pending.swap(graphicsCalls);
  }
  if (pending.empty())
    return;
  const RestoreGLContext restore;
  for (auto &call : pending)
    call();
}
#endif

void LsCDesktop::shutdown() {
  for (const auto &run : runs)
    run->cancel();
  for (const auto &run : runs)
    joinWorker(run->worker, run->finished);
  runs.clear();
  std::lock_guard lock(mutex);
  commands.clear();
}

std::shared_ptr<LsCDesktop::Run> LsCDesktop::beginTerminalRun(std::function<void()> interrupt) {
  auto run = std::make_shared<Run>();
  run->interruptTerminal = std::move(interrupt);
  runs.push_back(run);
  return run;
}

bool LsCDesktop::restore(const std::filesystem::path &program, Dimension &desktop) {
  const auto target = program.lexically_normal();
  for (auto run = runs.rbegin(); run != runs.rend(); ++run) {
    if ((*run)->program != target || (*run)->finished || (*run)->interrupted)
      continue;
    // The worker may still be starting the script. Avoid starting a duplicate
    // while its first dimension is being created on the main thread.
    if ((*run)->dimensions.empty())
      return true;
    int fallback = -1;
    for (const int index : (*run)->dimensions) {
      if (index <= 0 || static_cast<size_t>(index) >= desktop.dimensions.size())
        continue;
      auto *dimension = dynamic_cast<DimensionContainer *>(desktop.dimensions[index].get());
      if (!dimension)
        continue;
      fallback = index;
      if (dimension->isActive())
        break;
    }
    if (fallback >= 0) {
      desktop.setCurrentDimension(fallback);
      desktop.system_bar->activateDimension(fallback);
      return true;
    }
  }
  return false;
}

void LsCDesktop::launch(const std::filesystem::path &program,
                       const std::filesystem::path &directory, const std::string &configSection) {
  auto run = std::make_shared<Run>();
  run->configSection = configSection;
  run->program = program.lexically_normal();
  runs.push_back(run);
  try {
    run->worker = std::thread([this, run, program, workingDirectory = directory]() mutable {
      const auto path = program.u8string();
      const std::string filename(path.begin(), path.end());
      try {
        if (program.extension() == ".mx") {
          const auto bytecode = program.filename().u8string();
          const std::string bytecodeName(bytecode.begin(), bytecode.end());
          auto commandDirectory = workingDirectory;
#ifdef _WIN32
          const auto command = "mxvmc --run \"" + bytecodeName + "\"";
          const int status = runWindowsShell(command, commandDirectory,
                                             run->interrupted, [](std::string_view text) {
                                               logProcessOutput(text);
                                             });
#else
          const auto quote = [](std::string_view argument) {
            std::string quoted = "'";
            for (char ch : argument) {
              if (ch == '\'')
                quoted += "'\\''";
              else
                quoted += ch;
            }
            return quoted + "'";
          };
          std::string runner = "mxvmc";
#ifdef __linux__
          const auto base = utf8Path(executableDirectory());
          const auto installedRunner = base / runner;
          std::error_code error;
          if (!base.empty() && std::filesystem::is_regular_file(installedRunner, error))
            runner = quote(installedRunner.string());
#endif
          const auto command = runner + " --run " + quote("./" + bytecodeName);
          const int status = runLinuxShell(command, commandDirectory,
                                           run->interrupted, [](std::string_view text) {
                                             logProcessOutput(text);
                                           });
#endif
          if (status != 0 && !run->interrupted)
            run->error = filename + ": mxvmc exited with status " + std::to_string(status);
          run->finished = true;
          return;
        }
        const int status = runFile({filename}, workingDirectory, [&](Interpreter &script) {
          script.set_console_io([] { return -1; }, [](std::string_view text) {
            logProcessOutput(text);
          });
          script.set_interrupt_handler([run] { return run->interrupted.load(); });
          bind(script, workingDirectory, [run] { return run; });
          script.register_function("cstd_shell", NativeCallback([&, logOutput = true](const auto &args) {
            return ExecutionValue{static_cast<int64_t>(
#ifdef _WIN32
                runWindowsShell(
#else
                runLinuxShell(
#endif
                args.at(0).string(), workingDirectory, run->interrupted,
                [logOutput](std::string_view text) {
                  if (logOutput)
                    logProcessOutput(text);
                }))};
          }));
          script.submit("int cstd_shell(const char *command);");
        }, nullptr, [run] { return run; });
        if (status != 0 && !run->interrupted)
          run->error = filename + ": script exited with status " + std::to_string(status);
      } catch (const std::exception &error) {
        if (!run->interrupted)
          run->error = filename + ": " + error.what();
      }
      run->finished = true;
    });
  } catch (...) {
    runs.pop_back();
    throw;
  }
}

LsCDesktop::Run *LsCDesktop::findRun(int dimension) {
  for (const auto &run : runs) {
    if (!run->finished && std::ranges::find(run->dimensions, dimension) != run->dimensions.end())
      return run.get();
  }
  return nullptr;
}

bool LsCDesktop::interruptTerminalDimension(int dimension) {
  auto *run = findRun(dimension);
  if (!run || !run->interruptTerminal)
    return false;
  run->interruptTerminal();
  return true;
}

bool LsCDesktop::closeRunningDimension(DimensionContainer &dimension, int index) {
  auto *run = findRun(index);
  if (!run)
    return false;
  // Let an application's close handler prompt for unsaved work.
  for (const auto &object : dimension.objects) {
    if (auto *window = dynamic_cast<ScriptWindow *>(object.get()); window && window->interceptClose())
      return true;
  }
  if (run->interruptTerminal)
    run->interruptTerminal();
  else
    run->cancel();
  return true;
}

void LsCDesktop::process(mxApp &app, Dimension &desktop) {
#ifndef _WIN32
  processGraphicsCalls();
#endif
  std::deque<PendingCommand> pending;
  {
    std::lock_guard lock(mutex);
    pending.swap(commands);
  }
  for (auto &command : pending)
    if (!command.run->interrupted)
      command.action(app, desktop);

  for (const auto &run : runs) {
    if (run->interrupted && run->cancelMessage) {
      auto closeMessage = std::exchange(run->cancelMessage, {});
      closeMessage();
    }
  }

  desktop.closeEmptyDimensions();
  std::erase_if(runs, [&](const auto &run) {
    if (!run->finished)
      return false;
    if (run->worker.joinable())
      run->worker.join();
    if (!run->interruptTerminal || run->interrupted) {
      for (int index : run->dimensions)
        desktop.removeScriptDimension(index, run->previousDimension);
    }
    if (!run->error.empty())
      system_err << run->error << '\n';
    return true;
  });
}

int LsCDesktop::submit(Command command, const std::shared_ptr<Run> &run) {
  if (!run)
    throw std::runtime_error("MasterX desktop operations require a running script or terminal evaluation");

  auto result = command.get_future();
  post(std::move(command), run);
  while (!run->interrupted) {
    if (result.wait_for(std::chrono::milliseconds(10)) == std::future_status::ready)
      return result.get();
  }
  throw std::runtime_error("MasterX desktop operation interrupted");
}

std::future<int> LsCDesktop::openMessage(mxApp &app, Dimension &desktop,
                                        const std::shared_ptr<Run> &run,
                                        const std::string &title, const std::string &message,
                                        bool confirm) {
  auto *workspace = desktop.currentWorkspace();
  if (!workspace)
    return {};
  auto result = std::make_shared<std::promise<int>>();
  auto answer = result->get_future();
  auto *dialog = MX_MessageBox::Prompt(app, *workspace, title, message, confirm,
      [result](mxApp &, Window *, int button) {
        result->set_value(button);
        return true;
      });
  // The dialog owns the promise. Its expiration guards the window pointer.
  run->cancelMessage = [dialog, lifetime = std::weak_ptr(result)] {
    if (!lifetime.expired())
      dialog->destroyWindow();
  };
  return answer;
}

int LsCDesktop::waitForMessage(std::future<int> &answer, const std::shared_ptr<Run> &run) {
  if (!answer.valid())
    return -1;
  while (!run->interrupted) {
    if (answer.wait_for(std::chrono::milliseconds(10)) != std::future_status::ready)
      continue;
    try {
      return answer.get();
    } catch (const std::future_error &error) {
      if (error.code() != std::make_error_code(std::future_errc::broken_promise))
        throw;
      return -1;
    }
  }
  throw std::runtime_error("MasterX message dialog interrupted");
}

void LsCDesktop::post(Command command, const std::shared_ptr<Run> &run) {
  std::lock_guard lock(mutex);
  if (!run->interrupted && !run->finished)
    commands.push_back({std::move(command), run});
}

int LsCDesktop::createScriptWindow(mxApp &app, Dimension &desktop, int id,
                                  const std::string &title, int x, int y, int width, int height,
                                  bool visible) {
  auto &dimension = getDimension(desktop, id);
  checkPosition(x, y);
  checkSize(width, height, 160, 80);
  if (title.empty())
    throw std::runtime_error("A MasterX window needs a title");
  if (nextWindowId == std::numeric_limits<int>::max())
    throw std::runtime_error("MasterX window handles exhausted");
  auto window = std::make_unique<ScriptWindow>(app, nextWindowId++);
  auto *created = window.get();
  created->create(&dimension, title, x, y, width, height);
  created->setRect({x, std::max(y, menuBarHeight(app)), width, height});
  created->setSystemBar(desktop.system_bar);
  created->removeAtClose(true);
  dimension.objects.push_back(std::move(window));
  if (visible) {
    created->show(true);
    dimension.events.addWindow(created);
    dimension.events.setFocus(created);
  }
  return created->id;
}

void LsCDesktop::bind(Interpreter &interpreter, const std::filesystem::path &workingDirectory,
                     CurrentRun currentRun) {
  interpreter.register_function("mx_ui_wait", NativeCallback([currentRun](const auto &args) {
    const int duration = args.at(0).template as<int>();
    if (duration < 0)
      throw std::runtime_error("mx_ui_wait expects a nonnegative duration in milliseconds");
    if (auto run = currentRun())
      run->wait(duration);
    else
      std::this_thread::sleep_for(std::chrono::milliseconds(duration));
    return ExecutionValue{std::monostate{}};
  }));
  interpreter.submit("void mx_ui_wait(int milliseconds);");

  const auto bindCommand = [this, &interpreter, currentRun]<typename... Args>(
                               const char *name, const char *parameters,
                               int (*action)(LsCDesktop &, mxApp &, Dimension &, Args...)) {
    interpreter.register_function(name, NativeCallback(
        [this, currentRun, action](const auto &arguments) -> ExecutionValue {
          auto values = [&]<size_t... I>(std::index_sequence<I...>) {
            return std::tuple{readArgument<Args>(arguments.at(I))...};
          }(std::index_sequence_for<Args...>{});
          const int result = submit(Command(
              [this, action, values = std::move(values)](mxApp &app, Dimension &desktop) mutable {
                return std::apply([&](auto &&...args) {
                  return action(*this, app, desktop, std::move(args)...);
                }, std::move(values));
              }), currentRun());
          return static_cast<int64_t>(result);
        }));
    interpreter.submit(std::string("int ") + name + '(' + parameters + ");");
  };

  bindCommand("mx_dimension_current", "void",
      +[](LsCDesktop &, mxApp &, Dimension &desktop) {
        return desktop.getCurrentDimension() + 1;
      });
  interpreter.register_variadic_function("mx_dimension_create", NativeCallback(
      [this, currentRun, &workingDirectory](const auto &arguments) -> ExecutionValue {
        if (arguments.size() > 3)
          throw std::runtime_error("mx_dimension_create expects a name, optional background and optional shader");
        const auto option = [&](size_t index) -> std::string {
          if (index >= arguments.size())
            return {};
          if (arguments[index].type()->unqualified().kind != TypeKind::Pointer)
            throw std::runtime_error("Dimension background and shader options must be strings");
          return arguments[index].string();
        };
        const auto run = currentRun();
        const int result = submit(Command(
            [run, name = arguments.at(0).string(), background = option(1),
             shader = option(2), directory = workingDirectory](mxApp &app, Dimension &desktop) {
              if (name.empty())
                throw std::runtime_error("A MasterX dimension needs a name");

              std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> wallpaper{
                  nullptr, SDL_DestroyTexture};
              const auto configuredBackground = run->configSection.empty() ? std::string{} :
                  app.config.valueOr(run->configSection, "wallpaper");
              const auto configuredShader = run->configSection.empty() ? std::string{} :
                  app.config.valueOr(run->configSection, "shader");
              const auto desktopBackground = app.config.itemAtKey("desktop", "wallpaper").value;
              const bool scriptUsesDesktop = background.empty() || background == "default";
              const auto selection = configuredBackground.empty() && scriptUsesDesktop
                  ? desktopBackground : configuredBackground;
              const bool randomWallpaper = selection == "default";
              if (!selection.empty() && !randomWallpaper) {
                wallpaper.reset(loadTexture(app, selection));
              } else if (!scriptUsesDesktop) {
                const auto path = scriptPath(directory, background).u8string();
                const std::string filename(path.begin(), path.end());
                const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> image(
                    LoadPNG(filename.c_str()), SDL_FreeSurface);
                if (image)
                  wallpaper.reset(SDL_CreateTextureFromSurface(app.ren, image.get()));
                else if (!randomWallpaper)
                  throw std::runtime_error("Could not load dimension background PNG: " + filename);
              }
              if (!wallpaper && randomWallpaper) {
                wallpaper.reset(loadTexture(app, desktopBackground == "default"
                    ? "images/desktop.png" : desktopBackground));
              }
              if (!wallpaper)
                throw std::runtime_error("Could not create dimension wallpaper texture");

              run->dimensions.reserve(run->dimensions.size() + 1);
              unsigned int program;
              if (!configuredShader.empty()) {
                std::mt19937 random(std::random_device{}());
                program = buildRandomWallpaperShader(*app.ren, utf8Path(getPath(".")),
                                                     random, configuredShader);
              } else {
                program = dimensionShader(app, directory, shader);
              }
              const auto previous = desktop.getCurrentDimension();
              DimensionContainer *dimension;
              try {
                dimension = desktop.createDimension(app, name, false, false, wallpaper.get(), nullptr);
              } catch (...) {
                GLContext::deleteEffectShader(program);
                throw;
              }
              wallpaper.release();
              if (randomWallpaper)
                dimension->setRandomWallpaper(app);
              dimension->setWallpaperShader(program);
              if (run->dimensions.empty())
                run->previousDimension = previous;
              run->dimensions.push_back(static_cast<int>(desktop.dimensions.size() - 1));
              if (!run->interruptTerminal)
                dimension->hideDashboardIcon();
              return static_cast<int>(desktop.dimensions.size());
            }), run);
        return static_cast<int64_t>(result);
      }));
  interpreter.submit("int mx_dimension_create(const char *name);");
  bindCommand("mx_dimension_show", "int dimension",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id) {
        getDimension(desktop, id);
        desktop.setCurrentDimension(id - 1);
        desktop.system_bar->activateDimension(id - 1);
        return 1;
      });
  const auto bindTerminalRun = [&](const char *name, const char *parameters,
                                   bool reportToLog, bool withArguments = false, bool withDirectory = false) {
    interpreter.register_function(name, NativeCallback(
      [this, currentRun, &workingDirectory, reportToLog, withArguments, withDirectory](const std::vector<NativeObject> &args) -> ExecutionValue {
        const auto filename = args.at(0).string();
        if (filename.empty())
          return int64_t{0};
        const auto path = std::filesystem::absolute(scriptPath(workingDirectory, filename));
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error))
          return int64_t{0};
        const auto run = currentRun();
        size_t index = 1;
        std::filesystem::path launchDirectory;
        if (withDirectory) {
          const auto value = args.at(index++).string();
          if (!value.empty()) {
            launchDirectory = std::filesystem::absolute(scriptPath(workingDirectory, value));
            if (!std::filesystem::is_directory(launchDirectory))
              throw std::runtime_error("Launch working directory does not exist");
          }
        }
        std::vector<std::string> scriptArguments;
        if (withArguments) {
          const auto text = args.at(index++).string();
          std::string token;
          char quote = 0;
          bool escaped = false;
          for (size_t i = 0; i < text.size(); ++i) {
            const char ch = text[i];
            if (escaped) { token.push_back(ch); escaped = false; }
            else if (ch == '\\' && quote && i + 1 < text.size() &&
                     (text[i + 1] == quote || text[i + 1] == '\\')) escaped = true;
            else if (quote && ch == quote) quote = 0;
            else if (!quote && (ch == '\'' || ch == '\"')) quote = ch;
            else if (!quote && (ch == ' ' || ch == '\t')) {
              if (!token.empty()) { scriptArguments.push_back(std::move(token)); token.clear(); }
            } else token.push_back(ch);
          }
          if (escaped) token.push_back('\\');
          if (quote) throw std::runtime_error("Unclosed quote in launch arguments");
          if (!token.empty()) scriptArguments.push_back(std::move(token));
        }
        const int logWindow = reportToLog ? args.at(index++).as<int>() : 0;
        const int logView = reportToLog ? args.at(index).as<int>() : 0;
        const int result = submit(Command([this, path, run, reportToLog, logWindow, logView,
                                           scriptArguments = std::move(scriptArguments), launchDirectory]
                                          (mxApp &app, Dimension &desktop) {
          // Graphics and MXVK modules need the standalone runtime. Keep
          // console and MasterX desktop scripts in the embedded interpreter.
          if (usesStandaloneModule(path)) {
            desktop.launchExternalScript(app, path, launchDirectory,
                                         std::move(scriptArguments));
            return 1;
          }
          TerminalScriptReport report;
          if (reportToLog) {
            if (!getTextView(getWindow(desktop, logWindow), logView).editor.isLogView())
              throw std::runtime_error("Run results require a log TextView");
            const auto name = path.filename().u8string();
            std::string label(name.begin(), name.end());
            std::replace_if(label.begin(), label.end(),
                            [](unsigned char byte) { return byte < 32 || byte == 127; }, '?');
            report = [this, run, logWindow, logView, label = std::move(label)](std::string result) {
              post(Command([logWindow, logView, message = "Script " + label + " " + result]
                           (mxApp &, Dimension &desktop) {
                if (auto *window = findWindow(desktop, logWindow))
                  getTextView(*window, logView).editor.appendLog(message);
                return 1;
              }), run);
            };
          }
          desktop.queueTerminalScript(path, scriptArguments, std::move(report), launchDirectory);
          return 1;
        }), run);
        return static_cast<int64_t>(result);
      }));
    interpreter.submit(std::string("int ") + name + '(' + parameters + ");");
  };
  bindTerminalRun("mx_terminal_run", "const char *path", false);
  bindTerminalRun("mx_terminal_run_report", "const char *path, int window, int log", true);
  bindTerminalRun("mx_terminal_run_report_args",
                  "const char *path, const char *arguments, int window, int log", true, true);
  bindTerminalRun("mx_terminal_run_config",
                  "const char *path, const char *directory, const char *arguments, int window, int log",
                  true, true, true);
  bindCommand("mx_window_create", "int dimension, const char *title, int x, int y, int width, int height",
      +[](LsCDesktop &api, mxApp &app, Dimension &desktop, int id, std::string title,
          int x, int y, int width, int height) {
        return api.createScriptWindow(app, desktop, id, title, x, y, width, height);
      });
  bindCommand("mx_window_create_hidden", "int dimension, const char *title, int x, int y, int width, int height",
      +[](LsCDesktop &api, mxApp &app, Dimension &desktop, int id, std::string title,
          int x, int y, int width, int height) {
        return api.createScriptWindow(app, desktop, id, title, x, y, width, height, false);
      });
  bindCommand("mx_window_create_bottom", "int dimension, const char *title, int width, int height",
      +[](LsCDesktop &api, mxApp &app, Dimension &desktop, int id, std::string title,
          int width, int height) {
        checkSize(width, height, 160, 80);
        constexpr int margin = 12;
        const int bottom = app.height - kTaskbarHeight - margin;
        const int top = menuBarHeight(app);
        width = std::min(width, std::max(160, app.width - 2 * margin));
        height = std::min(height, std::max(80, bottom - top));
        return api.createScriptWindow(app, desktop, id, title, std::max(0, (app.width - width) / 2),
                                      std::max(top, bottom - height), width, height);
      });
  bindCommand("mx_window_is_open", "int window",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id) {
        return findWindow(desktop, id) ? 1 : 0;
      });
  bindCommand("mx_window_set_maximized", "int window, int maximized",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id, int maximized) {
        auto *window = findWindow(desktop, id);
        if (!window || !window->canResize() || window->minimized)
          return 0;
        window->screenResize(app.width, app.height);
        window->maximize(maximized != 0);
        return 1;
      });
  bindCommand("mx_window_set_min_size", "int window, int width, int height",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int width, int height) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        checkSize(width, height, 160, 80);
        window->setMinimumSize(width, height);
        return 1;
      });
  bindCommand("mx_window_set_opacity", "int window, int opacity",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int opacity) {
        auto *window = findWindow(desktop, id);
        if (!window || opacity < 0 || opacity > 255)
          return 0;
        window->setOpacity(static_cast<Uint8>(opacity));
        return 1;
      });
  bindCommand("mx_window_close", "int window",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id) {
        if (auto *window = findWindow(desktop, id)) {
          window->destroyWindow();
          return 1;
        }
        return 0;
      });
  bindCommand("mx_window_focus", "int window",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id) {
        if (auto *window = findWindow(desktop, id)) {
          const auto dimension = std::find_if(desktop.dimensions.begin(), desktop.dimensions.end(),
              [window](const auto &entry) { return entry.get() == window->dim; });
          const auto index = static_cast<int>(dimension - desktop.dimensions.begin());
          desktop.setCurrentDimension(index);
          desktop.system_bar->activateDimension(index);
          if (window->minimized)
            desktop.system_bar->restoreWindow(window);
          auto &events = window->dim->events;
          if (std::ranges::find(events.window_stack, window) == events.window_stack.end())
            events.addWindow(window);
          window->show(true);
          events.setFocus(window);
          return 1;
        }
        return 0;
      });
  bindCommand("mx_window_set_title", "int window, const char *title",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, std::string title) {
        if (title.empty())
          throw std::runtime_error("A MasterX window needs a title");
        if (auto *window = findWindow(desktop, id)) {
          window->title = std::move(title);
          return 1;
        }
        return 0;
      });
  bindCommand("mx_window_intercept_close", "int window, int enabled",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int enabled) {
        auto &window = getWindow(desktop, id);
        window.interceptingClose = enabled != 0;
        return 1;
      });
  bindCommand("mx_menu_add", "int window, const char *label",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, std::string label) {
        if (label.empty())
          throw std::runtime_error("A MasterX menu needs a label");
        return getWindow(desktop, id).menu.addHeader(create_header(label)) + 1;
      });
  bindCommand("mx_menu_submenu_add", "int window, int parent, const char *label",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int parent, std::string label) {
        if (label.empty())
          throw std::runtime_error("A MasterX submenu needs a label");
        return getWindow(desktop, id).addSubmenu(parent, label);
      });
  bindCommand("mx_menu_item_add", "int window, int menu, const char *label, int action, int shortcut",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int menu,
          std::string label, int action, int shortcut) {
        auto &window = getWindow(desktop, id);
        if (label.empty() ||
            action <= 0 || (shortcut != 0 && shortcut != '+' && shortcut != '-' && shortcut != '/' &&
                            (shortcut < 'a' || shortcut > 'z')))
          throw std::runtime_error("Invalid MasterX menu item, action, or Ctrl shortcut");
        if (shortcut && window.shortcuts.contains(shortcut))
          throw std::runtime_error("MasterX Ctrl shortcut is already bound in this window");
        const auto item = create_menu_item(label, [action](mxApp &, Window *target, SDL_Event &) {
          static_cast<ScriptWindow *>(target)->postAction(action);
          return true;
        });
        const int itemId = Menu::addItem(window.menuItems(menu), -1, item) + 1;
        if (shortcut)
          window.shortcuts.emplace(shortcut, action);
        return itemId;
      });
  interpreter.register_function("mx_dimension_next_action", NativeCallback(
      [this, currentRun](const std::vector<NativeObject> &arguments) -> ExecutionValue {
        const int dimensionId = arguments.at(0).as<int>();
        const auto windowId = std::make_shared<int>(0);
        const int result = submit(Command(
            [dimensionId, windowId](mxApp &, Dimension &desktop) {
              const auto &dimension = getDimension(desktop, dimensionId);
              for (const auto &object : dimension.objects) {
                auto *window = dynamic_cast<ScriptWindow *>(object.get());
                if (window && !window->actions.empty()) {
                  *windowId = window->id;
                  const int action = window->actions.front();
                  window->actions.pop_front();
                  return action;
                }
              }
              return 0;
            }), currentRun());
        arguments.at(1).dereference().set(static_cast<int64_t>(*windowId));
        return static_cast<int64_t>(result);
      }));
  interpreter.submit("enum { MX_ACTION_CLOSE = -1 };"
                     "int mx_dimension_next_action(int dimension, int *window);");
  bindCommand("mx_textview_create", "int window",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id) {
        return createTextView(app, getWindow(desktop, id), TextEditor::Mode::document);
      });
  bindCommand("mx_textview_create_at", "int window, int x, int y, int width, int height",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id, int x, int y, int width, int height) {
        checkPosition(x, y);
        checkSize(width, height, 32, 48);
        return createTextView(app, getWindow(desktop, id), TextEditor::Mode::document,
                              SDL_Rect{x, y, width, height});
      });
  bindCommand("mx_textview_focus", "int window, int view",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        getTextView(*window, control);
        window->clearItemViewFocus();
        return 1;
      });
  bindCommand("mx_textview_create_log", "int window",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id) {
        return createTextView(app, getWindow(desktop, id), TextEditor::Mode::log);
      });
  bindCommand("mx_textview_create_log_at", "int window, int x, int y, int width, int height",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id, int x, int y, int width, int height) {
        checkPosition(x, y);
        checkSize(width, height, 32, 48);
        return createTextView(app, getWindow(desktop, id), TextEditor::Mode::log,
                              SDL_Rect{x, y, width, height});
      });
  bindCommand("mx_textview_append_log", "int window, int view, const char *text",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, std::string text) {
        auto *window = findWindow(desktop, id);
        return window && getTextView(*window, control).editor.appendLog(text) ? 1 : 0;
      });
  bindCommand("mx_textview_modified", "int window, int view",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control) {
        auto *window = findWindow(desktop, id);
        return window && getTextView(*window, control).editor.isModified() ? 1 : 0;
      });
  bindCommand("mx_textview_set_text", "int window, int view, const char *text",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, std::string content) {
        getTextView(getWindow(desktop, id), control).editor.setBuffer(content, true);
        return 1;
      });
  interpreter.register_function("mx_textview_get_text", NativeCallback(
      [this, currentRun](const std::vector<NativeObject> &args) -> ExecutionValue {
        const int windowId = args.at(0).as<int>();
        const int control = args.at(1).as<int>();
        const int capacity = args.at(3).as<int>();
        const auto content = std::make_shared<std::string>();
        const int count = submit(Command([windowId, control, content](mxApp &, Dimension &desktop) {
          auto *window = findWindow(desktop, windowId);
          if (!window)
            return -1;
          *content = getTextView(*window, control).editor.buffer();
          if (content->size() >= static_cast<size_t>(std::numeric_limits<int>::max()))
            throw std::runtime_error("MasterX TextView buffer is too large");
          return static_cast<int>(content->size());
        }), currentRun());
        writeString(args.at(2), capacity, *content);
        return static_cast<int64_t>(count);
      }));
  interpreter.submit("int mx_textview_get_text(int window, int view, char *text, int capacity);");
  interpreter.register_function("mx_textview_check_syntax", NativeCallback(
      [this, currentRun](const std::vector<NativeObject> &args) -> ExecutionValue {
        const int windowId = args.at(0).as<int>();
        const int control = args.at(1).as<int>();
        const int capacity = args.at(3).as<int>();
        if (capacity <= 0)
          throw std::runtime_error("MasterX string output buffer is too small");
        const auto source = std::make_shared<std::string>();
        const auto run = currentRun();
        submit(Command([windowId, control, source](mxApp &, Dimension &desktop) {
          *source = getTextView(getWindow(desktop, windowId), control).editor.buffer();
          return 1;
        }), run);

        const auto diagnostic = checkSyntax(*source);
        std::string message;
        if (diagnostic) {
          if (diagnostic->line) {
            message = "Line " + std::to_string(diagnostic->line) + ", column " +
                      std::to_string(diagnostic->column) + ": ";
            submit(Command([windowId, control, source, line = diagnostic->line,
                            column = diagnostic->column](mxApp &, Dimension &desktop) {
              if (auto *window = findWindow(desktop, windowId)) {
                auto &editor = getTextView(*window, control).editor;
                if (editor.buffer() == *source)
                  editor.goToSourceLocation(line, column);
              }
              return 1;
            }), run);
          }
          message += diagnostic->message;
          if (message.size() >= static_cast<size_t>(capacity)) {
            size_t length = capacity - 1;
            while (length > 0 && (static_cast<unsigned char>(message[length]) & 0xc0) == 0x80)
              --length;
            message.resize(length);
          }
        }
        writeString(args.at(2), capacity, message);
        return int64_t{diagnostic ? 0 : 1};
      }));
  interpreter.submit("int mx_textview_check_syntax(int window, int view, char *message, int capacity);");
  interpreter.submit("enum { MX_TEXT_CUT = 1, MX_TEXT_COPY, MX_TEXT_PASTE, MX_TEXT_SELECT_ALL,"
                     " MX_TEXT_TOGGLE_COMMENT, MX_TEXT_UNDO, MX_TEXT_REDO };");
  bindCommand("mx_textview_edit", "int window, int view, int action",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int action) {
        if (action < static_cast<int>(TextEditAction::cut) ||
            action > static_cast<int>(TextEditAction::redo))
          throw std::runtime_error("Invalid MasterX text edit action");
        getTextView(getWindow(desktop, id), control).editor.edit(static_cast<TextEditAction>(action));
        return 1;
      });
  bindCommand("mx_textview_adjust_font_size", "int window, int view, int delta",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id, int control, int delta) {
        auto &textView = getTextView(getWindow(desktop, id), control);
        return textView.adjustFontSize(app, delta) ? 1 : 0;
      });
  bindCommand("mx_textview_set_source_mode", "int window, int view, int enabled",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int enabled) {
        getTextView(getWindow(desktop, id), control).editor.setSourceMode(enabled != 0);
        return 1;
      });
  bindCommand("mx_textview_set_chrome", "int window, int view, int line_numbers, int status_bar",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int lineNumbers, int statusBar) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        getTextView(*window, control).editor.setChrome(lineNumbers != 0, statusBar != 0);
        return 1;
      });
  bindCommand("mx_textview_set_dark_mode", "int window, int view, int enabled",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int enabled) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        getTextView(*window, control).editor.setDarkMode(enabled != 0);
        return 1;
      });
  interpreter.submit("enum { MX_TEXT_FIND = 1, MX_TEXT_FIND_NEXT, MX_TEXT_REPLACE, MX_TEXT_REPLACE_ALL,"
                     " MX_TEXT_GOTO_LINE };");
  bindCommand("mx_textview_search", "int window, int view, int action",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int action) {
        if (action < static_cast<int>(TextSearchAction::find) ||
            action > static_cast<int>(TextSearchAction::goToLine))
          throw std::runtime_error("Invalid MasterX text search action");
        getTextView(getWindow(desktop, id), control).editor.search(static_cast<TextSearchAction>(action));
        return 1;
      });
  const auto bindFile = [this, &interpreter, currentRun, &workingDirectory](
                            const char *name, bool save) {
    interpreter.register_function(name, NativeCallback(
        [this, currentRun, &workingDirectory, save](const std::vector<NativeObject> &args) -> ExecutionValue {
          const int window = args.at(0).as<int>();
          const int view = args.at(1).as<int>();
          const auto filename = args.at(2).string();
          if (filename.empty())
            return int64_t{0};
          const auto path = scriptPath(workingDirectory, filename);
          const int status = submit(Command([window, view, path, save](mxApp &, Dimension &desktop) {
            auto &textView = getTextView(getWindow(desktop, window), view);
            return (save ? textView.save(path) : textView.load(path)) ? 1 : 0;
          }), currentRun());
          return static_cast<int64_t>(status);
        }));
    interpreter.submit(std::string("int ") + name + "(int window, int view, const char *path);");
  };
  bindFile("mx_textview_load", false);
  bindFile("mx_textview_save", true);
  interpreter.register_function("mx_dialog_file", NativeCallback(
      [this, currentRun, &workingDirectory](const std::vector<NativeObject> &args) -> ExecutionValue {
        const bool save = args.at(0).as<int>() != 0;
        const auto initial = scriptPath(workingDirectory, args.at(1).string());
        const int capacity = args.at(3).as<int>();
        if (capacity <= 0)
          throw std::runtime_error("MasterX file dialog needs an output buffer");
        const auto run = currentRun();
#ifdef _WIN32
        const auto chosen = std::make_shared<std::string>();
        const int result = submit(Command([save, initial, chosen](mxApp &app, Dimension &) {
          *chosen = pickTextFile(app, save, initial);
          return chosen->empty() ? 0 : 1;
        }), run);
        writeString(args.at(2), capacity, *chosen);
        return static_cast<int64_t>(result);
#else
        const auto chosen = std::make_shared<std::future<std::string>>();
        submit(Command([save, initial, chosen](mxApp &app, Dimension &) {
          *chosen = pickTextFile(app, save, initial);
          return 0;
        }), run);
        while (!run->interrupted) {
          if (chosen->wait_for(std::chrono::milliseconds(10)) == std::future_status::ready) {
            const auto path = chosen->get();
            writeString(args.at(2), capacity, path);
            return int64_t{!path.empty()};
          }
        }
        throw std::runtime_error("MasterX file dialog interrupted");
#endif
      }));
  interpreter.submit("int mx_dialog_file(int save, const char *initial, char *path, int capacity);");
  interpreter.register_function("mx_dialog_message", NativeCallback(
      [this, currentRun](const std::vector<NativeObject> &args) -> ExecutionValue {
        const auto title = args.at(0).string();
        const auto message = args.at(1).string();
        const bool confirm = args.at(2).as<int>() != 0;
        const auto run = currentRun();
        const auto answer = std::make_shared<std::future<int>>();
        submit(Command([answer, run, title, message, confirm](mxApp &app, Dimension &desktop) {
          *answer = openMessage(app, desktop, run, title, message, confirm);
          return 0;
        }), run);
        // The script waits on its worker thread while the desktop processes input.
        return static_cast<int64_t>(waitForMessage(*answer, run));
      }));
  interpreter.submit("int mx_dialog_message(const char *title, const char *message, int confirm);");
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
        label->create(&window, text, labelColor, x + 1, y + 1);
        window.children.push_back(std::move(label));
        return static_cast<int>(window.children.size());
      });
  bindCommand("mx_label_set_color", "int window, int label, int red, int green, int blue",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control,
          int red, int green, int blue) {
        auto *window = findWindow(desktop, id);
        if (!window || red < 0 || red > 255 || green < 0 || green > 255 ||
            blue < 0 || blue > 255)
          return 0;
        auto *label = dynamic_cast<Label *>(&getControl(*window, control));
        if (!label)
          return 0;
        label->setColor({static_cast<Uint8>(red), static_cast<Uint8>(green),
                         static_cast<Uint8>(blue), 255});
        return 1;
      });
  bindCommand("mx_button_create", "int window, const char *text, int x, int y, int width, int height",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id, std::string text,
          int x, int y, int width, int height) {
        auto &window = getWindow(desktop, id);
        checkPosition(x, y);
        checkSize(width, height, 1, 1);
        auto button = std::make_unique<ScriptButton>(app);
        button->create(&window, text, x + 1, y + kTitleBarHeight + 1, width, height);
        window.children.push_back(std::move(button));
        return static_cast<int>(window.children.size());
      });
  bindCommand("mx_hyperlink_create", "int window, const char *text, const char *url, int x, int y",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, int id, std::string text,
          std::string url, int x, int y) {
        auto &window = getWindow(desktop, id);
        checkPosition(x, y);
        auto link = std::make_unique<Hyperlink>(app);
        link->create(&window, std::move(text), std::move(url), x + 1, y + 1);
        window.children.push_back(std::move(link));
        return static_cast<int>(window.children.size());
      });
  interpreter.submit("enum { MX_ANCHOR_LEFT = 1, MX_ANCHOR_TOP = 2,"
                     " MX_ANCHOR_RIGHT = 4, MX_ANCHOR_BOTTOM = 8 };");
  bindCommand("mx_control_set_anchors", "int window, int control, int anchors",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int anchors) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        if (anchors < 0 || anchors > (anchorLeft | anchorTop | anchorRight | anchorBottom))
          throw std::runtime_error("Invalid MasterX control anchors");
        auto &widget = getControl(*window, control);
        if (auto *label = dynamic_cast<Label *>(&widget)) {
          if ((anchors & (anchorLeft | anchorRight)) == (anchorLeft | anchorRight) ||
              (anchors & (anchorTop | anchorBottom)) == (anchorTop | anchorBottom))
            throw std::runtime_error("MasterX labels can move with window edges but cannot stretch");
          const auto point = label->position();
          anchorControl(widget, SDL_Rect{point.x, point.y, 0, 0}, anchors,
                        [label](SDL_Rect rect) { label->setGeometry(rect.x, rect.y); });
        } else if (auto *button = dynamic_cast<ScriptButton *>(&widget)) {
          anchorControl(widget, button->geometry(), anchors,
                        [button](SDL_Rect rect) { button->setGeometry(rect.x, rect.y, rect.w, rect.h); });
        } else if (auto *itemView = dynamic_cast<ItemView *>(&widget)) {
          anchorControl(widget, itemView->geometry(), anchors,
                        [itemView](SDL_Rect rect) { itemView->setGeometry(rect); });
        } else if (auto *textView = dynamic_cast<ScriptTextView *>(&widget); textView && textView->geometry()) {
          anchorControl(widget, *textView->geometry(), anchors,
                        [textView](SDL_Rect rect) { textView->setGeometry(rect); });
        } else if (auto *shaderView = dynamic_cast<ShaderView *>(&widget)) {
          anchorControl(widget, shaderView->geometry(), anchors,
                        [shaderView](SDL_Rect rect) { shaderView->setGeometry(rect); });
        } else {
          throw std::runtime_error("This MasterX control does not support anchors");
        }
        return 1;
      });
  bindCommand("mx_control_set_text", "int window, int control, const char *text",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, std::string text) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        auto &widget = getControl(*window, control);
        if (auto *label = dynamic_cast<Label *>(&widget))
          label->setText(text, label->color());
        else if (auto *button = dynamic_cast<ScriptButton *>(&widget))
          button->setText(text);
        else if (auto *checkbox = dynamic_cast<CheckBox *>(&widget))
          checkbox->setText(std::move(text));
        else
          throw std::runtime_error("MasterX control has no editable label");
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
  bindCommand("mx_checkbox_create", "int window, const char *text, int x, int y, int width, int height,"
                                    " int checked, int action",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, std::string text, int x, int y,
          int width, int height, int checked, int action) {
        auto &window = getWindow(desktop, id);
        checkPosition(x, y);
        checkSize(width, height, 10, 10);
        return addActionControl(window, std::make_unique<CheckBox>(
            window, SDL_Rect{x, y, width, height}, std::move(text), checked != 0), action);
      });
  bindCommand("mx_slider_create", "int window, int x, int y, int width, int height,"
                                  " int minimum, int maximum, int value, int action",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int x, int y, int width, int height,
          int minimum, int maximum, int value, int action) {
        auto &window = getWindow(desktop, id);
        checkPosition(x, y);
        checkSize(width, height, 13, 8);
        return addActionControl(window, std::make_unique<Slider>(
            window, SDL_Rect{x, y, width, height}, minimum, maximum, value), action);
      });
  bindCommand("mx_progress_create", "int window, int x, int y, int width, int height,"
                                    " int minimum, int maximum, int value",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int x, int y, int width, int height,
          int minimum, int maximum, int value) {
        auto &window = getWindow(desktop, id);
        checkPosition(x, y);
        checkSize(width, height, 3, 3);
        return addActionControl(window, std::make_unique<ProgressBar>(
            window, SDL_Rect{x, y, width, height}, minimum, maximum, value));
      });
  bindCommand("mx_control_get_value", "int window, int control",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control) {
        auto *window = findWindow(desktop, id);
        return window ? getValueControl(*window, control).value() : 0;
      });
  bindCommand("mx_control_set_value", "int window, int control, int value",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int value) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        getValueControl(*window, control).setValue(value);
        return 1;
      });
  bindCommand("mx_listbox_create", "int window, int x, int y, int width, int height, int action",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int x, int y, int width, int height, int action) {
        auto &window = getWindow(desktop, id);
        checkPosition(x, y);
        checkSize(width, height, 32, 26);
        return addActionControl(window, std::make_unique<ListBox>(window, SDL_Rect{x, y, width, height}), action);
      });
  bindCommand("mx_listbox_add", "int window, int list, const char *text",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, std::string text) {
        return getItemView<ListBox>(getWindow(desktop, id), control).addItem(std::move(text));
      });
  bindCommand("mx_treeview_create", "int window, int x, int y, int width, int height, int action",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int x, int y, int width, int height, int action) {
        auto &window = getWindow(desktop, id);
        checkPosition(x, y);
        checkSize(width, height, 32, 26);
        return addActionControl(window, std::make_unique<TreeView>(window, SDL_Rect{x, y, width, height}), action);
      });
  bindCommand("mx_treeview_add", "int window, int tree, int parent, const char *text",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int parent, std::string text) {
        return getItemView<TreeView>(getWindow(desktop, id), control).addNode(parent, std::move(text));
      });
  bindCommand("mx_treeview_set_expanded", "int window, int tree, int node, int expanded",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int node, int expanded) {
        getItemView<TreeView>(getWindow(desktop, id), control).expand(node, expanded != 0);
        return 1;
      });
  bindCommand("mx_treeview_is_expanded", "int window, int tree, int node",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int node) {
        return getItemView<TreeView>(getWindow(desktop, id), control).isExpanded(node) ? 1 : 0;
      });
  bindCommand("mx_treeview_set_activate_action", "int window, int tree, int action",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int action) {
        if (action < 0)
          throw std::runtime_error("MasterX tree action must be zero or positive");
        auto &tree = getItemView<TreeView>(getWindow(desktop, id), control);
        if (action == 0)
          tree.setActivateCallback({});
        else
          tree.setActivateCallback([action](mxApp &, Window *window, SDL_Event &) {
            static_cast<ScriptWindow *>(window)->postAction(action);
            return true;
          });
        return 1;
      });
  bindCommand("mx_treeview_get_activated", "int window, int tree",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control) {
        auto *window = findWindow(desktop, id);
        return window ? getItemView<TreeView>(*window, control).activated() : 0;
      });
  bindCommand("mx_item_view_get_selected", "int window, int view",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control) {
        auto *window = findWindow(desktop, id);
        return window ? getItemView(*window, control).selected() : 0;
      });
  bindCommand("mx_item_view_select", "int window, int view, int item",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int item) {
        getItemView(getWindow(desktop, id), control).select(item);
        return 1;
      });
  bindCommand("mx_item_view_set_text", "int window, int view, int item, const char *text",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control, int item, std::string text) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        getItemView(*window, control).setText(item, std::move(text));
        return 1;
      });
  bindCommand("mx_item_view_clear", "int window, int view",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control) {
        getItemView(getWindow(desktop, id), control).clear();
        return 1;
      });
  interpreter.register_function("mx_config_read", NativeCallback(
      [](const std::vector<NativeObject> &arguments) -> ExecutionValue {
        const int capacity = arguments.at(1).as<int>();
        const auto text = readTextFile(utf8Path(getPath("mx.cfg")));
        if (!text || capacity <= 0 || text->size() >= static_cast<size_t>(capacity))
          return int64_t{-1};
        writeString(arguments.at(0), capacity, *text);
        return static_cast<int64_t>(text->size());
      }));
  interpreter.submit("int mx_config_read(char *buffer, int capacity);");
  bindCommand("mx_wallpapers_save", "const char *original, const char *updated, const char *backgrounds",
      +[](LsCDesktop &, mxApp &app, Dimension &desktop, std::string original,
          std::string updated, std::string backgrounds) {
        return desktop.saveWallpaperList(app, original, updated, backgrounds);
      });
  bindCommand("mx_wallpaper_is_valid", "const char *path",
      +[](LsCDesktop &, mxApp &, Dimension &, std::string path) {
        if (!path.ends_with(".png") || path.front() == ' ' || path.front() == '\t' ||
            path.find_first_of(",\r\n") != std::string::npos)
          return 0;
        const auto filename = getPath(path);
        std::error_code error;
        if (!std::filesystem::is_regular_file(utf8Path(filename), error))
          return 0;
        const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> image(
            LoadPNG(filename.c_str()), SDL_FreeSurface);
        return image ? 1 : 0;
      });
  interpreter.register_function("mx_log_read", NativeCallback(
      [](const std::vector<NativeObject> &arguments) -> ExecutionValue {
        const int kind = arguments.at(0).as<int>();
        const auto offset = arguments.at(1).as<long long>();
        const int capacity = arguments.at(3).as<int>();
        if ((kind != 0 && kind != 1) || capacity < 2 || capacity > 65536 || offset < 0)
          return int64_t{-1};
        const auto &stream = kind == 0 ? system_err : system_out;
        if (offset < stream.oldest())
          return int64_t{-1};
        const auto text = stream.read(offset, static_cast<size_t>(capacity - 1));
        writeString(arguments.at(2), capacity, text);
        return static_cast<int64_t>(text.size());
      }));
  interpreter.submit("int mx_log_read(int kind, long long offset, char *buffer, int capacity);");
  bindCommand("mx_config_replace", "const char *original, const char *updated",
      +[](LsCDesktop &, mxApp &, Dimension &, std::string original, std::string updated) {
        const auto path = utf8Path(getPath("mx.cfg"));
        const auto current = readTextFile(path);
        if (!current)
          return 0;
        if (*current != original)
          return -1;
        return replaceTextFile(path, updated) ? 1 : 0;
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
  interpreter.register_function("mx_shaderview_create", NativeCallback(
      [this, currentRun, directory = workingDirectory](const std::vector<NativeObject> &args) -> ExecutionValue {
        const int id = args.at(0).as<int>();
        const SDL_Rect bounds{args.at(1).as<int>(), args.at(2).as<int>(),
                              args.at(3).as<int>(), args.at(4).as<int>()};
        checkPosition(bounds.x, bounds.y);
        checkSize(bounds.w, bounds.h, 1, 1);
        const auto imagePath = args.at(5).string();
        const auto fragmentPath = args.at(6).string();
        const auto vertexPath = args.at(7).string();
        const auto pngPath = scriptPath(directory, imagePath).u8string();
        const std::string filename(pngPath.begin(), pngPath.end());
        std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> image(LoadPNG(filename.c_str()), SDL_FreeSurface);
        if (!image)
          throw std::runtime_error("Could not read ShaderView PNG: " + imagePath);
        auto fragment = loadGLSLSource(scriptPath(directory, fragmentPath));
        if (fragment.empty())
          throw std::runtime_error("Could not read ShaderView fragment shader: " + fragmentPath);
        std::string vertex;
        if (!vertexPath.empty()) {
          vertex = loadGLSLSource(scriptPath(directory, vertexPath));
          if (vertex.empty())
            throw std::runtime_error("Could not read ShaderView vertex shader: " + vertexPath);
        }
        return static_cast<int64_t>(submit(Command(
            [id, bounds, image = std::move(image), fragment = std::move(fragment), vertex = std::move(vertex)]
            (mxApp &app, Dimension &desktop) {
              auto &window = getWindow(desktop, id);
              return addActionControl(window, std::make_unique<ShaderView>(app, window, bounds, *image, fragment, vertex));
            }), currentRun()));
      }));
  interpreter.submit("int mx_shaderview_create(int window, int x, int y, int width, int height,"
                     " const char *image, const char *fragment_shader, const char *vertex_shader);");
  interpreter.register_variadic_function("mx_shaderview_set_uniform", NativeCallback(
      [this, currentRun](const std::vector<NativeObject> &args) -> ExecutionValue {
        if (args.size() < 4 || args.size() > 7)
          throw std::runtime_error("ShaderView uniforms need one to four numeric values");
        const int id = args.at(0).as<int>();
        const int control = args.at(1).as<int>();
        const auto count = args.size() - 3;
        std::array<float, 4> values{};
        for (size_t i = 0; i < count; ++i)
          values[i] = args.at(i + 3).as<float>();
        return static_cast<int64_t>(submit(Command(
            [id, control, name = args.at(2).string(), values, count](mxApp &app, Dimension &desktop) {
              auto *window = findWindow(desktop, id);
              if (!window)
                return 0;
              auto *view = dynamic_cast<ShaderView *>(&getControl(*window, control));
              if (!view)
                throw std::runtime_error("MasterX control is not a ShaderView");
              return view->setUniform(app, name, std::span(values).first(count)) ? 1 : 0;
            }), currentRun()));
      }));
  interpreter.submit("int mx_shaderview_set_uniform(int window, int view, const char *name, float value);");
  interpreter.register_function("mx_shaderview_set_fragment", NativeCallback(
      [this, currentRun, directory = workingDirectory](const std::vector<NativeObject> &args) -> ExecutionValue {
        const int id = args.at(0).as<int>(), control = args.at(1).as<int>();
        auto source = loadGLSLSource(scriptPath(directory, args.at(2).string()));
        const auto run = currentRun();
        const auto answer = std::make_shared<std::future<int>>();
        const int status = submit(Command(
            [id, control, source = std::move(source), answer, run](mxApp &app, Dimension &desktop) {
              auto *window = findWindow(desktop, id);
              if (!window)
                return 0;
              auto *view = dynamic_cast<ShaderView *>(&getControl(*window, control));
              if (!view)
                throw std::runtime_error("MasterX control is not a ShaderView");
              std::string diagnostic;
              if (source.empty())
                diagnostic = "Could not read the shader source.";
              else if (view->setFragment(app, source, diagnostic))
                return 1;
              *answer = openMessage(app, desktop, run, "Shader", diagnostic, false);
              return 0;
            }), run);
        if (answer->valid())
          waitForMessage(*answer, run);
        return static_cast<int64_t>(status);
      }));
  interpreter.submit("int mx_shaderview_set_fragment(int window, int view, const char *filename);");
  interpreter.register_function("mx_shaderview_set_image", NativeCallback(
      [this, currentRun, directory = workingDirectory](const std::vector<NativeObject> &args) -> ExecutionValue {
        const int id = args.at(0).as<int>(), control = args.at(1).as<int>();
        const auto path = scriptPath(directory, args.at(2).string()).u8string();
        const std::string filename(path.begin(), path.end());
        std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> image(LoadPNG(filename.c_str()), SDL_FreeSurface);
        const auto run = currentRun();
        const auto answer = std::make_shared<std::future<int>>();
        const int status = submit(Command(
            [id, control, image = std::move(image), answer, run](mxApp &app, Dimension &desktop) {
              auto *window = findWindow(desktop, id);
              if (!window)
                return 0;
              auto *view = dynamic_cast<ShaderView *>(&getControl(*window, control));
              if (!view)
                throw std::runtime_error("MasterX control is not a ShaderView");
              if (image && view->setImage(app, *image))
                return 1;
              *answer = openMessage(app, desktop, run, "Shader", "Could not load the PNG image.", false);
              return 0;
            }), run);
        if (answer->valid())
          waitForMessage(*answer, run);
        return static_cast<int64_t>(status);
      }));
  interpreter.submit("int mx_shaderview_set_image(int window, int view, const char *filename);");
  interpreter.register_function("mx_shaderview_save_png", NativeCallback(
      [this, currentRun, &workingDirectory](const std::vector<NativeObject> &args) -> ExecutionValue {
        const int id = args.at(0).as<int>();
        const int control = args.at(1).as<int>();
        const auto filename = args.at(2).string();
        const int width = args.at(3).as<int>();
        const int height = args.at(4).as<int>();
        if (filename.empty() || width < 1 || width > 4096 || height < 1 || height > 4096)
          return int64_t{0};
        const auto path = scriptPath(workingDirectory, filename);
        return static_cast<int64_t>(submit(Command(
            [id, control, path, width, height](mxApp &app, Dimension &desktop) {
              auto *window = findWindow(desktop, id);
              if (!window)
                return 0;
              auto *view = dynamic_cast<ShaderView *>(&getControl(*window, control));
              if (!view)
                throw std::runtime_error("MasterX control is not a ShaderView");
              return view->savePng(app, path, width, height) ? 1 : 0;
            }), currentRun()));
      }));
  interpreter.submit("int mx_shaderview_save_png(int window, int view, const char *filename, int width, int height);");
  interpreter.register_function("mx_shaderview_next_pointer", NativeCallback(
      [this, currentRun](const std::vector<NativeObject> &args) -> ExecutionValue {
        const int id = args.at(0).as<int>();
        const int control = args.at(1).as<int>();
        const auto pointer = std::make_shared<ShaderPointerEvent>();
        const int result = submit(Command([id, control, pointer](mxApp &, Dimension &desktop) {
          auto *window = findWindow(desktop, id);
          if (!window)
            return 0;
          auto *view = dynamic_cast<ShaderView *>(&getControl(*window, control));
          if (!view)
            throw std::runtime_error("MasterX control is not a ShaderView");
          *pointer = view->takePointerEvent();
          return pointer->kind;
        }), currentRun());
        args.at(2).dereference().set(static_cast<int64_t>(pointer->x));
        args.at(3).dereference().set(static_cast<int64_t>(pointer->y));
        return static_cast<int64_t>(result);
      }));
  interpreter.submit("enum { MX_SHADER_LEFT = 1, MX_SHADER_RIGHT = 2, MX_SHADER_DRAG = 3 };"
                     "int mx_shaderview_next_pointer(int window, int view, int *x, int *y);");
  bindCommand("mx_shaderview_take_wheel", "int window, int view",
      +[](LsCDesktop &, mxApp &, Dimension &desktop, int id, int control) {
        auto *window = findWindow(desktop, id);
        if (!window)
          return 0;
        auto *view = dynamic_cast<ShaderView *>(&getControl(*window, control));
        if (!view)
          throw std::runtime_error("MasterX control is not a ShaderView");
        return view->takeWheel();
      });
  interpreter.submit(
      "enum { MX_DRAW_FILL_RECT = 1, MX_DRAW_RECT = 2, MX_DRAW_LINE = 3, MX_DRAW_TEXT = 4 };"
      "enum { MX_KEY_RESET = -1, MX_KEY_ESCAPE = 27, MX_KEY_RIGHT = 1073741903,"
      " MX_KEY_LEFT = 1073741904, MX_KEY_DOWN = 1073741905, MX_KEY_UP = 1073741906 };"
      "struct mx_draw_command { int kind, x, y, w, h, red, green, blue, alpha; char text[96]; };");
  interpreter.register_function("mx_canvas_present", NativeCallback(
      [this, currentRun](const std::vector<NativeObject> &arguments) -> ExecutionValue {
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
            }), currentRun());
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
