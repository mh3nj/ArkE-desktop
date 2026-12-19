# ARK-E Desktop

![Version](https://img.shields.io/badge/version-4.0.0-blue)
![License](https://img.shields.io/badge/license-MIT-green)
![C++](https://img.shields.io/badge/C%2B%2B-20-00599c)
![Qt](https://img.shields.io/badge/Qt-6-41cd52)
![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux-lightgrey)
![Offline](https://img.shields.io/badge/works-offline-brightgreen)

ARK-E Desktop is the offline Windows and Linux client of the ARK-E personal memory archive. It keeps photos, stories, moods, locations, and threaded replies in a local vault, with ZIP export and import that stay compatible with the web and mobile apps.

This repository is the C++20 desktop client. The other ARK-E repositories are:

- [arke](https://github.com/mh3nj/arke): browser web app (React + Vite).
- [arke-mobile](https://github.com/mh3nj/arke-mobile): Android app (Flutter).

## Features

- Black hole landing scene and a real 3D constellation: glowing memory orbs on a sphere, drag to orbit, wheel to zoom, and slow auto rotation.
- Memories with the same mood connect with colored 3D curves, and a thin line links memories in order.
- Hover an orb to preview its story, click it to open the memory, and switch to the cards view when you want a list.
- Modern in-app interface: rounded panels, glass top bar, slide-in menu, and animated overlays drawn inside the main window. Add/edit, memory view, gift, theme studio, options, about, and confirm dialogs never open as separate windows. Only the system file picker appears for choosing photos, archives, and gift PNG output.
- Add, edit, and delete memories with a photo, story, mood, and location.
- Threaded replies up to three levels deep.
- Five default moods plus custom moods with your own label, color, and emoji.
- Theme Studio with 34 built-in light and dark themes from `mh3nj-themes`, plus custom themes. Live preview as you edit, an in-app color palette, and typed hex tokens.
- Nine interface languages (English, Persian, German, Arabic, Turkish, Japanese, Korean, Chinese, Hindi), including full RTL layout for Persian and Arabic.
- System tray icon, close to tray, start hidden in tray, and optional autostart.
- ZIP archive export and import using `memories.json` and the `images/` folder, compatible with the web and mobile archives.
- No accounts, no telemetry, and no network requests.

## Two Windows builds

The repository contains two user interfaces on top of the same core:

| Build | Sources | Needs Qt | Purpose |
|-------|---------|----------|---------|
| Native Win32 | `win32/` | No | The Windows installer (`ArkE-Setup.exe`). Uses Win32, GDI+, and the header-only core. |
| Qt 6 Quick/QML | `src/ui/`, `qml/`, `resources/` | Yes | Cross-platform desktop GUI. This is the Linux and MSIX/Qt build. |
| Classic Qt Widgets | `qt/`, `core/` | Yes | Earlier standalone Qt Widgets prototype, kept for reference. |

The shared data layer lives in `core/` and `src/core/`.

## Build the Windows installer

Requirements:

- MinGW-w64 C++ compiler (`g++` and `windres` on `PATH`)
- NSIS (`makensis` on `PATH`, or installed at `C:\Program Files (x86)\NSIS`)

Run from PowerShell in the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File packaging/windows/build_installers.ps1
```

The script compiles `win32/main.cpp` into `builds/windows/ArkE.exe`, then builds `builds/windows/ArkE-Setup.exe` with NSIS.

The installer installs ARK-E into `Program Files\ArkE`, adds Start Menu and Desktop shortcuts, and includes an uninstaller. It does not need administrator rights for the first run, only for installation.

## Build the Qt 6 GUI (optional)

Requirements: CMake 3.21 or newer, Qt 6 with Quick, Widgets, Svg, and QuickControls2 modules.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

On Linux, `packaging/linux/build_packages.sh` builds DEB, RPM, and an AppImage when Qt 6 dev packages are installed. On Windows, `cpack` can produce WiX MSI or NSIS packages when those tools are installed.

## Core tests

```bash
cmake -B build -DARKE_BUILD_GUI=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

The tests cover the 34 preset themes, theme CRUD and persistence, startup and tray settings, i18n lookup, and archive storage.

## Data location

The desktop app stores its vault under `%APPDATA%\ArkE` on Windows (and the Qt equivalent on Linux):

```
%APPDATA%\ArkE\
├── memories.json
├── moods.json
├── settings.json
├── themes.json
└── media\
```

Use Export in the app to create a ZIP archive that can be imported into ARK-E on web or mobile.

## Project structure

```
.
├── assets/                 Logos and JSON translations (9 languages)
├── core/                   Header-only vault store, JSON, ZIP, i18n, and type data
├── src/core/               Core library used by the Qt and test targets
├── src/ui/                 Qt 6 Quick application bridge and main window
├── qml/                    Qt Quick/QML views and dialogs
├── qt/                     Earlier Qt Widgets prototype
├── win32/                  Native Win32 build: custom-painted UI (main.cpp), legacy dialogs, resources, NSIS script
├── packaging/
│   ├── windows/            Windows installer build script
│   └── linux/              Linux package build script
├── tests/                  C++ core tests
├── CMakeLists.txt          Qt build and CPack configuration
└── LICENSE
```

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md) before you open a pull request.

## Credits

- Developer: [Mohsen Jafari](https://mh3n.com) ([github.com/mh3nj](https://github.com/mh3nj))
- Brand identity: [Parsegan](https://parsegan.com)
- Sponsored by [Dahgan](https://dahgan.com)

## License

MIT. See [LICENSE](LICENSE).
