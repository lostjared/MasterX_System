#ifndef _DIMENSION_H
#define _DIMENSION_H

#include "cfg.hpp"
#include "mx_event.hpp"
#include "mx_menu.hpp"
#include "window.hpp"
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>
#if defined(MASTERX_DESKTOP_LAUNCHERS) || defined(MASTERX_LSC)
#include <filesystem>
#endif
#ifdef MASTERX_LSC
#include <deque>
#endif

namespace mx {

extern bool cursor_shown;
// Set true by any handler that explicitly chose the OS cursor for the
// current SDL_MOUSEMOTION event. If still false at the end of motion
// dispatch, Dimension falls back to the default arrow so the cursor
// never gets stuck (e.g. as a resize cursor after leaving a window edge).
extern bool cursor_handled;

class Window;
class SystemBar;
class MenuBar;
class MasterPiece;
class Dimension;

class DimensionContainer : public Screen {
public:
  friend class Dimension;
  friend class Window;
  std::string name = "Default";
  DimensionContainer(mxApp &app);
  virtual ~DimensionContainer();
  void init(SystemBar *sysbar, const std::string &name,
            SDL_Texture *wallpaperx);
  virtual void draw(mxApp &app) override;
  virtual bool event(mxApp &app, SDL_Event &e) override;
  std::vector<std::unique_ptr<Screen>> objects;
  std::vector<Window *> mini_win;
  void setActive(bool a);
  void setStartupWindows(std::function<void()> create);
  bool isActive() const;
  void setVisible(bool v);
  bool isVisible() const;
  void hideDashboardIcon() { dashboardIconHidden = true; }
  bool hasDashboardIcon() const { return !dashboardIconHidden; }
  void replaceWallpaper(SDL_Texture *texture, bool fromPool = false);
  void setRandomWallpaper(mxApp &app);
  void randomizeWallpaper(mxApp &app);
  void swapWallpaper() noexcept;
  void setWallpaperShader(unsigned int program, std::string shaderName = {});
  const std::string &getWallpaperShaderName() const { return wallpaperShaderName; }
  void destroyWindow(Window *win);
  Window *createWindow(mxApp &app);
  void setIcon(SDL_Texture *icon);
  SDL_Texture *wallpaper, *icon = nullptr;
  EventHandler events;
  void setMatrix(mxApp &app, SDL_Texture *t, bool m);
  bool getMatrix() const;
  void setDimension(Dimension *d);
  SDL_Texture *matrix_tex = nullptr;
  Dimension *dim = nullptr;
  SDL_Rect icon_rect = {0};
  bool underline = false;
  SystemBar *system_bar;
  void resizeEvent(int w, int h);

private:
  std::function<void()> createStartupWindows;
  bool restartOnOpen = false;
  bool checkWindowsAfterClose = false;
  bool hasBeenPresented = false;
  bool active = false;
  bool visible = false;
  bool dashboardIconHidden = false;
  bool matrix_on = false;
  bool matrixOverWallpaper = false;
  SDL_Texture *alternateWallpaper = nullptr;
  bool wallpaperFromPool = false;
  bool alternateWallpaperFromPool = false;
  unsigned int wallpaperShader = 0;
  std::string wallpaperShaderName;
  Uint64 wallpaperShaderStarted = 0;
  int mx = 0, my = 0;
};

class Terminal;
class TerminalTabs;
class Label;
class Button;
class Image;
class AsteroidsWindow;
class TetrisWindow;

class Dimension : public Screen {
public:
  Dimension(mxApp &app);
  virtual ~Dimension();
  DimensionContainer *createDimension(mxApp &app, const std::string &name,
                                      bool active, bool visible,
                                      SDL_Texture *wallpaper,
                                      SDL_Texture *icon);
  void setCurrentDimension(int dim);
  int getCurrentDimension() const;
  DimensionContainer *currentWorkspace();
  void removeScriptDimension(int index, int previous);
  void closeEmptyDimensions();
#ifdef MASTERX_LSC
  int saveWallpaperList(mxApp &app, const std::string &original,
                        const std::string &updated, const std::string &backgrounds);
  void queueTerminalScript(std::filesystem::path path, std::vector<std::string> arguments,
                           TerminalScriptReport report = {}, std::filesystem::path directory = {});
#endif
  virtual void draw(mxApp &app) override;
  virtual bool event(mxApp &app, SDL_Event &e) override;
  void drawDash(mxApp &app);
  Screen *getDimension();
  Screen *getDimension(int index);
  void drawIconWithText(bool underline, SDL_Renderer *renderer, TTF_Font *font,
                        const std::string &name, SDL_Texture *ico, const SDL_Rect &cell);
  void drawIcons(SDL_Renderer *renderer, TTF_Font *font, SDL_Texture *dicon,
                 int windowW, int windowH);
  void resizeEvent(int w, int h);

private:
  void drawWorkspace(mxApp &app, int current);
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> workspace{nullptr, SDL_DestroyTexture};
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> outgoingWorkspace{nullptr, SDL_DestroyTexture};
  int drawnDimension = -1;
  std::string lastWallpaperShaderLog;
  TickCount transitionStart = 0;
  bool rotateLeft = true;
  const bool rotateDimensions;
  Menu dashboardMenu;
  SDL_Texture *matrix_texture = nullptr;
  void setRandomWallpapers(mxApp &app, bool enabled);
  void randomizeWallpapers(mxApp &app);
  DimensionContainer *welcome, *dash;
  DimensionContainer *about;
  DimensionContainer *term, *asteroid, *tetris;

public:
  std::vector<std::unique_ptr<Screen>> objects;
  std::vector<std::unique_ptr<Screen>> dimensions;
  SystemBar *system_bar;

private:
#ifdef MASTERX_LSC
  void setDashboardWallpaper(mxApp &app, const std::string &filename);
#ifndef _WIN32
  std::optional<std::future<std::string>> wallpaperSelection;
#endif
#endif
#ifdef MASTERX_DESKTOP_LAUNCHERS
  struct Application {
    std::string name;
    std::filesystem::path program;
    std::filesystem::path directory;
    bool externalScript = false;
    bool restoreDimension = false;
  };
  struct DesktopApplication : Application {
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> icon{nullptr, SDL_DestroyTexture};
    SDL_Rect hit{};
    bool hovered = false;
  };

#ifndef _WIN32
  std::vector<int> desktopChildren;
#endif
  std::vector<DesktopApplication> desktopApplications;
  static std::optional<Application> configuredApplication(const ConfigFile &config,
                                                           const std::string &section);
  void loadDesktopApplications(mxApp &app);
  void loadLaunchMenu();
  void launchApplication(mxApp &app, const Application &application);
#endif
  size_t desktopPage = 0;
  size_t desktopPageCount = 1;
  std::mt19937 shaderRandom{std::random_device{}()};
  void createWelcomeWindows(mxApp &app);
  void createAboutWindows(mxApp &app);
  void createTerminalWindow(mxApp &app);
  TerminalTabs *createTerminalWindow(mxApp &app, DimensionContainer *workspace);
  void createMasterPieceWindow(mxApp &app, DimensionContainer *workspace);
  void createAsteroidsWindow(mxApp &app);
  void createTetrisWindow(mxApp &app);
  // System cursors used for the desktop. Hand is shown when hovering
  // an interactive element (icon/link); arrow is the default. These are
  // real OS cursors set via SDL_SetCursor, not drawn textures.
  SDL_Cursor *hand_cursor = nullptr;
  SDL_Cursor *reg_cursor = nullptr;
  int cursor_x = 0, cursor_y = 0;
  TerminalTabs *termtabs;
#ifdef MASTERX_LSC
  struct QueuedScript {
    std::filesystem::path path;
    std::vector<std::string> arguments;
    TerminalScriptReport report;
    std::filesystem::path directory;
  };
  std::deque<QueuedScript> terminalScripts;
#endif
};

} // namespace mx

#endif
