# Changelog

All notable changes to ARK-E Desktop are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses [Semantic Versioning](https://semver.org/).

## [3.0.0] - 2026-12-19

### Added

- In-app overlays for Add/Edit, Memory view, Gift, Theme Studio, Options, About, and Confirm.
- Language coverage for all 9 languages, including tray menu items and validation messages.
- Icon set built from the current ARK-E mark, with transparent backgrounds on Windows and the full tile on Android.
- WiX MSI installer next to the NSIS setup.
- Repository layout with `src/`, `assets/`, `packaging/`, `legacy/`, CI, issue templates, and contribution docs.

### Changed

- The desktop app now uses a single window painted with Win32 and GDI+.
- The About overlay shows attribution, the report email, and the repository link.
- Version 3.0.0 in the app, executable resources, and installers.

### Removed

- Old native dialog code. The gift card renderer stays in `src/win32/gift_render.hpp`.

### Related releases

- Web and mobile clients also ship 3.0.0 with matching About screens and translations. See the [release notes](release/RELEASE_NOTES.md).

## Earlier versions

Versions before 3.0.0 are recorded in the git history.
