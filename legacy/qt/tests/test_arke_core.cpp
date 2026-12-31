#undef NDEBUG
#include "../src/core/archive_store.hpp"
#include "../src/core/desktop_settings.hpp"
#include "../src/core/i18n.hpp"
#include "../src/core/themes.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>

int main() {
  namespace fs = std::filesystem;
  const fs::path tempDir = fs::temp_directory_path();
  const std::string tempPrefix = (tempDir / "arke_test_").string();

  // 1. Test 34 mh3nj themes + CRUD + persistence
  {
    assert(arke::ThemeManager::presets().size() == 34);
    arke::ThemeManager tm;
    auto created = tm.create_custom_theme("Caspian Dusk", arke::ThemeVariant::Dark);
    created.accent = "#123456";
    tm.apply_and_save(created);
    assert(tm.active_theme().name == "Caspian Dusk");
    assert(tm.all_themes().size() == 35);

    const std::string tmp_theme_file = tempPrefix + "themes.cfg";
    assert(tm.save_to_file(tmp_theme_file));

    arke::ThemeManager reloaded;
    assert(reloaded.load_from_file(tmp_theme_file));
    assert(reloaded.active_theme().id == created.id);
    assert(reloaded.active_theme().accent == "#123456");
    assert(reloaded.delete_custom_theme(created.id));
    fs::remove(tmp_theme_file);
  }

  // 2. Test DesktopSettings mutual exclusion: option a vs option b, plus option c
  {
    arke::DesktopSettings ds;
    assert(!ds.run_at_startup && !ds.run_at_startup_in_tray && ds.close_to_tray);

    ds.set_run_at_startup(true);
    assert(ds.run_at_startup == true);
    assert(ds.run_at_startup_in_tray == false);

    // Enabling b MUST deactivate a
    ds.set_run_at_startup_in_tray(true);
    assert(ds.run_at_startup_in_tray == true);
    assert(ds.run_at_startup == false);

    // Enabling a MUST deactivate b
    ds.set_run_at_startup(true);
    assert(ds.run_at_startup == true);
    assert(ds.run_at_startup_in_tray == false);

    ds.set_close_to_tray(false);
    assert(ds.close_to_tray == false);

    const std::string entry = arke::DesktopSettings::build_linux_autostart_desktop_entry("/usr/bin/arke-desktop", true);
    assert(entry.find("--tray") != std::string::npos);

    const std::string tmp_settings = tempPrefix + "settings.ini";
    assert(ds.save_to_file(tmp_settings));
    arke::DesktopSettings ds2;
    assert(ds2.load_from_file(tmp_settings));
    assert(ds2.run_at_startup == true && ds2.run_at_startup_in_tray == false && ds2.close_to_tray == false);
    fs::remove(tmp_settings);
  }

  // 3. Test 9 languages & RTL detection against actual translation files
  {
    arke::I18nCatalog i18n;
    assert(i18n.supported_languages().size() == 9);
    assert(i18n.load_directory("assets/translations"));
    assert(i18n.set_language("fa"));
    assert(i18n.current_is_rtl() == true);
    assert(i18n.translate("app.about.attribution").find("Mohsen Jafari") != std::string::npos);
    assert(i18n.set_language("ja"));
    assert(i18n.current_is_rtl() == false);
    assert(i18n.translate("app.themeStudio.newTheme") != "app.themeStudio.newTheme");
  }

  // 4. Test offline ArchiveStore memories + 3-layer replies + custom moods
  {
    const std::string test_dir = (tempDir / "arke_desktop_store_test").string();
    fs::remove_all(test_dir);
    arke::ArchiveStore store(test_dir);
    auto m = store.add_memory("", "Coffee at dawn in Tabriz.", "quiet-joy", "Tabriz");
    assert(store.memories().size() == 1);
    assert(store.add_reply(m.id, "First reflection", ""));
    const auto parent_id = store.memories().front().replies.front().id;
    assert(store.add_reply(m.id, "Nested layer 2", parent_id));
    assert(store.memories().front().replies.size() == 2);
    assert(store.memories().front().replies[1].layer == 1);

    arke::ArchiveStore reloaded(test_dir);
    assert(reloaded.load());
    assert(reloaded.memories().size() == 1);
    assert(reloaded.memories().front().story == "Coffee at dawn in Tabriz.");
    fs::remove_all(test_dir);
  }

  std::cout << "All C++20 ARK-E desktop core tests PASSED!" << std::endl;
  return 0;
}
