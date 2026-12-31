#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

#include "../../../src/core/vault_store.hpp"

namespace fs = std::filesystem;

int main() {
  using namespace arke;

  // 1. 34 mh3nj-themes verification
  assert(mh3njPresets().size() == 34);
  assert(supportedLanguages().size() == 9);
  assert(isRtlLanguage("fa"));
  assert(isRtlLanguage("ar"));
  assert(!isRtlLanguage("en"));
  assert(tr("en", "app.themeStudio.title") == "mh3nj Theme Studio");
  assert(tr("ja", "app.languages.ja") == "日本語");

  // 2. Startup mutual exclusion invariant (a) vs (b)
  StartupSettings st;
  st.setRunAtStartup(true);
  assert(st.runAtStartup == true && st.runAtStartupInTray == false);
  st.setRunAtStartupInTray(true);
  assert(st.runAtStartup == false && st.runAtStartupInTray == true);
  st.setRunAtStartup(true);
  assert(st.runAtStartup == true && st.runAtStartupInTray == false);

  // 3. VaultStore persistence + Theme Studio CRUD + ZIP round-trip
  fs::path tmpDir = fs::temp_directory_path() / "arke_desktop_core_test";
  fs::remove_all(tmpDir);
  {
    VaultStore store(tmpDir);
    assert(store.allThemes().size() == 34);

    // Create sample image
    fs::path sampleImg = tmpDir / "sample.png";
    {
      std::ofstream ofs(sampleImg, std::ios::binary);
      ofs << "PNGDATA1234";
    }
    auto mem = store.addMemoryFromFile(sampleImg, "Line 1\nLine 2", "golden-hour", "Shiraz");
    assert(store.memories().size() == 1);
    assert(mem.story == "Line 1<br/>Line 2");

    assert(store.addReply(mem.id, "Reply across time", std::nullopt, {}, {"https://youtu.be/dQw4w9WgXcQ"}));
    assert(store.findMemory(mem.id)->replies.size() == 1);
    assert(store.findMemory(mem.id)->replies[0].links[0].type == "youtube");

    // Theme Studio add/save/apply & persist across reload
    ThemeConfig custom = mh3njPresets()[0];
    custom.id = "custom-dawn";
    custom.name = "Dawn Custom";
    custom.isCustom = true;
    store.applyAndSaveTheme(custom);
    store.setLanguage("fa");
    store.setStartupSettings(st);
  }

  {
    VaultStore reloaded(tmpDir);
    assert(reloaded.memories().size() == 1);
    assert(reloaded.activeTheme().id == "custom-dawn");
    assert(reloaded.allThemes().size() == 35);
    assert(reloaded.language() == "fa");
    assert(reloaded.startupSettings().runAtStartup == true);
    assert(reloaded.startupSettings().runAtStartupInTray == false);

    // ZIP Export & Re-import
    fs::path zipFile = tmpDir / "archive.arke";
    reloaded.exportArchiveZip(zipFile);
    assert(fs::exists(zipFile));

    reloaded.resetArchive();
    assert(reloaded.memories().empty());

    size_t count = reloaded.importArchiveZip(zipFile);
    assert(count == 1);
    assert(reloaded.memories()[0].location->name == "Shiraz");
    assert(reloaded.memories()[0].replies.size() == 1);

    // Delete custom theme
    reloaded.deleteOrResetTheme("custom-dawn");
    assert(reloaded.allThemes().size() == 34);
    assert(reloaded.activeTheme().id == DEFAULT_THEME_ID);
  }

  fs::remove_all(tmpDir);
  std::cout << "ALL DESKTOP CORE TESTS PASSED (34 themes, 9 languages, mutual-exclusion, ZIP round-trip)\n";
  return 0;
}
