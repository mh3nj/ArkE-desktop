# Legacy Qt prototype

This folder holds the first Qt 6 / QML version of ARK-E Desktop. It is kept for reference only. The shipped Windows app is the native Win32 build in `src/win32/`.

The Qt code still builds with CMake and has its own core tests. The CI workflow runs those tests.

## Layout

- `src/core/`: Qt-side core library (themes, settings, i18n, archive store).
- `src/ui/`: Qt Quick application and tray controller.
- `qml/`: QML views.
- `qt/`: early Qt Widgets prototype.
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

Add `-DARKE_BUILD_GUI=ON` when Qt 6 (Quick, Widgets, Svg, QuickControls2) is installed.
