#pragma once
#include "models.hpp"
#include <string>
#include <vector>

namespace arke {

class ArchiveStore {
 public:
  explicit ArchiveStore(std::string data_dir);

  bool load();
  bool save() const;

  const std::vector<MemoryItem>& memories() const { return memories_; }
  const std::vector<MoodDefinition>& custom_moods() const { return custom_moods_; }
  std::vector<MoodDefinition> all_moods() const;

  MemoryItem add_memory(const std::string& source_photo_path,
                        const std::string& story,
                        const std::string& mood,
                        const std::string& location_name);
  bool update_memory(const std::string& id,
                     const std::string& new_photo_path,
                     const std::string& story,
                     const std::string& mood,
                     const std::string& location_name);
  bool delete_memory(const std::string& id);
  bool increment_views(const std::string& id);

  bool add_reply(const std::string& memory_id,
                 const std::string& content,
                 const std::string& parent_reply_id = "");
  bool delete_reply(const std::string& memory_id, const std::string& reply_id);

  MoodDefinition add_custom_mood(const std::string& label,
                                 const std::string& color_hex,
                                 const std::string& emoji);
  void clear_all();

 private:
  std::string data_dir_;
  std::string archive_file_;
  std::string moods_file_;
  std::vector<MemoryItem> memories_;
  std::vector<MoodDefinition> custom_moods_;

  std::string copy_media_locally(const std::string& source_path, const std::string& prefix) const;
};

} // namespace arke
