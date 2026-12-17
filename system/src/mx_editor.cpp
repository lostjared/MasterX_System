#include "mx_editor.hpp"
#include "tee_stream.hpp"
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <tuple>
#include <unordered_set>

namespace mx {

namespace {
bool continuationByte(char byte) {
  return (static_cast<unsigned char>(byte) & 0xc0) == 0x80;
}

int previousCharacter(std::string_view text, int offset) {
  while (offset > 0 && continuationByte(text[--offset])) {}
  return offset;
}

int nextCharacter(std::string_view text, int offset) {
  while (++offset < static_cast<int>(text.size()) && continuationByte(text[offset])) {}
  return std::min(offset, static_cast<int>(text.size()));
}

int cells(std::string_view text) {
  return static_cast<int>(std::count_if(text.begin(), text.end(), [](char byte) {
    return !continuationByte(byte);
  }));
}

int byteAtCell(std::string_view text, int column) {
  int byte = 0;
  while (column-- > 0 && byte < static_cast<int>(text.size()))
    byte = nextCharacter(text, byte);
  return byte;
}

SDL_Rect scrollThumb(SDL_Rect track, int visible, int limit, int offset, bool vertical) {
  int &start = vertical ? track.y : track.x;
  int &length = vertical ? track.h : track.w;
  if (length <= 0 || limit == 0)
    return {};
  const int thumbLength = std::clamp(
      static_cast<int>(int64_t{length} * visible / (visible + limit)),
      std::min(18, std::max(1, length - 1)), length);
  start += static_cast<int>(int64_t{length - thumbLength} * offset / limit);
  length = thumbLength;
  return track;
}

bool digit(char byte) {
  return byte >= '0' && byte <= '9';
}

bool identifierStart(char byte) {
  return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
         byte == '_' || static_cast<unsigned char>(byte) >= 0x80;
}

bool identifierByte(char byte) {
  return identifierStart(byte) || digit(byte);
}

bool horizontalSpace(char byte) {
  return byte == ' ' || byte == '\t' || byte == '\v' || byte == '\f';
}

bool cKeyword(std::string_view word) {
  static const std::unordered_set<std::string_view> keywords{
      "alignas", "alignof", "auto", "bool", "break", "case", "char", "const",
      "constexpr", "continue", "default", "do", "double", "else", "enum", "extern",
      "false", "float", "for", "goto", "if", "inline", "int", "long", "nullptr",
      "register", "restrict", "return", "short", "signed", "sizeof", "static",
      "static_assert", "struct", "switch", "thread_local", "true", "typedef",
      "typeof", "typeof_unqual", "union", "unsigned", "void", "volatile", "while",
      "_Alignas", "_Alignof", "_Atomic", "_BitInt", "_Bool", "_Complex", "_Decimal32",
      "_Decimal64", "_Decimal128", "_Generic", "_Imaginary", "_Noreturn", "_Static_assert",
      "_Thread_local", "using"};
  return keywords.contains(word);
}
}

TextEditor::TextEditor(TTF_Font *f, SDL_Color c, Mode mode)
    : font(f), color(c), embedded(mode != Mode::terminal), logView(mode == Mode::log) {
  lines.emplace_back("");
}

std::string TextEditor::buffer() const {
  std::string result;
  for (size_t i = 0; i < lines.size(); ++i) {
    if (i)
      result += '\n';
    result += lines[i];
  }
  return result;
}

namespace {
std::vector<std::string> splitLines(std::string_view text) {
  std::vector<std::string> result;
  size_t start = 0;
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '\n' || text[i] == '\r') {
      result.emplace_back(text.substr(start, i - start));
      if (text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n')
        ++i;
      start = i + 1;
    }
  }
  result.emplace_back(text.substr(start));
  return result;
}
}

void TextEditor::setBuffer(std::string_view text, bool dirty) {
  lines = splitLines(text);
  highlightedLines.clear();
  longestLineColumns.reset();
  cursorRow = cursorCol = topRow = leftCol = 0;
  selectionAnchor.reset();
  selecting = false;
  draggedScrollbar.reset();
  searchAction.reset();
  searchQuery.clear();
  statusMsg.clear();
  resetHistory(dirty && !logView);
}

bool TextEditor::appendLog(std::string_view text) {
  if (!logView || text.empty())
    return false;
  auto added = splitLines(text);
  // The last line holds the text after the previous newline. Continue it
  // with the first line of this chunk, including when it is empty.
  lines.back() += added.front();
  lines.insert(lines.end(), std::make_move_iterator(added.begin() + 1),
               std::make_move_iterator(added.end()));
  constexpr size_t maxLines = 500;
  if (lines.size() > maxLines)
    lines.erase(lines.begin(), lines.end() - maxLines);

  selectionAnchor.reset();
  selecting = false;
  draggedScrollbar.reset();
  cursorRow = static_cast<int>(lines.size()) - 1;
  cursorCol = leftCol = 0;
  markEdited(0);
  ensureVisible();
  return true;
}

void TextEditor::setFilename(std::string_view name) {
  filename = name;
  updateSyntaxMode();
}

void TextEditor::setSourceMode(bool enabled) {
  sourceMode = enabled;
  updateSyntaxMode();
}

void TextEditor::updateSyntaxMode() {
  const bool useC = !logView && (sourceMode || filename.ends_with(".c") ||
                    filename.ends_with(".h") || filename.ends_with(".C") || filename.ends_with(".H"));
  if (highlightC != useC) {
    highlightC = useC;
    highlightedLines.clear();
  }
}

void TextEditor::markEdited(size_t row) {
  if (row < highlightedLines.size())
    highlightedLines.resize(row);
  if (embedded) {
    longestLineColumns.reset();
    revealCursorAfterLayout = true;
  } else {
    revision = ++nextRevision;
  }
}

void TextEditor::resetHistory(bool dirty) {
  history.clear();
  historyPosition = historyBytes = 0;
  revision = nextRevision = 0;
  savedRevision.reset();
  if (!dirty)
    markSaved();
}

TextEditor::EditState TextEditor::captureEdit(size_t firstRow, size_t count) const {
  const auto first = lines.begin() + firstRow;
  return {{first, first + count}, {cursorRow, cursorCol}, selectionAnchor, revision};
}

void TextEditor::recordEdit(size_t firstRow, EditState before, size_t afterCount) {
  if (before.lines.size() == afterCount &&
      std::equal(before.lines.begin(), before.lines.end(), lines.begin() + firstRow))
    return;

  revision = ++nextRevision;
  while (history.size() > historyPosition) {
    historyBytes -= history.back().bytes;
    history.pop_back();
  }
  auto after = captureEdit(firstRow, afterCount);
  size_t bytes = sizeof(EditRecord);
  for (const auto *state : {&before, &after}) {
    for (const auto &line : state->lines)
      bytes += sizeof(line) + line.capacity();
  }
  constexpr size_t byteLimit = 32 * 1024 * 1024;
  constexpr size_t entryLimit = 256;
  while (!history.empty() &&
         (historyBytes + bytes > byteLimit || history.size() >= entryLimit)) {
    historyBytes -= history.front().bytes;
    history.pop_front();
  }
  if (bytes <= byteLimit) {
    history.push_back({firstRow, std::move(before), std::move(after), bytes});
    historyBytes += bytes;
  }
  historyPosition = history.size();
}

void TextEditor::stepHistory(bool redo) {
  if (redo ? historyPosition == history.size() : historyPosition == 0)
    return;
  const auto &record = history[redo ? historyPosition : historyPosition - 1];
  const auto &target = redo ? record.after : record.before;
  const auto &current = redo ? record.before : record.after;
  auto first = lines.erase(lines.begin() + record.firstRow,
                           lines.begin() + record.firstRow + current.lines.size());
  lines.insert(first, target.lines.begin(), target.lines.end());
  std::tie(cursorRow, cursorCol) = target.cursor;
  selectionAnchor = target.anchor;
  revision = target.revision;
  markEdited(record.firstRow);
  if (redo)
    ++historyPosition;
  else
    --historyPosition;
}

bool TextEditor::hasSelection() const {
  return selectionAnchor && *selectionAnchor != Position{cursorRow, cursorCol};
}

std::pair<TextEditor::Position, TextEditor::Position> TextEditor::selection() const {
  const Position cursor{cursorRow, cursorCol};
  const auto anchor = selectionAnchor.value_or(cursor);
  return {std::min(anchor, cursor), std::max(anchor, cursor)};
}

std::string TextEditor::selectedText() const {
  const auto [start, end] = selection();
  std::string result;
  for (int row = start.first; row <= end.first; ++row) {
    if (row != start.first)
      result += '\n';
    const auto from = row == start.first ? start.second : 0;
    const auto to = row == end.first ? end.second : static_cast<int>(lines[row].size());
    result.append(lines[row], from, to - from);
  }
  return result;
}

bool TextEditor::deleteSelection() {
  if (!hasSelection()) {
    selectionAnchor.reset();
    return false;
  }
  const auto [start, end] = selection();
  const auto tail = lines[end.first].substr(end.second);
  lines[start.first].resize(start.second);
  lines[start.first] += tail;
  lines.erase(lines.begin() + start.first + 1, lines.begin() + end.first + 1);
  std::tie(cursorRow, cursorCol) = start;
  selectionAnchor.reset();
  markEdited(start.first);
  return true;
}

void TextEditor::edit(TextEditAction action) {
  if (logView && action != TextEditAction::copy && action != TextEditAction::selectAll)
    return;
  switch (action) {
  case TextEditAction::selectAll:
    selectionAnchor = Position{0, 0};
    cursorRow = static_cast<int>(lines.size()) - 1;
    cursorCol = static_cast<int>(lines.back().size());
    break;
  case TextEditAction::toggleComment:
    editLines(selection().first.first, selection().second.first, [&] { toggleComment(); });
    break;
  case TextEditAction::undo:
  case TextEditAction::redo:
    stepHistory(action == TextEditAction::redo);
    break;
  case TextEditAction::copy:
  case TextEditAction::cut:
    if (hasSelection()) {
      SDL_SetClipboardText(selectedText().c_str());
      if (action == TextEditAction::cut)
        editLines(selection().first.first, selection().second.first, [&] { deleteSelection(); });
    }
    break;
  case TextEditAction::paste: {
    const std::unique_ptr<char, decltype(&SDL_free)> pasted(SDL_GetClipboardText(), SDL_free);
    if (pasted && *pasted.get()) {
      editLines(selection().first.first, selection().second.first, [&] {
        deleteSelection();
        insertString(pasted.get());
      });
    }
    break;
  }
  }
  clampCursor();
  ensureVisible();
}

void TextEditor::toggleComment() {
  const auto [first, last] = selection();
  const int lastRow = last.first - (first.first != last.first && last.second == 0 ? 1 : 0);
  const bool uncomment = std::all_of(lines.begin() + first.first, lines.begin() + lastRow + 1,
      [](const std::string &line) {
        const auto start = line.find_first_not_of(" \t");
        return start == std::string::npos || line.compare(start, 2, "//") == 0;
      });
  for (int row = first.first; row <= lastRow; ++row) {
    auto &line = lines[row];
    const auto start = line.find_first_not_of(" \t");
    if (start == std::string::npos)
      continue;
    const int column = static_cast<int>(start);
    const int prefix = 2 + (line.compare(start, 3, "// ") == 0 ? 1 : 0);
    const auto adjust = [column, uncomment, prefix](int &position) {
      if (position >= column)
        position = uncomment ? std::max(column, position - prefix) : position + 3;
    };
    if (uncomment)
      line.erase(start, prefix);
    else
      line.insert(start, "// ");
    if (cursorRow == row)
      adjust(cursorCol);
    if (selectionAnchor && selectionAnchor->first == row)
      adjust(selectionAnchor->second);
    markEdited(row);
  }
}

void TextEditor::search(TextSearchAction action) {
  if (logView)
    return;
  if (action == TextSearchAction::next && !searchQuery.empty()) {
    searchAction.reset();
    findNext();
    return;
  }
  searchAction = action == TextSearchAction::next ? TextSearchAction::find : action;
  enteringReplacement = false;
  promptInput.clear();
  promptCursor = 0;
}

bool TextEditor::findNext() {
  const auto [startRow, startColumn] = selection().second;
  const int count = static_cast<int>(lines.size());
  for (int offset = 0; offset <= count; ++offset) {
    const int row = (startRow + offset) % count;
    const auto column = lines[row].find(searchQuery, offset == 0 ? startColumn : 0);
    if (column == std::string::npos || (offset == count && column >= static_cast<size_t>(startColumn)))
      continue;
    selectionAnchor = Position{row, static_cast<int>(column)};
    cursorRow = row;
    cursorCol = static_cast<int>(column + searchQuery.size());
    ensureVisible();
    setStatus(offset != 0 && row <= startRow ? "Found (wrapped)" : "Found");
    return true;
  }
  setStatus("No matches found");
  return false;
}

void TextEditor::replaceMatches(bool all) {
  if (!all) {
    if (selectedText() != searchQuery && !findNext())
      return;
    const auto [row, column] = selection().first;
    editLines(row, row, [&] {
      if (promptInput != searchQuery) {
        lines[row].replace(column, searchQuery.size(), promptInput);
        markEdited(row);
      }
      cursorRow = row;
      cursorCol = column + static_cast<int>(promptInput.size());
      selectionAnchor.reset();
    });
    ensureVisible();
    setStatus("Replaced 1 match");
    return;
  }

  size_t matches = 0;
  editLines(0, lines.size() - 1, [&] { matches = replaceAllMatches(); });
  setStatus(matches ? "Replaced " + std::to_string(matches) + (matches == 1 ? " match" : " matches")
                    : "No matches found");
}

size_t TextEditor::replaceAllMatches() {
  size_t matches = 0;
  for (size_t row = 0; row < lines.size(); ++row) {
    auto &line = lines[row];
    auto match = line.find(searchQuery);
    if (match == std::string::npos)
      continue;
    std::string updated;
    size_t start = 0;
    do {
      updated.append(line, start, match - start);
      updated += promptInput;
      ++matches;
      start = match + searchQuery.size();
      match = line.find(searchQuery, start);
    } while (match != std::string::npos);
    updated.append(line, start);
    if (updated != line) {
      line = std::move(updated);
      markEdited(row);
    }
  }
  if (matches) {
    selectionAnchor.reset();
    clampCursor();
    ensureVisible();
  }
  return matches;
}

bool TextEditor::searchEvent(SDL_Event &event) {
  const auto insert = [&](std::string_view text) {
    text = text.substr(0, text.find_first_of("\r\n"));
    promptInput.insert(promptCursor, text);
    promptCursor += static_cast<int>(text.size());
  };
  if (event.type == SDL_TEXTINPUT) {
    insert(event.text.text);
    return true;
  }
  if (event.type != SDL_KEYDOWN)
    return false;
  switch (mx::eventKey(event)) {
  case SDLK_ESCAPE:
    searchAction.reset();
    statusMsg.clear();
    break;
  case SDLK_RETURN:
  case SDLK_KP_ENTER:
    if (event.key.repeat)
      break;
    if (*searchAction == TextSearchAction::goToLine) {
      goToLine();
      searchAction.reset();
    } else if (enteringReplacement) {
      replaceMatches(*searchAction == TextSearchAction::replaceAll);
      searchAction.reset();
    } else if (!promptInput.empty()) {
      searchQuery = promptInput;
      if (*searchAction == TextSearchAction::find) {
        findNext();
        searchAction.reset();
      } else {
        enteringReplacement = true;
        promptInput.clear();
        promptCursor = 0;
      }
    }
    break;
  case SDLK_BACKSPACE: {
    const int start = previousCharacter(promptInput, promptCursor);
    promptInput.erase(start, promptCursor - start);
    promptCursor = start;
    break;
  }
  case SDLK_DELETE:
    promptInput.erase(promptCursor, nextCharacter(promptInput, promptCursor) - promptCursor);
    break;
  case SDLK_LEFT: promptCursor = previousCharacter(promptInput, promptCursor); break;
  case SDLK_RIGHT: promptCursor = nextCharacter(promptInput, promptCursor); break;
  case SDLK_HOME: promptCursor = 0; break;
  case SDLK_END: promptCursor = static_cast<int>(promptInput.size()); break;
  case SDLK_v:
    if (mx::eventKeyModifiers(event) & KMOD_CTRL) {
      const std::unique_ptr<char, decltype(&SDL_free)> pasted(SDL_GetClipboardText(), SDL_free);
      if (pasted)
        insert(pasted.get());
    }
    break;
  }
  return true;
}

void TextEditor::goToLine() {
  int line = 0;
  const auto *end = promptInput.data() + promptInput.size();
  const auto parsed = std::from_chars(promptInput.data(), end, line);
  if (parsed.ec != std::errc{} || parsed.ptr != end || line < 1 ||
      static_cast<size_t>(line) > lines.size()) {
    setStatus("Enter a line number from 1 to " + std::to_string(lines.size()));
    return;
  }
  goToSourceLocation(line, 1);
  statusMsg.clear();
}

void TextEditor::goToSourceLocation(size_t line, size_t column) {
  selectionAnchor.reset();
  cursorRow = static_cast<int>(std::clamp(line, size_t{1}, lines.size()) - 1);
  const auto &text = lines[cursorRow];
  auto byte = std::min(std::max<size_t>(column, 1) - 1, text.size());
  while (byte > 0 && byte < text.size() && continuationByte(text[byte]))
    --byte;
  cursorCol = static_cast<int>(byte);
  ensureVisible();
}

bool TextEditor::open(const std::string &fname) {
  setFilename(fname);
  lines.clear();
  highlightedLines.clear();
  longestLineColumns.reset();
  draggedScrollbar.reset();
  cursorRow = cursorCol = 0;
  topRow = leftCol = 0;
  resetHistory(false);
  std::ifstream in(filename);
  if (!in) {
    // New file.
    lines.emplace_back("");
    setStatus("New file");
    return true;
  }
  std::string line;
  while (std::getline(in, line)) {
    // Strip a possible trailing CR for CRLF files.
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    lines.push_back(std::move(line));
  }
  if (lines.empty())
    lines.emplace_back("");
  setStatus("Read " + std::to_string(lines.size()) + " lines");
  return true;
}

bool TextEditor::save() { return saveAs(filename); }

bool TextEditor::saveAs(const std::string &name) {
  if (name.empty()) {
    setStatus("Cancelled");
    return false;
  }
  std::ofstream out(name, std::ios::binary | std::ios::trunc);
  if (!out) {
    setStatus("Error writing " + name);
    return false;
  }
  for (size_t i = 0; i < lines.size(); ++i) {
    out << lines[i];
    if (i + 1 < lines.size())
      out << '\n';
  }
  out.close();
  setFilename(name);
  markSaved();
  setStatus("Wrote " + std::to_string(lines.size()) + " lines");
  return true;
}

void TextEditor::setStatus(const std::string &msg) {
  statusMsg = msg;
  statusUntil = SDL_GetTicks() + 3000;
}

void TextEditor::clampCursor() {
  if (lines.empty())
    lines.emplace_back("");
  if (cursorRow < 0)
    cursorRow = 0;
  if (cursorRow >= static_cast<int>(lines.size()))
    cursorRow = static_cast<int>(lines.size()) - 1;
  int lineLen = static_cast<int>(lines[cursorRow].size());
  if (cursorCol < 0)
    cursorCol = 0;
  if (cursorCol > lineLen)
    cursorCol = lineLen;
  if (embedded && cursorCol < lineLen && continuationByte(lines[cursorRow][cursorCol]))
    cursorCol = previousCharacter(lines[cursorRow], cursorCol);
}

void TextEditor::ensureVisible() {
  if (cursorRow < topRow)
    topRow = cursorRow;
  if (viewRows > 0 && cursorRow >= topRow + viewRows)
    topRow = cursorRow - viewRows + 1;
  const int displayColumn = embedded ? cells(std::string_view(lines[cursorRow]).substr(0, cursorCol))
                                     : cursorCol;
  if (displayColumn < leftCol)
    leftCol = displayColumn;
  if (viewCols > 0 && displayColumn >= leftCol + viewCols)
    leftCol = displayColumn - viewCols + 1;
  if (topRow < 0)
    topRow = 0;
  if (leftCol < 0)
    leftCol = 0;
}

void TextEditor::insertChar(char c) {
  clampCursor();
  lines[cursorRow].insert(lines[cursorRow].begin() + cursorCol, c);
  cursorCol++;
  markEdited(cursorRow);
}

void TextEditor::insertString(const std::string &s) {
  for (char c : s) {
    if (c == '\n')
      newline();
    else if (c == '\r')
      continue;
    else if (c == '\t')
      insertString("    ");
    else if (c == '}' && embedded && highlightC &&
             lines[cursorRow].substr(0, cursorCol).find_first_not_of(" \t") == std::string::npos) {
      // Align a closing brace with the indentation of its matching opener.
      int depth = 0;
      std::optional<Position> opener;
      for (int row = cursorRow; row >= 0 && !opener; --row) {
        const auto &line = lines[row];
        int from = row == cursorRow ? cursorCol - 1 : static_cast<int>(line.size()) - 1;
        for (int col = from; col >= 0; --col) {
          bool ignored = false;
          for (const auto &span : syntaxForRow(row).spans)
            if (span.begin <= static_cast<size_t>(col) && static_cast<size_t>(col) < span.end) {
              ignored = true;
              break;
            }
          if (ignored) continue;
          if (line[col] == '}') ++depth;
          else if (line[col] == '{' && depth-- == 0) {
            opener = Position{row, col};
            break;
          }
        }
      }
      if (opener) {
        const auto &line = lines[opener->first];
        const auto indent = line.substr(0, line.find_first_not_of(" \t"));
        lines[cursorRow].replace(0, cursorCol, indent);
        cursorCol = static_cast<int>(indent.size());
        markEdited(cursorRow);
      }
      insertChar(c);
    } else if (static_cast<unsigned char>(c) >= 32)
      insertChar(c);
  }
}

std::optional<TextEditor::Position> TextEditor::matchingBrace(Position brace) {
  if (brace.first < 0 || brace.first >= static_cast<int>(lines.size()) ||
      brace.second < 0 || brace.second >= static_cast<int>(lines[brace.first].size()))
    return std::nullopt;
  const char symbol = lines[brace.first][brace.second];
  if (symbol != '{' && symbol != '}') return std::nullopt;
  const auto ignored = [this](int row, int col) {
    for (const auto &span : syntaxForRow(row).spans)
      if (span.begin <= static_cast<size_t>(col) && static_cast<size_t>(col) < span.end)
        return true;
    return false;
  };
  if (ignored(brace.first, brace.second)) return std::nullopt;
  int depth = 0;
  const int direction = symbol == '{' ? 1 : -1;
  for (int row = brace.first; row >= 0 && row < static_cast<int>(lines.size()); row += direction) {
    const auto &line = lines[row];
    for (int col = row == brace.first ? brace.second : direction > 0 ? 0 : static_cast<int>(line.size()) - 1;
         col >= 0 && col < static_cast<int>(line.size()); col += direction) {
      if (ignored(row, col)) continue;
      if (line[col] == symbol) ++depth;
      else if (line[col] == (symbol == '{' ? '}' : '{') && --depth == 0)
        return Position{row, col};
    }
  }
  return std::nullopt;
}

void TextEditor::backspace() {
  clampCursor();
  if (cursorCol > 0) {
    const int previous = embedded ? previousCharacter(lines[cursorRow], cursorCol) : cursorCol - 1;
    lines[cursorRow].erase(previous, cursorCol - previous);
    cursorCol = previous;
    markEdited(cursorRow);
  } else if (cursorRow > 0) {
    int prevLen = static_cast<int>(lines[cursorRow - 1].size());
    lines[cursorRow - 1] += lines[cursorRow];
    lines.erase(lines.begin() + cursorRow);
    cursorRow--;
    cursorCol = prevLen;
    markEdited(cursorRow);
  }
}

void TextEditor::deleteChar() {
  clampCursor();
  if (cursorCol < static_cast<int>(lines[cursorRow].size())) {
    const int next = embedded ? nextCharacter(lines[cursorRow], cursorCol) : cursorCol + 1;
    lines[cursorRow].erase(cursorCol, next - cursorCol);
    markEdited(cursorRow);
  } else if (cursorRow + 1 < static_cast<int>(lines.size())) {
    lines[cursorRow] += lines[cursorRow + 1];
    lines.erase(lines.begin() + cursorRow + 1);
    markEdited(cursorRow);
  }
}

void TextEditor::newline(bool autoIndent) {
  clampCursor();
  auto &line = lines[cursorRow];
  std::string tail = line.substr(cursorCol);
  std::string indent;
  if (autoIndent) {
    const auto before = std::string_view(line).substr(0, cursorCol);
    indent = before.substr(0, before.find_first_not_of(" \t"));
    const auto last = before.find_last_not_of(" \t");
    const auto next = tail.find_first_not_of(" \t");
    if (last != std::string_view::npos && before[last] == '{' &&
        (next == std::string::npos || tail[next] != '}')) {
      const auto &spans = syntaxForRow(cursorRow).spans;
      if (std::none_of(spans.begin(), spans.end(), [last](const auto &span) {
            return span.begin <= last && last < span.end;
          }))
        indent += "    ";
    }
  }
  line.erase(cursorCol);
  tail.insert(0, indent);
  lines.insert(lines.begin() + cursorRow + 1, tail);
  markEdited(cursorRow);
  cursorRow++;
  cursorCol = static_cast<int>(indent.size());
}

void TextEditor::moveLeft() {
  if (cursorCol > 0) {
    cursorCol = embedded ? previousCharacter(lines[cursorRow], cursorCol) : cursorCol - 1;
  } else if (cursorRow > 0) {
    cursorRow--;
    cursorCol = static_cast<int>(lines[cursorRow].size());
  }
}
void TextEditor::moveRight() {
  clampCursor();
  if (cursorCol < static_cast<int>(lines[cursorRow].size())) {
    cursorCol = embedded ? nextCharacter(lines[cursorRow], cursorCol) : cursorCol + 1;
  } else if (cursorRow + 1 < static_cast<int>(lines.size())) {
    cursorRow++;
    cursorCol = 0;
  }
}
void TextEditor::moveUp() {
  if (cursorRow > 0)
    cursorRow--;
}
void TextEditor::moveDown() {
  if (cursorRow + 1 < static_cast<int>(lines.size()))
    cursorRow++;
}
void TextEditor::pageUp() {
  int step = std::max(1, viewRows - 1);
  cursorRow = std::max(0, cursorRow - step);
  topRow = std::max(0, topRow - step);
}
void TextEditor::pageDown() {
  int step = std::max(1, viewRows - 1);
  cursorRow = std::min(static_cast<int>(lines.size()) - 1, cursorRow + step);
  topRow =
      std::min(std::max(0, static_cast<int>(lines.size()) - 1), topRow + step);
}

void TextEditor::fillRect(mxApp &app, const SDL_Rect &r, Uint8 r8, Uint8 g8,
                          Uint8 b8, Uint8 a8) {
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
  SDL_SetRenderDrawColor(app.ren, r8, g8, b8, a8);
  SDL_RenderFillRect(app.ren, &r);
}

void TextEditor::renderLine(mxApp &app, const std::string &text, int x, int y) {
  renderText(app, text, x, y, textColor());
}

SDL_Color TextEditor::textColor() const {
  return darkEmbedded && embedded ? SDL_Color{224, 229, 238, 255} : color;
}

int TextEditor::renderText(mxApp &app, const std::string &text, int x, int y,
                           SDL_Color ink) {
  if (text.empty())
    return 0;
  SDL_Surface *surf = mx::blendedText(font, text.c_str(), ink);
  if (!surf)
    return 0;
  const int width = surf->w;
  SDL_Texture *tex = SDL_CreateTextureFromSurface(app.ren, surf);
  if (tex) {
    SDL_Rect dst = {x, y, surf->w, surf->h};
    SDL_RenderCopy(app.ren, tex, nullptr, &dst);
    SDL_DestroyTexture(tex);
  }
  SDL_FreeSurface(surf);
  return width;
}

TextEditor::HighlightedLine TextEditor::highlightLine(std::string_view text,
                                                       SyntaxState state) {
  HighlightedLine result{{}, SyntaxState::Code};
  bool atLineStart = state == SyntaxState::Code || state == SyntaxState::BlockComment;
  size_t pos = text.starts_with("\xef\xbb\xbf") ? 3 : 0;
  while (pos < text.size()) {
    const size_t begin = pos;
    const char byte = text[pos];
    const auto tail = text.substr(pos);

    if (state == SyntaxState::BlockComment || tail.starts_with("/*")) {
      const auto end = text.find("*/", pos + (state == SyntaxState::BlockComment ? 0 : 2));
      state = end == std::string_view::npos ? SyntaxState::BlockComment : SyntaxState::Code;
      pos = end == std::string_view::npos ? text.size() : end + 2;
      result.spans.push_back({begin, pos, SyntaxKind::Comment});
      continue;
    }
    if (state == SyntaxState::LineComment || tail.starts_with("//")) {
      state = SyntaxState::LineComment;
      pos = text.size();
      result.spans.push_back({begin, pos, SyntaxKind::Comment});
      break;
    }
    if (state == SyntaxState::Code && horizontalSpace(byte)) {
      ++pos;
      continue;
    }

    if (state != SyntaxState::Code || byte == '"' || byte == '\'') {
      if (state == SyntaxState::Code) {
        state = byte == '"' ? SyntaxState::String : SyntaxState::Character;
        ++pos;
      }
      const char quote = state == SyntaxState::String ? '"' : '\'';
      while (pos < text.size()) {
        const char current = text[pos++];
        if (current == quote) {
          state = SyntaxState::Code;
          break;
        }
        if (current == '\\' && pos < text.size())
          ++pos;
      }
      result.spans.push_back({begin, pos, SyntaxKind::Literal});
    } else if (byte == '#' && atLineStart) {
      ++pos;
      while (pos < text.size() && horizontalSpace(text[pos]))
        ++pos;
      if (pos < text.size() && identifierStart(text[pos])) {
        while (pos < text.size() && identifierByte(text[pos]))
          ++pos;
      }
      result.spans.push_back({begin, pos, SyntaxKind::Directive});
    } else if (digit(byte) || (byte == '.' && pos + 1 < text.size() && digit(text[pos + 1]))) {
      ++pos;
      // Scan a preprocessing number so incomplete literals also get color.
      while (pos < text.size()) {
        const char next = text[pos];
        const char previous = text[pos - 1];
        const bool exponentSign = (next == '+' || next == '-') &&
            (previous == 'e' || previous == 'E' || previous == 'p' || previous == 'P');
        const bool separator = next == '\'' && pos + 1 < text.size() &&
            identifierByte(text[pos + 1]);
        if (!identifierByte(next) && next != '.' && !exponentSign && !separator)
          break;
        ++pos;
      }
      result.spans.push_back({begin, pos, SyntaxKind::Number});
    } else if (identifierStart(byte)) {
      do {
        ++pos;
      } while (pos < text.size() && identifierByte(text[pos]));
      if (cKeyword(text.substr(begin, pos - begin)))
        result.spans.push_back({begin, pos, SyntaxKind::Keyword});
    } else {
      ++pos;
    }
    atLineStart = false;
  }
  if (state == SyntaxState::BlockComment || text.ends_with('\\'))
    result.nextState = state;
  return result;
}

const TextEditor::HighlightedLine &TextEditor::syntaxForRow(size_t row) {
  while (highlightedLines.size() <= row) {
    const auto state = highlightedLines.empty() ? SyntaxState::Code
                                                : highlightedLines.back().nextState;
    highlightedLines.push_back(highlightLine(lines[highlightedLines.size()], state));
  }
  return highlightedLines[row];
}

void TextEditor::renderSourceLine(mxApp &app, size_t row, size_t first, size_t last,
                                  int x, int y) {
  const auto &source = lines[row];
  if (!highlightC) {
    renderLine(app, source.substr(first, last - first), x, y);
    return;
  }

  static constexpr SDL_Color lightInk[] = {
      {104, 0, 172, 255}, {155, 54, 0, 255}, {174, 0, 52, 255},
      {0, 100, 48, 255}, {0, 72, 192, 255}};
  static constexpr SDL_Color darkInk[] = {
      {200, 157, 250, 255}, {255, 195, 127, 255}, {251, 156, 163, 255},
      {143, 204, 151, 255}, {133, 188, 255, 255}};
  const auto &ink = embedded && !darkEmbedded ? lightInk : darkInk;
  const auto foreground = textColor();
  int nextX = x;
  size_t offset = first;
  for (const auto &span : syntaxForRow(row).spans) {
    if (span.end <= first)
      continue;
    if (span.begin >= last)
      break;
    const auto begin = std::max(span.begin, first);
    const auto end = std::min(span.end, last);
    nextX += renderText(app, source.substr(offset, begin - offset), nextX, y, foreground);
    nextX += renderText(app, source.substr(begin, end - begin), nextX, y,
                        ink[static_cast<size_t>(span.kind)]);
    offset = end;
  }
  renderText(app, source.substr(offset, last - offset), nextX, y, foreground);
}

void TextEditor::setFont(TTF_Font *newFont) {
  font = newFont;
  revealCursorAfterLayout = true;
}

void TextEditor::setChrome(bool lineNumbers, bool statusBar) {
  showLineNumbers = lineNumbers;
  showStatusBar = statusBar;
  revealCursorAfterLayout = true;
}

void TextEditor::layoutScrollbars() {
  if (!longestLineColumns) {
    int longest = 0;
    for (const auto &line : lines)
      longest = std::max(longest, cells(line));
    longestLineColumns = longest;
  }
  const int columns = *longestLineColumns;
  const int rows = static_cast<int>(lines.size());
  constexpr int thickness = 12;
  const int barWidth = std::min(thickness, editArea.w - 1);
  const int barHeight = std::min(thickness, editArea.h - 1);
  const auto visibleRows = [this](int height) { return std::max(1, height / lineH); };
  const auto visibleCols = [this](int width) { return std::max(1, width / charW); };

  // A bar can consume the last visible row or column and require the other one.
  bool vertical = barWidth > 0 && rows > visibleRows(editArea.h);
  const bool horizontal = barHeight > 0 &&
      columns > visibleCols(editArea.w - (vertical ? barWidth : 0));
  vertical = vertical || (horizontal && barWidth > 0 && rows > visibleRows(editArea.h - barHeight));
  const int gutterWidth = vertical ? barWidth : 0;
  editArea.w -= gutterWidth;
  const int gutterHeight = horizontal ? barHeight : 0;
  editArea.h -= gutterHeight;
  viewRows = visibleRows(editArea.h);
  viewCols = visibleCols(editArea.w);

  if (revealCursorAfterLayout) {
    ensureVisible();
    revealCursorAfterLayout = false;
  }
  verticalScrollbar.limit = std::max(0, rows - viewRows);
  horizontalScrollbar.limit = std::max(0, columns - viewCols);
  topRow = std::clamp(topRow, 0, verticalScrollbar.limit);
  leftCol = std::clamp(leftCol, 0, horizontalScrollbar.limit);
  verticalScrollbar.track = {editArea.x + editArea.w, editArea.y, gutterWidth, editArea.h};
  horizontalScrollbar.track = {editArea.x, editArea.y + editArea.h, editArea.w, gutterHeight};
  verticalScrollbar.thumb = vertical ? scrollThumb(verticalScrollbar.track, viewRows,
      verticalScrollbar.limit, topRow, true) : SDL_Rect{};
  horizontalScrollbar.thumb = horizontal ? scrollThumb(horizontalScrollbar.track, viewCols,
      horizontalScrollbar.limit, leftCol, false) : SDL_Rect{};

  if ((draggedScrollbar == ScrollAxis::vertical && !vertical) ||
      (draggedScrollbar == ScrollAxis::horizontal && !horizontal))
    draggedScrollbar.reset();
}

void TextEditor::draw(mxApp &app, const SDL_Rect &area, bool focused) {
  if (embedded) {
    viewArea = area;
    struct Palette {
      SDL_Color background, gutter, status, selection, track, thumb, muted;
    };
    static constexpr Palette light{
        {255, 255, 255, 255}, {242, 242, 242, 255}, {235, 235, 235, 255},
        {164, 203, 248, 255}, {232, 232, 232, 255}, {140, 140, 140, 255},
        {105, 105, 105, 255}};
    static constexpr Palette dark{
        {25, 29, 38, 255}, {33, 39, 50, 255}, {36, 42, 54, 255},
        {51, 76, 110, 255}, {36, 42, 54, 255}, {93, 106, 127, 255},
        {159, 171, 190, 255}};
    const auto &palette = darkEmbedded ? dark : light;
    const auto foreground = textColor();
    const auto paint = [&](const SDL_Rect &rect, SDL_Color shade) {
      fillRect(app, rect, shade.r, shade.g, shade.b, shade.a);
    };
    paint(area, palette.background);
    lineH = std::max(1, mx::fontHeight(font));
    mx::textSize(font, "M", &charW, nullptr);
    charW = std::max(1, charW);
    constexpr int margin = 5;
    const bool drawStatus = !logView && (showStatusBar || hasTextPrompt());
    const int statusHeight = drawStatus ? lineH + margin : 0;
    const SDL_Rect status{area.x, area.y + area.h - statusHeight, area.w, statusHeight};
    editArea = {area.x + margin, area.y + margin, std::max(1, area.w - 2 * margin),
                std::max(1, status.y - area.y - margin * (drawStatus ? 1 : 2))};
    const int numberWidth = static_cast<int>(std::to_string(lines.size()).size()) * charW;
    const int gutterWidth = numberWidth + 2 * margin;
    lineNumberArea = {editArea.x, editArea.y,
                      !logView && showLineNumbers && editArea.w >= gutterWidth + charW ? gutterWidth : 0, 0};
    editArea.x += lineNumberArea.w;
    editArea.w -= lineNumberArea.w;
    clampCursor();
    layoutScrollbars();
    const auto [start, end] = selection();

    if (lineNumberArea.w > 0) {
      lineNumberArea.h = editArea.h;
      SDL_RenderSetClipRect(app.ren, &lineNumberArea);
      paint(lineNumberArea, palette.gutter);
      const int right = lineNumberArea.x + lineNumberArea.w - margin;
      for (int index = 0; index < viewRows && topRow + index < static_cast<int>(lines.size()); ++index) {
        const auto number = std::to_string(topRow + index + 1);
        int width = 0;
        mx::textSize(font, number.c_str(), &width, nullptr);
        renderText(app, number, right - width, editArea.y + index * lineH,
                   palette.muted);
      }
    }

    SDL_RenderSetClipRect(app.ren, &editArea);
    std::optional<Position> brace;
    std::optional<Position> mate;
    if (highlightC && focused && !hasTextPrompt()) {
      const auto &line = lines[cursorRow];
      int column = cursorCol;
      if (column >= static_cast<int>(line.size()) ||
          (line[column] != '{' && line[column] != '}')) --column;
      if (column >= 0 && column < static_cast<int>(line.size()) &&
          (line[column] == '{' || line[column] == '}')) {
        brace = Position{cursorRow, column};
        mate = matchingBrace(*brace);
      }
    }
    for (int index = 0; index < viewRows && topRow + index < static_cast<int>(lines.size()); ++index) {
      const int row = topRow + index;
      const auto &source = lines[row];
      const int y = editArea.y + index * lineH;
      for (const auto &position : {brace, mate}) {
        if (position && position->first == row) {
          const int cell = cells(std::string_view(source).substr(0, position->second));
          if (cell >= leftCol && cell < leftCol + viewCols)
            paint({editArea.x + (cell - leftCol) * charW, y, charW, lineH},
                  SDL_Color{248, 248, 248, 255});
        }
      }
      if (hasSelection() && row >= start.first && row <= end.first) {
        const int first = row == start.first ? cells(std::string_view(source).substr(0, start.second)) : 0;
        const int last = row == end.first ? cells(std::string_view(source).substr(0, end.second))
                                          : cells(source) + 1;
        const SDL_Rect highlight{editArea.x + (first - leftCol) * charW, y,
                                 (last - first) * charW, lineH};
        paint(highlight, palette.selection);
      }
      const int first = byteAtCell(source, leftCol);
      const int last = byteAtCell(source, leftCol + viewCols + 1);
      renderSourceLine(app, row, first, last, editArea.x, y);
      for (const auto &position : {brace, mate}) {
        if (position && position->first == row) {
          const int cell = cells(std::string_view(source).substr(0, position->second));
          if (cell >= leftCol && cell < leftCol + viewCols) {
            renderText(app, source.substr(position->second, 1),
                       editArea.x + (cell - leftCol) * charW, y,
                       SDL_Color{20, 55, 155, 255});
          }
        }
      }
    }
    const int column = cells(std::string_view(lines[cursorRow]).substr(0, cursorCol));
    if (!logView && focused && !hasTextPrompt() && cursorRow >= topRow && cursorRow < topRow + viewRows &&
        column >= leftCol && column <= leftCol + viewCols &&
        (SDL_GetTicks() / 500) % 2 == 0) {
      const int x = editArea.x + std::min((column - leftCol) * charW, editArea.w - 1);
      const int y = editArea.y + (cursorRow - topRow) * lineH;
      SDL_SetRenderDrawColor(app.ren, foreground.r, foreground.g, foreground.b, 255);
      SDL_RenderDrawLine(app.ren, x, y, x, y + lineH - 1);
    }
    SDL_RenderSetClipRect(app.ren, &area);
    for (const auto *bar : {&verticalScrollbar, &horizontalScrollbar}) {
      if (bar->track.w > 0 && bar->track.h > 0) {
        paint(bar->track, palette.track);
        paint(bar->thumb, palette.thumb);
      }
    }
    if (!drawStatus) {
      drawContextMenu(app);
      return;
    }
    paint(status, palette.status);
    if (hasTextPrompt()) {
      std::string label = "Find: ";
      if (*searchAction == TextSearchAction::goToLine) {
        label = "Go to line (1-" + std::to_string(lines.size()) + "): ";
      } else if (*searchAction != TextSearchAction::find) {
        label = *searchAction == TextSearchAction::replaceAll ? "Replace all" : "Replace";
        label += enteringReplacement ? " with: " : " text: ";
      }
      const auto input = label + promptInput;
      const int caret = cells(label) + cells(std::string_view(promptInput).substr(0, promptCursor));
      const int visible = std::max(1, (status.w - 2 * margin) / charW);
      const int first = std::max(0, caret - visible + 1);
      SDL_RenderSetClipRect(app.ren, &status);
      renderLine(app, input.substr(byteAtCell(input, first)), status.x + margin, status.y + 2);
      const std::string hint = "Enter to continue   Esc to cancel";
      const int hintColumn = visible - cells(hint);
      if (first == 0 && cells(input) + 2 < hintColumn)
        renderText(app, hint, status.x + margin + hintColumn * charW, status.y + 2,
                   darkEmbedded ? palette.muted : SDL_Color{95, 95, 95, 255});
      if (focused && (SDL_GetTicks() / 500) % 2 == 0) {
        const int x = status.x + margin + (caret - first) * charW;
        SDL_SetRenderDrawColor(app.ren, foreground.r, foreground.g, foreground.b, 255);
        SDL_RenderDrawLine(app.ren, x, status.y + 2, x, status.y + lineH + 1);
      }
      SDL_RenderSetClipRect(app.ren, &area);
    } else if (!statusMsg.empty() && SDL_GetTicks() < statusUntil) {
      renderLine(app, statusMsg, status.x + margin, status.y + 2);
    } else {
      renderLine(app, "Ln " + std::to_string(cursorRow + 1) + "   Col " +
                      std::to_string(column + 1) + (isModified() ? "   Modified" : "") +
                      (highlightC ? "   C syntax" : ""),
                 status.x + margin, status.y + 2);
    }
    drawContextMenu(app);
    return;
  }

  // Background.
  fillRect(app, area, 0, 0, 0, 220);

  lineH = mx::fontHeight(font);
  if (lineH <= 0)
    lineH = 16;
  mx::textSize(font, "M", &charW, nullptr);
  if (charW <= 0)
    charW = 8;

  const int margin = 4;
  const int titleH = lineH + 4;
  const int statusH = lineH + 4;
  const int helpH = lineH + 4;

  // Title bar.
  SDL_Rect title = {area.x, area.y, area.w, titleH};
  fillRect(app, title, 40, 40, 80, 255);
  std::string tname = filename.empty() ? std::string("[New Buffer]") : filename;
  std::string titleText =
      " MX Editor   File: " + tname + (isModified() ? "  [Modified]" : "") +
      (highlightC ? "  [C syntax]" : "");
  // Keep the classic edit.exe keyboard menu visible in the terminal editor.
  constexpr std::string_view menuLabels = "File   Edit   Search   Help";
  renderLine(app, menuLabels.data(), area.x + margin, area.y + 2);
  const int titleX = area.x + margin + cells(menuLabels) * charW + charW * 2;
  renderLine(app, titleText, titleX, area.y + 2);

  // Help bar at bottom: nano-style hints.
  SDL_Rect help = {area.x, area.y + area.h - helpH, area.w, helpH};
  fillRect(app, help, 40, 40, 40, 255);
  renderLine(app,
             "^X Exit   ^O Save As   ^S Save   ^K Cut Line   "
             "Arrows Move",
             area.x + margin, help.y + 2);

  // Status bar (above help bar).
  SDL_Rect status = {area.x, help.y - statusH, area.w, statusH};
  fillRect(app, status, 20, 20, 20, 255);
  if (SDL_GetTicks() < statusUntil && !statusMsg.empty()) {
    renderLine(app, "[ " + statusMsg + " ]", area.x + margin, status.y + 2);
  } else if (searchAction) {
    const std::string label = *searchAction == TextSearchAction::goToLine ? "Go to line: " : "Find: ";
    renderLine(app, label + promptInput, area.x + margin, status.y + 2);
  } else if (prompt != PromptMode::None) {
    std::string label;
    switch (prompt) {
    case PromptMode::ExitConfirm:
      label = "Save modified buffer? (Y/N) ";
      break;
    case PromptMode::ExitFilename:
    case PromptMode::SaveFilename:
      label = "File name to write: ";
      break;
    default:
      break;
    }
    renderLine(app, label + promptInput, area.x + margin, status.y + 2);
  } else {
    std::ostringstream oss;
    oss << "Line " << (cursorRow + 1) << "/" << lines.size() << "   Col "
        << (cursorCol + 1);
    renderLine(app, oss.str(), area.x + margin, status.y + 2);
  }

  // Editing area.
  SDL_Rect edit = {area.x, area.y + titleH, area.w,
                   area.h - titleH - statusH - helpH};
  // Keep the terminal editor's editing bounds available to the event path so
  // a click can place the caret in the same way as an embedded TextView.
  editArea = {edit.x + margin, edit.y, std::max(1, edit.w - margin * 2), edit.h};
  viewRows = std::max(1, edit.h / lineH);
  viewCols = std::max(1, (edit.w - margin * 2) / charW);

  clampCursor();
  ensureVisible();

  for (int r = 0; r < viewRows; ++r) {
    int rowIndex = topRow + r;
    if (rowIndex >= static_cast<int>(lines.size()))
      break;
    const auto size = lines[rowIndex].size();
    const auto first = std::min(static_cast<size_t>(leftCol), size);
    const auto last = std::min(first + viewCols, size);
    renderSourceLine(app, rowIndex, first, last, edit.x + margin, edit.y + r * lineH);
  }

  // Cursor (only when no prompt is active).
  if (prompt == PromptMode::None) {
    int cx = edit.x + margin + (cursorCol - leftCol) * charW;
    int cy = edit.y + (cursorRow - topRow) * lineH;
    const auto t = SDL_GetTicks();
    if ((t / 500) % 2 == 0) {
      SDL_SetRenderDrawColor(app.ren, color.r, color.g, color.b, 255);
      SDL_RenderDrawLine(app.ren, cx, cy, cx, cy + lineH);
    }
  } else {
    // Prompt cursor at end of input.
    int promptWidth = 0;
    std::string label;
    switch (prompt) {
    case PromptMode::ExitConfirm:
      label = "Save modified buffer? (Y/N) ";
      break;
    case PromptMode::ExitFilename:
    case PromptMode::SaveFilename:
      label = "File name to write: ";
      break;
    default:
      break;
    }
    std::string before = label + promptInput.substr(0, promptCursor);
    mx::textSize(font, before.c_str(), &promptWidth, nullptr);
    int cx = area.x + margin + promptWidth;
    int cy = status.y + 2;
    const auto t = SDL_GetTicks();
    if ((t / 500) % 2 == 0) {
      SDL_SetRenderDrawColor(app.ren, color.r, color.g, color.b, 255);
      SDL_RenderDrawLine(app.ren, cx, cy, cx, cy + lineH);
    }
  }

  if (fileMenuOpen) {
    static constexpr const char *items[][4] = {
        {"Save", "Save As", "Exit", "Cancel"},
        {"Undo", "Redo", "Cut Line", "Cancel"},
        {"Find", "Find Next", "Go to Line", "Cancel"},
        {"Alt+F File", "Alt+E Edit", "Alt+S Search", "Cancel"}};
    static constexpr int offsets[] = {0, 7, 14, 23};
    const SDL_Rect menu{area.x + margin + offsets[menuIndex] * charW,
                        area.y + titleH, charW * 18, lineH * 4 + 6};
    fillRect(app, menu, 35, 35, 45, 255);
    for (int i = 0; i < 4; ++i) {
      if (i == fileMenuItem)
        fillRect(app, {menu.x, menu.y + 2 + i * lineH, menu.w, lineH}, 70, 90, 130, 255);
      renderLine(app, items[menuIndex][i], menu.x + margin, menu.y + 3 + i * lineH);
    }
  }
}

void TextEditor::drawContextMenu(mxApp &app) {
  if (!contextMenuOpen)
    return;
  static constexpr const char *labels[] = {"Cut", "Copy", "Paste", "Select All"};
  fillRect(app, contextMenuArea, 42, 47, 60, 255);
  const SDL_Point pointer = [] {
    int x = 0, y = 0;
    mx::getMousePosition(&x, &y);
    return SDL_Point{x, y};
  }();
  for (int row = 0; row < 4; ++row) {
    const SDL_Rect item{contextMenuArea.x + 2, contextMenuArea.y + 2 + row * lineH,
                        contextMenuArea.w - 4, lineH};
    if (SDL_PointInRect(&pointer, &item))
      fillRect(app, item, 72, 104, 151, 255);
    renderText(app, labels[row], item.x + 6, item.y, SDL_Color{255, 255, 255, 255});
  }
}

bool TextEditor::contextMenuEvent(SDL_Event &event) {
  if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_RIGHT) {
    const SDL_Point point{static_cast<int>(event.button.x), static_cast<int>(event.button.y)};
    if (!SDL_PointInRect(&point, &viewArea))
      return false;
    const int width = std::min(viewArea.w, std::max(120, charW * 14));
    const int height = std::min(viewArea.h, 4 * lineH + 4);
    contextMenuArea = {std::clamp(point.x, viewArea.x, viewArea.x + viewArea.w - width),
                       std::clamp(point.y, viewArea.y, viewArea.y + viewArea.h - height),
                       width, height};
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
    contextMenuOpen = false;
    if (event.button.button == SDL_BUTTON_LEFT) {
      const SDL_Point point{static_cast<int>(event.button.x), static_cast<int>(event.button.y)};
      if (SDL_PointInRect(&point, &contextMenuArea)) {
        const int row = (point.y - contextMenuArea.y - 2) / std::max(1, lineH);
        if (row >= 0 && row < 4) {
          static constexpr TextEditAction actions[] = {
              TextEditAction::cut, TextEditAction::copy,
              TextEditAction::paste, TextEditAction::selectAll};
          edit(actions[row]);
          return true;
        }
      }
    }
  }
  return false;
}

bool TextEditor::scrollbarEvent(SDL_Event &event, SDL_Point point, bool mouseDown, bool mouseUp) {
  if (mouseUp && draggedScrollbar) {
    draggedScrollbar.reset();
    return true;
  }
  if (mouseDown) {
    draggedScrollbar.reset();
    if (SDL_PointInRect(&point, &verticalScrollbar.track))
      draggedScrollbar = ScrollAxis::vertical;
    else if (SDL_PointInRect(&point, &horizontalScrollbar.track))
      draggedScrollbar = ScrollAxis::horizontal;
  } else if (!(event.motion.state & SDL_BUTTON_LMASK)) {
    draggedScrollbar.reset();
  }
  if (!draggedScrollbar)
    return false;

  const bool vertical = *draggedScrollbar == ScrollAxis::vertical;
  const auto &bar = vertical ? verticalScrollbar : horizontalScrollbar;
  int &offset = vertical ? topRow : leftCol;
  const int pointer = vertical ? point.y : point.x;
  const int thumbStart = vertical ? bar.thumb.y : bar.thumb.x;
  if (mouseDown) {
    if (SDL_PointInRect(&point, &bar.thumb)) {
      thumbGrabOffset = pointer - thumbStart;
    } else {
      const int page = vertical ? viewRows : viewCols;
      offset = std::clamp(offset + (pointer < thumbStart ? -page : page), 0, bar.limit);
      draggedScrollbar.reset();
    }
  } else {
    const int trackStart = vertical ? bar.track.y : bar.track.x;
    const int travel = vertical ? bar.track.h - bar.thumb.h : bar.track.w - bar.thumb.w;
    if (travel > 0) {
      const int position = std::clamp(pointer - trackStart - thumbGrabOffset, 0, travel);
      offset = static_cast<int>((int64_t{position} * bar.limit + travel / 2) / travel);
    }
  }
  return true;
}

bool TextEditor::embeddedEvent(SDL_Event &event) {
  if (contextMenuEvent(event))
    return true;
  if (hasTextPrompt() && searchEvent(event))
    return true;
  if (event.type == SDL_MOUSEWHEEL) {
    int x = 0, y = 0;
#ifdef MASTERX_SDL3
    x = static_cast<int>(event.wheel.mouse_x);
    y = static_cast<int>(event.wheel.mouse_y);
#else
    mx::getMousePosition(&x, &y);
#endif
    const SDL_Point point{x, y};
    if (!SDL_PointInRect(&point, &editArea) &&
        !SDL_PointInRect(&point, &lineNumberArea) &&
        !SDL_PointInRect(&point, &verticalScrollbar.track) &&
        !SDL_PointInRect(&point, &horizontalScrollbar.track))
      return false;
    const int direction = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -3 : 3;
    const int vertical = static_cast<int>(event.wheel.y * direction);
    const int horizontal = static_cast<int>(event.wheel.x * direction);
    if (!horizontal && (SDL_GetModState() & KMOD_SHIFT))
      leftCol = std::clamp(leftCol - vertical, 0, horizontalScrollbar.limit);
    else {
      topRow = std::clamp(topRow - vertical, 0, verticalScrollbar.limit);
      leftCol = std::clamp(leftCol + horizontal, 0, horizontalScrollbar.limit);
    }
    return true;
  }
  if (mouseEvent(event))
    return true;
  if (event.type == SDL_TEXTINPUT) {
    if (logView)
      return true;
    editLines(selection().first.first, selection().second.first, [&] {
      deleteSelection();
      insertString(event.text.text);
    });
    ensureVisible();
    return true;
  }
  if (event.type != SDL_KEYDOWN)
    return false;

  const SDL_Keycode key = mx::eventKey(event);
  const auto modifiers = mx::eventKeyModifiers(event);
  const bool ctrl = (modifiers & KMOD_CTRL) != 0;
  if (ctrl) {
    switch (key) {
    case SDLK_a: edit(TextEditAction::selectAll); break;
    case SDLK_c: edit(TextEditAction::copy); break;
    case SDLK_v: edit(TextEditAction::paste); break;
    case SDLK_x: edit(TextEditAction::cut); break;
    case SDLK_z: edit(TextEditAction::undo); break;
    case SDLK_y: edit(TextEditAction::redo); break;
    default: break;
    }
  }
  const bool navigation = key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_UP ||
      key == SDLK_DOWN || key == SDLK_HOME || key == SDLK_END ||
      key == SDLK_PAGEUP || key == SDLK_PAGEDOWN;
  if (navigation) {
    if (modifiers & KMOD_SHIFT) {
      if (!selectionAnchor)
        selectionAnchor = Position{cursorRow, cursorCol};
    } else {
      selectionAnchor.reset();
    }
    switch (key) {
    case SDLK_LEFT: moveLeft(); break;
    case SDLK_RIGHT: moveRight(); break;
    case SDLK_UP: moveUp(); break;
    case SDLK_DOWN: moveDown(); break;
    case SDLK_HOME: if (ctrl) cursorRow = 0; cursorCol = 0; break;
    case SDLK_END:
      if (ctrl) cursorRow = static_cast<int>(lines.size()) - 1;
      cursorCol = static_cast<int>(lines[cursorRow].size());
      break;
    case SDLK_PAGEUP: pageUp(); break;
    case SDLK_PAGEDOWN: pageDown(); break;
    }
  } else if (!ctrl && !logView) {
    if (key == SDLK_BACKSPACE || key == SDLK_DELETE || key == SDLK_RETURN ||
        key == SDLK_KP_ENTER || key == SDLK_TAB) {
      auto [first, last] = selection();
      if (!hasSelection() && key == SDLK_BACKSPACE && cursorCol == 0 && cursorRow > 0)
        --first.first;
      if (!hasSelection() && key == SDLK_DELETE && cursorCol == static_cast<int>(lines[cursorRow].size()) &&
          cursorRow + 1 < static_cast<int>(lines.size()))
        ++last.first;
      editLines(first.first, last.first, [&] {
        const bool removed = deleteSelection();
        if (key == SDLK_BACKSPACE) {
          if (!removed)
            backspace();
        } else if (key == SDLK_DELETE) {
          if (!removed)
            deleteChar();
        } else if (key == SDLK_TAB) {
          insertString("    ");
        } else {
          newline(sourceMode);
        }
      });
    }
  }
  clampCursor();
  ensureVisible();
  return true;
}

bool TextEditor::mouseEvent(SDL_Event &event) {
  const bool mouseDown = event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT;
  const bool mouseUp = event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT;
  if (!mouseDown && !((draggedScrollbar || selecting) &&
                      (event.type == SDL_MOUSEMOTION || mouseUp)))
    return false;
  const bool moving = event.type == SDL_MOUSEMOTION;
  const SDL_Point point{static_cast<int>(moving ? event.motion.x : event.button.x),
                        static_cast<int>(moving ? event.motion.y : event.button.y)};
  if ((mouseDown || draggedScrollbar) && scrollbarEvent(event, point, mouseDown, mouseUp)) {
    selecting = false;
    return true;
  }
  if (mouseDown && !SDL_PointInRect(&point, &editArea))
    return false;
  if (mouseDown)
    searchAction.reset();
  if (mouseDown && (SDL_GetModState() & KMOD_SHIFT) && !selectionAnchor)
    selectionAnchor = Position{cursorRow, cursorCol};
  cursorRow = std::clamp(topRow + (point.y - editArea.y) / std::max(1, lineH),
                         0, static_cast<int>(lines.size()) - 1);
  const int column = std::max(0, leftCol + (point.x - editArea.x + charW / 2) /
                                      std::max(1, charW));
  cursorCol = byteAtCell(lines[cursorRow], column);
  if (mouseDown && !(SDL_GetModState() & KMOD_SHIFT))
    selectionAnchor = Position{cursorRow, cursorCol};
  selecting = !mouseUp;
  return true;
}

bool TextEditor::event(mxApp &app, SDL_Event &e) {
  (void)app;
  if (embedded)
    return embeddedEvent(e);
  if (!active)
    return false;

  if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
    const int x = static_cast<int>(e.button.x);
    const int y = static_cast<int>(e.button.y);
    if (y >= editArea.y - lineH - 4 && y < editArea.y) {
      const int column = (x - editArea.x) / std::max(1, charW);
      const int starts[] = {0, 7, 14, 23};
      const int ends[] = {4, 11, 20, 27};
      for (int i = 0; i < 4; ++i) {
        if (column >= starts[i] && column < ends[i]) {
          menuIndex = i;
          fileMenuItem = 0;
          fileMenuOpen = true;
          return true;
        }
      }
    }
    if (fileMenuOpen) {
      const int starts[] = {0, 7, 14, 23};
      const int menuX = editArea.x + starts[menuIndex] * charW;
      if (x >= menuX && x < menuX + 18 * charW && y >= editArea.y &&
          y < editArea.y + lineH * 4 + 6) {
        fileMenuItem = std::clamp((y - editArea.y - 2) / std::max(1, lineH), 0, 3);
        SDL_Event select{};
        select.type = SDL_KEYDOWN;
        select.key.key = SDLK_RETURN;
        return event(app, select);
      }
      fileMenuOpen = false;
    }
  }

  if (e.type == SDL_KEYDOWN) {
    const auto key = mx::eventKey(e);
    const auto modifiers = mx::eventKeyModifiers(e);
    const bool fileMenuKey =
#ifdef MASTERX_SDL3
        key == SDLK_F;
#else
        key == SDLK_f;
#endif
    if ((modifiers & KMOD_ALT) && (fileMenuKey || key == SDLK_e ||
                                   key == SDLK_s || key == 'h')) {
      const int selected = fileMenuKey ? 0 : key == SDLK_e ? 1 : key == SDLK_s ? 2 : 3;
      fileMenuOpen = !fileMenuOpen || menuIndex != selected;
      menuIndex = selected;
      fileMenuItem = 0;
      return true;
    }
    if (fileMenuOpen) {
      if (key == SDLK_ESCAPE) {
        fileMenuOpen = false;
        return true;
      }
      if (key == SDLK_UP || key == SDLK_DOWN) {
        fileMenuItem = (fileMenuItem + (key == SDLK_DOWN ? 1 : 3)) % 4;
        return true;
      }
      if (key == SDLK_LEFT || key == SDLK_RIGHT) {
        menuIndex = (menuIndex + (key == SDLK_RIGHT ? 1 : 3)) % 4;
        fileMenuItem = 0;
        return true;
      }
      if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        const int item = fileMenuItem;
        fileMenuOpen = false;
        if (menuIndex == 1) {
          if (item == 0) edit(TextEditAction::undo);
          else if (item == 1) edit(TextEditAction::redo);
          else if (item == 2) {
            clampCursor();
            markEdited(cursorRow);
            if (lines.size() == 1) lines[0].clear();
            else lines.erase(lines.begin() + cursorRow);
            clampCursor();
            cursorCol = 0;
          }
        } else if (menuIndex == 2) {
          if (item == 0) search(TextSearchAction::find);
          else if (item == 1) search(TextSearchAction::next);
          else if (item == 2) search(TextSearchAction::goToLine);
        } else if (menuIndex == 0 && item == 0) {
          if (filename.empty()) {
            prompt = PromptMode::SaveFilename;
            promptInput.clear();
            promptCursor = 0;
          } else {
            save();
          }
        } else if (menuIndex == 0 && item == 1) {
          prompt = PromptMode::SaveFilename;
          promptInput = filename;
          promptCursor = static_cast<int>(promptInput.size());
        } else if (menuIndex == 0 && item == 2) {
          if (isModified())
            prompt = PromptMode::ExitConfirm;
          else
            active = false;
        }
        return true;
      }
      return true;
    }
  }

  if (hasTextPrompt() && searchEvent(e))
    return true;

  // ---- Prompt handling: takes precedence over normal editing. ----
  if (prompt != PromptMode::None) {
    if (e.type == SDL_TEXTINPUT) {
      if (prompt == PromptMode::ExitConfirm) {
        char c = e.text.text[0];
        if (c == 'y' || c == 'Y') {
          // Need a filename to save to.
          if (filename.empty()) {
            prompt = PromptMode::ExitFilename;
            promptInput.clear();
            promptCursor = 0;
          } else {
            if (save())
              active = false;
            else
              prompt = PromptMode::None;
          }
        } else if (c == 'n' || c == 'N') {
          active = false;
          prompt = PromptMode::None;
        }
        return true;
      }
      // Filename prompts: collect text input.
      promptInput.insert(promptCursor, e.text.text);
      promptCursor += static_cast<int>(strlen(e.text.text));
      return true;
    }
    if (e.type == SDL_KEYDOWN) {
      SDL_Keycode k = mx::eventKey(e);
      if (k == SDLK_ESCAPE || (k == SDLK_c && (mx::eventKeyModifiers(e) & KMOD_CTRL))) {
        prompt = PromptMode::None;
        promptInput.clear();
        promptCursor = 0;
        setStatus("Cancelled");
        return true;
      }
      if (prompt == PromptMode::ExitConfirm) {
        // Y/N also captured via SDLK_y / SDLK_n if no TEXTINPUT.
        if (k == SDLK_y) {
          if (filename.empty()) {
            prompt = PromptMode::ExitFilename;
            promptInput.clear();
            promptCursor = 0;
          } else if (save())
            active = false;
          return true;
        }
        if (k == SDLK_n) {
          active = false;
          prompt = PromptMode::None;
          return true;
        }
        return true;
      }
      // Filename prompts.
      if (k == SDLK_BACKSPACE) {
        if (promptCursor > 0) {
          promptInput.erase(promptCursor - 1, 1);
          promptCursor--;
        }
        return true;
      }
      if (k == SDLK_LEFT) {
        if (promptCursor > 0)
          promptCursor--;
        return true;
      }
      if (k == SDLK_RIGHT) {
        if (promptCursor < static_cast<int>(promptInput.size()))
          promptCursor++;
        return true;
      }
      if (k == SDLK_HOME) {
        promptCursor = 0;
        return true;
      }
      if (k == SDLK_END) {
        promptCursor = static_cast<int>(promptInput.size());
        return true;
      }
      if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
        bool exitFlag = (prompt == PromptMode::ExitFilename);
        bool ok = saveAs(promptInput);
        prompt = PromptMode::None;
        promptInput.clear();
        promptCursor = 0;
        if (ok && exitFlag)
          active = false;
        return true;
      }
    }
    return true;
  }

  // ---- Normal editing. ----
  const bool mouseInput = e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP ||
                          e.type == SDL_MOUSEMOTION;
  if (mouseEvent(e))
    return true;
  if (mouseInput)
    return false;
  if (e.type == SDL_TEXTINPUT) {
    insertString(e.text.text);
    return true;
  }
  if (e.type == SDL_KEYDOWN) {
    SDL_Keycode k = mx::eventKey(e);
    bool ctrl = (mx::eventKeyModifiers(e) & KMOD_CTRL) != 0;

    if (ctrl) {
      switch (k) {
      case SDLK_x: // Exit
        if (isModified()) {
          prompt = PromptMode::ExitConfirm;
          promptInput.clear();
          promptCursor = 0;
        } else {
          active = false;
        }
        return true;
      case SDLK_s: // Save
        if (filename.empty()) {
          prompt = PromptMode::SaveFilename;
          promptInput.clear();
          promptCursor = 0;
        } else {
          save();
        }
        return true;
      case SDLK_o: // Save as
        prompt = PromptMode::SaveFilename;
        promptInput = filename;
        promptCursor = static_cast<int>(promptInput.size());
        return true;
      case SDLK_k: // Cut current line
        clampCursor();
        markEdited(cursorRow);
        if (lines.size() == 1) {
          lines[0].clear();
          cursorCol = 0;
        } else {
          lines.erase(lines.begin() + cursorRow);
          if (cursorRow >= static_cast<int>(lines.size()))
            cursorRow = static_cast<int>(lines.size()) - 1;
          cursorCol = 0;
        }
        return true;
      case SDLK_a:
        cursorCol = 0;
        return true;
      case SDLK_e:
        cursorCol = static_cast<int>(lines[cursorRow].size());
        return true;
      default:
        break;
      }
    }

    switch (k) {
    case SDLK_LEFT:
      moveLeft();
      return true;
    case SDLK_RIGHT:
      moveRight();
      return true;
    case SDLK_UP:
      moveUp();
      return true;
    case SDLK_DOWN:
      moveDown();
      return true;
    case SDLK_HOME:
      cursorCol = 0;
      return true;
    case SDLK_END:
      cursorCol = static_cast<int>(lines[cursorRow].size());
      return true;
    case SDLK_PAGEUP:
      pageUp();
      return true;
    case SDLK_PAGEDOWN:
      pageDown();
      return true;
    case SDLK_BACKSPACE:
      backspace();
      return true;
    case SDLK_DELETE:
      deleteChar();
      return true;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
      newline();
      return true;
    case SDLK_TAB:
      insertString("    ");
      return true;
    default:
      break;
    }
  }
  return true;
}

} // namespace mx
