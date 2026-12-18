#include "desktop_settings.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#endif

namespace arke {

void DesktopSettings::set_run_at_startup(bool enabled) {
  run_at_startup = enabled;
  if (enabled) {
    // Options a and b are strictly mutually exclusive: only one can be active.
    run_at_startup_in_tray = false;
  }
}

void DesktopSettings::set_run_at_startup_in_tray(bool enabled) {
  run_at_startup_in_tray = enabled;
  if (enabled) {
    // Options a and b are strictly mutually exclusive: only one can be active.
    run_at_startup = false;
  }
}

void DesktopSettings::set_close_to_tray(bool enabled) {
  close_to_tray = enabled;
}

bool DesktopSettings::should_start_hidden_in_tray(int argc, char* argv[]) const {
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--tray" || arg == "--minimized" || arg == "--startup-tray") {
      return true;
    }
  }
  return run_at_startup_in_tray;
}

bool DesktopSettings::save_to_file(const std::string& path) const {
  std::ofstream out(path, std::ios::trunc);
  if (!out.is_open()) return false;
  out << "run_at_startup=" << (run_at_startup ? "1" : "0") << "\n";
  out << "run_at_startup_in_tray=" << (run_at_startup_in_tray ? "1" : "0") << "\n";
  out << "close_to_tray=" << (close_to_tray ? "1" : "0") << "\n";
  out << "language=" << language << "\n";
  return true;
}

bool DesktopSettings::load_from_file(const std::string& path) {
  std::ifstream in(path);
  if (!in.is_open()) return false;
  std::string line;
  while (std::getline(in, line)) {
    const auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    const auto k = line.substr(0, eq);
    const auto v = line.substr(eq + 1);
    if (k == "run_at_startup") {
      set_run_at_startup(v == "1" || v == "true");
    } else if (k == "run_at_startup_in_tray") {
      if (v == "1" || v == "true") {
        set_run_at_startup_in_tray(true);
      } else {
        run_at_startup_in_tray = false;
      }
    } else if (k == "close_to_tray") {
      close_to_tray = (v == "1" || v == "true");
    } else if (k == "language" && !v.empty()) {
      language = v;
    }
  }
  // Enforce invariant on corrupt manual edits too
  if (run_at_startup && run_at_startup_in_tray) {
    run_at_startup = false;
  }
  return true;
}

std::string DesktopSettings::build_linux_autostart_desktop_entry(const std::string& exec_path, bool start_in_tray) {
  std::ostringstream oss;
  oss << "[Desktop Entry]\n"
      << "Type=Application\n"
      << "Name=ARK-E\n"
      << "Comment=Personal Memory Archive\n"
      << "Exec=\"" << exec_path << "\"" << (start_in_tray ? " --tray" : "") << "\n"
      << "Icon=arke\n"
      << "Terminal=false\n"
      << "Categories=Utility;Graphics;\n"
      << "X-GNOME-Autostart-enabled=true\n";
  return oss.str();
}

std::string DesktopSettings::build_windows_run_command(const std::string& exe_path, bool start_in_tray) {
  return "\"" + exe_path + "\"" + (start_in_tray ? " --tray" : "");
}

bool apply_os_startup_registration(const DesktopSettings& settings, const std::string& binary_path) {
  const bool any_startup = settings.run_at_startup || settings.run_at_startup_in_tray;
#ifdef _WIN32
  HKEY key = nullptr;
  const char* subkey = "Software\\Microsoft\\Windows\\CurrentVersion\\Run";
  if (RegOpenKeyExA(HKEY_CURRENT_USER, subkey, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) {
    return false;
  }
  bool ok = false;
  if (any_startup) {
    const std::string cmd = DesktopSettings::build_windows_run_command(binary_path, settings.run_at_startup_in_tray);
    ok = RegSetValueExA(
             key,
             "ARK-E",
             0,
             REG_SZ,
             reinterpret_cast<const BYTE*>(cmd.c_str()),
             static_cast<DWORD>(cmd.size() + 1)) == ERROR_SUCCESS;
  } else {
    LONG res = RegDeleteValueA(key, "ARK-E");
    ok = (res == ERROR_SUCCESS || res == ERROR_FILE_NOT_FOUND);
  }
  RegCloseKey(key);
  return ok;
#else
  const char* xdg = std::getenv("XDG_CONFIG_HOME");
  const char* home = std::getenv("HOME");
  std::filesystem::path autostart_dir;
  if (xdg && *xdg) {
    autostart_dir = std::filesystem::path(xdg) / "autostart";
  } else if (home && *home) {
    autostart_dir = std::filesystem::path(home) / ".config" / "autostart";
  } else {
    return false;
  }
  const auto desktop_file = autostart_dir / "arke.desktop";
  std::error_code ec;
  if (!any_startup) {
    if (std::filesystem::exists(desktop_file, ec)) {
      return std::filesystem::remove(desktop_file, ec);
    }
    return true;
  }
  std::filesystem::create_directories(autostart_dir, ec);
  std::ofstream out(desktop_file, std::ios::trunc);
  if (!out.is_open()) return false;
  out << DesktopSettings::build_linux_autostart_desktop_entry(binary_path, settings.run_at_startup_in_tray);
  return true;
#endif
}

} // namespace arke
