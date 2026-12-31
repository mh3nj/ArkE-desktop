#pragma once
#include <string>
#include <vector>

namespace arke {

struct MemoryLocation {
  std::string name;
  double lat = 0.0;
  double lng = 0.0;
};

struct LinkPreview {
  std::string url;
  std::string title;
  std::string description;
  std::string site_name;
  std::string type = "link"; // youtube | vimeo | image | video | link
  std::string embed_id;
};

struct MemoryReply {
  std::string id;
  std::string content;
  std::string timestamp;
  int layer = 0; // 0..2
  std::string parent_reply_id;
  std::vector<std::string> images;
  std::vector<LinkPreview> links;
};

struct MemoryItem {
  std::string id;
  std::string photo_path;
  std::string thumbnail_path;
  std::string story;
  std::string mood = "quiet-joy";
  bool has_location = false;
  MemoryLocation location;
  std::vector<MemoryReply> replies;
  std::string date_added;
  int times_viewed = 0;
  std::string last_viewed;
};

struct MoodDefinition {
  std::string value;
  std::string label;
  std::string color_hex;
  std::string emoji;
  bool is_custom = false;
};

inline std::vector<MoodDefinition> default_moods() {
  return {
      {"melancholy", "Melancholy", "#4a6fa5", "🌧", false},
      {"quiet-joy", "Quiet Joy", "#6bc577", "🌿", false},
      {"golden-hour", "Golden Hour", "#d4a53c", "🌅", false},
      {"lonely-machine", "Lonely Machine", "#9999bb", "🤖", false},
      {"forgotten-detail", "Forgotten Detail", "#c57bb5", "🔮", false},
  };
}

} // namespace arke
