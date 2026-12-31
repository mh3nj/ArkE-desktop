#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace arke {

enum class ThemeVariant { Dark, Light };

struct ThemeConfig {
  std::string id;
  std::string family;
  std::string name;
  ThemeVariant variant = ThemeVariant::Dark;
  std::string bg;
  std::string bg2;
  std::string fg;
  std::string fg_muted;
  std::string accent;
  std::string line;
  bool is_custom = false;
  bool is_edited = false;
};

class ThemeManager {
 public:
  ThemeManager();

  static const std::vector<ThemeConfig>& presets();
  static std::string normalize_hex(const std::string& hex, const std::string& fallback = "#0f0b0c");
  static bool is_preset_id(const std::string& id);

  std::vector<ThemeConfig> all_themes() const;
  ThemeConfig active_theme() const;
  const std::string& active_id() const { return active_id_; }
  const std::string& saved_id() const { return saved_id_; }

  void apply_preview(const ThemeConfig& theme);
  void save_theme(const ThemeConfig& theme);
  void apply_and_save(const ThemeConfig& theme);
  ThemeConfig create_custom_theme(const std::string& name, ThemeVariant variant, const ThemeConfig* seed = nullptr);
  ThemeConfig duplicate_theme(const ThemeConfig& source);
  bool delete_custom_theme(const std::string& id);
  bool reset_preset(const std::string& id);

  bool save_to_file(const std::string& path) const;
  bool load_from_file(const std::string& path);

 private:
  void upsert_in_memory(const ThemeConfig& theme);

  std::string active_id_ = "anar-dark";
  std::string saved_id_ = "anar-dark";
  std::map<std::string, ThemeConfig> overrides_;
  std::vector<ThemeConfig> custom_themes_;
};

} // namespace arke
