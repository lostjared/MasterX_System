#include "splash.hpp"
#include "loadpng.hpp"
#include "runtime_paths.hpp"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <random>

namespace mx {
namespace {

std::vector<std::filesystem::path> splashShaders(const std::filesystem::path &directory) {
  std::vector<std::filesystem::path> paths;
  std::error_code error;
  for (std::filesystem::directory_iterator it(directory, error), end;
       !error && it != end; it.increment(error)) {
    const auto &path = it->path();
    if (path.extension() == ".glsl" || path.extension() == ".frag") {
      std::error_code status;
      if (it->is_regular_file(status))
        paths.push_back(path);
    }
  }
  return paths;
}

} // namespace

Splash::Splash(mxApp &app) {
  std::mt19937 random(std::random_device{}());
  const auto logos = app.config.splitByComma(app.config.itemAtKey("desktop", "backgrounds").value);
  const auto index = std::uniform_int_distribution<size_t>(0, logos.size() - 1)(random);
  std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> image(
      LoadPNG(getPath(logos[index]).c_str()), SDL_FreeSurface);
  if (!image)
    image.reset(LoadPNG(getPath("images/startup.png").c_str()));
  if (image)
    bg = SDL_CreateTextureFromSurface(app.ren, image.get());

  // These effects sample the startup image. Keep the image-only screen
  // available if the shader directory is unavailable or compilation fails.
  if (bg) {
    auto candidates = splashShaders(utf8Path(getPath("system_shaders")));
    if (candidates.empty())
      candidates = splashShaders(utf8Path(getPath("../system_shaders")));
    std::shuffle(candidates.begin(), candidates.end(), random);
    for (const auto &path : candidates) {
      std::ifstream input(path, std::ios::binary);
      if (!input)
        continue;
      std::string source{std::istreambuf_iterator<char>(input), {}};
      if (source.starts_with("\xef\xbb\xbf"))
        source.erase(0, 3);
      shader = app.ren->buildEffectShader(source.c_str());
      if (shader) {
        const auto filename = path.filename().u8string();
        system_out << "MasterX: Startup shader: "
                   << std::string(filename.begin(), filename.end()) << '\n';
        break;
      }
    }
  }

  const std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)> font(
      app.loadFont("fonts/Nunito-ExtraBold.ttf", 120), TTF_CloseFont);
  image.reset(mx::blendedText(font.get(), "MasterX", {0xBD, 0, 0, 255}));
  if (image)
    title = SDL_CreateTextureFromSurface(app.ren, image.get());
  started = SDL_GetTicks();
}

Splash::~Splash() {
  mx::system_out << "MasterX: Releasing Splash..\n";
  GLContext::deleteEffectShader(shader);
  SDL_DestroyTexture(bg);
  SDL_DestroyTexture(title);
}

void Splash::draw(mxApp &app) {
  SDL_SetRenderTarget(app.ren, app.tex);
  const float elapsed = static_cast<float>(SDL_GetTicks() - started) * 0.001f;
  const float progress = std::min(elapsed / 5.0f, 1.0f);
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_NONE);
  SDL_SetRenderDrawColor(app.ren, 0, 0, 0, 255);
  SDL_RenderClear(app.ren);
  if (shader)
    app.ren->applyEffect(bg, shader, elapsed);
  else if (bg)
    SDL_RenderCopy(app.ren, bg, nullptr, nullptr);
  const int padding = std::min(50, app.width / 4);
  int available_width = app.width - 2 * padding;
  int bar_width = static_cast<int>(available_width * progress);
  int bar_height = 50;
  int bar_x = padding;
  int bar_y = (app.height - bar_height) / 2;
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
  SDL_SetRenderDrawColor(app.ren, 200, 200, 200, 120);
  SDL_Rect background = {bar_x, bar_y, available_width, bar_height};
  SDL_RenderFillRect(app.ren, &background);
  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_NONE);
  SDL_Color startColor = {0, 0, 255, 255};
  SDL_Color endColor = {0, 0, 100, 255};
  for (int i = 0; i < bar_width; ++i) {
    int r = startColor.r + (endColor.r - startColor.r) * i / bar_width;
    int g = startColor.g + (endColor.g - startColor.g) * i / bar_width;
    int b = startColor.b + (endColor.b - startColor.b) * i / bar_width;
    SDL_SetRenderDrawColor(app.ren, r, g, b, 255);
    SDL_RenderDrawLine(app.ren, bar_x + i, bar_y, bar_x + i,
                       bar_y + bar_height);
  }
  if (title) {
    const SDL_Rect textRect{(app.width - title->w) / 2, bar_y - title->h - 20,
                            title->w, title->h};
    SDL_RenderCopy(app.ren, title, nullptr, &textRect);
  }
  SDL_SetRenderTarget(app.ren, nullptr);
  if (progress >= 1.0f) {
    setScreen(ID_DIM);
    mx::system_out << "MasterX: Screen Dimension\n";
  }
}

bool Splash::event(mxApp &app, SDL_Event &e) {
  if (e.type == SDL_KEYDOWN && mx::eventKey(e) == SDLK_SPACE) {
    setScreen(ID_DIM);
    return true;
  }
  return false;
}
} // namespace mx
