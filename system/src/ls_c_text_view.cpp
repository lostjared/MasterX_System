#include "ls_c_text_view.hpp"
#include "dimension.hpp"
#include "mx_window.hpp"
#include <fstream>
#include <stdexcept>
#include <windows.h>
#include <commdlg.h>
#ifndef MASTERX_SDL3
#include <SDL_syswm.h>
#endif

namespace mx {
namespace {

constexpr size_t maxTextBytes = 8 * 1024 * 1024;

HWND hostWindow(SDL_Window *window) {
#ifdef MASTERX_SDL3
  return static_cast<HWND>(SDL_GetPointerProperty(
      SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
#else
  SDL_SysWMinfo info{};
  SDL_VERSION(&info.version);
  return SDL_GetWindowWMInfo(window, &info) ? info.info.win.window : nullptr;
#endif
}

bool validText(std::string_view text) {
  return text.size() <= maxTextBytes && text.find('\0') == std::string_view::npos &&
      (text.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                                           static_cast<int>(text.size()), nullptr, 0) > 0);
}

} // namespace

ScriptTextView::ScriptTextView(mxApp &app, Window &window)
    : font(app.loadFont(app.term_font, 16), TTF_CloseFont),
      editor(font.get(), SDL_Color{20, 20, 20, 255}, true) {
  parent = &window;
}

void ScriptTextView::draw(mxApp &app) {
  SDL_Rect area{};
  parent->getRect(area);
  area.x += 1;
  area.y += kTitleBarHeight + 1;
  area.w -= 2;
  area.h -= kTitleBarHeight + 2;
  if (show && area.w > 0 && area.h > 0) {
    const bool focused = parent->dim->events.currentWindow() == parent &&
                         (SDL_GetWindowFlags(app.win) & SDL_WINDOW_INPUT_FOCUS);
    editor.draw(app, area, focused);
  }
}

bool ScriptTextView::event(mxApp &app, SDL_Event &event) {
  return show && editor.event(app, event);
}

bool ScriptTextView::load(const std::filesystem::path &path) {
  std::ifstream stream(path, std::ios::binary | std::ios::ate);
  const auto size = stream.tellg();
  if (size < 0 || size > static_cast<std::streamoff>(maxTextBytes))
    return false;
  std::string content(static_cast<size_t>(size), '\0');
  stream.seekg(0);
  if (!stream.read(content.data(), size) || !validText(content))
    return false;

  const bool hasBom = content.starts_with("\xef\xbb\xbf");
  if (hasBom)
    content.erase(0, 3);
  const auto firstBreak = content.find_first_of("\r\n");
  const bool useCrLf = firstBreak == std::string::npos ||
                       content.compare(firstBreak, 2, "\r\n") == 0;
  editor.setBuffer(content, false);
  bom = hasBom;
  crlf = useCrLf;
  return true;
}

bool ScriptTextView::save(const std::filesystem::path &path) {
  const auto content = editor.buffer();
  if (path.filename().empty() || !validText(content))
    return false;
  std::string output = bom ? "\xef\xbb\xbf" : "";
  for (char byte : content) {
    if (byte == '\n' && crlf)
      output += '\r';
    output += byte;
  }
  if (output.size() > maxTextBytes)
    return false;

  // Write beside the destination and replace it only after a successful flush.
  static unsigned sequence = 0;
  const auto temp = path.parent_path() / (L".masterx-edit-" +
      std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(++sequence) + L".tmp");
  HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    return false;
  DWORD written = 0;
  const bool complete = WriteFile(file, output.data(), static_cast<DWORD>(output.size()),
                                  &written, nullptr) &&
                        written == output.size() && FlushFileBuffers(file);
  const bool closed = CloseHandle(file) != 0;
  if (!complete || !closed || !MoveFileExW(temp.c_str(), path.c_str(),
                                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    DeleteFileW(temp.c_str());
    return false;
  }
  editor.markSaved();
  return true;
}

std::string pickTextFile(mxApp &app, bool save, const std::filesystem::path &initial) {
  std::wstring filename(32768, L'\0');
  const bool directory = initial.filename().empty() || std::filesystem::is_directory(initial);
  const auto folder = directory ? initial : initial.parent_path();
  const auto suggested = save && !directory ? initial.filename().native() : std::wstring{};
  if (suggested.size() >= filename.size())
    throw std::runtime_error("The suggested text filename is too long");
  filename.replace(0, suggested.size(), suggested);

  OPENFILENAMEW picker{};
  picker.lStructSize = sizeof(picker);
  picker.hwndOwner = hostWindow(app.win);
  picker.lpstrFile = filename.data();
  picker.nMaxFile = static_cast<DWORD>(filename.size());
  picker.lpstrFilter = L"Text documents (*.txt)\0*.txt\0All files (*.*)\0*.*\0";
  picker.lpstrDefExt = save ? L"txt" : nullptr;
  picker.lpstrInitialDir = folder.c_str();
  picker.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                 (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
  if (!(save ? GetSaveFileNameW(&picker) : GetOpenFileNameW(&picker))) {
    if (CommDlgExtendedError())
      throw std::runtime_error("Could not open the Windows file dialog");
    return {};
  }
  const auto path = std::filesystem::path(filename.c_str()).u8string();
  return {path.begin(), path.end()};
}

int showTextDialog(mxApp &app, bool confirm, const std::string &title, const std::string &message) {
  const auto wideTitle = std::filesystem::path(std::u8string(title.begin(), title.end())).native();
  const auto wideMessage = std::filesystem::path(std::u8string(message.begin(), message.end())).native();
  const auto flags = confirm ? MB_YESNOCANCEL | MB_ICONQUESTION : MB_OK | MB_ICONINFORMATION;
  const int result = MessageBoxW(hostWindow(app.win), wideMessage.c_str(), wideTitle.c_str(), flags);
  if (result == IDYES || result == IDOK)
    return 1;
  return result == IDNO ? 0 : -1;
}

} // namespace mx
