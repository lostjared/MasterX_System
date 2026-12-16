#pragma once

#include "mx_abstract_control.hpp"
#include "mx_editor.hpp"
#include <filesystem>
#include <future>
#include <memory>
#include <optional>
#include <string_view>

namespace mx {

class ScriptTextView final : public Control {
private:
  std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)> font;

public:
  ScriptTextView(mxApp &app, Window &window, TextEditor::Mode mode,
                 std::optional<SDL_Rect> bounds = std::nullopt);
  void setWindowPos(int, int) override {}
  void draw(mxApp &app) override;
  bool event(mxApp &app, SDL_Event &event) override;
  const std::optional<SDL_Rect> &geometry() const { return bounds; }
  void setGeometry(SDL_Rect geometry) { bounds = geometry; }

  bool load(const std::filesystem::path &path);
  bool save(const std::filesystem::path &path);
  bool adjustFontSize(mxApp &app, int delta);
  TextEditor editor;

private:
#ifdef _WIN32
  static constexpr bool defaultCrLf = true;
#else
  static constexpr bool defaultCrLf = false;
#endif
  int fontSize;
  std::optional<SDL_Rect> bounds;
  bool crlf = defaultCrLf;
  bool bom = false;
};

std::optional<std::string> readTextFile(const std::filesystem::path &path);
bool replaceTextFile(const std::filesystem::path &path, std::string_view text);

#ifdef _WIN32
std::string pickTextFile(mxApp &app, bool save, const std::filesystem::path &initial);
#else
std::future<std::string> pickTextFile(mxApp &app, bool save, const std::filesystem::path &initial);
#endif
int showTextDialog(mxApp &app, bool confirm, const std::string &title, const std::string &message);

} // namespace mx
