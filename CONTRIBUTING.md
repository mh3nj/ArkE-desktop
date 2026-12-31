# Contributing to ARK-E Desktop

Issues and pull requests are welcome.

## Before you start

- Open an issue first for large changes, new features, or refactors, so the design can be discussed before you write code.
- Keep pull requests focused. One change per pull request is easier to review.
- Do not commit build output, installers, or local editor files. The `.gitignore` covers them.

## Development setup

The shipped app is the native Win32 build. Requirements:

- MinGW-w64 (`g++`, `windres`)
- NSIS (`makensis`) for the setup installer
- WiX Toolset v3 (optional) for the MSI installer
- Git Bash or PowerShell on Windows

The old Qt 6 prototype in `legacy/qt/` is kept for reference. Its CMake build needs CMake 3.21 or newer, g++, and optionally Qt 6 with Quick, Widgets, Svg, and QuickControls2.

## Build

Native build and installers:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File packaging/windows/build_installers.ps1
```

Qt core tests:

```bash
cmake -S legacy/qt -B build -DARKE_BUILD_GUI=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## Code layout

- `src/core/`: header-only core shared by the Win32 app. Keep it free of UI code.
- `src/win32/`: Win32 user interface, overlays, gift renderer, and LAN sync.
- `packaging/windows/`: installer scripts and Windows resources.
- `assets/`: icon, embedded logo, and translation files.
- `legacy/qt/`: Qt prototype and its tests. Do not add new features there.

## Code style

- C++20, two-space indentation, matching the existing files.
- Use `snake_case` in Qt-facing headers and `camelCase` in the header-only core where the surrounding file already uses it.
- Do not add third-party runtime dependencies to the native Win32 build.
- Put user-facing text in the translation layer, not in hard-coded strings.

## Pull request checklist

- [ ] The Win32 build still compiles with `packaging/windows/build_installers.ps1`.
- [ ] The Qt core tests pass with `ctest` when the change touches `legacy/qt/` or `assets/translations/`.
- [ ] New user-facing strings exist in all nine locale files in `assets/translations/` and in the embedded translation data.
- [ ] The README or docs are updated when behavior or paths change.

## Commit messages

Use short imperative messages:

```
Add custom mood color validation
Fix tray menu label for RTL languages
```

## License

By contributing, you agree that your work is licensed under the MIT License.
