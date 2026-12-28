/**
 * @file window.hpp
 * @brief Declares window functionality for the MasterX project.
 */
#ifndef __WINDOW_H__
#define __WINDOW_H__

#include "sdl_compat.hpp"

#include "gl_context.hpp"
#include "mx_render_compat.hpp"

#include "cfg.hpp"
#include "tee_stream.hpp"
#ifdef MASTERX_LSC
#include "ls_c_desktop.hpp"
#endif
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

/** @brief Returns path. */
extern std::string getPath(const std::string &name);
/** @brief Returns current directory. */
extern std::optional<std::string> get_current_directory();
enum { ID_LOAD = 0, ID_DIM };

namespace mx {

/** @brief Owns SDL windows, rendering resources, fonts, and desktop configuration. */
struct mxApp {
#ifdef MASTERX_LSC
  LsCDesktop scriptDesktop;
#endif
  SDL_Window *win = nullptr;
  SDL_Renderer *ren = nullptr;
  SDL_Texture *tex = nullptr;
  bool init_ = false;
  bool active = false;
  /** @brief Constructs the SDL application state. */
  mxApp() = default;
  /** @brief Releases resources held by the mx app object. */
  ~mxApp();
  /** @brief Initializes the object and its resources. */
  bool init(const std::string &name, int w, int h,
            bool use_config_resolution = false);
  /** @brief Renders loading. */
  void drawLoading();
  /** @brief Releases resources owned by the object. */
  void release();
  int width = 0, height = 0;
  TTF_Font *font = 0;
  SDL_Texture *icon = 0;
  /** @brief Converts to streaming texture. */
  SDL_Texture *convertToStreamingTexture(SDL_Texture *originalTexture);
  /** @brief Sets fullscreen. */
  void set_fullscreen(SDL_Window *window, bool fullscreen);
  /** @brief Shuts down the object and releases its resources. */
  void shutdown();
  bool full = false;
#ifdef _WIN32
  SDL_Rect windowedBounds{};
  bool windowedMaximized = false;
#endif
  /** @brief Renders blended text with the specified font, position, and color. */
  void font_printText(TTF_Font *fnt, int x, int y, const std::string &text,
                      const SDL_Color col);
  /** @brief Renders solid text with the specified font, position, and color. */
  void font_printText_Solid(TTF_Font *fnt, int x, int y,
                            const std::string &text, const SDL_Color col);
  /** @brief Prints text. */
  void printText(int x, int y, const std::string &text, const SDL_Color col);
  /** @brief Prints text solid. */
  void printText_Solid(int x, int y, const std::string &text,
                       const SDL_Color col);
  /** @brief Updates the object to the requested size. */
  void resize(int w, int h);
  /** @brief Loads font. */
  TTF_Font *loadFont(const std::string &font, int size);
  /** @brief Attempts to load a font and returns null if it cannot be opened. */
  TTF_Font *tryLoadFont(const std::string &font, int size);
  /** @brief Closes font. */
  void closeFont(TTF_Font *font);
  /** @brief Represents the font deleter component. */
  struct FontDeleter {
    mxApp *app;
    /** @brief Implements operator for this type. */
    void operator()(TTF_Font *font) const { app->closeFont(font); }
  };
  using FontPtr = std::unique_ptr<TTF_Font, FontDeleter>;
  /** @brief Saves font scale. */
  void saveFontScale(int percent);
  int fontScalePercent = 100;
  ConfigFile config;
  std::string version;
  std::string system_font;
  std::string term_font;
  std::string matrix_font;
  TTF_Font *matrix_font_ = nullptr;
  bool matrix_mode = false;
  bool wallpaperShadersEnabled = true;
  bool randomWallpapersEnabled = true;
  static constexpr int wallpaperShaderSpeedOptions[] = {10, 50, 100, 200, 300, 400};
  float wallpaperShaderSpeed = 1.0f;

private:
  std::unordered_map<TTF_Font *, int> liveFonts;
};

/** @brief Defines the drawing and event interface for desktop screens. */
class Screen {
public:
  /** @brief Constructs the base object used for drawable desktop screens. */
  Screen() = default;
  /** @brief Releases resources held by the screen object. */
  virtual ~Screen() = default;
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mx::mxApp &app) = 0;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) = 0;
};
} // namespace mx

/** @brief Sets screen. */
extern void setScreen(int screen);
/** @brief Loads texture. */
extern SDL_Texture *loadTexture(mx::mxApp &app, const std::string &name);
/** @brief Loads texture. */
extern SDL_Texture *loadTexture(mx::mxApp &app, const std::string &name, int &w,
                                int &h, bool key, SDL_Color color);
/** @brief Loads texture. */
extern SDL_Texture *loadTexture(mx::mxApp &app, const std::string &name, int &w,
                                int &h);
#endif
