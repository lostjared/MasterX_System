#pragma once

#include "gl_context.hpp"
#include "runtime_paths.hpp"

#include <algorithm>
#include <fstream>
#include <random>

namespace mx {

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

inline unsigned int buildRandomWallpaperShader(GLContext &renderer,
                                               const std::filesystem::path &assets,
                                               std::mt19937 &random,
                                               const std::string &selection = "default") {
  auto paths = configuredShaderPaths(assets, selection);
  std::shuffle(paths.begin(), paths.end(), random);
  for (const auto &path : paths) {
    const auto source = loadGLSLSource(path);
    if (!source.empty()) {
      // Random mode probes several shaders until one compiles. Failed probes
      // are expected for third-party GLSL variants, so keep their diagnostics
      // out of the persistent application error log.
      if (const auto program = renderer.buildEffectShader(source.c_str(), nullptr, nullptr, false))
        return program;
    }
  }
  return 0;
}

} // namespace mx
