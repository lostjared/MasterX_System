#include "ls_c_text_view.hpp"
#include "dimension.hpp"
#include "mx_window.hpp"
#include <algorithm>
#include <fstream>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#ifndef MASTERX_SDL3
#include <SDL_syswm.h>
#endif
#else
#include <cerrno>
#include <fcntl.h>
#include <future>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace mx {
namespace {

constexpr size_t maxTextBytes = 8 * 1024 * 1024;
constexpr int defaultFontSize = 16;
constexpr int minFontSize = 8;
constexpr int maxFontSize = 48;

#ifdef _WIN32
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
#endif

bool validText(std::string_view text) {
  if (text.size() > maxTextBytes || text.find('\0') != std::string_view::npos)
    return false;
#ifdef _WIN32
  return text.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                                            static_cast<int>(text.size()), nullptr, 0) > 0;
#else
  const char *next = text.data();
  size_t remaining = text.size();
  while (remaining) {
    const auto before = remaining;
    if (SDL_StepUTF8(&next, &remaining) == SDL_INVALID_UNICODE_CODEPOINT &&
        before - remaining != 3)
      return false;
  }
  return true;
#endif
}

} // namespace

ScriptTextView::ScriptTextView(mxApp &app, Window &window, TextEditor::Mode mode,
                               std::optional<SDL_Rect> bounds)
    : font(app.loadFont(app.term_font, defaultFontSize), TTF_CloseFont),
      editor(font.get(), SDL_Color{20, 20, 20, 255}, mode), fontSize(defaultFontSize), bounds(bounds) {
  parent = &window;
}

void ScriptTextView::draw(mxApp &app) {
  SDL_Rect area{};
  parent->getRect(area);
  area.x += 1;
  area.y += kTitleBarHeight + 1;
  area.w -= 2;
  area.h -= kTitleBarHeight + 2;
  if (bounds) {
    area.x += bounds->x;
    area.y += bounds->y;
    area.w = std::min(area.w - bounds->x, bounds->w);
    area.h = std::min(area.h - bounds->y, bounds->h);
  }
  if (show && area.w > 0 && area.h > 0) {
    const bool focused = parent->dim->events.currentWindow() == parent &&
                         (SDL_GetWindowFlags(app.win) & SDL_WINDOW_INPUT_FOCUS);
    const auto clip = app.ren->clipRect();
    editor.draw(app, area, focused);
    SDL_RenderSetClipRect(app.ren, clip ? &*clip : nullptr);
  }
}

bool ScriptTextView::event(mxApp &app, SDL_Event &event) {
  return show && editor.event(app, event);
}

bool ScriptTextView::adjustFontSize(mxApp &app, int delta) {
  const int size = fontSize + std::clamp(delta, minFontSize - fontSize,
                                         maxFontSize - fontSize);
  if (size == fontSize)
    return false;

  auto *resizedFont = mx::openFont(getPath(app.term_font).c_str(), size);
  if (!resizedFont)
    return false;

  editor.setFont(resizedFont);
  font.reset(resizedFont);
  fontSize = size;
  return true;
}

std::optional<std::string> readTextFile(const std::filesystem::path &path) {
  std::ifstream stream(path, std::ios::binary | std::ios::ate);
  const auto size = stream.tellg();
  if (size < 0 || size > static_cast<std::streamoff>(maxTextBytes))
    return std::nullopt;
  std::string content(static_cast<size_t>(size), '\0');
  stream.seekg(0);
  if (!stream.read(content.data(), size) || !validText(content))
    return std::nullopt;
  return content;
}

bool ScriptTextView::load(const std::filesystem::path &path) {
  auto loaded = readTextFile(path);
  if (!loaded)
    return false;
  auto &content = *loaded;

  const bool hasBom = content.starts_with("\xef\xbb\xbf");
  if (hasBom)
    content.erase(0, 3);
  const auto firstBreak = content.find_first_of("\r\n");
  const bool useCrLf = firstBreak == std::string::npos
      ? defaultCrLf : content.compare(firstBreak, 2, "\r\n") == 0;
  const auto name = path.filename().u8string();
  editor.setFilename(std::string(name.begin(), name.end()));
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
  if (!replaceTextFile(path, output))
    return false;
  const auto name = path.filename().u8string();
  editor.setFilename(std::string(name.begin(), name.end()));
  editor.markSaved();
  return true;
}

bool replaceTextFile(const std::filesystem::path &path, std::string_view output) {
  if (path.filename().empty() || !validText(output))
    return false;

  // Write beside the destination and replace it only after a successful flush.
#ifdef _WIN32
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
#else
  auto temp = (path.parent_path() / ".masterx-edit-XXXXXX").native();
  const int file = mkostemp(temp.data(), O_CLOEXEC);
  if (file < 0)
    return false;
  size_t offset = 0;
  while (offset < output.size()) {
    const auto count = write(file, output.data() + offset, output.size() - offset);
    if (count < 0 && errno == EINTR)
      continue;
    if (count <= 0)
      break;
    offset += static_cast<size_t>(count);
  }
  struct stat existing{};
  const bool havePermissions = stat(path.c_str(), &existing) != 0 ||
      fchmod(file, existing.st_mode & 0777) == 0;
  const bool complete = offset == output.size() && havePermissions && fsync(file) == 0;
  const bool closed = close(file) == 0;
  if (!complete || !closed || rename(temp.c_str(), path.c_str()) != 0) {
    unlink(temp.c_str());
    return false;
  }
#endif
  return true;
}

#ifdef _WIN32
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
  picker.lpstrFilter = save
      ? L"Text documents (*.txt)\0*.txt\0All files (*.*)\0*.*\0"
      : L"Source, text and PNG files\0*.c;*.glsl;*.frag;*.txt;*.png\0PNG images (*.png)\0*.png\0All files (*.*)\0*.*\0";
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

#else
namespace {
struct FileDialog {
  std::promise<std::string> result;
  std::string location;
};

void SDLCALL finishFileDialog(void *userdata, const char *const *files, int) {
  const std::unique_ptr<FileDialog> dialog(static_cast<FileDialog *>(userdata));
  try {
    if (!files)
      throw std::runtime_error(std::string("Could not open the file dialog: ") + SDL_GetError());
    dialog->result.set_value(*files ? *files : "");
  } catch (...) {
    dialog->result.set_exception(std::current_exception());
  }
}
}

std::future<std::string> pickTextFile(mxApp &app, bool save, const std::filesystem::path &initial) {
  auto dialog = std::make_unique<FileDialog>();
  dialog->location = initial.string();
  if (std::filesystem::is_directory(initial) && !dialog->location.ends_with('/'))
    dialog->location += '/';
  auto result = dialog->result.get_future();
  const char *location = dialog->location.c_str();
  static constexpr SDL_DialogFileFilter filters[] = {{"Text documents", "txt"}, {"All files", "*"}};
  static constexpr SDL_DialogFileFilter openFilters[] = {
      {"Source, text and PNG files", "c;glsl;frag;txt;png"}, {"PNG images", "png"}, {"All files", "*"}};
  if (save)
    SDL_ShowSaveFileDialog(finishFileDialog, dialog.release(), app.win, filters, 2, location);
  else
    SDL_ShowOpenFileDialog(finishFileDialog, dialog.release(), app.win, openFilters, 3, location, false);
  return result;
}
#endif

int showTextDialog(mxApp &app, bool confirm, const std::string &title, const std::string &message) {
#ifdef _WIN32
  const auto wideTitle = std::filesystem::path(std::u8string(title.begin(), title.end())).native();
  const auto wideMessage = std::filesystem::path(std::u8string(message.begin(), message.end())).native();
  const auto flags = confirm ? MB_YESNOCANCEL | MB_ICONQUESTION : MB_OK | MB_ICONINFORMATION;
  const int result = MessageBoxW(hostWindow(app.win), wideMessage.c_str(), wideTitle.c_str(), flags);
  if (result == IDYES || result == IDOK)
    return 1;
  return result == IDNO ? 0 : -1;
#else
  const SDL_MessageBoxButtonData choices[] = {
      {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, confirm ? "Yes" : "OK"},
      {0, 0, "No"}, {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, -1, "Cancel"}};
  const SDL_MessageBoxData dialog{SDL_MESSAGEBOX_INFORMATION, app.win, title.c_str(),
      message.c_str(), confirm ? 3 : 1, choices, nullptr};
  int result = -1;
  if (!SDL_ShowMessageBox(&dialog, &result))
    throw std::runtime_error(std::string("Could not open the message dialog: ") + SDL_GetError());
  return result;
#endif
}

} // namespace mx
