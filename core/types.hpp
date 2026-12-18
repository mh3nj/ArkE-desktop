#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace arke {

struct ThemeConfig {
  std::string id;
  std::string name;
  std::string family;
  std::string variant; // "dark" | "light"
  std::string bg;
  std::string bg2;
  std::string fg;
  std::string fgMuted;
  std::string accent;
  std::string line;
  bool isCustom = false;
  bool isEdited = false;

  bool isDark() const { return variant != "light"; }
};

struct MoodDefinition {
  std::string value;
  std::string label;
  std::string emoji;
  std::string color;
  bool isCustom = false;
};

struct LinkPreview {
  std::string url;
  std::string type; // "youtube" | "vimeo" | "image" | "video" | "link"
  std::string embedId;
  std::string title;
  std::string description;
  std::string image;
  std::string siteName;
};

struct Reply {
  std::string id;
  std::string content;
  std::string timestamp;
  std::optional<std::string> parentReplyId;
  std::vector<std::string> imagePaths;
  std::vector<LinkPreview> links;
};

struct MemoryLocation {
  std::string name;
  double lat = 0.0;
  double lng = 0.0;
};

struct Memory {
  std::string id;
  std::string photoPath;
  std::string thumbnailPath;
  std::string story;
  std::string mood;
  std::optional<MemoryLocation> location;
  std::string dateAdded;
  int timesViewed = 0;
  std::vector<Reply> replies;
};

struct StartupSettings {
  bool runAtStartup = false;       // (a) Run at startup
  bool runAtStartupInTray = false; // (b) Run at startup in tray (mutually exclusive with a)
  bool closeToTray = true;         // (c) Close to tray

  void setRunAtStartup(bool enabled) {
    runAtStartup = enabled;
    if (enabled) {
      runAtStartupInTray = false;
    }
  }

  void setRunAtStartupInTray(bool enabled) {
    runAtStartupInTray = enabled;
    if (enabled) {
      runAtStartup = false;
    }
  }

  void enforceMutualExclusion() {
    if (runAtStartup && runAtStartupInTray) {
      runAtStartup = false;
    }
  }
};

inline bool isValidHex(const std::string& raw) {
  std::string s = raw;
  auto first = s.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return false;
  s.erase(0, first);
  s.erase(s.find_last_not_of(" \t\r\n") + 1);
  if (s.size() != 7 || s[0] != '#') return false;
  for (size_t i = 1; i < 7; ++i) {
    if (!std::isxdigit(static_cast<unsigned char>(s[i]))) return false;
  }
  return true;
}

inline std::string normalizeHex(const std::string& raw, const std::string& fallback) {
  std::string s = raw;
  auto first = s.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return fallback;
  s.erase(0, first);
  s.erase(s.find_last_not_of(" \t\r\n") + 1);
  if (s.size() == 6) {
    bool ok = true;
    for (char c : s) {
      if (!std::isxdigit(static_cast<unsigned char>(c))) ok = false;
    }
    if (ok) s = "#" + s;
  }
  if (!isValidHex(s)) return fallback;
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

inline void parseHexRgb(const std::string& hex, uint8_t& r, uint8_t& g, uint8_t& b) {
  std::string norm = normalizeHex(hex, "#000000");
  auto hexVal = [](char c) -> uint8_t {
    if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
    if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(10 + c - 'a');
    return 0;
  };
  r = static_cast<uint8_t>((hexVal(norm[1]) << 4) | hexVal(norm[2]));
  g = static_cast<uint8_t>((hexVal(norm[3]) << 4) | hexVal(norm[4]));
  b = static_cast<uint8_t>((hexVal(norm[5]) << 4) | hexVal(norm[6]));
}

inline std::string contrastOnAccent(const std::string& hex) {
  uint8_t r = 0, g = 0, b = 0;
  parseHexRgb(hex, r, g, b);
  double lum = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0;
  return lum > 0.58 ? "#111111" : "#ffffff";
}

inline std::string mixHex(const std::string& hexA, const std::string& hexB, double t) {
  uint8_t r1, g1, b1, r2, g2, b2;
  parseHexRgb(hexA, r1, g1, b1);
  parseHexRgb(hexB, r2, g2, b2);
  double k = std::clamp(t, 0.0, 1.0);
  auto hexByte = [](int v) -> std::string {
    const char* d = "0123456789abcdef";
    v = std::clamp(v, 0, 255);
    return std::string{d[(v >> 4) & 0xf], d[v & 0xf]};
  };
  int r = static_cast<int>(r1 + (r2 - r1) * k + 0.5);
  int g = static_cast<int>(g1 + (g2 - g1) * k + 0.5);
  int b = static_cast<int>(b1 + (b2 - b1) * k + 0.5);
  return "#" + hexByte(r) + hexByte(g) + hexByte(b);
}

inline const std::vector<MoodDefinition>& defaultMoods() {
  static const std::vector<MoodDefinition> moods = {
    {"melancholy", "Melancholy", "🌧", "#4a6fa5", false},
    {"quiet-joy", "Quiet Joy", "🌿", "#6bc577", false},
    {"golden-hour", "Golden Hour", "🌅", "#d4a53c", false},
    {"lonely-machine", "Lonely Machine", "🤖", "#9999bb", false},
    {"forgotten-detail", "Forgotten Detail", "🪞", "#c57bb5", false},
  };
  return moods;
}

inline LinkPreview detectLink(const std::string& url) {
  LinkPreview lp;
  lp.url = url;
  lp.type = "link";
  std::string lower = url;
  std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

  auto extractYt = [&](const std::string& marker) -> std::string {
    size_t pos = url.find(marker);
    if (pos == std::string::npos) return {};
    pos += marker.size();
    size_t end = pos;
    while (end < url.size() && url[end] != '&' && url[end] != '?' && url[end] != '/' && url[end] != '#') ++end;
    return url.substr(pos, end - pos);
  };

  if (lower.find("youtube.com/watch") != std::string::npos) {
    std::string id = extractYt("v=");
    if (!id.empty()) {
      lp.type = "youtube";
      lp.embedId = id;
      return lp;
    }
  }
  if (lower.find("youtu.be/") != std::string::npos) {
    std::string id = extractYt("youtu.be/");
    if (!id.empty()) {
      lp.type = "youtube";
      lp.embedId = id;
      return lp;
    }
  }
  if (lower.find("vimeo.com/") != std::string::npos) {
    std::string id = extractYt("vimeo.com/");
    if (!id.empty()) {
      lp.type = "vimeo";
      lp.embedId = id;
      return lp;
    }
  }
  for (const char* ext : {".png", ".jpg", ".jpeg", ".gif", ".webp"}) {
    if (lower.find(ext) != std::string::npos) {
      lp.type = "image";
      return lp;
    }
  }
  for (const char* ext : {".mp4", ".webm", ".mov"}) {
    if (lower.find(ext) != std::string::npos) {
      lp.type = "video";
      return lp;
    }
  }
  return lp;
}

inline std::string slugifyMood(const std::string& label, uint64_t fallbackNonce) {
  std::string slug;
  bool lastDash = true;
  for (unsigned char c : label) {
    if (std::isalnum(c)) {
      slug.push_back(static_cast<char>(std::tolower(c)));
      lastDash = false;
    } else if (!lastDash) {
      slug.push_back('-');
      lastDash = true;
    }
  }
  while (!slug.empty() && slug.back() == '-') slug.pop_back();
  if (slug.empty()) {
    return "mood-" + std::to_string(fallbackNonce);
  }
  return slug;
}

inline std::string storyToPlain(std::string s) {
  size_t pos = 0;
  while ((pos = s.find("<br/>", pos)) != std::string::npos) {
    s.replace(pos, 5, "\n");
    pos += 1;
  }
  pos = 0;
  while ((pos = s.find("<br>", pos)) != std::string::npos) {
    s.replace(pos, 4, "\n");
    pos += 1;
  }
  return s;
}

inline std::string plainToStory(std::string s) {
  size_t pos = 0;
  while ((pos = s.find('\r', pos)) != std::string::npos) s.erase(pos, 1);
  pos = 0;
  while ((pos = s.find('\n', pos)) != std::string::npos) {
    s.replace(pos, 1, "<br/>");
    pos += 5;
  }
  return s;
}

} // namespace arke
