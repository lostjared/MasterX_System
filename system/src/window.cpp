#include "window.hpp"
#include "matrix.hpp"
#include <algorithm>
#include <charconv>
#include <stdexcept>
#include <string_view>

#ifdef _WIN32
#include <windows.h>
#include <shobjidl.h>
#ifndef MASTERX_SDL3
#include <SDL_syswm.h>
#endif
#endif

namespace mx {

namespace {

bool parseDimension(std::string_view text, int &dimension) {
  const auto end = text.data() + text.size();
  const auto result = std::from_chars(text.data(), end, dimension);
  return result.ec == std::errc{} && result.ptr == end && dimension > 0;
}

} // namespace

#ifdef _WIN32
namespace {

void updateTaskbarFullscreen(SDL_Window *window, bool fullscreen) {
#ifdef MASTERX_SDL3
  const auto hwnd = static_cast<HWND>(SDL_GetPointerProperty(
      SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
#else
  SDL_SysWMinfo info{};
  SDL_VERSION(&info.version);
  const auto hwnd = SDL_GetWindowWMInfo(window, &info) ? info.info.win.window : nullptr;
#endif
  if (!hwnd)
    return;

  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(com) && com != RPC_E_CHANGED_MODE)
    return;

  ITaskbarList2 *taskbar = nullptr;
  if (SUCCEEDED(CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER,
                                 IID_PPV_ARGS(&taskbar)))) {
    if (SUCCEEDED(taskbar->HrInit()))
      taskbar->MarkFullscreenWindow(hwnd, fullscreen ? TRUE : FALSE);
    taskbar->Release();
  }
  if (SUCCEEDED(com))
    CoUninitialize();
}

} // namespace
#endif

void mxApp::drawLoading() {
  // Draw the startup label without loading a font or image from disk.
  constexpr unsigned char glyphs[][7] = {
      {16, 16, 16, 16, 16, 16, 31}, // L
      { 0,  0, 14, 17, 17, 17, 14}, // o
      { 0,  0, 14,  1, 15, 17, 15}, // a
      { 1,  1, 15, 17, 17, 17, 15}, // d
      { 4,  0, 12,  4,  4,  4, 14}, // i
      { 0,  0, 22, 25, 17, 17, 17}, // n
      { 0,  0, 15, 17, 15,  1, 14}, // g
      { 0,  0,  0,  0,  0,  0,  0}, // space
      { 0,  0,  0,  0,  0,  0,  4}, // .
  };
  constexpr std::string_view label = "Loading ...";
  constexpr int glyphWidth = 5;
  constexpr int glyphHeight = 7;
  constexpr int advance = glyphWidth + 1;
  constexpr int labelWidth = static_cast<int>(label.size()) * advance - 1;
  const int scale = std::max(1, std::min({4, width / labelWidth, height / glyphHeight}));
  const int x = (width - labelWidth * scale) / 2;
  const int y = (height - glyphHeight * scale) / 2;

  SDL_SetRenderTarget(ren, nullptr);
  SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
  SDL_RenderClear(ren);
  SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
  constexpr std::string_view glyphCharacters = "Loading .";
  for (int i = 0; i < static_cast<int>(label.size()); ++i) {
    const auto &glyph = glyphs[glyphCharacters.find(label[i])];
    for (int row = 0; row < glyphHeight; ++row) {
      for (int col = 0; col < glyphWidth; ++col) {
        if (glyph[row] & (1 << (glyphWidth - 1 - col))) {
          const SDL_Rect pixel{x + (i * advance + col) * scale, y + row * scale, scale, scale};
          SDL_RenderFillRect(ren, &pixel);
        }
      }
    }
  }
  if (SDL_GetWindowFlags(win) & SDL_WINDOW_HIDDEN)
    SDL_ShowWindow(win);
  SDL_RenderPresent(ren);
  SDL_PumpEvents();
}

void mxApp::resize(int w, int h) {
  if (w == width && h == height)
    return;
  width = w;
  height = h;
  if (ren)
    ren->setLogicalSize(w, h);
  if (tex) {
    DestroyTexture(tex);
    tex = nullptr;
  }
  if (ren) {
    tex = ren->createTarget(w, h);
    if (tex == nullptr) {
      mx::system_err << "GLContext::createTarget failed\n";
      SDL_DestroyWindow(win);
      SDL_Quit();
      exit(EXIT_FAILURE);
    }
  }
}

bool mxApp::init(const std::string &name, int w, int h,
                 bool use_config_resolution) {

  config.loadFile(getPath("mx.cfg"));
  fontScalePercent = std::stoi(config.valueOr("desktop", "font_scale", "100"));
  wallpaperShadersEnabled = config.valueOr("desktop", "wallpaper_shaders", "on") == "on";
  randomWallpapersEnabled = config.valueOr("desktop", "random_wallpapers", "on") == "on";
  const auto shaderSpeed = config.valueOr("desktop", "wallpaper_shader_speed", "100");
  wallpaperShaderSpeed = 1.0f;
  for (const int percent : wallpaperShaderSpeedOptions) {
    if (shaderSpeed == std::to_string(percent)) {
      wallpaperShaderSpeed = percent / 100.0f;
      break;
    }
  }
  if (use_config_resolution) {
    const auto resolution = config.valueOr("desktop", "resolution");
    if (!resolution.empty()) {
      const std::string_view size = resolution;
      const auto separator = size.find('x');
      int width = 0, height = 0;
      if (separator != std::string_view::npos &&
          parseDimension(size.substr(0, separator), width) &&
          parseDimension(size.substr(separator + 1), height)) {
        w = width;
        h = height;
        mx::system_out << "MasterX System: setting resolution from mx.cfg: "
                       << resolution << '\n';
      } else {
        mx::system_err << "MasterX System: Invalid [desktop] resolution in mx.cfg: "
                       << resolution << ". Use WIDTHxHEIGHT.\n";
      }
    }
  }
  version = config.itemAtKey("app", "version").value;
  system_font = config.itemAtKey("fonts", "system").value;
  term_font = config.itemAtKey("fonts", "term").value;
  matrix_font = config.itemAtKey("fonts", "matrix").value;

  mx::system_out << "MasterX System v" << version << " Loading .... \n";
  mx::system_out << "(C) 2026 LostSideDead Software\n";

  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  const auto initRenderer = [&](int major, int minor, int profile) {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, profile);
#ifdef MASTERX_SDL3
    win = SDL_CreateWindow(name.c_str(), w, h,
                           SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL);
#else
    win = SDL_CreateWindow(
        name.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
        SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL);
#endif
    if (!win) {
      mx::system_err << "SDL_CreateWindow Error: " << SDL_GetError() << std::endl;
      return false;
    }

    ren = new mx::GLContext();
    if (ren->init(win))
      return true;
    delete ren;
    ren = nullptr;
    SDL_DestroyWindow(win);
    win = nullptr;
    return false;
  };

#ifdef _WIN32
  // A compatibility context also runs the built-in legacy shaders.
  const bool ready = initRenderer(3, 3, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY) ||
                     initRenderer(3, 0, 0);
#elif defined(__APPLE__)
  // The renderer uses legacy GLSL, which requires a compatibility context.
  const bool ready = initRenderer(2, 1, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY) ||
                     initRenderer(2, 1, 0);
#elif defined(MASTERX_LSC)
  const bool ready = initRenderer(3, 0, SDL_GL_CONTEXT_PROFILE_ES) ||
                     initRenderer(2, 0, SDL_GL_CONTEXT_PROFILE_ES);
#else
  const bool ready = initRenderer(2, 0, SDL_GL_CONTEXT_PROFILE_ES);
#endif
  if (!ready)
    return false;

  width = w;
  height = h;
  ren->setLogicalSize(width, height);
  drawLoading();

  tex = ren->createTarget(w, h);
  if (tex == nullptr) {
    mx::system_err << "GLContext::createTarget failed\n";
    delete ren;
    ren = nullptr;
    SDL_DestroyWindow(win);
    return false;
  }
  init_ = true;

  matrix_font_ = loadFont(matrix_font, 14);
  font = loadFont(system_font, 14);
  icon = loadTexture(*this, "images/xicon.bmp");
  SDL_Surface *ico = SDL_LoadBMP(getPath("images/xicon.bmp").c_str());
  SDL_SetWindowIcon(win, ico);
  SDL_FreeSurface(ico);
  mx::system_out << "MasterX: Initalized System Objects\n";
  return true;
}

SDL_Texture *mxApp::convertToStreamingTexture(SDL_Texture *originalTexture) {
  // Streaming textures aren't actually used in the GL backend.
  // Just return the original texture so callers that retain the
  // pointer keep working.
  return originalTexture;
}

void mxApp::release() {
  if (init_ == true) {
    releaseMatrix();
    mx::system_out << "MasterX: Releasing System Objects\n";
    if (icon) {
      DestroyTexture(icon);
      icon = nullptr;
    }
    if (tex) {
      DestroyTexture(tex);
      tex = nullptr;
    }
    if (ren) {
      delete ren;
      ren = nullptr;
    }
    SDL_DestroyWindow(win);
    init_ = false;
  }
}

void mxApp::shutdown() { active = false; }

void mxApp::set_fullscreen(SDL_Window *window, bool fullscreen) {
#if defined(_WIN32)
  if (fullscreen == full)
    return;

#ifdef MASTERX_SDL3
  constexpr bool windowed = true, borderless = false;
#else
  constexpr SDL_bool windowed = SDL_TRUE, borderless = SDL_FALSE;
#endif
  if (fullscreen) {
    SDL_Rect display{};
#ifdef MASTERX_SDL3
    const bool haveDisplay = SDL_GetDisplayBounds(SDL_GetDisplayForWindow(window), &display);
#else
    const bool haveDisplay = SDL_GetDisplayBounds(SDL_GetWindowDisplayIndex(window), &display) == 0;
#endif
    if (!haveDisplay || display.h <= 1) {
      system_err << "Could not locate the fullscreen display: " << SDL_GetError() << '\n';
      return;
    }

    windowedMaximized = (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) != 0;
    if (windowedMaximized) {
      SDL_RestoreWindow(window);
#ifdef MASTERX_SDL3
      SDL_SyncWindow(window);
#endif
    }
    SDL_GetWindowPosition(window, &windowedBounds.x, &windowedBounds.y);
    SDL_GetWindowSize(window, &windowedBounds.w, &windowedBounds.h);
    SDL_SetWindowBordered(window, borderless);
    SDL_SetWindowResizable(window, borderless);
    SDL_SetWindowPosition(window, display.x, display.y);
    // An exact monitor-sized OpenGL window can be promoted to exclusive
    // presentation by the driver. Leave one row for desktop composition.
    SDL_SetWindowSize(window, display.w, display.h - 1);
  } else {
    SDL_SetWindowBordered(window, windowed);
    SDL_SetWindowResizable(window, windowed);
    SDL_SetWindowSize(window, windowedBounds.w, windowedBounds.h);
    SDL_SetWindowPosition(window, windowedBounds.x, windowedBounds.y);
    if (windowedMaximized)
      SDL_MaximizeWindow(window);
  }
  updateTaskbarFullscreen(window, fullscreen);
#elif defined(MASTERX_SDL3)
  if (!SDL_SetWindowFullscreen(window, fullscreen)) {
    system_err << "Could not change fullscreen mode: " << SDL_GetError() << '\n';
    return;
  }
#else
  if (fullscreen) {
#ifdef __EMSCRIPTEN__
    SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
#else
    SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN);
#endif
  } else {
    SDL_SetWindowFullscreen(window, 0);
  }
#endif
  full = fullscreen;
}

void mxApp::font_printText(TTF_Font *font, int x, int y,
                           const std::string &text, const SDL_Color col) {
  SDL_Surface *surf = mx::blendedText(font, text.c_str(), col);
  if (!surf) {
    mx::system_err << "MasterX: System Font Render failed...\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  SDL_Texture *tex_ = SDL_CreateTextureFromSurface(ren, surf);
  if (!tex_) {
    mx::system_err << "MastesrX System: Could not create texture..\n";
    mx::system_err.flush();
    SDL_FreeSurface(surf);
    exit(EXIT_FAILURE);
  }
  SDL_Rect rc = {x, y, surf->w, surf->h};
  SDL_RenderCopy(ren, tex_, nullptr, &rc);
  SDL_FreeSurface(surf);
  SDL_DestroyTexture(tex_);
}
void mxApp::font_printText_Solid(TTF_Font *font, int x, int y,
                                 const std::string &text, const SDL_Color col) {
  SDL_Surface *surf = mx::solidText(font, text.c_str(), col);
  if (!surf) {
    mx::system_err << "MasterX: System Font Render failed...\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  SDL_Texture *tex_ = SDL_CreateTextureFromSurface(ren, surf);
  if (!tex_) {
    mx::system_err << "MastesrX System: Could not create texture..\n";
    mx::system_err.flush();
    SDL_FreeSurface(surf);
    exit(EXIT_FAILURE);
  }
  SDL_Rect rc = {x, y, surf->w, surf->h};
  SDL_RenderCopy(ren, tex_, nullptr, &rc);
  SDL_FreeSurface(surf);
  SDL_DestroyTexture(tex_);
}

void mxApp::printText(int x, int y, const std::string &text,
                      const SDL_Color col) {
  font_printText(font, x, y, text, col);
}

void mxApp::printText_Solid(int x, int y, const std::string &text,
                            const SDL_Color col) {
  font_printText_Solid(font, x, y, text, col);
}

TTF_Font *mxApp::tryLoadFont(const std::string &font, int size) {
  const int points = (size * fontScalePercent + 50) / 100;
  std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)> loaded(
      mx::openFont(getPath(font).c_str(), points), TTF_CloseFont);
  if (loaded)
    liveFonts.emplace(loaded.get(), size);
  return loaded.release();
}

TTF_Font *mxApp::loadFont(const std::string &font, int size) {
  TTF_Font *fnt = tryLoadFont(font, size);
  if (!fnt) {
    mx::system_err << "MasterX System: Error loading font..: " << getPath(font)
                   << "\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  return fnt;
}

void mxApp::closeFont(TTF_Font *loaded) {
  if (loaded) {
    liveFonts.erase(loaded);
    TTF_CloseFont(loaded);
  }
}

void mxApp::saveFontScale(int percent) {
  if (percent == fontScalePercent)
    return;

  const auto resizeFont = [](TTF_Font *loaded, int baseSize, int scale) {
    const int points = (baseSize * scale + 50) / 100;
#ifdef MASTERX_SDL3
    return TTF_SetFontSize(loaded, static_cast<float>(points));
#else
    return TTF_SetFontSize(loaded, points) == 0;
#endif
  };
  auto resized = liveFonts.begin();
  try {
    for (; resized != liveFonts.end(); ++resized) {
      if (!resizeFont(resized->first, resized->second, percent))
        throw std::runtime_error(std::string("Could not resize a desktop font: ") + SDL_GetError());
    }
    config.saveDesktopSetting("font_scale", std::to_string(percent));
  } catch (...) {
    for (auto it = liveFonts.begin(); it != resized; ++it) {
      if (!resizeFont(it->first, it->second, fontScalePercent))
        system_err << "MasterX: Could not restore a desktop font: " << SDL_GetError() << '\n';
    }
    throw;
  }
  fontScalePercent = percent;
  releaseMatrix();
}

mxApp::~mxApp() {
#ifdef MASTERX_LSC
  scriptDesktop.shutdown();
#endif
  release();
  closeFont(font);
  closeFont(matrix_font_);
}
} // namespace mx
