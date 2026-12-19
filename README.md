# ARK-E Desktop

![Version](https://img.shields.io/badge/version-3.0.0-blue)
![License](https://img.shields.io/badge/license-MIT-green)
![C++](https://img.shields.io/badge/C%2B%2B-20-00599c)
![Platform](https://img.shields.io/badge/platform-Windows-lightgrey)
![Offline](https://img.shields.io/badge/works-offline-brightgreen)
![RTL](https://img.shields.io/badge/rtl-ready-8b5cf6)

ARK-E Desktop is the offline Windows client of the ARK-E personal memory archive. It keeps photos, stories, moods, locations, and threaded replies in a local vault, with ZIP export and import that stay compatible with the web and mobile apps.

The ARK-E family:

- [arke](https://github.com/mh3nj/arke): browser web app (React + Vite).
- [arke-desktop](https://github.com/mh3nj/arke-desktop): this Windows desktop client (C++20, Win32, GDI+).
- [arke-mobile](https://github.com/mh3nj/arke-mobile): Android app (Flutter).

All three clients share the same archive format, so an archive exported from one can be imported into another.

## Screenshots

| Landing | 3D constellation |
|---------|------------------|
| ![Landing](docs/screenshots/desktop-landing.png) | ![Constellation](docs/screenshots/desktop-constellation.png) |

| Cards view | Memory view and replies |
|------------|-------------------------|
| ![Cards](docs/screenshots/desktop-cards.png) | ![Memory view](docs/screenshots/desktop-detail.png) |

| About |
|-------|
| ![About](docs/screenshots/desktop-about.png) |

## Features

- **Black hole landing scene** and a real 3D constellation: glowing memory orbs on a sphere, drag to orbit, wheel to zoom, and slow auto rotation.
- **Mood connections**: memories with the same mood connect with colored 3D curves, and a thin line links memories in order.
- **Cards view**: a clean grid of memory cards with photo, mood badge, story, date, and location.
- **Modern in-app interface**: rounded panels, glass top bar, slide-in menu, and animated overlays drawn inside the main window. Add/edit, memory view, gift, theme studio, options, about, and confirm dialogs never open as separate windows. Only the system file picker appears for choosing photos, archives, and gift PNG output.
- **Memories**: add, edit, and delete memories with a photo, story, mood, and location.
- **Threaded replies**: up to three levels deep, with links and attached photos.
- **Moods**: five default moods plus custom moods with your own label, color, and emoji.
- **Gift cards**: turn a memory into a styled PNG card with a recipient and message.
- **Theme Studio**: 34 built-in light and dark themes from `mh3nj-themes`, plus custom themes. Live preview as you edit, an in-app color palette, and typed hex tokens.
- **Nine languages**: English, Persian, German, Arabic, Turkish, Japanese, Korean, Chinese, and Hindi. Persian and Arabic use right-to-left layout.
- **System tray**: tray icon, close to tray, start hidden in tray, and optional autostart.
- **Archive export and import**: ZIP archive with `memories.json` and the `images/` folder, compatible with the web and mobile archives.
- **No accounts, no telemetry, and no network requests.**

## Download and install

Download `ArkE-Setup-3.0.0.exe` from the [Releases](https://github.com/mh3nj/arke-desktop/releases) page and run it. The installer adds ARK-E to the Start Menu and the Desktop, and includes an uninstaller.

The app stores its vault under `%APPDATA%\ArkE`:

```
%APPDATA%\ArkE\
├── memories.json
├── moods.json
├── settings.json
├── themes.json
└── media\
```

## Build the Windows installer

Requirements:

- MinGW-w64 C++ compiler (`g++` and `windres` on `PATH`)
- NSIS (`makensis` on `PATH`, or installed at `C:\Program Files (x86)\NSIS`)

Run from PowerShell in the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File packaging/windows/build_installers.ps1
```

The script compiles `win32/main.cpp` into `builds/windows/ArkE.exe`, then builds `builds/windows/ArkE-Setup.exe` with NSIS.

## Tech stack

- C++20, Win32 API, GDI+ for all drawing and text.
- Header-only core in `core/`: vault store, JSON, ZIP archive, i18n data, and 34 theme presets.
- No third-party runtime dependencies. The executable is statically linked.

## Project structure

```
.
├── assets/                 Logos and translation data
├── core/                   Header-only vault store, JSON, ZIP, i18n, and theme data
├── win32/
│   ├── main.cpp            Custom-painted UI, overlays, and window logic
│   ├── gift_render.hpp     Gift card PNG renderer
│   ├── win_common.hpp      Fonts, colors, file dialogs, and helpers
│   ├── resource.rc         Icon, logo, manifest, and version info
│   ├── installer.nsi       NSIS installer script
│   └── app.manifest        Windows application manifest
├── packaging/windows/      Installer build script
├── docs/screenshots/       Screenshots used in this README
├── tests/                  Core tests
└── LICENSE
```

## Archive format

Export creates a ZIP file containing:

- `memories.json`: the full archive object.
- `images/`: the photos used by the memories.
- `moods.json`: custom mood definitions, when present.

Import accepts an ARK-E ZIP archive from the web, mobile, or desktop app.

## Reporting issues

Found a bug or an issue? Email [report@mh3n.com](mailto:report@mh3n.com) or open an issue on the [GitHub repository](https://github.com/mh3nj/arke-desktop/issues). You can use the bug report template, or simply describe the problem in your own words.

## Credits

- Developed by [Mohsen Jafari](https://mh3n.com) at [Dahgan](https://dahgan.com), with brand identity by [Parsegan](https://parsegan.com).
- Developer: [Mohsen Jafari](https://mh3n.com) ([github.com/mh3nj](https://github.com/mh3nj))

## License

MIT. See [LICENSE](LICENSE).
