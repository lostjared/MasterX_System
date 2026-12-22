/**
 * @file terminal.hpp
 * @brief Declares terminal functionality for the MasterX project.
 */
#ifndef __TERM_H_
#define __TERM_H_

#include "mx_editor.hpp"
#include "mx_window.hpp"
#include "window.hpp"
#include <memory>
#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
#include <signal.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#ifdef __linux__
#include <pty.h>
#elif defined(__APPLE__)
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <util.h>
#endif
#include <fcntl.h>
#include <utmp.h>
#endif
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <regex>
#include <thread>
#include <unordered_map>
#include <vector>
#ifdef MASTERX_LSC
#include <deque>
#include <filesystem>
#include <string_view>
#include <unordered_set>
#endif

namespace mx {

class TerminalTabs;

#ifdef MASTERX_LSC
class Interpreter;
class ShellTerminal;
#endif

// Per-character visual style for ANSI-aware rendering.
/** @brief Stores foreground, background, and decoration for a terminal character. */
struct CharStyle {
  SDL_Color fg{255, 255, 255, 255};
  SDL_Color bg{0, 0, 0, 0}; // a==0 means transparent (no background)
  bool bold{false};
  bool underline{false};
};

/** @brief Returns last directory. */
std::string getLastDirectory(const std::string &fullPath);
/** @brief Displays shell output, accepts input, and manages a terminal session. */
class Terminal : public Window {
public:
  /** @brief Constructs a terminal window for the application. */
  Terminal(mxApp &app);
  /** @brief Releases resources held by the terminal object. */
  virtual ~Terminal();
  /** @brief Renders this object with the application renderer. */
  void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  bool event(mxApp &app, SDL_Event &e) override;
  /** @brief Updates the layout after a screen resize. */
  virtual void screenResize(int w, int h) override;
  /** @brief Appends text to the terminal output. */
  void print(const std::string &s);
  /** @brief Updates the terminal viewport after output or input changes. */
  void scroll();
  /** @brief Responds when the window is minimized, maximized, or closed. */
  void stateChanged(bool min, bool max, bool closed) override;
  /** @brief Sets wallpaper. */
  void setWallpaper(SDL_Texture *tex);
  /** @brief Renders cursor. */
  void drawCursor(mxApp &, int, int, bool);
  /** @brief Reports whether the terminal viewport is at the end of output. */
  bool atBottom();
  /** @brief Selects the next available terminal wallpaper. */
  bool cycleWallpaper(mxApp &app);
  /** @brief Parses terminal data. */
  std::string parseTerminalData(const std::string &);
  /** @brief Sends command. */
  void sendCommand(const std::string &cmd);
  /** @brief Pastes from clipboard. */
  void pasteFromClipboard();
  /** @brief Copies to clipboard. */
  void copyToClipboard();
  /** @brief Copies selection to clipboard. */
  void copySelectionToClipboard();
  /** @brief Reports whether selected text. */
  bool hasSelectedText() const { return hasSelection; }
  /** @brief Inserts text at the current input or editor cursor. */
  void insertText(const std::string &text);
  /** @brief Returns input. */
  std::string getInput();
  /** @brief Reports whether waiting for input. */
  bool isWaitingForInput() const { return waitingForInput; }
  /** @brief Changes the font size by a relative amount, subject to supported limits. */
  bool adjustFontSize(int delta);
  /** @brief Sets font size. */
  bool setFontSize(int size);
  /** @brief Returns font size. */
  int getFontSize() const { return font_size_; }
#ifdef MASTERX_LSC
  /** @brief Runs script. */
  void runScript(const std::filesystem::path &path, TerminalScriptReport report = {},
                 bool changeDirectory = true, std::vector<std::string> arguments = {}, std::filesystem::path directory = {});
#endif

  // Background shader effects
  /** @brief Represents the term effect component. */
  enum class TermEffect : int {
    None = 0,
    Plasma,
    Vortex,
    ChromaticRipple,
    NeonGrid,
    Starfield,
    LiquidWave,
    Fractal,
    AcidSpiral,
    Aurora,
    Tunnel,
    Crystal,
    Fire,
    Hyperspace,
    kCount
  };
  /** @brief Sets effect. */
  void setEffect(TermEffect e, mxApp &app);
  // Draw only the shader/wallpaper background without any
  // terminal chrome or content â€” used when the owning
  // TerminalTabs window is minimized.
  /** @brief Renders background only. */
  void drawBackgroundOnly(mxApp &app);

  // Embedded mode: when true, the Terminal does not draw its
  // own window chrome (title bar / menu bar) and does not
  // consume window-level events (drag / resize / close /
  // min / max). The owning container (TerminalTabs) is
  // responsible for those, and for sizing this Terminal's
  // rect via setRect() so its content lands in the area it
  // allocated.
  /** @brief Sets embedded. */
  void setEmbedded(bool b) { embedded_ = b; }
  /** @brief Reports whether embedded. */
  bool isEmbedded() const { return embedded_; }

  // Bash session liveness check used by the owning
  // TerminalTabs to detect when a child shell exited (e.g.
  // user typed `exit`) so the tab can be auto-closed.
  /** @brief Reports whether the child shell session is still running. */
  bool sessionAlive() const;

  // Public access to the prompt string so the owning
  // TerminalTabs can show a meaningful tab title.
  /** @brief Returns the prompt shown for the current terminal session. */
  const std::string &currentPrompt() const { return prompt; }

private:
  bool embedded_ = false;
#ifdef MASTERX_LSC
  std::string prompt = "ls-c> ";
#else
  std::string prompt = "$ ";
#endif
#if !defined(FOR_WASM) && !defined(MASTERX_LSC)
  int master_fd, slave_fd;
  /** @brief Reports whether echo enabled. */
  int is_echo_enabled();
  bool echo_enabled = true;
#endif
#ifndef FOR_WASM
  bool cursorVisible = true;
#endif
  /** @brief Handles backspaces. */
  std::string handleBackspaces(const std::string &str);
  std::string inputText;
  size_t cursorPosition = 0;
  std::vector<std::string> outputLines;
  std::vector<std::vector<CharStyle>> outputLineColors;
  /** @brief Renders text. */
  void renderText(mxApp &app, const std::string &text, int x, int y);
  /** @brief Reports whether classic. */
  bool isClassic() const;
  /** @brief Renders glyphs. */
  void drawGlyphs(mxApp &app, SDL_Texture *texture, const SDL_Rect &rect) const;
  /** @brief Renders output line. */
  void renderOutputLine(mxApp &app, int lineIndex, int x, int y);
  // Per-Terminal cache of rasterised style runs (text +
  // color + style bits) so repeated draws don't re-render
  // the same SDL_ttf surfaces every frame. Cleared on font
  // change and at destruction.
  /** @brief Represents the run cache key component. */
  struct RunCacheKey {
    std::string text;
    Uint32 fg;
    int style;
    /** @brief Implements operator== for this type. */
    bool operator==(const RunCacheKey &o) const noexcept {
      return style == o.style && fg == o.fg && text == o.text;
    }
  };
  /** @brief Represents the run cache key hash component. */
  struct RunCacheKeyHash {
    /** @brief Implements operator for this type. */
    size_t operator()(const RunCacheKey &k) const noexcept {
      size_t h = std::hash<std::string>{}(k.text);
      h ^= std::hash<Uint32>{}(k.fg) + 0x9e3779b9 + (h << 6) + (h >> 2);
      h ^= std::hash<int>{}(k.style) + 0x9e3779b9 + (h << 6) + (h >> 2);
      return h;
    }
  };
  std::unordered_map<RunCacheKey, SDL_Texture *, RunCacheKeyHash> runCache_;
  /** @brief Clears run cache. */
  void clearRunCache();
  /** @brief Returns cached run texture. */
  SDL_Texture *getCachedRunTexture(mxApp &app, const std::string &text,
                                   SDL_Color fg, int ttfStyle);
  /** @brief Renders text wrapped. */
  void renderTextWrapped(mxApp &app, const std::string &prompt,
                         const std::string &text, int &x, int &y, int maxWidth);
  /** @brief Processes command. */
  void processCommand(mxApp &app, std::string cmd);
  /** @brief Handles scrolling. */
  void handleScrolling(int);
  /** @brief Updates text. */
  void updateText(const std::string &text);
  std::string orig_text;
  /** @brief Splits text into lines for terminal display. */
  std::vector<std::string> splitText(const std::string &text);
  std::vector<std::string> stored_commands;
  size_t store_offset = 0;
  int scrollOffset = 0;
  int maxVisibleLines = 10;
  bool showCursor = true;
  TickCount cursorTimer = 0, cursorBlinkInterval = 100;
  /** @brief Resets cursor blink. */
  void resetCursorBlink();
  /** @brief Reports the current visibility phase of the blinking cursor. */
  bool cursorBlinkOn() const;
  SDL_Color text_color;
  bool isMaximized = false;
  TTF_Font *font;
  mxApp &fontApp_;
  int layoutFontScale_ = 0;
  std::string font_name_;
  int font_size_ = 18;
  static constexpr int kMinFontSize = 8;
  static constexpr int kMaxFontSize = 48;
  SDL_Texture *wallpaper;

  // --- Background shader effect state (private) ---
  static constexpr int kEffectCount = static_cast<int>(TermEffect::kCount);
  unsigned int effectProgs_[kEffectCount] = {};
  TermEffect activeEffect_ = TermEffect::None;
  friend class TerminalTabs;
  TerminalTabs *ownerTabs_ = nullptr;
  unsigned int customEffect_ = 0;
  float shaderTime_ = 0.0f;
  TickCount lastEffectMs_ = 0;
  /** @brief Returns the shader program selected for the terminal background. */
  unsigned int effectProgram() const;
  /** @brief Sets custom effect. */
  void setCustomEffect(unsigned int program);
  /** @brief Renders effect background. */
  void drawEffectBackground(mxApp &app);
  bool isScrolling = false;
  int scrollBarWidth = 10;
  int scrollBarHeight = 0;
  int scrollBarPosY = 0;
  int scrollBarDragOffset = 0;
  std::string savedInputText;
  bool cyclingThroughHistory = false;
  std::vector<std::string> wallpaperCycle_;
  size_t wallpaperCycleIndex_ = 0;
  std::string wallpaperCycleSource_;
  // Interactive PowerShell/bash/zsh sessions use the alternate screen. Keep
  // lines that scroll off that screen so the terminal can provide scrollback.
  std::vector<std::string> shellScrollbackLines_;
  std::vector<std::vector<CharStyle>> shellScrollbackColors_;
  std::vector<unsigned char> shellScrollbackSoftWrap_;
  static constexpr size_t kMaxShellScrollbackLines = 10000;
  /** @brief Calculates total wrapped lines. */
  int calculateTotalWrappedLines();
  /** @brief Calculates wrapped lines for text. */
  int calculateWrappedLinesForText(const std::string &text, int, int);
  std::atomic<bool> active;
  /** @brief Returns the number of lines available in terminal output. */
  int total_Lines();
  /** @brief Scrolls to bottom. */
  void scrollToBottom();
  bool render_text = true;
  /** @brief Requests current directory. */
  void requestCurrentDirectory();
  std::string new_output;
#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
  std::string new_data;
  std::atomic<bool> newData{false};
#endif

  // ANSI/VT100 stream state for shell output rendering.
  std::vector<std::string> ansiLines;
  std::vector<std::vector<CharStyle>> ansiLineColors;
  // Per-line "pure ASCII" flag. Lets utf8 helpers take an
  // O(1) fast path for the common ASCII output case.
  std::vector<unsigned char> ansiLineIsAscii;
  // Per-line soft-wrap flag: 1 means this line is a visual
  // continuation of the previous line (created by DECAWM
  // auto-wrap), not a hard newline. xterm/konsole track
  // this so that resizing can re-join+re-split logical
  // lines without cumulative fragmentation.
  std::vector<unsigned char> ansiLineSoftWrap;
  int ansiCursorRow = 0;
  int ansiCursorCol = 0;
  int ansiSavedRow = 0;
  int ansiSavedCol = 0;
  CharStyle ansiSavedStyle;
  bool ansiInitialized = false;
  SDL_Color ansiCurrentColor{255, 255, 255, 255};
  SDL_Color ansiCurrentBg{0, 0, 0, 0};
  bool ansiBold = false;
  bool ansiUnderline = false;
  /** @brief Initializes the terminal color, cursor, and ANSI parsing state. */
  void initAnsiState();
  /** @brief Copies parsed ANSI screen content into the rendered output buffer. */
  void syncAnsiToOutput();
  /** @brief Applies ansi data. */
  void applyAnsiData(const std::string &input);
  /** @brief Applies ansi style. */
  void applyAnsiStyle(std::string_view params);
  std::string ansiPending;
  /** @brief Rewraps primary screen lines for a new terminal column count. */
  void reflowPrimaryBufferToCols(int cols);

  // TUI / full-screen application support (vim, nano, less, top, ...).
  bool altScreen = false; // alternate screen buffer active
  bool decckm = false;    // DECCKM cursor-key application mode
  bool decawm = true;     // DECAWM auto-wrap mode
  bool keypadApp = false; // keypad application mode (\e= / \e>)
  int scrollTop = 0;      // 0-based inclusive top of scroll region
  int scrollBot = -1;     // 0-based inclusive bottom; -1 = whole screen
  int termRows = 24;
  int termCols = 80;
  int lastReportedRows = -1;
  int lastReportedCols = -1;
  // Saved primary screen state (restored on alt-screen exit).
  std::vector<std::string> savedLines;
  std::vector<std::vector<CharStyle>> savedLineColors;
  std::vector<unsigned char> savedLineIsAscii;
  std::vector<unsigned char> savedLineSoftWrap;
  int savedAltCols = 80;
  int savedAltRow = 0;
  int savedAltCol = 0;
  SDL_Color savedAltFg{255, 255, 255, 255};
  SDL_Color savedAltBg{0, 0, 0, 0};
  bool savedAltBold = false;
  bool savedAltUnderline = false;

  /** @brief Saves the primary terminal screen and activates the alternate screen. */
  void enterAltScreen();
  /** @brief Restores the saved primary screen after alternate screen use. */
  void leaveAltScreen();
  /** @brief Writes to pty. */
  void writeToPty(const std::string &data);
  /** @brief Updates pty size. */
  void updatePtySize();
  /** @brief Handles raw key event. */
  bool handleRawKeyEvent(mxApp &app, SDL_Event &e);
  /** @brief Encodes an SDL key press as bytes for the child terminal process. */
  std::string keyToPtyBytes(SDL_Keycode sym, Uint16 mod);

  std::atomic<bool> waitingForInput{false};
  std::string inputResult;

  // Mouse text selection state. Selection coordinates are
  // expressed as (row, col) inside outputLines using a fixed
  // cell grid identical to the renderer.
  bool selecting = false;    // mouse currently dragging
  bool hasSelection = false; // a finalized / live selection exists
  int selAnchorRow = 0;
  int selAnchorCol = 0;
  int selFocusRow = 0;
  int selFocusCol = 0;
  bool contextMenuOpen = false;
  SDL_Rect contextMenuArea{};
  /** @brief Returns the terminal content area inside its window. */
  SDL_Rect contentRect() const;
  /** @brief Returns the rectangle used to render scrollable terminal text. */
  SDL_Rect textViewportRect() const;
  /** @brief Converts a screen coordinate to a terminal text row and column. */
  bool pointToCell(int px, int py, int &row, int &col) const;
  /** @brief Orders the selection endpoints from start to end. */
  void normalizedSelection(int &r0, int &c0, int &r1, int &c1) const;
  /** @brief Returns selected text. */
  std::string getSelectedText() const;
  /** @brief Clears selection. */
  void clearSelection();
  /** @brief Renders selection. */
  void drawSelection(mxApp &app, const SDL_Rect &contentRect, int lineHeight,
                     int cellW);
  /** @brief Handles input directed at the terminal context menu. */
  bool contextMenuEvent(SDL_Event &event);
  /** @brief Renders context menu. */
  void drawContextMenu(mxApp &app);
  /** @brief Reports whether inline selectable input. */
  bool hasInlineSelectableInput() const;
  /** @brief Builds selectable input lines. */
  std::vector<std::string> buildSelectableInputLines(int maxWidth) const;
  /** @brief Selects able line text. */
  std::string selectableLineText(int row, int maxWidth) const;
  /** @brief Selects able line count. */
  int selectableLineCount(int maxWidth) const;
  /** @brief Calculates how many text rows fit in the current viewport. */
  int visibleOutputRowCapacity(int lineHeight, int maxWidth) const;
  /** @brief Reports whether a displayed line continues the preceding line. */
  bool outputLineIsSoftWrapped(int row) const;

  // Built-in nano-style text editor. When non-null the
  // terminal routes events / drawing to it.
  std::unique_ptr<TextEditor> editor;
  /** @brief Launches editor. */
  void launchEditor(const std::string &filename);
#ifndef FOR_WASM
  std::mutex inputMutex;
  std::condition_variable inputCondition;
#endif
#ifdef FOR_WASM
  // Multi-line input support
  std::string multiLineBuffer;
  bool isMultiLineInput = false;
  int blockDepth = 0;
  std::string continuationPrompt = ".. ";
#endif
#ifdef MASTERX_LSC
  std::unique_ptr<Interpreter> interpreter;
  LsCDesktop &lsCDesktop;
  std::filesystem::path lsCWorkingDirectory;
  bool lsCDirectoryChanged = false;
  std::string pendingSource;
  std::unordered_set<std::string> importedModuleNames;
  std::vector<std::pair<std::string, std::string>> importedModules;
  std::thread evaluationThread;
  std::atomic<bool> evaluationThreadFinished{false};
  /** @brief Represents the ls cevaluation component. */
  struct LsCEvaluation {
    /** @brief Represents the kind component. */
    enum class Kind { source, shell, script };
    std::string source;
    Kind kind;
    TerminalScriptReport report;
    std::vector<std::string> arguments;
  };
  std::optional<LsCEvaluation> pendingEvaluation;
  std::shared_ptr<LsCDesktop::Run> evaluationRun;
  std::atomic<bool> evaluationRunning{false};
  std::atomic<bool> evaluationInterrupted{false};
  std::deque<unsigned char> consoleInput;
  std::string consoleOutput;
  std::shared_ptr<ShellTerminal> shellTerminal;
  std::pair<int, int> shellDimensions{80, 24};
  std::string shellOutput;
  std::shared_ptr<ShellTerminal> shellScreenTerminal;
  bool consoleEof = false;
  /** @brief Registers the desktop bindings and configuration for an ls-c interpreter. */
  void configureLsCInterpreter(Interpreter &session);
  /** @brief Updates ls cprompt. */
  void updateLsCPrompt();
  /** @brief Runs ls cshell. */
  int runLsCShell(const std::string &command);
  /** @brief Calculates the input column after the ls-c prompt. */
  int lsCInlineInputColumn() const;
  /** @brief Calculates the screen rows required by the current ls-c input. */
  int lsCInputRows() const;
  /** @brief Renders ls cinput. */
  void drawLsCInput(mxApp &app, const SDL_Rect &viewport, int y, int lineHeight, int initialColumn);
  /** @brief Adds module search paths to the ls-c session. */
  void importLsCModulePaths(std::pair<std::string, std::string> paths);
  /** @brief Runs ls cscript. */
  int runLsCScript(const std::vector<std::string> &arguments);
  /** @brief Resets ls cinterpreter. */
  void resetLsCInterpreter();
  /** @brief Queues a line of ls-c source for evaluation. */
  void submitLsCLine(const std::string &line);
  /** @brief Starts ls cevaluation. */
  void startLsCEvaluation(std::string source,
                          LsCEvaluation::Kind kind = LsCEvaluation::Kind::source,
                          TerminalScriptReport report = {},
                          std::vector<std::string> arguments = {});
  /** @brief Runs ls cevaluations. */
  void runLsCEvaluations();
  /** @brief Reads ls cinput. */
  int readLsCInput();
  /** @brief Provides pending console input to the ls-c evaluation. */
  void submitLsCInput();
  /** @brief Adds interpreter output to the terminal buffer. */
  void appendLsCOutput(std::string_view output);
  /** @brief Moves buffered interpreter output into the visible terminal. */
  void drainLsCOutput();
  /** @brief Requests interruption of the running ls-c evaluation. */
  void interruptLsCEvaluation();
  /** @brief Reports whether cel foreground evaluation. */
  void cancelForegroundEvaluation();
#elif !defined(FOR_WASM)
  pid_t bashPID = 0;
  int pipe_in[2] = {0};
  int pipe_out[2] = {0};
  SDL_Thread *bashThread = 0;
  /** @brief Reads child shell output and passes it to the terminal buffer. */
  static int bashReaderThread(void *ptr);
  std::mutex outputMutex;
#endif
};
} // namespace mx

#endif
