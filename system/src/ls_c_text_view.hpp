#pragma once

#include "mx_abstract_control.hpp"
#include "mx_editor.hpp"
#include <filesystem>
#include <memory>

namespace mx {

class ScriptTextView final : public Control {
private:
  std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)> font;

public:
  ScriptTextView(mxApp &app, Window &window);
  void setWindowPos(int, int) override {}
  void draw(mxApp &app) override;
  bool event(mxApp &app, SDL_Event &event) override;

  bool load(const std::filesystem::path &path);
  bool save(const std::filesystem::path &path);
  TextEditor editor;

private:
  bool crlf = true;
  bool bom = false;
};

std::string pickTextFile(mxApp &app, bool save, const std::filesystem::path &initial);
int showTextDialog(mxApp &app, bool confirm, const std::string &title, const std::string &message);

} // namespace mx
