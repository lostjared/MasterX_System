#include "cfg.hpp"
#include "tee_stream.hpp"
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
  std::ifstream in{std::filesystem::path(std::u8string(f.begin(), f.end()))};
  if (!in.is_open()) {
    mx::system_err << "MasterX System: Could not open configuration file: " << f
                   << "\n";
    mx::system_err.flush();
    exit(EXIT_FAILURE);
    return;
  }

  values.clear();
  sectionNames.clear();
  std::string line, currentSection;
  while (std::getline(in, line)) {
    line = trim(line);
    if (line.empty() || line[0] == ';' || line[0] == '#') {
      continue;
    }

    if (line.front() == '[' && line.back() == ']') {
      currentSection = trim(std::string_view(line).substr(1, line.size() - 2));
      if (!currentSection.empty() && values.try_emplace(currentSection).second)
        sectionNames.push_back(currentSection);
      continue;
    }

    size_t pos = line.find('=');
    if (pos != std::string::npos && !currentSection.empty()) {
      std::string key = trim(std::string_view(line).substr(0, pos));
      std::string value = trim(std::string_view(line).substr(pos + 1));

      Item item;
      item.key = key;
      item.value = value;

      values[currentSection][key] = item;
    }
  }

  in.close();
}
void ConfigFile::saveFile(const std::string &f2) {
  std::ofstream out(f2);
  if (!out.is_open()) {
    return;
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

ConfigFile::~ConfigFile() { saveFile(filename); }

} // namespace mx
