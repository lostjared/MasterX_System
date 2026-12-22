/**
 * @file mx_item_views.hpp
 * @brief Declares mx item views functionality for the MasterX project.
 */
#pragma once

#include "mx_abstract_control.hpp"
#include <utility>

namespace mx {

/** @brief Displays a selectable collection of desktop items. */
class ItemView : public Control {
public:
  /** @brief Renders this object with the application renderer. */
  void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  bool event(mxApp &app, SDL_Event &event) override;
  /** @brief Sets window pos. */
  void setWindowPos(int, int) override {}
  /** @brief Returns the position and size of the control. */
  SDL_Rect geometry() const { return geometry_; }
  /** @brief Sets geometry. */
  void setGeometry(SDL_Rect geometry) { geometry_ = geometry; }
  /** @brief Clears the stored contents or current drawing target. */
  void clear();
  /** @brief Selects ed. */
  int selected() const { return selected_; }
  /** @brief Changes the currently selected item. */
  void select(int item);
  /** @brief Sets text. */
  void setText(int item, std::string text);
  /** @brief Clears keyboard focus. */
  void clearKeyboardFocus() { keyboardFocused_ = false; }
  /** @brief Reports whether keyboard focus. */
  bool hasKeyboardFocus() const { return keyboardFocused_; }
  /** @brief Reports whether this object is currently active. */
  int activated() const { return activated_; }
  /** @brief Sets activate callback. */
  void setActivateCallback(EventCallback callback) { activateCallback_ = std::move(callback); }

protected:
  /** @brief Constructs a scrollable view of desktop items. */
  ItemView(Window &window, SDL_Rect geometry, bool tree);
  /** @brief Appends data to the existing buffer without replacing its contents. */
  int append(int parent, std::string text);
  /** @brief Reports whether expanded. */
  bool isExpanded(int item) const;
  /** @brief Expands the selected item to show its children. */
  void expand(int item, bool expanded);

private:
  /** @brief Represents the item component. */
  struct Item {
    std::string text;
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> label{nullptr, SDL_DestroyTexture};
    int parent = 0;
    int firstChild = 0;
    int lastChild = 0;
    int nextSibling = 0;
    int depth = 0;
    bool expanded = false;
  };

  /** @brief Represents the layout component. */
  struct Layout {
    SDL_Rect frame, content, track, thumb;
    int page = 0;
    int rowHeight = 0;
    int maxFirst = 0;
  };

  /** @brief Checks item. */
  void checkItem(int item, bool allowRoot = false) const;
  /** @brief Updates rows. */
  void updateRows();
  /** @brief Calculates positions and sizes for child controls. */
  Layout layout(const mxApp &app);
  /** @brief Renders row. */
  void drawRow(mxApp &app, int item, const SDL_Rect &row);
  /** @brief Returns the horizontal position of the disclosure indicator. */
  int disclosureX(const SDL_Rect &row, const Item &item) const;
  /** @brief Notifies listeners that the selected item changed. */
  void notifySelection(mxApp &app, SDL_Event &event, int previous);
  /** @brief Responds when the window becomes active. */
  void activate(mxApp &app, SDL_Event &event);
  /** @brief Processes keyboard input for this control. */
  bool keyEvent(mxApp &app, SDL_Event &event, const Layout &layout);

  SDL_Rect geometry_;
  bool tree_;
  std::vector<Item> items_{1};
  std::vector<int> rows_;
  int selected_ = 0;
  int activated_ = 0;
  EventCallback activateCallback_;
  int first_ = 0;
  int thumbOffset_ = -1;
  bool rowsDirty_ = false;
  bool revealSelection_ = false;
  bool keyboardFocused_ = false;
};

/** @brief Displays a selectable list of entries. */
class ListBox final : public ItemView {
public:
  /** @brief Constructs a selectable list control. */
  ListBox(Window &window, SDL_Rect geometry) : ItemView(window, geometry, false) {}
  /** @brief Adds item. */
  int addItem(std::string text);
};

/** @brief Displays nested items with expandable branches. */
class TreeView final : public ItemView {
public:
  /** @brief Constructs a hierarchical item view. */
  TreeView(Window &window, SDL_Rect geometry) : ItemView(window, geometry, true) {}
  /** @brief Adds node. */
  int addNode(int parent, std::string text);
  using ItemView::expand;
  using ItemView::isExpanded;
};

} // namespace mx
