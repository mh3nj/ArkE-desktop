#pragma once
#include <string>
#include <vector>

namespace arke {

struct DesktopSettings {
  bool run_at_startup = false;         // Option a
  bool run_at_startup_in_tray = false; // Option b (mutually exclusive with a)
  bool close_to_tray = true;           // Option c
  std::string language = "en";

  void set_run_at_startup(bool enabled);
  void set_run_at_startup_in_tray(bool enabled);
  void set_close_to_tray(bool enabled);

  bool should_start_hidden_in_tray(int argc, char* argv[]) const;

  bool save_to_file(const std::string& path) const;
  bool load_from_file(const std::string& path);

  static std::string build_linux_autostart_desktop_entry(const std::string& exec_path, bool start_in_tray);
  static std::string build_windows_run_command(const std::string& exe_path, bool start_in_tray);
};

bool apply_os_startup_registration(const DesktopSettings& settings, const std::string& binary_path);

} // namespace arke
