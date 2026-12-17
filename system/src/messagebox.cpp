#include "messagebox.hpp"
#include "dimension.hpp"
#include "mx_chrome.hpp"
#include <cmath>

namespace mx {
namespace {
constexpr int padding = 16;
constexpr int buttonGap = 10;
constexpr SDL_Color ink{0, 0, 0, 255};

int buttonWidth(TTF_Font *font, const char *label) {
  int width = 0;
  mx::textSize(font, label, &width, nullptr);
  return std::max(84, width + 24);
}
} // namespace

MX_MessageBox::MX_MessageBox(mxApp &app) : Window(app), app_(app) {
  menu.menu[0].window_menu = false;
  menu.menu[0].is_messagebox = true;
  setCanResize(false);
  removeAtClose(true);
}

void MX_MessageBox::open(mxApp &app, DimensionContainer &workspace,
                         const std::string &title, const std::string &text,
                         EventCallbackMsg callback, bool hasCancel) {
  auto dialog = std::make_unique<MX_MessageBox>(app);
  auto *window = dialog.get();
  window->text_ = text;
  window->callback_ = std::move(callback);
  window->create(&workspace, title, 0, 0, 400, 175);
  window->setSystemBar(workspace.system_bar);

  const auto addButton = [&](const char *label, int result) {
    auto button = std::make_unique<Button>(app);
    auto *control = button.get();
    control->create(window, label, 0, 0, 1, 1);
    control->setCallback([result](mxApp &, Window *parent, SDL_Event &) {
      static_cast<MX_MessageBox *>(parent)->dismiss(result);
      return true;
    });
    window->children.push_back(std::move(button));
    return control;
  };
  window->ok_ = addButton("OK", 1);
  if (hasCancel)
    window->cancel_ = addButton("Cancel", 2);
  window->layout(app.width, app.height);
  window->show(true);
  workspace.objects.push_back(std::move(dialog));
  workspace.events.addWindow(window);
  workspace.events.setFocus(window);
}

void MX_MessageBox::layout(int width, int height) {
  const int availableWidth = std::max(1, width - 2 * padding);
  const int top = menuBarHeight(app_);
  const int availableHeight = std::max(1, height - top - kTaskbarHeight - 2 * padding);
  const int preferredWidth = 400 * app_.fontScalePercent / 100;
  const int frameWidth = std::min(availableWidth, preferredWidth);
  const int wrapWidth = std::max(1, frameWidth - 2 * padding);
  buttonHeight_ = std::max(26, mx::fontHeight(app_.font) + 10);

  if (!text_.empty()) {
#ifdef MASTERX_SDL3
    auto *wrapped = TTF_RenderText_Blended_Wrapped(app_.font, text_.data(), text_.size(), ink, wrapWidth);
#else
    auto *wrapped = TTF_RenderUTF8_Blended_Wrapped(app_.font, text_.c_str(), ink, wrapWidth);
#endif
    const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> surface(wrapped, SDL_FreeSurface);
    textTexture_.reset(surface ? SDL_CreateTextureFromSurface(app_.ren, surface.get()) : nullptr);
  }
  const int textHeight = textTexture_ ? textTexture_->h : 0;
  const int requiredHeight = kTitleBarHeight + 3 * padding + textHeight + buttonHeight_;
  const int frameHeight = std::min(availableHeight, std::max(150, requiredHeight));
  setRect({(width - frameWidth) / 2,
           top + padding + (availableHeight - frameHeight) / 2,
           frameWidth, frameHeight});

  const int gap = cancel_ ? buttonGap : 0;
  const int buttonLimit = std::max(1, (frameWidth - 2 * padding - gap) / (cancel_ ? 2 : 1));
  const int okWidth = std::min(buttonWidth(app_.font, "OK"), buttonLimit);
  const int cancelWidth = cancel_ ? std::min(buttonWidth(app_.font, "Cancel"), buttonLimit) : 0;
  const int left = (frameWidth - okWidth - cancelWidth - gap) / 2;
  const int y = frameHeight - padding - buttonHeight_;
  ok_->setGeometry(left, y, okWidth, buttonHeight_);
  if (cancel_)
    cancel_->setGeometry(left + okWidth + gap, y, cancelWidth, buttonHeight_);
  scroll_ = std::min(scroll_, maxScroll());
}

void MX_MessageBox::screenResize(int width, int height) {
  Window::screenResize(width, height);
  if (ok_)
    layout(width, height);
}

SDL_Rect MX_MessageBox::textArea() {
  SDL_Rect client{};
  getDrawRect(client);
  return {client.x + padding - 1, client.y + padding - 1,
          std::max(0, client.w - 2 * padding + 2),
          std::max(0, client.h - 3 * padding - buttonHeight_ + 2)};
}

int MX_MessageBox::maxScroll() {
  return textTexture_ ? std::max(0, textTexture_->h - textArea().h) : 0;
}

void MX_MessageBox::draw(mxApp &app) {
  Window::draw(app);
  if (!isDraw() || minimized || !textTexture_)
    return;
  const auto area = textArea();
  const int width = std::min(textTexture_->w, area.w);
  const int height = std::min(textTexture_->h - scroll_, area.h);
  if (width <= 0 || height <= 0)
    return;
  const SDL_Rect source{0, scroll_, width, height};
  const SDL_Rect destination{area.x, area.y, width, height};
  SDL_RenderCopy(app.ren, textTexture_.get(), &source, &destination);
}

bool MX_MessageBox::event(mxApp &app, SDL_Event &event) {
  if (isDraw() && !minimized) {
    if (event.type == SDL_KEYDOWN) {
      const auto key = mx::eventKey(event);
      if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE) {
        dismiss(key == SDLK_ESCAPE ? 2 : 1);
        return true;
      }
    }
    if (event.type == SDL_MOUSEWHEEL && maxScroll() > 0) {
      const double direction = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0 : 1.0;
      const double next = scroll_ - direction * event.wheel.y * mx::fontHeight(app.font) * 3;
      if (std::isfinite(next))
        scroll_ = static_cast<int>(std::clamp(next, 0.0, static_cast<double>(maxScroll())));
      return true;
    }
  }
  return Window::event(app, event);
}

void MX_MessageBox::dismiss(int button) {
  auto callback = callback_;
  if (callback)
    callback(app_, this, button);
  destroyWindow();
}

void MX_MessageBox::OkMX_MessageBox(mxApp &app, DimensionContainer *dim,
                                    const std::string &title, const std::string &text) {
  if (dim)
    open(app, *dim, title, text, {}, false);
}

void MX_MessageBox::OkCancelMX_MessageBox(mxApp &app, DimensionContainer *dim,
                                          const std::string &title, const std::string &text,
                                          EventCallbackMsg callback) {
  if (dim)
    open(app, *dim, title, text, std::move(callback), true);
}
} // namespace mx
