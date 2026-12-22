/**
 * @file wallpaper_shader.hpp
 * @brief Declares wallpaper shader functionality for the MasterX project.
 */
#pragma once

#include "gl_context.hpp"
#include "runtime_paths.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <random>

namespace mx {

/** @brief Loads glslsource. */
inline std::string loadGLSLSource(const std::filesystem::path &path) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  const auto size = file.tellg();
  if (size <= 0 || size > 1024 * 1024)
    return {};
  std::string source(static_cast<size_t>(size), '\0');
  file.seekg(0);
  if (!file.read(source.data(), static_cast<std::streamsize>(source.size())) ||
      source.find('\0') != std::string::npos)
    return {};
  if (source.starts_with("\xef\xbb\xbf"))
    source.erase(0, 3);
  return source;
}

/** @brief Reports whether this action changes the wallpaper. */
inline bool changesWallpaper(GLContext &renderer, Texture *wallpaper,
                             unsigned int program) {
  if (!wallpaper)
    return true;

  // Use the same texture and render size for a pass-through reference. This
  // catches shaders which compile successfully but leave the wallpaper
  // unchanged, including shaders whose coordinate math collapses to vUV.
  constexpr auto passthrough = R"glsl(
#ifdef GL_ES
precision mediump float;
#endif
varying vec2 vUV;
uniform sampler2D uTex;
void main() { gl_FragColor = texture2D(uTex, vUV); }
)glsl";
  const auto referenceProgram = renderer.buildEffectShader(passthrough, nullptr, nullptr, false);
  if (!referenceProgram)
    return true;

  constexpr int size = 48;
  std::array<Uint8, size * size * 4> reference{};
  std::array<Uint8, size * size * 4> output{};
  const bool captured = renderer.captureEffect(wallpaper, referenceProgram, 0.73f, size, size,
                                               reference) &&
                        renderer.captureEffect(wallpaper, program, 0.73f, size, size, output);
  GLContext::deleteEffectShader(referenceProgram);
  if (!captured)
    return true;

  uint64_t difference = 0;
  for (size_t i = 0; i < output.size(); i += 4)
    for (size_t channel = 0; channel < 3; ++channel)
      difference += static_cast<uint64_t>(std::abs(static_cast<int>(output[i + channel]) -
                                                   static_cast<int>(reference[i + channel])));
  return difference >= static_cast<uint64_t>(size * size * 3);
}

/** @brief Builds random wallpaper shader. */
inline unsigned int buildRandomWallpaperShader(GLContext &renderer,
                                               const std::filesystem::path &assets,
                                               std::mt19937 &random,
                                               const std::string &selection = "default",
                                               Texture *wallpaper = nullptr,
                                               std::string *selectedPath = nullptr) {
  if (selectedPath)
    selectedPath->clear();
  auto paths = configuredShaderPaths(assets, selection);
  std::shuffle(paths.begin(), paths.end(), random);
  for (const auto &path : paths) {
    const auto source = loadGLSLSource(path);
    if (!source.empty()) {
      // Random mode probes several shaders until one compiles. Failed probes
      // are expected for third-party GLSL variants, so keep their diagnostics
      // out of the persistent application error log.
      if (const auto program = renderer.buildEffectShader(source.c_str(), nullptr, nullptr, false)) {
        if (changesWallpaper(renderer, wallpaper, program)) {
          if (selectedPath) {
            const auto filename = path.filename().u8string();
            selectedPath->assign(filename.begin(), filename.end());
          }
          return program;
        }
        GLContext::deleteEffectShader(program);
      }
    }
  }
  return 0;
}

} // namespace mx
