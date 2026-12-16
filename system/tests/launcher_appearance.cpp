// Build with the desktop's definitions, include paths, objects (except
// main.cpp and ls_c_desktop.cpp), and libraries. Run with a complete staged
// installation root and a writable scratch directory as arguments.
#define SDL_MAIN_HANDLED
#define main masterx_original_main
#include "../src/main.cpp"
#undef main
#include "../src/ls_c_desktop.cpp"
#include "../src/wallpaper_shader.hpp"
#include <GL/gl.h>
#include <array>

static void require(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}

int main(int argc, char **argv) {
  try {
    require(argc == 3, "Expected installation root and scratch directory");
    cur_path = (mx::utf8Path(argv[1]) / "assets").string();
    require(SDL_Init(SDL_INIT_VIDEO), "SDL initialization failed");
    require(TTF_Init(), "Font initialization failed");
    {
      mx::mxApp app{};
      p_app = &app;
      require(app.init("Launcher appearance regression", 640, 480), "Renderer initialization failed");
      SDL_HideWindow(app.win);
      const auto assets = mx::utf8Path(getPath("."));
      require(!mx::configuredShaderPaths(assets, "default").empty(), "Random shader list missing");
      require(mx::configuredShaderPaths(assets, "aurora_vortex.glsl").size() == 1, "Explicit shader missing");
      require(mx::configuredShaderPaths(assets, "system_shaders/aurora_vortex.glsl").size() == 1, "Prefixed shader missing");
      require(mx::configuredShaderPaths(assets, "../aurora_vortex.glsl").empty(), "Traversal accepted");
      require(mx::configuredShaderPaths(assets, "missing.glsl").empty(), "Missing shader accepted");
      std::mt19937 random(42);
      for (const auto *choice : {"default", "aurora_vortex.glsl"}) {
        const auto shader = mx::buildRandomWallpaperShader(*app.ren, assets, random, choice);
        require(shader != 0, "Configured shader failed to compile");
        mx::GLContext::deleteEffectShader(shader);
      }
      require(mx::buildRandomWallpaperShader(*app.ren, assets, random, "off") == 0,
              "Shader off built an effect");
      {
        mx::DimensionContainer background(app);
        background.init(nullptr, "Shader toggle test", loadTexture(app, "images/bg2.png"));
        background.setActive(true);
        const auto program = app.ren->buildEffectShader(
            "void main() { gl_FragColor = vec4(1.0, 0.0, 0.0, 1.0); }");
        require(program != 0, "Test shader failed to compile");
        const auto pixel = [&] {
          SDL_SetRenderTarget(app.ren, app.tex);
          background.draw(app);
          std::array<Uint8, 4> color{};
          glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, color.data());
          return color;
        };
        const auto plain = pixel();
        background.setWallpaperShader(program);
        const auto shaded = pixel();
        require(shaded != plain && shaded[0] == 255 && shaded[1] == 0 && shaded[2] == 0,
                "Shader did not modify the wallpaper");
        app.wallpaperShadersEnabled = false;
        require(pixel() == plain, "Disabled shaders changed the wallpaper");
        app.wallpaperShadersEnabled = true;
        require(pixel() == shaded, "Enabled shaders failed to restore the effect");
        SDL_SetRenderTarget(app.ren, nullptr);
      }
      app.config.setItem("Welcome", "wallpaper", "images/bg2.png");
      app.config.setItem("Welcome", "shader", "aurora_vortex.glsl");
      app.config.setItem("PacAttack", "wallpaper", "default");
      mx::Dimension desktop(app);
      {
        auto workspace = [&](std::string_view name) -> mx::DimensionContainer & {
          for (auto &screen : desktop.dimensions) {
            auto *dimension = dynamic_cast<mx::DimensionContainer *>(screen.get());
            if (dimension && dimension->name == name)
              return *dimension;
          }
          throw std::runtime_error("Workspace not found");
        };
        auto &pac = workspace("PacAttack");
        auto *random = pac.wallpaper;
        pac.swapWallpaper();
        std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> reference(
            loadTexture(app, "images/pacwall.png"), SDL_DestroyTexture);
        require(pac.wallpaper != random && pac.wallpaper->w == reference->w &&
                pac.wallpaper->h == reference->h, "Pac Attack did not restore its built-in wallpaper");
        pac.swapWallpaper();
        require(pac.wallpaper == random, "Pac Attack did not restore its random wallpaper");
        auto &welcome = workspace("Welcome");
        auto *configured = welcome.wallpaper;
        welcome.swapWallpaper();
        require(welcome.wallpaper == configured, "Explicit wallpaper changed on toggle");
      }
      {
        std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> reference(
            loadTexture(app, "images/bg2.png"), SDL_DestroyTexture);
        const auto *texture = dynamic_cast<mx::DimensionContainer &>(*desktop.dimensions[1]).wallpaper;
        require(texture->w == reference->w && texture->h == reference->h,
                "Built-in wallpaper override was ignored");
      }
      const auto scratch = std::filesystem::absolute(mx::utf8Path(argv[2]));
      std::filesystem::create_directories(scratch);
      const auto fixture = scratch / "validation";
      std::filesystem::create_directories(fixture / "images");
      std::filesystem::create_directories(fixture / "system_shaders");
      std::filesystem::copy_file(assets / "images/bg2.png", fixture / "images/bg2.png",
                                 std::filesystem::copy_options::overwrite_existing);
      std::filesystem::copy_file(mx::configuredShaderPaths(assets, "aurora_vortex.glsl").at(0),
                                 fixture / "system_shaders/aurora_vortex.glsl",
                                 std::filesystem::copy_options::overwrite_existing);
      const auto configPath = fixture / "mx.cfg";
      const auto writeConfig = [&](const char *background, const char *shader) {
        std::ofstream file(configPath);
        file << "[Example]\nwallpaper=" << background << "\nshader=" << shader << "\n";
      };
      writeConfig("default", "default");
      mx::ConfigFile validated(configPath.string());
      writeConfig("default", "off");
      validated.loadFile(configPath.string());
      require(validated.valueOr("Example", "shader") == "off", "Shader off was rejected");
      writeConfig("images/bg2.png", "aurora_vortex.glsl");
      validated.loadFile(configPath.string());
      for (const auto *invalid : {"missing.glsl", "../aurora_vortex.glsl"}) {
        writeConfig("images/bg2.png", invalid);
        bool rejected = false;
        try { validated.loadFile(configPath.string()); }
        catch (const std::runtime_error &) { rejected = true; }
        require(rejected, "Invalid section shader was accepted");
      }
      writeConfig("missing.png", "default");
      bool rejected = false;
      try { validated.loadFile(configPath.string()); }
      catch (const std::runtime_error &) { rejected = true; }
      require(rejected, "Invalid section wallpaper was accepted");
      writeConfig("images/bg2.png", "aurora_vortex.glsl");
      validated.loadFile(configPath.string());
      validated.backupSuccessfulLoad();
      writeConfig("missing.png", "missing.glsl");
      validated.loadFile(configPath.string());
      require(validated.valueOr("Example", "wallpaper") == "images/bg2.png" &&
              validated.valueOr("Example", "shader") == "aurora_vortex.glsl",
              "Section appearance backup was not restored");
      const auto script = scratch / "launcher-appearance.c";
      const auto settings = scratch / "preferences";
      std::filesystem::create_directories(settings / "images");
      std::filesystem::copy_file(assets / "images/bg2.png", settings / "images/bg2.png",
                                 std::filesystem::copy_options::overwrite_existing);
      const auto preferences = settings / "mx.cfg";
      {
        std::ofstream file(preferences, std::ios::binary);
        file << "\xef\xbb\xbf; keep this comment\r\n[ desktop ]\r\n"
                "  wallpaper = default\r\n[Unrelated]\r\nshader=off\r\n";
      }
      mx::ConfigFile saved(preferences.string());
      saved.saveDesktopSetting("wallpaper_shaders", "off");
      saved.saveDesktopSetting("random_wallpapers", "off");
      saved.saveDesktopSetting("wallpaper", "images/bg2.png");
      mx::ConfigFile reopened(preferences.string());
      require(reopened.valueOr("desktop", "wallpaper_shaders") == "off" &&
              reopened.valueOr("desktop", "random_wallpapers") == "off" &&
              reopened.valueOr("desktop", "wallpaper") == "images/bg2.png",
              "Wallpaper settings did not persist on reload");
      const auto written = mx::readTextFile(preferences).value();
      require(written.starts_with("\xef\xbb\xbf; keep this comment\r\n") &&
              written.ends_with("[Unrelated]\r\nshader=off\r\n"),
              "Saving changed comments, line endings, or unrelated settings");
      reopened.saveDesktopSetting("random_wallpapers", "on");
      saved.loadFile(preferences.string());
      require(saved.valueOr("desktop", "random_wallpapers") == "on" &&
              saved.valueOr("desktop", "wallpaper_shaders") == "off",
              "Enabling random wallpapers changed the shader setting");
      const auto baseCount = desktop.dimensions.size();
      for (const auto *choice : {"specific", "random", "omitted"}) {
        const bool omitted = std::string_view(choice) == "omitted";
        const auto section = std::string("Appearance test ") + choice;
        if (!omitted) {
          app.config.setItem(section, "wallpaper", std::string_view(choice) == "specific" ? "images/bg2.png" : "default");
          app.config.setItem(section, "shader", std::string_view(choice) == "specific" ? "aurora_vortex.glsl" : "default");
        }
        // Invalid script paths must be overridden by launcher settings.
        std::ofstream source(script);
        source << "int main(void) {\n";
        for (int i = 0; i < 2; ++i)
          source << "mx_dimension_create(\"Appearance " << choice << i << "\", \""
                 << (omitted ? "default" : "missing-background.png") << "\", \""
                 << (omitted ? "default" : "missing-shader.frag") << "\");\n";
        source << "mx_ui_wait(30000); return 0; }\n";
        source.close();
        app.scriptDesktop.launch(script, scratch, section);
        const auto expected = desktop.dimensions.size() + 2;
        const auto deadline = SDL_GetTicks() + 10000;
        while (desktop.dimensions.size() < expected && SDL_GetTicks() < deadline) {
          SDL_PumpEvents();
          app.scriptDesktop.process(app, desktop);
          SDL_Delay(5);
        }
        require(desktop.dimensions.size() == expected, "Launcher appearance prevented dimension creation");
        if (std::string_view(choice) == "specific") {
          std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> reference(
              loadTexture(app, "images/bg2.png"), SDL_DestroyTexture);
          for (size_t i = expected - 2; i < expected; ++i) {
            const auto *texture = dynamic_cast<mx::DimensionContainer &>(*desktop.dimensions[i]).wallpaper;
            require(texture->w == reference->w && texture->h == reference->h,
                    "Configured wallpaper dimensions differ");
          }
        }
      }
      require(desktop.dimensions.size() == baseCount + 6, "Not every launch created both dimensions");
      app.scriptDesktop.shutdown();
    }
    TTF_Quit();
    SDL_Quit();
    std::cout << "Launcher appearance checks passed.\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
