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
        saveMemories();
        return true;
      }
    }
    return false;
  }

  void resetArchive() {
    memories_.clear();
    customMoods_.clear();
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

  // --- ZIP Export / Import (.arke compatible with Web, Flutter, RN) ---
  void exportArchiveZip(const fs::path& destZip) const {
    std::vector<ZipEntry> entries;
    JsonArray memArr;
    for (const auto& m : memories_) {
      JsonObject mo;
      mo["id"] = m.id;
      mo["story"] = m.story;
      mo["mood"] = m.mood;
      mo["dateAdded"] = m.dateAdded;
      mo["timesViewed"] = m.timesViewed;

      std::string photoArchiveName = "media/" + m.id + "_photo" + fs::path(m.photoPath).extension().string();
      mo["photo"] = photoArchiveName;
      mo["thumbnail"] = photoArchiveName;

      auto photoBytes = readBinary(resolveMediaPath(m.photoPath));
      if (!photoBytes.empty()) {
        entries.push_back({photoArchiveName, std::move(photoBytes)});
      }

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
        if (r.parentReplyId) ro["parentReplyId"] = *r.parentReplyId;
        JsonArray imgs;
        for (size_t idx = 0; idx < r.imagePaths.size(); ++idx) {
          std::string rName = "media/" + r.id + "_img_" + std::to_string(idx) + fs::path(r.imagePaths[idx]).extension().string();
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
          lks.emplace_back(std::move(lo));
        }
        if (!lks.empty()) ro["links"] = std::move(lks);
        repArr.emplace_back(std::move(ro));
      }
      mo["replies"] = std::move(repArr);
      memArr.emplace_back(std::move(mo));
    }

    std::string memJson = JsonValue(memArr).dump(2);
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
    std::string moodJson = JsonValue(moodArr).dump(2);
    entries.push_back({"moods.json", std::vector<uint8_t>(moodJson.begin(), moodJson.end())});

    auto zipBytes = buildZipArchive(entries);
    writeBinary(destZip, zipBytes);
  }

  size_t importArchiveZip(const fs::path& srcZip) {
    auto bytes = readBinary(srcZip);
    auto files = parseZipArchive(bytes);

    auto memIt = files.find("memories.json");
    if (memIt == files.end()) throw std::runtime_error("memories.json missing from ZIP");

    std::string memStr(memIt->second.begin(), memIt->second.end());
    JsonValue parsed = JsonParser::parse(memStr);
    if (!parsed.isArray()) throw std::runtime_error("memories.json must be array");

    std::vector<Memory> imported;
    for (const auto& item : parsed.asArray()) {
      Memory m;
      m.id = item.getString("id", generateUniqueId("m"));
      m.story = item.getString("story");
      m.mood = item.getString("mood", "quiet-joy");
      m.dateAdded = item.getString("dateAdded", currentIsoTimestamp());
      m.timesViewed = item.getInt("timesViewed", 0);

      std::string photoKey = item.getString("photo");
      if (!photoKey.empty() && files.count(photoKey)) {
        std::string outRel = "media/" + fs::path(photoKey).filename().string();
        writeBinary(root_ / outRel, files[photoKey]);
        m.photoPath = outRel;
        m.thumbnailPath = outRel;
      }
      std::string thumbKey = item.getString("thumbnail");
      if (!thumbKey.empty() && files.count(thumbKey)) {
        std::string outRel = "media/" + fs::path(thumbKey).filename().string();
        writeBinary(root_ / outRel, files[thumbKey]);
        m.thumbnailPath = outRel;
      }

      if (const auto* loc = item.get("location"); loc && loc->isObject()) {
        std::string lname = loc->getString("name");
        if (!lname.empty()) {
          m.location = MemoryLocation{lname, loc->getDouble("lat"), loc->getDouble("lng")};
        }
      }

      if (const auto* reps = item.get("replies"); reps && reps->isArray()) {
        for (const auto& rVal : reps->asArray()) {
          Reply r;
          r.id = rVal.getString("id", generateUniqueId("r"));
          r.content = rVal.getString("content");
          r.timestamp = rVal.getString("timestamp", currentIsoTimestamp());
          std::string pid = rVal.getString("parentReplyId");
          if (!pid.empty()) r.parentReplyId = pid;
          if (const auto* imgs = rVal.get("images"); imgs && imgs->isArray()) {
            for (const auto& iv : imgs->asArray()) {
              std::string ik = iv.asString();
              if (!ik.empty() && files.count(ik)) {
                std::string outRel = "media/" + fs::path(ik).filename().string();
                writeBinary(root_ / outRel, files[ik]);
                r.imagePaths.push_back(outRel);
              }
            }
          }
          if (const auto* lks = rVal.get("links"); lks && lks->isArray()) {
            for (const auto& lv : lks->asArray()) {
              LinkPreview lp;
              lp.url = lv.getString("url");
              lp.type = lv.getString("type", "link");
              lp.embedId = lv.getString("embedId");
              if (!lp.url.empty()) r.links.push_back(std::move(lp));
            }
          }
          m.replies.push_back(std::move(r));
        }
      }
      imported.push_back(std::move(m));
    }

    if (auto moodIt = files.find("moods.json"); moodIt != files.end()) {
      std::string mStr(moodIt->second.begin(), moodIt->second.end());
      JsonValue mp = JsonParser::parse(mStr);
      if (mp.isArray()) {
        customMoods_.clear();
        for (const auto& mv : mp.asArray()) {
          MoodDefinition md;
          md.value = mv.getString("value");
          md.label = mv.getString("label");
          md.emoji = mv.getString("emoji", "😌");
          md.color = mv.getString("color", "#6bc577");
          md.isCustom = true;
          if (!md.value.empty()) customMoods_.push_back(std::move(md));
        }
        saveMoods();
      }
    }

    memories_ = std::move(imported);
    saveMemories();
    return memories_.size();
  }

private:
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
