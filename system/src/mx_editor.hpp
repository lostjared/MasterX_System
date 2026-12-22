/**
 * @file mx_editor.hpp
 * @brief Declares mx editor functionality for the MasterX project.
 */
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

/** @brief Lists editor commands that modify or navigate text. */
enum class TextEditAction { cut = 1, copy, paste, selectAll, toggleComment, undo, redo };
/** @brief Lists editor search and replacement commands. */
enum class TextSearchAction { find = 1, next, replace, replaceAll, goToLine };

// A small in-process text editor (nano-style) that renders inside a
// supplied SDL_Rect using the supplied TTF_Font. It is owned by the
// Terminal and consumes SDL events while active. It does not depend
// on the host shell, so it works under Linux, Windows and the
// FOR_WASM build.
/** @brief Edits text in a terminal or document view with cursor, selection, and undo state. */
class TextEditor {
public:
  /** @brief Represents the mode component. */
  enum class Mode { terminal, document, log };
  /** @brief Constructs an editor with the supplied font, color, and mode. */
  TextEditor(TTF_Font *font, SDL_Color color, Mode mode = Mode::terminal);
  /** @brief Releases resources held by the text editor object. */
  ~TextEditor() = default;

  // Open the given file. If it does not exist the editor starts
  // empty with that filename. Returns true on success / file
  // created, false on read error.
  /** @brief Opens a file into the editor, or starts an empty buffer if it does not exist. */
  bool open(const std::string &filename);

  // Save buffer to current filename. Returns true on success.
  /** @brief Writes the current editor buffer to its filename. */
  bool save();

  // Render the editor inside the given content rectangle (the
  // rectangle below the window's title bar).
  /** @brief Renders this object with the application renderer. */
  void draw(mxApp &app, const SDL_Rect &area, bool focused = true);

  // Process a single SDL event. Returns true while the editor is
  // still active. When it returns false the caller should
  // destroy / hide the editor.
  /** @brief Handles an SDL event and reports whether it was consumed. */
  bool event(mxApp &app, SDL_Event &e);

  /** @brief Reports whether active. */
  bool isActive() const { return active; }
  /** @brief Reports whether modified. */
  bool isModified() const { return revision != savedRevision; }
  /** @brief Reports whether log view. */
  bool isLogView() const { return logView; }
  /** @brief Returns filename. */
  const std::string &getFilename() const { return filename; }
  /** @brief Returns the current editor text. */
  std::string buffer() const;
  /** @brief Sets buffer. */
  void setBuffer(std::string_view text, bool dirty);
  /** @brief Appends text to the editor log buffer. */
  bool appendLog(std::string_view text);
  /** @brief Sets filename. */
  void setFilename(std::string_view name);
  /** @brief Sets source mode. */
  void setSourceMode(bool enabled);
  /** @brief Sets dark mode. */
  void setDarkMode(bool enabled) { darkEmbedded = enabled; }
  /** @brief Sets chrome. */
  void setChrome(bool lineNumbers, bool statusBar);
  /** @brief Sets font. */
  void setFont(TTF_Font *font);
  /** @brief Marks saved for this component. */
  void markSaved() { savedRevision = revision; }
  /** @brief Applies an edit to the current text buffer. */
  void edit(TextEditAction action);
  /** @brief Searches the current text or item collection. */
  void search(TextSearchAction action);
  /** @brief Opens the source file and selects the requested location. */
  void goToSourceLocation(size_t line, size_t column);
  /** @brief Reports whether text prompt. */
  bool hasTextPrompt() const { return searchAction.has_value(); }

private:
  /** @brief Represents the prompt mode component. */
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
  /** @brief Represents the syntax kind component. */
  enum class SyntaxKind { Keyword, Number, Literal, Comment, Directive };
  /** @brief Represents the syntax state component. */
  enum class SyntaxState { Code, BlockComment, LineComment, String, Character };
  /** @brief Represents the syntax span component. */
  struct SyntaxSpan {
    size_t begin;
    size_t end;
    SyntaxKind kind;
  };
  /** @brief Represents the highlighted line component. */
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
  /** @brief Represents the edit state component. */
  struct EditState {
    std::vector<std::string> lines;
    Position cursor;
    std::optional<Position> anchor;
    std::uint64_t revision;
  };
  /** @brief Represents the edit record component. */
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
  /** @brief Represents the scrollbar component. */
  struct Scrollbar {
    SDL_Rect track{};
    SDL_Rect thumb{};
    int limit = 0;
  };
  /** @brief Represents the scroll axis component. */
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
  /** @brief Sets status. */
  void setStatus(const std::string &msg);
  /** @brief Resets history. */
  void resetHistory(bool dirty);
  /** @brief Captures the state needed to undo an editor change. */
  EditState captureEdit(size_t firstRow, size_t count) const;
  /** @brief Records edit for this component. */
  void recordEdit(size_t firstRow, EditState before, size_t afterCount);
  /** @brief Steps through history for this component. */
  void stepHistory(bool redo);
  template <typename Edit>
  /** @brief Returns the lines currently held by the editor. */
  void editLines(size_t firstRow, size_t lastRow, Edit operation) {
    const auto count = lastRow - firstRow + 1;
    const auto unaffected = lines.size() - count;
    auto before = captureEdit(firstRow, count);
    /** @brief Applies the requested operation to the current state. */
    operation();
    /** @brief Records edit for this component. */
    recordEdit(firstRow, std::move(before), lines.size() - unaffected);
  }
  /** @brief Marks edited for this component. */
  void markEdited(size_t row);
  /** @brief Clamps cursor for this component. */
  void clampCursor();
  /** @brief Adjusts scrolling so the selected item remains in view. */
  void ensureVisible();
  /** @brief Inserts char for this component. */
  void insertChar(char c);
  /** @brief Inserts string for this component. */
  void insertString(const std::string &s);
  /** @brief Deletes the character immediately before the editor cursor. */
  void backspace();
  /** @brief Deletes char for this component. */
  void deleteChar();
  /** @brief Inserts a line break at the editor cursor. */
  void newline(bool autoIndent = false);
  /** @brief Updates syntax mode. */
  void updateSyntaxMode();
  /** @brief Returns syntax highlighting spans for a text row. */
  const HighlightedLine &syntaxForRow(size_t row);
  /** @brief Moves left for this component. */
  void moveLeft();
  /** @brief Moves right for this component. */
  void moveRight();
  /** @brief Moves up for this component. */
  void moveUp();
  /** @brief Moves down for this component. */
  void moveDown();
  /** @brief Scrolls one viewport up through the content. */
  void pageUp();
  /** @brief Scrolls one viewport down through the content. */
  void pageDown();
  /** @brief Saves as. */
  bool saveAs(const std::string &name);
  /** @brief Reports whether selection. */
  bool hasSelection() const;
  /** @brief Selects ion. */
  std::pair<Position, Position> selection() const;
  /** @brief Selects ed text. */
  std::string selectedText() const;
  /** @brief Deletes selection for this component. */
  bool deleteSelection();
  /** @brief Toggles comment. */
  void toggleComment();
  /** @brief Moves the editor cursor to the requested line. */
  void goToLine();
  /** @brief Finds next. */
  bool findNext();
  /** @brief Finds the brace paired with the one at the cursor. */
  std::optional<Position> matchingBrace(Position brace);
  /** @brief Replaces matches for this component. */
  void replaceMatches(bool all);
  /** @brief Replaces all matches for this component. */
  size_t replaceAllMatches();
  /** @brief Handles keyboard and pointer input for the search panel. */
  bool searchEvent(SDL_Event &event);
  /** @brief Processes pointer input for this control. */
  bool mouseEvent(SDL_Event &event);
  /** @brief Handles input directed at the terminal context menu. */
  bool contextMenuEvent(SDL_Event &event);
  /** @brief Renders context menu. */
  void drawContextMenu(mxApp &app);
  /** @brief Forwards an event to an embedded control or terminal. */
  bool embeddedEvent(SDL_Event &event);
  /** @brief Sizes and positions the scrollbars for current content. */
  void layoutScrollbars();
  /** @brief Scrolls bar event. */
  bool scrollbarEvent(SDL_Event &event, SDL_Point point, bool mouseDown, bool mouseUp);

  /** @brief Renders line. */
  void renderLine(mxApp &app, const std::string &text, int x, int y);
  /** @brief Returns the configured text color. */
  SDL_Color textColor() const;
  /** @brief Renders text. */
  int renderText(mxApp &app, const std::string &text, int x, int y, SDL_Color ink);
  /** @brief Renders source line. */
  void renderSourceLine(mxApp &app, size_t row, size_t first, size_t last, int x, int y);
  /** @brief Highlights the requested source line in the viewer. */
  static HighlightedLine highlightLine(std::string_view text, SyntaxState state);
  /** @brief Fills the requested rectangle using the current render color. */
  void fillRect(mxApp &app, const SDL_Rect &r, Uint8 r8, Uint8 g8, Uint8 b8,
                Uint8 a8);
};

} // namespace mx

#endif
