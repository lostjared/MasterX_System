#pragma once

#include "sdl_compat.hpp"
#include <filesystem>
#include <string_view>

namespace mx {
inline std::filesystem::path utf8Path(std::string_view path) {
  return std::filesystem::path(std::u8string(path.begin(), path.end()));
}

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
