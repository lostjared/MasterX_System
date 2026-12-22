/**
 * @file ls_c_text_view.hpp
 * @brief Declares ls c text view functionality for the MasterX project.
 */
#pragma once

#include "mx_abstract_control.hpp"
#include "mx_editor.hpp"
#include <filesystem>
#include <future>
#include <memory>
#include <optional>
#include <string_view>

namespace mx {

/** @brief Represents the script text view component. */
class ScriptTextView final : public Control {
private:
  mxApp::FontPtr font;

public:
  /** @brief Constructs the source text viewer. */
  ScriptTextView(mxApp &app, Window &window, TextEditor::Mode mode,
                 std::optional<SDL_Rect> bounds = std::nullopt);
  /** @brief Sets window pos. */
  void setWindowPos(int, int) override {}
  /** @brief Renders this object with the application renderer. */
  void draw(mxApp &app) override;
  /** @brief Handles an SDL event and reports whether it was consumed. */
  bool event(mxApp &app, SDL_Event &event) override;
  /** @brief Returns the position and size of the control. */
  const std::optional<SDL_Rect> &geometry() const { return bounds; }
  /** @brief Sets geometry. */
  void setGeometry(SDL_Rect geometry) { bounds = geometry; }

  /** @brief Reads data or resources into this object. */
  bool load(const std::filesystem::path &path);
  /** @brief Writes the current editor buffer to its filename. */
  bool save(const std::filesystem::path &path);
  /** @brief Changes the font size by a relative amount, subject to supported limits. */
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


#ifdef _WIN32
/** @brief Opens a file picker for choosing a text file. */
std::string pickTextFile(mxApp &app, bool save, const std::filesystem::path &initial);
#else
/** @brief Opens a file picker for choosing a text file. */
std::future<std::string> pickTextFile(mxApp &app, bool save, const std::filesystem::path &initial);
#endif

} // namespace mx
