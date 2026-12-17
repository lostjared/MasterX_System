#ifndef _MXSYSTEM_BAR_H_
#define _MXSYSTEM_BAR_H_

#include "window.hpp"
#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace mx {
class MenuBar {
public:
  MenuBar(mxApp &app);
  ~MenuBar();
  void draw(mxApp &app);
  bool menuOpen = false;
  SDL_Rect bounds(const mxApp &app) const;
  int itemClicked(const mxApp &app, const SDL_Point &point) const;

private:
  friend class SystemBar;
  struct Entry {
    std::string label;
    std::function<void(mxApp &)> launch;
  };
  int visibleRows(const SDL_Rect &panel) const;
  int firstVisible(const SDL_Rect &panel) const;
  std::vector<Entry> entries;
  mutable int labelWidth = -1;
  int offset = 0;
  TTF_Font *font = 0;
};

class Window;

class SystemBar : public Screen {
public:
  SystemBar(mxApp &app);
  virtual ~SystemBar();
  virtual void draw(mxApp &app) override;
  virtual bool event(mxApp &app, SDL_Event &e) override;
  void setDimensions(std::vector<std::unique_ptr<Screen>> *dim);
  void setCurrentDimension(int dim, std::optional<bool> rotateLeft = std::nullopt);
  int getCurrentDimension() const;
  std::optional<bool> rotationLeftOverride() const { return requestedRotationLeft; }
  void activateDimension(int dim);
  void deactivateDimension(int dim);
  void closeDimension(int dim);
  bool empty() const;
  void addMinimizedWindow(Window *win);
  void addLaunchItem(std::string label, std::function<void(mxApp &)> launch);
  void loadDimension(int id);
  void restoreWindow(Window *window);
  friend class Window;

private:
  struct DimensionButton {
    int dimension;
    SDL_Rect bounds;
    SDL_Rect close;
  };
  struct Layout {
    SDL_Rect bar{};
    SDL_Rect launch{};
    SDL_Rect leftArrow{};
    SDL_Rect rightArrow{};
    std::vector<DimensionButton> buttons;
    bool canScrollLeft = false;
    bool canScrollRight = false;
  };
  Layout layoutFor(const mxApp &app);
  SDL_Rect minimizedMenuBounds(const Layout &layout) const;
  void drawDimensions(mxApp &app, const Layout &layout);
  void drawMinimizedMenu(mxApp &app, const SDL_Rect &panel);

  bool showMinimizedMenu = false;
  int yPos = 0;
  bool animationComplete = false;
  TTF_Font *font = 0;
  std::vector<std::unique_ptr<Screen>> *dimensions = nullptr;
  std::unique_ptr<MenuBar> menu;
  int cur_dim = 0;
  std::vector<int> dimensionHistory{0};
  std::optional<bool> requestedRotationLeft;
  SDL_Point pointer{-1, -1};
  size_t bar_offset = 0;
  std::vector<int> activeDimensionsStack;
};
} // namespace mx

#endif
