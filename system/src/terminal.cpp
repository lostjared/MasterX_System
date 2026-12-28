#include "terminal.hpp"
#include "dimension.hpp"
#include "mx_system_bar.hpp"
#include "mx_window.hpp"
#include "terminal_tabs.hpp"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string_view>
#include <thread>
#include <utility>
#ifdef MASTERX_LSC
#include "shell_terminal.hpp"
#include "runtime_paths.hpp"
#ifdef _WIN32
#include "windows_shell.hpp"
#include <windows.h>
#else
#include "linux_shell.hpp"
#endif
#include <MXLex/scanner.hpp>
#include <MXParser/interpreter.hpp>
#include <MXParser/parser.hpp>
#include <fstream>
#include <iomanip>
#include <regex>
#endif
#ifdef FOR_WASM
#include "apps/cmd/cmd_shell.h"
#include "ast.hpp"
#include <emscripten.h>
extern "C" void forceFrameRender();

static mx::Terminal *g_activeTerminal = nullptr;

extern "C" {
EMSCRIPTEN_KEEPALIVE
void terminalPasteText(const char *text) {
  if (g_activeTerminal && text) {
    std::string pasteText(text);
    g_activeTerminal->insertText(pasteText);
  }
}
}
#endif

namespace {

std::filesystem::path defaultTerminalDirectory() {
#ifdef _WIN32
  auto environmentValue = [](const char *name) {
    char *value = nullptr;
    size_t length = 0;
    if (_dupenv_s(&value, &length, name) != 0 || !value)
      return std::string{};
    std::string result(value, length ? length - 1 : 0);
    std::free(value);
    return result;
  };
  const std::string userProfile = environmentValue("USERPROFILE");
  if (!userProfile.empty())
    return std::filesystem::path(userProfile);
  const std::string homeDrive = environmentValue("HOMEDRIVE");
  const std::string homePath = environmentValue("HOMEPATH");
  if (!homeDrive.empty() && !homePath.empty())
    return std::filesystem::path(homeDrive + homePath);
#else
  if (const char *home = std::getenv("HOME"); home && *home)
    return std::filesystem::path(home);
#endif

  std::error_code error;
  return std::filesystem::current_path(error);
}

} // namespace

template <typename T> T my_max(const T &a, const T &b) { return a > b ? a : b; }

template <typename T> T my_min(const T &a, const T &b) { return a < b ? a : b; }

// UTF-8 lead-byte length: returns 1..4 bytes for the codepoint that
// starts at byte b, or 1 for invalid/continuation bytes (treat as 1
// byte of garbage so we never get stuck).
static inline int utf8_lead_len(unsigned char b) {
  if ((b & 0x80) == 0x00)
    return 1;
  if ((b & 0xE0) == 0xC0)
    return 2;
  if ((b & 0xF0) == 0xE0)
    return 3;
  if ((b & 0xF8) == 0xF0)
    return 4;
  return 1;
}

// Number of UTF-8 codepoints in a byte string.
// Fast path: pure-ASCII strings (no high bit) have one cell per byte.
static int utf8_cell_count(const std::string &s) {
  bool pureAscii = true;
  for (size_t k = 0; k < s.size(); ++k) {
    if (static_cast<unsigned char>(s[k]) >= 0x80) {
      pureAscii = false;
      break;
    }
  }
  if (pureAscii)
    return static_cast<int>(s.size());
  int n = 0;
  for (size_t k = 0; k < s.size();) {
    int step = utf8_lead_len(static_cast<unsigned char>(s[k]));
    if (k + step > s.size())
      step = static_cast<int>(s.size() - k);
    if (step <= 0)
      step = 1;
    k += step;
    ++n;
  }
  return n;
}

// Convert a logical cell column to a byte offset in a UTF-8 string.
// If col is past the end of s, returns s.size().
// Fast path: pure-ASCII strings use 1:1 byte=cell mapping.
static size_t utf8_cell_to_byte(const std::string &s, int col) {
  if (col <= 0)
    return 0;
  bool pureAscii = true;
  for (size_t k = 0; k < s.size(); ++k) {
    if (static_cast<unsigned char>(s[k]) >= 0x80) {
      pureAscii = false;
      break;
    }
  }
  if (pureAscii) {
    size_t c = static_cast<size_t>(col);
    return c > s.size() ? s.size() : c;
  }
  size_t k = 0;
  int c = 0;
  while (k < s.size() && c < col) {
    int step = utf8_lead_len(static_cast<unsigned char>(s[k]));
    if (k + step > s.size())
      step = static_cast<int>(s.size() - k);
    if (step <= 0)
      step = 1;
    k += step;
    ++c;
  }
  return k;
}

namespace mx {

#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
int Terminal::is_echo_enabled() {
  struct termios tty;
  tcgetattr(slave_fd, &tty);
  return (tty.c_lflag & ECHO) != 0;
}
#endif

void Terminal::screenResize(int w, int h) {
  Window::screenResize(w, h);
  const bool fontScaleChanged = layoutFontScale_ != fontApp_.fontScalePercent;
  if (fontScaleChanged) {
    layoutFontScale_ = fontApp_.fontScalePercent;
    clearRunCache();
  }
  if (embedded_) {
    // The owning TerminalTabs controls the rect; only update the
    // PTY size so the running shell sees the new cell grid.
    updatePtySize();
    if (fontScaleChanged)
      scroll();
    return;
  }
  SDL_Rect rc;
  Window::getRect(rc);
  const int topLimit = kTitleBarHeight + 1;
  const int bottomLimit = h - 50;
  const int maxH = std::max(1, bottomLimit - topLimit);
  if (Window::isMaximized()) {
    // Fill the host window (under the menu bar, above the system bar).
    rc = {0, topLimit, w, maxH};
  } else if (rc.w <= 0 || rc.h <= 0) {
    // Initial layout: centered default size scaled to host.
    const int baseWidth = 1280;
    const int baseHeight = 720;
    float scaleX = static_cast<float>(w) / baseWidth;
    float scaleY = static_cast<float>(h) / baseHeight;
    rc.w = static_cast<int>(800 * scaleX);
    rc.h = static_cast<int>(505 * scaleY);
    rc.x = (w - rc.w) / 2;
    rc.y = (h - rc.h) / 2;
    if (rc.y < topLimit)
      rc.y = topLimit;
  } else {
    // Preserve the user's chosen size; clamp to fit the new host.
    if (rc.w > w)
      rc.w = w;
    if (rc.h > maxH)
      rc.h = maxH;
    if (rc.x < 0)
      rc.x = 0;
    if (rc.y < topLimit)
      rc.y = topLimit;
    if (rc.x + rc.w > w)
      rc.x = std::max(0, w - rc.w);
    if (rc.y + rc.h > bottomLimit)
      rc.y = std::max(topLimit, bottomLimit - rc.h);
  }
  this->setRect(rc);
  updatePtySize();
}

void Terminal::writeToPty(const std::string &data) {
  if (data.empty())
    return;
#ifdef MASTERX_LSC
  std::lock_guard lock(inputMutex);
  if (shellTerminal)
    shellTerminal->write(data);
#elif !defined(FOR_WASM)
  if (master_fd >= 0) {
    ssize_t r = ::write(master_fd, data.c_str(), data.size());
    (void)r;
  }
#endif
}

void Terminal::updatePtySize() {
#ifndef FOR_WASM
  if (!font)
    return;
#ifndef MASTERX_LSC
  if (master_fd < 0)
    return;
#endif
  SDL_Rect viewport = textViewportRect();
  if (viewport.w <= 0 || viewport.h <= 0)
    return;
  int cellH = mx::fontHeight(font);
  int cellW = 0;
  mx::textSize(font, "M", &cellW, nullptr);
  if (cellW <= 0)
    cellW = 8;
  if (cellH <= 0)
    cellH = 16;
  int contentW = std::max(cellW, viewport.w);
  int contentH = std::max(cellH, viewport.h);
  termCols = std::max(1, contentW / cellW);
  termRows = std::max(1, contentH / cellH);

  // Soft-wrap aware reflow: every continuation row is joined back
  // into its logical line and re-split at the new width, so this
  // is idempotent and safe to run on every geometry change (xterm
  // and konsole behave the same way).
  if (!altScreen && lastReportedCols > 0 && termCols != lastReportedCols) {
    reflowPrimaryBufferToCols(termCols);
    syncAnsiToOutput();
  }

  if (termRows == lastReportedRows && termCols == lastReportedCols)
    return;
  lastReportedRows = termRows;
  lastReportedCols = termCols;
#ifdef MASTERX_LSC
  {
    std::lock_guard lock(inputMutex);
    shellDimensions = {termCols, termRows};
    if (shellTerminal)
      shellTerminal->resize(termCols, termRows);
  }
#else
  struct winsize ws{};
  ws.ws_row = static_cast<unsigned short>(termRows);
  ws.ws_col = static_cast<unsigned short>(termCols);
  ws.ws_xpixel = static_cast<unsigned short>(viewport.w);
  ws.ws_ypixel = static_cast<unsigned short>(viewport.h);
  ioctl(master_fd, TIOCSWINSZ, &ws);

  // Mirror real terminal behavior: notify the foreground job-control
  // group that the terminal geometry changed so shells/apps refresh
  // COLUMNS/LINES and redraw immediately.
  pid_t fg_pgid = tcgetpgrp(master_fd);
  if (fg_pgid > 0)
    killpg(fg_pgid, SIGWINCH);
#endif
  if (altScreen) {
    // Resize alternate-screen grid to match new dimensions.
#ifdef MASTERX_LSC
    ansiLines.resize(termRows);
    ansiLineColors.resize(termRows);
    ansiLineIsAscii.resize(termRows, 1);
    ansiLineSoftWrap.resize(termRows, 0);
    ansiCursorRow = std::min(ansiCursorRow, termRows - 1);
    ansiCursorCol = std::min(ansiCursorCol, termCols - 1);
    scrollTop = std::min(scrollTop, termRows - 1);
    scrollBot = termRows - 1;
    syncAnsiToOutput();
#else
    if (static_cast<int>(ansiLines.size()) < termRows) {
      ansiLines.resize(termRows);
      ansiLineColors.resize(termRows);
    }
    if (scrollBot >= 0 && scrollBot >= termRows)
      scrollBot = termRows - 1;
#endif
  }
#endif
}

void Terminal::enterAltScreen() {
  if (altScreen)
    return;
  if (!ansiInitialized)
    initAnsiState();
  savedLines.swap(ansiLines);
  savedLineColors.swap(ansiLineColors);
  savedLineIsAscii.swap(ansiLineIsAscii);
  savedLineSoftWrap.swap(ansiLineSoftWrap);
  savedAltCols = termCols;
  savedAltRow = ansiCursorRow;
  savedAltCol = ansiCursorCol;
  savedAltFg = ansiCurrentColor;
  savedAltBg = ansiCurrentBg;
  savedAltBold = ansiBold;
  savedAltUnderline = ansiUnderline;

  altScreen = true;
  shellScrollbackLines_.clear();
  shellScrollbackColors_.clear();
  shellScrollbackSoftWrap_.clear();
  ansiLines.assign(termRows, std::string{});
  ansiLineColors.assign(ansiLines.size(), std::vector<CharStyle>{});
  ansiLineIsAscii.assign(ansiLines.size(), 1);
  ansiLineSoftWrap.assign(ansiLines.size(), 0);
  ansiCursorRow = 0;
  ansiCursorCol = 0;
  scrollTop = 0;
  scrollBot = static_cast<int>(ansiLines.size()) - 1;
  ansiCurrentColor = text_color;
  ansiCurrentBg = {0, 0, 0, 0};
  ansiBold = false;
  ansiUnderline = false;
  scrollOffset = 0;
  syncAnsiToOutput();
}

void Terminal::leaveAltScreen() {
  if (!altScreen)
    return;
  altScreen = false;
  ansiLines.swap(savedLines);
  ansiLineColors.swap(savedLineColors);
  ansiLineIsAscii.swap(savedLineIsAscii);
  ansiLineSoftWrap.swap(savedLineSoftWrap);
  ansiCursorRow = savedAltRow;
  ansiCursorCol = savedAltCol;
  ansiCurrentColor = savedAltFg;
  ansiCurrentBg = savedAltBg;
  ansiBold = savedAltBold;
  ansiUnderline = savedAltUnderline;
  savedLines.clear();
  savedLineColors.clear();
  savedLineIsAscii.clear();
  savedLineSoftWrap.clear();
  shellScrollbackLines_.clear();
  shellScrollbackColors_.clear();
  shellScrollbackSoftWrap_.clear();
  scrollTop = 0;
  scrollBot = -1;
  decckm = false;
  keypadApp = false;
  if (termCols != savedAltCols)
    reflowPrimaryBufferToCols(termCols);
  syncAnsiToOutput();
  scroll();
}

std::string Terminal::keyToPtyBytes(SDL_Keycode sym, Uint16 mod) {
  const bool ctrl = (mod & KMOD_CTRL) != 0;
  const bool alt = (mod & KMOD_ALT) != 0;
  // Build optional ALT prefix (ESC) per xterm convention.
  auto withAlt = [&](const std::string &s) -> std::string {
    return alt ? std::string("\x1b") + s : s;
  };
  auto cursorSeq = [&](char letter) -> std::string {
    return withAlt(decckm ? std::string("\x1bO") + letter
                          : std::string("\x1b[") + letter);
  };
  switch (sym) {
  case SDLK_RETURN:
    return withAlt("\r");
  case SDLK_KP_ENTER:
    return withAlt("\r");
  case SDLK_TAB:
    return withAlt("\t");
  case SDLK_BACKSPACE:
    return withAlt("\x7f");
  case SDLK_ESCAPE:
    return std::string("\x1b");
  case SDLK_UP:
    return cursorSeq('A');
  case SDLK_DOWN:
    return cursorSeq('B');
  case SDLK_RIGHT:
    return cursorSeq('C');
  case SDLK_LEFT:
    return cursorSeq('D');
  case SDLK_HOME:
    return withAlt(decckm ? "\x1bOH" : "\x1b[H");
  case SDLK_END:
    return withAlt(decckm ? "\x1bOF" : "\x1b[F");
  case SDLK_PAGEUP:
    return withAlt("\x1b[5~");
  case SDLK_PAGEDOWN:
    return withAlt("\x1b[6~");
  case SDLK_INSERT:
    return withAlt("\x1b[2~");
  case SDLK_DELETE:
    return withAlt("\x1b[3~");
  case SDLK_F1:
    return withAlt("\x1bOP");
  case SDLK_F2:
    return withAlt("\x1bOQ");
  case SDLK_F3:
    return withAlt("\x1bOR");
  case SDLK_F4:
    return withAlt("\x1bOS");
  case SDLK_F5:
    return withAlt("\x1b[15~");
  case SDLK_F6:
    return withAlt("\x1b[17~");
  case SDLK_F7:
    return withAlt("\x1b[18~");
  case SDLK_F8:
    return withAlt("\x1b[19~");
  case SDLK_F9:
    return withAlt("\x1b[20~");
  case SDLK_F10:
    return withAlt("\x1b[21~");
  case SDLK_F11:
    return withAlt("\x1b[23~");
  case SDLK_F12:
    return withAlt("\x1b[24~");
  default:
    break;
  }
  if (ctrl && sym >= SDLK_a && sym <= SDLK_z) {
    char c = static_cast<char>((sym - SDLK_a + 1) & 0x1f);
    return withAlt(std::string(1, c));
  }
  if (alt && sym >= SDLK_a && sym <= SDLK_z)
    return withAlt(std::string(1, static_cast<char>('a' + sym - SDLK_a)));
  if (ctrl) {
    switch (sym) {
    case SDLK_SPACE:
      return withAlt(std::string(1, '\0'));
    case SDLK_LEFTBRACKET:
      return withAlt("\x1b");
    case SDLK_BACKSLASH:
      return withAlt("\x1c");
    case SDLK_RIGHTBRACKET:
      return withAlt("\x1d");
    case SDLK_6:
      return withAlt("\x1e");
    // Don't send Ctrl+/- to terminal - these are reserved for font zoom
    case SDLK_MINUS:
    case SDLK_KP_MINUS:
    case SDLK_EQUALS:
    case SDLK_PLUS:
    case SDLK_KP_PLUS:
      return std::string{}; // Don't send to terminal
    default:
      break;
    }
  }
  return std::string{};
}

bool Terminal::handleRawKeyEvent(mxApp &app, SDL_Event &e) {
  (void)app;
  if (e.type == SDL_TEXTINPUT) {
    // Send plain typed text directly to the PTY.
    writeToPty(e.text.text);
    return true;
  }
  if (e.type == SDL_KEYDOWN) {
    const Uint16 mod = mx::eventKeyModifiers(e);
    const SDL_Keycode sym = mx::eventKey(e);
    // Let SDL_TEXTINPUT deliver printable characters for non-Ctrl/Alt
    // keypresses so we don't double-send them here.
    const bool printableKey = (sym >= SDLK_SPACE && sym <= SDLK_z) ||
                              sym == SDLK_RETURN || sym == SDLK_TAB ||
                              sym == SDLK_BACKSPACE || sym == SDLK_ESCAPE;
    const bool needsTranslation =
        (mod & (KMOD_CTRL | KMOD_ALT)) != 0 || sym == SDLK_UP ||
        sym == SDLK_DOWN || sym == SDLK_LEFT || sym == SDLK_RIGHT ||
        sym == SDLK_HOME || sym == SDLK_END || sym == SDLK_PAGEUP ||
        sym == SDLK_PAGEDOWN || sym == SDLK_INSERT || sym == SDLK_DELETE ||
        sym == SDLK_RETURN || sym == SDLK_KP_ENTER || sym == SDLK_TAB ||
        sym == SDLK_BACKSPACE || sym == SDLK_ESCAPE ||
        (sym >= SDLK_F1 && sym <= SDLK_F12);
    if (printableKey && !needsTranslation)
      return false; // wait for SDL_TEXTINPUT
    std::string seq = keyToPtyBytes(sym, mod);
    if (!seq.empty()) {
      writeToPty(seq);
      return true;
    }
  }
  return false;
}

Terminal::Terminal(mxApp &app) : Window(app), fontApp_(app)
#ifdef MASTERX_LSC
    , lsCDesktop(app.scriptDesktop)
#endif
{
  active = true;
  std::vector<std::string> col =
      app.config.splitByComma(app.config.itemAtKey("terminal", "color").value);
  text_color.r = static_cast<unsigned char>(atoi(col[0].c_str()));
  text_color.g = static_cast<unsigned char>(atoi(col[1].c_str()));
  text_color.b = static_cast<unsigned char>(atoi(col[2].c_str()));
  text_color.a = 255;

  font_name_ = app.term_font;
  font_size_ = 18;
  layoutFontScale_ = app.fontScalePercent;
  font = app.tryLoadFont(font_name_, font_size_);
  if (!font) {
    mx::system_err << "MasterX System Error: could not load system font.\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }

  Window::setCanResize(true);

  SDL_Rect rc;
  Window::getRect(rc);
  scroll();
#ifdef MASTERX_LSC
    lsCWorkingDirectory = defaultTerminalDirectory();
  updateLsCPrompt();
  applyAnsiData("ls-c REPL. Enter :help for commands.\r\n");
  resetLsCInterpreter();
#elif !defined(FOR_WASM)
  if (openpty(&master_fd, &slave_fd, NULL, NULL, NULL) == -1) {
    perror("Failed to create PTY");
    exit(1);
  }
  bashPID = fork();
  if (bashPID == -1) {
    perror("Failed to fork bash");
    exit(1);
  } else if (bashPID == 0) {
    close(master_fd);
    setsid();
    ioctl(slave_fd, TIOCSCTTY, 0);
    dup2(slave_fd, STDIN_FILENO);
    dup2(slave_fd, STDOUT_FILENO);
    dup2(slave_fd, STDERR_FILENO);
    close(slave_fd);
    // Identify ourselves as a real ANSI/xterm-compatible terminal so
    // full-screen programs (vim, nano, less, top, ...) emit proper
    // escape sequences instead of falling back to a dumb terminal.
    setenv("TERM", "xterm-256color", 1);
    setenv("COLORTERM", "truecolor", 1);
    unsetenv("LINES");
    unsetenv("COLUMNS");
    const char *currentPath = std::getenv("PATH");
    if (!currentPath ||
        std::string(currentPath).find("/app/bin") == std::string::npos) {
      std::string shellPath = "/app/bin";
      if (currentPath && currentPath[0] != '\0') {
        shellPath += ':';
        shellPath += currentPath;
      } else {
        shellPath += ":/usr/bin:/bin";
      }
      setenv("PATH", shellPath.c_str(), 1);
    }
    // Set PS1 via the environment so bash's *first* prompt already
    // uses our format -- avoids the double-prompt that resulted from
    // running an `export PS1=...` line after bash had already drawn
    // its default prompt.
    setenv("PS1", "\\u@\\h:\\W\\$ ", 1);
    const auto homeDirectory = defaultTerminalDirectory();
    std::error_code homeError;
    if (std::filesystem::is_directory(homeDirectory, homeError))
      chdir(homeDirectory.string().c_str());
    execlp("bash", "bash", NULL);
    perror("Failed to exec bash");
    exit(1);
  } else {
    close(slave_fd);
    // Push initial PTY window size so child knows our cell grid.
    updatePtySize();
  }
  bashThread = SDL_CreateThread(bashReaderThread, "bashReaderThread", this);
#endif
}

void Terminal::setWallpaper(SDL_Texture *tex) { wallpaper = tex; }

bool Terminal::cycleWallpaper(mxApp &app) {
  if (!dim)
    return false;
  const auto bgCsv = app.config.valueOr("desktop", "backgrounds");
  if (wallpaperCycleSource_ != bgCsv) {
    wallpaperCycleSource_ = bgCsv;
    wallpaperCycle_.clear();
    wallpaperCycleIndex_ = 0;
    std::vector<std::string> paths = app.config.splitByComma(bgCsv);
    for (std::string path : paths) {
      while (!path.empty() &&
             std::isspace(static_cast<unsigned char>(path.front()))) {
        path.erase(path.begin());
      }
      while (!path.empty() &&
             std::isspace(static_cast<unsigned char>(path.back()))) {
        path.pop_back();
      }
      if (path.empty()) {
        continue;
      }
      wallpaperCycle_.push_back(std::move(path));
    }
  }

  if (wallpaperCycle_.empty()) {
    return false;
  }

  SDL_Texture *next = loadTexture(app, wallpaperCycle_[wallpaperCycleIndex_]);
  wallpaperCycleIndex_ = (wallpaperCycleIndex_ + 1) % wallpaperCycle_.size();
  if (!next) {
    return false;
  }

  dim->replaceWallpaper(next, true);
  if (ownerTabs_)
    ownerTabs_->setWallpaper(next);
  setWallpaper(next);
  return true;
}

void Terminal::pasteFromClipboard() {
#ifdef FOR_WASM
  EM_ASM({
    navigator.clipboard.readText()
        .then(function(text) {
          if (text && text.length > 0) {
            var cleanText = text.split(String.fromCharCode(13))
                                .join("")
                                .split(String.fromCharCode(10))
                                .join("");
            Module.ccall('terminalPasteText', null, ['string'], [cleanText]);
          }
        })
        .catch(function(err) { console.log('Clipboard read failed:', err); });
  });
#else
  char *clipboardText = SDL_GetClipboardText();
  if (clipboardText && clipboardText[0] != '\0') {
    std::string pasteText(clipboardText);
#ifdef MASTERX_LSC
    {
      std::lock_guard lock(inputMutex);
      if (shellTerminal) {
        // Console input uses CR for Enter. Fold CRLF into one keypress.
        std::string normalized;
        for (size_t i = 0; i < pasteText.size(); ++i) {
          const char c = pasteText[i];
          if (c == '\r' && i + 1 < pasteText.size() && pasteText[i + 1] == '\n')
            ++i;
          normalized.push_back(c == '\n' ? '\r' : c);
        }
        shellTerminal->write(normalized);
        SDL_free(clipboardText);
        return;
      }
    }
#elif !defined(MASTERX_LSC) && !defined(FOR_WASM)
    // PTY raw mode: send directly to the shell. Normalize CRLF/CR
    // to LF so multi-line pastes are interpreted as Enter presses
    // by the running program (just like xterm/gnome-terminal).
    if (master_fd > 0 && !waitingForInput) {
      std::string normalized;
      normalized.reserve(pasteText.size());
      for (size_t i = 0; i < pasteText.size(); ++i) {
        char c = pasteText[i];
        if (c == '\r') {
          normalized.push_back('\n');
          if (i + 1 < pasteText.size() && pasteText[i + 1] == '\n')
            ++i; // skip LF of CRLF
        } else {
          normalized.push_back(c);
        }
      }
      writeToPty(normalized);
      SDL_free(clipboardText);
      return;
    }
#endif
    // Cooked / built-in input() mode fallback: edit local buffer.
    for (char c : pasteText) {
      if (c != '\r' && c != '\n') {
        inputText.insert(cursorPosition, 1, c);
        cursorPosition++;
      }
    }
    scroll();
  }
  SDL_free(clipboardText);
#endif
}

void Terminal::copyToClipboard() {
  if (hasSelection) {
    copySelectionToClipboard();
    return;
  }
#ifdef FOR_WASM
  std::string allText = orig_text;
  EM_ASM(
      {
        var text = UTF8ToString($0);
        navigator.clipboard.writeText(text)
            .then(function() { console.log('Copied to clipboard'); })
            .catch(
                function(err) { console.log('Clipboard write failed:', err); });
      },
      allText.c_str());
#else
  SDL_SetClipboardText(orig_text.c_str());
#endif
}

void Terminal::insertText(const std::string &text) {
  for (char c : text) {
    if (c != '\r' && c != '\n') {
      inputText.insert(cursorPosition, 1, c);
      cursorPosition++;
    }
  }
  scroll();
}

bool Terminal::setFontSize(int size) {
  if (size < kMinFontSize)
    size = kMinFontSize;
  if (size > kMaxFontSize)
    size = kMaxFontSize;
  if (size == font_size_)
    return false;

  TTF_Font *newFont = fontApp_.tryLoadFont(font_name_, size);
  if (!newFont) {
    mx::system_err << "MasterX System Error: could not resize terminal font to "
                   << size << "\n";
    mx::system_err.flush();
    return false;
  }

  if (font) {
    fontApp_.closeFont(font);
  }
  font = newFont;
  font_size_ = size;
  clearRunCache();
  updatePtySize();
  scroll();
  return true;
}

bool Terminal::adjustFontSize(int delta) {
  if (delta == 0)
    return false;
  return setFontSize(font_size_ + delta);
}

SDL_Rect Terminal::contentRect() const {
  SDL_Rect rect;
  const_cast<Terminal *>(this)->Window::getRect(rect);
  if (embedded_)
    return rect;

  const int top = kTitleBarHeight + 1;
  return {rect.x + 1, rect.y + top, std::max(0, rect.w - 2),
          std::max(0, rect.h - top - 1)};
}

SDL_Rect Terminal::textViewportRect() const {
  const auto rect = contentRect();
  return {rect.x + 5, rect.y + 5, std::max(0, rect.w - 10 - scrollBarWidth),
          std::max(0, rect.h - 10)};
}

bool Terminal::pointToCell(int px, int py, int &row, int &col) const {
  if (!font)
    return false;
  SDL_Rect viewport = textViewportRect();
  if (px < viewport.x || px >= viewport.x + viewport.w)
    return false;
  if (py < viewport.y || py >= viewport.y + viewport.h)
    return false;
  int lineH = mx::fontHeight(const_cast<TTF_Font *>(font));
  if (lineH <= 0)
    lineH = 16;
  int cellW = 0;
  mx::textSize(const_cast<TTF_Font *>(font), "M", &cellW, nullptr);
  if (cellW <= 0)
    cellW = 8;
  int relY = py - viewport.y;
  int relX = px - viewport.x;
  if (relY < 0)
    relY = 0;
  if (relX < 0)
    relX = 0;
  int visibleRow = relY / lineH;
  int absCol = relX / cellW;
  if (absCol < 0)
    absCol = 0;
  int maxWidth = viewport.w;

#ifdef FOR_WASM
  if (!hasInlineSelectableInput()) {
    std::vector<std::string> inputLines = buildSelectableInputLines(maxWidth);
    if (!inputLines.empty()) {
      int outputRows = visibleOutputRowCapacity(lineH, maxWidth);
      if (visibleRow >= outputRows) {
        int inputRow = visibleRow - outputRows;
        if (inputRow < 0)
          inputRow = 0;
        if (inputRow >= static_cast<int>(inputLines.size()))
          inputRow = static_cast<int>(inputLines.size()) - 1;
        row = static_cast<int>(outputLines.size()) + inputRow;
        col = absCol;
        return true;
      }
    }
  }
#endif

  int absRow = visibleRow + ((altScreen && shellScreenTerminal) ? scrollOffset
                                                                  : (altScreen ? 0 : scrollOffset));
  int total = selectableLineCount(maxWidth);
  if (total == 0)
    return false;
  if (absRow < 0)
    absRow = 0;
  if (absRow >= total)
    absRow = total - 1;
  const auto line = selectableLineText(absRow, maxWidth);
  if (line.empty()) {
    row = absRow;
    col = 0;
    return true;
  }
  if (absCol > static_cast<int>(line.size()))
    absCol = static_cast<int>(line.size());
  row = absRow;
  col = absCol;
  return true;
}

bool Terminal::hasInlineSelectableInput() const {
#ifdef FOR_WASM
  return waitingForInput && !orig_text.empty() && orig_text.back() != '\n';
#else
  return false;
#endif
}

std::vector<std::string>
Terminal::buildSelectableInputLines(int maxWidth) const {
  std::vector<std::string> lines;
#ifdef FOR_WASM
  if (hasInlineSelectableInput())
    return lines;
  if (!font) {
    lines.push_back((waitingForInput ? "" : prompt) + inputText);
    return lines;
  }

  const int margin = 5;
  int availableWidth = maxWidth - margin * 2;
  if (availableWidth < 1)
    availableWidth = 1;

  auto appendWrappedLine = [&](const std::string &prefix,
                               const std::string &text) {
    int prefixWidth = 0;
    mx::textSize(const_cast<TTF_Font *>(font), prefix.c_str(), &prefixWidth,
                 nullptr);

    if (text.empty()) {
      lines.push_back(prefix);
      return;
    }

    size_t pos = 0;
    bool firstVisualLine = true;
    while (pos < text.size()) {
      std::string chunk;
      int currentWidth = 0;
      int lineWidth =
          firstVisualLine ? availableWidth - prefixWidth : availableWidth;
      if (lineWidth < 1)
        lineWidth = 1;

      while (pos < text.size()) {
        std::string testChunk = chunk + text[pos];
        mx::textSize(const_cast<TTF_Font *>(font), testChunk.c_str(),
                     &currentWidth, nullptr);
        if (currentWidth > lineWidth) {
          if (chunk.empty()) {
            chunk += text[pos++];
          }
          break;
        }
        chunk = std::move(testChunk);
        ++pos;
      }

      lines.push_back(firstVisualLine ? prefix + chunk : chunk);
      firstVisualLine = false;
    }
  };

  if (inputText.find('\n') != std::string::npos) {
    bool firstLogicalLine = true;
    size_t pos = 0;
    while (true) {
      size_t next = inputText.find('\n', pos);
      std::string segment = (next == std::string::npos)
                                ? inputText.substr(pos)
                                : inputText.substr(pos, next - pos);
      appendWrappedLine(firstLogicalLine ? (waitingForInput ? "" : prompt)
                                         : continuationPrompt,
                        segment);
      if (next == std::string::npos)
        break;
      pos = next + 1;
      firstLogicalLine = false;
    }
  } else {
    appendWrappedLine(waitingForInput ? "" : prompt, inputText);
  }

  if (lines.empty()) {
    lines.push_back(waitingForInput ? "" : prompt);
  }
#else
  (void)maxWidth;
#endif
  return lines;
}

std::string Terminal::selectableLineText(int row, int maxWidth) const {
  if (row < 0)
    return "";

  const int outputCount = static_cast<int>(outputLines.size());
  if (row < outputCount) {
#ifdef FOR_WASM
    if (hasInlineSelectableInput() && row == outputCount - 1) {
      return outputLines[row] + inputText;
    }
#endif
    return outputLines[row];
  }

  std::vector<std::string> inputLines = buildSelectableInputLines(maxWidth);
  int inputRow = row - outputCount;
  if (inputRow < 0 || inputRow >= static_cast<int>(inputLines.size()))
    return "";
  return inputLines[inputRow];
}

bool Terminal::outputLineIsSoftWrapped(int row) const {
  if (row < 0)
    return false;
  if (altScreen && shellScreenTerminal) {
    const int scrollbackCount = static_cast<int>(shellScrollbackLines_.size());
    if (row < scrollbackCount) {
      return row < static_cast<int>(shellScrollbackSoftWrap_.size()) &&
             shellScrollbackSoftWrap_[row] != 0;
    }
    const int screenRow = row - scrollbackCount;
    return screenRow >= 0 &&
           screenRow < static_cast<int>(ansiLineSoftWrap.size()) &&
           ansiLineSoftWrap[screenRow] != 0;
  }
  return row < static_cast<int>(ansiLineSoftWrap.size()) &&
         ansiLineSoftWrap[row] != 0;
}

int Terminal::selectableLineCount(int maxWidth) const {
  return static_cast<int>(outputLines.size()) +
         static_cast<int>(buildSelectableInputLines(maxWidth).size());
}

int Terminal::visibleOutputRowCapacity(int lineHeight, int maxWidth) const {
  if (lineHeight <= 0)
    return 0;

  SDL_Rect viewport = textViewportRect();
  if (viewport.h < lineHeight)
    return 0;

#ifdef FOR_WASM
  if (!hasInlineSelectableInput()) {
    int inputRows =
        static_cast<int>(buildSelectableInputLines(maxWidth).size());
    if (inputRows < 1)
      inputRows = 1;
    int capacity = viewport.h / lineHeight - inputRows;
    if (capacity < 0)
      capacity = 0;
    // Number of output rows that draw() will actually render.
    int available = static_cast<int>(outputLines.size()) - scrollOffset;
    if (available < 0)
      available = 0;
    int drawn = available < capacity ? available : capacity;
    if (drawn < 0)
      drawn = 0;
    return drawn;
  }
#endif
  (void)maxWidth;
  int visibleRows = viewport.h / lineHeight;
  if (visibleRows < 1)
    visibleRows = 1;
  return visibleRows;
}

void Terminal::normalizedSelection(int &r0, int &c0, int &r1, int &c1) const {
  r0 = selAnchorRow;
  c0 = selAnchorCol;
  r1 = selFocusRow;
  c1 = selFocusCol;
  if (r1 < r0 || (r1 == r0 && c1 < c0)) {
    std::swap(r0, r1);
    std::swap(c0, c1);
  }
}

std::string Terminal::getSelectedText() const {
  if (!hasSelection)
    return "";
  int r0, c0, r1, c1;
  normalizedSelection(r0, c0, r1, c1);
  std::string out;
  SDL_Rect viewport = textViewportRect();
  int maxWidth = viewport.w;
  int total = selectableLineCount(maxWidth);
  for (int r = r0; r <= r1 && r < total; ++r) {
    std::string line = selectableLineText(r, maxWidth);
    int len = static_cast<int>(line.size());
    int startC = (r == r0) ? c0 : 0;
    int endC = (r == r1) ? c1 + 1 : len;
    if (startC < 0)
      startC = 0;
    if (endC > len)
      endC = len;
    if (startC < endC)
      out.append(line, startC, endC - startC);
    // A terminal soft-wrap is a visual row break, not a real newline. Keep
    // it joined when copying so wrapped text pastes as one logical line.
    if (r != r1 && !outputLineIsSoftWrapped(r + 1))
      out.push_back('\n');
  }
  return out;
}

void Terminal::copySelectionToClipboard() {
  std::string sel = getSelectedText();
  if (sel.empty())
    return;
#ifdef FOR_WASM
  EM_ASM(
      {
        var text = UTF8ToString($0);
        navigator.clipboard.writeText(text)
            .then(function(){})
            .catch(function(err){});
      },
      sel.c_str());
#else
  SDL_SetClipboardText(sel.c_str());
#endif
}

void Terminal::clearSelection() {
  selecting = false;
  hasSelection = false;
  contextMenuOpen = false;
  selAnchorRow = selAnchorCol = 0;
  selFocusRow = selFocusCol = 0;
}

bool Terminal::contextMenuEvent(SDL_Event &event) {
  const auto viewport = textViewportRect();
  if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_RIGHT) {
    const SDL_Point point{static_cast<int>(event.button.x), static_cast<int>(event.button.y)};
    if (!SDL_PointInRect(&point, &viewport))
      return false;
    const int lineHeight = std::max(1, mx::fontHeight(font));
    const int width = std::max(120, lineHeight * 8);
    const int height = lineHeight * 2 + 4;
    contextMenuArea = {
        std::clamp(point.x, viewport.x, viewport.x + viewport.w - width),
        std::clamp(point.y, viewport.y, viewport.y + viewport.h - height), width, height};
    contextMenuOpen = true;
    return true;
  }
  if (!contextMenuOpen)
    return false;
  if (event.type == SDL_KEYDOWN && mx::eventKey(event) == SDLK_ESCAPE) {
    contextMenuOpen = false;
    return true;
  }
  if (event.type == SDL_MOUSEBUTTONDOWN) {
    const SDL_Point point{static_cast<int>(event.button.x), static_cast<int>(event.button.y)};
    const bool inside = SDL_PointInRect(&point, &contextMenuArea);
    contextMenuOpen = false;
    if (inside && event.button.button == SDL_BUTTON_LEFT) {
      const int lineHeight = std::max(1, mx::fontHeight(font));
      const int row = (point.y - contextMenuArea.y - 2) / lineHeight;
      if (row == 0) {
        copyToClipboard();
        return true;
      }
      if (row == 1) {
        pasteFromClipboard();
        return true;
      }
    }
  }
  return false;
}

void Terminal::drawContextMenu(mxApp &app) {
  if (!contextMenuOpen)
    return;
  const int lineHeight = std::max(1, mx::fontHeight(font));
  static constexpr const char *labels[] = {"Copy", "Paste"};
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
  SDL_SetRenderDrawColor(app.ren, 42, 47, 60, 255);
  SDL_RenderFillRect(app.ren, &contextMenuArea);
  int mouseX = 0;
  int mouseY = 0;
  mx::getMousePosition(&mouseX, &mouseY);
  const SDL_Point pointer{mouseX, mouseY};
  for (int row = 0; row < 2; ++row) {
    const SDL_Rect item{contextMenuArea.x + 2, contextMenuArea.y + 2 + row * lineHeight,
                        contextMenuArea.w - 4, lineHeight};
    if (SDL_PointInRect(&pointer, &item)) {
      SDL_SetRenderDrawColor(app.ren, 72, 104, 151, 255);
      SDL_RenderFillRect(app.ren, &item);
    }
    renderText(app, labels[row], item.x + 6, item.y);
  }
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_NONE);
}

void Terminal::drawSelection(mxApp &app, const SDL_Rect &viewport,
                             int lineHeight, int cellW) {
  if (!hasSelection)
    return;
  int r0, c0, r1, c1;
  normalizedSelection(r0, c0, r1, c1);
  int maxWidth = viewport.w;
  int total = selectableLineCount(maxWidth);
  int outputCount = static_cast<int>(outputLines.size());
  int baseRow = (altScreen && shellScreenTerminal) ? scrollOffset
                                                  : (altScreen ? 0 : scrollOffset);
  int inputBaseRow = visibleOutputRowCapacity(lineHeight, maxWidth);
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
  const SDL_Color selection = isClassic() ? SDL_Color{40, 135, 67, 110}
                                          : SDL_Color{100, 100, 200, 110};
  SDL_SetRenderDrawColor(app.ren, selection.r, selection.g, selection.b, selection.a);
  for (int r = r0; r <= r1 && r < total; ++r) {
    int y = 0;
    if (r < outputCount) {
      int screenRow = r - baseRow;
      if (screenRow < 0)
        continue;
      y = viewport.y + screenRow * lineHeight;
    } else {
      int inputRow = r - outputCount;
      y = viewport.y + (inputBaseRow + inputRow) * lineHeight;
    }
    if (y + lineHeight <= viewport.y)
      continue;
    if (y >= viewport.y + viewport.h)
      break;
    std::string line = selectableLineText(r, maxWidth);
    int lineLen = static_cast<int>(line.size());
    if (lineLen == 0)
      continue;
    int startC = (r == r0) ? c0 : 0;
    int endC = (r == r1) ? c1 + 1 : lineLen;
    if (startC < 0)
      startC = 0;
    if (startC > lineLen)
      startC = lineLen;
    if (endC > lineLen)
      endC = lineLen;
    if (endC < startC)
      endC = startC;
    int x = viewport.x + startC * cellW;
    int w = (endC - startC) * cellW;
    if (w < 1)
      w = 1;
    SDL_Rect sr{x, y, w, lineHeight};
    SDL_RenderFillRect(app.ren, &sr);
  }
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_NONE);
}

std::string Terminal::getInput() {
  waitingForInput = true;
  inputResult.clear();

#ifdef FOR_WASM
  scroll();
  forceFrameRender();

  while (waitingForInput) {
    forceFrameRender();
    emscripten_sleep(16);
  }
#else
  std::unique_lock<std::mutex> lock(inputMutex);
  inputCondition.wait(lock, [this]() { return !waitingForInput; });
#endif

  return inputResult;
}

void Terminal::sendCommand(const std::string &cmd) {
#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
  int bytes = 0;
  while (bytes < static_cast<int>(cmd.size())) {
    int wrote = write(master_fd, cmd.c_str(), cmd.size());
    if (wrote < 0) {
      mx::system_err << "MasterX: System error could write.\n";
      return;
    }
    bytes += wrote;
  }
#endif
}

std::string Terminal::handleBackspaces(const std::string &str) {
  std::string result;
  for (char c : str) {
    if (c == '\b') {
      if (!result.empty()) {
        result.pop_back();
      }
    } else {
      result += c;
    }
  }
  return result;
}

std::string cleanTerminalOutput(const std::string &input) {
  std::regex ps1LineRegex(R"((export PS1=.*))");
  return std::regex_replace(input, ps1LineRegex, "");
}

static SDL_Color ansiIndexedColor(int index) {
  static constexpr SDL_Color palette[] = {
      {0, 0, 0, 255},      {205, 49, 49, 255},  {13, 188, 121, 255},
      {229, 229, 16, 255}, {36, 114, 200, 255}, {188, 63, 188, 255},
      {17, 168, 205, 255}, {229, 229, 229, 255},
      {102, 102, 102, 255}, {241, 76, 76, 255}, {35, 209, 139, 255},
      {245, 245, 67, 255}, {59, 142, 234, 255}, {214, 112, 214, 255},
      {41, 184, 219, 255}, {255, 255, 255, 255}};
  if (index < 16)
    return palette[index];
  if (index >= 232) {
    const auto gray = static_cast<Uint8>((index - 232) * 10 + 8);
    return {gray, gray, gray, 255};
  }
  constexpr Uint8 levels[] = {0, 95, 135, 175, 215, 255};
  const int offset = index - 16;
  return {levels[offset / 36], levels[(offset / 6) % 6], levels[offset % 6], 255};
}

static std::vector<std::string_view> splitAnsiParameters(std::string_view input, char separator) {
  std::vector<std::string_view> result;
  for (;;) {
    const auto end = input.find(separator);
    result.push_back(input.substr(0, end));
    if (end == std::string_view::npos)
      return result;
    input.remove_prefix(end + 1);
  }
}

static int ansiParameter(std::string_view parameter) {
  if (parameter.empty())
    return -1;
  int result = -1;
  const auto parsed = std::from_chars(parameter.data(), parameter.data() + parameter.size(), result);
  return parsed.ec == std::errc{} && parsed.ptr == parameter.data() + parameter.size() ? result : -1;
}

static void setAnsiExtendedColor(SDL_Color &color, const std::vector<std::string_view> &parameters,
                                 size_t modeIndex, bool subparameters) {
  if (modeIndex + 1 >= parameters.size())
    return;
  const int mode = ansiParameter(parameters[modeIndex]);
  size_t start = modeIndex + 1;
  if (mode == 5) {
    const int index = ansiParameter(parameters[start]);
    if (index >= 0 && index <= 255)
      color = ansiIndexedColor(index);
  } else if (mode == 2) {
    // The colon form may include a color-space field before the RGB channels.
    if (subparameters && parameters.size() - start >= 4)
      ++start;
    if (start + 2 >= parameters.size())
      return;
    const int r = ansiParameter(parameters[start]);
    const int g = ansiParameter(parameters[start + 1]);
    const int b = ansiParameter(parameters[start + 2]);
    if (r >= 0 && g >= 0 && b >= 0)
      color = {static_cast<Uint8>(std::min(r, 255)), static_cast<Uint8>(std::min(g, 255)),
               static_cast<Uint8>(std::min(b, 255)), 255};
  }
}

void Terminal::applyAnsiStyle(std::string_view params) {
  const auto attributes = splitAnsiParameters(params, ';');
  for (size_t k = 0; k < attributes.size(); ++k) {
    const auto attribute = attributes[k];
    if (attribute.find(':') != std::string_view::npos) {
      const auto subparameters = splitAnsiParameters(attribute, ':');
      const int code = ansiParameter(subparameters.front());
      if (code == 38 || code == 48)
        setAnsiExtendedColor(code == 38 ? ansiCurrentColor : ansiCurrentBg, subparameters, 1, true);
      continue;
    }

    const int code = attribute.empty() ? 0 : ansiParameter(attribute);
    if (code == 38 || code == 48) {
      setAnsiExtendedColor(code == 38 ? ansiCurrentColor : ansiCurrentBg, attributes, k + 1, false);
      if (k + 1 < attributes.size()) {
        const int mode = ansiParameter(attributes[k + 1]);
        const size_t consumed = mode == 2 ? 4 : mode == 5 ? 2 : 1;
        k += std::min(attributes.size() - k - 1, consumed);
      }
    } else if (code == 0) {
      ansiCurrentColor = text_color;
      ansiCurrentBg = {0, 0, 0, 0};
      ansiBold = ansiUnderline = false;
    } else if (code == 1 || code == 22) {
      ansiBold = code == 1;
    } else if (code == 4 || code == 24) {
      ansiUnderline = code == 4;
    } else if (code == 39) {
      ansiCurrentColor = text_color;
    } else if (code == 49) {
      ansiCurrentBg = {0, 0, 0, 0};
    } else if (code >= 30 && code <= 37) {
      ansiCurrentColor = ansiIndexedColor(code - 30);
    } else if (code >= 90 && code <= 97) {
      ansiCurrentColor = ansiIndexedColor(code - 90 + 8);
    } else if (code >= 40 && code <= 47) {
      ansiCurrentBg = ansiIndexedColor(code - 40);
    } else if (code >= 100 && code <= 107) {
      ansiCurrentBg = ansiIndexedColor(code - 100 + 8);
    }
  }
}

void Terminal::initAnsiState() {
  ansiLines = outputLines;
  ansiLineColors.clear();
  ansiLineColors.reserve(ansiLines.size());
  ansiLineIsAscii.assign(ansiLines.size(), 0);
  ansiLineSoftWrap.assign(ansiLines.size(), 0);
  CharStyle defStyle{text_color, {0, 0, 0, 0}, false, false};
  for (size_t i = 0; i < ansiLines.size(); ++i) {
    ansiLineColors.emplace_back(ansiLines[i].size(), defStyle);
    bool ascii = true;
    for (unsigned char c : ansiLines[i]) {
      if (c >= 0x80) {
        ascii = false;
        break;
      }
    }
    ansiLineIsAscii[i] = ascii ? 1 : 0;
  }
  if (ansiLines.empty()) {
    ansiLines.emplace_back("");
    ansiLineColors.emplace_back();
    ansiLineIsAscii.push_back(1);
    ansiLineSoftWrap.push_back(0);
  }
  ansiCursorRow = static_cast<int>(ansiLines.size()) - 1;
  ansiCursorCol = static_cast<int>(ansiLines.back().size());
  ansiSavedRow = ansiCursorRow;
  ansiSavedCol = ansiCursorCol;
  ansiCurrentColor = text_color;
  ansiCurrentBg = {0, 0, 0, 0};
  ansiBold = false;
  ansiUnderline = false;
  ansiInitialized = true;
}

void Terminal::reflowPrimaryBufferToCols(int cols) {
  if (!ansiInitialized || altScreen)
    return;
  if (cols < 1)
    cols = 1;

  // Make sure parallel arrays are sized.
  if (ansiLineColors.size() < ansiLines.size())
    ansiLineColors.resize(ansiLines.size());
  if (ansiLineIsAscii.size() < ansiLines.size())
    ansiLineIsAscii.resize(ansiLines.size(), 1);
  if (ansiLineSoftWrap.size() < ansiLines.size())
    ansiLineSoftWrap.resize(ansiLines.size(), 0);

  const int oldCursorRow = ansiCursorRow;
  const int oldCursorCol = ansiCursorCol;

  // ---------------------------------------------------------------
  // Step 1: collapse the visible buffer into LOGICAL lines by
  // joining every run of soft-wrapped continuations back into the
  // line that originated them. This is the same trick xterm and
  // konsole use: a "logical" line is the longest sequence of rows
  // where every row after the first has the soft-wrap flag set.
  //
  // For each logical line we also remember which column (in the
  // joined cell stream) the cursor was sitting at, so we can place
  // it correctly after the re-split below.
  // ---------------------------------------------------------------
  struct LogicalLine {
    std::string text;
    std::vector<CharStyle> styles;
    // -1 if the cursor is not on this logical line, otherwise the
    // cursor column within the joined cell stream.
    int cursorCell = -1;
  };

  std::vector<LogicalLine> logical;
  logical.reserve(ansiLines.size());
  const std::vector<CharStyle> noStyles;

  for (int i = 0; i < static_cast<int>(ansiLines.size()); ++i) {
    const std::string &line = ansiLines[i];
    const std::vector<CharStyle> &styles =
        (i < static_cast<int>(ansiLineColors.size()))
            ? ansiLineColors[i]
            : noStyles;

    bool isContinuation =
        (i > 0 && i < static_cast<int>(ansiLineSoftWrap.size()) &&
         ansiLineSoftWrap[i] != 0);

    if (!isContinuation || logical.empty()) {
      logical.emplace_back();
    }

    LogicalLine &ll = logical.back();
    int prevCells = utf8_cell_count(ll.text);
    ll.text.append(line);
    // Append styles, padding with default style if shorter than
    // text (defensive — they should normally match byte for byte).
    CharStyle defStyle{text_color, {0, 0, 0, 0}, false, false};
    if (!line.empty()) {
      size_t add = line.size();
      size_t haveStyles = std::min(add, styles.size());
      ll.styles.insert(ll.styles.end(), styles.begin(),
                       styles.begin() + haveStyles);
      if (haveStyles < add) {
        ll.styles.insert(ll.styles.end(), add - haveStyles, defStyle);
      }
    }

    if (i == oldCursorRow) {
      ll.cursorCell = prevCells + oldCursorCol;
    }
  }

  // ---------------------------------------------------------------
  // Step 2: re-split each logical line at the new column width,
  // marking every segment past the first as a soft-wrap
  // continuation. Empty logical lines become a single empty row
  // with softWrap=0 (they were a hard break).
  // ---------------------------------------------------------------
  std::vector<std::string> newLines;
  std::vector<std::vector<CharStyle>> newColors;
  std::vector<unsigned char> newAscii;
  std::vector<unsigned char> newSoftWrap;
  newLines.reserve(logical.size());
  newColors.reserve(logical.size());
  newAscii.reserve(logical.size());
  newSoftWrap.reserve(logical.size());

  int newCursorRow = 0;
  int newCursorCol = 0;
  bool placedCursor = false;

  for (const LogicalLine &ll : logical) {
    const int cells = utf8_cell_count(ll.text);
    int segmentCount = (cells <= 0) ? 1 : (cells + cols - 1) / cols;

    int segmentBaseRow = static_cast<int>(newLines.size());

    if (cells == 0) {
      newLines.emplace_back("");
      newColors.emplace_back();
      newAscii.push_back(1);
      newSoftWrap.push_back(0);
    } else {
      for (int seg = 0; seg < segmentCount; ++seg) {
        int startCell = seg * cols;
        int endCell = std::min(cells, startCell + cols);
        size_t startByte = utf8_cell_to_byte(ll.text, startCell);
        size_t endByte = utf8_cell_to_byte(ll.text, endCell);
        if (startByte > ll.text.size())
          startByte = ll.text.size();
        if (endByte > ll.text.size())
          endByte = ll.text.size();
        if (endByte < startByte)
          endByte = startByte;

        newLines.push_back(ll.text.substr(startByte, endByte - startByte));

        std::vector<CharStyle> segStyles;
        if (startByte < ll.styles.size()) {
          size_t clippedEnd = std::min(endByte, ll.styles.size());
          if (clippedEnd > startByte) {
            segStyles.insert(segStyles.end(), ll.styles.begin() + startByte,
                             ll.styles.begin() + clippedEnd);
          }
        }
        newColors.push_back(std::move(segStyles));

        bool ascii = true;
        for (unsigned char c : newLines.back()) {
          if (c >= 0x80) {
            ascii = false;
            break;
          }
        }
        newAscii.push_back(ascii ? 1 : 0);
        // First segment is a hard break (or BOF); the rest
        // are soft-wrap continuations.
        newSoftWrap.push_back(seg == 0 ? 0 : 1);
      }
    }

    if (!placedCursor && ll.cursorCell >= 0) {
      int seg = ll.cursorCell / cols;
      int colInSeg = ll.cursorCell % cols;
      if (seg >= segmentCount) {
        seg = std::max(0, segmentCount - 1);
        colInSeg = std::min(cols - 1, cells - seg * cols);
        if (colInSeg < 0)
          colInSeg = 0;
      }
      newCursorRow = segmentBaseRow + seg;
      newCursorCol = colInSeg;
      placedCursor = true;
    }
  }

  if (newLines.empty()) {
    newLines.emplace_back("");
    newColors.emplace_back();
    newAscii.push_back(1);
    newSoftWrap.push_back(0);
    newCursorRow = 0;
    newCursorCol = 0;
  }

  ansiLines = std::move(newLines);
  ansiLineColors = std::move(newColors);
  ansiLineIsAscii = std::move(newAscii);
  ansiLineSoftWrap = std::move(newSoftWrap);

  if (newCursorRow < 0)
    newCursorRow = 0;
  if (newCursorRow >= static_cast<int>(ansiLines.size()))
    newCursorRow = static_cast<int>(ansiLines.size()) - 1;
  if (newCursorCol < 0)
    newCursorCol = 0;
  if (newCursorCol > cols)
    newCursorCol = cols;
  ansiCursorRow = newCursorRow;
  ansiCursorCol = newCursorCol;

  if (scrollBot >= static_cast<int>(ansiLines.size())) {
    scrollBot = static_cast<int>(ansiLines.size()) - 1;
  }
}

void Terminal::syncAnsiToOutput() {
  if (altScreen && shellScreenTerminal) {
    outputLines = shellScrollbackLines_;
    outputLines.insert(outputLines.end(), ansiLines.begin(), ansiLines.end());
    outputLineColors = shellScrollbackColors_;
    outputLineColors.insert(outputLineColors.end(), ansiLineColors.begin(), ansiLineColors.end());
  } else {
    outputLines = ansiLines;
    outputLineColors = ansiLineColors;
  }

  std::ostringstream oss;
  for (size_t i = 0; i < outputLines.size(); ++i) {
    oss << outputLines[i];
    if (i + 1 < outputLines.size())
      oss << '\n';
  }
#ifdef MASTERX_LSC
  // The Windows prompt is drawn separately. Use the fresh cursor row
  // for that prompt instead of also drawing it as blank scrollback.
  if (!altScreen && !outputLines.empty() && outputLines.back().empty() &&
      ansiCursorRow == static_cast<int>(outputLines.size()) - 1) {
    outputLines.pop_back();
    outputLineColors.pop_back();
  }
#endif
  orig_text = oss.str();
  if (orig_text.length() > 4096)
    orig_text = orig_text.substr(orig_text.size() - 4096);
  scroll();
}

void Terminal::applyAnsiData(const std::string &input) {
  if (!ansiInitialized)
    initAnsiState();

  auto ensureRow = [&](int row) {
    while (row >= static_cast<int>(ansiLines.size())) {
      ansiLines.emplace_back("");
      ansiLineColors.emplace_back();
      ansiLineIsAscii.push_back(1);
      ansiLineSoftWrap.push_back(0);
    }
    if (ansiLineIsAscii.size() < ansiLines.size())
      ansiLineIsAscii.resize(ansiLines.size(), 1);
    if (ansiLineSoftWrap.size() < ansiLines.size())
      ansiLineSoftWrap.resize(ansiLines.size(), 0);
    if (row < 0)
      ansiCursorRow = 0;
  };

  auto ensureCol = [&](int row, int col) {
    if (row < 0)
      return;
    ensureRow(row);
    int existingCells = ansiLineIsAscii[row]
                            ? static_cast<int>(ansiLines[row].size())
                            : utf8_cell_count(ansiLines[row]);
    if (col > existingCells) {
      int pad = col - existingCells;
      ansiLines[row].append(static_cast<size_t>(pad), ' ');
      CharStyle padStyle{text_color, {0, 0, 0, 0}, false, false};
      auto &colors = ansiLineColors[row];
      colors.insert(colors.end(), static_cast<size_t>(pad), padStyle);
    }
    if (ansiLineColors[row].size() < ansiLines[row].size()) {
      CharStyle padStyle{text_color, {0, 0, 0, 0}, false, false};
      ansiLineColors[row].resize(ansiLines[row].size(), padStyle);
    }
  };

  auto clearToLineEnd = [&]() {
    ensureRow(ansiCursorRow);
    ensureCol(ansiCursorRow, ansiCursorCol);
    auto &line = ansiLines[ansiCursorRow];
    size_t byteOff = utf8_cell_to_byte(line, ansiCursorCol);
    if (byteOff < line.size()) {
      line.erase(byteOff);
      ansiLineColors[ansiCursorRow].erase(
          ansiLineColors[ansiCursorRow].begin() + byteOff,
          ansiLineColors[ansiCursorRow].end());
    }
  };

  auto regionBounds = [&](int &top, int &bot) {
    top = scrollTop;
    int maxRow = static_cast<int>(ansiLines.size()) - 1;
    if (scrollBot < 0)
      bot = maxRow;
    else
      bot = std::min(scrollBot, maxRow);
    if (top < 0)
      top = 0;
    if (bot < top)
      bot = top;
  };

  auto scrollRegionUp = [&](int n) {
    int top, bot;
    regionBounds(top, bot);
    if (n <= 0)
      return;
    int span = bot - top + 1;
    if (n > span)
      n = span;
    for (int k = 0; k < n; ++k) {
      if (top < static_cast<int>(ansiLines.size())) {
        if (altScreen && shellScreenTerminal && top == 0) {
          shellScrollbackLines_.push_back(ansiLines.front());
          shellScrollbackColors_.push_back(ansiLineColors.front());
          shellScrollbackSoftWrap_.push_back(
              !ansiLineSoftWrap.empty() && ansiLineSoftWrap.front() != 0);
          if (shellScrollbackLines_.size() > kMaxShellScrollbackLines) {
            shellScrollbackLines_.erase(shellScrollbackLines_.begin());
            shellScrollbackColors_.erase(shellScrollbackColors_.begin());
            shellScrollbackSoftWrap_.erase(shellScrollbackSoftWrap_.begin());
          }
        }
        ansiLines.erase(ansiLines.begin() + top);
        ansiLineColors.erase(ansiLineColors.begin() + top);
        if (top < static_cast<int>(ansiLineIsAscii.size()))
          ansiLineIsAscii.erase(ansiLineIsAscii.begin() + top);
        if (top < static_cast<int>(ansiLineSoftWrap.size()))
          ansiLineSoftWrap.erase(ansiLineSoftWrap.begin() + top);
      }
      if (bot < static_cast<int>(ansiLines.size())) {
        ansiLines.insert(ansiLines.begin() + bot, std::string{});
        ansiLineColors.insert(ansiLineColors.begin() + bot,
                              std::vector<CharStyle>{});
        ansiLineIsAscii.insert(ansiLineIsAscii.begin() + bot, 1);
        ansiLineSoftWrap.insert(ansiLineSoftWrap.begin() + bot, 0);
      } else {
        ansiLines.emplace_back();
        ansiLineColors.emplace_back();
        ansiLineIsAscii.push_back(1);
        ansiLineSoftWrap.push_back(0);
      }
    }
  };

  auto scrollRegionDown = [&](int n) {
    int top, bot;
    regionBounds(top, bot);
    if (n <= 0)
      return;
    int span = bot - top + 1;
    if (n > span)
      n = span;
    for (int k = 0; k < n; ++k) {
      if (bot < static_cast<int>(ansiLines.size())) {
        ansiLines.erase(ansiLines.begin() + bot);
        ansiLineColors.erase(ansiLineColors.begin() + bot);
        if (bot < static_cast<int>(ansiLineIsAscii.size()))
          ansiLineIsAscii.erase(ansiLineIsAscii.begin() + bot);
        if (bot < static_cast<int>(ansiLineSoftWrap.size()))
          ansiLineSoftWrap.erase(ansiLineSoftWrap.begin() + bot);
      }
      ansiLines.insert(ansiLines.begin() + top, std::string{});
      ansiLineColors.insert(ansiLineColors.begin() + top,
                            std::vector<CharStyle>{});
      ansiLineIsAscii.insert(ansiLineIsAscii.begin() + top, 1);
      ansiLineSoftWrap.insert(ansiLineSoftWrap.begin() + top, 0);
    }
  };

  auto doNewline = [&]() {
    int top, bot;
    regionBounds(top, bot);
    if (ansiCursorRow >= bot && (altScreen || scrollBot >= 0)) {
      scrollRegionUp(1);
      ansiCursorRow = bot;
    } else {
      ansiCursorRow++;
      ensureRow(ansiCursorRow);
    }
  };

  auto putChar = [&](const std::string &seq) {
    if (seq.empty())
      return;
    // DECAWM-style autowrap. xterm default is on, and most
    // programs (fastfetch, bash readline, ls without -w, ...)
    // assume the terminal will fold long output at the right
    // margin instead of letting glyphs run off-screen. We honor
    // termCols (which is what we report via TIOCSWINSZ) so the
    // visible wrap matches the size we hand to the PTY.
    if (decawm && termCols > 0 && ansiCursorCol >= termCols) {
      ansiCursorCol = 0;
      doNewline();
      // Mark the freshly-introduced row as a soft-wrap
      // continuation. Reflow uses this to re-join logical
      // lines when the terminal is resized.
      if (ansiCursorRow >= 0 &&
          ansiCursorRow < static_cast<int>(ansiLineSoftWrap.size())) {
        ansiLineSoftWrap[ansiCursorRow] = 1;
      }
    }
    ensureRow(ansiCursorRow);
    auto &line = ansiLines[ansiCursorRow];
    auto &colors = ansiLineColors[ansiCursorRow];
    CharStyle cs{ansiCurrentColor, ansiCurrentBg, ansiBold, ansiUnderline};

    // O(1) fast path: appending an ASCII byte to a pure-ASCII
    // line, with the cursor at end-of-line. This is by far the
    // most common case (typed text, shell output, etc.).
    bool seqIsAscii =
        (seq.size() == 1 && static_cast<unsigned char>(seq[0]) < 0x80);
    if (seqIsAscii && ansiLineIsAscii[ansiCursorRow] &&
        ansiCursorCol == static_cast<int>(line.size())) {
      line.push_back(seq[0]);
      colors.push_back(cs);
      ++ansiCursorCol;
      return;
    }

    ensureCol(ansiCursorRow, ansiCursorCol);
    if (!seqIsAscii)
      ansiLineIsAscii[ansiCursorRow] = 0;

    size_t byteOff = ansiLineIsAscii[ansiCursorRow]
                         ? static_cast<size_t>(ansiCursorCol)
                         : utf8_cell_to_byte(line, ansiCursorCol);
    if (byteOff > line.size())
      byteOff = line.size();
    if (byteOff < line.size()) {
      int oldLen = utf8_lead_len(static_cast<unsigned char>(line[byteOff]));
      if (byteOff + oldLen > line.size())
        oldLen = static_cast<int>(line.size() - byteOff);
      line.replace(byteOff, oldLen, seq);
      colors.erase(colors.begin() + byteOff, colors.begin() + byteOff + oldLen);
      colors.insert(colors.begin() + byteOff, seq.size(), cs);
    } else {
      line.append(seq);
      for (size_t b = 0; b < seq.size(); ++b)
        colors.push_back(cs);
    }
    ansiCursorCol++;
  };

  auto parseParams = [](const std::string &paramText) {
    std::vector<int> out;
    if (paramText.empty()) {
      out.push_back(0);
      return out;
    }
    std::string token;
    for (char ch : paramText) {
      if (ch == ';') {
        if (token.empty())
          out.push_back(0);
        else
          out.push_back(std::atoi(token.c_str()));
        token.clear();
      } else {
        token.push_back(ch);
      }
    }
    if (token.empty())
      out.push_back(0);
    else
      out.push_back(std::atoi(token.c_str()));
    return out;
  };

#ifdef MASTERX_LSC
  const std::string data = std::exchange(ansiPending, {}) + input;
#else
  const std::string data = std::exchange(ansiPending, {}) + cleanTerminalOutput(input);
#endif
  size_t i = 0;
  while (i < data.size()) {
    unsigned char ch = static_cast<unsigned char>(data[i]);
    if (ch == 0x1B) {
      if (i + 1 == data.size())
        break;
      if (i + 1 < data.size() && data[i + 1] == ']') {
        // OSC: consume until BEL or ST.
        size_t j = i + 2;
        for (; j < data.size(); ++j) {
          if (data[j] == '\a' ||
              (data[j] == 0x1B && j + 1 < data.size() && data[j + 1] == '\\'))
            break;
        }
        if (j == data.size())
          break;
        i = j + (data[j] == '\a' ? 1 : 2);
        continue;
      }

      if (i + 1 < data.size() && data[i + 1] != '[') {
        // Non-CSI ESC sequences: ESC X (single char).
        char esc2 = data[i + 1];
        if (i + 2 == data.size() && std::string_view("()*+").find(esc2) != std::string_view::npos)
          break;
        bool consumed = true;
        switch (esc2) {
        case 'D': // IND - line feed
          doNewline();
          break;
        case 'M': // RI - reverse line feed
          if (ansiCursorRow <= scrollTop)
            scrollRegionDown(1);
          else {
            ansiCursorRow--;
            if (ansiCursorRow < 0)
              ansiCursorRow = 0;
          }
          break;
        case 'E': // NEL - next line
          ansiCursorCol = 0;
          doNewline();
          break;
        case '7': // DECSC - save cursor + attrs
          ansiSavedRow = ansiCursorRow;
          ansiSavedCol = ansiCursorCol;
          ansiSavedStyle = {ansiCurrentColor, ansiCurrentBg, ansiBold, ansiUnderline};
          break;
        case '8': // DECRC - restore cursor + attrs
          ansiCursorRow = ansiSavedRow;
          ansiCursorCol = ansiSavedCol;
          ansiCurrentColor = ansiSavedStyle.fg;
          ansiCurrentBg = ansiSavedStyle.bg;
          ansiBold = ansiSavedStyle.bold;
          ansiUnderline = ansiSavedStyle.underline;
          ensureRow(ansiCursorRow);
          break;
        case '=':
          keypadApp = true;
          break;
        case '>':
          keypadApp = false;
          break;
        case 'H': /* HTS - tab set, ignore */
          break;
        case 'c': /* RIS - full reset, ignore */
          break;
        case '(':
        case ')':
        case '*':
        case '+':
          // Charset designation: G0/G1/G2/G3 - consume next byte.
          if (i + 2 < data.size())
            i++;
          break;
        default:
          consumed = false;
          break;
        }
        if (consumed) {
          i += 2;
          continue;
        }
      }

      if (i + 1 < data.size() && data[i + 1] == '[') {
        size_t j = i + 2;
        while (j < data.size()) {
          unsigned char cj = static_cast<unsigned char>(data[j]);
          if (cj < 0x20 || cj >= 0x40)
            break;
          ++j;
        }
        if (j >= data.size())
          break;
        if (static_cast<unsigned char>(data[j]) < 0x20 ||
            static_cast<unsigned char>(data[j]) > 0x7E) {
          i = j;
          continue;
        }

        const char cmd = data[j];
        std::string params = data.substr(i + 2, j - (i + 2));
        if (cmd == 'm') {
          applyAnsiStyle(params);
          i = j + 1;
          continue;
        }
        bool privateMode = !params.empty() && params[0] == '?';
        if (privateMode)
          params.erase(params.begin());

        auto nums = parseParams(params);
        auto n0 = [&]() { return nums.empty() || nums[0] <= 0 ? 1 : nums[0]; };

        if (privateMode && (cmd == 'h' || cmd == 'l')) {
          bool set = (cmd == 'h');
          for (int code : nums) {
            switch (code) {
            case 25:
#ifndef FOR_WASM
              cursorVisible = set;
#endif
              break;
            case 1:
              decckm = set;
              break;
            case 7:
              decawm = set;
              break;
            case 47:
            case 1047:
            case 1049:
#ifdef MASTERX_LSC
              if (shellScreenTerminal)
                break;
#endif
              if (set)
                enterAltScreen();
              else
                leaveAltScreen();
              break;
            case 1048: // save/restore cursor
              if (set) {
                ansiSavedRow = ansiCursorRow;
                ansiSavedCol = ansiCursorCol;
              } else {
                ansiCursorRow = ansiSavedRow;
                ansiCursorCol = ansiSavedCol;
              }
              break;
            default:
              break;
            }
          }
        }
#ifdef MASTERX_LSC
        else if (shellScreenTerminal && cmd == 'n' && !privateMode && nums[0] == 6) {
          writeToPty("\x1b[" + std::to_string(ansiCursorRow + 1) + ";" +
                     std::to_string(ansiCursorCol + 1) + "R");
        }
#endif
        else if (cmd == 'A') {
          ansiCursorRow = std::max(0, ansiCursorRow - n0());
        } else if (cmd == 'B') {
          ansiCursorRow += n0();
          ensureRow(ansiCursorRow);
        } else if (cmd == 'C') {
          ansiCursorCol += n0();
        } else if (cmd == 'D') {
          ansiCursorCol = std::max(0, ansiCursorCol - n0());
        } else if (cmd == 'G') {
          ansiCursorCol = std::max(0, n0() - 1);
        } else if (cmd == 'H' || cmd == 'f') {
          int row = nums.size() > 0 ? std::max(1, nums[0]) : 1;
          int col = nums.size() > 1 ? std::max(1, nums[1]) : 1;
          ansiCursorRow = row - 1;
          ansiCursorCol = col - 1;
          ensureRow(ansiCursorRow);
        } else if (cmd == 'K') {
          int mode = nums.empty() ? 0 : nums[0];
          ensureRow(ansiCursorRow);
          ensureCol(ansiCursorRow, ansiCursorCol);
          CharStyle padStyle{text_color, {0, 0, 0, 0}, false, false};
          if (mode == 0) {
            clearToLineEnd();
          } else if (mode == 1) {
            auto &line = ansiLines[ansiCursorRow];
            auto &colors = ansiLineColors[ansiCursorRow];
            int end = std::min(ansiCursorCol, static_cast<int>(line.size()));
            for (int c = 0; c < end; ++c) {
              line[c] = ' ';
              colors[c] = padStyle;
            }
          } else if (mode == 2) {
            ansiLines[ansiCursorRow].clear();
            ansiLineColors[ansiCursorRow].clear();
            ansiCursorCol = 0;
          }
        } else if (cmd == 'J') {
          int mode = nums.empty() ? 0 : nums[0];
          ensureRow(ansiCursorRow);
          if (mode == 2) {
            bool keepCursor = false;
#ifdef MASTERX_LSC
            keepCursor = static_cast<bool>(shellScreenTerminal);
#endif
            const int rows = keepCursor ? termRows : 1;
            ansiLines.assign(rows, std::string{});
            ansiLineColors.assign(rows, std::vector<CharStyle>{});
            ansiLineIsAscii.assign(rows, 1);
            ansiLineSoftWrap.assign(rows, 0);
            if (!keepCursor) {
              ansiCursorRow = 0;
              ansiCursorCol = 0;
            }
          } else if (mode == 0) {
            clearToLineEnd();
            for (size_t r = static_cast<size_t>(ansiCursorRow + 1);
                 r < ansiLines.size(); ++r) {
              ansiLines[r].clear();
              ansiLineColors[r].clear();
              if (r < ansiLineIsAscii.size())
                ansiLineIsAscii[r] = 1;
            }
          } else if (mode == 1) {
            for (int r = 0; r < ansiCursorRow; ++r) {
              ansiLines[r].clear();
              ansiLineColors[r].clear();
              if (static_cast<size_t>(r) < ansiLineIsAscii.size())
                ansiLineIsAscii[r] = 1;
            }
            auto &line = ansiLines[ansiCursorRow];
            auto &colors = ansiLineColors[ansiCursorRow];
            CharStyle padStyle{text_color, {0, 0, 0, 0}, false, false};
            size_t endByte = utf8_cell_to_byte(line, ansiCursorCol);
            if (endByte > line.size())
              endByte = line.size();
            for (size_t b = 0; b < endByte; ++b) {
              line[b] = ' ';
              if (b < colors.size())
                colors[b] = padStyle;
            }
          }
        } else if (cmd == 's') {
          ansiSavedRow = ansiCursorRow;
          ansiSavedCol = ansiCursorCol;
        } else if (cmd == 'u') {
          ansiCursorRow = std::max(0, ansiSavedRow);
          ansiCursorCol = std::max(0, ansiSavedCol);
          ensureRow(ansiCursorRow);
        } else if (cmd == 'r') {
          // DECSTBM: set scrolling region (1-based, inclusive).
          int top = (nums.size() > 0 && nums[0] > 0) ? nums[0] - 1 : 0;
          int bot = (nums.size() > 1 && nums[1] > 0) ? nums[1] - 1 : -1;
          scrollTop = std::max(0, top);
          scrollBot = bot;
          ansiCursorRow = scrollTop;
          ansiCursorCol = 0;
        } else if (cmd == 'L') {
          // IL: insert N lines at cursor (within scroll region).
          int n = n0();
          int savedTop = scrollTop;
          scrollTop = ansiCursorRow;
          scrollRegionDown(n);
          scrollTop = savedTop;
        } else if (cmd == 'M') {
          // DL: delete N lines at cursor.
          int n = n0();
          int savedTop = scrollTop;
          scrollTop = ansiCursorRow;
          scrollRegionUp(n);
          scrollTop = savedTop;
        } else if (cmd == 'P') {
          // DCH: delete N characters at cursor.
          int n = n0();
          ensureRow(ansiCursorRow);
          auto &line = ansiLines[ansiCursorRow];
          auto &colors = ansiLineColors[ansiCursorRow];
          size_t startByte = utf8_cell_to_byte(line, ansiCursorCol);
          size_t endByte = utf8_cell_to_byte(line, ansiCursorCol + n);
          if (endByte > line.size())
            endByte = line.size();
          if (startByte < line.size() && endByte > startByte) {
            line.erase(line.begin() + startByte, line.begin() + endByte);
            colors.erase(colors.begin() + startByte, colors.begin() + endByte);
          }
        } else if (cmd == '@') {
          // ICH: insert N blank characters at cursor.
          int n = n0();
          ensureRow(ansiCursorRow);
          ensureCol(ansiCursorRow, ansiCursorCol);
          auto &line = ansiLines[ansiCursorRow];
          auto &colors = ansiLineColors[ansiCursorRow];
          CharStyle cs{ansiCurrentColor, ansiCurrentBg, ansiBold,
                       ansiUnderline};
          size_t byteOff = utf8_cell_to_byte(line, ansiCursorCol);
          line.insert(byteOff, n, ' ');
          colors.insert(colors.begin() + byteOff, n, cs);
        } else if (cmd == 'X') {
          // ECH: erase N characters in place using current bg.
          int n = n0();
          ensureRow(ansiCursorRow);
          ensureCol(ansiCursorRow, ansiCursorCol + n);
          auto &line = ansiLines[ansiCursorRow];
          auto &colors = ansiLineColors[ansiCursorRow];
          CharStyle cs{ansiCurrentColor, ansiCurrentBg, ansiBold,
                       ansiUnderline};
          size_t startByte = utf8_cell_to_byte(line, ansiCursorCol);
          size_t endByte = utf8_cell_to_byte(line, ansiCursorCol + n);
          if (endByte > line.size())
            endByte = line.size();
          for (size_t b = startByte; b < endByte; ++b) {
            line[b] = ' ';
            if (b < colors.size())
              colors[b] = cs;
          }
          // Collapse multi-byte sequences in [startByte,endByte)
          // into single-byte spaces so cells == bytes there.
          if (endByte > startByte) {
            int cellsErased = n;
            line.replace(startByte, endByte - startByte,
                         std::string(static_cast<size_t>(cellsErased), ' '));
            colors.erase(colors.begin() + startByte, colors.begin() + endByte);
            colors.insert(colors.begin() + startByte,
                          static_cast<size_t>(cellsErased), cs);
          }
        } else if (cmd == 'S') {
          scrollRegionUp(n0());
        } else if (cmd == 'T') {
          scrollRegionDown(n0());
        } else if (cmd == 'd') {
          // VPA: vertical position absolute (1-based).
          int row = (nums.size() > 0 && nums[0] > 0) ? nums[0] - 1 : 0;
          ansiCursorRow = std::max(0, row);
          ensureRow(ansiCursorRow);
        }

        i = j + 1;
        continue;
      }
    }

    if (ch == '\r') {
      ansiCursorCol = 0;
    } else if (ch == '\n') {
      doNewline();
      if (!altScreen)
        ansiCursorCol = 0;
    } else if (ch == '\b') {
      ansiCursorCol = std::max(0, ansiCursorCol - 1);
    } else if (ch == '\t') {
      int spaces = 4 - (ansiCursorCol % 4);
      for (int s = 0; s < spaces; ++s)
        putChar(std::string(1, ' '));
    } else if (ch >= 0x80) {
      // UTF-8 multi-byte codepoint: emit as one cell.
      int len = utf8_lead_len(ch);
      for (int byte = 1; byte < len && i + byte < data.size(); ++byte) {
        if ((static_cast<unsigned char>(data[i + byte]) & 0xC0) != 0x80) {
          len = 1;
          break;
        }
      }
      if (i + len > data.size())
        break;
      putChar(data.substr(i, len));
      i += len;
      continue;
    } else if (ch >= 32) {
      putChar(std::string(1, static_cast<char>(ch)));
    }
    ++i;
  }

  // The pipe/PTY can split an escape sequence or UTF-8 character across reads.
  if (i < data.size() && data.size() - i <= 4096)
    ansiPending = data.substr(i);
  syncAnsiToOutput();
}

std::string Terminal::parseTerminalData(const std::string &input) {
  std::regex promptRegex(R"(BEGIN_PROMPT(.*?)END_PROMPT)");
  std::smatch promptMatch;
  std::string promptText;
  if (std::regex_search(input, promptMatch, promptRegex)) {
    promptText = promptMatch[1].str();
  }

  std::string stream = std::regex_replace(input, promptRegex, "");
  applyAnsiData(stream);
  return promptText;
}

Terminal::~Terminal() {
#ifdef FOR_WASM
  if (g_activeTerminal == this)
    g_activeTerminal = nullptr;
#endif
  active = false;
#if defined(MASTERX_LSC)
  interruptLsCEvaluation();
  lsCDesktop.joinWorker(evaluationThread, evaluationThreadFinished);
  if (pendingEvaluation && pendingEvaluation->report)
    pendingEvaluation->report("was canceled.");
  if (evaluationRun)
    evaluationRun->finished = true;
#elif !defined(FOR_WASM)
  // Politely ask bash to exit. We write directly (rather than via
  // sendCommand) so a stalled write can't block the destructor and
  // so we do not depend on master_fd still being valid.
  if (master_fd >= 0) {
    const char exit_cmd[] = "exit\n";
    ssize_t _w = ::write(master_fd, exit_cmd, sizeof(exit_cmd) - 1);
    (void)_w;
  }
  // Reap bash without blocking forever. Interactive bash ignores
  // SIGTERM, so we escalate: graceful exit -> SIGHUP -> SIGKILL.
  // Previously we used waitpid(..., 0) after SIGTERM, which froze
  // the program when the user typed "exit" because bash never died
  // from SIGTERM in interactive mode.
  if (bashPID > 0) {
    auto try_reap = [this](int attempts, int delay_ms) {
      for (int i = 0; i < attempts; ++i) {
        pid_t r = waitpid(bashPID, nullptr, WNOHANG);
        if (r == bashPID || r == -1)
          return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
      }
      return false;
    };
    bool reaped = try_reap(20, 25); // up to ~500ms
    if (!reaped) {
      kill(bashPID, SIGHUP);
      reaped = try_reap(20, 25); // up to ~500ms more
    }
    if (!reaped) {
      kill(bashPID, SIGKILL);
      waitpid(bashPID, nullptr, 0);
    }
  }

  if (master_fd >= 0) {
    close(master_fd);
    master_fd = -1;
  }
  if (bashThread) {
    SDL_WaitThread(bashThread, nullptr);
    bashThread = nullptr;
  }
#endif
  if (font != nullptr)
    fontApp_.closeFont(font);
  clearRunCache();
}

void Terminal::clearRunCache() {
  for (auto &kv : runCache_) {
    if (kv.second)
      SDL_DestroyTexture(kv.second);
  }
  runCache_.clear();
}

SDL_Texture *Terminal::getCachedRunTexture(mxApp &app, const std::string &text,
                                           SDL_Color fg, int ttfStyle) {
  if (text.empty())
    return nullptr;
  Uint32 packed = (static_cast<Uint32>(fg.r) << 24) |
                  (static_cast<Uint32>(fg.g) << 16) |
                  (static_cast<Uint32>(fg.b) << 8) | static_cast<Uint32>(fg.a);
  RunCacheKey key{text, packed, ttfStyle};
  auto it = runCache_.find(key);
  if (it != runCache_.end())
    return it->second;
  TTF_SetFontStyle(font, ttfStyle);
  SDL_Surface *surface = mx::blendedText(font, text.c_str(), fg);
  TTF_SetFontStyle(font, TTF_STYLE_NORMAL);
  if (!surface)
    return nullptr;
  SDL_Texture *tex = SDL_CreateTextureFromSurface(app.ren, surface);
  SDL_FreeSurface(surface);
  if (!tex)
    return nullptr;
  // Bound the cache so a long session of unique strings can't
  // grow it without limit. ~4096 entries is plenty for typical
  // terminal output and keeps memory in check.
  if (runCache_.size() >= 4096) {
    for (auto &kv : runCache_) {
      if (kv.second)
        SDL_DestroyTexture(kv.second);
    }
    runCache_.clear();
  }
  runCache_.emplace(std::move(key), tex);
  return tex;
}

void Terminal::draw(mxApp &app) {
  if (!isVisible())
    return;

#ifdef MASTERX_LSC
  drainLsCOutput();
#endif

#ifdef FOR_WASM
  g_activeTerminal = this;
#endif

  if (!embedded_) {
    drawBackgroundOnly(app);
    drawWindow(app, false);
  }
  if (!isDraw())
    return;

  const auto pane = contentRect();
  if (pane.w <= 0 || pane.h <= 0)
    return;

  if (editor && editor->isActive()) {
    SDL_RenderSetClipRect(app.ren, &pane);
    editor->draw(app, pane);
    SDL_RenderSetClipRect(app.ren, nullptr);
    return;
  }

#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
  if (newData == true) {
    std::lock_guard<std::mutex> lock(outputMutex);
    std::string temp = new_data;
    parseTerminalData(temp);
#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
    if (temp.find("password for") != std::string::npos ||
        temp.find("Password:") != std::string::npos) {
      echo_enabled = false;
    }
#endif
    newData = false;
    new_data = "";
  }
#endif

#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
  if (!altScreen && !outputLines.empty()) {
    prompt = outputLines.back();
  }
#endif
  updatePtySize();

  // Tint the workspace background so terminal text stays readable.
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
  SDL_RenderSetClipRect(app.ren, &pane);
  SDL_SetRenderDrawColor(app.ren, 0, 0, 0, 128);
  SDL_RenderFillRect(app.ren, &pane);
  if (isClassic())
    app.ren->applyEffect(nullptr, ownerTabs_->classicOverlay_, 0.0f, pane);
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_NONE);

  const SDL_Rect viewport = textViewportRect();
  scrollBarHeight = 0;
  if (viewport.w == 0 || viewport.h == 0) {
    SDL_RenderSetClipRect(app.ren, nullptr);
    return;
  }

  SDL_RenderSetClipRect(app.ren, &viewport);
  const int lineHeight = std::max(1, mx::fontHeight(font));
  maxVisibleLines = std::max(1, viewport.h / lineHeight);
  int y = viewport.y;

#ifdef MASTERX_LSC
  int reservedInputRows = lsCInputRows();
#else
  int maxWidth = viewport.w;
  int promptWidth = 0;
  mx::textSize(font, prompt.c_str(), &promptWidth, nullptr);
  int requiredInputLines = calculateWrappedLinesForText(
      inputText, maxWidth - promptWidth, promptWidth);
  if (requiredInputLines < 1) {
    requiredInputLines = 1;
  }
  int reservedInputRows = requiredInputLines;
#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
  if (!waitingForInput) {
    // In PTY mode bash/readline owns the prompt and input line; reserving
    // cooked-mode input rows leaves a visible blank gap at the bottom.
    reservedInputRows = 0;
  }
#endif
#endif

  // In alt-screen (vim/nano/...) we draw the program-owned grid only,
  // with no input echo line. Interactive shells additionally expose the
  // lines that have scrolled off the pseudo-terminal through scrollback.
  if (altScreen) {
    const int rows = static_cast<int>(outputLines.size());
    const int maxScroll = std::max(0, rows - maxVisibleLines);
    scrollOffset = std::clamp(scrollOffset, 0, maxScroll);
    for (int i = scrollOffset; i < rows; ++i) {
      if (y + lineHeight > viewport.y + viewport.h)
        break;
      renderOutputLine(app, i, viewport.x, y);
      y += lineHeight;
    }
    // Cursor: place at the shell screen row, accounting for scrollback.
    int cellW = 0;
    mx::textSize(font, "M", &cellW, nullptr);
    if (cellW <= 0)
      cellW = 8;
    if (shellScreenTerminal) {
      drawSelection(app, viewport, lineHeight, cellW);
      const int cursorRow = static_cast<int>(shellScrollbackLines_.size()) + ansiCursorRow;
      const int cur_y = viewport.y + (cursorRow - scrollOffset) * lineHeight;
      const int cur_x = viewport.x + ansiCursorCol * cellW;
      if (cur_y >= viewport.y && cur_y + lineHeight <= viewport.y + viewport.h)
        drawCursor(app, cur_x, cur_y, cursorBlinkOn());
    } else {
      drawSelection(app, viewport, lineHeight, cellW);
      const int cur_y = viewport.y + ansiCursorRow * lineHeight;
      const int cur_x = viewport.x + ansiCursorCol * cellW;
      drawCursor(app, cur_x, cur_y, cursorBlinkOn());
    }
    if (shellScreenTerminal && rows > maxVisibleLines) {
      scrollBarHeight = std::min(viewport.h,
                                 std::max(10, (maxVisibleLines * viewport.h) / rows));
      scrollBarPosY = viewport.y +
                      (scrollOffset * (viewport.h - scrollBarHeight)) / std::max(1, maxScroll);
      const SDL_Rect scrollBarRect{viewport.x + viewport.w - scrollBarWidth, scrollBarPosY,
                                   scrollBarWidth, scrollBarHeight};
      SDL_SetRenderDrawColor(app.ren, 100, 100, 100, 255);
      SDL_RenderFillRect(app.ren, &scrollBarRect);
    }
    SDL_RenderSetClipRect(app.ren, nullptr);
    drawContextMenu(app);
    return;
  }

  const int drawStopRows = reservedInputRows + 1;
  int outputRow = scrollOffset;
  for (; outputRow < static_cast<int>(outputLines.size()); ++outputRow) {
    if (y + lineHeight * drawStopRows > viewport.y + viewport.h) {
      break;
    }
    renderOutputLine(app, outputRow, viewport.x, y);
    y += lineHeight;
  }

  // Selection overlay (drawn after text so highlighting blends on top).
  {
    int cellW = 0;
    mx::textSize(font, "M", &cellW, nullptr);
    if (cellW <= 0)
      cellW = 8;
    drawSelection(app, viewport, lineHeight, cellW);
  }

#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
  // PTY-driven session: bash already echoes typed characters and
  // draws its own prompt as part of its output stream, so all we
  // need to do here is place a blinking cursor at bash's reported
  // cell position. We must NOT redraw `prompt + inputText` -- that
  // produced the doubled prompt the user used to see.
  if (!waitingForInput) {
    int cellW = 0;
    mx::textSize(font, "M", &cellW, nullptr);
    if (cellW <= 0)
      cellW = 8;
    // ansiCursorRow is an absolute row in outputLines; translate
    // to a screen Y by subtracting the current scrollOffset.
    int curRow = ansiCursorRow - scrollOffset;
    int curCol = ansiCursorCol;
    int cur_y = viewport.y + curRow * lineHeight;
    int cur_x = viewport.x + curCol * cellW;
    // Only draw the cursor if its row is within the actually
    // rendered output range (y is the position past the last line
    // we drew). Otherwise scrolling away from the prompt would
    // draw a stray cursor in the reserved input area.
    if (cur_y >= viewport.y && cur_y + lineHeight <= y)
      drawCursor(app, cur_x, cur_y, cursorBlinkOn());
  }
#endif

#ifdef FOR_WASM
  int cx = viewport.x;
  int cy = y;
  if (waitingForInput && !orig_text.empty() && orig_text.back() != '\n') {
    int lastLineY = y - lineHeight;
    int lastLineWidth = 0;
    if (!outputLines.empty()) {
      mx::textSize(font, outputLines.back().c_str(), &lastLineWidth, nullptr);
    }
    int inputStartX = viewport.x + lastLineWidth;

    if (!inputText.empty()) {
      renderText(app, inputText, inputStartX, lastLineY);
    }

    int inputWidth = 0;
    if (!inputText.empty()) {
      std::string textBeforeCursor = inputText.substr(0, cursorPosition);
      mx::textSize(font, textBeforeCursor.c_str(), &inputWidth, nullptr);
    }

    drawCursor(app, inputStartX + inputWidth, lastLineY, cursorBlinkOn());
  } else {
    std::string displayPrompt = waitingForInput ? "" : prompt;
    renderTextWrapped(app, displayPrompt, inputText, cx, cy, maxWidth);
  }
#elif defined(MASTERX_LSC)
  const int inlineColumn = lsCInlineInputColumn();
  if (inlineColumn > 0 && y > viewport.y &&
      outputRow == static_cast<int>(outputLines.size()))
    drawLsCInput(app, viewport, y - lineHeight, lineHeight, inlineColumn);
  else if ((inlineColumn == 0 && (waitingForInput || !evaluationRunning)) ||
           (waitingForInput && reservedInputRows >= maxVisibleLines))
    drawLsCInput(app, viewport, y, lineHeight, 0);
#endif

  int totalLines = static_cast<int>(outputLines.size());

#ifdef MASTERX_LSC
  totalLines += reservedInputRows;
#else
  int totalWrappedLines = calculateWrappedLinesForText(
      inputText, maxWidth - promptWidth, promptWidth);
  totalLines += totalWrappedLines;
#endif

  // scrollOffset indexes outputLines directly. The drawing loop above
  // reserves the bottom reservedInputRows for any locally-rendered input
  // line, so the largest scrollOffset that still fills the output
  // area is outputLines.size() - (maxVisibleLines - reservedInputRows).
  // Clamp against that so resizing larger doesn't leave blank space
  // below the last line (which also pushed the cursor and scrollbar
  // mid-window).
  int outputCount = static_cast<int>(outputLines.size());
  int visibleOutputRows = maxVisibleLines - reservedInputRows;
  if (visibleOutputRows < 1)
    visibleOutputRows = 1;
  int maxScroll = outputCount - visibleOutputRows;
  if (maxScroll < 0)
    maxScroll = 0;
  if (scrollOffset > maxScroll)
    scrollOffset = maxScroll;
  if (scrollOffset < 0)
    scrollOffset = 0;

  if (totalLines > maxVisibleLines) {
    SDL_RenderSetClipRect(app.ren, &pane);
    scrollBarHeight = std::min(pane.h, std::max(10, (maxVisibleLines * pane.h) / totalLines));
    scrollBarPosY = pane.y + (scrollOffset * (pane.h - scrollBarHeight)) / std::max(1, maxScroll);
    const SDL_Rect scrollBarRect{pane.x + pane.w - scrollBarWidth, scrollBarPosY,
                                 scrollBarWidth, scrollBarHeight};
    SDL_SetRenderDrawColor(app.ren, 100, 100, 100, 255);
    SDL_RenderFillRect(app.ren, &scrollBarRect);
  }
  SDL_RenderSetClipRect(app.ren, nullptr);
  drawContextMenu(app);
}

namespace {

constexpr SDL_Color phosphor{105, 255, 135, 255};

int terminalLuminance(SDL_Color color) {
  return (54 * color.r + 183 * color.g + 19 * color.b) / 256;
}

} // namespace

bool Terminal::isClassic() const {
  return ownerTabs_ && ownerTabs_->isClassic();
}

void Terminal::drawGlyphs(mxApp &app, SDL_Texture *texture, const SDL_Rect &rect) const {
  if (isClassic()) {
    const SDL_Rect glow{rect.x - 1, rect.y - 1, rect.w + 2, rect.h + 2};
    SDL_SetTextureAlphaMod(texture, 76);
    SDL_RenderCopy(app.ren, texture, nullptr, &glow);
    SDL_SetTextureAlphaMod(texture, 255);
  }
  SDL_RenderCopy(app.ren, texture, nullptr, &rect);
}

void Terminal::renderText(mxApp &app, const std::string &text, int x, int y) {
  if (text.empty())
    return;
  auto *texture = getCachedRunTexture(app, text, isClassic() ? phosphor : text_color,
                                      TTF_STYLE_NORMAL);
  if (!texture) {
    mx::system_err << "MasterX System Error: Could not render terminal text.\n";
    return;
  }
  const SDL_Rect rect{x, y, texture->w, texture->h};
  drawGlyphs(app, texture, rect);
}

void Terminal::renderOutputLine(mxApp &app, int lineIndex, int x, int y) {
  if (lineIndex < 0 || lineIndex >= static_cast<int>(outputLines.size()))
    return;

  const std::string &line = outputLines[lineIndex];
  if (line.empty())
    return;

  if (lineIndex >= static_cast<int>(outputLineColors.size()) ||
      outputLineColors[lineIndex].size() != line.size()) {
    renderText(app, line, x, y);
    return;
  }

  const auto &styles = outputLineColors[lineIndex];
  const int lineH = mx::fontHeight(font);
  // Use a fixed cell width so column alignment is preserved even
  // when style runs (e.g. bold/colored directory names from `ls`)
  // mix with regular text on the same line.
  int cellW = 0;
  mx::textSize(font, "M", &cellW, nullptr);
  if (cellW <= 0)
    cellW = 8;
  bool lineHasUtf8 = false;
  for (unsigned char c : line) {
    if (c >= 0x80) {
      lineHasUtf8 = true;
      break;
    }
  }
  int drawX = x;
  size_t i = 0;
  while (i < line.size()) {
    const CharStyle &run = styles[i];
    size_t j = i + 1;
    while (j < line.size() && styles[j].fg.r == run.fg.r &&
           styles[j].fg.g == run.fg.g && styles[j].fg.b == run.fg.b &&
           styles[j].fg.a == run.fg.a && styles[j].bg.r == run.bg.r &&
           styles[j].bg.g == run.bg.g && styles[j].bg.b == run.bg.b &&
           styles[j].bg.a == run.bg.a && styles[j].bold == run.bold &&
           styles[j].underline == run.underline) {
      ++j;
    }

    std::string text = line.substr(i, j - i);
    if (!text.empty()) {
      // On ASCII-only lines we keep a strict cell grid so
      // columns from `ls`, tables, etc. line up. SDL_ttf's
      // built-in TTF_STYLE_BOLD makes glyphs wider than one
      // cell which breaks that alignment, so for ASCII lines
      // we render bold as an overstrike (draw the non-bold
      // texture twice with a 1px x-offset). UTF-8 lines keep
      // the natural-advance path with real bold styling.
      bool overstrikeBold = run.bold && !lineHasUtf8;
      int ttfStyle = TTF_STYLE_NORMAL;
      if (run.bold && !overstrikeBold)
        ttfStyle |= TTF_STYLE_BOLD;
      if (run.underline && !altScreen)
        ttfStyle |= TTF_STYLE_UNDERLINE;

      auto foreground = run.fg;
      auto background = run.bg;
      if (isClassic()) {
        const int intensity = 115 + terminalLuminance(foreground) * 140 / 255;
        foreground = {static_cast<Uint8>(intensity * phosphor.r / 255),
                      static_cast<Uint8>(intensity),
                      static_cast<Uint8>(intensity * phosphor.b / 255), foreground.a};
        background = {0, static_cast<Uint8>(terminalLuminance(background) / 3),
                      0, background.a};
      }

      SDL_Texture *texture = getCachedRunTexture(app, text, foreground, ttfStyle);
      int gw = 0, gh = lineH;
      if (texture) {
        SDL_QueryTexture(texture, nullptr, nullptr, &gw, &gh);
      }
      // ASCII-only lines (ls columns) need strict cell-grid
      // advance, but UTF-8 lines (fastfetch logo/tables) look
      // better with natural glyph advance from SDL_ttf.
      int runW = 0;
      if (lineHasUtf8) {
        runW = gw > 0 ? gw : (utf8_cell_count(text) * cellW);
      } else {
        runW = utf8_cell_count(text) * cellW;
      }

      if (background.a != 0) {
        SDL_Rect bgRect = {drawX, y, runW, lineH};
        SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(app.ren, background.r, background.g, background.b, background.a);
        SDL_RenderFillRect(app.ren, &bgRect);
      }

      if (texture) {
        SDL_Rect dstRect = {drawX, y, gw, gh};
        drawGlyphs(app, texture, dstRect);
        if (overstrikeBold) {
          SDL_Rect dstRect2 = {drawX + 1, y, gw, gh};
          SDL_RenderCopy(app.ren, texture, nullptr, &dstRect2);
        }
      }
      drawX += runW;
    }
    i = j;
  }
}

std::vector<std::string> Terminal::splitText(const std::string &text) {
  std::vector<std::string> words;
  std::istringstream ss(text);
  std::string word;

  while (ss >> word) {
    words.push_back(word);
  }

  return words;
}

void Terminal::drawCursor(mxApp &app, int x, int y, bool showCursor) {
#ifndef FOR_WASM
  if (cursorVisible && showCursor) {
#else
  if (showCursor) {
#endif
    int textHeight = mx::fontHeight(font);
    if (isClassic()) {
      int cellWidth = 0;
      mx::textSize(font, "M", &cellWidth, nullptr);
      const SDL_Rect block{x, y + 1, std::max(2, cellWidth), std::max(2, textHeight - 2)};
      SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
      SDL_SetRenderDrawColor(app.ren, phosphor.r, phosphor.g, phosphor.b, 165);
      SDL_RenderFillRect(app.ren, &block);
      SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_NONE);
      return;
    }
    SDL_SetRenderDrawColor(app.ren, text_color.r, text_color.g, text_color.b,
                           255);
    SDL_RenderDrawLine(app.ren, x, y, x, y + textHeight - 1);
  }
}

void Terminal::resetCursorBlink() {
  cursorTimer = SDL_GetTicks();
  showCursor = true;
}

bool Terminal::cursorBlinkOn() const {
  if (cursorBlinkInterval == 0)
    return true;
  const auto elapsed = SDL_GetTicks() - cursorTimer;
  return ((elapsed / cursorBlinkInterval) % 2) == 0;
}

void Terminal::renderTextWrapped(mxApp &app, const std::string &prompt,
                                 const std::string &inputText, int &x, int &y,
                                 int maxWidth) {
  SDL_Rect rc;
  Window::getRect(rc);
  int margin = 5;
  int availableWidth = maxWidth - margin * 2;
  x = rc.x + margin;
  int lineHeight = mx::fontHeight(font);

#ifdef FOR_WASM
  if (inputText.find('\n') != std::string::npos) {
    int cursorX = x;
    int cursorY = y;
    bool cursorDrawn = false;

    auto renderOneLogicalLine = [&](const std::string &linePrompt,
                                    const std::string &lineText,
                                    size_t lineStartIndex) {
      int prompt_w = 0;
      mx::textSize(font, linePrompt.c_str(), &prompt_w, nullptr);
      renderText(app, linePrompt, x, y);

      size_t localCursorPos = std::string::npos;
      if (cursorPosition >= lineStartIndex &&
          cursorPosition <= lineStartIndex + lineText.size()) {
        localCursorPos = cursorPosition - lineStartIndex;
      }

      size_t localCount = 0;
      bool firstVisualLine = true;
      int textX = x + prompt_w;
      int textY = y;
      std::string remainingText = lineText;

      while (!remainingText.empty()) {
        std::string lineToRender;
        int currentWidth = 0;
        size_t i = 0;

        int lineWidth = firstVisualLine ? (availableWidth - prompt_w - 10)
                                        : (availableWidth - 10);
        int drawX = firstVisualLine ? textX : (rc.x + margin);

        while (i < remainingText.length()) {
          std::string testLine = lineToRender + remainingText[i];
          mx::textSize(font, testLine.c_str(), &currentWidth, nullptr);

          if (currentWidth > lineWidth) {
            if (!lineToRender.empty()) {
              break;
            }
            lineToRender += remainingText[i++];
            break;
          }

          lineToRender += remainingText[i++];
          localCount++;
          if (!cursorDrawn && localCount == localCursorPos) {
            cursorX = drawX + currentWidth;
            cursorY = textY;
            cursorDrawn = true;
          }
        }

        renderText(app, lineToRender, drawX, textY);

        textY += lineHeight;
        y = textY;
        remainingText = remainingText.substr(i);
        firstVisualLine = false;
      }

      if (lineText.empty()) {
        y += lineHeight;
      }

      x = rc.x + margin;
    };

    size_t lineStartIndex = 0;
    size_t pos = 0;
    size_t next = 0;
    bool firstLine = true;
    while (true) {
      next = inputText.find('\n', pos);
      std::string line = (next == std::string::npos)
                             ? inputText.substr(pos)
                             : inputText.substr(pos, next - pos);
      renderOneLogicalLine(firstLine ? prompt : continuationPrompt, line,
                           lineStartIndex);
      lineStartIndex += line.size() + 1;
      if (next == std::string::npos)
        break;
      pos = next + 1;
      firstLine = false;
    }

    if (!cursorDrawn) {
      cursorX = x;
      cursorY = y;
    }
    if (cursorPosition == 0) {
      cursorX = rc.x + margin;
    }

    drawCursor(app, cursorX, cursorY, cursorBlinkOn());
    return;
  }
#endif

  int prompt_w = 0;
  mx::textSize(font, prompt.c_str(), &prompt_w, nullptr);
#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
  y -= lineHeight;
#endif

  int cursorX = x;
  int cursorY = y;
  size_t charCount = 0;
  bool cursorDrawn = false;

  std::string remainingPrompt = prompt;
  int promptEndX = x;
  int promptEndY = y;

  while (!remainingPrompt.empty()) {
    std::string promptLineToRender;
    int promptCurrentWidth = 0;
    size_t i = 0;
    int promptLineWidth = availableWidth;

    while (i < remainingPrompt.length()) {
      std::string testLine = promptLineToRender + remainingPrompt[i];
      mx::textSize(font, testLine.c_str(), &promptCurrentWidth, nullptr);

      if (promptCurrentWidth > promptLineWidth) {
        if (!promptLineToRender.empty()) {
          break;
        } else {
          promptLineToRender += remainingPrompt[i++];
          break;
        }
      } else {
        promptLineToRender += remainingPrompt[i++];
      }
    }

#if defined(FOR_WASM) || defined(MASTERX_LSC)
    renderText(app, promptLineToRender, x, y);
#endif

    promptEndX = x + promptCurrentWidth;
    promptEndY = y;

    y += lineHeight;
    x = rc.x + margin;
    remainingPrompt = remainingPrompt.substr(i);
  }

  if (promptEndX < rc.x + margin + availableWidth) {
    x = promptEndX;
    y = promptEndY;
  } else {
    x = rc.x + margin;
  }

  bool firstLine = true;

  int sx = x, sy = y;

  std::string remainingText = inputText;
  while (!remainingText.empty()) {
    std::string lineToRender;
    int currentWidth = 0;
    size_t i = 0;
    int lineWidth = firstLine == true ? availableWidth - prompt_w - 10
                                      : availableWidth - 10;
    int lineY = y;

    while (i < remainingText.length()) {
      std::string testLine = lineToRender + remainingText[i];
      mx::textSize(font, testLine.c_str(), &currentWidth, nullptr);

      if (currentWidth > lineWidth) {
        if (!lineToRender.empty()) {
          break;
        } else {
          lineToRender += remainingText[i++];
          break;
        }
      } else {
        lineToRender += remainingText[i++];
      }

      charCount++;
      if (!cursorDrawn && charCount == cursorPosition) {
        cursorX = x + currentWidth;
        cursorY = lineY;
        cursorDrawn = true;
      }
    }

    renderText(app, lineToRender, x, lineY);
    y += lineHeight;
    x = rc.x + margin;
    firstLine = false;
    remainingText = remainingText.substr(i);
  }

  if (!cursorDrawn) {
    cursorX = x;
    cursorY = y;
  }

  if (cursorPosition == 0) {
    cursorX = sx;
    cursorY = sy;
  }

  drawCursor(app, cursorX, cursorY, cursorBlinkOn());
}

bool Terminal::event(mxApp &app, SDL_Event &e) {
  if (!Window::isVisible())
    return false;

#ifdef MASTERX_LSC
  if (e.type == SDL_KEYDOWN || e.type == SDL_TEXTINPUT)
    drainLsCOutput();
#endif
  // If the built-in text editor is active, route events to it.
  if (editor && editor->isActive()) {
    // Allow the window chrome (drag, close, resize) to still work.
    if (!embedded_ &&
        (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP ||
         e.type == SDL_MOUSEMOTION)) {
      if (Window::event(app, e))
        return true;
    }
    if (!editor->event(app, e))
      return Window::event(app, e);
    if (!editor->isActive()) {
      print("\n[ editor closed ]\n");
      editor.reset();
      print(prompt);
      scroll();
    }
    return true;
  }

  if (contextMenuEvent(e))
    return true;

  // Terminal-style copy / paste shortcuts. Use Ctrl+Shift+C/V so a
  // bare Ctrl+C still reaches the foreground process via the PTY.
  if (e.type == SDL_KEYDOWN) {
    const Uint16 mod = mx::eventKeyModifiers(e);
    const SDL_Keycode sym = mx::eventKey(e);
    const bool noModifiers =
        (mod & (KMOD_CTRL | KMOD_ALT | KMOD_GUI | KMOD_SHIFT)) == 0;
    if (sym == SDLK_F8 && noModifiers && !altScreen) {
      return cycleWallpaper(app);
    }
    const bool ctrlShift = (mod & KMOD_CTRL) && (mod & KMOD_SHIFT);
    const bool shiftInsert = sym == SDLK_INSERT && (mod & KMOD_SHIFT) &&
                             !(mod & (KMOD_CTRL | KMOD_ALT | KMOD_GUI));
    // ctrlWithoutAltGui allows SHIFT intentionally (Ctrl+Shift+= and Ctrl+- for
    // zoom)
    const bool ctrlWithoutAltGui =
        (mod & KMOD_CTRL) && !(mod & KMOD_ALT) && !(mod & KMOD_GUI);
    if (ctrlShift && sym == SDLK_c) {
      copyToClipboard();
      return true;
    }
    if ((ctrlShift && sym == SDLK_v) || shiftInsert) {
      pasteFromClipboard();
      return true;
    }
    // Handle Ctrl+/- and Ctrl+Shift+= for font size adjustment
    // These must be consumed here and NOT sent to the PTY
    if (ctrlWithoutAltGui &&
        (sym == SDLK_EQUALS || sym == SDLK_PLUS || sym == SDLK_KP_PLUS)) {
      adjustFontSize(1);
      return true; // Consume key - do NOT send to terminal
    }
    if (ctrlWithoutAltGui && (sym == SDLK_MINUS || sym == SDLK_KP_MINUS)) {
      adjustFontSize(-1);
      return true; // Consume key - do NOT send to terminal
    }
  }

  // The foreground terminal application owns its keyboard input.
  // Built-in input prompts and the REPL use local line editing below.
#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
  if (master_fd > 0 && !waitingForInput &&
      (e.type == SDL_KEYDOWN || e.type == SDL_TEXTINPUT)) {
    if (handleRawKeyEvent(app, e))
      return true;
  }
#elif defined(MASTERX_LSC)
  if (shellScreenTerminal && (e.type == SDL_KEYDOWN || e.type == SDL_TEXTINPUT)) {
    resetCursorBlink();
    handleRawKeyEvent(app, e);
    return true;
  }
#else
  if (altScreen && (e.type == SDL_KEYDOWN || e.type == SDL_TEXTINPUT)) {
    if (handleRawKeyEvent(app, e))
      return true;
  }
#endif

#ifdef MASTERX_LSC
  if (evaluationRunning && e.type == SDL_KEYDOWN &&
      (mx::eventKeyModifiers(e) & KMOD_CTRL)) {
    const auto key = mx::eventKey(e);
    if (key == SDLK_c) {
      // A Ctrl+C on the editable ls-c prompt cancels only the current line,
      // matching the behavior of Windows Terminal's shell prompt. A real
      // foreground evaluation is still interrupted when no line is being
      // edited, and interactive shell sessions have already been handed the
      // control character by handleRawKeyEvent above.
      if (!shellScreenTerminal && waitingForInput && !inputText.empty()) {
        const std::string canceledLine = inputText;
        inputText.clear();
        cursorPosition = 0;
        print(canceledLine + "^C\n");
        resetCursorBlink();
        scroll();
      } else {
        cancelForegroundEvaluation();
      }
      return true;
    }
    if ((key == SDLK_d || key == SDLK_z) && waitingForInput && inputText.empty()) {
      {
        std::lock_guard<std::mutex> lock(inputMutex);
        consoleEof = true;
        waitingForInput = false;
      }
      inputCondition.notify_one();
      return true;
    }
  }
  if (evaluationRunning && !waitingForInput &&
      (e.type == SDL_TEXTINPUT || e.type == SDL_KEYDOWN))
    return true;
#endif

  if (e.type == SDL_TEXTINPUT) {
    inputText.insert(cursorPosition, e.text.text);
    cursorPosition += strlen(e.text.text);
    resetCursorBlink();
    scroll();
    return true;
  }

  if (e.type == SDL_KEYDOWN) {
    resetCursorBlink();
    switch (mx::eventKey(e)) {
    case SDLK_d: {
      SDL_Keycode keycode = mx::eventKey(e);
      Uint16 mod = mx::eventKeyModifiers(e);
      bool altPressed = (mod & KMOD_ALT) != 0;

      if (altPressed && (keycode == SDLK_d)) {

#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
        char eofChar = 0x04;
        if (write(master_fd, &eofChar, 1) < 0) {
          mx::system_err << "MasterX System: Error could not write...\n";
          return false;
        }
        return true;
#endif
      }
    } break;
    case SDLK_c:
      if (mx::eventKeyModifiers(e) & KMOD_CTRL) {
#ifdef FOR_WASM
        cancelWasmLoop();
        if (isMultiLineInput) {
          print("^C\n");
          multiLineBuffer.clear();
          isMultiLineInput = false;
          blockDepth = 0;
          inputText.clear();
          cursorPosition = 0;
          print(prompt);
        } else {
          print("^C\n");
          inputText.clear();
          cursorPosition = 0;
          print(prompt);
        }
#elif !defined(MASTERX_LSC)
        echo_enabled = true;
        pid_t fg_pgid = tcgetpgrp(master_fd);
        if (fg_pgid == -1) {
          mx::system_err << "MasterX: Failed to get foreground process group\n";
          mx::system_err.flush();
          return true;
        }
        if (killpg(fg_pgid, SIGINT) == 0) {
          print("- Sent SIGINT to foreground process\n");
        } else {
          mx::system_err << "MasterX: failed to kill process..\n";
          return true;
        }
#endif
#ifdef MASTERX_LSC
        if (!shellScreenTerminal) {
          const std::string canceledLine = prompt + inputText;
          inputText.clear();
          cursorPosition = 0;
          cyclingThroughHistory = false;
          print(canceledLine + "^C\n");
          resetCursorBlink();
          scroll();
          return true;
        }
#endif
      }
      break;
    case SDLK_v:
      if (mx::eventKeyModifiers(e) & KMOD_CTRL) {
        pasteFromClipboard();
        return true;
      }
      break;
    case SDLK_INSERT:
      if (mx::eventKeyModifiers(e) & KMOD_CTRL) {
        pasteFromClipboard();
        return true;
      }
      break;
    case SDLK_BACKSPACE:
      if (!inputText.empty() && cursorPosition > 0) {
        inputText.erase(cursorPosition - 1, 1);
        cursorPosition--;
      }
      break;

    case SDLK_DELETE:
      if (!inputText.empty() &&
          cursorPosition < inputText.size()) {
        inputText.erase(cursorPosition, 1);
      }
      break;

    case SDLK_LEFT:
      if (cursorPosition > 0) {
        cursorPosition--;
      }
      break;

    case SDLK_RIGHT:
      if (cursorPosition < inputText.size()) {
        cursorPosition++;
      }
      break;

    case SDLK_HOME:
      cursorPosition = 0;
      break;

    case SDLK_END:
      cursorPosition = inputText.size();
      break;

    case SDLK_UP:
#ifdef MASTERX_LSC
      if (waitingForInput)
        break;
#endif
#ifdef FOR_WASM
      if (!stored_commands.empty()) {
        if (!cyclingThroughHistory) {
          savedInputText = inputText;
          cyclingThroughHistory = true;
        }
        if (store_offset > 0) {
          store_offset--;
        } else {
          store_offset = stored_commands.size() - 1;
        }
        inputText = stored_commands[store_offset];
        cursorPosition = inputText.length();
      }
#else
      if (!stored_commands.empty()) {
        if (!cyclingThroughHistory) {
          savedInputText = inputText;
          cyclingThroughHistory = true;
        }
        if (store_offset > 0) {
          store_offset--;
        } else {
          store_offset = stored_commands.size() - 1;
        }
        inputText = stored_commands[store_offset];
        cursorPosition = inputText.length();
      }
#endif
      break;

    case SDLK_DOWN:
#ifdef MASTERX_LSC
      if (waitingForInput)
        break;
#endif
#ifdef FOR_WASM
      if (!stored_commands.empty()) {
        if (store_offset < stored_commands.size() - 1) {
          store_offset++;
          inputText = stored_commands[store_offset];
          cursorPosition = inputText.length();
        } else {
          inputText = savedInputText;
          cursorPosition = inputText.length();
          cyclingThroughHistory = false;
        }
      }
#else
      if (!stored_commands.empty()) {
        if (store_offset < stored_commands.size() - 1) {
          store_offset++;
          inputText = stored_commands[store_offset];
          cursorPosition = inputText.length();
        } else {
          inputText = savedInputText;
          cursorPosition = inputText.length();
          cyclingThroughHistory = false;
        }
      }
#endif
      break;
    case SDLK_KP_ENTER:
    case SDLK_RETURN:
      if (waitingForInput) {
#ifdef MASTERX_LSC
        submitLsCInput();
#else
        print(inputText + "\n");
        inputResult = inputText;
        inputText.clear();
        cursorPosition = 0;
        waitingForInput = false;
        resetCursorBlink();
#ifndef FOR_WASM
        inputCondition.notify_one();
#endif
        scroll();
#endif
        break;
      }
#ifdef FOR_WASM
      if (!inputText.empty() || isMultiLineInput) {
        auto trimSpaces = [](const std::string &s) {
          const size_t start = s.find_first_not_of(" \t\r\n");
          if (start == std::string::npos)
            return std::string{};
          const size_t end = s.find_last_not_of(" \t\r\n");
          return s.substr(start, end - start + 1);
        };
        auto isBlockTerminator = [&](const std::string &s) {
          const std::string t = trimSpaces(s);
          return (t == "done" || t == "fi" || t == "end");
        };

        auto ensureNewlineBeforeEcho = [&]() {
          if (!orig_text.empty() && orig_text.back() != '\n') {
            print("\n");
            forceFrameRender();
          }
        };

        bool lineContinuation = false;
        if (!inputText.empty()) {
          size_t lastNonSpace = inputText.find_last_not_of(" \t");
          if (lastNonSpace != std::string::npos &&
              inputText[lastNonSpace] == '\\') {
            lineContinuation = true;
            inputText = inputText.substr(0, lastNonSpace);
          }
        }

        if (isMultiLineInput) {
          multiLineBuffer += "\n" + inputText;
        } else {
          multiLineBuffer = inputText;
        }
        MultiLineState state = checkMultiLineState(multiLineBuffer);

        if (lineContinuation || state.needsMoreInput) {
          isMultiLineInput = true;
          blockDepth = state.blockDepth;
          ensureNewlineBeforeEcho();
          print(prompt + inputText + "\n");
          stored_commands.push_back(inputText);
          store_offset = stored_commands.size();
          prompt = continuationPrompt;
          inputText.clear();
          cursorPosition = 0;
          resetCursorBlink();
          forceFrameRender();
        } else {
          ensureNewlineBeforeEcho();
          print(prompt + inputText + "\n");
          stored_commands.push_back(inputText);
          inputText.clear();
          cursorPosition = 0;
          resetCursorBlink();
          forceFrameRender();
          processCommand(app, multiLineBuffer);
          store_offset = stored_commands.size();
          isMultiLineInput = false;
          multiLineBuffer.clear();
          blockDepth = 0;
          prompt = "$ ";
        }
        scroll();
      } else {
        print(prompt + "\n");
        scroll();
      }
#else
#ifdef MASTERX_LSC
      processCommand(app, std::exchange(inputText, {}));
      store_offset = stored_commands.size();
      cyclingThroughHistory = false;
      cursorPosition = 0;
      resetCursorBlink();
      scroll();
#else
      if (!inputText.empty()) {
        processCommand(app, inputText);
        store_offset = stored_commands.size();
        inputText.clear();
        cursorPosition = 0;
        resetCursorBlink();
        scroll();
      }
#endif
#endif
      break;
    default:
      break;
    }
  }

  const auto rc = contentRect();
  if (e.type == SDL_MOUSEBUTTONDOWN) {
    const int mouseX = static_cast<int>(e.button.x);
    const int mouseY = static_cast<int>(e.button.y);

    const SDL_Point pointer{mouseX, mouseY};
    SDL_Rect scrollbarTrack = rc;
    if (altScreen && shellScreenTerminal)
      scrollbarTrack = textViewportRect();
    const SDL_Rect track{scrollbarTrack.x + scrollbarTrack.w - scrollBarWidth,
                         scrollbarTrack.y, scrollBarWidth, scrollbarTrack.h};
    const SDL_Rect thumb{
        scrollbarTrack.x + scrollbarTrack.w - scrollBarWidth, scrollBarPosY,
        scrollBarWidth, scrollBarHeight};
    if (e.button.button == SDL_BUTTON_LEFT && SDL_PointInRect(&pointer, &thumb)) {
      isScrolling = true;
      scrollBarDragOffset = mouseY - scrollBarPosY;
    } else if (e.button.button == SDL_BUTTON_LEFT && scrollBarHeight > 0 &&
               SDL_PointInRect(&pointer, &track)) {
      const bool shellScroll = altScreen && shellScreenTerminal;
      const int scrollableRange = scrollbarTrack.h - scrollBarHeight;
      const int outputCount = static_cast<int>(outputLines.size());
      int maxScroll = 0;
      if (shellScroll) {
        const int visibleRows = std::max(
            1, scrollbarTrack.h / std::max(1, mx::fontHeight(font)));
        maxScroll = std::max(0, outputCount - visibleRows);
      } else {
        int reservedInputRows = 0;
#ifdef MASTERX_LSC
        reservedInputRows = lsCInputRows();
#else
        int promptW = 0;
        if (font)
          mx::textSize(font, prompt.c_str(), &promptW, nullptr);
        const int reqInput = calculateWrappedLinesForText(
            inputText, scrollbarTrack.w - scrollBarWidth - promptW, promptW);
        reservedInputRows = std::max(1, reqInput);
#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
        if (!waitingForInput)
          reservedInputRows = 0;
#endif
#endif
        const int visibleOutputRows =
            std::max(1, maxVisibleLines - reservedInputRows);
        maxScroll = std::max(0, outputCount - visibleOutputRows);
      }
      if (scrollableRange > 0 && maxScroll > 0) {
        const int thumbTop = mouseY - scrollBarHeight / 2;
        const int position = std::clamp(thumbTop - scrollbarTrack.y, 0,
                                        scrollableRange);
        scrollOffset = static_cast<int>(
            (static_cast<long long>(position) * maxScroll +
             scrollableRange / 2) /
            scrollableRange);
      }
      render_text = false;
      return true;
    } else if (e.button.button == SDL_BUTTON_LEFT) {
      int row, col;
      if (pointToCell(mouseX, mouseY, row, col)) {
        selecting = true;
        hasSelection = true;
        selAnchorRow = selFocusRow = row;
        selAnchorCol = selFocusCol = col;
        render_text = false;
        return true;
      } else {
        if (hasSelection) {
          clearSelection();
          render_text = false;
        }
      }
    } else if (e.button.button == SDL_BUTTON_MIDDLE) {
      // X11-style middle-click paste from clipboard.
      pasteFromClipboard();
      return true;
    }
  }

  if (e.type == SDL_MOUSEBUTTONUP) {
    isScrolling = false;
    if (selecting && e.button.button == SDL_BUTTON_LEFT) {
      selecting = false;
      if (selAnchorRow == selFocusRow && selAnchorCol == selFocusCol) {
        hasSelection = false;
      }
      render_text = false;
    }
  }

  if (e.type == SDL_MOUSEMOTION && selecting) {
    int row, col;
    if (pointToCell(static_cast<int>(e.motion.x), static_cast<int>(e.motion.y), row, col)) {
      selFocusRow = row;
      selFocusCol = col;
      hasSelection = true;
      render_text = false;
    }
  }

  if (e.type == SDL_MOUSEMOTION && isScrolling) {
    const int mouseY = static_cast<int>(e.motion.y);
    const bool shellScroll = altScreen && shellScreenTerminal;
    SDL_Rect scrollbarTrack = shellScroll ? textViewportRect() : rc;
    int newScrollPosY = mouseY - scrollBarDragOffset;
    int trackTop = scrollbarTrack.y;
    int availableHeight = scrollbarTrack.h;
    int scrollableRange = availableHeight - scrollBarHeight;
    // Use the same maxScroll the draw and wheel paths use so the
    // bar's drag range matches what the wheel/draw can reach.
    int outputCount = static_cast<int>(outputLines.size());
    if (shellScroll) {
      const int visibleRows = std::max(1, scrollbarTrack.h /
                                           std::max(1, mx::fontHeight(font)));
      const int maxScroll = std::max(0, outputCount - visibleRows);
      if (scrollableRange > 0 && maxScroll > 0) {
        scrollOffset = ((newScrollPosY - trackTop) * maxScroll) /
                       scrollableRange;
        scrollOffset = my_max(0, my_min(scrollOffset, maxScroll));
      }
      render_text = false;
      return true;
    }
#ifdef MASTERX_LSC
    int reservedInputRows = lsCInputRows();
#else
    int promptW = 0;
    if (font)
      mx::textSize(font, prompt.c_str(), &promptW, nullptr);
    int maxWidth = rc.w - 10;
    int reqInput =
        calculateWrappedLinesForText(inputText, maxWidth - promptW, promptW);
    if (reqInput < 1)
      reqInput = 1;
    int reservedInputRows = reqInput;
#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
    if (!waitingForInput) {
      reservedInputRows = 0;
    }
#endif
#endif
    int visibleOutputRows = maxVisibleLines - reservedInputRows;
    if (visibleOutputRows < 1)
      visibleOutputRows = 1;
    int maxScroll = outputCount - visibleOutputRows;
    if (maxScroll < 0)
      maxScroll = 0;
    if (scrollableRange > 0 && maxScroll > 0) {
      scrollOffset = ((newScrollPosY - trackTop) * maxScroll) / scrollableRange;
      scrollOffset = my_max(0, my_min(scrollOffset, maxScroll));
    }
    render_text = false;
  }

  if (e.type == SDL_MOUSEWHEEL) {
    handleScrolling(static_cast<int>(e.wheel.y));
    render_text = false;
    return true;
  }

  if (!embedded_ && Window::event(app, e))
    return true;

  return false;
}

void Terminal::handleScrolling(int direction) {
  scrollOffset -= direction;
  // Match the draw-time clamp: the visible output area is
  // maxVisibleLines minus the rows reserved for the (possibly
  // wrapped) input echo, so the user can scroll until the last
  // output line sits at the bottom of that area.
  int outputCount = static_cast<int>(outputLines.size());
#ifdef MASTERX_LSC
  int reservedInputRows = lsCInputRows();
#else
  SDL_Rect rc;
  Window::getRect(rc);
  int promptW = 0;
  if (font)
    mx::textSize(font, prompt.c_str(), &promptW, nullptr);
  int maxWidth = rc.w - 10;
  int reqInput =
      calculateWrappedLinesForText(inputText, maxWidth - promptW, promptW);
  if (reqInput < 1)
    reqInput = 1;
  int reservedInputRows = reqInput;
#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
  if (!waitingForInput) {
    reservedInputRows = 0;
  }
#endif
#endif
  int visibleOutputRows = maxVisibleLines - reservedInputRows;
  if (visibleOutputRows < 1)
    visibleOutputRows = 1;
  int maxScroll = outputCount - visibleOutputRows;
  if (maxScroll < 0)
    maxScroll = 0;
  scrollOffset = my_max(0, my_min(scrollOffset, maxScroll));
}

void Terminal::processCommand(mxApp &app, std::string command) {
#ifdef MASTERX_LSC
  if (evaluationRunning)
    return;
  drainLsCOutput();
  evaluationInterrupted = false;
#endif
  if (command.empty()) {
#ifdef MASTERX_LSC
    submitLsCLine(command);
#endif
    return;
  }
#ifdef FOR_WASM
  bool clear = false;
#endif

#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
  if (echo_enabled) {
    stored_commands.push_back(command);
    store_offset = stored_commands.size() - 1;
  }
  echo_enabled = true;
#elif defined(MASTERX_LSC)
  stored_commands.push_back(command);
#endif

#if defined(MASTERX_LSC)
  const auto first = command.find_first_not_of(" \t\r\n");
  if (first != std::string::npos) {
    const auto name = std::string_view(command).substr(
        first, command.find_last_not_of(" \t\r\n") - first + 1);
    if (name == "clear" || name == "cls" || name == ":clear") {
      clearSelection();
      applyAnsiData("\x1b[2J");
      resetCursorBlink();
      return;
    }
  }
  if (ansiCursorCol > 0)
    applyAnsiData("\r\n");
  applyAnsiData(prompt + command + "\r\n");
  if (command.front() != ':') {
#ifdef MASTERX_LSC
    // Keep the common nano/edit commands available even on Windows, where a
    // native editor executable is not normally installed.  They use the same
    // in-process editor as :edit and therefore retain the current dimension.
    const auto commandWords = splitText(command);
    std::string editorName;
    size_t fileWord = 0;
    if (!commandWords.empty() && commandWords[0] == "edit") {
      editorName = commandWords[0];
      fileWord = 1;
    } else if (commandWords.size() >= 2 && commandWords[0] == "sh" &&
               commandWords[1] == "edit") {
      editorName = commandWords[1];
      fileWord = 2;
    }
    if (!editorName.empty()) {
      std::string fname;
      if (commandWords.size() > fileWord)
        fname = commandWords[fileWord];
      if (!fname.empty()) {
        const auto path = (lsCWorkingDirectory / utf8Path(fname)).u8string();
        fname.assign(path.begin(), path.end());
      }
      launchEditor(fname);
      return;
    }
#ifdef _WIN32
    if (!commandWords.empty() && commandWords[0] == "edit.exe") {
      submitLsCLine("sh " + command);
      return;
    }
#endif
#endif
    submitLsCLine(command);
    return;
  }
  const std::string prefix = ":";
#else
  const std::string prefix;
#endif
  std::vector<std::string> words;
  words = splitText(command);

  if (words.size() == 0)
    return;

  if (words[0] == prefix + "edit") {
    std::string fname;
    if (words.size() >= 2)
      fname = words[1];
    print(command + "\n");
#ifdef MASTERX_LSC
    if (!fname.empty()) {
      const auto path = (lsCWorkingDirectory / utf8Path(fname)).u8string();
      fname.assign(path.begin(), path.end());
    }
#endif
    launchEditor(fname);
    return;
  }
  if (command == prefix + "matrix") {
    if (ownerTabs_)
      ownerTabs_->toggleMatrix(app);
    else if (dim)
      dim->setMatrix(app, dim->matrix_tex, !dim->getMatrix());
    print(command + "\nNeo..\n");
    command.clear();
  } else if (words.size() == 2 && words[0] == prefix + "setfull" &&
             words[1] == "true") {
    app.set_fullscreen(app.win, true);
    print(command + "\nMasterX System: full screen is true\n");
    command.clear();
  } else if (words.size() == 2 && words[0] == prefix + "setfull" &&
             words[1] == "false") {
    app.set_fullscreen(app.win, false);
    print(command + "\nMasterX System: full screen is false\n");
    command.clear();
  } else if (words.size() == 4 && words[0] == prefix + "setcolor") {
    text_color.r = atoi(words[1].c_str());
    text_color.g = atoi(words[2].c_str());
    text_color.b = atoi(words[3].c_str());
    text_color.a = 255;
    print(command + "\nMasterX System: - set text color\n");
    command.clear();
  } else if (words.size() == 1 && words[0] == prefix + "about") {
    print(command + "\nMasterX System written by Jared Bruni\n(C) 2026 "
                    "LostSideDead Software.\nhttps://lostsidedead.biz\n");
    command.clear();
#ifndef MASTERX_LSC
  } else if (words.size() == 1 && words[0] == prefix + "clear") {
    orig_text = "";
    sendCommand("\n");
    print("");
    scroll();
#ifdef FOR_WASM
    clear = true;
#endif
    print("");
#endif
  }

#ifdef MASTERX_LSC
  if (!command.empty())
    submitLsCLine(command);
#elif !defined(FOR_WASM)
  std::string cmd = command + "\n";
  if (command != "clear")
    if (write(master_fd, cmd.c_str(), cmd.size()) < 0) {
      mx::system_err << "MasterX System: Error on write..\n";
    }
#else
  if (command.length() > 0 && clear == false) {
    resetWasmLoop();
    Terminal *term = this;
    setCmdUpdateCallback([term](const std::string &chunk) {
      if (!chunk.empty()) {
        term->print(chunk);
        forceFrameRender();
      }
    });

    setCmdInputCallback([term]() -> std::string { return term->getInput(); });

    setCmdFlushCallback([term](const std::string &pending) {
      if (!pending.empty()) {
        term->print(pending);
        term->scroll();
        forceFrameRender();
      }
    });

    executeCmd(command);

    setCmdUpdateCallback(nullptr);
    setCmdInputCallback(nullptr);
    setCmdFlushCallback(nullptr);
  }
#endif
  scroll();
}

bool isAscii(char c) {
  if (c == ' ')
    return true;
  if (c == '\t')
    return false;
  return isprint(static_cast<unsigned char>(c)) && c >= 32 && c <= 126;
}

std::string trimR(const std::string &s) {
  std::string temp;
  temp.reserve(s.length());
  for (char c : s) {
    if (c == '\t') {
      temp += "    ";
    } else if (isAscii(c))
      temp += c;
  }
  return temp;
}

void Terminal::updateText(const std::string &text) {
  if (!text.empty())
    orig_text += text;

  if (orig_text.length() > 4096)
    orig_text = orig_text.substr(orig_text.size() - 4096);
}

void Terminal::print(const std::string &s) {
  updateText(s);
  resetCursorBlink();
  std::string line;
  SDL_Rect rc;
  Window::getRect(rc);
  int maxWidth = rc.w - 10;
  int w, h;
  outputLines.clear();
  outputLineColors.clear();
  std::string total = orig_text;
  std::istringstream stream(total);
  while (std::getline(stream, line)) {
    if (line.length() > 0) {
      std::string currentLine;
      CharStyle defStyle{text_color, {0, 0, 0, 0}, false, false};
      for (size_t i = 0; i < line.length(); ++i) {
        currentLine += line[i];
        mx::textSize(font, currentLine.c_str(), &w, &h);
        if (w > maxWidth) {
          size_t lastSpace = currentLine.find_last_of(' ');
          if (lastSpace != std::string::npos) {
            std::string part = currentLine.substr(0, lastSpace);
            if (!part.empty()) {
              std::string cleanPart = trimR(part);
              outputLines.push_back(cleanPart);
              outputLineColors.emplace_back(cleanPart.size(), defStyle);
            }
            currentLine = currentLine.substr(lastSpace + 1);
          } else {
            if (!currentLine.empty()) {
              std::string cleanPart = trimR(currentLine);
              outputLines.push_back(cleanPart);
              outputLineColors.emplace_back(cleanPart.size(), defStyle);
            }
            currentLine.clear();
          }
        }
      }
      if (!currentLine.empty()) {
        std::string cleanPart = trimR(currentLine);
        outputLines.push_back(cleanPart);
        outputLineColors.emplace_back(cleanPart.size(), defStyle);
      }
      scroll();
    }
  }

  if (outputLines.empty()) {
    outputLines.push_back("");
    outputLineColors.emplace_back();
  }

  // Keep ANSI parser state aligned when plain text output is used.
  ansiLines = outputLines;
  ansiLineColors = outputLineColors;
  ansiCursorRow = static_cast<int>(ansiLines.size()) - 1;
  ansiCursorCol = static_cast<int>(ansiLines.back().size());
  ansiCurrentColor = text_color;
  ansiCurrentBg = {0, 0, 0, 0};
  ansiBold = false;
  ansiUnderline = false;
  ansiInitialized = true;
#ifdef MASTERX_LSC
  if (orig_text.empty()) {
    outputLines.clear();
    outputLineColors.clear();
  }
#endif
  scroll();
}

int Terminal::calculateWrappedLinesForText(const std::string &text,
                                           int maxWidth, int promptWidth) {
  if (text.empty()) {
    return 1;
  }

#ifdef FOR_WASM
  if (text.find('\n') != std::string::npos) {
    int contPromptWidth = 0;
    mx::textSize(font, continuationPrompt.c_str(), &contPromptWidth, nullptr);

    auto countSegment = [&](const std::string &segmentText,
                            int segmentPromptWidth) {
      if (segmentText.empty()) {
        return 1;
      }

      int lineCount = 0;
      std::string lineToRender;
      int currentWidth = 0;
      bool isFirstLine = true;

      for (size_t i = 0; i < segmentText.length(); ++i) {
        lineToRender += segmentText[i];
        mx::textSize(font, lineToRender.c_str(), &currentWidth, nullptr);
        int currentMaxWidth =
            isFirstLine ? maxWidth - segmentPromptWidth : maxWidth;
        if (currentWidth > currentMaxWidth) {
          lineCount++;
          lineToRender.clear();
          lineToRender += segmentText[i];
          mx::textSize(font, lineToRender.c_str(), &currentWidth, nullptr);
          isFirstLine = false;
        }
      }

      if (!lineToRender.empty()) {
        lineCount++;
      }
      return lineCount;
    };

    int total = 0;
    bool firstLogicalLine = true;
    size_t pos = 0;
    while (true) {
      size_t next = text.find('\n', pos);
      std::string segment = (next == std::string::npos)
                                ? text.substr(pos)
                                : text.substr(pos, next - pos);
      total += countSegment(segment,
                            firstLogicalLine ? promptWidth : contPromptWidth);
      if (next == std::string::npos) {
        break;
      }
      pos = next + 1;
      firstLogicalLine = false;
    }

    return total;
  }
#endif

  int lineCount = 0;
  std::string lineToRender;
  int currentWidth = 0;
  bool isFirstLine = true;
  for (size_t i = 0; i < text.length(); ++i) {
    lineToRender += text[i];
    mx::textSize(font, lineToRender.c_str(), &currentWidth, nullptr);
    int currentMaxWidth = isFirstLine ? maxWidth - promptWidth : maxWidth;
    if (currentWidth > currentMaxWidth) {
      lineCount++;
      lineToRender.clear();
      lineToRender += text[i];
      mx::textSize(font, lineToRender.c_str(), &currentWidth, nullptr);
      isFirstLine = false;
    }
  }
  if (!lineToRender.empty()) {
    lineCount++;
  }
  return lineCount;
}

int Terminal::calculateTotalWrappedLines() {
  int totalWrappedLines = 0;
  SDL_Rect rc;
  Window::getRect(rc);
  int maxWidth = rc.w - 10;

  for (const std::string &line : outputLines) {
    int w, h;
    mx::textSize(font, line.c_str(), &w, &h);

    if (w <= maxWidth) {
      totalWrappedLines++;
    } else {

      int wrappedLines = (w + maxWidth - 1) / maxWidth;
      totalWrappedLines += wrappedLines;
    }
  }

  return totalWrappedLines;
}

int Terminal::total_Lines() {
  int totalLines = static_cast<int>(outputLines.size());
#ifdef MASTERX_LSC
  return totalLines + lsCInputRows();
#else
#if !defined(MASTERX_LSC) && !defined(FOR_WASM)
  if (!waitingForInput) {
    return totalLines;
  }
#endif
  SDL_Rect rc;
  Window::getRect(rc);

  int promptWidth;
  mx::textSize(font, prompt.c_str(), &promptWidth, nullptr);
  int total = calculateWrappedLinesForText(inputText, rc.w - 20, promptWidth);
  total += totalLines;
  return total;
#endif
}

void Terminal::scroll() {
  int totalLines = total_Lines();
  SDL_Rect viewport = textViewportRect();
  int lineHeight = mx::fontHeight(font);
  if (lineHeight <= 0)
    lineHeight = 16;
  maxVisibleLines = viewport.h / lineHeight;
  if (maxVisibleLines < 1)
    maxVisibleLines = 1;
  // Auto-scroll so the cursor row stays visible. Real terminals
  // pin the cursor to the bottom-most visible row when output
  // arrives, so we keep scrollOffset at totalLines-maxVisibleLines
  // unless the user has scrolled up past it. We also clamp when
  // a reflow shrinks the total line count below the current
  // offset (otherwise the cursor would be hidden below the view).
  int targetBottom = my_max(0, totalLines - maxVisibleLines);
  if (totalLines > maxVisibleLines) {
    if (scrollOffset < targetBottom) {
      scrollOffset = targetBottom;
    } else if (scrollOffset > targetBottom &&
               ansiCursorRow >= scrollOffset + maxVisibleLines) {
      // Cursor moved below the visible range (e.g. after a
      // narrower reflow). Snap back to bottom.
      scrollOffset = targetBottom;
    }
  } else {
    scrollOffset = 0;
  }
}

void Terminal::stateChanged(bool min, bool max, bool closed) {
  isMaximized = max;
  // Recompute wrap/scroll without rebuilding colors from plain text
  // (print("") would discard ANSI color info captured during parsing).
  scroll();
  Window::dragging = false;
}

bool Terminal::sessionAlive() const {
#ifdef MASTERX_LSC
  return interpreter != nullptr;
#elif !defined(FOR_WASM)
  if (bashPID <= 0)
    return false;
  int status = 0;
  pid_t r = ::waitpid(bashPID, &status, WNOHANG);
  // r == 0 means still running; r == bashPID means exited; -1 error.
  return r == 0;
#else
  return true;
#endif
}

#ifdef MASTERX_LSC
namespace {

std::string lsCReplDiagnostic(const std::exception &error) {
  // Interactive submissions are parsed with the session's accumulated source.
  // Its line and column numbers do not refer to the input the user sees.
  static const std::regex location(
      R"( at line [0-9]+(?:, column [0-9]+)?(?=, found ')| on line [0-9]+(?=$| at line |\n))");
  return std::regex_replace(error.what(), location, "");
}

bool hasOpenLsCDelimiter(const std::string &source) {
  std::istringstream input(source);
  Scanner scanner(input);
  std::vector<char> closers;
  try {
    for (const auto &token : scanner.lex()) {
      if (token.get_type() != TOKEN_TYPE::OPERATOR || token.get_token().size() != 1)
        continue;
      char symbol = token.get_token()[0];
      switch (symbol) {
      case '(':
        closers.push_back(')');
        break;
      case '[':
        closers.push_back(']');
        break;
      case '{':
        closers.push_back('}');
        break;
      case ')':
      case ']':
      case '}':
        if (closers.empty() || closers.back() != symbol)
          return false;
        closers.pop_back();
        break;
      }
    }
  } catch (const ScannerError &error) {
    return std::string_view(error.what()).starts_with("Unterminated comment");
  }
  return !closers.empty();
}

#ifndef _WIN32
enum class GraphicsModuleKind { graphics, mxvk };

class GraphicsModule {
public:
  GraphicsModule(LsCDesktop &desktop, const std::string &path, GraphicsModuleKind kind,
                 LsCDesktop::CurrentRun currentRun)
      : desktop(desktop), currentRun(std::move(currentRun)),
        isMxvk(kind == GraphicsModuleKind::mxvk),
        owner(isMxvk ? mxvkOwner : graphicsOwner),
        library(SDL_LoadObject(path.c_str()), SDL_UnloadObject) {
    if (!library)
      throw std::runtime_error("Could not load module " + path + ": " + SDL_GetError());
    close = reinterpret_cast<void (*)()>(
        SDL_LoadFunction(library.get(), isMxvk ? "mxvk_close" : "gfx_close"));
    running = reinterpret_cast<int (*)()>(
        SDL_LoadFunction(library.get(), isMxvk ? "mxvk_running" : "gfx_running"));
    if (!close || !running)
      throw std::runtime_error("Missing window lifecycle functions in " + path);
  }

  ~GraphicsModule() {
    desktop.runGraphicsCall([this] {
      if (owner == this) {
        close();
        owner = nullptr;
      }
      library.reset();
    });
  }

  void dispatch(std::string_view name, const std::function<void()> &call) {
    if (name == (isMxvk ? "mxvk_delay" : "gfx_delay") ||
        name == (isMxvk ? "mxvk_ticks" : "gfx_ticks")) {
      call();
      return;
    }
    if (isMxvk && name == "console_read" && currentRun) {
      if (const auto run = currentRun(); run && run->interrupted)
        throw std::runtime_error("MXVK console input interrupted");
    }
    const bool opensWindow = isMxvk ? (name == "mxvk_open" || name == "mxvk_open_window" ||
                                      name == "mxvk_open_headless")
                                    : name == "gfx_open";
    desktop.runGraphicsCall([&] {
      call();
      if (name == (isMxvk ? "mxvk_close" : "gfx_close"))
        owner = nullptr;
      else if (opensWindow && !owner && running())
        owner = this;
    });
  }

private:
  // Each module has one window shared by its imports. Access the owners on the SDL thread.
  static inline GraphicsModule *graphicsOwner = nullptr;
  static inline GraphicsModule *mxvkOwner = nullptr;
  LsCDesktop &desktop;
  LsCDesktop::CurrentRun currentRun;
  const bool isMxvk;
  GraphicsModule *&owner;
  std::unique_ptr<SDL_SharedObject, decltype(&SDL_UnloadObject)> library;
  void (*close)();
  int (*running)();
};
#endif

void importLsCModule(Interpreter &interpreter, const std::string &module,
                     const std::string &declarations
#ifndef _WIN32
                     , LsCDesktop *desktop = nullptr, LsCDesktop::CurrentRun currentRun = {}
#endif
                     ) {
  auto path = std::filesystem::path(std::u8string(module.begin(), module.end()));
  if (!std::filesystem::is_regular_file(path)) {
    interpreter.import_module(module, declarations);
    return;
  }

  path = std::filesystem::absolute(path);
#ifdef _WIN32
  // Resolve DLL dependencies beside the selected module before MXParser
  // acquires its own reference via LoadLibraryW.
  HMODULE library = LoadLibraryExW(path.c_str(), nullptr,
      LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
  if (!library)
    throw std::runtime_error("Could not load module " + module +
                             " (Windows error " + std::to_string(GetLastError()) + ")");
  const std::unique_ptr<std::remove_pointer_t<HMODULE>, decltype(&FreeLibrary)>
      loadedModule(library, FreeLibrary);
#endif
  const auto absolutePath = path.u8string();
  const std::string libraryPath(absolutePath.begin(), absolutePath.end());
#ifndef _WIN32
  const auto stem = path.stem();
  const bool isMxvk = stem == "libls-mxvk" || stem == "libmxvk";
  if (desktop && (isMxvk || stem == "libls-graphics" || stem == "libgraphics")) {
    const auto kind = isMxvk ? GraphicsModuleKind::mxvk : GraphicsModuleKind::graphics;
    auto graphics = std::make_shared<GraphicsModule>(
        *desktop, libraryPath, kind, std::move(currentRun));
    interpreter.import_module(libraryPath, declarations,
                              [graphics](std::string_view name, const auto &call) {
      graphics->dispatch(name, call);
    });
    return;
  }
#endif
  interpreter.import_module(libraryPath, declarations);
}

std::pair<std::string, std::string> findLsCModule(const std::string &name) {
  const auto directory = desktopInstallRoot() / "modules";
  const auto header = directory / (name + ".ls-h");
#ifdef _WIN32
  auto library = directory / (name + ".dll");
  if (!std::filesystem::is_regular_file(library))
    library = directory / ("ls-" + name + ".dll");
#else
#ifdef __APPLE__
  constexpr auto extension = ".dylib";
#else
  constexpr auto extension = ".so";
#endif
  auto library = directory / ("lib" + name + extension);
  if (!std::filesystem::is_regular_file(library))
    library = directory / ("libls-" + name + extension);
#endif
  if (!std::filesystem::is_regular_file(library) ||
      !std::filesystem::is_regular_file(header)) {
    throw std::runtime_error("Module '" + name + "' needs a shared library and " + name +
                             ".ls-h in " + directory.string());
  }

  const auto libraryPath = library.u8string();
  const auto headerPath = header.u8string();
  return {std::string(libraryPath.begin(), libraryPath.end()),
          std::string(headerPath.begin(), headerPath.end())};
}

// Inspect the leading tokens so a directive inside a comment or string is ordinary source text.
// Replace directives with spaces to preserve source positions for the parser.
std::vector<std::pair<std::string, size_t>> scriptModuleDirectives(std::string &source) {
  std::istringstream input(source);
  Scanner scanner(input);
  auto tokens = scanner.lex();
  std::vector<std::pair<std::string, size_t>> modules;
  size_t line = 1, lineStart = 0;
  const auto offset = [&](const Token &token) {
    while (line < token.get_line()) {
      const auto newline = source.find_first_of("\r\n", lineStart);
      lineStart = newline + (source.compare(newline, 2, "\r\n") == 0 ? 2 : 1);
      ++line;
    }
    return lineStart + token.get_column() - 1;
  };

  auto token = tokens.begin();
  while (token != tokens.end() && (*token).get_type() == TOKEN_TYPE::IDENTIFIER &&
         (*token).get_token() == "using") {
    const auto directiveLine = (*token).get_line();
    const auto directiveColumn = (*token).get_column();
    const auto start = offset(*token);
    if (++token == tokens.end() || (*token).get_type() != TOKEN_TYPE::IDENTIFIER)
      break;
    const auto name = (*token).get_token();
    if (++token == tokens.end() || (*token).get_char_type() != CHAR_TYPE::CHAR_SEMICOLON)
      throw ParserException("Expected ';' after 'using " + name + "'",
                            SourceLocation{directiveLine, name, directiveColumn});
    const auto end = offset(*token) + 1;
    for (size_t i = start; i < end; ++i) {
      if (source[i] != '\r' && source[i] != '\n')
        source[i] = ' ';
    }
    modules.emplace_back(name, directiveLine);
    ++token;
  }
  return modules;
}

#ifdef _WIN32
// Release window resources on their owning thread before MXParser unloads the DLL.
void closeLsCModuleWindows(const std::vector<std::pair<std::string, std::string>> &modules) {
  if (modules.empty())
    return;
  BOOL ownsWindow = FALSE;
  EnumThreadWindows(GetCurrentThreadId(), [](HWND, LPARAM data) -> BOOL {
    *reinterpret_cast<BOOL *>(data) = TRUE;
    return FALSE;
  }, reinterpret_cast<LPARAM>(&ownsWindow));
  if (!ownsWindow)
    return;
  for (const auto &entry : modules) {
    const auto path = utf8Path(entry.first);
    const auto filename = path.filename();
    const char *closeSymbol = nullptr;
    if (filename == "ls-graphics.dll" || filename == "graphics.dll")
      closeSymbol = "gfx_close";
    else if (filename == "ls-mxvk.dll" || filename == "mxvk.dll")
      closeSymbol = "mxvk_close";
    if (closeSymbol) {
      if (const auto module = GetModuleHandleW(path.c_str())) {
        if (const auto close = GetProcAddress(module, closeSymbol))
          reinterpret_cast<void (*)()>(close)();
      }
    }
  }
}

struct ScriptModuleWindows {
  const std::vector<std::pair<std::string, std::string>> &modules;
  ~ScriptModuleWindows() { closeLsCModuleWindows(modules); }
};
#endif

bool definesLsCMain(const std::string &source) {
  std::istringstream input(source);
  Scanner scanner(input);
  auto tokens = scanner.lex();
  int braces = 0;
  for (auto it = tokens.begin(); it != tokens.end(); ++it) {
    const auto &token = *it;
    if (token.get_char_type() == CHAR_TYPE::CHAR_LBRACE)
      ++braces;
    else if (token.get_char_type() == CHAR_TYPE::CHAR_RBRACE)
      --braces;
    if (braces != 0 || token.get_type() != TOKEN_TYPE::IDENTIFIER ||
        token.get_token() != "main")
      continue;

    if (++it == tokens.end())
      break;
    if ((*it).get_char_type() != CHAR_TYPE::CHAR_LPAREN)
      continue;
    int parens = 1;
    while (parens != 0 && ++it != tokens.end()) {
      if ((*it).get_char_type() == CHAR_TYPE::CHAR_LPAREN)
        ++parens;
      else if ((*it).get_char_type() == CHAR_TYPE::CHAR_RPAREN)
        --parens;
    }
    if (it == tokens.end() || ++it == tokens.end())
      break;
    if ((*it).get_char_type() == CHAR_TYPE::CHAR_LBRACE)
      return true;
  }
  return false;
}

constexpr std::string_view lsCSnippetPrefix = "int main(int argc, char **argv) {\n{\n";

void wrapLsCSnippet(std::string &source) {
  source.insert(0, lsCSnippetPrefix);
  source += "\n}\nreturn 0;\n}";
}

} // namespace

void Terminal::configureLsCInterpreter(Interpreter &session) {
  session.register_function("setcolor", NativeCallback([this](const auto &args) {
    const SDL_Color color{args.at(0).template as<Uint8>(), args.at(1).template as<Uint8>(),
                          args.at(2).template as<Uint8>(), 255};
    lsCDesktop.submit(LsCDesktop::Command([this, color](mxApp &, Dimension &) {
      if (ansiCurrentColor.r == text_color.r && ansiCurrentColor.g == text_color.g &&
          ansiCurrentColor.b == text_color.b)
        ansiCurrentColor = color;
      text_color = color;
      return 0;
    }), evaluationRun);
    return ExecutionValue{std::monostate{}};
  }));
  session.submit("void setcolor(int r, int g, int b);");
  session.register_function("gettextcolor", NativeCallback([this](const auto &) {
    return ExecutionValue{static_cast<int64_t>(lsCDesktop.submit(LsCDesktop::Command(
        [this](mxApp &, Dimension &) {
          return (text_color.r << 16) | (text_color.g << 8) | text_color.b;
        }), evaluationRun))};
  }));
  session.submit("int gettextcolor(void);");
  session.set_console_io([this] { return readLsCInput(); },
                         [this](std::string_view text) { appendLsCOutput(text); });
  session.set_interrupt_handler([this] { return evaluationInterrupted.load(); });
  session.register_function("cstd_shell", NativeCallback([this](const auto &args) {
    return ExecutionValue{static_cast<int64_t>(runLsCShell(args.at(0).string()))};
  }));
  session.submit("int cstd_shell(const char *command);");
  session.register_function("setshader", NativeCallback([this](const auto &args) {
    if (!ownerTabs_)
      throw std::runtime_error("setshader requires the Terminal dimension");
    const auto filename = args.at(0).string();
    const auto path = lsCWorkingDirectory / utf8Path(filename);
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
      throw std::runtime_error("Could not open shader: " + filename);
    const auto size = file.tellg();
    if (size <= 0 || size > 1024 * 1024)
      throw std::runtime_error("Shader must contain between 1 byte and 1 MiB: " + filename);
    std::string source(static_cast<size_t>(size), '\0');
    file.seekg(0);
    if (!file.read(source.data(), static_cast<std::streamsize>(source.size())) ||
        source.find('\0') != std::string::npos)
      throw std::runtime_error("Could not read shader text: " + filename);
    if (source.starts_with("\xef\xbb\xbf"))
      source.erase(0, 3);
    lsCDesktop.submit(LsCDesktop::Command(
        [tabs = ownerTabs_, source = std::move(source), filename](mxApp &app, Dimension &) {
          try {
            tabs->setShader(app, source);
          } catch (const std::runtime_error &error) {
            throw std::runtime_error(filename + ": " + error.what());
          }
          return 0;
        }), evaluationRun);
    return ExecutionValue{std::monostate{}};
  }));
  session.submit("void setshader(const char *filename);");
  session.register_function("setbackground", NativeCallback([this](const auto &args) {
    if (!ownerTabs_)
      throw std::runtime_error("setbackground requires the Terminal dimension");
    const auto filename = (lsCWorkingDirectory / utf8Path(args.at(0).string())).u8string();
    lsCDesktop.submit(LsCDesktop::Command(
        [tabs = ownerTabs_, path = std::string(filename.begin(), filename.end())](mxApp &app, Dimension &) {
          tabs->setBackground(app, path);
          return 0;
        }), evaluationRun);
    return ExecutionValue{std::monostate{}};
  }));
  session.submit("void setbackground(const char *filename);");
  lsCDesktop.bind(session, lsCWorkingDirectory, [this] { return evaluationRun; });
}

void Terminal::updateLsCPrompt() {
  std::lock_guard<std::mutex> lock(inputMutex);
  const auto directory = lsCWorkingDirectory.u8string();
  prompt = "ls-c " + std::string(directory.begin(), directory.end()) + " $> ";
  lsCDirectoryChanged = false;
}

int Terminal::lsCInlineInputColumn() const {
  if (waitingForInput && !outputLines.empty() &&
      ansiCursorRow == static_cast<int>(outputLines.size()) - 1)
    return ansiCursorCol;
  return 0;
}

int Terminal::lsCInputRows() const {
  const int inlineColumn = lsCInlineInputColumn();
  const int prefix = waitingForInput ? inlineColumn : utf8_cell_count(prompt);
  const int requested = (prefix + utf8_cell_count(inputText)) / termCols + (inlineColumn == 0);
  const int lineHeight = std::max(1, mx::fontHeight(font));
  const int paneRows = textViewportRect().h / lineHeight;
  // A long prompt can wrap across the entire pane at large font sizes.
  // Leave room for recent output, including a trailing newline.
  const int outputRows = std::min(2, static_cast<int>(outputLines.size()));
  const int inputLimit = std::max(1, paneRows - outputRows);
  return std::min(requested, inputLimit);
}

void Terminal::drawLsCInput(mxApp &app, const SDL_Rect &viewport, int y, int lineHeight,
                            int initialColumn) {
  const std::string prefix = waitingForInput ? "" : prompt;
  const std::string text = prefix + inputText;
  const int cells = utf8_cell_count(text);
  int cellWidth = 0;
  mx::textSize(font, "M", &cellWidth, nullptr);
  y += (initialColumn / termCols) * lineHeight;
  initialColumn %= termCols;

  const int cursor = initialColumn + utf8_cell_count(prefix) +
                     utf8_cell_count(inputText.substr(0, cursorPosition));
  const int cursorRow = cursor / termCols;
  const int visibleRows = std::max(1, (viewport.y + viewport.h - y) / lineHeight);
  const int firstRow = std::max(0, cursorRow - visibleRows + 1);
  int column = firstRow == 0 ? initialColumn : 0;
  int offset = std::max(0, firstRow * termCols - initialColumn);

  for (int row = 0; row < visibleRows && offset < cells; ++row) {
    const int end = std::min(cells, offset + termCols - column);
    const auto beginByte = utf8_cell_to_byte(text, offset);
    const auto endByte = utf8_cell_to_byte(text, end);
    renderText(app, text.substr(beginByte, endByte - beginByte),
               viewport.x + column * cellWidth, y + row * lineHeight);
    offset = end;
    column = 0;
  }

  drawCursor(app, viewport.x + (cursor % termCols) * cellWidth,
             y + (cursorRow - firstRow) * lineHeight, cursorBlinkOn());
}

int Terminal::runLsCShell(const std::string &command) {
  auto directory = lsCWorkingDirectory;
  const auto output = [this](std::string_view text) { appendLsCOutput(text); };
  const auto option = std::string_view(command).substr(0, command.find_first_of(" \t"));
  const bool powerShell = option == "--powershell" || option == "--ps";
  const bool interactiveShell = command == "shell";
  const bool interactiveMxcmd = command == "mxcmd";
#ifdef _WIN32
  if (option == "--wsl") {
    const auto start = command.find_first_not_of(" \t", 5);
    if (start == std::string::npos) {
      appendLsCOutput("Usage: sh --wsl <Bash command>\r\n");
      return 2;
    }
    return runWindowsWslBash(std::string_view(command).substr(start), directory, evaluationInterrupted,
        output);
  }
  if (option == "--color" || powerShell) {
    const auto start = command.find_first_not_of(" \t", option.size());
    if (start == std::string::npos) {
      appendLsCOutput("Usage: sh " + std::string(option) + " <command>\r\n");
      return 2;
    }
    std::pair<int, int> dimensions;
    {
      std::lock_guard lock(inputMutex);
      dimensions = shellDimensions;
    }
    if (powerShell)
      return runWindowsPowerShell(std::string_view(command).substr(start), directory,
                                  evaluationInterrupted, dimensions, output);
    return runWindowsColorCommand(command.substr(start), directory, evaluationInterrupted, dimensions,
                                  output);
  }
  const bool editorCommand = interactiveShell || interactiveMxcmd || isWindowsTerminalEditor(command);
  std::string shellCommand = command;
#else
  const bool interactive = option == "--interactive";
  const bool color = option == "--color";
  const bool transientBash = option == "--wsl";
  const bool explicitMode = interactive || powerShell || color || transientBash || option == "--bash";
  std::string shellCommand = command;
  if (explicitMode) {
    const auto start = command.find_first_not_of(" \t", option.size());
    if (start == std::string::npos) {
      appendLsCOutput("Usage: sh " + std::string(option) + " <command>\r\n");
      return 2;
    }
    shellCommand = command.substr(start);
  }
  const bool editorCommand = interactiveShell || interactiveMxcmd || interactive ||
                             (!explicitMode && isLinuxTerminalEditor(shellCommand));
  if (!explicitMode && (option == "edit")) {
    const auto editor = std::getenv("EDITOR");
    const std::string program = editor && *editor ? editor : "nano";
    shellCommand.replace(0, option.size(), program);
  }
  if (color || powerShell) {
    ShellTerminal terminal;
    {
      std::lock_guard lock(inputMutex);
      terminal.resize(shellDimensions.first, shellDimensions.second);
    }
    return runLinuxShell(shellCommand, directory, evaluationInterrupted,
        output, powerShell ? LinuxShellMode::powershell : LinuxShellMode::color, &terminal);
  }
  if (transientBash)
    return runLinuxShell(shellCommand, directory, evaluationInterrupted, output);
#endif
  if (editorCommand) {
#ifndef _WIN32
    if (interactiveMxcmd) {
      shellCommand = "exec mxcmd-cli";
    } else if (interactiveShell) {
      const char *environmentShell = std::getenv("SHELL");
      std::string shell = environmentShell && *environmentShell ? environmentShell : "bash";
      const auto slash = shell.find_last_of("/\\");
      const auto shellName = slash == std::string::npos ? shell : shell.substr(slash + 1);
      if (shellName != "bash" && shellName != "zsh")
        shell = "bash";
      shellCommand = "exec " + shell + " -i";
    }
#endif
    auto terminal = std::make_shared<ShellTerminal>();
    {
      std::lock_guard lock(inputMutex);
      terminal->resize(shellDimensions.first, shellDimensions.second);
      shellOutput.clear();
      shellTerminal = terminal;
    }
    auto finish = [this] {
      std::lock_guard lock(inputMutex);
      shellTerminal.reset();
      shellOutput.clear();
    };
    int status;
    const auto terminalOutput = [this](std::string_view text) {
      std::lock_guard lock(inputMutex);
      shellOutput.append(text);
    };
    try {
#ifdef _WIN32
      if (interactiveMxcmd)
        status = runWindowsMxcmd(directory, evaluationInterrupted, *terminal, terminalOutput);
      else if (interactiveShell)
        status = runWindowsInteractiveShell(directory, evaluationInterrupted, *terminal, terminalOutput);
      else
        status = runWindowsTerminalEditor(shellCommand, directory, evaluationInterrupted,
                                          *terminal, terminalOutput);
#else
      status = runLinuxShell(shellCommand, directory, evaluationInterrupted, terminalOutput,
                             LinuxShellMode::interactive, terminal.get());
#endif
    } catch (...) {
      finish();
      throw;
    }
    finish();
    if (status == 9009 || status == 127) {
      if (interactiveMxcmd)
        appendLsCOutput("mxcmd-cli not found. Build with WITH_MXCMD=ON or add mxcmd-cli to PATH.\r\n");
      else
        appendLsCOutput("Terminal command not found. Check that it is installed and on PATH.\r\n");
    }
    return status;
  }
#ifdef _WIN32
  const int status = runWindowsShell(shellCommand, directory, evaluationInterrupted, output);
#else
  const int status = runLinuxShell(shellCommand, directory, evaluationInterrupted, output);
#endif
  std::lock_guard<std::mutex> lock(inputMutex);
  if (directory != lsCWorkingDirectory) {
    lsCWorkingDirectory = std::move(directory);
    lsCDirectoryChanged = true;
  }
  return status;
}

void Terminal::importLsCModulePaths(std::pair<std::string, std::string> paths) {
  importLsCModule(*interpreter, paths.first, paths.second
#ifndef _WIN32
                  , &lsCDesktop, [this] { return evaluationRun; }
#endif
                  );
  importedModules.push_back(std::move(paths));
}

void LsCDesktop::loadStandardIO(Interpreter &interpreter) {
  const auto [library, declarations] = findLsCModule("cstd");
  importLsCModule(interpreter, library, declarations);
  interpreter.submit("int getc(unsigned long long stream) { return cstd_fgetc(stream); }");
}

std::optional<LsCDesktop::SyntaxDiagnostic> LsCDesktop::checkSyntax(std::string source) {
  size_t prefixLines = 0;
  const auto lastLine = static_cast<size_t>(std::count(source.begin(), source.end(), '\n')) + 1;
  try {
    scriptModuleDirectives(source);
    if (!definesLsCMain(source)) {
      wrapLsCSnippet(source);
      prefixLines = static_cast<size_t>(std::count(lsCSnippetPrefix.begin(), lsCSnippetPrefix.end(), '\n'));
    }
    std::istringstream input(source);
    Parser parser(input);
    parser.parse_program();
    return std::nullopt;
  } catch (const ParserException &error) {
    const auto &location = error.location;
    if (location.line <= prefixLines)
      return SyntaxDiagnostic{error.what(), 0, 0};
    const auto line = location.line - prefixLines;
    std::string message = error.what();
    if (const auto suffix = message.rfind(" at line " + std::to_string(location.line));
        suffix != std::string::npos)
      message.resize(suffix);
    return SyntaxDiagnostic{std::move(message), std::min(line, lastLine),
                            line <= lastLine ? std::max<size_t>(location.column, 1) : 1};
  } catch (const ScannerError &error) {
    return SyntaxDiagnostic{error.what(), 0, 0};
  }
}

int LsCDesktop::runFile(const std::vector<std::string> &arguments,
                        const std::filesystem::path &directory,
                        const std::function<void(Interpreter &)> &configure,
                        const std::vector<std::pair<std::string, std::string>> *inheritedModules,
                        CurrentRun currentRun) {
#ifdef _WIN32
  (void)currentRun;
#endif
  const auto &filename = arguments.front();
  const auto path = std::filesystem::absolute(directory / utf8Path(filename));
  std::ifstream input(path, std::ios::binary);
  if (!input)
    throw std::runtime_error("Could not open script: " + filename);
  std::string source{std::istreambuf_iterator<char>(input), {}};
  if (input.bad())
    throw std::runtime_error("Could not read script: " + filename);
  if (source.starts_with("\xef\xbb\xbf"))
    source.erase(0, 3);
  const auto requestedModules = scriptModuleDirectives(source);

  // Scripts may have long-lived event loops. Their caller supplies cancellation.
  ExecutionLimits limits;
  limits.instructions = 0;
  Interpreter script(limits);
  configure(script);
  if (!inheritedModules)
    loadStandardIO(script);

  std::vector<std::pair<std::string, std::string>> localModules;
#ifdef _WIN32
  const ScriptModuleWindows cleanup{localModules};
#endif
  std::unordered_set<std::string> importedNames;
  for (const auto &[name, line] : requestedModules) {
    if ((!inheritedModules && name == "cstd") || !importedNames.insert(name).second)
      continue;
    try {
      auto paths = findLsCModule(name);
      if (inheritedModules && std::any_of(inheritedModules->begin(), inheritedModules->end(),
          [&](const auto &loaded) {
            std::error_code error;
            return std::filesystem::equivalent(utf8Path(loaded.first), utf8Path(paths.first), error) &&
                   std::filesystem::equivalent(utf8Path(loaded.second), utf8Path(paths.second), error);
          }))
        continue;
      localModules.push_back(std::move(paths));
      importLsCModule(script, localModules.back().first, localModules.back().second
#ifndef _WIN32
                      , this, currentRun
#endif
                      );
      if (name == "cstd")
        script.submit("int getc(unsigned long long stream) { return cstd_fgetc(stream); }");
    } catch (const std::exception &error) {
      throw std::runtime_error(filename + ":" + std::to_string(line) + ": " + error.what());
    }
  }

  if (!definesLsCMain(source))
    wrapLsCSnippet(source);
  script.submit(source);
  auto mainArguments = arguments;
  const auto sourcePath = path.u8string();
  mainArguments.front().assign(sourcePath.begin(), sourcePath.end());
  auto result = script.call_main(mainArguments);
  if (const auto *status = std::get_if<int64_t>(&result))
    return static_cast<int>(*status);
  if (std::holds_alternative<std::monostate>(result))
    return 0;
  throw std::runtime_error("Script main must return int or void: " + filename);
}

int Terminal::runLsCScript(const std::vector<std::string> &arguments) {
  return lsCDesktop.runFile(arguments, lsCWorkingDirectory, [this](Interpreter &script) {
    configureLsCInterpreter(script);
    for (const auto &[library, declarations] : importedModules)
      importLsCModule(script, library, declarations
#ifndef _WIN32
                      , &lsCDesktop, [this] { return evaluationRun; }
#endif
                      );
    if (importedModuleNames.contains("cstd"))
      script.submit("int getc(unsigned long long stream) { return cstd_fgetc(stream); }");
  }, &importedModules, [this] { return evaluationRun; });
}

void Terminal::runScript(const std::filesystem::path &path, TerminalScriptReport report,
                         bool changeDirectory, std::vector<std::string> arguments, std::filesystem::path directory) {
  if (changeDirectory) {
    lsCWorkingDirectory = directory.empty() ? path.parent_path() : directory;
    updateLsCPrompt();
  }
  const auto name = (changeDirectory && directory.empty() ? path.filename() : path).u8string();
  std::string filename(name.begin(), name.end());
  std::string label = filename;
  std::replace_if(label.begin(), label.end(),
                  [](unsigned char byte) { return byte < 32 || byte == 127; }, '?');
  applyAnsiData("Running " + label + "\r\n");
  startLsCEvaluation(std::move(filename), LsCEvaluation::Kind::script,
                     std::move(report), std::move(arguments));
}

void Terminal::resetLsCInterpreter() {
  evaluationInterrupted = false;
  consoleInput.clear();
  consoleEof = false;
  importedModuleNames.clear();
  importedModules.clear();
  pendingSource.clear();
  interpreter = std::make_unique<Interpreter>();
  configureLsCInterpreter(*interpreter);
  interpreter->register_variadic_function("run", NativeCallback([this](const auto &args) {
    std::vector<std::string> arguments;
    arguments.reserve(args.size());
    for (const auto &argument : args) {
      if (argument.type()->unqualified().kind != TypeKind::Pointer)
        throw std::runtime_error("run expects a filename followed by string arguments");
      arguments.push_back(argument.string());
    }
    return ExecutionValue{static_cast<int64_t>(runLsCScript(arguments))};
  }));
  interpreter->submit("int run(const char *filename);");
  try {
    importLsCModulePaths(findLsCModule("cstd"));
    importedModuleNames.insert("cstd");
    interpreter->submit("int getc(unsigned long long stream) { return cstd_fgetc(stream); }");
  } catch (const std::exception &error) {
    applyAnsiData(std::string("Could not load standard I/O: ") + error.what() + "\r\n");
  }
}

void Terminal::startLsCEvaluation(std::string source, LsCEvaluation::Kind kind,
                                   TerminalScriptReport report,
                                   std::vector<std::string> arguments) {
  if (!evaluationThread.joinable())
    evaluationThread = std::thread(&Terminal::runLsCEvaluations, this);
  {
    std::lock_guard<std::mutex> lock(inputMutex);
    evaluationInterrupted = false;
    evaluationRun = lsCDesktop.beginTerminalRun([this] { cancelForegroundEvaluation(); });
    evaluationRunning = true;
    pendingEvaluation = LsCEvaluation{std::move(source), kind, std::move(report),
                                      std::move(arguments)};
  }
  inputCondition.notify_one();
}

void Terminal::runLsCEvaluations() {
  for (;;) {
    std::unique_lock<std::mutex> lock(inputMutex);
    inputCondition.wait(lock, [this] {
      return pendingEvaluation.has_value() || !active;
    });
    if (!active)
      break;
    auto evaluation = std::move(*pendingEvaluation);
    const auto run = evaluationRun;
    pendingEvaluation.reset();
    lock.unlock();

    std::string result;
    try {
      if (evaluation.kind == LsCEvaluation::Kind::script) {
        std::vector<std::string> arguments;
        arguments.reserve(evaluation.arguments.size() + 1);
        arguments.push_back(evaluation.source);
        arguments.insert(arguments.end(), evaluation.arguments.begin(), evaluation.arguments.end());
        const int status = runLsCScript(arguments);
        if (evaluation.report)
          result = "exited with code: " + std::to_string(status);
        if (status != 0)
          appendLsCOutput("Process exited with status " + std::to_string(status) + '\n');
      } else if (evaluation.kind == LsCEvaluation::Kind::shell) {
        const int status = runLsCShell(evaluation.source);
        if (status != 0)
          appendLsCOutput(std::to_string(status) + '\n');
      } else if (auto value = interpreter->submit(evaluation.source))
        appendLsCOutput(*value + '\n');
    } catch (const std::exception &error) {
      if (!evaluationInterrupted) {
        const auto diagnostic = lsCReplDiagnostic(error);
        appendLsCOutput("Error: " + diagnostic + '\n');
        if (evaluation.report)
          result = "failed: " + diagnostic;
      }
    }
    if (evaluation.report)
      evaluation.report(result.empty() ? "was canceled." : std::move(result));
    run->finished = true;
    evaluationRunning = false;
  }
#ifdef _WIN32
  closeLsCModuleWindows(importedModules);
#endif
  evaluationThreadFinished = true;
}

int Terminal::readLsCInput() {
  std::unique_lock<std::mutex> lock(inputMutex);
  if (consoleInput.empty() && !consoleEof && !evaluationInterrupted) {
    waitingForInput = true;
    inputCondition.wait(lock, [this] {
      return !consoleInput.empty() || consoleEof || evaluationInterrupted;
    });
    waitingForInput = false;
  }
  if (evaluationInterrupted)
    return -2;
  if (consoleInput.empty())
    return EOF;
  int byte = consoleInput.front();
  consoleInput.pop_front();
  return byte;
}

void Terminal::submitLsCInput() {
  auto line = std::exchange(inputText, {});
  cursorPosition = 0;
  resetCursorBlink();
  drainLsCOutput();
  applyAnsiData(line + "\r\n");
  {
    std::lock_guard<std::mutex> lock(inputMutex);
    consoleInput.insert(consoleInput.end(), line.begin(), line.end());
    consoleInput.push_back('\n');
    waitingForInput = false;
  }
  inputCondition.notify_one();
}

void Terminal::appendLsCOutput(std::string_view output) {
  std::lock_guard<std::mutex> lock(inputMutex);
  consoleOutput.append(output);
}

void Terminal::drainLsCOutput() {
  std::string output;
  std::string editorOutput;
  bool directoryChanged = false;
  std::shared_ptr<ShellTerminal> editorSession;
  {
    std::lock_guard<std::mutex> lock(inputMutex);
    output.swap(consoleOutput);
    editorOutput.swap(shellOutput);
    editorSession = shellTerminal;
    directoryChanged = lsCDirectoryChanged;
  }
  if (shellScreenTerminal && shellScreenTerminal != editorSession) {
    shellScreenTerminal.reset();
    ansiPending.clear();
    cursorVisible = true;
    decawm = true;
    leaveAltScreen();
  }
  if (directoryChanged)
    updateLsCPrompt();
  if (!output.empty())
    applyAnsiData(output);
  else if (directoryChanged)
    scroll();
  if (editorSession) {
    if (!shellScreenTerminal) {
      ansiPending.clear();
      enterAltScreen();
      shellScreenTerminal = std::move(editorSession);
    }
    if (!editorOutput.empty())
      applyAnsiData(editorOutput);
  }
}

void Terminal::interruptLsCEvaluation() {
  {
    std::lock_guard<std::mutex> lock(inputMutex);
    evaluationInterrupted = true;
    if (evaluationRun && !evaluationRun->finished)
      evaluationRun->cancel();
    consoleInput.clear();
    waitingForInput = false;
  }
  inputCondition.notify_one();
}

void Terminal::cancelForegroundEvaluation() {
  if (evaluationInterrupted)
    return;
  interruptLsCEvaluation();
  drainLsCOutput();
  inputText.clear();
  cursorPosition = 0;
  applyAnsiData("^C\r\n");
}

void Terminal::submitLsCLine(const std::string &line) {
  if (!interpreter)
    return;

  std::string_view command(line);
  const auto first = command.find_first_not_of(" \t\r\n");
  if (first == std::string_view::npos)
    command = {};
  else
    command = command.substr(first, command.find_last_not_of(" \t\r\n") - first + 1);

  if (command == ":quit" || command == ":exit" || command == "exit()" ||
      command == "quit()") {
    interpreter.reset();
    return;
  }
  if (command == ":help") {
    applyAnsiData(":quit / exit()  close the REPL\r\n"
                  ":reset          start a fresh session\r\n"
                  ":cancel         discard incomplete input\r\n"
#ifdef _WIN32
                  "sh --color CMD  run a command with Windows console colors\r\n"
                  "sh --wsl CMD    run a Bash command in the default WSL distribution\r\n"
                  "sh --powershell CMD or sh --ps CMD  run a PowerShell command with colors\r\n"
                  "shell            open an interactive PowerShell session\r\n"
#else
                  "sh --color CMD  run Bash with terminal colors\r\n"
                  "sh --bash CMD   run a Bash command\r\n"
                  "sh --wsl CMD    run a local Bash command for WSL compatibility\r\n"
                  "sh --interactive CMD  run an interactive terminal program\r\n"
                  "sh --powershell CMD or sh --ps CMD  run pwsh when installed\r\n"
                  "shell            open an interactive bash or zsh session\r\n"
#endif
                  "mxcmd            open MXCMD in this tab (exit to return)\r\n"
                  "clear / cls     clear the terminal display\r\n"
                  "using name;     import a module by name\r\n"
                  ":import \"library\" \"declarations\"\r\n"
#ifdef _WIN32
                  "sh command      run a Windows shell command\r\n"
                  "sh vim file     open Vim, or use sh edit for Windows Edit\r\n"
#else
                  "sh command      run Bash in the tab's working directory\r\n"
                  "sh vim file     open Vim, or use sh edit for your editor\r\n"
#endif
                  "run(\"script.c\", \"arg\");    run an ls-c script with optional string arguments\r\n"
                  "setshader(\"shader.frag\");   set the Terminal background shader\r\n"
                  "setbackground(\"image.png\"); set the Terminal wallpaper\r\n"
                  "mx_dimension_create, mx_window_create, mx_label_create, mx_button_create\r\n"
                  "Press Enter on a blank line to submit multiline input.\r\n");
    return;
  }

  if (pendingSource.empty() && (command == "shell" || command == "mxcmd")) {
    startLsCEvaluation(std::string(command), LsCEvaluation::Kind::shell);
    return;
  }
  if (pendingSource.empty() && (command.starts_with("sh ") || command.starts_with("sh\t"))) {
    const auto shellStart = command.find_first_not_of(" \t", 2);
    if (shellStart != std::string_view::npos)
      startLsCEvaluation(line.substr(first + shellStart), LsCEvaluation::Kind::shell);
    return;
  }

  std::ostringstream output;
  try {
    static const std::regex usingStatement(
        R"(^using[ \t]+([A-Za-z_][A-Za-z_0-9]*)[ \t]*;$)");
    std::match_results<std::string_view::const_iterator> moduleName;
    if (command == ":reset" || command == ":cancel") {
      if (command == ":reset") {
        resetLsCInterpreter();
        output << "Session reset.\n";
      }
      pendingSource.clear();
      updateLsCPrompt();
    } else if (command == ":import" || command.starts_with(":import ") ||
               command.starts_with(":import\t")) {
      std::istringstream arguments{std::string(command.substr(7))};
      std::string module, declarations, extra;
      if (!(arguments >> std::quoted(module, '"', '\0') >>
            std::quoted(declarations, '"', '\0')) || (arguments >> extra))
        throw std::runtime_error("Usage: :import \"library\" \"declarations\"");
      importLsCModulePaths({std::move(module), std::move(declarations)});
    } else if (pendingSource.empty() && command.starts_with("using") &&
               std::regex_match(command.begin(), command.end(), moduleName,
                                usingStatement)) {
      const std::string name = moduleName[1].str();
      if (!importedModuleNames.contains(name)) {
        importLsCModulePaths(findLsCModule(name));
        importedModuleNames.insert(name);
      }
    } else {
      const bool continuing = !pendingSource.empty();
      if (command.empty() && !continuing)
        return;
      pendingSource += line + '\n';
      if (hasOpenLsCDelimiter(pendingSource) || (continuing && !command.empty())) {
        prompt = "... ";
        return;
      }
      updateLsCPrompt();
      startLsCEvaluation(std::exchange(pendingSource, {}));
    }
  } catch (const std::exception &error) {
    output << "Error: " << lsCReplDiagnostic(error) << '\n';
  }
  auto text = output.str();
  if (!text.empty())
    applyAnsiData(text);
}
#elif !defined(FOR_WASM)
int Terminal::bashReaderThread(void *ptr) {
  Terminal *terminal = static_cast<Terminal *>(ptr);
  char buffer[1024];
  std::string output;
  std::string pwdOutput;
  while (terminal->active) {
    ssize_t count = 0;
#ifdef __linux__
    while (terminal->active && (count = read(terminal->master_fd, buffer,
                                             sizeof(buffer) - 1)) > 0) {
#elif defined(__APPLE__)
    while ((count = read(terminal->master_fd, buffer, sizeof(buffer) - 1)) >
           0) {
#endif
      buffer[count] = '\0';
      std::lock_guard<std::mutex> lock(terminal->outputMutex);
      terminal->new_data += buffer;
      terminal->newData = true;
    }
    if (count == -1 && errno != EAGAIN) {
      break;
    }
  }
  if (!terminal->isEmbedded()) {
    SDL_Event quit_event;
    quit_event.type = SDL_QUIT;
    SDL_PushEvent(&quit_event);
  }
  return 0;
}

#endif

void Terminal::launchEditor(const std::string &filename) {
  editor = std::make_unique<TextEditor>(font, text_color);
  if (!filename.empty()) {
    editor->open(filename);
  }
}

// -----------------------------------------------------------------------
// Background shader effects
// -----------------------------------------------------------------------
namespace {

// All shaders are GLES2 / GLSL ES 1.00.
// Vertex shader inputs: varying vec2 vUV (0..1, top-left origin)
// Common uniforms: uTime (float), uResolution (vec2), uTex (sampler2D)

const char *kFS_Plasma =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "uniform vec2 uResolution;\n"
    "void main() {\n"
    "    vec2 uv = vUV * 2.0 - 1.0;\n"
    "    uv.x *= uResolution.x / uResolution.y;\n"
    "    float v = sin(uv.x * 4.0 + uTime * 0.7);\n"
    "    v += sin(uv.y * 4.0 + uTime * 0.5);\n"
    "    v += sin((uv.x + uv.y) * 3.0 + uTime * 0.8);\n"
    "    v += sin(length(uv) * 6.0 - uTime);\n"
    "    v *= 0.25;\n"
    "    float pi = 3.14159;\n"
    "    vec3 col;\n"
    "    col.r = 0.5 + 0.5 * sin(v * pi + uTime * 0.3);\n"
    "    col.g = 0.5 + 0.5 * sin(v * pi + uTime * 0.3 + 2.094);\n"
    "    col.b = 0.5 + 0.5 * sin(v * pi + uTime * 0.3 + 4.189);\n"
    "    gl_FragColor = vec4(col * 0.9, 1.0);\n"
    "}\n";

const char *kFS_Vortex = "#ifdef GL_ES\n"
                         "precision mediump float;\n"
                         "#endif\n"
                         "varying vec2 vUV;\n"
                         "uniform float uTime;\n"
                         "uniform sampler2D uTex;\n"
                         "void main() {\n"
                         "    vec2 uv = vUV - 0.5;\n"
                         "    float dist = length(uv);\n"
                         "    float angle = atan(uv.y, uv.x);\n"
                         "    float twist = uTime * 0.5 + dist * 5.0;\n"
                         "    vec2 warped = vec2(cos(angle + twist), sin(angle "
                         "+ twist)) * dist + 0.5;\n"
                         "    warped = clamp(warped, 0.0, 1.0);\n"
                         "    gl_FragColor = texture2D(uTex, warped);\n"
                         "}\n";

const char *kFS_ChromaticRipple =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "uniform sampler2D uTex;\n"
    "void main() {\n"
    "    vec2 uv = vUV;\n"
    "    float dist = length(uv - 0.5);\n"
    "    float ripple = sin(dist * 20.0 - uTime * 2.5) * 0.012;\n"
    "    vec2 dir = normalize(uv - 0.5 + vec2(0.001));\n"
    "    vec2 uvR = clamp(uv + dir * ripple * 1.6, 0.0, 1.0);\n"
    "    vec2 uvG = clamp(uv + dir * ripple, 0.0, 1.0);\n"
    "    vec2 uvB = clamp(uv - dir * ripple * 0.6, 0.0, 1.0);\n"
    "    float r = texture2D(uTex, uvR).r;\n"
    "    float g = texture2D(uTex, uvG).g;\n"
    "    float b = texture2D(uTex, uvB).b;\n"
    "    gl_FragColor = vec4(r, g, b, 1.0);\n"
    "}\n";

const char *kFS_NeonGrid =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "uniform vec2 uResolution;\n"
    "void main() {\n"
    "    vec2 uv = vUV * vec2(uResolution.x / uResolution.y, 1.0) * 20.0;\n"
    "    vec2 gv = fract(uv) - 0.5;\n"
    "    float grid = min(abs(gv.x), abs(gv.y));\n"
    "    float pulse = 0.5 + 0.5 * sin(uTime * 1.5);\n"
    "    float line = smoothstep(0.05, 0.02, grid) * (0.3 + 0.7 * pulse);\n"
    "    vec3 col;\n"
    "    col.r = 0.1 + 0.9 * (0.5 + 0.5 * sin(uv.x * 0.4 + uTime * 0.3));\n"
    "    col.g = 0.1 + 0.9 * (0.5 + 0.5 * sin(uv.y * 0.4 + uTime * 0.4 + "
    "1.0));\n"
    "    col.b = 0.6 + 0.4 * (0.5 + 0.5 * sin(uTime * 0.5 + 2.0));\n"
    "    gl_FragColor = vec4(col * line, 1.0);\n"
    "}\n";

// Starfield slot: ported from acidcam-gpu/shaders/g_ufo_3d_v2.glsl.
// 3D rotation + ping-pong scaling distortion of the wallpaper texture,
// with per-pixel angle modulation for a more chaotic warp.
const char *kFS_Starfield =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "uniform vec2 uResolution;\n"
    "uniform sampler2D uTex;\n"
    "mat3 rotX(float a){float s=sin(a),c=cos(a);return mat3(1.0,0.0,0.0, "
    "0.0,c,-s, 0.0,s,c);}\n"
    "mat3 rotY(float a){float s=sin(a),c=cos(a);return mat3(c,0.0,s, "
    "0.0,1.0,0.0, -s,0.0,c);}\n"
    "mat3 rotZ(float a){float s=sin(a),c=cos(a);return mat3(c,-s,0.0, s,c,0.0, "
    "0.0,0.0,1.0);}\n"
    "void main(void) {\n"
    "    float aspect = uResolution.x / max(uResolution.y, 1.0);\n"
    "    vec2 ar = vec2(aspect, 1.0);\n"
    "    vec2 m = vec2(0.5);\n"
    "    vec2 p2 = (vUV - m) * ar;\n"
    "    float ax = 0.25 * sin(uTime * 0.7 + vUV.x * 10.0);\n"
    "    float ay = 0.25 * cos(uTime * 0.6 - vUV.y * 10.0);\n"
    "    float az = uTime * 0.5;\n"
    "    vec3 p3 = vec3(p2, 1.0);\n"
    "    mat3 R = rotZ(az) * rotY(ay) * rotX(ax);\n"
    "    vec3 r = R * p3;\n"
    "    float k = 0.6;\n"
    "    float zf = 1.0 / (1.0 + r.z * k);\n"
    "    vec2 q = r.xy * zf;\n"
    "    float dist = length(p2);\n"
    "    float scale_factor = 0.2 * sin(dist * 15.0 - uTime * 2.0 + vUV.x * "
    "5.0 + vUV.y * 5.0);\n"
    "    q *= (1.0 + scale_factor);\n"
    "    vec2 uv = q / ar + m;\n"
    "    uv = clamp(uv, 0.0, 1.0);\n"
    "    gl_FragColor = texture2D(uTex, uv);\n"
    "}\n";

const char *kFS_LiquidWave =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "uniform sampler2D uTex;\n"
    "void main() {\n"
    "    vec2 uv = vUV;\n"
    "    float dx = sin(uv.y * 8.0 + uTime * 1.2) * 0.014\n"
    "             + sin(uv.y * 15.0 - uTime * 0.7) * 0.007;\n"
    "    float dy = sin(uv.x * 6.0 + uTime * 0.9) * 0.012\n"
    "             + cos(uv.x * 12.0 + uTime * 1.3) * 0.005;\n"
    "    vec2 warped = clamp(uv + vec2(dx, dy), 0.0, 1.0);\n"
    "    vec4 c = texture2D(uTex, warped);\n"
    "    c.r *= 0.85 + 0.15 * sin(uTime * 0.4);\n"
    "    c.b *= 0.85 + 0.15 * sin(uTime * 0.3 + 1.0);\n"
    "    gl_FragColor = c;\n"
    "}\n";

const char *kFS_Fractal =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "uniform vec2 uResolution;\n"
    "void main() {\n"
    "    vec2 uv = (vUV - 0.5) * 3.0;\n"
    "    uv.x *= uResolution.x / uResolution.y;\n"
    "    vec2 c = vec2(0.355 + sin(uTime * 0.1) * 0.1,\n"
    "                  0.355 + cos(uTime * 0.13) * 0.1);\n"
    "    vec2 z = uv;\n"
    "    float iter = 0.0;\n"
    "    for (int i = 0; i < 64; i++) {\n"
    "        z = vec2(z.x*z.x - z.y*z.y, 2.0*z.x*z.y) + c;\n"
    "        if (dot(z, z) > 4.0) { iter = float(i); break; }\n"
    "    }\n"
    "    float t = iter / 64.0;\n"
    "    vec3 col = vec3(0.0);\n"
    "    if (t > 0.0) {\n"
    "        col.r = 0.5 + 0.5 * sin(t * 10.0 + uTime * 0.3);\n"
    "        col.g = 0.5 + 0.5 * sin(t * 10.0 + uTime * 0.3 + 2.094);\n"
    "        col.b = 0.5 + 0.5 * sin(t * 10.0 + uTime * 0.3 + 4.189);\n"
    "    }\n"
    "    gl_FragColor = vec4(col, 1.0);\n"
    "}\n";

const char *kFS_AcidSpiral =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "uniform vec2 uResolution;\n"
    "uniform sampler2D uTex;\n"
    "void main() {\n"
    "    vec2 uv = vUV - 0.5;\n"
    "    uv.x *= uResolution.x / uResolution.y;\n"
    "    float angle = atan(uv.y, uv.x);\n"
    "    float dist = length(uv);\n"
    "    float segments = 6.0;\n"
    "    float pi = 3.14159;\n"
    "    float segAngle = pi * 2.0 / segments;\n"
    "    angle = mod(angle + pi, segAngle * 2.0);\n"
    "    angle = abs(angle - segAngle);\n"
    "    vec2 folded = vec2(cos(angle), sin(angle)) * dist;\n"
    "    float spiral = dist * 3.0 - uTime * 0.6;\n"
    "    folded += vec2(sin(spiral) * 0.08, cos(spiral) * 0.08);\n"
    "    vec2 tUV = clamp(folded + 0.5, 0.0, 1.0);\n"
    "    gl_FragColor = texture2D(uTex, tUV);\n"
    "}\n";

// Aurora Borealis: layered sine-wave bands in green/blue/purple
const char *kFS_Aurora =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "float band(vec2 uv, float offset, float t) {\n"
    "    float w = sin(uv.x * 3.1 + t + offset) * 0.06\n"
    "           + sin(uv.x * 5.7 - t * 1.3 + offset) * 0.04\n"
    "           + sin(uv.x * 8.3 + t * 0.7 + offset) * 0.025;\n"
    "    float cy = 0.32 + offset * 0.11 + w;\n"
    "    float d = uv.y - cy;\n"
    "    return exp(-d * d * 90.0) * (0.5 + 0.5 * sin(uv.x * 4.0 + t * 1.5 + "
    "offset));\n"
    "}\n"
    "void main() {\n"
    "    float t = uTime * 0.22;\n"
    "    vec3 col = vec3(0.0, 0.01, 0.04);\n"
    "    col += vec3(0.05, 0.80, 0.30) * band(vUV, 0.0, t);\n"
    "    col += vec3(0.10, 0.50, 0.80) * band(vUV, 1.0, t);\n"
    "    col += vec3(0.50, 0.10, 0.80) * band(vUV, 2.0, t);\n"
    "    col += vec3(0.05, 0.70, 0.40) * band(vUV, 3.0, t);\n"
    "    col += vec3(0.15, 0.20, 0.90) * band(vUV, 4.0, t);\n"
    "    float star = fract(sin(dot(floor(vUV * 160.0), vec2(127.1, 311.7))) * "
    "43758.5);\n"
    "    col += step(0.975, star) * 0.4;\n"
    "    gl_FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);\n"
    "}\n";

// Tunnel: fly through a rainbow-tiled infinite corridor
const char *kFS_Tunnel =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "uniform vec2 uResolution;\n"
    "void main() {\n"
    "    vec2 uv = vUV - 0.5;\n"
    "    uv.x *= uResolution.x / uResolution.y;\n"
    "    float dist = length(uv);\n"
    "    float angle = atan(uv.y, uv.x);\n"
    "    float pi2 = 6.28318;\n"
    "    float depth = 0.25 / max(dist, 0.001) + uTime * 0.6;\n"
    "    float a = (angle / pi2) + 0.5;\n"
    "    float tiles = floor(mod(depth * 4.0, 2.0)) + floor(mod(a * 8.0, "
    "2.0));\n"
    "    float check = mod(tiles, 2.0);\n"
    "    float fog = smoothstep(0.0, 0.25, dist);\n"
    "    float hue = a + uTime * 0.12;\n"
    "    vec3 c1 = vec3(0.5 + 0.5 * sin(hue * pi2),\n"
    "                   0.5 + 0.5 * sin(hue * pi2 + 2.094),\n"
    "                   0.5 + 0.5 * sin(hue * pi2 + 4.189));\n"
    "    vec3 c2 = c1 * 0.08;\n"
    "    gl_FragColor = vec4(mix(c2, c1, check) * fog, 1.0);\n"
    "}\n";

// Crystal: animated Voronoi diagram with jewel colours
const char *kFS_Crystal =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "uniform vec2 uResolution;\n"
    "vec2 hv2(vec2 p) {\n"
    "    p = vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)));\n"
    "    return fract(sin(p) * 43758.5453);\n"
    "}\n"
    "void main() {\n"
    "    vec2 uv = vUV * vec2(uResolution.x / uResolution.y, 1.0) * 6.0;\n"
    "    vec2 p = floor(uv);\n"
    "    vec2 f = fract(uv);\n"
    "    float md = 9.0, md2 = 9.0;\n"
    "    vec2 cid = vec2(0.0);\n"
    "    for (int j = -1; j <= 1; j++) {\n"
    "        for (int i = -1; i <= 1; i++) {\n"
    "            vec2 b = vec2(float(i), float(j));\n"
    "            vec2 anim = sin(hv2(p + b) * 6.28 + uTime * 0.5) * 0.3;\n"
    "            vec2 r = b - f + 0.5 + anim;\n"
    "            float d = dot(r, r);\n"
    "            if (d < md) { md2 = md; md = d; cid = b; }\n"
    "            else if (d < md2) { md2 = d; }\n"
    "        }\n"
    "    }\n"
    "    float edge = sqrt(md2) - sqrt(md);\n"
    "    float hue = fract(dot(p + cid, vec2(0.317, 0.177)) + uTime * 0.07);\n"
    "    vec3 col = vec3(0.5 + 0.5 * sin(hue * 6.28),\n"
    "                    0.5 + 0.5 * sin(hue * 6.28 + 2.094),\n"
    "                    0.5 + 0.5 * sin(hue * 6.28 + 4.189));\n"
    "    col = col * smoothstep(0.0, 0.08, edge) + 0.9 * smoothstep(0.08, 0.0, "
    "edge);\n"
    "    gl_FragColor = vec4(col, 1.0);\n"
    "}\n";

// Fire slot: ported from acidcam-gpu/shaders/g_ufo_3d.glsl.
// Smooth 3D rotation + radial pulse warp of the wallpaper texture.
const char *kFS_Fire =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "uniform vec2 uResolution;\n"
    "uniform sampler2D uTex;\n"
    "mat3 rotX(float a){float s=sin(a),c=cos(a);return mat3(1.0,0.0,0.0, "
    "0.0,c,-s, 0.0,s,c);}\n"
    "mat3 rotY(float a){float s=sin(a),c=cos(a);return mat3(c,0.0,s, "
    "0.0,1.0,0.0, -s,0.0,c);}\n"
    "mat3 rotZ(float a){float s=sin(a),c=cos(a);return mat3(c,-s,0.0, s,c,0.0, "
    "0.0,0.0,1.0);}\n"
    "void main(void) {\n"
    "    float aspect = uResolution.x / max(uResolution.y, 1.0);\n"
    "    vec2 ar = vec2(aspect, 1.0);\n"
    "    vec2 m = vec2(0.5);\n"
    "    vec2 p2 = (vUV - m) * ar;\n"
    "    float ax = 0.25 * sin(uTime * 0.7);\n"
    "    float ay = 0.25 * cos(uTime * 0.6);\n"
    "    float az = uTime * 0.5;\n"
    "    vec3 p3 = vec3(p2, 1.0);\n"
    "    mat3 R = rotZ(az) * rotY(ay) * rotX(ax);\n"
    "    vec3 r = R * p3;\n"
    "    float k = 0.6;\n"
    "    float zf = 1.0 / (1.0 + r.z * k);\n"
    "    vec2 q = r.xy * zf;\n"
    "    float dist = length(p2);\n"
    "    float scale = 1.0 + 0.2 * sin(dist * 15.0 - uTime * 2.0);\n"
    "    q *= scale;\n"
    "    vec2 uv = q / ar + m;\n"
    "    uv = clamp(uv, 0.0, 1.0);\n"
    "    gl_FragColor = texture2D(uTex, uv);\n"
    "}\n";

// Hyperspace: angular streaks at warp speed.  Uses a sector-based
// approach: divide circle into N sectors, animate each one's radial
// position.  No large per-pixel loop required.
const char *kFS_Hyperspace =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 vUV;\n"
    "uniform float uTime;\n"
    "uniform vec2 uResolution;\n"
    "float h11(float n) { return fract(sin(n * 91.345) * 47453.5453); }\n"
    "void main() {\n"
    "    vec2 uv = vUV - 0.5;\n"
    "    uv.x *= uResolution.x / max(uResolution.y, 1.0);\n"
    "    float dist  = length(uv);\n"
    "    float angle = atan(uv.y, uv.x) / 6.28318 + 0.5;\n"
    "    float sectors = 64.0;\n"
    "    float a  = angle * sectors;\n"
    "    float ai = floor(a);\n"
    "    float af = fract(a) - 0.5;\n"
    "    float seedA = h11(ai);\n"
    "    float seedB = h11(ai + 91.0);\n"
    "    float seedC = h11(ai + 17.0);\n"
    "    float speed = 0.25 + seedA * 0.7;\n"
    "    float t = fract(uTime * speed + seedB);\n"
    "    float head = t * 0.95;\n"
    "    float len  = 0.10 + seedC * 0.30;\n"
    "    float radial = smoothstep(head - len, head - len * 0.2, dist)\n"
    "                 * smoothstep(head + 0.01, head, dist);\n"
    "    float width  = 0.06 + 0.20 * (1.0 - t);\n"
    "    float angular = smoothstep(width, 0.0, abs(af));\n"
    "    float fall = smoothstep(0.0, 0.15, t) * smoothstep(1.0, 0.75, t);\n"
    "    float core = radial * angular * fall;\n"
    "    vec3 tint = mix(vec3(0.7, 0.85, 1.0), vec3(1.0, 0.55, 0.95), seedC);\n"
    "    vec3 col = core * tint * 1.6;\n"
    "    col += vec3(0.0, 0.02, 0.10) * smoothstep(0.6, 0.0, dist);\n"
    "    col += vec3(0.6, 0.8, 1.0) * smoothstep(0.04, 0.0, dist) * 0.6;\n"
    "    gl_FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);\n"
    "}\n";

static const char *kEffectFS[] = {
    nullptr,             // None (0)
    kFS_Plasma,          // 1
    kFS_Vortex,          // 2
    kFS_ChromaticRipple, // 3
    kFS_NeonGrid,        // 4
    kFS_Starfield,       // 5
    kFS_LiquidWave,      // 6
    kFS_Fractal,         // 7
    kFS_AcidSpiral,      // 8
    kFS_Aurora,          // 9
    kFS_Tunnel,          // 10
    kFS_Crystal,         // 11
    kFS_Fire,            // 12
    kFS_Hyperspace,      // 13
};

} // anonymous namespace

void Terminal::setEffect(TermEffect e, mxApp &app) {
  customEffect_ = 0;
  activeEffect_ = e;
  const int idx = static_cast<int>(e);
  if (idx <= 0 || idx >= kEffectCount)
    return;
  if (effectProgs_[idx] == 0) {
    // Lazily compile the shader
    effectProgs_[idx] = app.ren->buildEffectShader(kEffectFS[idx]);
  }
  // Reset animation time when switching effects
  shaderTime_ = 0.0f;
  lastEffectMs_ = SDL_GetTicks();
}

void Terminal::setCustomEffect(unsigned int program) {
  customEffect_ = program;
  shaderTime_ = 0.0f;
  lastEffectMs_ = SDL_GetTicks();
}

unsigned int Terminal::effectProgram() const {
  if (customEffect_)
    return customEffect_;
  const int index = static_cast<int>(activeEffect_);
  return index > 0 && index < kEffectCount ? effectProgs_[index] : 0;
}

void Terminal::drawBackgroundOnly(mxApp &app) {
  // The dimension already drew its wallpaper or Matrix background. Terminal
  // shaders are rendered first, then Matrix Mode is composited over them so
  // both effects remain visible at the same time.
  if (!app.wallpaperShadersEnabled || !effectProgram())
    return;
  drawEffectBackground(app);
  if (!dim || !dim->getMatrix() || !dim->matrix_tex)
    return;

  SDL_SetTextureBlendMode(dim->matrix_tex, SDL_BLENDMODE_ADD);
  SDL_RenderCopy(app.ren, dim->matrix_tex, nullptr, nullptr);
}

void Terminal::drawEffectBackground(mxApp &app) {
  if (!app.wallpaperShadersEnabled)
    return;
  const auto program = effectProgram();
  if (!program)
    return;

  // Advance shader time
  const auto now = SDL_GetTicks();
  if (lastEffectMs_ == 0)
    lastEffectMs_ = now;
  shaderTime_ += static_cast<float>(now - lastEffectMs_) * 0.001f;
  lastEffectMs_ = now;

  // The shader must cover the entire wallpaper, not just the terminal
  // window bounds. A parent container (e.g. TerminalTabs) may have set
  // a clip rect before calling draw(); disable it so the full-screen
  // quad issued by applyEffect() is not scissored to the window rect.
  SDL_RenderSetClipRect(app.ren, nullptr);

  // Use the wallpaper as the input texture (may be null for procedural effects)
  app.ren->applyEffect(wallpaper, program, shaderTime_);
}
} // namespace mx
