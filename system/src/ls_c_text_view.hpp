#pragma once

#include "mx_abstract_control.hpp"
#include "mx_editor.hpp"
#include <filesystem>
#include <future>
#include <memory>

namespace mx {

class ScriptTextView final : public Control {
private:
  std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)> font;

public:
  ScriptTextView(mxApp &app, Window &window, TextEditor::Mode mode);
  void setWindowPos(int, int) override {}
  void draw(mxApp &app) override;
  bool event(mxApp &app, SDL_Event &event) override;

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
  bool crlf = defaultCrLf;
  bool bom = false;
};

#ifdef _WIN32
std::string pickTextFile(mxApp &app, bool save, const std::filesystem::path &initial);
#else
std::future<std::string> pickTextFile(mxApp &app, bool save, const std::filesystem::path &initial);
#endif
int showTextDialog(mxApp &app, bool confirm, const std::string &title, const std::string &message);

} // namespace mx
