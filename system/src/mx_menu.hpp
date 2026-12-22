#ifndef __MX_MENU_H___
#define __MX_MENU_H___

#include "mx_controls.hpp"

namespace mx {

using menuCallback = std::function<bool(mxApp &, Window *, SDL_Event &)>;

template <typename F> struct Menu_Item {
  std::string text;
  SDL_Rect item_rect = {0};
  F callback;
  bool visible = false;
  bool enabled = false;
  bool underline = false;
  int icon = -1;
  SDL_Texture *borrowedIcon = nullptr; // Owned by the caller.
  std::vector<Menu_Item<F>> children;
  Menu_Item()
      : text{}, callback{nullptr}, visible{false}, enabled{true}, icon{-1} {}
  ~Menu_Item() {}
};

using MenuItems = std::vector<Menu_Item<menuCallback>>;

struct Menu_Header {
  std::string text;
  SDL_Rect header_rect = {0};
  SDL_Rect text_rect = {0};
  bool enabled = true;
  bool visible = false;
  bool window_menu = false;
  bool is_messagebox = false;
  bool underline = false;
  Menu_Header();
  ~Menu_Header();
  MenuItems items;
};

Menu_Header create_header(const std::string &text);
Menu_Item<menuCallback> create_menu_item(const std::string &text,
                                         menuCallback callback);

using Menu_ID = int;

class Menu : public Control {
public:
  std::vector<Menu_Header> menu;
  explicit Menu(mxApp &app, Window *w = nullptr);
  virtual ~Menu() {
    for (auto &i : icons) {
      SDL_DestroyTexture(i);
    }
  }
  virtual void draw(mxApp &) override;
  virtual bool event(mxApp &, SDL_Event &) override;
  virtual void setWindowPos(int w, int h) override;
  Menu_ID addHeader(const Menu_Header &h);
  Menu_ID addItem(Menu_ID header, int ico, const Menu_Item<menuCallback> &i);
  static Menu_ID addItem(MenuItems &items, int ico, const Menu_Item<menuCallback> &i);
  Window *win;
  bool underline = false, menu_active = false;
  void hide();
  void showPopup(Menu_ID header, TTF_Font *font);
  void drawPopup(mxApp &app, const SDL_Point &pointer);
  std::vector<SDL_Texture *> icons;
  int addIcon(SDL_Texture *tex);

private:
  struct Level {
    int selected = -1;
    int firstItem = 0;
  };
  struct Panel {
    MenuItems *items;
    SDL_Rect bounds;
    SDL_Rect scrollUp;
    SDL_Rect scrollDown;
    int itemCount;
    int textInset;
    int arrowInset;
    bool opensLeft;
  };

  std::vector<Level> levels;
  TTF_Font *popupFont = nullptr; // Borrowed while the popup is open.
  std::unique_ptr<SDL_Cursor, decltype(&SDL_FreeCursor)> handCursor{nullptr, SDL_FreeCursor};
  void open(Menu_Header &header);
  void selectItem(size_t depth, int item);
  std::vector<Panel> layoutPanels(mxApp &app);
  void drawPanels(mxApp &app, const SDL_Point *pointer = nullptr);
  void showHand();
};

} // namespace mx

#endif
