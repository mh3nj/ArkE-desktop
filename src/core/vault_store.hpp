#pragma once

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "i18n_data.hpp"
#include "json.hpp"
#include "themes_data.hpp"
#include "types.hpp"
#include "zip_archive.hpp"

namespace arke {

namespace fs = std::filesystem;

inline std::string currentIsoTimestamp() {
  auto now = std::chrono::system_clock::now();
  std::time_t tt = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
#ifdef _WIN32
  gmtime_s(&tm, &tt);
#else
  gmtime_r(&tt, &tm);
#endif
  char buf[32];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d.000Z",
           tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
           tm.tm_hour, tm.tm_min, tm.tm_sec);
  return std::string(buf);
}

inline std::string generateUniqueId(const std::string& prefix = "mem") {
  static uint64_t seq = 0;
  auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
  return prefix + "-" + std::to_string(ms) + "-" + std::to_string(++seq);
}

class VaultStore {
public:
  explicit VaultStore(fs::path rootDir) : root_(std::move(rootDir)) {
    fs::create_directories(root_);
    fs::create_directories(mediaDir());
    loadAll();
  }

  const fs::path& rootDir() const { return root_; }
  fs::path mediaDir() const { return root_ / "media"; }

  fs::path resolveMediaPath(const std::string& relOrAbs) const {
    if (relOrAbs.empty()) return {};
    fs::path p(relOrAbs);
    if (p.is_absolute()) return p;
    return root_ / p;
  }

  // --- Memories ---
  const std::vector<Memory>& memories() const { return memories_; }

  const Memory* findMemory(const std::string& id) const {
    for (const auto& m : memories_) {
      if (m.id == id) return &m;
    }
    return nullptr;
  }

  Memory addMemoryFromFile(const fs::path& sourceImage, const std::string& storyPlain,
                           const std::string& mood, const std::string& locationName) {
    std::string id = generateUniqueId("m");
    std::string ext = sourceImage.extension().string();
    if (ext.empty()) ext = ".png";
    std::string relPhoto = "media/" + id + "_photo" + ext;
    fs::copy_file(sourceImage, root_ / relPhoto, fs::copy_options::overwrite_existing);

    Memory m;
    m.id = id;
    m.photoPath = relPhoto;
    m.thumbnailPath = relPhoto;
    m.story = plainToStory(storyPlain);
    m.mood = mood.empty() ? "quiet-joy" : mood;
    if (!locationName.empty()) {
      m.location = MemoryLocation{locationName, 0.0, 0.0};
    }
    m.dateAdded = currentIsoTimestamp();
    m.timesViewed = 0;
    memories_.insert(memories_.begin(), m);
    saveMemories();
    return m;
  }

  void incrementViewed(const std::string& id) {
    for (auto& m : memories_) {
      if (m.id == id) {
        m.timesViewed++;
        saveMemories();
        return;
      }
    }
  }

  bool updateMemory(const std::string& id, const std::string& storyPlain, const std::string& mood,
                    const std::string& locationName, const fs::path& newImagePath = {}) {
    for (auto& m : memories_) {
      if (m.id == id) {
        m.story = plainToStory(storyPlain);
        m.mood = mood;
        if (locationName.empty()) m.location.reset();
        else m.location = MemoryLocation{locationName, 0.0, 0.0};
        if (!newImagePath.empty() && fs::exists(newImagePath)) {
          std::string ext = newImagePath.extension().string();
          if (ext.empty()) ext = ".png";
          std::string rel = "media/" + id + "_" + generateUniqueId("img") + ext;
          fs::copy_file(newImagePath, root_ / rel, fs::copy_options::overwrite_existing);
          m.photoPath = rel;
          m.thumbnailPath = rel;
        }
        saveMemories();
        return true;
      }
    }
    return false;
  }

  bool deleteMemory(const std::string& id) {
    auto it = std::remove_if(memories_.begin(), memories_.end(), [&](const Memory& m) { return m.id == id; });
    if (it == memories_.end()) return false;
    memories_.erase(it, memories_.end());
    ensureTombstones();
    deletedMem_[id] = currentIsoTimestamp();
    saveTombstones();
    saveMemories();
    return true;
  }

  bool addReply(const std::string& memoryId, const std::string& contentPlain,
                const std::optional<std::string>& parentReplyId,
                const std::vector<fs::path>& attachImages,
                const std::vector<std::string>& linkUrls) {
    for (auto& m : memories_) {
      if (m.id == memoryId) {
        Reply r;
        r.id = generateUniqueId("r");
        r.content = plainToStory(contentPlain);
        r.timestamp = currentIsoTimestamp();
        r.parentReplyId = parentReplyId;
        for (const auto& img : attachImages) {
          if (fs::exists(img)) {
            std::string ext = img.extension().string();
            if (ext.empty()) ext = ".png";
            std::string rel = "media/" + r.id + "_" + generateUniqueId("a") + ext;
            fs::copy_file(img, root_ / rel, fs::copy_options::overwrite_existing);
            r.imagePaths.push_back(rel);
          }
        }
        for (const auto& u : linkUrls) {
          if (!u.empty()) r.links.push_back(detectLink(u));
        }
        m.replies.push_back(std::move(r));
        saveMemories();
        return true;
      }
    }
    return false;
  }

  bool deleteReply(const std::string& memoryId, const std::string& replyId) {
    for (auto& m : memories_) {
      if (m.id == memoryId) {
        std::vector<std::string> toDelete{replyId};
        bool changed = true;
        while (changed) {
          changed = false;
          for (const auto& r : m.replies) {
            if (r.parentReplyId &&
                std::find(toDelete.begin(), toDelete.end(), *r.parentReplyId) != toDelete.end() &&
                std::find(toDelete.begin(), toDelete.end(), r.id) == toDelete.end()) {
              toDelete.push_back(r.id);
              changed = true;
            }
          }
        }
        m.replies.erase(
            std::remove_if(m.replies.begin(), m.replies.end(),
                           [&](const Reply& r) { return std::find(toDelete.begin(), toDelete.end(), r.id) != toDelete.end(); }),
            m.replies.end());
        ensureTombstones();
        std::string now = currentIsoTimestamp();
        for (const auto& rid : toDelete) deletedRep_[memoryId + "\n" + rid] = now;
        saveTombstones();
        saveMemories();
        return true;
      }
    }
    return false;
  }

  void resetArchive() {
    memories_.clear();
    customMoods_.clear();
    ensureTombstones();
    deletedMem_.clear();
    deletedRep_.clear();
    saveTombstones();
    std::error_code ec;
    fs::remove_all(mediaDir(), ec);
    fs::create_directories(mediaDir(), ec);
    saveMemories();
    saveMoods();
  }

  // --- Moods ---
  std::vector<MoodDefinition> allMoods() const {
    std::vector<MoodDefinition> out = defaultMoods();
    out.insert(out.end(), customMoods_.begin(), customMoods_.end());
    return out;
  }

  MoodDefinition addCustomMood(const std::string& label, const std::string& emoji, const std::string& color) {
    MoodDefinition md;
    md.value = slugifyMood(label, static_cast<uint64_t>(customMoods_.size() + 1));
    md.label = label;
    md.emoji = emoji.empty() ? "😌" : emoji;
    md.color = normalizeHex(color, "#6bc577");
    md.isCustom = true;
    customMoods_.push_back(md);
    saveMoods();
    return md;
  }

  void deleteCustomMood(const std::string& value) {
    customMoods_.erase(
        std::remove_if(customMoods_.begin(), customMoods_.end(), [&](const MoodDefinition& m) { return m.value == value; }),
        customMoods_.end());
    saveMoods();
  }

  // --- Theme Studio (34 mh3nj-themes + Edit/Add/Delete/Apply/Save/Apply&Save + forever persistence) ---
  std::vector<ThemeConfig> allThemes() const {
    std::vector<ThemeConfig> out;
    for (const auto& p : mh3njPresets()) {
      auto it = overriddenPresets_.find(p.id);
      if (it != overriddenPresets_.end()) {
        ThemeConfig edited = it->second;
        edited.id = p.id;
        edited.family = p.family;
        edited.isCustom = false;
        edited.isEdited = true;
        out.push_back(edited);
      } else {
        out.push_back(p);
      }
    }
    for (auto c : customThemes_) {
      c.isCustom = true;
      out.push_back(c);
    }
    return out;
  }

  ThemeConfig savedTheme() const {
    auto all = allThemes();
    for (const auto& t : all) {
      if (t.id == activeThemeId_) return t;
    }
    return all.front();
  }

  ThemeConfig activeTheme() const {
    if (previewTheme_) return *previewTheme_;
    return savedTheme();
  }

  void setPreviewTheme(const std::optional<ThemeConfig>& t) { previewTheme_ = t; }

  void applyAndSaveTheme(ThemeConfig t) {
    saveThemeToCatalog(t);
    activeThemeId_ = t.id;
    previewTheme_.reset();
    saveThemesState();
  }

  ThemeConfig saveThemeToCatalog(ThemeConfig& t) {
    t.name = t.name.empty() ? "Untitled Theme" : t.name;
    t.family = t.family.empty() ? "Custom" : t.family;
    t.variant = (t.variant == "light") ? "light" : "dark";
    t.bg = normalizeHex(t.bg, "#43262b");
    t.bg2 = normalizeHex(t.bg2, "#3d2227");
    t.fg = normalizeHex(t.fg, "#f2e8e9");
    t.fgMuted = normalizeHex(t.fgMuted, "#b19196");
    t.accent = normalizeHex(t.accent, "#ef8093");
    t.line = normalizeHex(t.line, "#1d1113");

    bool isPreset = false;
    for (const auto& p : mh3njPresets()) {
      if (p.id == t.id) {
        isPreset = true;
        break;
      }
    }
    if (isPreset) {
      t.isCustom = false;
      t.isEdited = true;
      overriddenPresets_[t.id] = t;
    } else {
      if (t.id.empty()) t.id = generateUniqueId("custom");
      t.isCustom = true;
      t.isEdited = false;
      bool replaced = false;
      for (auto& c : customThemes_) {
        if (c.id == t.id) {
          c = t;
          replaced = true;
          break;
        }
      }
      if (!replaced) customThemes_.push_back(t);
    }
    saveThemesState();
    return t;
  }

  void deleteOrResetTheme(const std::string& targetId) {
    bool isPreset = false;
    for (const auto& p : mh3njPresets()) {
      if (p.id == targetId) {
        isPreset = true;
        break;
      }
    }
    if (isPreset) {
      overriddenPresets_.erase(targetId);
    } else {
      customThemes_.erase(
          std::remove_if(customThemes_.begin(), customThemes_.end(), [&](const ThemeConfig& c) { return c.id == targetId; }),
          customThemes_.end());
      if (activeThemeId_ == targetId) activeThemeId_ = DEFAULT_THEME_ID;
    }
    previewTheme_.reset();
    saveThemesState();
  }

  // --- Language & Startup Settings ---
  const std::string& language() const { return language_; }
  void setLanguage(const std::string& code) {
    language_ = code;
    saveSettings();
  }

  const StartupSettings& startupSettings() const { return startup_; }
  void setStartupSettings(const StartupSettings& s) {
    startup_ = s;
    startup_.enforceMutualExclusion();
    saveSettings();
  }

  // --- ZIP Export / Import (shared v2 archive format with web and mobile) ---
  // memories.json { version, memories, createdAt, updatedAt } + images/ +
  // moods.json + themes.json + settings.json. Import accepts older formats too.

  static std::vector<uint8_t> base64Decode(const std::string& in) {
    auto val = [](unsigned char c) -> int {
      if (c >= 'A' && c <= 'Z') return c - 'A';
      if (c >= 'a' && c <= 'z') return c - 'a' + 26;
      if (c >= '0' && c <= '9') return c - '0' + 52;
      if (c == '+') return 62;
      if (c == '/') return 63;
      return -1;
    };
    std::vector<uint8_t> out;
    int buf = 0, bits = 0;
    for (unsigned char c : in) {
      int v = val(c);
      if (v < 0) continue;
      buf = (buf << 6) | v;
      bits += 6;
      if (bits >= 8) {
        bits -= 8;
        out.push_back(static_cast<uint8_t>((buf >> bits) & 0xFF));
      }
    }
    return out;
  }

  static std::string extFromKey(const std::string& key) {
    auto dot = key.find_last_of('.');
    if (dot == std::string::npos) return ".png";
    std::string ext = key.substr(dot);
    for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (ext == ".jpg") ext = ".jpeg";
    return ext;
  }

  static std::vector<uint8_t> dataUrlBytes(const std::string& url, std::string* extOut = nullptr) {
    if (url.rfind("data:", 0) != 0) return {};
    auto comma = url.find(',');
    if (comma == std::string::npos) return {};
    std::string header = url.substr(5, comma - 5);
    if (extOut) {
      *extOut = ".png";
      if (header.find("jpeg") != std::string::npos || header.find("jpg") != std::string::npos) *extOut = ".jpeg";
      else if (header.find("webp") != std::string::npos) *extOut = ".webp";
      else if (header.find("gif") != std::string::npos) *extOut = ".gif";
    }
    return base64Decode(url.substr(comma + 1));
  }

  static long long isoStamp(const std::string& iso) {
    std::string digits;
    for (char c : iso) {
      if (std::isdigit(static_cast<unsigned char>(c))) digits.push_back(c);
    }
    if (digits.size() < 14) return 0;
    try {
      return std::stoll(digits.substr(0, 14));
    } catch (...) {
      return 0;
    }
  }

  fs::path dataRoot() const { return root_; }

  std::string archiveStamp() const {
    ensureTombstones();
    long long latest = 0;
    size_t replies = 0;
    for (const auto& m : memories_) {
      latest = std::max(latest, isoStamp(m.dateAdded));
      for (const auto& r : m.replies) {
        replies++;
        latest = std::max(latest, isoStamp(r.timestamp));
      }
    }
    return std::to_string(memories_.size()) + ":" + std::to_string(replies) + ":" + std::to_string(latest) + ":" +
           std::to_string(deletedMem_.size() + deletedRep_.size());
  }

  std::vector<uint8_t> exportArchiveBytes(bool useThumbnails = false) const {
    std::vector<ZipEntry> entries;
    JsonArray memArr;
    for (const auto& m : memories_) {
      JsonObject mo;
      mo["id"] = m.id;
      mo["story"] = m.story;
      mo["mood"] = m.mood;
      mo["dateAdded"] = m.dateAdded;
      mo["timesViewed"] = m.timesViewed;

      std::string photoSource = useThumbnails && !m.thumbnailPath.empty() ? m.thumbnailPath : m.photoPath;
      std::string photoName = "images/" + m.id + "_photo.png";
      {
        std::string ext = fs::path(photoSource).extension().string();
        if (ext.empty()) ext = ".png";
        photoName = "images/" + m.id + "_photo" + ext;
        auto photoBytes = readBinary(resolveMediaPath(photoSource));
        if (!photoBytes.empty()) entries.push_back({photoName, std::move(photoBytes)});
      }
      std::string thumbName = photoName;
      if (!useThumbnails && !m.thumbnailPath.empty() && m.thumbnailPath != m.photoPath) {
        std::string ext = fs::path(m.thumbnailPath).extension().string();
        if (ext.empty()) ext = ".png";
        std::string tn = "images/" + m.id + "_thumb" + ext;
        auto tb = readBinary(resolveMediaPath(m.thumbnailPath));
        if (!tb.empty()) {
          entries.push_back({tn, std::move(tb)});
          thumbName = tn;
        }
      }
      mo["photo"] = photoName;
      mo["thumbnail"] = thumbName;

      if (m.location) {
        JsonObject lo;
        lo["name"] = m.location->name;
        lo["lat"] = m.location->lat;
        lo["lng"] = m.location->lng;
        mo["location"] = std::move(lo);
      }

      JsonArray repArr;
      for (const auto& r : m.replies) {
        JsonObject ro;
        ro["id"] = r.id;
        ro["content"] = r.content;
        ro["timestamp"] = r.timestamp;
        if (r.parentReplyId) {
          ro["parentReplyId"] = *r.parentReplyId;
        }
        JsonArray imgs;
        for (size_t idx = 0; idx < r.imagePaths.size(); ++idx) {
          std::string ext = fs::path(r.imagePaths[idx]).extension().string();
          if (ext.empty()) ext = ".png";
          std::string rName = "images/" + m.id + "_reply_" + r.id + "_" + std::to_string(idx) + ext;
          auto b = readBinary(resolveMediaPath(r.imagePaths[idx]));
          if (!b.empty()) {
            entries.push_back({rName, std::move(b)});
            imgs.emplace_back(rName);
          }
        }
        if (!imgs.empty()) ro["images"] = std::move(imgs);
        JsonArray lks;
        for (const auto& lk : r.links) {
          JsonObject lo;
          lo["url"] = lk.url;
          lo["type"] = lk.type;
          if (!lk.embedId.empty()) lo["embedId"] = lk.embedId;
          if (!lk.title.empty()) lo["title"] = lk.title;
          if (!lk.description.empty()) lo["description"] = lk.description;
          if (!lk.image.empty()) lo["image"] = lk.image;
          if (!lk.siteName.empty()) lo["siteName"] = lk.siteName;
          lks.emplace_back(std::move(lo));
        }
        if (!lks.empty()) ro["links"] = std::move(lks);
        repArr.emplace_back(std::move(ro));
      }
      mo["replies"] = std::move(repArr);
      memArr.emplace_back(std::move(mo));
    }

    std::string now = currentIsoTimestamp();
    JsonObject root;
    root["version"] = "2.0.0";
    root["memories"] = JsonValue(std::move(memArr));
    root["createdAt"] = now;
    root["updatedAt"] = now;
    std::string memJson = JsonValue(std::move(root)).dump(2);
    entries.push_back({"memories.json", std::vector<uint8_t>(memJson.begin(), memJson.end())});

    JsonArray moodArr;
    for (const auto& md : customMoods_) {
      JsonObject o;
      o["value"] = md.value;
      o["label"] = md.label;
      o["emoji"] = md.emoji;
      o["color"] = md.color;
      o["isCustom"] = true;
      moodArr.emplace_back(std::move(o));
    }
    std::string moodJson = JsonValue(std::move(moodArr)).dump(2);
    entries.push_back({"moods.json", std::vector<uint8_t>(moodJson.begin(), moodJson.end())});

    JsonObject themesRoot;
    themesRoot["activeThemeId"] = activeThemeId_;
    JsonObject ov;
    for (const auto& [k, v] : overriddenPresets_) ov[k] = themeToJson(v);
    themesRoot["overrides"] = JsonValue(std::move(ov));
    JsonArray cu;
    for (const auto& c : customThemes_) cu.emplace_back(themeToJson(c));
    themesRoot["customThemes"] = JsonValue(std::move(cu));
    std::string themesJson = JsonValue(std::move(themesRoot)).dump(2);
    entries.push_back({"themes.json", std::vector<uint8_t>(themesJson.begin(), themesJson.end())});

    JsonObject so;
    so["language"] = language_;
    so["runAtStartup"] = startup_.runAtStartup;
    so["runAtStartupInTray"] = startup_.runAtStartupInTray;
    so["closeToTray"] = startup_.closeToTray;
    std::string settingsJson = JsonValue(std::move(so)).dump(2);
    entries.push_back({"settings.json", std::vector<uint8_t>(settingsJson.begin(), settingsJson.end())});

    ensureTombstones();
    JsonObject delRoot;
    JsonArray delMem;
    for (const auto& [id, at] : deletedMem_) {
      JsonObject o;
      o["id"] = id;
      o["deletedAt"] = at;
      delMem.emplace_back(std::move(o));
    }
    JsonArray delRep;
    for (const auto& [key, at] : deletedRep_) {
      auto nl = key.find('\n');
      JsonObject o;
      o["memoryId"] = key.substr(0, nl);
      o["replyId"] = key.substr(nl + 1);
      o["deletedAt"] = at;
      delRep.emplace_back(std::move(o));
    }
    delRoot["memories"] = JsonValue(std::move(delMem));
    delRoot["replies"] = JsonValue(std::move(delRep));
    std::string delJson = JsonValue(std::move(delRoot)).dump(2);
    entries.push_back({"deleted.json", std::vector<uint8_t>(delJson.begin(), delJson.end())});

    return buildZipArchive(entries);
  }

  void exportArchiveZip(const fs::path& destZip, bool useThumbnails = false) const {
    auto bytes = exportArchiveBytes(useThumbnails);
    writeBinary(destZip, bytes);
  }

  size_t importArchiveBytes(const std::vector<uint8_t>& bytes) {
    auto files = parseZipArchive(bytes);
    auto memIt = files.find("memories.json");
    if (memIt == files.end()) memIt = files.find("archive.json");
    if (memIt == files.end()) memIt = files.find("arke-archive.json");
    if (memIt == files.end()) throw std::runtime_error("memories.json missing from ZIP");

    std::string memStr(memIt->second.begin(), memIt->second.end());
    JsonValue parsed = JsonParser::parse(memStr);
    const JsonArray* arrPtr = nullptr;
    if (parsed.isArray()) {
      arrPtr = &parsed.asArray();
    } else if (parsed.isObject()) {
      const auto* mems = parsed.get("memories");
      if (mems && mems->isArray()) arrPtr = &mems->asArray();
    }
    if (!arrPtr) throw std::runtime_error("Invalid archive JSON");

    ensureTombstones();
    if (auto delIt = files.find("deleted.json"); delIt != files.end()) {
      try {
        JsonValue dp = JsonParser::parse(std::string(delIt->second.begin(), delIt->second.end()));
        if (dp.isObject()) {
          if (const auto* dm = dp.get("memories"); dm && dm->isArray()) {
            for (const auto& dv : dm->asArray()) {
              std::string tid = dv.getString("id");
              std::string at = dv.getString("deletedAt");
              if (tid.empty() || at.empty()) continue;
              auto it = deletedMem_.find(tid);
              if (it == deletedMem_.end() || isoStamp(at) > isoStamp(it->second)) deletedMem_[tid] = at;
            }
          }
          if (const auto* dr = dp.get("replies"); dr && dr->isArray()) {
            for (const auto& dv : dr->asArray()) {
              std::string mid = dv.getString("memoryId");
              std::string rid = dv.getString("replyId");
              std::string at = dv.getString("deletedAt");
              if (mid.empty() || rid.empty() || at.empty()) continue;
              std::string key = mid + "\n" + rid;
              auto it = deletedRep_.find(key);
              if (it == deletedRep_.end() || isoStamp(at) > isoStamp(it->second)) deletedRep_[key] = at;
            }
          }
        }
      } catch (...) {}
    }
    auto memTomb = [&](const std::string& mid) -> long long {
      auto it = deletedMem_.find(mid);
      return it == deletedMem_.end() ? -1 : isoStamp(it->second);
    };
    auto repTomb = [&](const std::string& mid, const std::string& rid, long long memDel) -> long long {
      auto it = deletedRep_.find(mid + "\n" + rid);
      long long v = it == deletedRep_.end() ? -1 : isoStamp(it->second);
      return std::max(v, memDel);
    };
    for (auto mit = memories_.begin(); mit != memories_.end();) {
      long long md = memTomb(mit->id);
      if (md >= 0 && md >= isoStamp(mit->dateAdded)) {
        mit = memories_.erase(mit);
        continue;
      }
      auto& reps = mit->replies;
      reps.erase(std::remove_if(reps.begin(), reps.end(),
                                [&](const Reply& r) {
                                  long long rd = repTomb(mit->id, r.id, md);
                                  return rd >= 0 && rd >= isoStamp(r.timestamp);
                                }),
                 reps.end());
      ++mit;
    }

    auto findBytes = [&](const std::string& key, const std::string& fallbackBase) -> const std::vector<uint8_t>* {
      if (!key.empty()) {
        auto it = files.find(key);
        if (it != files.end()) return &it->second;
        auto slash = key.find_last_of('/');
        std::string base = slash == std::string::npos ? key : key.substr(slash + 1);
        for (const char* prefix : {"images/", "media/"}) {
          auto it2 = files.find(std::string(prefix) + base);
          if (it2 != files.end()) return &it2->second;
        }
      }
      for (const char* ext : {".png", ".jpeg", ".jpg", ".webp", ".gif"}) {
        for (const char* prefix : {"images/", "media/"}) {
          auto it = files.find(std::string(prefix) + fallbackBase + ext);
          if (it != files.end()) return &it->second;
        }
      }
      return nullptr;
    };

    auto storeImage = [&](const std::string& idPrefix, const std::string& directUrl, const std::string& key,
                          const std::string& fallbackBase) -> std::string {
      if (directUrl.rfind("data:", 0) == 0) {
        std::string ext = ".png";
        auto data = dataUrlBytes(directUrl, &ext);
        if (data.empty()) return {};
        std::string rel = "media/" + idPrefix + ext;
        writeBinary(root_ / rel, data);
        return rel;
      }
      if (!directUrl.empty() && (directUrl.rfind("http://", 0) == 0 || directUrl.rfind("https://", 0) == 0)) return {};
      const std::vector<uint8_t>* data = findBytes(!key.empty() ? key : directUrl, fallbackBase);
      if (!data) return {};
      std::string srcKey = !key.empty() ? key : directUrl;
      std::string ext = srcKey.empty() ? ".png" : extFromKey(srcKey);
      std::string rel = "media/" + idPrefix + ext;
      writeBinary(root_ / rel, *data);
      return rel;
    };

    for (const auto& item : *arrPtr) {
      if (!item.isObject()) continue;
      std::string id = item.getString("id");
      if (id.empty()) id = generateUniqueId("m");

      Memory* existing = nullptr;
      for (auto& m : memories_) {
        if (m.id == id) {
          existing = &m;
          break;
        }
      }

      std::string incomingStamp = item.getString("lastViewed");
      if (incomingStamp.empty()) incomingStamp = item.getString("dateAdded");
      bool incomingWins = true;
      if (existing) {
        long long inS = isoStamp(incomingStamp);
        long long curS = isoStamp(existing->dateAdded);
        incomingWins = inS > curS;
        if (inS == curS) {
          incomingWins = item.getString("story") > existing->story;
        }
      }

      std::vector<Reply> incomingReplies;
      if (const auto* reps = item.get("replies"); reps && reps->isArray()) {
        for (const auto& rVal : reps->asArray()) {
          Reply r;
          r.id = rVal.getString("id", generateUniqueId("r"));
          r.content = rVal.getString("content");
          r.timestamp = rVal.getString("timestamp", currentIsoTimestamp());
          std::string pid = rVal.getString("parentReplyId");
          if (!pid.empty()) r.parentReplyId = pid;
          if (const auto* imgs = rVal.get("images"); imgs && imgs->isArray()) {
            size_t idx = 0;
            for (const auto& iv : imgs->asArray()) {
              if (iv.isString()) {
                std::string imgSpec = iv.asString();
                bool isData = imgSpec.rfind("data:", 0) == 0;
                std::string prefix = id + "_reply_" + r.id + "_" + std::to_string(idx);
                std::string rel = storeImage(prefix, isData ? imgSpec : "", isData ? "" : imgSpec, prefix);
                if (!rel.empty()) r.imagePaths.push_back(rel);
              }
              idx++;
            }
          }
          if (const auto* lks = rVal.get("links"); lks && lks->isArray()) {
            for (const auto& lv : lks->asArray()) {
              LinkPreview lp;
              lp.url = lv.getString("url");
              lp.type = lv.getString("type", "link");
              lp.embedId = lv.getString("embedId");
              lp.title = lv.getString("title");
              lp.description = lv.getString("description");
              lp.image = lv.getString("image");
              lp.siteName = lv.getString("siteName");
              if (!lp.url.empty()) r.links.push_back(std::move(lp));
            }
          }
          incomingReplies.push_back(std::move(r));
        }
      }

      long long delM = memTomb(id);
      if (delM >= 0 && delM >= isoStamp(incomingStamp)) continue;
      incomingReplies.erase(std::remove_if(incomingReplies.begin(), incomingReplies.end(),
                                           [&](const Reply& r) {
                                             long long rd = repTomb(id, r.id, delM);
                                             return rd >= 0 && rd >= isoStamp(r.timestamp);
                                           }),
                            incomingReplies.end());

      if (!existing) {
        std::string nextPhoto = storeImage(id + "_photo", item.getString("photoUrl"), item.getString("photo"), id + "_photo");
        std::string nextThumb = storeImage(id + "_thumb", item.getString("thumbnailUrl"), item.getString("thumbnail"), id + "_thumb");
        if (nextThumb.empty()) nextThumb = nextPhoto;
        Memory m;
        m.id = id;
        m.photoPath = nextPhoto;
        m.thumbnailPath = nextThumb;
        m.story = item.getString("story");
        m.mood = item.getString("mood", "quiet-joy");
        m.dateAdded = item.getString("dateAdded", currentIsoTimestamp());
        m.timesViewed = item.getInt("timesViewed", 0);
        if (const auto* loc = item.get("location"); loc && loc->isObject() && !loc->getString("name").empty()) {
          m.location = MemoryLocation{loc->getString("name"), loc->getDouble("lat"), loc->getDouble("lng")};
        }
        m.replies = std::move(incomingReplies);
        memories_.push_back(std::move(m));
        continue;
      }

      if (incomingWins) {
        std::string nextPhoto = storeImage(id + "_photo", item.getString("photoUrl"), item.getString("photo"), id + "_photo");
        std::string nextThumb = storeImage(id + "_thumb", item.getString("thumbnailUrl"), item.getString("thumbnail"), id + "_thumb");
        if (!item.getString("story").empty() || item.get("story")) existing->story = item.getString("story");
        existing->mood = item.getString("mood", existing->mood);
        existing->dateAdded = item.getString("dateAdded", existing->dateAdded);
        if (!nextPhoto.empty()) existing->photoPath = nextPhoto;
        if (!nextThumb.empty()) existing->thumbnailPath = nextThumb;
        else if (!nextPhoto.empty()) existing->thumbnailPath = nextPhoto;
        if (const auto* loc = item.get("location"); loc && loc->isObject()) {
          if (loc->getString("name").empty()) existing->location.reset();
          else existing->location = MemoryLocation{loc->getString("name"), loc->getDouble("lat"), loc->getDouble("lng")};
        }
      }
      existing->timesViewed = std::max(existing->timesViewed, item.getInt("timesViewed", 0));
      for (auto& ir : incomingReplies) {
        auto rit = std::find_if(existing->replies.begin(), existing->replies.end(),
                                [&](const Reply& r) { return r.id == ir.id; });
        if (rit == existing->replies.end()) existing->replies.push_back(ir);
        else if (incomingWins) *rit = ir;
      }
    }
    saveTombstones();
    saveMemories();

    if (auto moodIt = files.find("moods.json"); moodIt != files.end()) {
      try {
        JsonValue mp = JsonParser::parse(std::string(moodIt->second.begin(), moodIt->second.end()));
        if (mp.isArray()) {
          auto moodJson = [](const MoodDefinition& m) {
            JsonObject o;
            o["value"] = m.value;
            o["label"] = m.label;
            o["emoji"] = m.emoji;
            o["color"] = m.color;
            return JsonValue(std::move(o)).dump(0);
          };
          for (const auto& mv : mp.asArray()) {
            std::string value = mv.getString("value");
            if (value.empty()) continue;
            MoodDefinition md;
            md.value = value;
            md.label = mv.getString("label");
            md.emoji = mv.getString("emoji", "😌");
            md.color = mv.getString("color", "#6bc577");
            md.isCustom = true;
            auto it = std::find_if(customMoods_.begin(), customMoods_.end(),
                                   [&](const MoodDefinition& m) { return m.value == value; });
            if (it == customMoods_.end()) customMoods_.push_back(md);
            else if (moodJson(md) > moodJson(*it)) *it = md;
          }
          saveMoods();
        }
      } catch (...) {}
    }

    if (auto themeIt = files.find("themes.json"); themeIt != files.end()) {
      try {
        JsonValue tp = JsonParser::parse(std::string(themeIt->second.begin(), themeIt->second.end()));
        if (tp.isObject()) {
          if (const auto* ov = tp.get("overrides"); ov && ov->isObject()) {
            for (const auto& [k, v] : ov->asObject()) {
              ThemeConfig t = themeFromJson(v);
              t.id = k;
              t.isCustom = false;
              t.isEdited = true;
              auto it = overriddenPresets_.find(k);
              if (it == overriddenPresets_.end() || themeToJson(t).dump(0) > themeToJson(it->second).dump(0)) {
                overriddenPresets_[k] = t;
              }
            }
          }
          if (const auto* cu = tp.get("customThemes"); cu && cu->isArray()) {
            for (const auto& cv : cu->asArray()) {
              ThemeConfig t = themeFromJson(cv);
              t.isCustom = true;
              if (t.id.empty()) continue;
              auto it = std::find_if(customThemes_.begin(), customThemes_.end(),
                                     [&](const ThemeConfig& c) { return c.id == t.id; });
              if (it == customThemes_.end()) customThemes_.push_back(t);
              else if (themeToJson(t).dump(0) > themeToJson(*it).dump(0)) *it = t;
            }
          }
          std::string incActive = tp.getString("activeThemeId");
          if (!incActive.empty() && activeThemeId_ == DEFAULT_THEME_ID && incActive != DEFAULT_THEME_ID) {
            activeThemeId_ = incActive;
          }
          saveThemesState();
        }
      } catch (...) {}
    }

    if (auto setIt = files.find("settings.json"); setIt != files.end()) {
      try {
        JsonValue sp = JsonParser::parse(std::string(setIt->second.begin(), setIt->second.end()));
        if (sp.isObject()) {
          std::string lang = sp.getString("language");
          if (!lang.empty()) {
            language_ = lang;
            saveSettings();
          }
        }
      } catch (...) {}
    }

    return memories_.size();
  }

  size_t importArchiveZip(const fs::path& srcZip) {
    return importArchiveBytes(readBinary(srcZip));
  }

private:
  mutable bool tombstonesLoaded_ = false;
  mutable std::unordered_map<std::string, std::string> deletedMem_;
  mutable std::unordered_map<std::string, std::string> deletedRep_;

  void ensureTombstones() const {
    if (tombstonesLoaded_) return;
    tombstonesLoaded_ = true;
    deletedMem_.clear();
    deletedRep_.clear();
    std::ifstream in(root_ / "tombstones.txt");
    if (!in) return;
    std::string line;
    while (std::getline(in, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      std::vector<std::string> parts;
      size_t start = 0;
      for (size_t i = 0; i <= line.size(); ++i) {
        if (i == line.size() || line[i] == '\t') {
          parts.push_back(line.substr(start, i - start));
          start = i + 1;
        }
      }
      if (parts.size() == 3 && parts[0] == "M") deletedMem_[parts[1]] = parts[2];
      else if (parts.size() == 4 && parts[0] == "R") deletedRep_[parts[1] + "\n" + parts[2]] = parts[3];
    }
  }

  void saveTombstones() const {
    std::ofstream out(root_ / "tombstones.txt", std::ios::binary | std::ios::trunc);
    if (!out) return;
    for (const auto& [id, at] : deletedMem_) out << "M\t" << id << "\t" << at << "\n";
    for (const auto& [key, at] : deletedRep_) {
      auto nl = key.find('\n');
      out << "R\t" << key.substr(0, nl) << "\t" << key.substr(nl + 1) << "\t" << at << "\n";
    }
  }

  fs::path root_;
  std::vector<Memory> memories_;
  std::vector<MoodDefinition> customMoods_;
  std::unordered_map<std::string, ThemeConfig> overriddenPresets_;
  std::vector<ThemeConfig> customThemes_;
  std::string activeThemeId_ = DEFAULT_THEME_ID;
  std::optional<ThemeConfig> previewTheme_;
  std::string language_ = "en";
  StartupSettings startup_;

  static std::vector<uint8_t> readBinary(const fs::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return {};
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
  }

  static void writeBinary(const fs::path& p, const std::vector<uint8_t>& data) {
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) throw std::runtime_error("Cannot write file: " + p.string());
    ofs.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
  }

  static std::string readText(const fs::path& p) {
    auto b = readBinary(p);
    return std::string(b.begin(), b.end());
  }

  static void writeText(const fs::path& p, const std::string& txt) {
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    ofs.write(txt.data(), static_cast<std::streamsize>(txt.size()));
  }

  static JsonValue themeToJson(const ThemeConfig& t) {
    JsonObject o;
    o["id"] = t.id;
    o["name"] = t.name;
    o["family"] = t.family;
    o["variant"] = t.variant;
    o["bg"] = t.bg;
    o["bg2"] = t.bg2;
    o["fg"] = t.fg;
    o["fgMuted"] = t.fgMuted;
    o["accent"] = t.accent;
    o["line"] = t.line;
    o["isCustom"] = t.isCustom;
    o["isEdited"] = t.isEdited;
    return JsonValue(std::move(o));
  }

  static ThemeConfig themeFromJson(const JsonValue& v) {
    ThemeConfig t;
    t.id = v.getString("id");
    t.name = v.getString("name");
    t.family = v.getString("family", "Custom");
    t.variant = v.getString("variant", "dark");
    t.bg = v.getString("bg", "#43262b");
    t.bg2 = v.getString("bg2", "#3d2227");
    t.fg = v.getString("fg", "#f2e8e9");
    t.fgMuted = v.getString("fgMuted", "#b19196");
    t.accent = v.getString("accent", "#ef8093");
    t.line = v.getString("line", "#1d1113");
    t.isCustom = v.getBool("isCustom", false);
    t.isEdited = v.getBool("isEdited", false);
    return t;
  }

  void loadAll() {
    loadMemories();
    loadMoods();
    loadThemesState();
    loadSettings();
  }

  void loadMemories() {
    fs::path p = root_ / "memories.json";
    if (!fs::exists(p)) return;
    try {
      JsonValue root = JsonParser::parse(readText(p));
      if (!root.isArray()) return;
      memories_.clear();
      for (const auto& item : root.asArray()) {
        Memory m;
        m.id = item.getString("id");
        m.photoPath = item.getString("photoPath");
        m.thumbnailPath = item.getString("thumbnailPath", m.photoPath);
        m.story = item.getString("story");
        m.mood = item.getString("mood", "quiet-joy");
        m.dateAdded = item.getString("dateAdded");
        m.timesViewed = item.getInt("timesViewed", 0);
        if (const auto* loc = item.get("location"); loc && loc->isObject()) {
          m.location = MemoryLocation{loc->getString("name"), loc->getDouble("lat"), loc->getDouble("lng")};
        }
        if (const auto* reps = item.get("replies"); reps && reps->isArray()) {
          for (const auto& rv : reps->asArray()) {
            Reply r;
            r.id = rv.getString("id");
            r.content = rv.getString("content");
            r.timestamp = rv.getString("timestamp");
            std::string pid = rv.getString("parentReplyId");
            if (!pid.empty()) r.parentReplyId = pid;
            if (const auto* imgs = rv.get("imagePaths"); imgs && imgs->isArray()) {
              for (const auto& iv : imgs->asArray()) r.imagePaths.push_back(iv.asString());
            }
            if (const auto* lks = rv.get("links"); lks && lks->isArray()) {
              for (const auto& lv : lks->asArray()) {
                LinkPreview lp;
                lp.url = lv.getString("url");
                lp.type = lv.getString("type", "link");
                lp.embedId = lv.getString("embedId");
                r.links.push_back(std::move(lp));
              }
            }
            m.replies.push_back(std::move(r));
          }
        }
        memories_.push_back(std::move(m));
      }
    } catch (...) {}
  }

  void saveMemories() const {
    JsonArray arr;
    for (const auto& m : memories_) {
      JsonObject mo;
      mo["id"] = m.id;
      mo["photoPath"] = m.photoPath;
      mo["thumbnailPath"] = m.thumbnailPath;
      mo["story"] = m.story;
      mo["mood"] = m.mood;
      mo["dateAdded"] = m.dateAdded;
      mo["timesViewed"] = m.timesViewed;
      if (m.location) {
        JsonObject lo;
        lo["name"] = m.location->name;
        lo["lat"] = m.location->lat;
        lo["lng"] = m.location->lng;
        mo["location"] = std::move(lo);
      }
      JsonArray ra;
      for (const auto& r : m.replies) {
        JsonObject ro;
        ro["id"] = r.id;
        ro["content"] = r.content;
        ro["timestamp"] = r.timestamp;
        if (r.parentReplyId) ro["parentReplyId"] = *r.parentReplyId;
        JsonArray ia;
        for (const auto& ip : r.imagePaths) ia.emplace_back(ip);
        ro["imagePaths"] = std::move(ia);
        JsonArray la;
        for (const auto& lk : r.links) {
          JsonObject lo;
          lo["url"] = lk.url;
          lo["type"] = lk.type;
          lo["embedId"] = lk.embedId;
          la.emplace_back(std::move(lo));
        }
        ro["links"] = std::move(la);
        ra.emplace_back(std::move(ro));
      }
      mo["replies"] = std::move(ra);
      arr.emplace_back(std::move(mo));
    }
    writeText(root_ / "memories.json", JsonValue(std::move(arr)).dump(2));
  }

  void loadMoods() {
    fs::path p = root_ / "moods.json";
    if (!fs::exists(p)) return;
    try {
      JsonValue root = JsonParser::parse(readText(p));
      if (!root.isArray()) return;
      customMoods_.clear();
      for (const auto& mv : root.asArray()) {
        MoodDefinition md;
        md.value = mv.getString("value");
        md.label = mv.getString("label");
        md.emoji = mv.getString("emoji", "😌");
        md.color = mv.getString("color", "#6bc577");
        md.isCustom = true;
        if (!md.value.empty()) customMoods_.push_back(std::move(md));
      }
    } catch (...) {}
  }

  void saveMoods() const {
    JsonArray arr;
    for (const auto& m : customMoods_) {
      JsonObject o;
      o["value"] = m.value;
      o["label"] = m.label;
      o["emoji"] = m.emoji;
      o["color"] = m.color;
      o["isCustom"] = true;
      arr.emplace_back(std::move(o));
    }
    writeText(root_ / "moods.json", JsonValue(std::move(arr)).dump(2));
  }

  void loadThemesState() {
    fs::path p = root_ / "themes.json";
    if (!fs::exists(p)) return;
    try {
      JsonValue root = JsonParser::parse(readText(p));
      activeThemeId_ = root.getString("activeThemeId", DEFAULT_THEME_ID);
      if (const auto* ov = root.get("overrides"); ov && ov->isObject()) {
        for (const auto& [k, v] : ov->asObject()) {
          overriddenPresets_[k] = themeFromJson(v);
        }
      }
      if (const auto* cu = root.get("customThemes"); cu && cu->isArray()) {
        for (const auto& cv : cu->asArray()) {
          customThemes_.push_back(themeFromJson(cv));
        }
      }
    } catch (...) {}
  }

  void saveThemesState() const {
    JsonObject root;
    root["activeThemeId"] = activeThemeId_;
    JsonObject ov;
    for (const auto& [k, v] : overriddenPresets_) {
      ov[k] = themeToJson(v);
    }
    root["overrides"] = std::move(ov);
    JsonArray cu;
    for (const auto& c : customThemes_) {
      cu.emplace_back(themeToJson(c));
    }
    root["customThemes"] = std::move(cu);
    writeText(root_ / "themes.json", JsonValue(std::move(root)).dump(2));
  }

  void loadSettings() {
    fs::path p = root_ / "settings.json";
    if (!fs::exists(p)) return;
    try {
      JsonValue root = JsonParser::parse(readText(p));
      language_ = root.getString("language", "en");
      startup_.runAtStartup = root.getBool("runAtStartup", false);
      startup_.runAtStartupInTray = root.getBool("runAtStartupInTray", false);
      startup_.closeToTray = root.getBool("closeToTray", true);
      startup_.enforceMutualExclusion();
    } catch (...) {}
  }

  void saveSettings() const {
    JsonObject o;
    o["language"] = language_;
    o["runAtStartup"] = startup_.runAtStartup;
    o["runAtStartupInTray"] = startup_.runAtStartupInTray;
    o["closeToTray"] = startup_.closeToTray;
    writeText(root_ / "settings.json", JsonValue(std::move(o)).dump(2));
  }
};

} // namespace arke
