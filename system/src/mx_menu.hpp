/**
 * @file mx_menu.hpp
 * @brief Declares mx menu functionality for the MasterX project.
 */
#ifndef __MX_MENU_H___
#define __MX_MENU_H___

#include "mx_controls.hpp"

namespace mx {

using menuCallback = std::function<bool(mxApp &, Window *, SDL_Event &)>;

/** @brief Represents the menu item component. */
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
  /** @brief Constructs a selectable entry in a menu. */
  Menu_Item()
      : text{}, callback{nullptr}, visible{false}, enabled{true}, icon{-1} {}
  /** @brief Releases resources held by the menu item object. */
  ~Menu_Item() {}
};

using MenuItems = std::vector<Menu_Item<menuCallback>>;

/** @brief Represents the menu header component. */
struct Menu_Header {
  std::string text;
  SDL_Rect header_rect = {0};
  SDL_Rect text_rect = {0};
  bool enabled = true;
  bool visible = false;
  bool window_menu = false;
  bool is_messagebox = false;
  bool underline = false;
  /** @brief Constructs a top-level menu heading. */
  Menu_Header();
  /** @brief Releases resources held by the menu header object. */
  ~Menu_Header();
  MenuItems items;
};

/** @brief Creates header. */
Menu_Header create_header(const std::string &text);
/** @brief Creates menu item. */
Menu_Item<menuCallback> create_menu_item(const std::string &text,
                                         menuCallback callback);

using Menu_ID = int;

/** @brief Stores menu entries and dispatches menu selections. */
class Menu : public Control {
public:
  std::vector<Menu_Header> menu;
  /** @brief Constructs a menu and its item collection. */
  explicit Menu(mxApp &app, Window *w = nullptr);
  /** @brief Releases resources held by the menu object. */
  virtual ~Menu() {
    for (auto &i : icons) {
      /** @brief Releases an SDL texture owned by this object. */
      SDL_DestroyTexture(i);
    }
  }
  /** @brief Renders this object with the application renderer. */
  virtual void draw(mxApp &) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  virtual bool event(mxApp &, SDL_Event &) override;
  /** @brief Sets window pos. */
  virtual void setWindowPos(int w, int h) override;
  /** @brief Adds header. */
  Menu_ID addHeader(const Menu_Header &h);
  /** @brief Adds item. */
  Menu_ID addItem(Menu_ID header, int ico, const Menu_Item<menuCallback> &i);
  /** @brief Adds item. */
  static Menu_ID addItem(MenuItems &items, int ico, const Menu_Item<menuCallback> &i);
  Window *win;
  bool underline = false, menu_active = false;
  /** @brief Hides this control or window from the desktop. */
  void hide();
  /** @brief Shows popup. */
  void showPopup(Menu_ID header, TTF_Font *font);
  /** @brief Renders popup. */
  void drawPopup(mxApp &app, const SDL_Point &pointer);
  std::vector<SDL_Texture *> icons;
  /** @brief Adds icon. */
  int addIcon(SDL_Texture *tex);

private:
  /** @brief Represents the level component. */
  struct Level {
    int selected = -1;
    int firstItem = 0;
  };
  /** @brief Represents the panel component. */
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
  /** @brief Opens a file into the editor, or starts an empty buffer if it does not exist. */
  void open(Menu_Header &header);
  /** @brief Closes deeper submenus when the selection changes. Pass -1 to clear it. */
  void selectItem(size_t depth, int item);
  /** @brief Lays out open menu levels, reserving arrow rows for overflowing panels. */
  std::vector<Panel> layoutPanels(mxApp &app);
  /** @brief Renders panels. */
  void drawPanels(mxApp &app, const SDL_Point *pointer = nullptr);
  /** @brief Shows hand. */
  void showHand();
};

} // namespace mx

#endif
