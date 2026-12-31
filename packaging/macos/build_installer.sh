#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT_DIR"

for tool in brew cmake ctest hdiutil; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "ERROR: $tool is required to build the macOS installer." >&2
    exit 1
  fi
done

VERSION="$(sed -nE 's/^project\(arke-desktop VERSION ([0-9.]+).*/\1/p' legacy/qt/CMakeLists.txt)"
if [[ -z "$VERSION" ]]; then
  echo "ERROR: Could not read the desktop version from legacy/qt/CMakeLists.txt." >&2
  exit 1
fi
BUILD_DIR="build-macos"
OUT_DIR="builds/macos"
QT_PREFIX="$(brew --prefix qt)"
MACDEPLOYQT="$QT_PREFIX/bin/macdeployqt"
if [[ ! -x "$MACDEPLOYQT" ]]; then
  echo "ERROR: macdeployqt was not found in the Homebrew Qt installation." >&2
  exit 1
fi

cmake -S legacy/qt -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$QT_PREFIX"
cmake --build "$BUILD_DIR" -j"$(sysctl -n hw.ncpu)"
ctest --test-dir "$BUILD_DIR" --output-on-failure

APP_BUNDLE="$BUILD_DIR/arke-desktop.app"
if [[ ! -d "$APP_BUNDLE" ]]; then
  echo "ERROR: CMake did not produce the macOS app bundle." >&2
  exit 1
fi

"$MACDEPLOYQT" "$APP_BUNDLE" -qmldir="$ROOT_DIR/legacy/qt/qml"

mkdir -p "$OUT_DIR"
ARCH="$(uname -m)"
DMG="$OUT_DIR/ArkE-${VERSION}-macos-${ARCH}.dmg"
STAGING_DIR="$BUILD_DIR/dmg-root"
rm -rf "$STAGING_DIR"
mkdir -p "$STAGING_DIR"
cp -R "$APP_BUNDLE" "$STAGING_DIR/ARK-E.app"
ln -s /Applications "$STAGING_DIR/Applications"
hdiutil create -volname "ARK-E" -srcfolder "$STAGING_DIR" -ov -format UDZO "$DMG"
ls -lh "$DMG"
