/**
 * @file mx_window.hpp
 * @brief Declares mx window functionality for the MasterX project.
 */
#ifndef __MX_WINDOW_H_
#define __MX_WINDOW_H_

#include "mx_menu.hpp"
#include "window.hpp"
#include <string>
#include <vector>
namespace mx {

// Height of the window title bar in pixels. Shared with controls and
// terminal windows so every file uses the same authoritative value.
inline constexpr int kTitleBarHeight = 30;

class Control;
class SystemBar;
class DimensionContainer;

/** @brief Base class for movable desktop windows and their child controls.
 * Owns its controls and manages geometry, visibility, and close requests
 * within a DimensionContainer.
 */
class Window : public Screen {
public:
  friend class SystemBar;
  friend class DimensionContainer;
  /** @brief Constructs a desktop window associated with the application. */
  Window(mxApp &app);
  /** @brief Releases resources held by the window object. */
  virtual ~Window();
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Responds when the window is minimized, maximized, or closed. */
  virtual void stateChanged(bool min, bool max, bool close) {}
  /** @brief Responds when the window becomes active. */
  virtual void activate() {}
  /** @brief Allows a window to handle a close request before destruction. */
  virtual bool interceptClose() { return false; }
  /** @brief Reports whether modal. */
  virtual bool isModal() const { return false; }
  /** @brief Updates the layout after a screen resize. */
  virtual void screenResize(int w, int h);
  /** @brief Sets the title, workspace, and initial bounds.
   * @param dim Workspace that manages this window.
   * @param name Title shown in the window chrome.
   * @param x Initial horizontal position in desktop coordinates.
   * @param y Initial vertical position, clamped below the menu bar.
   * @param w Initial width in pixels.
   * @param h Initial height in pixels.
   */
  void create(DimensionContainer *dim, const std::string &name, const int x,
              const int y, const int w, const int h);
  /** @brief Requests removal of this window from its workspace. */
  void destroyWindow();
  /** @brief Runs the close hook, hides the window, and removes it when configured. */
  void requestClose();
  /** @brief Controls whether the window is removed after closing. */
  void removeAtClose(bool b);
  /** @brief Changes whether the window is shown. */
  void show(bool b);
  /** @brief Changes the minimized state of the window. */
  void minimize(bool m);
  /** @brief Changes the maximized state of the window. */
  void maximize(bool m);
  /** @brief Writes the window bounds to the supplied rectangle. */
  void getRect(SDL_Rect &rc);
  /** @brief Writes the drawable bounds to the supplied rectangle. */
  void getDrawRect(SDL_Rect &rc);
  /** @brief Sets rect. */
  void setRect(const SDL_Rect &rc);
  /** @brief Returns the most recently added child control, or null when empty. */
  Control *getControl();
  /** @brief Returns the child at @p index, or null when out of range. */
  Control *getControl(int index);
  /** @brief Reports whether visible. */
  bool isVisible() const;
  /** @brief Reports whether this window should be drawn. */
  bool isDraw() const;
  /** @brief Reports whether the window needs to be redrawn. */
  bool reload() const;
  /** @brief Sets reload. */
  void setReload(bool r);
  /** @brief Sets can resize. */
  void setCanResize(bool r);
  /** @brief Sets opacity. */
  void setOpacity(Uint8 opacity) { opacity_ = opacity; }
  /** @brief Returns the window opacity value. */
  Uint8 opacity() const { return opacity_; }
  /** @brief Sets minimum size. */
  void setMinimumSize(int width, int height);
  /** @brief Reports whether resize. */
  bool canResize() const;
  /** @brief Reports whether maximized. */
  bool isMaximized() const { return maximized; }
  /** @brief Sets system bar. */
  void setSystemBar(SystemBar *s);
  /** @brief Renders menubar. */
  void drawMenubar(mxApp &app);
  /** @brief Reports whether point inside. */
  bool isPointInside(int x, int y);
  /** @brief Sets icon. */
  void setIcon(SDL_Texture *icon);
  SystemBar *systemBar = nullptr;
  DimensionContainer *dim = nullptr;
  bool minimized = false;
  bool dragging = false;

protected:
  /** @brief Renders window. */
  void drawWindow(mxApp &app, bool fillClient);

private:
  // Edge-drag resize state (active only when canResize() is true).
  // resizeEdges_ is a bitmask of (1=left, 2=right, 4=top, 8=bottom).
  int resizeEdges_ = 0;
  int resizeStartX_ = 0, resizeStartY_ = 0;
  int resizeStartW_ = 0, resizeStartH_ = 0;
  int resizeMouseX_ = 0, resizeMouseY_ = 0;
  bool resizing_ = false;
  static constexpr int kResizeBorder = 6;
  static constexpr int kMinW = 160;
  static constexpr int kMinH = 80;
  int minWidth = kMinW;
  int minHeight = kMinH;
  /** @brief Identifies the window edges under the pointer for resizing. */
  int hitTestEdges(int mx, int my) const;
  /** @brief Applies edge cursor. */
  void applyEdgeCursor(int edges) const;
  const mxApp &windowApp_;
  int x, y, w, h;
  int dim_w = 0, dim_h = 0;
  bool shown = false;
  bool remove_on = false;
  bool maximized = false;
  int dragOffsetX = 0, dragOffsetY = 0;
  int oldX = 0, oldY = 0, oldW = 0, oldH = 0;
  bool is_visible = true;
  bool reload_window = false;
  bool can_resize = false;
  Uint8 opacity_ = 255;
  bool isMinimizing = false;
  int minTargetX = 0, minTargetY = 0;
  int minTargetW = 0, minTargetH = 0;
  int minAnimationStep = 1;
  int restoreTotalFrames = 12;
  int restoreFrame = 0;
  int restoreStartX = 0, restoreStartY = 0;
  int restoreStartW = 0, restoreStartH = 0;
  /** @brief Toggles maximize. */
  void toggleMaximize(mxApp &app);
  TickCount lastMaxToggleTicks_ = 0;
  int originalX;
  int originalY;
  int originalWidth;
  int originalHeight;
  bool isRestoring = false;
  int restoreTargetX;
  int restoreTargetY;
  int restoreTargetW;
  int restoreTargetH;
  int orig_x = 0, orig_y = 0;

public:
  SDL_Texture *icon = nullptr;
  std::vector<std::unique_ptr<Control>> children;
  SDL_Rect minimizeButton, closeButton, maximizeButton;
  bool minimizeHovered, closeHovered, maximizeHovered;
  std::string title = "Window";
  Menu menu;
};

} // namespace mx

#endif
