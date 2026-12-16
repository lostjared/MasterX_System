#ifndef CFG_H_X
#define CFG_H_X

#include <filesystem>
#include <fstream>
#include <optional>
#include <string_view>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

namespace mx {

bool validText(std::string_view text);
std::optional<std::string> readTextFile(const std::filesystem::path &path);
bool replaceTextFile(const std::filesystem::path &path, std::string_view text);

class Item {
public:
  std::string key, value;
};

class ConfigFile {
  std::unordered_map<std::string, std::unordered_map<std::string, Item>> values;
  std::vector<std::string> sectionNames;
  std::string filename;

public:
  ConfigFile() = default;
  ConfigFile(const std::string &filex);
  ~ConfigFile();
  Item itemAtKey(const std::string &section, const std::string &key);
  std::string valueOr(const std::string &section, const std::string &key,
                      const std::string &defaultValue = {}) const;
  const std::vector<std::string> &sections() const { return sectionNames; }
  void setItem(const std::string &section, const std::string &key,
               const std::string value);
  void loadFile(const std::string &f);
  void saveFile(const std::string &f2);
  void backupSuccessfulLoad();
  void saveDesktopSetting(const std::string &key, const std::string &value);
  std::vector<std::string> splitByComma(const std::string &str);
};
} // namespace mx

#endif
