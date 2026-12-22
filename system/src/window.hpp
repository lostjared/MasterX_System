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

extern std::string getPath(const std::string &name);
extern std::optional<std::string> get_current_directory();
enum { ID_LOAD = 0, ID_DIM };

namespace mx {

struct mxApp {
#ifdef MASTERX_LSC
  LsCDesktop scriptDesktop;
#endif
  SDL_Window *win;
  SDL_Renderer *ren;
  SDL_Texture *tex;
  bool init_ = false;
  bool active = false;
  mxApp() = default;
  ~mxApp();
  bool init(const std::string &name, int w, int h,
            bool use_config_resolution = false);
  void drawLoading();
  void release();
  int width = 0, height = 0;
  TTF_Font *font = 0;
  SDL_Texture *icon = 0;
  SDL_Texture *convertToStreamingTexture(SDL_Texture *originalTexture);
  void set_fullscreen(SDL_Window *window, bool fullscreen);
  void shutdown();
  bool full = false;
#ifdef _WIN32
  SDL_Rect windowedBounds{};
  bool windowedMaximized = false;
#endif
  void font_printText(TTF_Font *fnt, int x, int y, const std::string &text,
                      const SDL_Color col);
  void font_printText_Solid(TTF_Font *fnt, int x, int y,
                            const std::string &text, const SDL_Color col);
  void printText(int x, int y, const std::string &text, const SDL_Color col);
  void printText_Solid(int x, int y, const std::string &text,
                       const SDL_Color col);
  void resize(int w, int h);
  TTF_Font *loadFont(const std::string &font, int size);
  TTF_Font *tryLoadFont(const std::string &font, int size);
  void closeFont(TTF_Font *font);
  struct FontDeleter {
    mxApp *app;
    void operator()(TTF_Font *font) const { app->closeFont(font); }
  };
  using FontPtr = std::unique_ptr<TTF_Font, FontDeleter>;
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
  float wallpaperShaderSpeed = 1.0f;

private:
  std::unordered_map<TTF_Font *, int> liveFonts;
};

class Screen {
public:
  Screen() = default;
  virtual ~Screen() = default;
  virtual void draw(mx::mxApp &app) = 0;
  virtual bool event(mxApp &app, SDL_Event &e) = 0;
};
} // namespace mx

extern void setScreen(int screen);
extern SDL_Texture *loadTexture(mx::mxApp &app, const std::string &name);
extern SDL_Texture *loadTexture(mx::mxApp &app, const std::string &name, int &w,
                                int &h, bool key, SDL_Color color);
extern SDL_Texture *loadTexture(mx::mxApp &app, const std::string &name, int &w,
                                int &h);
#endif
