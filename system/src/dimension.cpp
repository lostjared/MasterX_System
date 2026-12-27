#include "dimension.hpp"

#include "asteroid_window.hpp"
#include "masterpiece.hpp"
#include "matrix.hpp"
#include "messagebox.hpp"
#include "mx_abstract_control.hpp"
#include "mx_chrome.hpp"
#include "mx_controls.hpp"
#include "mx_system_bar.hpp"
#include "mx_window.hpp"
#include "pac_window.hpp"
#include "pong_window.hpp"
#include "terminal.hpp"
#include "terminal_tabs.hpp"
#include "tee_stream.hpp"
#include "tetris_window.hpp"
#include "wallpaper_shader.hpp"
#include "window.hpp"
#include "runtime_paths.hpp"
#ifdef MASTERX_LSC
#include "ls_c_text_view.hpp"
#include "loadpng.hpp"
#endif
#include <algorithm>
#include <cerrno>
#include <fstream>
#include <iterator>
#include <random>
#include <thread>
#include <unordered_set>
#ifdef MASTERX_DESKTOP_LAUNCHERS
#include "loadpng.hpp"
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <spawn.h>
#include <unistd.h>
#include <sys/wait.h>
#include <system_error>
extern char **environ;
#endif
#endif

namespace mx {

bool cursor_shown = false;
bool cursor_handled = false;

DimensionContainer::DimensionContainer(mxApp &app)
    : wallpaper{nullptr}, events{app}, active{false} {}

DimensionContainer::~DimensionContainer() {
  mx::system_out << "MasterX: Releasing Dimension: " << name << "\n";
  GLContext::deleteEffectShader(wallpaperShader);
  SDL_DestroyTexture(alternateWallpaper);
  if (wallpaper) {
    SDL_DestroyTexture(wallpaper);
  }
  if (icon) {
    SDL_DestroyTexture(icon);
  }
}

void DimensionContainer::resizeEvent(int w, int h) {
  for (auto &o : objects) {
    Window *win = dynamic_cast<Window *>(o.get());
    if (win) {
      win->screenResize(w, h);
    }
  }
}

void DimensionContainer::destroyWindow(Window *win) {
  events.removeWindow(win);
  for (auto it = mini_win.begin(); it != mini_win.end(); ++it) {
    Window *window = *it;
    if (window == win) {
      mini_win.erase(it);
      break;
    }
  }

  for (auto r = objects.begin(); r != objects.end(); ++r) {
    if (auto w = dynamic_cast<Window *>(r->get())) {
      if (w == win) {
        checkWindowsAfterClose |= w->isVisible();
        objects.erase(r);
        mx::system_out << "MasterX System: Destroyed Window..\n";
        return;
      }
    }
  }
}

Window *DimensionContainer::createWindow(mxApp &app) {
  objects.push_back(std::make_unique<Window>(app));
  Window *win = dynamic_cast<Window *>(objects[objects.size() - 1].get());
  if (win != nullptr) {
    events.addWindow(win);
  }
  return win;
}

bool DimensionContainer::isVisible() const { return visible; }

void DimensionContainer::init(SystemBar *sbar, const std::string &name_,
                              SDL_Texture *wallpaperx) {
  name = name_;
  wallpaper = wallpaperx;
  system_bar = sbar;
}

void DimensionContainer::setStartupWindows(std::function<void()> create) {
  createStartupWindows = std::move(create);
  createStartupWindows();
}

void DimensionContainer::setActive(bool a) {
  active = a;
  if (!active)
    return;
  if (createStartupWindows) {
    if (restartOnOpen) {
      events.window_stack.clear();
      events.clearFocus();
      mini_win.clear();
      objects.clear();
      createStartupWindows();
      restartOnOpen = false;
    }
    return;
  }
  for (auto &object : objects) {
    if (auto *window = dynamic_cast<Window *>(object.get()); window && window->reload()) {
      if (!window->isVisible())
        window->activate();
      window->show(true);
    }
  }
}

void DimensionContainer::setMatrix(mxApp &app, SDL_Texture *t, bool m) {
  matrix_on = m;
  matrix_tex = t;
  app.matrix_mode = m;
}

bool DimensionContainer::getMatrix() const { return matrix_on; }
bool DimensionContainer::isActive() const { return active; }

void DimensionContainer::draw(mxApp &app) {
  if (!active)
    return;

  SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);

  if (wallpaper != nullptr) {
    const auto drawWallpaper = [&] {
      if (app.wallpaperShadersEnabled && wallpaperShader) {
        const auto elapsed = wallpaperShaderTime(SDL_GetTicks(), app.wallpaperShaderSpeed);
        app.ren->applyEffect(wallpaper, wallpaperShader, static_cast<float>(elapsed));
      } else {
        SDL_RenderCopy(app.ren, wallpaper, nullptr, nullptr);
      }
    };
    SDL_SetTextureBlendMode(wallpaper, SDL_BLENDMODE_NONE);
    if (matrix_on == true && matrix_tex != nullptr) {
      SDL_SetRenderTarget(app.ren, matrix_tex);
      int textureWidth, textureHeight;
      SDL_QueryTexture(matrix_tex, NULL, NULL, &textureWidth, &textureHeight);
      mx::createMatrixRainTexture(app.ren, matrix_tex, app.matrix_font_,
                                  textureWidth, textureHeight);
      SDL_SetRenderTarget(app.ren, app.tex);
      if (matrixOverWallpaper) {
        drawWallpaper();
        SDL_SetTextureBlendMode(matrix_tex, SDL_BLENDMODE_ADD);
      }
      SDL_RenderCopy(app.ren, matrix_tex, nullptr, nullptr);
    } else {
      drawWallpaper();
    }
  }
  if (dim != nullptr) {
    dim->drawIcons(app.ren, app.font, app.icon, app.width, app.height);
  }

  if (visible) {
    events.sendDrawMessage();
  }
}

void DimensionContainer::setDimension(Dimension *d) { dim = d; }

void DimensionContainer::setWallpaperShader(unsigned int program, std::string shaderName) {
  GLContext::deleteEffectShader(wallpaperShader);
  wallpaperShader = program;
  wallpaperShaderName = std::move(shaderName);
  wallpaperShaderClockTick = SDL_GetTicks();
  wallpaperShaderElapsed = 0.0;
}

double DimensionContainer::wallpaperShaderTime(Uint64 now, float speed) const {
  return wallpaperShaderElapsed + (now - wallpaperShaderClockTick) * 0.001 * speed;
}

void DimensionContainer::updateWallpaperShaderClock(Uint64 now, float speed) {
  wallpaperShaderElapsed = wallpaperShaderTime(now, speed);
  wallpaperShaderClockTick = now;
}

void DimensionContainer::replaceWallpaper(SDL_Texture *texture, bool fromPool) {
  if (wallpaper == texture)
    return;
  SDL_DestroyTexture(std::exchange(wallpaper, texture));
  SDL_DestroyTexture(std::exchange(alternateWallpaper, nullptr));
  wallpaperFromPool = fromPool;
  alternateWallpaperFromPool = false;
}

void DimensionContainer::setRandomWallpaper(mxApp &app) {
  if (alternateWallpaper)
    return;
  alternateWallpaper = loadTexture(app, "default");
  alternateWallpaperFromPool = true;
  if (app.randomWallpapersEnabled)
    swapWallpaper();
}

void DimensionContainer::randomizeWallpaper(mxApp &app) {
  auto *next = loadTexture(app, "default");
  SDL_DestroyTexture(std::exchange(alternateWallpaper, wallpaper));
  wallpaper = next;
  alternateWallpaperFromPool = wallpaperFromPool;
  wallpaperFromPool = true;
}

void DimensionContainer::swapWallpaper() noexcept {
  if (alternateWallpaper) {
    std::swap(wallpaper, alternateWallpaper);
    std::swap(wallpaperFromPool, alternateWallpaperFromPool);
  }
}

void DimensionContainer::setIcon(SDL_Texture *icon) { this->icon = icon; }

bool DimensionContainer::event(mxApp &app, SDL_Event &e) {

  if (active == false || visible == false)
    return false;

  if (events.pumpEvent(e))
    return true;

  return false;
}

void DimensionContainer::setVisible(bool v) { visible = v; }


void Dimension::resizeEvent(int w, int h) {
  for (auto &d : dimensions) {
    DimensionContainer *con = dynamic_cast<DimensionContainer *>(d.get());
    if (con) {
      con->resizeEvent(w, h);
    }
  }
}

DimensionContainer *Dimension::createDimension(mxApp &app,
                                               const std::string &name,
                                               bool active, bool visible,
                                               SDL_Texture *wallpaper,
                                               SDL_Texture *icon) {
  auto container = std::make_unique<DimensionContainer>(app);
  container->init(system_bar, name, nullptr);
  container->setActive(active);
  container->setVisible(visible);
  auto *dimension = container.get();
  dimensions.push_back(std::move(container));
  dimension->wallpaper = wallpaper;
  dimension->setIcon(icon);
  return dimension;
}

Dimension::Dimension(mxApp &app)
    : rotateDimensions(app.config.valueOr("desktop", "rotate", "on") != "off"), dashboardMenu(app) {
  cursor_x = (app.width / 2) - (32 / 2);
  cursor_y = (app.height / 2) - (32 / 2);
#ifdef MASTERX_DESKTOP_LAUNCHERS
  loadDesktopApplications(app);
#endif
  objects.push_back(std::make_unique<SystemBar>(app));
  system_bar = dynamic_cast<SystemBar *>(objects[0].get());
  if (!system_bar) {
    mx::system_err << "MasterX System: Bad cast..\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  std::mt19937 shaderRandom(std::random_device{}());
  const auto assets = utf8Path(getPath("."));
  dimensions.push_back(std::make_unique<DimensionContainer>(app));
  dash = dynamic_cast<DimensionContainer *>(getDimension());
  if (!dash) {
    mx::system_err << "MasterX System: Bad cast..\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  dash->init(
      system_bar, "Dashboard",
      loadTexture(app, "images/desktop.png"));
  dash->setActive(true);
  dash->setVisible(false);
  dash->setDimension(this);
  matrix_texture =
      SDL_CreateTexture(app.ren, SDL_PIXELFORMAT_RGBA8888,
                        SDL_TEXTUREACCESS_TARGET, app.width, app.height);
  if (!matrix_texture) {
    mx::system_err << "MasterX System: Error could not create texture.\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  SDL_SetRenderTarget(app.ren, matrix_texture);
  SDL_SetRenderDrawColor(app.ren, 0, 0, 0, 255);
  SDL_RenderClear(app.ren);
  SDL_SetRenderTarget(app.ren, app.tex);
  dash->setMatrix(app, matrix_texture, false);
  const auto settings = dashboardMenu.addHeader(create_header("Settings"));
  const auto wallpaperMenuIndex = dashboardMenu.menu[settings].items.size();
  auto wallpaperMenu = create_menu_item("Set Wallpaper", nullptr);
#ifdef MASTERX_LSC
  Menu::addItem(wallpaperMenu.children, -1, create_menu_item("Set Wallpaper",
      [this](mxApp &app, Window *, SDL_Event &) {
        try {
#ifdef _WIN32
          setDashboardWallpaper(app, pickTextFile(app, false, desktopInstallRoot()));
#else
          if (!wallpaperSelection)
            wallpaperSelection.emplace(pickTextFile(app, false, desktopInstallRoot()));
#endif
        } catch (const std::exception &error) {
          MX_MessageBox::OkMX_MessageBox(app, currentWorkspace(), "Set Wallpaper", error.what());
        }
        return true;
      }));
  Menu::addItem(wallpaperMenu.children, -1, create_menu_item("Restore Wallpaper",
      [this](mxApp &app, Window *, SDL_Event &) {
        try {
          setDashboardWallpaper(app, "images/desktop.png");
        } catch (const std::exception &error) {
          MX_MessageBox::OkMX_MessageBox(app, currentWorkspace(), "Restore Wallpaper", error.what());
        }
        return true;
      }));
#endif
  Menu::addItem(wallpaperMenu.children, -1, create_menu_item("Randomize",
      [this](mxApp &app, Window *, SDL_Event &) {
        randomizeWallpapers(app);
        return true;
      }));
  const auto addWallpaperToggle = [&](const char *enableLabel, const char *disableLabel,
                                      bool random, bool enabled) {
    const auto itemIndex = static_cast<int>(wallpaperMenu.children.size());
    Menu::addItem(wallpaperMenu.children, -1,
      create_menu_item(enabled ? disableLabel : enableLabel,
        [this, enableLabel, disableLabel, random, itemIndex, settings, wallpaperMenuIndex](mxApp &app, Window *, SDL_Event &) {
          try {
            const bool enabled = random ? !app.randomWallpapersEnabled
                                        : !app.wallpaperShadersEnabled;
            app.config.saveDesktopSetting(random ? "random_wallpapers" : "wallpaper_shaders",
                                          enabled ? "on" : "off");
            if (random)
              setRandomWallpapers(app, enabled);
            else
              app.wallpaperShadersEnabled = enabled;
            dashboardMenu.menu.at(settings).items.at(wallpaperMenuIndex).children.at(itemIndex).text =
                enabled ? disableLabel : enableLabel;
          } catch (const std::exception &error) {
            MX_MessageBox::OkMX_MessageBox(app, currentWorkspace(), enableLabel, error.what());
          }
          return true;
        }));
  };
  addWallpaperToggle("Enable Shaders", "Disable Shaders", false,
                     app.wallpaperShadersEnabled);
  addWallpaperToggle("Enable Random Wallpapers", "Disable Random Wallpapers", true,
                     app.randomWallpapersEnabled);

  auto shaderSpeedMenu = create_menu_item("Set Shader Speed", nullptr);
  for (const int percent : mxApp::wallpaperShaderSpeedOptions) {
    const auto label = "Speed " + std::to_string(percent) + "%";
    Menu::addItem(shaderSpeedMenu.children, -1, create_menu_item(label,
        [this, percent](mxApp &app, Window *, SDL_Event &) {
          try {
            app.config.saveDesktopSetting("wallpaper_shader_speed", std::to_string(percent));
            const auto now = SDL_GetTicks();
            for (const auto &workspace : dimensions) {
              if (workspace)
                static_cast<DimensionContainer &>(*workspace).updateWallpaperShaderClock(now, app.wallpaperShaderSpeed);
            }
            app.wallpaperShaderSpeed = percent / 100.0f;
          } catch (const std::exception &error) {
            MX_MessageBox::OkMX_MessageBox(app, currentWorkspace(), "Set Shader Speed", error.what());
          }
          return true;
        }));
  }
  Menu::addItem(wallpaperMenu.children, -1, std::move(shaderSpeedMenu));

  const auto autoEnabled = app.config.valueOr("desktop", "shader", "default") == "auto";
  const auto autoItemIndex = static_cast<int>(wallpaperMenu.children.size());
  Menu::addItem(wallpaperMenu.children, -1, create_menu_item(
      autoEnabled ? "Disable Auto" : "Enable Auto",
      [this, autoItemIndex, settings, wallpaperMenuIndex](mxApp &app, Window *, SDL_Event &) {
        try {
          const bool enabled = app.config.valueOr("desktop", "shader", "default") != "auto";
          if (enabled) {
            app.config.saveDesktopSetting("shader", "auto");
            app.config.saveDesktopSetting("wallpaper", "default");
          } else {
            app.config.saveDesktopSetting("shader", "default");
          }
          dashboardMenu.menu.at(settings).items.at(wallpaperMenuIndex).children.at(autoItemIndex).text =
              enabled ? "Disable Auto" : "Enable Auto";
        } catch (const std::exception &error) {
          MX_MessageBox::OkMX_MessageBox(app, currentWorkspace(), "Auto", error.what());
        }
        return true;
      }));
  dashboardMenu.addItem(settings, -1, wallpaperMenu);

  auto fontSizeMenu = create_menu_item("Font Size", nullptr);
  for (const int percent : {100, 115, 130}) {
    const auto value = std::to_string(percent);
    Menu::addItem(fontSizeMenu.children, -1, create_menu_item(value + "%",
        [this, percent](mxApp &app, Window *, SDL_Event &) {
          try {
            if (percent != app.fontScalePercent) {
              app.saveFontScale(percent);
              resizeEvent(app.width, app.height);
            }
          } catch (const std::exception &error) {
            MX_MessageBox::OkMX_MessageBox(app, currentWorkspace(), "Font Size", error.what());
          }
          return true;
        }));
  }
  dashboardMenu.addItem(settings, -1, fontSizeMenu);
  dashboardMenu.addItem(settings, dashboardMenu.addIcon(loadTexture(app, "images/terminal-modern.png")), create_menu_item("Fullscreen",
      [](mxApp &app, Window *, SDL_Event &) {
        app.set_fullscreen(app.win, !app.full);
        return true;
      }));
  dashboardMenu.addItem(settings, dashboardMenu.addIcon(loadTexture(app, "images/terminal-modern.png")), create_menu_item("Matrix Mode",
      [this](mxApp &app, Window *, SDL_Event &) {
        dash->setMatrix(app, matrix_texture, !dash->getMatrix());
        return true;
      }));

  constexpr struct {
    const char *label;
    int width;
    int height;
  } resolutions[] = {
      {"View 720p", 1280, 720},
      {"View 1080p", 1920, 1080},
      {"View 1440p", 2560, 1440},
      {"View 4K", 3840, 2160},
  };
  for (const auto &[label, width, height] : resolutions) {
    dashboardMenu.addItem(settings, dashboardMenu.addIcon(loadTexture(app, "images/matrix.icon.png")), create_menu_item(label,
        [this, width, height](mxApp &app, Window *, SDL_Event &) {
          if (app.full || dash->getMatrix()) {
            MX_MessageBox::OkMX_MessageBox(
                app, dash, "Cannot set Resolution",
                "Cannot set Resolution while in fullscreen or Matrix mode");
          } else {
            try {
              app.config.saveDesktopSetting("resolution",
                                            std::to_string(width) + "x" + std::to_string(height));
              SDL_SetWindowSize(app.win, width, height);
            } catch (const std::exception &error) {
              MX_MessageBox::OkMX_MessageBox(app, dash, "Set Resolution", error.what());
            }
          }
          return true;
        }));
  }

  dimensions.push_back(std::make_unique<DimensionContainer>(app));
  welcome = dynamic_cast<DimensionContainer *>(getDimension());
  if (!welcome) {
    mx::system_err << "MasterX System: Bad cast..\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  welcome->init(system_bar, "Welcome",
                loadTexture(app, "images/startup.png"));
  if (welcome->wallpaper) {
    std::string shaderName;
    welcome->setWallpaperShader(buildRandomWallpaperShader(
        *app.ren, assets, shaderRandom, app.config.valueOr("desktop", "shader", "default"),
        welcome->wallpaper, &shaderName), std::move(shaderName));
  }
  welcome->setActive(false);
  welcome->setVisible(false);
  welcome->setStartupWindows([this, &app] { createWelcomeWindows(app); });

  dimensions.push_back(std::make_unique<DimensionContainer>(app));
  about = dynamic_cast<DimensionContainer *>(getDimension());
  if (!about) {
    mx::system_err << "MasterX System: Bad cast..\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  about->init(system_bar, "About",
              loadTexture(app, "images/about.png"));
  if (about->wallpaper) {
    std::string shaderName;
    about->setWallpaperShader(buildRandomWallpaperShader(
        *app.ren, assets, shaderRandom, app.config.valueOr("desktop", "shader", "default"),
        about->wallpaper, &shaderName), std::move(shaderName));
  }
  about->setActive(false);
  about->setVisible(false);
  about->setStartupWindows([this, &app] { createAboutWindows(app); });
  dimensions.push_back(std::make_unique<DimensionContainer>(app));
  term = dynamic_cast<DimensionContainer *>(getDimension());
  if (!term) {
    mx::system_err << "MasterX System: Bad cast..\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  term->init(system_bar, "Terminal", loadTexture(app, "images/terminal.png"));
  term->setActive(false);
  term->setVisible(false);
  system_bar->activateDimension(1);
  system_bar->activateDimension(0);
  term->setIcon(loadTexture(app, "images/terminal-modern.png"));
  term->setStartupWindows([this, &app] { createTerminalWindow(app); });
  term->setMatrix(app, matrix_texture, false);
  term->matrixOverWallpaper = true;
  dimensions.push_back(std::make_unique<DimensionContainer>(app));
  auto *piece_cont = dynamic_cast<DimensionContainer *>(getDimension());
  if (!piece_cont) {
    mx::system_err << "MasterX System: Bad cast..\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }

  SDL_Texture *rtex = loadTexture(app, "images/mp_dat/mp_wall.png");
  piece_cont->init(system_bar, "MasterPiece", rtex);
  piece_cont->setActive(false);
  piece_cont->setVisible(false);
  piece_cont->setIcon(loadTexture(app, "images/mp_dat/block_red.png"));
  piece_cont->setStartupWindows([this, &app, piece_cont] { createMasterPieceWindow(app, piece_cont); });

  dimensions.push_back(std::make_unique<DimensionContainer>(app));
  asteroid = dynamic_cast<DimensionContainer *>(getDimension());
  if (!asteroid) {
    mx::system_err << "MasterX System: Bad cast..\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  asteroid->init(system_bar, "Asteroids",
                 loadTexture(app, "images/spacebg.png"));
  asteroid->setActive(false);
  asteroid->setVisible(false);
  asteroid->setIcon(loadTexture(app, "images/ship.png"));
  asteroid->setStartupWindows([this, &app] { createAsteroidsWindow(app); });

  dimensions.push_back(std::make_unique<DimensionContainer>(app));
  tetris = dynamic_cast<DimensionContainer *>(getDimension());
  if (!tetris) {
    mx::system_err << "MasterX System: Bad cast..\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  tetris->init(system_bar, "Tetris", loadTexture(app, "images/tetrisbg.png"));
  tetris->setActive(false);
  tetris->setVisible(false);
  tetris->setIcon(loadTexture(app, "images/tetrisicon.png"));
  tetris->setStartupWindows([this, &app] { createTetrisWindow(app); });

  system_bar->setDimensions(&dimensions);

  PacWindow::main(app, this);
  PongWindow::main(app, this);

  // Register the built-in workspaces before scripts can create their own.
  for (int index = 0; index < static_cast<int>(dimensions.size()); ++index) {
    auto *workspace = static_cast<DimensionContainer *>(dimensions[index].get());
    if (workspace == term || !workspace->hasDashboardIcon())
      continue;
    const bool program = workspace == dash || workspace == welcome || workspace == about;
    const auto &label = workspace == tetris ? "Tetris (built-in)" : workspace->name;
    system_bar->addLaunchItem(program ? "programs" : "games", label,
        workspace->icon ? workspace->icon : app.icon,
        [bar = system_bar, index](mxApp &) { bar->loadDimension(index); });
  }
#ifdef MASTERX_DESKTOP_LAUNCHERS
  loadLaunchMenu(app);
#endif

  // Built-in workspaces use their display names as configuration sections.
  for (auto &screen : dimensions) {
    auto *workspace = dynamic_cast<DimensionContainer *>(screen.get());
    if (!workspace)
      continue;
    auto section = workspace->name;
    if (workspace == dash)
      section = "desktop";
    else if (workspace == term)
      section = "terminal";
    const bool randomByDefault = workspace == welcome || workspace == about || workspace == term;
    const auto background = app.config.valueOr(section, "wallpaper", randomByDefault ? "default" : "");
    if (background == "default")
      workspace->setRandomWallpaper(app);
    else if (!background.empty())
      workspace->replaceWallpaper(loadTexture(app, background));
    const auto shader = app.config.valueOr(section, "shader");
    if (!shader.empty()) {
      std::string shaderName;
      workspace->setWallpaperShader(buildRandomWallpaperShader(
          *app.ren, assets, shaderRandom, shader, workspace->wallpaper, &shaderName),
          std::move(shaderName));
    }
  }
  termtabs->setWallpaper(term->wallpaper);

  setCurrentDimension(1);
  system_bar->activateDimension(1);
  // Use real OS cursors instead of software-drawn cursor textures.
  // SDL falls back to a built-in default if the platform theme has no
  // entry for the requested kind, so these always succeed.
  reg_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
  hand_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
  if (reg_cursor)
    SDL_SetCursor(reg_cursor);
  app.config.backupSuccessfulLoad();
}

void Dimension::createWelcomeWindows(mxApp &app) {
  auto *welcome_window = welcome->createWindow(app);
  welcome_window->create(welcome, "Welcome", 45, 25, 640, 480);
  welcome_window->show(true);
  welcome_window->setCanResize(false);
  welcome_window->removeAtClose(true);
  welcome_window->children.push_back(std::make_unique<Image>(app));
  auto *welcome_image = dynamic_cast<Image *>(welcome_window->getControl());
  welcome_image->create(app, welcome_window, "images/welcome_logo.png", 45, 45);
  const auto shaderPath = utf8Path(getPath("system_shaders/water_hq_06_pool_caustics.glsl"));
  std::ifstream shaderFile(shaderPath, std::ios::binary);
  const std::string welcomeWaterShader{
      std::istreambuf_iterator<char>(shaderFile), std::istreambuf_iterator<char>()};
  std::string shaderDiagnostic;
  if (welcomeWaterShader.empty() ||
      !welcome_image->setEffectShader(app, welcomeWaterShader, &shaderDiagnostic))
    system_out << "MasterX: Welcome water shader unavailable: " << shaderDiagnostic << "\n";
  welcome_image->setGeometry(0, 0, 640, 480 - kTitleBarHeight);
  welcome_window->children.push_back(std::make_unique<Button>(app));
  auto *welcome_ok = dynamic_cast<Button *>(welcome_window->getControl());
  SDL_Rect i_rc;
  welcome_window->getRect(i_rc);
  welcome_ok->create(welcome_window, "Dismiss", i_rc.w - 110, i_rc.h - 35, 100,
                     25);
  welcome_ok->setShow(true);
  welcome_ok->setCallback([](mxApp &app, Window *parent, SDL_Event &e) -> bool {
    parent->show(false);
    return true;
  });
  welcome_ok->setResizeCallback([welcome_ok, welcome_image](Window *parent, int x, int y) -> void {
    SDL_Rect rc, src;
    parent->getRect(rc);
    welcome_ok->setGeometry(rc.w - 110, rc.h - 40, 100, 30);
    welcome_image->getRect(src);
    welcome_image->setGeometry(src.x, src.y, rc.w, rc.h - kTitleBarHeight);
    welcome_image->setWindowPos(rc.x, rc.y);
  });

  constexpr int infoWidth = 360;
  constexpr int infoHeight = 240;
  constexpr int infoPadding = 16;
  constexpr int infoIconSize = 32;
  constexpr int infoTextX = infoPadding + infoIconSize + 12;
  auto *welcome_help = welcome->createWindow(app);
  welcome_help->create(welcome, "Info", std::max(0, app.width - infoWidth - 40),
                       25, infoWidth, infoHeight);
  welcome_help->show(true);
  welcome_help->setCanResize(false);
  welcome_help->removeAtClose(true);

  auto infoIcon = std::make_unique<Image>(app);
  infoIcon->create(app, welcome_help, "images/xicon.bmp", infoPadding, infoPadding);
  infoIcon->setGeometry(infoPadding, infoPadding, infoIconSize, infoIconSize);
  infoIcon->setResizeWithWindow(false);
  welcome_help->children.push_back(std::move(infoIcon));

  welcome_help->children.push_back(std::make_unique<Label>(app));
  auto *welcome_help_info = dynamic_cast<Label *>(welcome_help->getControl());
  std::vector<std::string> info_help{
      "MasterX System v" + app.version, "Created by Jared Bruni",
      "Virtual Environment", "written in C++23"};
  welcome_help_info->create_multi(welcome_help, info_help, {0, 0, 0, 255},
                                  infoTextX, 0);
  constexpr int infoFontSize = 16;
  welcome_help_info->loadFont(app.system_font, infoFontSize);
  welcome_help_info->linkMode(false);
  welcome_help->children.push_back(std::make_unique<Hyperlink>(app));
  auto *welcome_link = dynamic_cast<Hyperlink *>(welcome_help->getControl());
  welcome_link->create(welcome_help, "https://lostsidedead.biz",
                       "https://lostsidedead.biz", infoTextX, 0);
  welcome_link->setFontSize(infoFontSize);
  welcome_link->placeAfter(*welcome_help_info);
  welcome->events.setFocus(welcome_window);
  welcome_window->setSystemBar(system_bar);
  welcome_help->setSystemBar(system_bar);
}

void Dimension::createAboutWindows(mxApp &app) {
  auto *about_window = about->createWindow(app);
  int centered_x = (app.width - 800) / 2;
  int centered_y = (app.height - 600) / 2;
  about_window->create(about, "About", centered_x, centered_y - 35, 800, 600);
  about_window->show(true);
  about_window->removeAtClose(true);
  about_window->children.push_back(std::make_unique<Image>(app));
  Image *image = dynamic_cast<Image *>(about_window->getControl());
  image->create(app, about_window, "images/logo.png", 0, 0);
  const auto shaderPath = utf8Path(getPath("system_shaders/water_hq_06_pool_caustics.glsl"));
  std::ifstream shaderFile(shaderPath, std::ios::binary);
  const std::string aboutWaterShader{
      std::istreambuf_iterator<char>(shaderFile), std::istreambuf_iterator<char>()};
  std::string shaderDiagnostic;
  if (aboutWaterShader.empty() ||
      !image->setEffectShader(app, aboutWaterShader, &shaderDiagnostic))
    system_out << "MasterX: About water shader unavailable: " << shaderDiagnostic << "\n";
  image->setGeometry(0, 0, 800, 600 - kTitleBarHeight);

  about_window->children.push_back(std::make_unique<Button>(app));
  auto *about_window_ok = dynamic_cast<Button *>(about_window->getControl());

  about_window_ok->create(about_window, "Ok", 800 - 110, 600 - 35, 100, 25);
  about_window_ok->setShow(true);
  about_window_ok->setCallback(
      [](mxApp &app, Window *parent, SDL_Event &e) -> bool {
        parent->show(false);
        return false;
      });
  about_window->children.push_back(std::make_unique<Label>(app));
  auto *about_window_info = dynamic_cast<Label *>(about_window->getControl());
  std::vector<std::string> info_text{
      "MasterX System v" + app.version, "written by Jared Bruni",
      "(C) 2026 LostSideDead Software",
      "\"Open Source, Open Mind\""};
  about_window_info->create_multi(about_window, info_text, {255, 255, 255, 255},
                                  25, 25);
  about_window_info->loadFont(app.system_font, 36);
  about_window_info->linkMode(false);
  about_window->setCanResize(false);
  about_window->setSystemBar(system_bar);
}

void Dimension::createTerminalWindow(mxApp &app) {
  termtabs = createTerminalWindow(app, term);
}

TerminalTabs *Dimension::createTerminalWindow(mxApp &app, DimensionContainer *workspace) {
  auto window = std::make_unique<TerminalTabs>(app);
  auto *termtabs = window.get();
  workspace->objects.push_back(std::move(window));
  if (!termtabs) {
    mx::system_err << "MasterX System: Bad cast..\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  const int baseWidth = 1280;
  const int baseHeight = 720;
  int screenWidth = app.width;
  int screenHeight = app.height;
  float scaleX = static_cast<float>(screenWidth) / baseWidth;
  float scaleY = static_cast<float>(screenHeight) / baseHeight;
  int windowWidth = static_cast<int>(800 * scaleX);
  int windowHeight = static_cast<int>(505 * scaleY);
  int windowPosX = (screenWidth - windowWidth) / 2;
  int windowPosY = (screenHeight - windowHeight) / 2;
  termtabs->create(workspace, "mXTerm", windowPosX, windowPosY, windowWidth,
                   windowHeight);
  termtabs->screenResize(screenWidth, screenHeight);
  workspace->events.addWindow(termtabs);
  termtabs->setIcon(loadTexture(app, "images/terminal-modern.png"));
  Menu_ID term_file = termtabs->menu.addHeader(create_header("File"));
  Menu_ID term_edit = termtabs->menu.addHeader(create_header("Edit"));
  const auto terminalIcon = termtabs->menu.addIcon(loadTexture(app, "images/terminal-modern.png"));
  termtabs->menu.addItem(
      term_file, terminalIcon,
      create_menu_item("New Tab",
                       [](mxApp &app, Window *win, SDL_Event &e) -> bool {
                         if (auto *tt = dynamic_cast<TerminalTabs *>(win))
                           tt->newTab(app);
                         return true;
                       }));
  termtabs->menu.addItem(
      term_file, terminalIcon,
      create_menu_item("New Dimension",
                       [this](mxApp &app, Window *, SDL_Event &) {
                         auto *workspace = createDimension(
                             app, "Terminal", false, true, nullptr,
                             loadTexture(app, "images/terminal-modern.png"));
                         const int index = static_cast<int>(dimensions.size()) - 1;
                         if (!workspace)
                           return true;
                         workspace->setMatrix(app, matrix_texture, false);
                         workspace->matrixOverWallpaper = true;
                         workspace->setStartupWindows([this, &app, workspace] {
                           createTerminalWindow(app, workspace);
                         });
                         if (system_bar) {
                           system_bar->activateDimension(index);
                           system_bar->loadDimension(index);
                         }
                         return true;
                       }));
  termtabs->menu.addItem(
      term_file, terminalIcon,
      create_menu_item("Close Tab",
                       [](mxApp &app, Window *win, SDL_Event &e) -> bool {
                         if (auto *tt = dynamic_cast<TerminalTabs *>(win))
                           tt->closeTab(-1); // -1 = currently active tab
                         return true;
                       }));
  termtabs->menu.addItem(
      term_file,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Matrix Mode",
                       [](mxApp &app, Window *win, SDL_Event &) -> bool {
                         static_cast<TerminalTabs *>(win)->toggleMatrix(app);
                         return true;
                       }));
  termtabs->menu.addItem(term_file, terminalIcon, create_menu_item("Classic",
      [](mxApp &app, Window *win, SDL_Event &) {
        auto &tabs = *static_cast<TerminalTabs *>(win);
        tabs.setClassic(app, !tabs.isClassic());
        return true;
      }));
  termtabs->menu.addItem(
      term_edit,
      termtabs->menu.addIcon(loadTexture(app, "images/clipboard.png")),
      create_menu_item("Copy",
                       [](mxApp &app, Window *win, SDL_Event &e) -> bool {
                         if (auto *tt = dynamic_cast<TerminalTabs *>(win)) {
                           if (tt->hasSelectedText())
                             tt->copySelectionToClipboard();
                           else
                             tt->copyToClipboard();
                         }
                         return true;
                       }));
  termtabs->menu.addItem(
      term_edit,
      termtabs->menu.addIcon(loadTexture(app, "images/glueicon.png")),
      create_menu_item("Paste",
                       [](mxApp &app, Window *win, SDL_Event &e) -> bool {
                         if (auto *tt = dynamic_cast<TerminalTabs *>(win))
                           tt->pasteFromClipboard();
                         return true;
                       }));

  Menu_ID term_dim = termtabs->menu.addHeader(create_header("Font"));
#ifdef MASTERX_LSC
  termtabs->menu.addItem(term_dim, -1, create_menu_item("Set Text Color",
      [](mxApp &, Window *win, SDL_Event &) {
        if (auto *tab = static_cast<TerminalTabs *>(win)->activeTab())
          tab->runScript(desktopInstallRoot() / "examples/masterx/terminal-color.c", {}, false);
        return true;
      }));
#endif
  termtabs->menu.addItem(
      term_dim, termtabs->menu.addIcon(loadTexture(app, "images/terminal-modern.png")),
      create_menu_item("Increase Size",
                       [](mxApp &app, Window *win, SDL_Event &e) -> bool {
                         if (auto *tt = dynamic_cast<TerminalTabs *>(win))
                           tt->adjustFontSize(1);
                         return true;
                       }));
  termtabs->menu.addItem(
      term_dim, termtabs->menu.addIcon(loadTexture(app, "images/terminal-modern.png")),
      create_menu_item("Decrease Size",
                       [](mxApp &app, Window *win, SDL_Event &e) -> bool {
                         if (auto *tt = dynamic_cast<TerminalTabs *>(win))
                           tt->adjustFontSize(-1);
                         return true;
                       }));

  // Effects menu — shader backgrounds for the terminal
  Menu_ID eff_menu = termtabs->menu.addHeader(create_header("Effects"));
  auto makeEffectCallback = [](Terminal::TermEffect fx) {
    return [fx](mxApp &app, Window *win, SDL_Event &e) -> bool {
      if (auto *tt = dynamic_cast<TerminalTabs *>(win))
        tt->setEffect(fx, app);
      return true;
    };
  };
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Off", makeEffectCallback(Terminal::TermEffect::None)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Plasma",
                       makeEffectCallback(Terminal::TermEffect::Plasma)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Vortex",
                       makeEffectCallback(Terminal::TermEffect::Vortex)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item(
          "Chromatic Ripple",
          makeEffectCallback(Terminal::TermEffect::ChromaticRipple)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Neon Grid",
                       makeEffectCallback(Terminal::TermEffect::NeonGrid)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("UFO 3D V2",
                       makeEffectCallback(Terminal::TermEffect::Starfield)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Liquid Wave",
                       makeEffectCallback(Terminal::TermEffect::LiquidWave)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Fractal",
                       makeEffectCallback(Terminal::TermEffect::Fractal)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Acid Spiral",
                       makeEffectCallback(Terminal::TermEffect::AcidSpiral)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Aurora",
                       makeEffectCallback(Terminal::TermEffect::Aurora)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Tunnel",
                       makeEffectCallback(Terminal::TermEffect::Tunnel)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Crystal",
                       makeEffectCallback(Terminal::TermEffect::Crystal)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("UFO 3D",
                       makeEffectCallback(Terminal::TermEffect::Fire)));
  termtabs->menu.addItem(
      eff_menu,
      termtabs->menu.addIcon(loadTexture(app, "images/matrix.icon.png")),
      create_menu_item("Hyperspace",
                       makeEffectCallback(Terminal::TermEffect::Hyperspace)));

  Menu_ID hlp_hte_menu = termtabs->menu.addHeader(create_header("Help"));
  termtabs->menu.addItem(
      hlp_hte_menu, termtabs->menu.addIcon(loadTexture(app, "images/terminal-modern.png")),
      create_menu_item(
          "About", [](mxApp &app, Window *win, SDL_Event &e) -> bool {
            MX_MessageBox::OkMX_MessageBox(
                app, win->dim, "About Terminal",
                "(C) 2026 LostSideDead Software written by Jared Bruni");
            return true;
          }));

  termtabs->setSystemBar(system_bar);
  termtabs->setWallpaper(workspace->wallpaper);
  termtabs->show(true);
  workspace->events.setFocus(termtabs);
  return termtabs;
}

void Dimension::createMasterPieceWindow(mxApp &app, DimensionContainer *piece_cont) {
  auto window = std::make_unique<MasterPiece>(app);
  auto *piece = window.get();
  piece_cont->objects.push_back(std::move(window));
  piece->setSystemBar(system_bar);
  piece_cont->events.addWindow(piece);
  const int windowWidth = app.width * 640 / 1280;
  const int windowHeight = app.height * 480 / 720;
  const int windowPosX = (app.width - windowWidth) / 2;
  const int windowPosY = (app.height - windowHeight) / 2;
  piece->create(piece_cont, "MasterPiece", windowPosX, windowPosY, windowWidth,
                windowHeight);

  Menu_ID pm_gmenu = piece->menu.addHeader(create_header("Game"));
  piece->menu.addItem(
      pm_gmenu,
      piece->menu.addIcon(loadTexture(app, "images/mp_dat/block_red.png")),
      create_menu_item(
          "New Game", [](mxApp &app, Window *win, SDL_Event &e) -> bool {
            MasterPiece *og_piece = dynamic_cast<MasterPiece *>(win);
            og_piece->newGame();
            return true;
          }));
  piece->menu.addItem(
      pm_gmenu,
      piece->menu.addIcon(loadTexture(app, "images/mp_dat/block_yellow.png")),
      create_menu_item(
          "Options", [](mxApp &app, Window *win, SDL_Event &e) -> bool {
            MasterPiece *og_piece = dynamic_cast<MasterPiece *>(win);
            og_piece->setScreen(3);
            MX_MessageBox::OkMX_MessageBox(app, og_piece->dim, "No Options",
                                           "There are no Options at the time");
            return true;
          }));
  piece->menu.addItem(
      pm_gmenu,
      piece->menu.addIcon(loadTexture(app, "images/mp_dat/block_green.png")),
      create_menu_item(
          "Credits", [](mxApp &app, Window *win, SDL_Event &e) -> bool {
            MasterPiece *og_piece = dynamic_cast<MasterPiece *>(win);
            og_piece->setScreen(4);
            return true;
          }));

  Menu_ID hlp_menu = piece->menu.addHeader(create_header("Help"));
  piece->menu.addItem(
      hlp_menu,
      piece->menu.addIcon(loadTexture(app, "images/mp_dat/block_pink.png")),
      create_menu_item(
          "About", [](mxApp &app, Window *win, SDL_Event &e) -> bool {
            MX_MessageBox::OkMX_MessageBox(
                app, win->dim, "About MasterPiece",
                "(C) 2026 LostSideDead Software written by Jared Bruni");
            return true;
          }));

  piece->show(true);
  piece->setIcon(loadTexture(app, "images/mp_dat/block_dblue.png"));
}

void Dimension::createAsteroidsWindow(mxApp &app) {
  auto window = std::make_unique<AsteroidsWindow>(app);
  auto *asteroid_window = window.get();
  asteroid->objects.push_back(std::move(window));
  asteroid_window->setSystemBar(system_bar);
  const int windowWidth = app.width * 640 / 1280;
  const int windowHeight = app.height * 480 / 720;
  const int windowPosX = (app.width - windowWidth) / 2;
  const int windowPosY = (app.height - windowHeight) / 2;
  asteroid_window->create(asteroid, "Asteroids", windowPosX, windowPosY,
                          windowWidth, windowHeight);
  asteroid->events.addWindow(asteroid_window);
  asteroid_window->show(true);
  asteroid_window->setIcon(loadTexture(app, "images/ship.png"));
  Menu_ID m_aster = asteroid_window->menu.addHeader(create_header("Game"));
  asteroid_window->menu.addItem(
      m_aster,
      asteroid_window->menu.addIcon(loadTexture(app, "images/ship.png")),
      create_menu_item("New Game",
                       [](mxApp &app, Window *win, SDL_Event &e) -> bool {
                         AsteroidsWindow *asteroid_win =
                             dynamic_cast<AsteroidsWindow *>(win);
                         asteroid_win->newGame();
                         return true;
                       }));
  Menu_ID hlp_amenu = asteroid_window->menu.addHeader(create_header("Help"));
  asteroid_window->menu.addItem(
      hlp_amenu,
      asteroid_window->menu.addIcon(loadTexture(app, "images/ship.png")),
      create_menu_item(
          "About", [](mxApp &app, Window *win, SDL_Event &e) -> bool {
            MX_MessageBox::OkMX_MessageBox(
                app, win->dim, "About Asteroids",
                "(C) 2026 LostSideDead Software writen by Jared Bruni");
            return true;
          }));
}

void Dimension::createTetrisWindow(mxApp &app) {
  auto window = std::make_unique<TetrisWindow>(app);
  auto *tetris_window = window.get();
  tetris->objects.push_back(std::move(window));
  tetris_window->setSystemBar(system_bar);
  const int windowWidth = app.width * 300 / 1280;
  const int windowHeight = app.height * 630 / 720;
  const int windowPosX = (app.width - windowWidth) / 2;
  tetris_window->create(tetris, "Tetris", windowPosX, 10, windowWidth,
                        windowHeight);
  tetris->events.addWindow(tetris_window);
  tetris_window->show(true);
  tetris_window->setIcon(loadTexture(app, "images/tetrisicon.png"));
  Menu_ID t_ = tetris_window->menu.addHeader(create_header("Game"));
  tetris_window->menu.addItem(
      t_,
      tetris_window->menu.addIcon(loadTexture(app, "images/tetrisicon.png")),
      create_menu_item(
          "New Game", [tetris_window](mxApp &app, Window *win, SDL_Event &e) -> bool {
            MX_MessageBox::OkCancelMX_MessageBox(
                app, win->dim, "New Game?", "Do you wish to start a new game?",
                [tetris_window](mxApp &app, Window *win, int button) -> bool {
                  switch (button) {
                  case 1: {
                    tetris_window->resetGame();
                  } break;
                  }
                  return true;
                });
            return true;
          }));
  Menu_ID hlp_hamenu = tetris_window->menu.addHeader(create_header("Help"));
  tetris_window->menu.addItem(
      hlp_hamenu,
      tetris_window->menu.addIcon(loadTexture(app, "images/tetrisicon.png")),
      create_menu_item(
          "About", [](mxApp &app, Window *win, SDL_Event &e) -> bool {
            MX_MessageBox::OkMX_MessageBox(
                app, win->dim, "About Tetris",
                "(C) 2026 LostSideDead Software written by Jared Bruni");
            return true;
          }));
}

void Dimension::setCurrentDimension(int dim) {
  system_bar->setCurrentDimension(dim);
}

int Dimension::getCurrentDimension() const {
  return system_bar->getCurrentDimension();
}

DimensionContainer *Dimension::currentWorkspace() {
  return static_cast<DimensionContainer *>(getDimension(getCurrentDimension()));
}

void Dimension::closeEmptyDimensions() {
  // Process background dimensions first so the active one cannot return to
  // a dimension whose last window also closed in this batch.
  const auto current = getCurrentDimension();
  const auto closeIfEmpty = [&](int index) {
    if (index <= 0 || index >= static_cast<int>(dimensions.size()))
      return;
    auto *dimension = static_cast<DimensionContainer *>(dimensions[index].get());
    if (dimension && std::exchange(dimension->checkWindowsAfterClose, false) &&
        dimension->isActive() && dimension->events.allHidden()) {
      dimension->restartOnOpen = static_cast<bool>(dimension->createStartupWindows);
      system_bar->closeDimension(index);
    }
  };
  for (int index = 1; index < static_cast<int>(dimensions.size()); ++index) {
    if (index != current)
      closeIfEmpty(index);
  }
  closeIfEmpty(current);
}

void Dimension::removeScriptDimension(int index, int previous) {
  if (index <= 0 || static_cast<size_t>(index) >= dimensions.size() || !dimensions[index])
    return;

  if (getCurrentDimension() == index) {
    const bool canRestore = previous >= 0 && previous != index &&
                            static_cast<size_t>(previous) < dimensions.size() && dimensions[previous];
    system_bar->loadDimension(canRestore ? previous : 0);
  }
  system_bar->deactivateDimension(index);

  // Keep other script dimension handles stable while releasing this workspace.
  dimensions[index].reset();
}

Dimension::~Dimension() {
  if (hand_cursor != nullptr) {
    SDL_FreeCursor(hand_cursor);
  }
  if (reg_cursor != nullptr) {
    SDL_FreeCursor(reg_cursor);
  }
  if (matrix_texture != nullptr) {
    SDL_DestroyTexture(matrix_texture);
  }
  mx::system_out << "MasterX: Releasing Dimensions\n";
}

void Dimension::setRandomWallpapers(mxApp &app, bool enabled) {
  if (app.randomWallpapersEnabled == enabled)
    return;
  app.randomWallpapersEnabled = enabled;
  for (auto &screen : dimensions) {
    if (auto *workspace = dynamic_cast<DimensionContainer *>(screen.get()))
      workspace->swapWallpaper();
  }
  termtabs->setWallpaper(term->wallpaper);
  outgoingWorkspace.reset();
}

void Dimension::randomizeWallpapers(mxApp &app) {
  for (auto &screen : dimensions) {
    if (auto *workspace = dynamic_cast<DimensionContainer *>(screen.get()))
      workspace->randomizeWallpaper(app);
  }
  termtabs->setWallpaper(term->wallpaper);
  outgoingWorkspace.reset();
}

void Dimension::drawDash(mxApp &app) {
  SDL_SetRenderTarget(app.ren, app.tex);
  SDL_RenderCopy(app.ren, dash->wallpaper, nullptr, nullptr);
  drawIcons(app.ren, app.font, app.icon, app.width, app.height);
}

#ifdef MASTERX_DESKTOP_LAUNCHERS
namespace {
std::filesystem::path launcherPath(const std::filesystem::path &base,
                                   const std::string &value) {
  return (base / std::filesystem::path(std::u8string(value.begin(), value.end()))).lexically_normal();
}

#ifdef _WIN32
std::wstring quoteWindowsArgument(const std::wstring &value) {
  std::wstring result = L"\"";
  size_t slashes = 0;
  for (const wchar_t character : value) {
    if (character == L'\\') {
      ++slashes;
      continue;
    }
    if (character == L'\"')
      result.append(slashes * 2 + 1, L'\\');
    else
      result.append(slashes, L'\\');
    result.push_back(character);
    slashes = 0;
  }
  result.append(slashes * 2, L'\\');
  result.push_back(L'\"');
  return result;
}
#endif
}

std::optional<Dimension::Application> Dimension::configuredApplication(
    const ConfigFile &config, const std::string &section) {
  const auto program = config.valueOr(section, "program");
  if (program.empty())
    return std::nullopt;
  const auto root = desktopInstallRoot();
  auto executable = launcherPath(root, program);
#ifndef MASTERX_LSC
  if (executable.extension() == ".c")
    return std::nullopt;
#endif
  const auto dimensionPolicy = config.valueOr(section, "dimension", "new");
  if (dimensionPolicy != "new" && dimensionPolicy != "restore") {
    system_err << "MasterX: invalid dimension policy in launcher [" << section
               << "]: " << dimensionPolicy << '\n';
    return std::nullopt;
  }
  return Application{section, std::move(executable),
                     launcherPath(root, config.valueOr(section, "path", ".")),
                     config.valueOr(section, "runner") == "ls-c",
                     dimensionPolicy == "restore"};
}

void Dimension::loadDesktopApplications(mxApp &app) {
  for (const auto &section : app.config.sections()) {
    auto application = configuredApplication(app.config, section);
    if (!application)
      continue;
    DesktopApplication entry{std::move(*application)};
    const auto icon = app.config.valueOr(section, "icon");
    if (!icon.empty()) {
      const auto path = launcherPath(entry.directory, icon).u8string();
      const std::string filename(path.begin(), path.end());
      const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> surface(
          LoadPNG(filename.c_str()), SDL_FreeSurface);
      if (surface)
        entry.icon.reset(SDL_CreateTextureFromSurface(app.ren, surface.get()));
      if (!entry.icon)
        system_err << "Could not load desktop icon: " << filename << '\n';
    }
    desktopApplications.push_back(std::move(entry));
  }
}

void Dimension::loadLaunchMenu(mxApp &app) {
  for (const auto &entry : desktopApplications) {
    const auto category = app.config.valueOr(entry.name, "category", "programs");
    const Application application = entry;
    system_bar->addLaunchItem(category, entry.name, entry.icon ? entry.icon.get() : app.icon,
        [this, application](mxApp &target) { launchApplication(target, application); });
  }
}

void Dimension::launchApplication(mxApp &app, const Application &application) {
  try {
    if (!std::filesystem::is_regular_file(application.program))
      throw std::runtime_error("The configured program file does not exist.");
    if (!std::filesystem::is_directory(application.directory))
      throw std::runtime_error("The configured resource directory does not exist.");

    if (application.restoreDimension &&
        ((application.program.extension() == ".c" && !application.externalScript) ||
         application.program.extension() == ".mx") &&
        app.scriptDesktop.restore(application.program, *this))
      return;

#ifdef _WIN32
    const auto extension = application.program.extension().native();
    const bool script = _wcsicmp(extension.c_str(), L".c") == 0;
    if (script && !application.externalScript) {
      app.scriptDesktop.launch(application.program, application.directory, application.name);
      return;
    }
    if (_wcsicmp(extension.c_str(), L".mx") == 0) {
      app.scriptDesktop.launch(application.program, application.directory, application.name);
      return;
    }
    if (!script && _wcsicmp(extension.c_str(), L".exe") != 0)
      throw std::runtime_error("The launcher needs a Windows executable or an ls-C .c script.");

    const auto executable = script ? desktopInstallRoot() / "modules/ls-c.exe" : application.program;
    if (script && !std::filesystem::is_regular_file(executable))
      throw std::runtime_error("The bundled ls-c.exe interpreter is missing.");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    SECURITY_ATTRIBUTES pipeSecurity{sizeof(pipeSecurity), nullptr, TRUE};
    HANDLE outputRead = nullptr, outputWrite = nullptr;
    if (!CreatePipe(&outputRead, &outputWrite, &pipeSecurity, 0))
      throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
                              "Create application log pipe");
    if (!SetHandleInformation(outputRead, HANDLE_FLAG_INHERIT, 0)) {
      const auto error = GetLastError();
      CloseHandle(outputRead);
      CloseHandle(outputWrite);
      throw std::system_error(static_cast<int>(error), std::system_category(),
                              "Configure application log pipe");
    }
    HANDLE nullInput = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   &pipeSecurity, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (nullInput == INVALID_HANDLE_VALUE) {
      const auto error = GetLastError();
      CloseHandle(outputRead);
      CloseHandle(outputWrite);
      throw std::system_error(static_cast<int>(error), std::system_category(),
                              "Open application input");
    }
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = nullInput;
    startup.hStdOutput = outputWrite;
    startup.hStdError = outputWrite;
    PROCESS_INFORMATION process{};
    auto command = quoteWindowsArgument(executable.native());
    if (script) {
      command += L" --instructions 0 -r -f ";
      command += quoteWindowsArgument(application.program.native());
      for (const auto &argument : application.arguments) {
        command.push_back(L' ');
        command += quoteWindowsArgument(
            std::filesystem::path(std::u8string(argument.begin(), argument.end())).native());
      }
    }
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr,
                        TRUE, script ? CREATE_NO_WINDOW : 0, nullptr,
                        application.directory.c_str(), &startup, &process)) {
      const auto error = GetLastError();
      CloseHandle(nullInput);
      CloseHandle(outputRead);
      CloseHandle(outputWrite);
      throw std::runtime_error("Windows could not start the executable (error " +
                               std::to_string(error) + ").");
    }
    CloseHandle(nullInput);
    CloseHandle(outputWrite);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    std::thread([outputRead] {
      char buffer[4096];
      DWORD count = 0;
      while (ReadFile(outputRead, buffer, sizeof(buffer), &count, nullptr) && count)
        logProcessOutput(std::string_view(buffer, count));
      CloseHandle(outputRead);
    }).detach();
#else
    const bool script = application.program.extension() == ".c";
#ifdef MASTERX_LSC
    if (script && !application.externalScript) {
      app.scriptDesktop.launch(application.program, application.directory, application.name);
      return;
    }
    if (application.program.extension() == ".mx") {
      app.scriptDesktop.launch(application.program, application.directory, application.name);
      return;
    }
#endif
    const auto executable = script ? desktopInstallRoot() / "modules/ls-c" : application.program;
    if (script && !std::filesystem::is_regular_file(executable))
      throw std::runtime_error("The bundled ls-c interpreter is missing.");
    std::vector<std::string> argumentStorage{executable.string()};
    if (script) {
      argumentStorage.insert(argumentStorage.end(), {"--instructions", "0", "-r", "-f",
                                                     application.program.string()});
      argumentStorage.insert(argumentStorage.end(), application.arguments.begin(),
                             application.arguments.end());
    }
    std::vector<char *> argv;
    argv.reserve(argumentStorage.size() + 1);
    for (auto &argument : argumentStorage)
      argv.push_back(argument.data());
    argv.push_back(nullptr);
    int outputPipe[2];
    if (pipe(outputPipe) != 0)
      throw std::system_error(errno, std::generic_category(), "Create application log pipe");
    (void)fcntl(outputPipe[0], F_SETFD, FD_CLOEXEC);
    (void)fcntl(outputPipe[1], F_SETFD, FD_CLOEXEC);
    posix_spawn_file_actions_t actions;
    int error = posix_spawn_file_actions_init(&actions);
    if (error) {
      close(outputPipe[0]);
      close(outputPipe[1]);
      throw std::system_error(error, std::generic_category(), "Set up desktop launcher");
    }
    error = posix_spawn_file_actions_addchdir_np(&actions, application.directory.c_str());
    if (!error)
      error = posix_spawn_file_actions_adddup2(&actions, outputPipe[1], STDOUT_FILENO);
    if (!error)
      error = posix_spawn_file_actions_adddup2(&actions, outputPipe[1], STDERR_FILENO);
    if (!error)
      error = posix_spawn_file_actions_addclose(&actions, outputPipe[0]);
    if (!error)
      error = posix_spawn_file_actions_addclose(&actions, outputPipe[1]);
    pid_t child = 0;
    if (!error)
      error = posix_spawn(&child, executable.c_str(), &actions, nullptr,
                          argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(outputPipe[1]);
    if (error) {
      close(outputPipe[0]);
      throw std::system_error(error, std::generic_category(), "Start desktop application");
    }
    const int outputRead = outputPipe[0];
    std::thread([outputRead] {
      char buffer[4096];
      ssize_t count = 0;
      while ((count = read(outputRead, buffer, sizeof(buffer))) > 0)
        logProcessOutput(std::string_view(buffer, static_cast<size_t>(count)));
      close(outputRead);
    }).detach();
    desktopChildren.push_back(child);
#endif
  } catch (const std::exception &error) {
    system_err << application.name << ": " << error.what() << '\n';
    MX_MessageBox::OkMX_MessageBox(app, currentWorkspace(), application.name, error.what());
  }
}

void Dimension::launchExternalScript(mxApp &app, const std::filesystem::path &program,
                                     const std::filesystem::path &directory,
                                     std::vector<std::string> arguments) {
  const auto absoluteProgram = std::filesystem::absolute(program).lexically_normal();
  const auto launchDirectory = directory.empty() ? absoluteProgram.parent_path() : directory;
  Application application{absoluteProgram.stem().string(), absoluteProgram, launchDirectory,
                          true, false, std::move(arguments)};
  launchApplication(app, application);
}
#endif

void Dimension::drawIconWithText(bool underline, SDL_Renderer *renderer,
                                 TTF_Font *font, const std::string &name,
                                 SDL_Texture *icon, const SDL_Rect &cell) {
  SDL_Rect iconRect = {cell.x + (cell.w - 64) / 2, cell.y, 64, 64};
  SDL_RenderCopy(renderer, icon, nullptr, &iconRect);
  const SDL_Color white{255, 255, 255, 255};
  if (underline == true) {
    TTF_SetFontStyle(font, TTF_STYLE_UNDERLINE | TTF_STYLE_BOLD);
    cursor_shown = true;
  }

  if (auto *textSurface = mx::blendedText(font, name.c_str(), white)) {
    if (auto *textTexture = SDL_CreateTextureFromSurface(renderer, textSurface)) {
      const auto destination = fitText(*textTexture, {cell.x + 4, cell.y + 64, cell.w - 8,
                                                      cell.h - 64}, true);
      if (destination.w > 0)
        SDL_RenderCopy(renderer, textTexture, nullptr, &destination);
      SDL_DestroyTexture(textTexture);
    }
    SDL_FreeSurface(textSurface);
  }
  TTF_SetFontStyle(font, TTF_STYLE_NORMAL);
}

void Dimension::drawIcons(SDL_Renderer *renderer, TTF_Font *font,
                          SDL_Texture *dicon, int windowW, int windowH) {
  constexpr int left = 12, top = 52;
  const int fontHeight = mx::fontHeight(font);
  const int cellW = std::min(std::max(112, 6 * fontHeight + 10), std::max(72, windowW - left));
  const int cellH = std::max(94, 64 + fontHeight + 12);
  const auto rows = static_cast<size_t>(std::max(1, (windowH - top - 50) / cellH));
  const auto columns = static_cast<size_t>(std::max(1, (windowW - left) / cellW));
#ifdef MASTERX_DESKTOP_LAUNCHERS
  const size_t appCount = desktopApplications.size();
#else
  constexpr size_t appCount = 0;
#endif
  const size_t perPage = rows * columns;
  const size_t total = appCount + std::ranges::count_if(
      dimensions, [](const auto &dimension) {
        const auto *container = static_cast<const DimensionContainer *>(dimension.get());
        return container && container->hasDashboardIcon();
      }) - 1;
  desktopPageCount = std::max<size_t>(1, (total + perPage - 1) / perPage);
  desktopPage = std::min(desktopPage, desktopPageCount - 1);
  const size_t first = desktopPage * perPage;
  const auto place = [&](size_t index) {
    if (index < first || index - first >= perPage)
      return SDL_Rect{};
    const auto slot = index - first;
    return SDL_Rect{left + static_cast<int>(slot / rows) * cellW,
                    top + static_cast<int>(slot % rows) * cellH, cellW, cellH - 4};
  };

#ifdef MASTERX_DESKTOP_LAUNCHERS
  for (size_t i = 0; i < appCount; ++i) {
    auto &application = desktopApplications[i];
    application.hit = place(i);
    if (!application.hit.w)
      continue;
    drawIconWithText(application.hovered, renderer, font, application.name,
                     application.icon ? application.icon.get() : dicon,
                     application.hit);
  }
#endif
  size_t index = appCount;
  for (size_t i = 1; i < dimensions.size(); ++i) {
    auto *con = static_cast<DimensionContainer *>(dimensions[i].get());
    if (!con || !con->hasDashboardIcon())
      continue;
    con->icon_rect = place(index++);
    if (con->icon_rect.w)
      drawIconWithText(con->underline, renderer, font, con->name,
                       con->icon ? con->icon : dicon,
                       con->icon_rect);
  }
}

#ifdef MASTERX_LSC
void Dimension::queueTerminalScript(std::filesystem::path path, std::vector<std::string> arguments,
                                    TerminalScriptReport report, std::filesystem::path directory) {
  const auto terminal = std::find_if(dimensions.begin(), dimensions.end(),
      [this](const auto &entry) { return entry.get() == term; });
  const int index = static_cast<int>(terminal - dimensions.begin());
  terminalScripts.push_back({std::move(path), std::move(arguments), std::move(report), std::move(directory)});
  system_bar->setCurrentDimension(index, /*rotateLeft=*/false);
  system_bar->activateDimension(index);
  if (termtabs->minimized)
    system_bar->restoreWindow(termtabs);
  termtabs->show(true);
  term->events.setFocus(termtabs);
}
#endif

void Dimension::drawWorkspace(mxApp &app, int current) {
  const bool showDashboard = system_bar->empty() && current != 0;
  const int visibleDimension = showDashboard ? 0 : current;
  auto &visible = static_cast<DimensionContainer &>(*dimensions[visibleDimension]);
  const auto now = SDL_GetTicks();
  if (visibleDimension != drawnDimension && workspace) {
    if (app.config.valueOr("desktop", "shader", "default") == "auto") {
      visible.replaceWallpaper(loadTexture(app, "default"), true);
      std::string shaderName;
      visible.setWallpaperShader(buildRandomWallpaperShader(
          *app.ren, utf8Path(getPath(".")), shaderRandom, "default", visible.wallpaper,
          &shaderName), std::move(shaderName));
      if (&visible == term)
        termtabs->setWallpaper(visible.wallpaper);
    }
    const auto &shaderName = visible.getWallpaperShaderName();
    const auto currentShader = shaderName.empty() ? std::string{"(none)"} : shaderName;
    if (currentShader != lastWallpaperShaderLog) {
      mx::system_out << "MasterX: wallpaper shader changed to " << currentShader
                     << " for dimension " << visible.name << "\n";
      lastWallpaperShaderLog = currentShader;
    }
    workspace.swap(outgoingWorkspace);
    rotateLeft = system_bar->rotationLeftOverride().value_or(
        visible.hasBeenPresented && visibleDimension > drawnDimension);
    transitionStart = now;
  }
  drawnDimension = visibleDimension;

  const auto drawCurrent = [&] {
    if (showDashboard)
      drawDash(app);
    else
      visible.draw(app);
    visible.hasBeenPresented = true;
  };
  if (!workspace || workspace->w != app.width || workspace->h != app.height)
    workspace.reset(app.ren->createTarget(app.width, app.height));
  if (!workspace) {
    outgoingWorkspace.reset();
    drawCurrent();
    return;
  }

  // Controls that select their own render target still draw into this workspace.
  {
    struct RestoreFrame {
      mxApp &app;
      SDL_Texture *frame;
      SDL_Color color;
      std::optional<SDL_Rect> clip;
      ~RestoreFrame() {
        app.tex = frame;
        app.ren->setRenderTarget(frame);
        app.ren->setDrawColor(color.r, color.g, color.b, color.a);
        app.ren->setClipRect(clip ? &*clip : nullptr);
      }
    } restore{app, app.tex, app.ren->drawColor(), app.ren->clipRect()};
    app.tex = workspace.get();
    app.ren->setRenderTarget(app.tex);
    app.ren->setClipRect(nullptr);
    app.ren->setDrawColor(0, 0, 0, 255);
    app.ren->clear();
    drawCurrent();
  }

  constexpr TickCount durationMs = 460;
  const auto elapsed = now - transitionStart;
  if (outgoingWorkspace && elapsed < durationMs) {
    const float progress = static_cast<float>(elapsed) / durationMs;
    if (rotateDimensions) {
      app.ren->drawCubeTransition(outgoingWorkspace.get(), workspace.get(), progress, rotateLeft);
    } else {
      SDL_RenderCopy(app.ren, workspace.get(), nullptr, nullptr);
      SDL_SetTextureAlphaMod(outgoingWorkspace.get(), static_cast<Uint8>(255 * (1.0f - progress)));
      SDL_RenderCopy(app.ren, outgoingWorkspace.get(), nullptr, nullptr);
      SDL_SetTextureAlphaMod(outgoingWorkspace.get(), 255);
    }
  } else {
    outgoingWorkspace.reset();
    SDL_RenderCopy(app.ren, workspace.get(), nullptr, nullptr);
  }
}

void Dimension::draw(mxApp &app) {
  closeEmptyDimensions();
#if defined(MASTERX_LSC) && !defined(_WIN32)
  if (wallpaperSelection && wallpaperSelection->wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
    auto selection = std::move(*wallpaperSelection);
    wallpaperSelection.reset();
    try {
      setDashboardWallpaper(app, selection.get());
    } catch (const std::exception &error) {
      MX_MessageBox::OkMX_MessageBox(app, currentWorkspace(), "Set Wallpaper", error.what());
    }
  }
#endif
#if defined(MASTERX_DESKTOP_LAUNCHERS) && !defined(_WIN32)
  std::erase_if(desktopChildren, [](pid_t child) {
    const auto result = waitpid(child, nullptr, WNOHANG);
    return result == child || (result < 0 && errno == ECHILD);
  });
#endif
  cursor_shown = false;
  const int cur = getCurrentDimension();
  const auto *activeDimension = cur >= 0 && cur < static_cast<int>(dimensions.size())
                                    ? dimensions[cur].get() : nullptr;
  if (activeDimension)
    drawWorkspace(app, cur);
#ifdef MASTERX_LSC
  // A script may immediately open its own dimension. Let the Terminal transition finish first.
  if ((!outgoingWorkspace || activeDimension != term) && !terminalScripts.empty()) {
    auto script = std::move(terminalScripts.front());
    terminalScripts.pop_front();
    termtabs->newTab(app);
    termtabs->activeTab()->runScript(script.path, std::move(script.report), true,
                                     std::move(script.arguments), std::move(script.directory));
  }
#endif
  if (cur == 0 && dash->events.allHidden())
    dashboardMenu.draw(app);
  else if (dashboardMenu.menu_active)
    dashboardMenu.hide();
  for (auto &i : objects) {
    i->draw(app);
  }
}

#ifdef MASTERX_LSC
int Dimension::saveWallpaperList(mxApp &app, const std::string &original,
                                 const std::string &updated, const std::string &backgrounds) {
  const auto path = utf8Path(getPath("mx.cfg"));
  const auto current = readTextFile(path);
  if (!current)
    return 0;
  if (*current != original)
    return -1;

  const auto choices = app.config.splitByComma(backgrounds);
  if (choices.empty() || std::ranges::any_of(choices, [](const auto &name) {
        return !name.ends_with(".png") || name.find_first_of("\r\n") != std::string::npos;
      }))
    return -2;

  using TexturePtr = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;
  struct Replacement {
    SDL_Texture **slot;
    TexturePtr texture;
  };
  std::vector<Replacement> replacements;
  std::uniform_int_distribution<size_t> choose(0, choices.size() - 1);
  const auto prepare = [&](SDL_Texture *&slot) {
    const auto filename = getPath(choices[choose(shaderRandom)]);
    const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> image(
        LoadPNG(filename.c_str()), SDL_FreeSurface);
    TexturePtr texture(image ? SDL_CreateTextureFromSurface(app.ren, image.get()) : nullptr,
                       SDL_DestroyTexture);
    if (!texture)
      return false;
    replacements.push_back({&slot, std::move(texture)});
    return true;
  };
  for (const auto &screen : dimensions) {
    auto *workspace = dynamic_cast<DimensionContainer *>(screen.get());
    if (workspace && ((workspace->wallpaperFromPool && !prepare(workspace->wallpaper)) ||
        (workspace->alternateWallpaperFromPool && !prepare(workspace->alternateWallpaper))))
      return -2;
  }

  // Texture creation can take time. Check the snapshot again before replacing the file.
  const auto latest = readTextFile(path);
  if (!latest)
    return 0;
  if (*latest != original)
    return -1;
  if (!replaceTextFile(path, updated))
    return 0;

  app.config.setItem("desktop", "backgrounds", backgrounds);
  for (auto &replacement : replacements)
    SDL_DestroyTexture(std::exchange(*replacement.slot, replacement.texture.release()));
  termtabs->setWallpaper(term->wallpaper);
  outgoingWorkspace.reset();
  return 1;
}

void Dimension::setDashboardWallpaper(mxApp &app, const std::string &filename) {
  if (filename.empty())
    return;
  const auto imagePath = getPath(filename);
  const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> image(LoadPNG(imagePath.c_str()), SDL_FreeSurface);
  if (!image)
    throw std::runtime_error("Could not load the selected PNG image.");
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> background(
      SDL_CreateTextureFromSurface(app.ren, image.get()), SDL_DestroyTexture);
  if (!background)
    throw std::runtime_error("Could not create the wallpaper texture.");
  app.config.saveDesktopSetting("wallpaper", filename);
  dash->replaceWallpaper(background.release());
}
#endif

Screen *Dimension::getDimension() {
  if (dimensions.size() > 0)
    return dimensions[dimensions.size() - 1].get();
  mx::system_err
      << "MasterX System: Trying to access out of bounds dimension.\n";
  return nullptr;
}

Screen *Dimension::getDimension(int index) {
  if (index >= 0 && index < static_cast<int>(dimensions.size()))
    return dimensions[index].get();

  mx::system_err
      << "MasterX System: Trying to access out of bounds dimension.\n";
  return nullptr;
}

bool Dimension::event(mxApp &app, SDL_Event &e) {
  if (e.type == SDL_MOUSEMOTION) {
    // Reset before dispatch so handlers can claim the cursor
    // (window edges -> resize, system bar -> hand/arrow,
    // dashboard icons -> hand/arrow). If no handler claims it,
    // we fall back to the arrow at the end of this function.
    cursor_handled = false;
  }
  if (mx::windowResized(e))
    resizeEvent(e.window.data1, e.window.data2);
  for (auto &i : objects) {
    if (i->event(app, e)) {
      if (getCurrentDimension() != 0 || e.type == SDL_MOUSEBUTTONDOWN)
        dashboardMenu.hide();
      return true;
    }
  }
  const int cur = getCurrentDimension();
  if (cur == 0 && dash->events.allHidden() && dashboardMenu.event(app, e))
    return true;
#ifdef MASTERX_LSC
  if (e.type == SDL_KEYDOWN && mx::eventKey(e) == SDLK_c) {
    const auto modifiers = mx::eventKeyModifiers(e);
    if ((modifiers & KMOD_CTRL) && !(modifiers & (KMOD_ALT | KMOD_GUI | KMOD_SHIFT)) &&
        app.scriptDesktop.interruptTerminalDimension(cur))
      return true;
  }
#endif
  bool handled = false;
  if (cur >= 0 && cur < static_cast<int>(dimensions.size())) {
    handled = dimensions[cur]->event(app, e);
  }
  if (getCurrentDimension() == 0 && !handled && e.type == SDL_MOUSEWHEEL &&
      desktopPageCount > 1) {
    const auto delta = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
    if (delta < 0)
      desktopPage = std::min(desktopPage + 1, desktopPageCount - 1);
    else if (delta > 0 && desktopPage > 0)
      --desktopPage;
    return true;
  }
  if (e.type == SDL_MOUSEMOTION) {
    cursor_x = static_cast<int>(e.motion.x);
    cursor_y = static_cast<int>(e.motion.y);

    if (getCurrentDimension() == 0) {
      bool hovering_icon = false;
      const SDL_Point p{cursor_x, cursor_y};
#ifdef MASTERX_DESKTOP_LAUNCHERS
      const bool overWindow = dash->isVisible() && dash->events.checkWindowClick(p.x, p.y);
      for (auto &application : desktopApplications) {
        application.hovered = !overWindow && SDL_PointInRect(&p, &application.hit);
        hovering_icon |= application.hovered;
      }
#endif
      for (size_t i = 1; i < dimensions.size(); ++i) {
        auto *con = static_cast<DimensionContainer *>(dimensions[i].get());
        if (!con || !con->hasDashboardIcon())
          continue;
        con->underline = SDL_PointInRect(&p, &con->icon_rect);
        hovering_icon |= con->underline;
      }
      // Update the OS cursor based on icon hover. Done from the
      // motion handler (rather than every frame) so it doesn't
      // override the resize cursors set by Window edge hit-tests.
      // Skip this entirely if a higher-priority handler (e.g. the
      // SystemBar's Launch menu) already chose the cursor for this
      // event — otherwise we'd clobber its hand cursor with arrow.
      if (!cursor_handled) {
        SDL_Cursor *desired = hovering_icon ? hand_cursor : reg_cursor;
        if (desired) {
          SDL_SetCursor(desired);
          cursor_handled = true;
        }
      } else if (hovering_icon && hand_cursor) {
        // Still allow hand-over-icon to override an arrow set by
        // a managed zone (rare overlap case).
        SDL_SetCursor(hand_cursor);
      }
    }
  } else if (e.type == SDL_MOUSEBUTTONDOWN &&
             e.button.button == SDL_BUTTON_LEFT) {
    if (getCurrentDimension() == 0) {
      const SDL_Point p{static_cast<int>(e.button.x), static_cast<int>(e.button.y)};
      if (handled || (dash->isVisible() && dash->events.checkWindowClick(p.x, p.y)))
        return true;
#ifdef MASTERX_DESKTOP_LAUNCHERS
      for (const auto &application : desktopApplications) {
        if (SDL_PointInRect(&p, &application.hit)) {
          if (e.button.clicks == 1)
            launchApplication(app, application);
          return true;
        }
      }
#endif
      for (size_t i = 1; i < dimensions.size(); ++i) {
        auto *con = static_cast<DimensionContainer *>(dimensions[i].get());
        if (con && con->hasDashboardIcon() && SDL_PointInRect(&p, &con->icon_rect)) {
          system_bar->loadDimension(static_cast<int>(i));
          return true;
        }
      }
    }
  }
  // Final fallback: if a mouse motion event reached this point and no
  // handler chose a cursor, restore the default arrow. This prevents
  // the resize cursor (set by Window edge hit-tests) from sticking
  // when the mouse leaves the edge over a non-managed area.
  if (e.type == SDL_MOUSEMOTION && !cursor_handled) {
    if (reg_cursor) {
      SDL_SetCursor(reg_cursor);
    } else {
      SDL_SetCursor(SDL_GetDefaultCursor());
    }
    cursor_handled = true;
  }
  return false;
}
} // namespace mx
