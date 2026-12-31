#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/../.."

if ! command -v cmake >/dev/null 2>&1; then
  echo "ERROR: cmake + Qt6 dev packages are required to build Linux DEB, RPM, and AppImage installers." >&2
  exit 1
fi

BUILD_DIR="build-linux"
cmake -S legacy/qt -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build "$BUILD_DIR" -j"$(nproc)"
ctest --test-dir "$BUILD_DIR" --output-on-failure

# Build DEB & RPM via CPack
(cd "$BUILD_DIR" && cpack -G "DEB;RPM")

# Prepare AppDir for AppImage
APPDIR="$BUILD_DIR/AppDir"
rm -rf "$APPDIR"
DESTDIR="$APPDIR" cmake --install "$BUILD_DIR"
mkdir -p "$APPDIR/usr/share/applications"
cat > "$APPDIR/usr/share/applications/arke.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=ARK-E
Comment=Personal Offline Memory Archive
Exec=arke-desktop
Icon=arke
Categories=Utility;Graphics;
EOF

if command -v linuxdeploy >/dev/null 2>&1; then
  linuxdeploy --appdir "$APPDIR" --output appimage
else
  echo "Note: Install linuxdeploy + linuxdeploy-plugin-qt + appimagetool to finalize the .AppImage bundle."
fi
