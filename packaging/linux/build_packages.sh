#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/../.."

for tool in cmake cpack linuxdeploy; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "ERROR: $tool is required to build Linux packages." >&2
    exit 1
  fi
done

if ! command -v linuxdeploy-plugin-qt >/dev/null 2>&1; then
  echo "ERROR: linuxdeploy-plugin-qt is required to bundle Qt with the AppImage." >&2
  exit 1
fi

BUILD_DIR="build-linux"
OUT_DIR="builds/linux"
VERSION="$(sed -nE 's/^project\(arke-desktop VERSION ([0-9.]+).*/\1/p' legacy/qt/CMakeLists.txt)"
if [[ -z "$VERSION" ]]; then
  echo "ERROR: Could not read the desktop version from legacy/qt/CMakeLists.txt." >&2
  exit 1
fi
mkdir -p "$OUT_DIR"

cmake -S legacy/qt -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build "$BUILD_DIR" -j"$(nproc)"
ctest --test-dir "$BUILD_DIR" --output-on-failure

# Build DEB and RPM packages.
(cd "$BUILD_DIR" && cpack -G "DEB;RPM")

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
Categories=Utility;
EOF

mkdir -p "$APPDIR/usr/share/icons/hicolor/256x256/apps"
cp legacy/qt/assets/logo_icon.png "$APPDIR/arke.png"
cp legacy/qt/assets/logo_icon.png "$APPDIR/usr/share/icons/hicolor/256x256/apps/arke.png"

DEB_PACKAGE="$(find "$BUILD_DIR" -maxdepth 1 -type f -name '*.deb' -print -quit)"
RPM_PACKAGE="$(find "$BUILD_DIR" -maxdepth 1 -type f -name '*.rpm' -print -quit)"
if [[ -z "$DEB_PACKAGE" || -z "$RPM_PACKAGE" ]]; then
  echo "ERROR: CPack did not produce both DEB and RPM packages." >&2
  exit 1
fi
mv "$DEB_PACKAGE" "$OUT_DIR/ArkE-${VERSION}-linux-x86_64.deb"
mv "$RPM_PACKAGE" "$OUT_DIR/ArkE-${VERSION}-linux-x86_64.rpm"

export QML_SOURCES_PATHS="$PWD/legacy/qt/qml"
export APPIMAGE_EXTRACT_AND_RUN=1
(cd "$BUILD_DIR" && linuxdeploy --appdir AppDir --plugin qt --output appimage)
APPIMAGE="$(find "$BUILD_DIR" -maxdepth 1 -type f -name '*.AppImage' -print -quit)"
if [[ -z "$APPIMAGE" ]]; then
  echo "ERROR: linuxdeploy did not produce an AppImage." >&2
  exit 1
fi
mv "$APPIMAGE" "$OUT_DIR/ArkE-${VERSION}-linux-x86_64.AppImage"

ls -lh "$OUT_DIR"
