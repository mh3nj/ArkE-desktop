#include "archive_store.hpp"
#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace arke {

namespace {
std::string iso_now() {
  const auto now = std::chrono::system_clock::now();
  const auto tt = std::chrono::system_clock::to_time_t(now);
  std::tm tm_utc{};
#ifdef _WIN32
  gmtime_s(&tm_utc, &tt);
#else
  gmtime_r(&tt, &tm_utc);
#endif
  std::ostringstream oss;
  oss << std::put_time(&tm_utc, "%Y-%m-%dT%H:%M:%SZ");
  return oss.str();
}

std::string hex_encode(const std::string& raw) {
  static const char* kHex = "0123456789abcdef";
  std::string out;
  out.reserve(raw.size() * 2);
  for (unsigned char c : raw) {
    out.push_back(kHex[(c >> 4) & 0x0F]);
    out.push_back(kHex[c & 0x0F]);
  }
  return out;
}

std::string hex_decode(const std::string& hex) {
  std::string out;
  out.reserve(hex.size() / 2);
  auto val = [](char ch) -> int {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return 0;
  };
  for (size_t i = 0; i + 1 < hex.size(); i += 2) {
    out.push_back(static_cast<char>((val(hex[i]) << 4) | val(hex[i + 1])));
  }
  return out;
}
} // namespace

ArchiveStore::ArchiveStore(std::string data_dir)
    : data_dir_(std::move(data_dir)),
      archive_file_((fs::path(data_dir_) / "memories.arke").string()),
      moods_file_((fs::path(data_dir_) / "moods.arke").string()) {}

std::vector<MoodDefinition> ArchiveStore::all_moods() const {
  auto all = default_moods();
  all.insert(all.end(), custom_moods_.begin(), custom_moods_.end());
  return all;
}

std::string ArchiveStore::copy_media_locally(const std::string& source_path, const std::string& prefix) const {
  if (source_path.empty()) return "";
  std::error_code ec;
  if (!fs::exists(source_path, ec)) return source_path;
  const auto media_dir = fs::path(data_dir_) / "media";
  fs::create_directories(media_dir, ec);
  auto ext = fs::path(source_path).extension().string();
  if (ext.empty()) ext = ".jpg";
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dest = media_dir / (prefix + "_" + std::to_string(stamp) + ext);
  fs::copy_file(source_path, dest, fs::copy_options::overwrite_existing, ec);
  return ec ? source_path : dest.string();
}

MemoryItem ArchiveStore::add_memory(const std::string& source_photo_path,
                                    const std::string& story,
                                    const std::string& mood,
                                    const std::string& location_name) {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  MemoryItem item;
  item.id = "m_" + std::to_string(stamp) + "_" + std::to_string(memories_.size() + 1);
  item.photo_path = copy_media_locally(source_photo_path, item.id);
  item.thumbnail_path = item.photo_path;
  item.story = story;
  item.mood = mood.empty() ? "quiet-joy" : mood;
  if (!location_name.empty()) {
    item.has_location = true;
    item.location.name = location_name;
  }
  item.date_added = iso_now();
  memories_.insert(memories_.begin(), item);
  save();
  return item;
}

bool ArchiveStore::update_memory(const std::string& id,
                                 const std::string& new_photo_path,
                                 const std::string& story,
                                 const std::string& mood,
                                 const std::string& location_name) {
  for (auto& m : memories_) {
    if (m.id == id) {
      if (!new_photo_path.empty() && new_photo_path != m.photo_path) {
        m.photo_path = copy_media_locally(new_photo_path, m.id);
        m.thumbnail_path = m.photo_path;
      }
      m.story = story;
      m.mood = mood;
      m.has_location = !location_name.empty();
      m.location.name = location_name;
      save();
      return true;
    }
  }
  return false;
}

bool ArchiveStore::delete_memory(const std::string& id) {
  auto it = std::remove_if(memories_.begin(), memories_.end(),
                           [&](const MemoryItem& m) { return m.id == id; });
  if (it == memories_.end()) return false;
  memories_.erase(it, memories_.end());
  save();
  return true;
}

bool ArchiveStore::increment_views(const std::string& id) {
  for (auto& m : memories_) {
    if (m.id == id) {
      m.times_viewed += 1;
      m.last_viewed = iso_now();
      save();
      return true;
    }
  }
  return false;
}

bool ArchiveStore::add_reply(const std::string& memory_id,
                             const std::string& content,
                             const std::string& parent_reply_id) {
  for (auto& m : memories_) {
    if (m.id == memory_id) {
      int layer = 0;
      if (!parent_reply_id.empty()) {
        for (const auto& r : m.replies) {
          if (r.id == parent_reply_id) {
            layer = std::min(2, r.layer + 1);
            break;
          }
        }
      }
      MemoryReply rep;
      rep.id = "r_" + std::to_string(m.replies.size() + 1) + "_" +
               std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
      rep.content = content;
      rep.timestamp = iso_now();
      rep.layer = layer;
      rep.parent_reply_id = parent_reply_id;
      m.replies.push_back(rep);
      save();
      return true;
    }
  }
  return false;
}

bool ArchiveStore::delete_reply(const std::string& memory_id, const std::string& reply_id) {
  for (auto& m : memories_) {
    if (m.id == memory_id) {
      std::set<std::string> to_remove{reply_id};
      bool changed = true;
      while (changed) {
        changed = false;
        for (const auto& r : m.replies) {
          if (!r.parent_reply_id.empty() && to_remove.count(r.parent_reply_id) && !to_remove.count(r.id)) {
            to_remove.insert(r.id);
            changed = true;
          }
        }
      }
      m.replies.erase(
          std::remove_if(m.replies.begin(), m.replies.end(),
                         [&](const MemoryReply& r) { return to_remove.count(r.id) > 0; }),
          m.replies.end());
      save();
      return true;
    }
  }
  return false;
}

MoodDefinition ArchiveStore::add_custom_mood(const std::string& label,
                                             const std::string& color_hex,
                                             const std::string& emoji) {
  std::string slug;
  for (unsigned char c : label) {
    if (std::isalnum(c)) slug.push_back(static_cast<char>(std::tolower(c)));
    else if (c == ' ' || c == '-') slug.push_back('-');
  }
  if (slug.empty()) slug = "custom-mood";
  MoodDefinition def{slug, label, color_hex, emoji.empty() ? "✨" : emoji, true};
  for (auto& existing : custom_moods_) {
    if (existing.value == def.value) {
      existing = def;
      save();
      return def;
    }
  }
  custom_moods_.push_back(def);
  save();
  return def;
}

void ArchiveStore::clear_all() {
  memories_.clear();
  save();
}

bool ArchiveStore::save() const {
  std::error_code ec;
  fs::create_directories(data_dir_, ec);
  std::ofstream out(archive_file_, std::ios::trunc);
  if (!out.is_open()) return false;
  for (const auto& m : memories_) {
    out << "MEM|" << hex_encode(m.id) << "|" << hex_encode(m.photo_path) << "|"
        << hex_encode(m.story) << "|" << hex_encode(m.mood) << "|"
        << (m.has_location ? "1" : "0") << "|" << hex_encode(m.location.name) << "|"
        << hex_encode(m.date_added) << "|" << m.times_viewed << "\n";
    for (const auto& r : m.replies) {
      out << "REP|" << hex_encode(m.id) << "|" << hex_encode(r.id) << "|"
          << hex_encode(r.content) << "|" << hex_encode(r.timestamp) << "|"
          << r.layer << "|" << hex_encode(r.parent_reply_id) << "\n";
    }
  }

  std::ofstream mout(moods_file_, std::ios::trunc);
  if (mout.is_open()) {
    for (const auto& md : custom_moods_) {
      mout << hex_encode(md.value) << "|" << hex_encode(md.label) << "|"
           << hex_encode(md.color_hex) << "|" << hex_encode(md.emoji) << "\n";
    }
  }
  return true;
}

bool ArchiveStore::load() {
  memories_.clear();
  custom_moods_.clear();
  std::ifstream in(archive_file_);
  if (in.is_open()) {
    std::string line;
    while (std::getline(in, line)) {
      std::stringstream ss(line);
      std::vector<std::string> parts;
      std::string cell;
      while (std::getline(ss, cell, '|')) parts.push_back(cell);
      if (parts.size() >= 9 && parts[0] == "MEM") {
        MemoryItem m;
        m.id = hex_decode(parts[1]);
        m.photo_path = hex_decode(parts[2]);
        m.thumbnail_path = m.photo_path;
        m.story = hex_decode(parts[3]);
        m.mood = hex_decode(parts[4]);
        m.has_location = (parts[5] == "1");
        m.location.name = hex_decode(parts[6]);
        m.date_added = hex_decode(parts[7]);
        m.times_viewed = std::stoi(parts[8]);
        memories_.push_back(m);
      } else if (parts.size() >= 7 && parts[0] == "REP") {
        const auto mem_id = hex_decode(parts[1]);
        for (auto& m : memories_) {
          if (m.id == mem_id) {
            MemoryReply r;
            r.id = hex_decode(parts[2]);
            r.content = hex_decode(parts[3]);
            r.timestamp = hex_decode(parts[4]);
            r.layer = std::stoi(parts[5]);
            r.parent_reply_id = hex_decode(parts[6]);
            m.replies.push_back(r);
            break;
          }
        }
      }
    }
  }

  std::ifstream min(moods_file_);
  if (min.is_open()) {
    std::string line;
    while (std::getline(min, line)) {
      std::stringstream ss(line);
      std::vector<std::string> parts;
      std::string cell;
      while (std::getline(ss, cell, '|')) parts.push_back(cell);
      if (parts.size() >= 4) {
        custom_moods_.push_back({
            hex_decode(parts[0]),
            hex_decode(parts[1]),
            hex_decode(parts[2]),
            hex_decode(parts[3]),
            true,
        });
      }
    }
  }
  return true;
}

} // namespace arke
