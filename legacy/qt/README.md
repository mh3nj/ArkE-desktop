# Qt desktop client

This Qt 6 / QML client is packaged for Linux and macOS. The Windows release uses the native Win32 client in `src/win32/`.

The older Qt Widgets prototype under `qt/` is kept for reference and is not included in release packages. The current Qt client and its core tests build with CMake.

## Layout

- `src/core/`: Qt-side core library (themes, settings, i18n, archive store).
- `src/ui/`: Qt Quick application and tray controller.
- `qml/`: QML views.
- `qt/`: early Qt Widgets prototype, not shipped.
- `resources/arke.qrc`: resources for the Qt Quick build.
- `assets/`: Qt logos used by the resource files.
- `tests/`: core tests built by `CMakeLists.txt`.
- `CMakeLists.txt`: Qt build and CPack setup.

## Build and test

```bash
cmake -S legacy/qt -B build -DARKE_BUILD_GUI=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

The Linux and macOS packaging scripts build the GUI with Qt 6 (Quick, Widgets, Svg, QuickControls2).
