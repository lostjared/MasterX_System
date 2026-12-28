/**
 * @file dimension.hpp
 * @brief Declares dimension functionality for the MasterX project.
 */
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
class MasterPiece;
class Dimension;

/** @brief Owns the windows, wallpaper, and events for one desktop workspace. */
class DimensionContainer : public Screen {
public:
  friend class Dimension;
  friend class Window;
  std::string name = "Default";
  /** @brief Constructs a workspace container for the application. */
  DimensionContainer(mxApp &app);
  /** @brief Releases resources held by the dimension container object. */
  virtual ~DimensionContainer();
  /** @brief Initializes the object and its resources. */
  void init(SystemBar *sysbar, const std::string &name,
            SDL_Texture *wallpaperx);
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  std::vector<std::unique_ptr<Screen>> objects;
  std::vector<Window *> mini_win;
  /** @brief Sets active. */
  void setActive(bool a);
  /** @brief Sets startup windows. */
  void setStartupWindows(std::function<void()> create);
  /** @brief Reports whether active. */
  bool isActive() const;
  /** @brief Sets visible. */
  void setVisible(bool v);
  /** @brief Reports whether visible. */
  bool isVisible() const;
  /** @brief Hides dashboard icon. */
  void hideDashboardIcon() { dashboardIconHidden = true; }
  /** @brief Reports whether dashboard icon. */
  bool hasDashboardIcon() const { return !dashboardIconHidden; }
  /** @brief Replaces the workspace wallpaper texture. */
  void replaceWallpaper(SDL_Texture *texture, bool fromPool = false);
  /** @brief Sets random wallpaper. */
  void setRandomWallpaper(mxApp &app);
  /** @brief Chooses another wallpaper for this workspace. */
  void randomizeWallpaper(mxApp &app);
  /** @brief Exchanges the active and alternate wallpaper textures. */
  void swapWallpaper() noexcept;
  /** @brief Sets wallpaper shader. */
  void setWallpaperShader(unsigned int program, std::string shaderName = {});
  /**
   * @brief Accumulates shader time at the old speed before changing rates.
   * @param now SDL tick count in milliseconds, shared across workspaces.
   * @param speed Previous playback multiplier (1.0 for normal speed).
   */
  void updateWallpaperShaderClock(Uint64 now, float speed);
  /** @brief Returns wallpaper shader name. */
  const std::string &getWallpaperShaderName() const { return wallpaperShaderName; }
  /** @brief Destroys window. */
  void destroyWindow(Window *win);
  /** @brief Creates window. */
  Window *createWindow(mxApp &app);
  /** @brief Sets icon. */
  void setIcon(SDL_Texture *icon);
  SDL_Texture *wallpaper, *icon = nullptr;
  EventHandler events;
  /** @brief Sets matrix. */
  void setMatrix(mxApp &app, SDL_Texture *t, bool m);
  /** @brief Returns matrix. */
  bool getMatrix() const;
  /** @brief Sets dimension. */
  void setDimension(Dimension *d);
  SDL_Texture *matrix_tex = nullptr;
  Dimension *dim = nullptr;
  SDL_Rect icon_rect = {0};
  bool underline = false;
  SystemBar *system_bar = nullptr;
  /** @brief Updates the layout after a change in desktop dimensions. */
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
  double wallpaperShaderTime(Uint64 now, float speed) const;
  Uint64 wallpaperShaderClockTick = 0;
  double wallpaperShaderElapsed = 0.0;
  int mx = 0, my = 0;
};

class Terminal;
class TerminalTabs;
class Label;
class Button;
class Image;
class AsteroidsWindow;
class TetrisWindow;

/** @brief Manages desktop workspaces, dashboard navigation, and screen transitions. */
class Dimension : public Screen {
public:
  /** @brief Constructs the desktop dimension manager. */
  Dimension(mxApp &app);
  /** @brief Releases resources held by the dimension object. */
  virtual ~Dimension();
  /** @brief Creates dimension. */
  DimensionContainer *createDimension(mxApp &app, const std::string &name,
                                      bool active, bool visible,
                                      SDL_Texture *wallpaper,
                                      SDL_Texture *icon);
  /** @brief Sets current dimension. */
  void setCurrentDimension(int dim);
  /** @brief Returns current dimension. */
  int getCurrentDimension() const;
  /** @brief Returns the currently selected desktop workspace. */
  DimensionContainer *currentWorkspace();
  /** @brief Removes script dimension. */
  void removeScriptDimension(int index, int previous);
  /** @brief Closes empty dimensions. */
  void closeEmptyDimensions();
#ifdef MASTERX_LSC
  /** @brief Saves wallpaper list. */
  int saveWallpaperList(mxApp &app, const std::string &original,
                        const std::string &updated, const std::string &backgrounds);
  /** @brief Schedules a script to run in a terminal workspace. */
  void queueTerminalScript(std::filesystem::path path, std::vector<std::string> arguments,
                           TerminalScriptReport report = {}, std::filesystem::path directory = {});
#endif
#ifdef MASTERX_DESKTOP_LAUNCHERS
  /** @brief Launches an ls-C script in the bundled standalone interpreter. */
  void launchExternalScript(mxApp &app, const std::filesystem::path &program,
                            const std::filesystem::path &directory,
                            std::vector<std::string> arguments);
#endif
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Renders dash. */
  void drawDash(mxApp &app);
  /** @brief Returns dimension. */
  Screen *getDimension();
  /** @brief Returns dimension. */
  Screen *getDimension(int index);
  /** @brief Renders icon with text. */
  void drawIconWithText(bool underline, SDL_Renderer *renderer, TTF_Font *font,
                        const std::string &name, SDL_Texture *ico, const SDL_Rect &cell);
  /** @brief Renders icons. */
  void drawIcons(SDL_Renderer *renderer, TTF_Font *font, SDL_Texture *dicon,
                 int windowW, int windowH);
  /** @brief Updates the layout after a change in desktop dimensions. */
  void resizeEvent(int w, int h);

private:
  /** @brief Renders workspace. */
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
  /** @brief Sets random wallpapers. */
  void setRandomWallpapers(mxApp &app, bool enabled);
  /** @brief Chooses new wallpapers for the desktop workspaces. */
  void randomizeWallpapers(mxApp &app);
  DimensionContainer *welcome, *dash;
  DimensionContainer *about;
  DimensionContainer *term, *asteroid, *tetris;

public:
  std::vector<std::unique_ptr<Screen>> objects;
  std::vector<std::unique_ptr<Screen>> dimensions;
  SystemBar *system_bar = nullptr;

private:
#ifdef MASTERX_LSC
  /** @brief Sets dashboard wallpaper. */
  void setDashboardWallpaper(mxApp &app, const std::string &filename);
#ifndef _WIN32
  std::optional<std::future<std::string>> wallpaperSelection;
#endif
#endif
#ifdef MASTERX_DESKTOP_LAUNCHERS
  /** @brief Represents the application component. */
  struct Application {
    std::string name;
    std::filesystem::path program;
    std::filesystem::path directory;
    bool externalScript = false;
    bool restoreDimension = false;
    std::vector<std::string> arguments;
  };
  /** @brief Represents the desktop application component. */
  struct DesktopApplication : Application {
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> icon{nullptr, SDL_DestroyTexture};
    SDL_Rect hit{};
    bool hovered = false;
  };

#ifndef _WIN32
  std::vector<int> desktopChildren;
#endif
  std::vector<DesktopApplication> desktopApplications;
  /** @brief Reads a desktop launcher entry from configuration. */
  static std::optional<Application> configuredApplication(const ConfigFile &config,
                                                           const std::string &section);
  /** @brief Loads desktop applications. */
  void loadDesktopApplications(mxApp &app);
  /** @brief Loads launch menu. */
  void loadLaunchMenu(mxApp &app);
  /** @brief Launches application. */
  void launchApplication(mxApp &app, const Application &application);
#endif
  size_t desktopPage = 0;
  size_t desktopPageCount = 1;
  std::mt19937 shaderRandom{std::random_device{}()};
  /** @brief Creates welcome windows. */
  void createWelcomeWindows(mxApp &app);
  /** @brief Creates about windows. */
  void createAboutWindows(mxApp &app);
  /** @brief Creates terminal window. */
  void createTerminalWindow(mxApp &app);
  /** @brief Creates terminal window. */
  TerminalTabs *createTerminalWindow(mxApp &app, DimensionContainer *workspace);
  /** @brief Creates master piece window. */
  void createMasterPieceWindow(mxApp &app, DimensionContainer *workspace);
  /** @brief Creates asteroids window. */
  void createAsteroidsWindow(mxApp &app);
  /** @brief Creates tetris window. */
  void createTetrisWindow(mxApp &app);
  // System cursors used for the desktop. Hand is shown when hovering
  // an interactive element (icon/link); arrow is the default. These are
  // real OS cursors set via SDL_SetCursor, not drawn textures.
  SDL_Cursor *hand_cursor = nullptr;
  SDL_Cursor *reg_cursor = nullptr;
  int cursor_x = 0, cursor_y = 0;
  TerminalTabs *termtabs;
#ifdef MASTERX_LSC
  /** @brief Represents the queued script component. */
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
