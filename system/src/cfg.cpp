#include "cfg.hpp"
#include "runtime_paths.hpp"
#include "tee_stream.hpp"
#include "sdl_compat.hpp"
#include "loadpng.hpp"
#include <charconv>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#endif
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace mx {
namespace {
std::string trim(std::string_view text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string_view::npos)
    return {};
  return std::string(text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1));
}
}

void ConfigFile::loadFile(const std::string &f) {
  const auto path = std::filesystem::path(std::u8string(f.begin(), f.end()));
  const bool desktop = path.filename() == "mx.cfg";
  ConfigFile backup;
  if (desktop) {
    const auto backupPath = path.parent_path() / "mx.cfg.bak";
    std::error_code error;
    if (std::filesystem::is_regular_file(backupPath, error))
      backup.loadFile(backupPath.string());
  }
  std::ifstream in(path);
  if (!in && (!desktop || backup.values.empty()))
    throw std::runtime_error("Could not read configuration: " + f);
  values.clear();
  sectionNames.clear();
  std::string line, currentSection;
  while (std::getline(in, line)) {
    line = trim(line);
    if (line.starts_with("﻿"))
      line.erase(0, 3);
    if (line.empty() || line[0] == ';' || line[0] == '#')
      continue;
    if (line.front() == '[') {
      currentSection.clear();
      if (line.back() == ']') {
        currentSection = trim(std::string_view(line).substr(1, line.size() - 2));
        if (!currentSection.empty() && values.try_emplace(currentSection).second)
          sectionNames.push_back(currentSection);
      }
      continue;
    }
    const auto pos = line.find('=');
    if (pos == std::string::npos || currentSection.empty())
      continue;
    const auto key = trim(std::string_view(line).substr(0, pos));
    if (!key.empty())
      setItem(currentSection, key, trim(std::string_view(line).substr(pos + 1)));
  }
  if (!desktop)
    return;

  const auto valid = [&](const std::string &section, const std::string &key, const std::string &value) {
    if (value.empty())
      return false;
    if (section == "desktop" && key == "rotate")
      return value == "on" || value == "off";
    if ((section == "desktop" && key == "resolution") ||
        (section == "terminal" && key == "color")) {
      const bool resolution = key == "resolution";
      std::istringstream parts(value);
      std::string part;
      int count = 0;
      while (std::getline(parts, part, resolution ? 'x' : ',')) {
        part = trim(part);
        int number = 0;
        const auto parsed = std::from_chars(part.data(), part.data() + part.size(), number);
        if (parsed.ec != std::errc{} || parsed.ptr != part.data() + part.size() ||
            number < (resolution ? 1 : 0) || number > (resolution ? 16384 : 255))
          return false;
        ++count;
      }
      return !value.ends_with(resolution ? 'x' : ',') && count == (resolution ? 2 : 3);
    }
    if (section == "fonts") {
      const auto file = (path.parent_path() / std::filesystem::path(std::u8string(value.begin(), value.end()))).u8string();
      const std::string name(file.begin(), file.end());
      auto *font = mx::openFont(name.c_str(), 14);
      if (!font)
        return false;
      TTF_CloseFont(font);
      return true;
    }
    const bool appearance = section != "fonts" && section != "app";
    if (appearance && key == "shader")
      return value == "off" || value == "default" || !configuredShaderPaths(path.parent_path(), value).empty();
    if (appearance && key == "wallpaper" && value == "default")
      return true;
    if ((appearance && key == "wallpaper") || (section == "desktop" && key == "backgrounds")) {
      for (const auto &name : splitByComma(value)) {
        const auto file = (path.parent_path() / std::filesystem::path(std::u8string(name.begin(), name.end()))).u8string();
        const std::string filename(file.begin(), file.end());
        auto *image = name.ends_with(".bmp") ? SDL_LoadBMP(filename.c_str()) : LoadPNG(filename.c_str());
        if (!image)
          return false;
        SDL_FreeSurface(image);
      }
      return true;
    }
    if (key == "program" || key == "path" || key == "icon") {
      auto root = path.parent_path().parent_path();
      if (key == "icon") {
        const auto directory = valueOr(section, "path", backup.valueOr(section, "path", "."));
        root /= std::filesystem::path(std::u8string(directory.begin(), directory.end()));
      }
      const auto target = root / std::filesystem::path(std::u8string(value.begin(), value.end()));
      std::error_code error;
      if (key == "path")
        return std::filesystem::is_directory(target, error);
      if (key == "program")
        return std::filesystem::is_regular_file(target, error);
      const auto file = target.u8string();
      const std::string name(file.begin(), file.end());
      auto *image = LoadPNG(name.c_str());
      if (!image)
        return false;
      SDL_FreeSurface(image);
    }
    return true;
  };
  for (const auto &section : backup.sectionNames)
    for (const auto &[key, item] : backup.values.at(section))
      if (!valid(section, key, valueOr(section, key)) && valid(section, key, item.value)) {
        system_err << "MasterX: restored [" << section << "] " << key << " from mx.cfg.bak\n";
        setItem(section, key, item.value);
      }
  for (const auto &section : sectionNames)
    for (const auto &[key, item] : values.at(section))
      if (!valid(section, key, item.value))
        throw std::runtime_error("Invalid configuration item [" + section + "] " + key +
                                 "; no valid backup value is available");
  filename = f;
}

void ConfigFile::backupSuccessfulLoad() {
  if (filename.empty())
    return;
  const auto path = std::filesystem::path(std::u8string(filename.begin(), filename.end()));
  const auto temporary = path.parent_path() / "mx.cfg.bak.tmp";
  const auto backup = path.parent_path() / "mx.cfg.bak";
  try {
    saveFile(temporary.string());
  } catch (const std::exception &error) {
    system_err << error.what() << std::endl;
    return;
  }
  std::error_code error;
#ifdef _WIN32
  if (!MoveFileExW(temporary.c_str(), backup.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    system_err << "MasterX: could not update mx.cfg.bak\n";
#else
  std::filesystem::rename(temporary, backup, error);
  if (error)
    system_err << "MasterX: could not update mx.cfg.bak: " << error.message() << '\n';
#endif
}
void ConfigFile::saveFile(const std::string &f2) {
  std::ofstream out(f2);
  if (!out.is_open()) {
    throw std::runtime_error("Could not write configuration: " + f2);
  }

  for (const auto &section : sectionNames) {
    out << "[" << section << "]\n";

    std::vector<std::string> keys;
    for (const auto &pair : values[section]) {
      keys.push_back(pair.first);
    }
    std::sort(keys.begin(), keys.end());

    for (const auto &key : keys) {
      out << key << "=" << values[section][key].value << "\n";
    }

    out << "\n";
  }

  out.close();
  if (!out)
    throw std::runtime_error("Could not write configuration: " + f2);
}

Item ConfigFile::itemAtKey(const std::string &section, const std::string &key) {
  if (values[section].find(key) == values[section].end()) {
    mx::system_err << "MasterX System Error: Could not find Key: " << key
                   << " in config file.\n";
    ;
    mx::system_err.flush();
    exit(EXIT_FAILURE);
  }
  return values[section][key];
}

void ConfigFile::setItem(const std::string &section, const std::string &key,
                         const std::string value) {
  auto [entry, inserted] = values.try_emplace(section);
  if (inserted)
    sectionNames.push_back(section);
  entry->second[key] = {key, value};
}

std::string ConfigFile::valueOr(const std::string &section, const std::string &key,
                                const std::string &defaultValue) const {
  const auto group = values.find(section);
  if (group != values.end()) {
    const auto item = group->second.find(key);
    if (item != group->second.end())
      return item->second.value;
  }
  return defaultValue;
}

std::vector<std::string> ConfigFile::splitByComma(const std::string &str) {
  std::vector<std::string> result;
  size_t start = 0, end = 0;

  while ((end = str.find(',', start)) != std::string::npos) {
    result.push_back(str.substr(start, end - start));
    start = end + 1;
  }

  result.push_back(str.substr(start));

  return result;
}

ConfigFile::ConfigFile(const std::string &filex) { loadFile(filex); }

ConfigFile::~ConfigFile() = default;

} // namespace mx
