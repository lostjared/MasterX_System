#pragma once

#include "mx_abstract_control.hpp"
#include <utility>

namespace mx {

class ItemView : public Control {
public:
  void draw(mxApp &app) override;
  bool event(mxApp &app, SDL_Event &event) override;
  void setWindowPos(int, int) override {}
  SDL_Rect geometry() const { return geometry_; }
  void setGeometry(SDL_Rect geometry) { geometry_ = geometry; }
  void clear();
  int selected() const { return selected_; }
  void select(int item);
  void setText(int item, std::string text);
  void clearKeyboardFocus() { keyboardFocused_ = false; }
  bool hasKeyboardFocus() const { return keyboardFocused_; }
  int activated() const { return activated_; }
  void setActivateCallback(EventCallback callback) { activateCallback_ = std::move(callback); }

protected:
  ItemView(Window &window, SDL_Rect geometry, bool tree);
  int append(int parent, std::string text);
  bool isExpanded(int item) const;
  void expand(int item, bool expanded);

private:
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

  struct Layout {
    SDL_Rect frame, content, track, thumb;
    int page = 0;
    int rowHeight = 0;
    int maxFirst = 0;
  };

  void checkItem(int item, bool allowRoot = false) const;
  void updateRows();
  Layout layout(const mxApp &app);
  void drawRow(mxApp &app, int item, const SDL_Rect &row);
  int disclosureX(const SDL_Rect &row, const Item &item) const;
  void notifySelection(mxApp &app, SDL_Event &event, int previous);
  void activate(mxApp &app, SDL_Event &event);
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

class ListBox final : public ItemView {
public:
  ListBox(Window &window, SDL_Rect geometry) : ItemView(window, geometry, false) {}
  int addItem(std::string text);
};

class TreeView final : public ItemView {
public:
  TreeView(Window &window, SDL_Rect geometry) : ItemView(window, geometry, true) {}
  int addNode(int parent, std::string text);
  using ItemView::expand;
  using ItemView::isExpanded;
};

} // namespace mx
