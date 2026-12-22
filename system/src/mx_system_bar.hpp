/**
 * @file mx_system_bar.hpp
 * @brief Declares mx system bar functionality for the MasterX project.
 */
#ifndef _MXSYSTEM_BAR_H_
#define _MXSYSTEM_BAR_H_

#include "window.hpp"
#include "mx_menu.hpp"
#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace mx {
class Window;

/** @brief Displays desktop navigation, window controls, and application launchers. */
class SystemBar : public Screen {
public:
  /** @brief Constructs the desktop taskbar and launch menu. */
  SystemBar(mxApp &app);
  /** @brief Releases resources held by the system bar object. */
  virtual ~SystemBar();
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Sets dimensions. */
  void setDimensions(std::vector<std::unique_ptr<Screen>> *dim);
  /** @brief Sets current dimension. */
  void setCurrentDimension(int dim, std::optional<bool> rotateLeft = std::nullopt);
  /** @brief Returns current dimension. */
  int getCurrentDimension() const;
  /** @brief Returns the configured left-rotation setting. */
  std::optional<bool> rotationLeftOverride() const { return requestedRotationLeft; }
  /** @brief Makes the specified desktop dimension active. */
  void activateDimension(int dim);
  /** @brief Deactivates the specified desktop dimension. */
  void deactivateDimension(int dim);
  /** @brief Closes dimension. */
  void closeDimension(int dim);
  /** @brief Reports whether the collection contains any entries. */
  bool empty() const;
  /** @brief Adds minimized window. */
  void addMinimizedWindow(Window *win);
  /** @brief Adds launch item. */
  void addLaunchItem(const std::string &category, const std::string &label,
                     SDL_Texture *icon, std::function<void(mxApp &)> launch);
  /** @brief Loads dimension. */
  void loadDimension(int id);
  /** @brief Restores a minimized or maximized window to its prior bounds. */
  void restoreWindow(Window *window);
  friend class Window;

private:
  /** @brief Represents the dimension button component. */
  struct DimensionButton {
    int dimension;
    SDL_Rect bounds;
    SDL_Rect close;
  };
  /** @brief Represents the layout component. */
  struct Layout {
    SDL_Rect bar{};
    SDL_Rect launch{};
    SDL_Rect leftArrow{};
    SDL_Rect rightArrow{};
    std::vector<DimensionButton> buttons;
    bool canScrollLeft = false;
    bool canScrollRight = false;
  };
  /** @brief Calculates the layout for the requested dimensions. */
  Layout layoutFor(const mxApp &app);
  /** @brief Returns the menu bounds used while the window is minimized. */
  SDL_Rect minimizedMenuBounds(const Layout &layout) const;
  /** @brief Renders dimensions. */
  void drawDimensions(mxApp &app, const Layout &layout);
  /** @brief Renders minimized menu. */
  void drawMinimizedMenu(mxApp &app, const SDL_Rect &panel);

  bool showMinimizedMenu = false;
  int yPos = 0;
  bool animationComplete = false;
  mxApp::FontPtr font;
  mxApp::FontPtr launchFont;
  std::vector<std::unique_ptr<Screen>> *dimensions = nullptr;
  Menu launchMenu;
  int cur_dim = 0;
  std::vector<int> dimensionHistory{0};
  std::optional<bool> requestedRotationLeft;
  SDL_Point pointer{-1, -1};
  size_t bar_offset = 0;
  std::vector<int> activeDimensionsStack;
};
} // namespace mx

#endif
