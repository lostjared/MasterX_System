/**
 * @file terminal_tabs.hpp
 * @brief Declares terminal tabs functionality for the MasterX project.
 */
#ifndef __TERMINAL_TABS_H__
#define __TERMINAL_TABS_H__

#include "terminal.hpp"
#include <memory>
#include <vector>

namespace mx {

// TerminalTabs is a Window that presents a tabbed UI containing one or
// more independent Terminal instances. Each tab owns its own bash
// (PTY-backed) session; closing a tab terminates that session, and a
// new tab spawns a fresh shell process.
//
// Layout: title bar (28px) | menu bar (30px) | tab bar (kTabBarH) |
//         active terminal content.
//
// The contained Terminals run in "embedded" mode: they do not draw
// their own window chrome and do not consume window-level events
// (drag/resize/close); TerminalTabs owns those.
/** @brief Window that owns independent terminal sessions and shows one at a time.
 * Each tab embeds a Terminal. This window handles tab selection and window
 * chrome; each Terminal handles its shell session and text content.
 */
class TerminalTabs : public Window {
public:
  /** @brief Constructs a window that owns and displays independent terminal sessions. */
  explicit TerminalTabs(mxApp &app);
  /** @brief Releases resources held by the terminal tabs object. */
  ~TerminalTabs() override;

  /** @brief Renders this object with the application renderer. */
  void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Updates the layout after a screen resize. */
  void screenResize(int w, int h) override;
  /** @brief Responds when the window is minimized, maximized, or closed. */
  void stateChanged(bool min, bool max, bool closed) override;

  // Pass-throughs to the active tab.
  /** @brief Sets wallpaper. */
  void setWallpaper(SDL_Texture *tex);
  /** @brief Sets effect. */
  void setEffect(Terminal::TermEffect e, mxApp &app);
  /** @brief Sets shader. */
  void setShader(mxApp &app, const std::string &source);
  /** @brief Sets background. */
  void setBackground(mxApp &app, const std::string &path);
  /** @brief Sets classic. */
  void setClassic(mxApp &app, bool enabled);
  /** @brief Reports whether classic. */
  bool isClassic() const { return classic_; }
  /** @brief Toggles matrix. */
  void toggleMatrix(mxApp &app);

  /** @brief Returns the selected terminal, or null when there are no tabs.
   * Repairs an out-of-range active index before returning the tab.
   */
  Terminal *activeTab();
  /** @brief Returns the selected terminal, or null when there are no tabs. */
  const Terminal *activeTab() const;

  // Tab management.
  /** @brief Creates and selects a new embedded terminal session.
   * Copies the parent window's current font, wallpaper, and effect settings.
   */
  void newTab(mxApp &app);
  /** @brief Closes a tab when more than one tab remains.
   * @param idx Zero-based tab index; -1 selects the current tab. Invalid
   * indexes are ignored.
   */
  void closeTab(int idx);
  /** @brief Selects an existing tab; ignores an out-of-range index. */
  void switchTab(int idx);
  /** @brief Returns the number of open terminal tabs. */
  int tabCount() const { return static_cast<int>(tabs_.size()); }

  // Convenience helpers used by menu callbacks.
  /** @brief Reports whether selected text. */
  bool hasSelectedText() const;
  /** @brief Copies to clipboard. */
  void copyToClipboard();
  /** @brief Copies selection to clipboard. */
  void copySelectionToClipboard();
  /** @brief Pastes from clipboard. */
  void pasteFromClipboard();
  /** @brief Changes the font size by a relative amount, subject to supported limits. */
  bool adjustFontSize(int delta);
  /** @brief Sets font size. */
  bool setFontSize(int size);
  /** @brief Returns font size. */
  int getFontSize() const { return fontSize_; }

private:
  friend class Terminal;
  static constexpr int kTabBarH = 26;
  static constexpr int kTabMinW = 110;
  static constexpr int kTabMaxW = 200;
  static constexpr int kTabPad = 4;
  static constexpr int kTabCloseSize = 14;
  static constexpr int kNewTabBtnW = 22;
  static constexpr int kArrowBtnW = 18;

  std::vector<std::unique_ptr<Terminal>> tabs_;
  int active_ = 0;
  int fontSize_ = 18;
  int tabScroll_ = 0; // index of leftmost visible tab
  SDL_Texture *wallpaper_ = nullptr;
  Terminal::TermEffect effect_ = Terminal::TermEffect::None;
  unsigned int customEffect_ = 0;
  bool classic_ = false;
  unsigned int classicOverlay_ = 0;
  mxApp *appPtr_ = nullptr;

  // Cached hit rectangles for the tab bar (recomputed each draw()).
  /** @brief Represents the tab hit component. */
  struct TabHit {
    int index;
    SDL_Rect tab;
    SDL_Rect close;
  };
  std::vector<TabHit> tabHits_;
  SDL_Rect newTabBtn_{0, 0, 0, 0};
  SDL_Rect leftArrow_{0, 0, 0, 0};
  SDL_Rect rightArrow_{0, 0, 0, 0};
  bool arrowsVisible_ = false;

  /** @brief Returns the rectangle occupied by the terminal tab bar. */
  SDL_Rect tabBarRect() const;   // strip allocated for the tab bar
  /** @brief Returns the content rectangle assigned to the active terminal. */
  SDL_Rect terminalRect() const; // outer rect to assign to the active terminal
  /** @brief Resizes and positions the active terminal within its tab content area. */
  void layoutActiveTab();
  /** @brief Renders tab bar. */
  void drawTabBar(mxApp &app);
  /** @brief Builds the title displayed for a terminal tab. */
  std::string tabTitle(int idx) const;
};

} // namespace mx

#endif
