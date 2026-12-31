#include "i18n.hpp"
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace arke {

const std::vector<LanguageInfo>& I18nCatalog::supported_languages() {
  static const std::vector<LanguageInfo> kLangs = {
      {"en", "English", "EN", false},
      {"fa", "فارسی", "FA", true},
      {"de", "Deutsch", "DE", false},
      {"ar", "العربية", "AR", true},
      {"tr", "Türkçe", "TR", false},
      {"ja", "日本語", "JA", false},
      {"ko", "한국어", "KO", false},
      {"zh", "中文", "ZH", false},
      {"hi", "हिन्दी", "HI", false},
  };
  return kLangs;
}

bool I18nCatalog::is_rtl(const std::string& code) {
  return code == "fa" || code == "ar";
}

namespace {
class JsonFlattener {
 public:
  explicit JsonFlattener(const std::string& s) : s_(s) {}

  std::map<std::string, std::string> parse() {
    skip_ws();
    if (pos_ < s_.size() && s_[pos_] == '{') {
      parse_object("");
    }
    return out_;
  }

 private:
  const std::string& s_;
  size_t pos_ = 0;
  std::map<std::string, std::string> out_;

  void skip_ws() {
    while (pos_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[pos_]))) {
      ++pos_;
    }
  }

  std::string parse_string() {
    std::string res;
    if (pos_ >= s_.size() || s_[pos_] != '"') return res;
    ++pos_;
    while (pos_ < s_.size()) {
      char c = s_[pos_++];
      if (c == '"') break;
      if (c == '\\' && pos_ < s_.size()) {
        char esc = s_[pos_++];
        switch (esc) {
          case 'n': res.push_back('\n'); break;
          case 't': res.push_back('\t'); break;
          case 'r': res.push_back('\r'); break;
          case '\\': res.push_back('\\'); break;
          case '"': res.push_back('"'); break;
          case '/': res.push_back('/'); break;
          default: res.push_back(esc); break;
        }
      } else {
        res.push_back(c);
      }
    }
    return res;
  }

  void skip_other_value() {
    while (pos_ < s_.size() && s_[pos_] != ',' && s_[pos_] != '}' && s_[pos_] != ']') {
      ++pos_;
    }
  }

  void parse_object(const std::string& prefix) {
    ++pos_; // '{'
    while (pos_ < s_.size()) {
      skip_ws();
      if (pos_ < s_.size() && s_[pos_] == '}') {
        ++pos_;
        return;
      }
      std::string key = parse_string();
      skip_ws();
      if (pos_ < s_.size() && s_[pos_] == ':') ++pos_;
      skip_ws();
      std::string full_key = prefix.empty() ? key : (prefix + "." + key);
      if (pos_ < s_.size() && s_[pos_] == '{') {
        parse_object(full_key);
      } else if (pos_ < s_.size() && s_[pos_] == '"') {
        out_[full_key] = parse_string();
      } else {
        skip_other_value();
      }
      skip_ws();
      if (pos_ < s_.size() && s_[pos_] == ',') {
        ++pos_;
      }
    }
  }
};
} // namespace

std::map<std::string, std::string> flatten_locale_json(const std::string& json_text) {
  JsonFlattener parser(json_text);
  return parser.parse();
}

bool I18nCatalog::load_directory(const std::string& translations_dir) {
  bool any = false;
  for (const auto& lang : supported_languages()) {
    const auto p = std::filesystem::path(translations_dir) / (lang.code + ".json");
    std::ifstream in(p);
    if (!in.is_open()) continue;
    std::ostringstream ss;
    ss << in.rdbuf();
    catalogs_[lang.code] = flatten_locale_json(ss.str());
    any = true;
  }
  return any;
}

bool I18nCatalog::set_language(const std::string& code) {
  for (const auto& l : supported_languages()) {
    if (l.code == code) {
      current_code_ = code;
      return true;
    }
  }
  return false;
}

std::string I18nCatalog::translate(const std::string& key, const std::map<std::string, std::string>& params) const {
  std::string result = key;
  auto cat_it = catalogs_.find(current_code_);
  if (cat_it != catalogs_.end()) {
    auto key_it = cat_it->second.find(key);
    if (key_it != cat_it->second.end()) {
      result = key_it->second;
    }
  }
  if (result == key) {
    auto en_it = catalogs_.find("en");
    if (en_it != catalogs_.end()) {
      auto key_it = en_it->second.find(key);
      if (key_it != en_it->second.end()) {
        result = key_it->second;
      }
    }
  }
  for (const auto& [pk, pv] : params) {
    const std::string token = "{{" + pk + "}}";
    size_t pos = 0;
    while ((pos = result.find(token, pos)) != std::string::npos) {
      result.replace(pos, token.size(), pv);
      pos += pv.size();
    }
  }
  return result;
}

} // namespace arke
