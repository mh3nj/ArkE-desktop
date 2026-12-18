# Contributing to ARK-E Desktop

Thanks for your interest in ARK-E Desktop. Issues and pull requests are welcome.

## Before you start

- Open an issue first for large changes, new features, or refactors, so the design can be discussed before you write code.
- Keep pull requests focused. One change per pull request is easier to review.
- Do not commit build output, installers, or local IDE files. The `.gitignore` already covers them.

## Development setup

Requirements for the native Win32 build:

- MinGW-w64 (`g++`, `windres`)
- NSIS (`makensis`) for the installer
- Git Bash or PowerShell on Windows

Requirements for the Qt 6 build:

- CMake 3.21 or newer
- Qt 6 with Quick, Widgets, Svg, and QuickControls2

Build and test commands are in the [README](README.md).

## Code style

- C++20, four-space indentation is not used here; match the existing two-space style.
- Keep the core in `core/` and `src/core/` free of UI code so all front ends can share it.
- Use `snake_case` in Qt-facing headers and `camelCase` in the header-only core where the surrounding file already uses it.
- Do not add third-party runtime dependencies to the native Win32 build.
- User-facing text must go through the translation layer, not hard-coded strings.

## Pull request checklist

- [ ] The native Win32 build still compiles with `packaging/windows/build_installers.ps1`.
- [ ] Core tests pass with `ctest`.
- [ ] New user-facing strings exist in all nine locale files in `assets/translations/`.
- [ ] The README or docs are updated if behavior changes.

## Commit messages

Use short imperative messages, for example:

```
Add custom mood color validation
Fix tray menu label for RTL languages
```

## License

By contributing, you agree that your work is licensed under the MIT License.
