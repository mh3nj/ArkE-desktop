#include "themes.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <sstream>

namespace arke {

const std::vector<ThemeConfig>& ThemeManager::presets() {
  static const std::vector<ThemeConfig> kPresets = {
      {"anar-dark", "Anar", "Anar Dark", ThemeVariant::Dark, "#0f0b0c", "#161012", "#f4edea", "#9e928e", "#d94f4f", "#281c20", false, false},
      {"anar-light", "Anar", "Anar Light", ThemeVariant::Light, "#fbf7f6", "#f2ece9", "#231916", "#7c6d67", "#c23b3b", "#e4d8d4", false, false},
      {"baran-dark", "Baran", "Baran Dark", ThemeVariant::Dark, "#0b0e14", "#111620", "#eaeff8", "#8b96aa", "#4a8bc2", "#1a2436", false, false},
      {"baran-light", "Baran", "Baran Light", ThemeVariant::Light, "#f5f8fc", "#ebf1f8", "#161f2e", "#64758f", "#2b6cb0", "#d6e2ee", false, false},
      {"ember-dark", "Ember", "Ember Dark", ThemeVariant::Dark, "#120d0b", "#1c1411", "#f7f0ed", "#a3948f", "#e07a38", "#2e201b", false, false},
      {"ember-light", "Ember", "Ember Light", ThemeVariant::Light, "#fcf8f5", "#f4ece5", "#2b1c16", "#856f64", "#c45c1a", "#ebdcd3", false, false},
      {"firouzeh-dark", "Firouzeh", "Firouzeh Dark", ThemeVariant::Dark, "#0a1210", "#0f1c18", "#e8f4f1", "#809e96", "#2ea88e", "#172d27", false, false},
      {"firouzeh-light", "Firouzeh", "Firouzeh Light", ThemeVariant::Light, "#f2faf8", "#e4f4f0", "#102621", "#5d8579", "#1f826c", "#cbebe3", false, false},
      {"harbor-dark", "Harbor", "Harbor Dark", ThemeVariant::Dark, "#0c0f12", "#13181d", "#ebeff4", "#8b96a5", "#5c85b5", "#1d2733", false, false},
      {"harbor-light", "Harbor", "Harbor Light", ThemeVariant::Light, "#f4f7fa", "#e9eff4", "#17222c", "#68798e", "#3b679e", "#d4e1ed", false, false},
      {"heather-dark", "Heather", "Heather Dark", ThemeVariant::Dark, "#100f14", "#17161e", "#f0eef6", "#9490a6", "#8a7ab8", "#252331", false, false},
      {"heather-light", "Heather", "Heather Light", ThemeVariant::Light, "#f7f6fc", "#f0edf8", "#201c2c", "#746c8e", "#6d57a3", "#e2ddf2", false, false},
      {"kahroba-dark", "Kahroba", "Kahroba Dark", ThemeVariant::Dark, "#12110a", "#1c1a10", "#f7f5ed", "#a39f8f", "#d9ab36", "#2e2a1b", false, false},
      {"kahroba-light", "Kahroba", "Kahroba Light", ThemeVariant::Light, "#fcfbf5", "#f5f2e8", "#2b2616", "#857c64", "#b89025", "#ece5d3", false, false},
      {"linen-dark", "Linen", "Linen Dark", ThemeVariant::Dark, "#111111", "#191919", "#f3f2ee", "#9a9893", "#b5a48c", "#262625", false, false},
      {"linen-light", "Linen", "Linen Light", ThemeVariant::Light, "#f8f7f4", "#f0eee7", "#242320", "#7a776e", "#8c775b", "#e2ded5", false, false},
      {"moss-dark", "Moss", "Moss Dark", ThemeVariant::Dark, "#0b120c", "#111b13", "#ecf4ed", "#8b9e8e", "#639e6b", "#1a2d1e", false, false},
      {"moss-light", "Moss", "Moss Light", ThemeVariant::Light, "#f4faf5", "#e8f4ea", "#142416", "#5e8263", "#46804e", "#d2ead5", false, false},
      {"nilofar-dark", "Nilofar", "Nilofar Dark", ThemeVariant::Dark, "#0f0e14", "#16151e", "#f2eef6", "#9590a6", "#9b6bc2", "#262433", false, false},
      {"nilofar-light", "Nilofar", "Nilofar Light", ThemeVariant::Light, "#f8f6fc", "#f2edf8", "#242033", "#786e96", "#844ab3", "#e3daf2", false, false},
      {"quartz-dark", "Quartz", "Quartz Dark", ThemeVariant::Dark, "#111013", "#19171c", "#f3f0f5", "#9a949e", "#a87ab5", "#28242e", false, false},
      {"quartz-light", "Quartz", "Quartz Light", ThemeVariant::Light, "#f8f7f9", "#f2eff5", "#252029", "#7d7482", "#9158a1", "#e4dce8", false, false},
      {"sepehr-dark", "Sepehr", "Sepehr Dark", ThemeVariant::Dark, "#0a0d14", "#101520", "#eaf0f8", "#8b97a8", "#3b82c4", "#1a2436", false, false},
      {"sepehr-light", "Sepehr", "Sepehr Light", ThemeVariant::Light, "#f4f8fc", "#ebeff8", "#16202e", "#68788f", "#2566ab", "#d4e1ed", false, false},
      {"setareh-dark", "Setareh", "Setareh Dark", ThemeVariant::Dark, "#13110a", "#1d1a10", "#f7f6ed", "#a3a08f", "#e0c341", "#2e2a1b", false, false},
      {"setareh-light", "Setareh", "Setareh Light", ThemeVariant::Light, "#fcfbf5", "#f5f3e8", "#2b2816", "#858064", "#c4a625", "#ece7d3", false, false},
      {"simorgh-dark", "Simorgh", "Simorgh Dark", ThemeVariant::Dark, "#120f0d", "#1c1714", "#f7f2ed", "#a39891", "#d9733d", "#2e2520", false, false},
      {"simorgh-light", "Simorgh", "Simorgh Light", ThemeVariant::Light, "#fcf9f5", "#f4ede7", "#2b231d", "#85756a", "#bd5824", "#ebdcd2", false, false},
      {"yasi-dark", "Yasi", "Yasi Dark", ThemeVariant::Dark, "#101114", "#17191f", "#eef0f5", "#9297a3", "#7a8fb8", "#252a36", false, false},
      {"yasi-light", "Yasi", "Yasi Light", ThemeVariant::Light, "#f6f7fa", "#edf0f5", "#1c202b", "#6e778a", "#5c74a3", "#d8e1ed", false, false},
      {"zafaran-dark", "Zafaran", "Zafaran Dark", ThemeVariant::Dark, "#131109", "#1d1a0e", "#f7f6ed", "#a3a08f", "#e0b131", "#2e2a18", false, false},
      {"zafaran-light", "Zafaran", "Zafaran Light", ThemeVariant::Light, "#fcfbf4", "#f5f3e7", "#2b2815", "#858063", "#c4971d", "#ece7d0", false, false},
      {"zeytoon-dark", "Zeytoon", "Zeytoon Dark", ThemeVariant::Dark, "#0f120a", "#161c0f", "#f2f7ec", "#95a38f", "#8ab83b", "#262e19", false, false},
      {"zeytoon-light", "Zeytoon", "Zeytoon Light", ThemeVariant::Light, "#f8fcf4", "#f0f8e7", "#202b15", "#738f63", "#729e28", "#e2f0d0", false, false},
  };
  return kPresets;
}

ThemeManager::ThemeManager() = default;

std::string ThemeManager::normalize_hex(const std::string& hex, const std::string& fallback) {
  std::string s = hex;
  s.erase(std::remove_if(s.begin(), s.end(), ::isspace), s.end());
  if (!s.empty() && s.front() != '#') {
    s.insert(s.begin(), '#');
  }
  if (s.size() != 7) return fallback;
  for (size_t i = 1; i < s.size(); ++i) {
    if (!std::isxdigit(static_cast<unsigned char>(s[i]))) return fallback;
    s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
  }
  return s;
}

bool ThemeManager::is_preset_id(const std::string& id) {
  for (const auto& p : presets()) {
    if (p.id == id) return true;
  }
  return false;
}

std::vector<ThemeConfig> ThemeManager::all_themes() const {
  std::vector<ThemeConfig> out;
  out.reserve(presets().size() + custom_themes_.size());
  for (const auto& p : presets()) {
    auto it = overrides_.find(p.id);
    out.push_back(it != overrides_.end() ? it->second : p);
  }
  for (const auto& c : custom_themes_) {
    out.push_back(c);
  }
  return out;
}

ThemeConfig ThemeManager::active_theme() const {
  auto list = all_themes();
  for (const auto& t : list) {
    if (t.id == active_id_) return t;
  }
  return list.front();
}

void ThemeManager::upsert_in_memory(const ThemeConfig& theme) {
  ThemeConfig clean = theme;
  clean.bg = normalize_hex(clean.bg, "#0f0b0c");
  clean.bg2 = normalize_hex(clean.bg2, "#161012");
  clean.fg = normalize_hex(clean.fg, "#f4edea");
  clean.fg_muted = normalize_hex(clean.fg_muted, "#9e928e");
  clean.accent = normalize_hex(clean.accent, "#d94f4f");
  clean.line = normalize_hex(clean.line, "#281c20");

  if (is_preset_id(clean.id)) {
    clean.is_custom = false;
    clean.is_edited = true;
    overrides_[clean.id] = clean;
    return;
  }
  clean.is_custom = true;
  for (auto& c : custom_themes_) {
    if (c.id == clean.id) {
      c = clean;
      return;
    }
  }
  custom_themes_.push_back(clean);
}

void ThemeManager::apply_preview(const ThemeConfig& theme) {
  upsert_in_memory(theme);
  active_id_ = theme.id;
}

void ThemeManager::save_theme(const ThemeConfig& theme) {
  upsert_in_memory(theme);
}

void ThemeManager::apply_and_save(const ThemeConfig& theme) {
  upsert_in_memory(theme);
  active_id_ = theme.id;
  saved_id_ = theme.id;
}

ThemeConfig ThemeManager::create_custom_theme(const std::string& name, ThemeVariant variant, const ThemeConfig* seed) {
  const auto base = seed ? *seed : active_theme();
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  ThemeConfig created = base;
  created.id = "custom-" + std::to_string(now) + "-" + std::to_string(custom_themes_.size() + 1);
  created.family = "Custom";
  created.name = name.empty() ? "Custom Theme" : name;
  created.variant = variant;
  created.is_custom = true;
  created.is_edited = false;
  custom_themes_.push_back(created);
  return created;
}

ThemeConfig ThemeManager::duplicate_theme(const ThemeConfig& source) {
  return create_custom_theme(source.name + " Copy", source.variant, &source);
}

bool ThemeManager::delete_custom_theme(const std::string& id) {
  auto it = std::remove_if(custom_themes_.begin(), custom_themes_.end(),
                           [&](const ThemeConfig& t) { return t.id == id; });
  if (it == custom_themes_.end()) return false;
  custom_themes_.erase(it, custom_themes_.end());
  if (active_id_ == id) active_id_ = presets().front().id;
  if (saved_id_ == id) saved_id_ = presets().front().id;
  return true;
}

bool ThemeManager::reset_preset(const std::string& id) {
  return overrides_.erase(id) > 0;
}

namespace {
std::string sanitize_field(std::string v) {
  std::replace(v.begin(), v.end(), '|', ' ');
  std::replace(v.begin(), v.end(), '\n', ' ');
  return v;
}
} // namespace

bool ThemeManager::save_to_file(const std::string& path) const {
  std::ofstream out(path, std::ios::trunc);
  if (!out.is_open()) return false;
  out << "SAVED_ID|" << sanitize_field(saved_id_) << "\n";
  for (const auto& [k, t] : overrides_) {
    out << "OVERRIDE|" << sanitize_field(t.id) << "|" << sanitize_field(t.family) << "|"
        << sanitize_field(t.name) << "|" << (t.variant == ThemeVariant::Light ? "light" : "dark")
        << "|" << t.bg << "|" << t.bg2 << "|" << t.fg << "|" << t.fg_muted
        << "|" << t.accent << "|" << t.line << "\n";
  }
  for (const auto& t : custom_themes_) {
    out << "CUSTOM|" << sanitize_field(t.id) << "|" << sanitize_field(t.family) << "|"
        << sanitize_field(t.name) << "|" << (t.variant == ThemeVariant::Light ? "light" : "dark")
        << "|" << t.bg << "|" << t.bg2 << "|" << t.fg << "|" << t.fg_muted
        << "|" << t.accent << "|" << t.line << "\n";
  }
  return true;
}

bool ThemeManager::load_from_file(const std::string& path) {
  std::ifstream in(path);
  if (!in.is_open()) return false;
  overrides_.clear();
  custom_themes_.clear();
  std::string line;
  while (std::getline(in, line)) {
    std::stringstream ss(line);
    std::vector<std::string> parts;
    std::string item;
    while (std::getline(ss, item, '|')) {
      parts.push_back(item);
    }
    if (parts.size() >= 2 && parts[0] == "SAVED_ID") {
      saved_id_ = parts[1];
      active_id_ = parts[1];
    } else if (parts.size() >= 11 && (parts[0] == "OVERRIDE" || parts[0] == "CUSTOM")) {
      ThemeConfig cfg;
      cfg.id = parts[1];
      cfg.family = parts[2];
      cfg.name = parts[3];
      cfg.variant = (parts[4] == "light") ? ThemeVariant::Light : ThemeVariant::Dark;
      cfg.bg = parts[5];
      cfg.bg2 = parts[6];
      cfg.fg = parts[7];
      cfg.fg_muted = parts[8];
      cfg.accent = parts[9];
      cfg.line = parts[10];
      if (parts[0] == "OVERRIDE") {
        cfg.is_edited = true;
        overrides_[cfg.id] = cfg;
      } else {
        cfg.is_custom = true;
        custom_themes_.push_back(cfg);
      }
    }
  }
  return true;
}

} // namespace arke
