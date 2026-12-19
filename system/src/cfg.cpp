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
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace mx {
namespace {
constexpr size_t maxTextBytes = 8 * 1024 * 1024;

std::string trim(std::string_view text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string_view::npos)
    return {};
  return std::string(text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1));
}
}

bool validText(std::string_view text) {
  if (text.size() > maxTextBytes || text.find('\0') != std::string_view::npos)
    return false;
#ifdef _WIN32
  return text.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                                            static_cast<int>(text.size()), nullptr, 0) > 0;
#elif defined(MASTERX_SDL3)
  const char *next = text.data();
  size_t remaining = text.size();
  while (remaining) {
    const auto before = remaining;
    if (SDL_StepUTF8(&next, &remaining) == SDL_INVALID_UNICODE_CODEPOINT &&
        before - remaining != 3)
      return false;
  }
  return true;
#else
  // SDL2 provides the same UTF-8 validation through its encoding converter.
  const auto converter = SDL_iconv_open("UTF-32LE", "UTF-8");
  if (converter == reinterpret_cast<SDL_iconv_t>(-1))
    return false;
  const char *input = text.data();
  size_t remaining = text.size();
  size_t result = 0;
  do {
    char buffer[256];
    char *output = buffer;
    size_t available = sizeof buffer;
    result = SDL_iconv(converter, &input, &remaining, &output, &available);
  } while (result == SDL_ICONV_E2BIG);
  SDL_iconv_close(converter);
  return remaining == 0 && result != SDL_ICONV_ERROR;
#endif
}

std::optional<std::string> readTextFile(const std::filesystem::path &path) {
  std::ifstream stream(path, std::ios::binary | std::ios::ate);
  const auto size = stream.tellg();
  if (size < 0 || size > static_cast<std::streamoff>(maxTextBytes))
    return std::nullopt;
  std::string content(static_cast<size_t>(size), '\0');
  stream.seekg(0);
  if (!stream.read(content.data(), size) || !validText(content))
    return std::nullopt;
  return content;
}

bool replaceTextFile(const std::filesystem::path &path, std::string_view output) {
  if (path.filename().empty() || !validText(output))
    return false;

  // Write beside the destination and replace it only after a successful flush.
#ifdef _WIN32
  static unsigned sequence = 0;
  const auto temp = path.parent_path() / (L".masterx-edit-" +
      std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(++sequence) + L".tmp");
  HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    return false;
  DWORD written = 0;
  const bool complete = WriteFile(file, output.data(), static_cast<DWORD>(output.size()),
                                  &written, nullptr) &&
                        written == output.size() && FlushFileBuffers(file);
  const bool closed = CloseHandle(file) != 0;
  if (!complete || !closed || !MoveFileExW(temp.c_str(), path.c_str(),
                                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    DeleteFileW(temp.c_str());
    return false;
  }
#else
  auto temp = (path.parent_path() / ".masterx-edit-XXXXXX").native();
#ifdef FOR_WASM
  const int file = mkstemp(temp.data());
#else
  const int file = mkostemp(temp.data(), O_CLOEXEC);
#endif
  if (file < 0)
    return false;
  size_t offset = 0;
  while (offset < output.size()) {
    const auto count = write(file, output.data() + offset, output.size() - offset);
    if (count < 0 && errno == EINTR)
      continue;
    if (count <= 0)
      break;
    offset += static_cast<size_t>(count);
  }
  struct stat existing{};
  const bool havePermissions = stat(path.c_str(), &existing) != 0 ||
      fchmod(file, existing.st_mode & 0777) == 0;
  const bool complete = offset == output.size() && havePermissions && fsync(file) == 0;
  const bool closed = close(file) == 0;
  if (!complete || !closed || rename(temp.c_str(), path.c_str()) != 0) {
    unlink(temp.c_str());
    return false;
  }
#endif
  return true;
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
    if (section == "desktop" && key == "font_scale") {
      int percent = 0;
      const auto end = value.data() + value.size();
      const auto parsed = std::from_chars(value.data(), end, percent);
      return parsed.ec == std::errc{} && parsed.ptr == end && percent >= 100 && percent <= 130;
    }
    if (section == "desktop" && (key == "rotate" || key == "wallpaper_shaders" ||
                                 key == "random_wallpapers"))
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
      return value == "off" || value == "default" || value == "auto" ||
             !configuredShaderPaths(path.parent_path(), value).empty();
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
      // Normalize launcher paths before opening them.  A configuration may
      // legitimately refer to ../../assets through an optional examples
      // directory that is not installed in a minimal Linux build; POSIX open
      // otherwise fails before the .. components can be resolved.
      const auto target = (root / std::filesystem::path(
          std::u8string(value.begin(), value.end()))).lexically_normal();
      std::error_code error;
      if (key == "path")
        return std::filesystem::is_directory(target, error) ||
               (section != "app" && section != "desktop");
      if (key == "program")
        return std::filesystem::is_regular_file(target, error) ||
               (section != "app" && section != "desktop");
      const auto file = target.u8string();
      const std::string name(file.begin(), file.end());
      auto *image = LoadPNG(name.c_str());
      if (!image)
        return section != "app" && section != "desktop";
      SDL_FreeSurface(image);
    }
    return true;
  };
  bool restoredFromBackup = false;
  for (const auto &section : backup.sectionNames)
    for (const auto &[key, item] : backup.values.at(section))
      if (!valid(section, key, valueOr(section, key)) && valid(section, key, item.value)) {
        system_err << "MasterX: restored [" << section << "] " << key << " from mx.cfg.bak\n";
        setItem(section, key, item.value);
        restoredFromBackup = true;
      }
  for (const auto &section : sectionNames)
    for (const auto &[key, item] : values.at(section))
      if (!valid(section, key, item.value))
        throw std::runtime_error("Invalid configuration item [" + section + "] " + key +
                                 "; no valid backup value is available");
  filename = f;
  if (restoredFromBackup) {
    // Persist migration/recovery so every startup does not restore the same
    // values from the backup again.  Refresh the backup after writing the
    // repaired configuration so both files remain consistent.
    saveFile(f);
    backupSuccessfulLoad();
  }
}

void ConfigFile::saveDesktopSetting(const std::string &key, const std::string &value) {
  if (filename.empty() || value.find_first_of("\r\n") != std::string::npos)
    throw std::runtime_error("Could not save the setting " + key + " to mx.cfg.");
  const auto path = utf8Path(filename);
  auto config = readTextFile(path);
  if (!config)
    throw std::runtime_error("Could not read mx.cfg.");

  const auto firstBreak = config->find('\n');
  const std::string newline = firstBreak != std::string::npos && firstBreak > 0 &&
      (*config)[firstBreak - 1] == '\r' ? "\r\n" : "\n";
  size_t insertAt = std::string::npos;
  size_t valueStart = std::string::npos;
  size_t valueEnd = 0;
  bool inDesktop = false;
  for (size_t start = config->starts_with("\xef\xbb\xbf") ? 3 : 0; start < config->size();) {
    const auto newlineAt = config->find('\n', start);
    const auto end = newlineAt == std::string::npos ? config->size() : newlineAt;
    const auto contentEnd = end > start && (*config)[end - 1] == '\r' ? end - 1 : end;
    const auto line = std::string_view(*config).substr(start, contentEnd - start);
    const auto trimmed = trim(line);
    if (trimmed.starts_with('[')) {
      inDesktop = trimmed.ends_with(']') &&
          trim(std::string_view(trimmed).substr(1, trimmed.size() - 2)) == "desktop";
      if (inDesktop)
        insertAt = newlineAt == std::string::npos ? end : end + 1;
    } else if (inDesktop && !trimmed.starts_with('#') && !trimmed.starts_with(';')) {
      const auto equals = line.find('=');
      if (equals != std::string::npos && trim(line.substr(0, equals)) == key) {
        const auto first = line.find_first_not_of(" \t", equals + 1);
        valueStart = first == std::string::npos ? contentEnd : start + first;
        valueEnd = contentEnd;
      }
    }
    start = newlineAt == std::string::npos ? end : end + 1;
  }
  if (insertAt == std::string::npos)
    throw std::runtime_error("Could not find the desktop section in mx.cfg.");
  if (valueStart != std::string::npos) {
    config->replace(valueStart, valueEnd - valueStart, value);
  } else {
    const auto prefix = (*config)[insertAt - 1] == '\n' ? "" : newline;
    config->insert(insertAt, prefix + key + '=' + value + newline);
  }
  if (!replaceTextFile(path, *config))
    throw std::runtime_error("Could not save the setting " + key + " to mx.cfg.");
  setItem("desktop", key, value);
  backupSuccessfulLoad();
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
