/*

    MasterX System written by Jared Bruni
    (C) 2026 LostSideDead Software
    https://lostsidedead.biz

    demo: https://lostsidedead.biz/MasterX

*/

#include "sdl_compat.hpp"
#ifdef MASTERX_SDL3
#include <SDL3/SDL_main.h>
#endif
#include "argz.hpp"
#include "dimension.hpp"
#include "loadpng.hpp"
#include "mx_system_bar.hpp"
#include "splash.hpp"
#include "window.hpp"
#include <iostream>
#include <random>
#include "runtime_paths.hpp"
#include <limits.h>
#include <memory>
#include <mutex>
#include <vector>
#ifdef _WIN32
#include "windows_shell.hpp"
#include <windows.h>
#else
#include <unistd.h>
#endif

#ifdef __EMSCRIPTEN__
#include "ast.hpp"
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#endif

#if defined(_MSC_VER)
#if _MSC_VER >= 1930
#define SAFE_FUNC
#endif
#endif

std::string curTime() {
  auto now = std::chrono::system_clock::now();
  std::time_t currentTime = std::chrono::system_clock::to_time_t(now);
  std::ostringstream oss;
#ifdef SAFE_FUNC
  struct tm localTime;
  time(&currentTime);
  localtime_s(&localTime, &currentTime);
  oss << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S");
#else
  std::tm *localTime = std::localtime(&currentTime);
  oss << std::put_time(localTime, "%Y-%m-%d %H:%M:%S");
#endif

  return oss.str();
}

std::vector<std::unique_ptr<mx::Screen>> *screens = nullptr;
int cur_screen = 0;
mx::mxApp *p_app = nullptr;

#ifdef MASTERX_SDL3
namespace {
struct DesktopEvent {
  SDL_Event event;
  std::string text;
};

std::mutex desktopEventMutex;
std::vector<DesktopEvent> desktopEvents;

bool SDLCALL routeDesktopEvent(void *userdata, SDL_Event *event) {
  auto *window = static_cast<SDL_Window *>(userdata);
  if (event->type != SDL_EVENT_QUIT && SDL_GetWindowFromEvent(event) != window)
    return true;

  // Native script modules poll SDL's queue for their own windows.
  // Keep MasterX's events out of that queue so either window can get input.
  std::lock_guard<std::mutex> lock(desktopEventMutex);
  desktopEvents.push_back(
      {*event, event->type == SDL_EVENT_TEXT_INPUT && event->text.text
                   ? event->text.text : ""});
  return false;
}
}
#endif

#ifdef __EMSCRIPTEN__
namespace {

void pushResizeEvent(mx::mxApp &app) {
  if (app.win == nullptr)
    return;

  int w = 0;
  int h = 0;
  SDL_GetWindowSize(app.win, &w, &h);
  if (w <= 0 || h <= 0)
    return;

  SDL_Event ev{};
  ev.window.windowID = SDL_GetWindowID(app.win);
#ifdef MASTERX_SDL3
  ev.type = SDL_EVENT_WINDOW_RESIZED;
#else
  ev.type = SDL_WINDOWEVENT;
  ev.window.event = SDL_WINDOWEVENT_SIZE_CHANGED;
#endif
  ev.window.data1 = w;
  ev.window.data2 = h;
  SDL_PushEvent(&ev);
}

EM_BOOL onFullscreenChange(int, const EmscriptenFullscreenChangeEvent *,
                           void *userData) {
  auto *app = static_cast<mx::mxApp *>(userData);
  if (app != nullptr) {
    pushResizeEvent(*app);
  }
  return EM_TRUE;
}

EM_BOOL onCanvasResize(int, const EmscriptenUiEvent *, void *userData) {
  auto *app = static_cast<mx::mxApp *>(userData);
  if (app != nullptr) {
    pushResizeEvent(*app);
  }
  return EM_TRUE;
}

} // namespace
#endif

void setScreen(int scr) {
  if (screens != nullptr && scr >= 0 && scr < static_cast<int>(screens->size()))
    cur_screen = scr;
  else {
    mx::system_err << "Error screen out of bounds\n";
  }
}

void draw(mx::mxApp &app) {
  SDL_SetRenderDrawColor(app.ren, 0, 0, 0, 255);
  SDL_RenderClear(app.ren);
  SDL_SetRenderTarget(app.ren, app.tex);
  SDL_SetRenderDrawColor(app.ren, 0, 0, 0, 255);
  SDL_RenderClear(app.ren);
  (*screens)[cur_screen]->draw(app);
  SDL_SetRenderTarget(app.ren, nullptr);
  SDL_RenderCopy(app.ren, app.tex, nullptr, nullptr);
  SDL_RenderPresent(app.ren);
}

void draw_loading(mx::mxApp &app) {
  TTF_Font *fnt = app.loadFont("fonts/Nunito-ExtraBold.ttf", 36);
  SDL_SetRenderDrawColor(app.ren, 0, 0, 0, 255);
  SDL_RenderClear(app.ren);
  SDL_SetRenderTarget(app.ren, app.tex);
  SDL_SetRenderDrawColor(app.ren, 0, 0, 0, 255);
  SDL_RenderClear(app.ren);
  SDL_Color col = {255, 255, 255, 255};
  app.font_printText(fnt, 25, 25, "Loading...", col);
  SDL_SetRenderTarget(app.ren, nullptr);
  SDL_RenderCopy(app.ren, app.tex, nullptr, nullptr);
  SDL_RenderPresent(app.ren);
  TTF_CloseFont(fnt);
}

void handleEvent(SDL_Event &e) {
  if (p_app == nullptr)
    return;
#ifdef MASTERX_SDL3
  if (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
      e.window.windowID == SDL_GetWindowID(p_app->win))
    p_app->active = false;
#endif
  if (e.type == SDL_QUIT)
    p_app->active = false;
  if (mx::windowResized(e)) {
    if (e.window.windowID != SDL_GetWindowID(p_app->win))
      return;
    // Resize notifications can queue up while the user drags the window.
    // Use the current size to update the renderer and desktop layout once.
    int width = 0, height = 0;
    SDL_GetWindowSize(p_app->win, &width, &height);
    if (width <= 0 || height <= 0 ||
        (width == p_app->width && height == p_app->height)) {
      return;
    }
    p_app->resize(width, height);
    e.window.data1 = width;
    e.window.data2 = height;
    if (screens != nullptr) {
      for (const auto &screen : *screens) {
        if (screen)
          screen->event(*p_app, e);
      }
    }
    return;
  }
  if (screens != nullptr)
    (*screens)[cur_screen]->event(*p_app, e);
}

void eventProc() {
#ifdef MASTERX_SDL3
  SDL_PumpEvents();
  std::vector<DesktopEvent> events;
  {
    std::lock_guard<std::mutex> lock(desktopEventMutex);
    events.swap(desktopEvents);
  }
  for (auto &queued : events) {
    if (queued.event.type == SDL_EVENT_TEXT_INPUT)
      queued.event.text.text = queued.text.c_str();
    handleEvent(queued.event);
  }
#else
  SDL_Event e;
  while (SDL_PollEvent(&e))
    handleEvent(e);
#endif
  if (!p_app->active)
    return;
#ifdef MASTERX_LSC
  p_app->scriptDesktop.process(*p_app, static_cast<mx::Dimension &>(*(*screens)[ID_DIM]));
#endif
  draw(*p_app);
}

#ifdef __EMSCRIPTEN__
// Exported function to force a frame render from within loops
extern "C" {
EMSCRIPTEN_KEEPALIVE
void forceFrameRender() {
  if (p_app != nullptr && screens != nullptr) {
    SDL_PumpEvents();
    // Process any pending events
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_KEYDOWN && mx::eventKey(e) == SDLK_c &&
          (mx::eventKeyModifiers(e) & KMOD_CTRL)) {
        cancelWasmLoop();
      }
      handleEvent(e);
    }
    // Force redraw
    draw(*p_app);
  }
}
}
#endif

void init(mx::mxApp &app, bool startTerminal) {
  if (screens != nullptr) {
    screens->push_back(startTerminal ? nullptr : std::make_unique<mx::Splash>(app));
    if (startTerminal)
      draw_loading(app);
    else
      draw(app);
    screens->push_back(std::make_unique<mx::Dimension>(*p_app));
  }
}

#ifdef FOR_WASM
std::string cur_path = "/assets";
#else
std::string cur_path = "assets";
#endif

std::string getPath(const std::string &name) {
  if (mx::utf8Path(name).is_absolute())
    return name;
  return cur_path + "/" + name;
}

std::optional<std::string> get_current_directory() {
#ifdef _WIN32
  char cwd[MAX_PATH];
  if (GetCurrentDirectoryA(sizeof(cwd), cwd)) {
    return std::string(cwd);
  } else {
    return std::nullopt;
  }
#elif !defined(FOR_WASM) && !defined(__APPLE__)
  char cwd[PATH_MAX];
  if (getcwd(cwd, sizeof(cwd)) != nullptr) {
    return std::string(cwd);
  } else {
    return std::nullopt;
  }
#endif
  return std::nullopt;
}

SDL_Texture *loadTexture(mx::mxApp &app, const std::string &name) {
  int w, h;
  return loadTexture(app, name, w, h);
}

SDL_Texture *loadTexture(mx::mxApp &app, const std::string &name, int &w,
                         int &h) {
  return loadTexture(app, name, w, h, false, {});
}

SDL_Texture *loadTexture(mx::mxApp &app, const std::string &name, int &w,
                         int &h, bool key, SDL_Color color) {
  if (name == "default") {
    const auto choices = app.config.splitByComma(app.config.itemAtKey("desktop", "backgrounds").value);
    static std::mt19937 random(std::random_device{}());
    return loadTexture(app, choices[std::uniform_int_distribution<size_t>(0, choices.size() - 1)(random)],
                       w, h, key, color);
  }
  SDL_Surface *surf = nullptr;
  if (name.rfind(".bmp") != std::string::npos) {
    surf = SDL_LoadBMP(getPath(name).c_str());
  } else if (name.rfind(".png") != std::string::npos) {
    surf = mx::LoadPNG(getPath(name).c_str());
  }
  if (!surf) {
    mx::system_err << "Error loading surface; " << getPath(name) << "\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  if (key) {
#ifdef MASTERX_SDL3
    SDL_SetSurfaceColorKey(surf, true, SDL_MapSurfaceRGB(surf, color.r, color.g, color.b));
#else
    SDL_SetColorKey(surf, SDL_TRUE,
                    SDL_MapRGB(surf->format, color.r, color.g, color.b));
#endif
  }
  w = surf->w;
  h = surf->h;
  SDL_Texture *tex = SDL_CreateTextureFromSurface(app.ren, surf);
  if (!tex) {
    mx::system_err << "Error creating texture from surface: " << name << "\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  SDL_FreeSurface(surf);
  return tex;
}

void quit() {
  mx::system_out << "MasterX System: Exiting...\n";
#ifdef MASTERX_SDL3
  SDL_SetEventFilter(nullptr, nullptr);
#endif
  mx::showCursor();
  TTF_Quit();
  SDL_Quit();
}

int main(int argc, char **argv) {
#ifdef _WIN32
  mx::addBundledBinToPath(mx::utf8Path(mx::executableDirectory()));
#endif

  Argz<std::string> argz(argc, argv);
  argz.addOptionSingleValue('p', "path to assets")
      .addOptionDoubleValue('P', "path", "path to assets")
      .addOptionDouble('t', "terminal", "skip intro and start in terminal")
      .addOptionSingleValue('v', "info")
      .addOptionSingle('h', "info")
      .addOptionSingle('f', "set fullscreen")
      .addOptionDouble('F', "fullscreen", "set fullscreen")
      .addOptionSingleValue('r', "resolution ex 1280x720")
      .addOptionDoubleValue('R', "resolution", "resolution ex: 1280x720");
  std::string path;
  bool full = false;
  bool start_terminal = false;
  int value = 0;
  int window_width = 1280, window_height = 720;
  bool resolution_override = false;
  Argument<std::string> arg;
  try {
    while ((value = argz.proc(arg)) != -1) {
      switch (value) {
      case 'h':
      case 'v':
        argz.help(mx::system_out);
        exit(EXIT_SUCCESS);
        break;
      case 'p':
      case 'P':
        path = arg.arg_value;
        break;
      case 'f':
      case 'F':
        full = true;
        break;
      case 't':
        start_terminal = true;
        break;
      case 'R':
      case 'r': {
        auto pos = arg.arg_value.find("x");
        if (pos == std::string::npos) {
          mx::system_err << "MasterX argument error: use format WitthxHeight\n";
          mx::system_err.flush();
          exit(EXIT_FAILURE);
        }
        std::string left = arg.arg_value.substr(0, pos);
        std::string right = arg.arg_value.substr(pos + 1);
        window_width = atoi(left.c_str());
        window_height = atoi(right.c_str());
        resolution_override = true;
        mx::system_out << "MasterX System: setting resolution: "
                       << arg.arg_value << "\n";
      } break;
      }
    }
  } catch (const ArgException<std::string> &e) {
    mx::system_err << "Syntax Error: " << e.text() << "\n";
  }

#ifndef FOR_WASM
  const auto hasConfig = [](const std::string &directory) {
    auto *config = mx::openFile((directory + "/mx.cfg").c_str(), "rb");
    if (!config)
      return false;
    mx::closeFile(config);
    return true;
  };
  if (path.empty()) {
    const auto assets = (mx::desktopInstallRoot() / "assets").u8string();
    path.assign(assets.begin(), assets.end());
  } else if (!hasConfig(path) && hasConfig(path + "/assets")) {
    path += "/assets";
  }
  if (!hasConfig(path)) {
    mx::system_err << "MasterX System: Could not find mx.cfg under " << path
                   << ". Use --path to select the assets folder.\n";
    return EXIT_FAILURE;
  }
#endif
  if (!path.empty()) {
    mx::system_out << "MasterX System: path set to: " << path << '\n';
    cur_path = path;
  }

#ifdef MASTERX_LSC
  // Keep the desktop visible behind graphics windows opened by ls-c scripts.
  SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
#endif

#ifdef MASTERX_SDL3
  if (!SDL_Init(SDL_INIT_VIDEO)) {
#else
  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
#endif
    mx::system_err << "SDL_Init Error: " << SDL_GetError() << std::endl;
    return 1;
  }

#ifdef MASTERX_SDL3
  if (!TTF_Init()) {
#else
  if (TTF_Init() < 0) {
#endif
    mx::system_err << "Error initializing SDL_ttf: " << SDL_GetError() << "\n";
    SDL_Quit();
    return 1;
  }

#ifdef FOR_WASM
  atexit(quit);
#else
  // Shut SDL down before the process runs graphics-driver exit callbacks.
  struct SdlSession {
    ~SdlSession() { quit(); }
  } sdlSession;
#endif

  mx::mxApp app;
  p_app = &app;

  // Show the OS cursor: the system uses real SDL cursors (arrow / hand /
  // resize) rather than a software-drawn cursor texture.
  mx::showCursor();

  std::vector<std::unique_ptr<mx::Screen>> screen_obj;
  screens = &screen_obj;
  if (!app.init("MasterX System", window_width, window_height,
                !resolution_override)) {
#ifdef _WIN32
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "MasterX System",
                             "Could not start the renderer. MasterX requires "
                             "a graphics driver with OpenGL 3.0 support. "
                             "See error.log.txt for details.", nullptr);
#endif
    mx::system_err.flush();
    mx::system_out.flush();
    return EXIT_FAILURE;
  }
#ifdef MASTERX_SDL3
  SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
  SDL_SetEventFilter(routeDesktopEvent, app.win);
  SDL_StartTextInput(app.win);
#endif

#ifdef __EMSCRIPTEN__
  emscripten_set_fullscreenchange_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT,
                                           &app, EM_TRUE, onFullscreenChange);
  emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, &app, EM_TRUE,
                                 onCanvasResize);
#endif

  if (full) {
    app.set_fullscreen(app.win, true);
#ifdef MASTERX_SDL3
    SDL_SyncWindow(app.win);
#endif
    int width = 0, height = 0;
    SDL_GetWindowSize(app.win, &width, &height);
    if (width > 0 && height > 0)
      app.resize(width, height);
  }
  init(app, start_terminal);
  if (start_terminal) {
    setScreen(ID_DIM);
    if (screens != nullptr && static_cast<int>(screens->size()) > ID_DIM) {
      if (auto *dim = dynamic_cast<mx::Dimension *>((*screens)[ID_DIM].get())) {
        int terminalIndex = -1;
        for (size_t i = 0; i < dim->dimensions.size(); ++i) {
          if (auto *dc = dynamic_cast<mx::DimensionContainer *>(
                  dim->dimensions[i].get())) {
            if (dc->name == "Terminal") {
              terminalIndex = static_cast<int>(i);
              break;
            }
          }
        }
        if (terminalIndex >= 0) {
          dim->setCurrentDimension(terminalIndex);
          if (dim->system_bar) {
            dim->system_bar->activateDimension(terminalIndex);
          }
        }
      }
    }
  }
  app.active = true;
  mx::system_out << "MasterX System: Up and running @ " << curTime() << "\n";

#ifndef FOR_WASM
  while (app.active == true) {
    eventProc();
  }
#ifdef MASTERX_SDL3
  SDL_SetEventFilter(nullptr, nullptr);
  SDL_StopTextInput(app.win);
#endif
#else
  emscripten_set_main_loop(eventProc, 0, 1);
#endif
  return 0;
}
