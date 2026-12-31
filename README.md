# ARK-E Desktop

![Version](https://img.shields.io/badge/version-3.0.0-blue)
![License](https://img.shields.io/badge/license-MIT-green)
![C++](https://img.shields.io/badge/C%2B%2B-20-00599c)
![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey)
![Offline](https://img.shields.io/badge/works-offline-brightgreen)
![RTL](https://img.shields.io/badge/rtl-ready-8b5cf6)

ARK-E Desktop is the offline desktop client of the ARK-E personal memory archive. It keeps photos, stories, moods, locations, and threaded replies in a local vault. ZIP export and import stay compatible with the web and mobile clients.

Windows uses the native Win32 client. Linux and macOS packages use the Qt 6 / QML client in `legacy/qt`.

The ARK-E family:

- [arke](https://github.com/mh3nj/ArkE): browser web app (React + Vite).
- [arke-desktop](https://github.com/mh3nj/ArkE-desktop): this desktop client (C++20, Win32 on Windows, Qt 6 / QML on Linux and macOS).
- [arke-mobile](https://github.com/mh3nj/ArkE-mobile): Android app (Flutter).

An archive exported from one client imports into the other two.

## Screenshots

| Landing | 3D constellation |
|---------|------------------|
| ![Landing](docs/screenshots/desktop-landing.png) | ![Constellation](docs/screenshots/desktop-constellation.png) |

| About |
|-------|
| ![About](docs/screenshots/desktop-about.png) |

Screenshots were captured from the Windows build (1224 x 811 window).

## Features

- **Landing scene and 3D constellation**: memory orbs on a sphere, drag to orbit, wheel to zoom, and slow auto rotation.
- **Mood connections**: memories with the same mood connect with colored curves, and a thin line links memories in order.
- **Cards view**: a grid of memory cards with photo, mood badge, story, date, and location.
- **In-app interface**: rounded panels, glass top bar, slide-in menu, and animated overlays drawn in the main window. Add, edit, memory view, gift, Theme Studio, options, about, and confirm dialogs do not open separate windows. The system file picker appears only for photos, archives, and gift PNG output.
- **Memories**: add, edit, and delete memories with a photo, story, mood, and location.
- **Threaded replies**: up to three levels deep, with links and attached photos.
- **Moods**: five default moods plus custom moods with a label, color, and emoji.
- **Gift cards**: export a memory as a styled PNG card with a recipient and message.
- **Theme Studio**: 34 light and dark themes from `mh3nj-themes`, plus custom themes. Edit with a live preview, an in-app palette, and hex fields.
- **Nine languages**: English, Persian, German, Arabic, Turkish, Japanese, Korean, Chinese, and Hindi. Persian and Arabic use right-to-left layout.
- **LAN sync**: optional pairing between two devices on the same network (see `src/win32/lan_sync.hpp`).
- **System tray**: tray icon, close to tray, start hidden in tray, and optional autostart.
- **Archive export and import**: ZIP file with `memories.json` and `images/`, compatible with the web and mobile clients.
- **Offline**: no accounts, no telemetry, and no network requests outside the optional LAN sync.
- **Linux and macOS**: use the Qt 6 / QML client, implemented separately from the native Windows client.

## Download and install

Download the Windows MSI or NSIS installer, or the Linux DEB, RPM, or AppImage package from the [Releases](https://github.com/mh3nj/ArkE-desktop/releases) page. macOS releases are distributed as DMG files. All desktop installers are built from version 3.0.0.

The Windows app stores its vault under `%APPDATA%\ArkE`:

```
%APPDATA%\ArkE\
├── memories.json
├── moods.json
├── settings.json
├── themes.json
└── media\
```

## Build from source

### Windows

- MinGW-w64 (`g++` and `windres` on `PATH`)
- NSIS (`makensis` on `PATH`, or installed at `C:\Program Files (x86)\NSIS`)
- WiX Toolset v3 (for the MSI). The script looks for `candle.exe` and `light.exe` on `PATH` or in `C:\Program Files (x86)\WiX Toolset v3.14\bin`.

Run from PowerShell in the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File packaging/windows/build_installers.ps1
```

The script writes these files to `builds\windows\`:

- `ArkE.exe`: static native executable.
- `ArkE-Setup-3.0.0.exe`: NSIS installer.
- `ArkE-3.0.0.msi`: MSI installer.

### Linux

Install CMake, Qt 6 development packages, `dpkg-dev`, `rpm`, `linuxdeploy`, and `linuxdeploy-plugin-qt`, then run:

```bash
bash packaging/linux/build_packages.sh
```

The script runs the C++ tests and writes the DEB, RPM, and AppImage packages to `builds/linux/`.

### macOS

Install Xcode Command Line Tools, CMake, and Qt 6 with Homebrew, then run:

```bash
bash packaging/macos/build_installer.sh
```

The script runs the C++ tests, bundles Qt with the app, and writes a DMG to `builds/macos/`. The DMG is unsigned.

Build output is ignored by Git.

## Project structure

```
.
├── .github/                CI workflow, issue templates, pull request template
├── assets/                 App icon, embedded logo, translation data
├── docs/screenshots/       Images used in this README
├── legacy/qt/              Qt 6 / QML client for Linux and macOS
├── packaging/
│   ├── linux/              DEB, RPM, AppImage, and AppStream metadata
│   ├── macos/              DMG packaging
│   └── windows/            Build script, NSIS, WiX, resource file, manifest
├── release/                Release notes
├── src/
│   ├── core/               Header-only vault store, JSON, ZIP, i18n, theme data
│   └── win32/              Win32 app: UI, overlays, gift renderer, LAN sync
├── CHANGELOG.md
├── CONTRIBUTING.md
├── LICENSE
├── SECURITY.md
```

## Tech stack

- C++20, Win32 API and GDI+ on Windows; Qt 6 / QML on Linux and macOS.
- The Windows client uses the header-only core in `src/core/`. The Qt client has its own core in `legacy/qt/src/core/`.
- The Windows executable is statically linked. Linux and macOS builds use Qt 6; AppImage and DMG packages bundle Qt.

## Archive format

Export creates a ZIP file with:

- `memories.json`: the full archive object.
- `images/`: photos used by the memories.
- `moods.json`: custom mood definitions, when present.

Import accepts an ARK-E ZIP archive from the web, mobile, or desktop client.

## Contributing and security

- Read [CONTRIBUTING.md](CONTRIBUTING.md) before you open a pull request.
- Report security issues as described in [SECURITY.md](SECURITY.md).
- For bugs and feature requests, open an issue or email [report@mh3n.com](mailto:report@mh3n.com).

## Credits

Developed by [Mohsen Jafari](https://mh3n.com) at [Dahgan](https://dahgan.com), with brand identity by [Parsegan](https://parsegan.com).

## License

MIT. See [LICENSE](LICENSE).
