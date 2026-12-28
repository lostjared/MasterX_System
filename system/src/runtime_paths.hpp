/**
 * @file runtime_paths.hpp
 * @brief Declares runtime paths functionality for the MasterX project.
 */
#pragma once

#include "sdl_compat.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string_view>
#include <vector>

namespace mx {
#if defined(MASTERX_MXCMD) && !defined(_WIN32)
// Installed Unix builds share a bin directory with the CLI. Build trees
// keep tools under bin/ beside MasterX. The app launcher handles macOS bundles.
inline void addBundledBinToPath(const std::filesystem::path &directory) {
  if (directory.empty())
    return;
  for (const auto &bin : {directory / "bin", directory}) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(bin / "mxcmd-cli", error))
      continue;
    const char *oldPath = std::getenv("PATH");
    const auto path = bin.string() + ":" + (oldPath && *oldPath ? oldPath : "/usr/bin:/bin");
    if (setenv("PATH", path.c_str(), 1) != 0)
      std::perror("MasterX: failed to add bundled tools to PATH");
    return;
  }
}
#endif

/** @brief Converts a filesystem path to a UTF-8 string. */
inline std::filesystem::path utf8Path(std::string_view path) {
  return std::filesystem::path(std::u8string(path.begin(), path.end()));
}

/** @brief Returns the candidate paths for bundled system shaders. */
inline std::vector<std::filesystem::path> systemShaderPaths(const std::filesystem::path &assets) {
  std::vector<std::filesystem::path> paths;
  for (const auto *directory : {"system_shaders", "../system_shaders"}) {
    std::error_code error;
    for (std::filesystem::directory_iterator it(assets / directory, error), end;
         !error && it != end; it.increment(error)) {
      const auto &path = it->path();
      if (path.extension() == ".glsl" || path.extension() == ".frag") {
        std::error_code status;
        if (it->is_regular_file(status))
          paths.push_back(path);
      }
    }
    if (!paths.empty())
      break;
  }
  return paths;
}

/** @brief Returns shader paths from the current configuration. */
inline std::vector<std::filesystem::path> configuredShaderPaths(
    const std::filesystem::path &assets, const std::string &selection) {
  if (selection == "off")
    return {};
  auto paths = systemShaderPaths(assets);
  if (selection != "default" && selection != "auto") {
    auto relative = utf8Path(selection).lexically_normal();
    if (!relative.empty() && *relative.begin() == "system_shaders")
      relative = relative.lexically_relative("system_shaders");
    std::erase_if(paths, [&](const auto &path) { return relative != path.filename(); });
  }
  return paths;
}

/** @brief Returns the installation directory containing desktop assets. */
inline std::filesystem::path desktopInstallRoot() {
  const auto base = utf8Path(executableDirectory());
#ifdef MASTERX_DATA_FROM_BIN
  std::error_code error;
  if (!std::filesystem::is_regular_file(base / "assets" / "mx.cfg", error))
    return (base / MASTERX_DATA_FROM_BIN).lexically_normal();
#endif
  return base;
}
}
