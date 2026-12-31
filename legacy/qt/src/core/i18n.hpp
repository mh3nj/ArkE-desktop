#pragma once
#include <map>
#include <string>
#include <vector>

namespace arke {

struct LanguageInfo {
  std::string code;
  std::string native_name;
  std::string short_code;
  bool is_rtl = false;
};

class I18nCatalog {
 public:
  static const std::vector<LanguageInfo>& supported_languages();
  static bool is_rtl(const std::string& code);

  bool load_directory(const std::string& translations_dir);
  bool set_language(const std::string& code);
  const std::string& current_language() const { return current_code_; }
  bool current_is_rtl() const { return is_rtl(current_code_); }

  std::string translate(const std::string& key, const std::map<std::string, std::string>& params = {}) const;

 private:
  std::string current_code_ = "en";
  std::map<std::string, std::map<std::string, std::string>> catalogs_;
};

std::map<std::string, std::string> flatten_locale_json(const std::string& json_text);

} // namespace arke
