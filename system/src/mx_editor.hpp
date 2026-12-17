#ifndef MX_EDITOR_HPP
#define MX_EDITOR_HPP

#include "window.hpp"
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mx {

enum class TextEditAction { cut = 1, copy, paste, selectAll, toggleComment, undo, redo };
enum class TextSearchAction { find = 1, next, replace, replaceAll, goToLine };

// A small in-process text editor (nano-style) that renders inside a
// supplied SDL_Rect using the supplied TTF_Font. It is owned by the
// Terminal and consumes SDL events while active. It does not depend
// on the host shell, so it works under Linux, Windows and the
// FOR_WASM build.
class TextEditor {
public:
  enum class Mode { terminal, document, log };
  TextEditor(TTF_Font *font, SDL_Color color, Mode mode = Mode::terminal);
  ~TextEditor() = default;

  // Open the given file. If it does not exist the editor starts
  // empty with that filename. Returns true on success / file
  // created, false on read error.
  bool open(const std::string &filename);

  // Save buffer to current filename. Returns true on success.
  bool save();

  // Render the editor inside the given content rectangle (the
  // rectangle below the window's title bar).
  void draw(mxApp &app, const SDL_Rect &area, bool focused = true);

  // Process a single SDL event. Returns true while the editor is
  // still active. When it returns false the caller should
  // destroy / hide the editor.
  bool event(mxApp &app, SDL_Event &e);

  bool isActive() const { return active; }
  bool isModified() const { return revision != savedRevision; }
  bool isLogView() const { return logView; }
  const std::string &getFilename() const { return filename; }
  std::string buffer() const;
  void setBuffer(std::string_view text, bool dirty);
  bool appendLog(std::string_view text);
  void setFilename(std::string_view name);
  void setSourceMode(bool enabled);
  void setDarkMode(bool enabled) { darkEmbedded = enabled; }
  void setChrome(bool lineNumbers, bool statusBar);
  void setFont(TTF_Font *font);
  void markSaved() { savedRevision = revision; }
  void edit(TextEditAction action);
  void search(TextSearchAction action);
  void goToSourceLocation(size_t line, size_t column);
  bool hasTextPrompt() const { return searchAction.has_value(); }

private:
  enum class PromptMode {
    None,
    ExitConfirm,  // "Save modified buffer? (Y/N)"
    ExitFilename, // "File name to write: " (after Y on exit)
    SaveFilename  // Ctrl+O: "File name to write: "
  };

  TTF_Font *font;
  SDL_Color color;
  bool embedded;
  bool logView;
  bool darkEmbedded = false;
  bool showLineNumbers = true;
  bool showStatusBar = true;
  std::string filename;
  std::vector<std::string> lines;
  enum class SyntaxKind { Keyword, Number, Literal, Comment, Directive };
  enum class SyntaxState { Code, BlockComment, LineComment, String, Character };
  struct SyntaxSpan {
    size_t begin;
    size_t end;
    SyntaxKind kind;
  };
  struct HighlightedLine {
    std::vector<SyntaxSpan> spans;
    SyntaxState nextState;
  };
  bool highlightC = false;
  bool sourceMode = false;
  // Cache a contiguous prefix so lines below the viewport inherit comment state.
  std::vector<HighlightedLine> highlightedLines;
  int cursorRow = 0;
  int cursorCol = 0; // UTF-8 byte offset in the line
  int topRow = 0;    // first visible row
  int leftCol = 0;   // first visible column (in characters)
  bool active = true;
  using Position = std::pair<int, int>;
  std::optional<Position> selectionAnchor;
  struct EditState {
    std::vector<std::string> lines;
    Position cursor;
    std::optional<Position> anchor;
    std::uint64_t revision;
  };
  struct EditRecord {
    size_t firstRow;
    EditState before;
    EditState after;
    size_t bytes;
  };
  std::uint64_t revision = 0;
  std::uint64_t nextRevision = 0;
  std::optional<std::uint64_t> savedRevision = 0;
  std::deque<EditRecord> history;
  size_t historyPosition = 0;
  size_t historyBytes = 0;
  SDL_Rect editArea{};
  SDL_Rect viewArea{};
  SDL_Rect contextMenuArea{};
  bool contextMenuOpen = false;
  SDL_Rect lineNumberArea{};
  bool selecting = false;
  struct Scrollbar {
    SDL_Rect track{};
    SDL_Rect thumb{};
    int limit = 0;
  };
  enum class ScrollAxis { horizontal, vertical };
  Scrollbar horizontalScrollbar;
  Scrollbar verticalScrollbar;
  std::optional<ScrollAxis> draggedScrollbar;
  int thumbGrabOffset = 0;
  std::optional<int> longestLineColumns;

  std::string statusMsg;
  TickCount statusUntil = 0;

  PromptMode prompt = PromptMode::None;
  std::string promptInput;
  int promptCursor = 0;
  bool exitAfterSave = false;
  bool fileMenuOpen = false;
  int menuIndex = 0;
  int fileMenuItem = 0;
  std::optional<TextSearchAction> searchAction;
  std::string searchQuery;
  bool enteringReplacement = false;

  // Layout cache (recomputed each draw).
  int charW = 8;
  int lineH = 16;
  int viewRows = 1;
  int viewCols = 1;
  bool revealCursorAfterLayout = false;

  // Helpers.
  void setStatus(const std::string &msg);
  void resetHistory(bool dirty);
  EditState captureEdit(size_t firstRow, size_t count) const;
  void recordEdit(size_t firstRow, EditState before, size_t afterCount);
  void stepHistory(bool redo);
  template <typename Edit>
  void editLines(size_t firstRow, size_t lastRow, Edit operation) {
    const auto count = lastRow - firstRow + 1;
    const auto unaffected = lines.size() - count;
    auto before = captureEdit(firstRow, count);
    operation();
    recordEdit(firstRow, std::move(before), lines.size() - unaffected);
  }
  void markEdited(size_t row);
  void clampCursor();
  void ensureVisible();
  void insertChar(char c);
  void insertString(const std::string &s);
  void backspace();
  void deleteChar();
  void newline(bool autoIndent = false);
  void updateSyntaxMode();
  const HighlightedLine &syntaxForRow(size_t row);
  void moveLeft();
  void moveRight();
  void moveUp();
  void moveDown();
  void pageUp();
  void pageDown();
  bool saveAs(const std::string &name);
  bool hasSelection() const;
  std::pair<Position, Position> selection() const;
  std::string selectedText() const;
  bool deleteSelection();
  void toggleComment();
  void goToLine();
  bool findNext();
  std::optional<Position> matchingBrace(Position brace);
  void replaceMatches(bool all);
  size_t replaceAllMatches();
  bool searchEvent(SDL_Event &event);
  bool mouseEvent(SDL_Event &event);
  bool contextMenuEvent(SDL_Event &event);
  void drawContextMenu(mxApp &app);
  bool embeddedEvent(SDL_Event &event);
  void layoutScrollbars();
  bool scrollbarEvent(SDL_Event &event, SDL_Point point, bool mouseDown, bool mouseUp);

  void renderLine(mxApp &app, const std::string &text, int x, int y);
  SDL_Color textColor() const;
  int renderText(mxApp &app, const std::string &text, int x, int y, SDL_Color ink);
  void renderSourceLine(mxApp &app, size_t row, size_t first, size_t last, int x, int y);
  static HighlightedLine highlightLine(std::string_view text, SyntaxState state);
  void fillRect(mxApp &app, const SDL_Rect &r, Uint8 r8, Uint8 g8, Uint8 b8,
                Uint8 a8);
};

} // namespace mx

#endif
