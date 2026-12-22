/**
 * @file cfg.hpp
 * @brief Declares cfg functionality for the MasterX project.
 */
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

/** @brief Reports whether text is accepted by this control. */
bool validText(std::string_view text);
/** @brief Reads text file. */
std::optional<std::string> readTextFile(const std::filesystem::path &path);
/** @brief Replaces text file for this component. */
bool replaceTextFile(const std::filesystem::path &path, std::string_view text);

/** @brief Represents the item component. */
class Item {
public:
  std::string key, value;
};

/** @brief Reads and writes named application configuration values. */
class ConfigFile {
  std::unordered_map<std::string, std::unordered_map<std::string, Item>> values;
  std::vector<std::string> sectionNames;
  std::string filename;

public:
  /** @brief Constructs the configuration file reader. */
  ConfigFile() = default;
  /** @brief Constructs the configuration file reader. */
  ConfigFile(const std::string &filex);
  /** @brief Releases resources held by the config file object. */
  ~ConfigFile();
  /** @brief Returns the item associated with a lookup key. */
  Item itemAtKey(const std::string &section, const std::string &key);
  /** @brief Returns the stored value or the supplied fallback. */
  std::string valueOr(const std::string &section, const std::string &key,
                      const std::string &defaultValue = {}) const;
  /** @brief Returns the configuration section collection. */
  const std::vector<std::string> &sections() const { return sectionNames; }
  /** @brief Sets item. */
  void setItem(const std::string &section, const std::string &key,
               const std::string value);
  /** @brief Loads file. */
  void loadFile(const std::string &f);
  /** @brief Saves file. */
  void saveFile(const std::string &f2);
  /** @brief Records whether the fallback configuration was loaded successfully. */
  void backupSuccessfulLoad();
  /** @brief Saves desktop setting. */
  void saveDesktopSetting(const std::string &key, const std::string &value);
  /** @brief Splits by comma for this component. */
  std::vector<std::string> splitByComma(const std::string &str);
};
} // namespace mx

#endif
