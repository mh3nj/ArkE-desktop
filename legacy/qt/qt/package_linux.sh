#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/../../.." && pwd)"
BIN="$ROOT_DIR/legacy/qt/qt/build/arke"
OUT="$ROOT_DIR/builds/linux"
mkdir -p "$OUT"

if [ ! -x "$BIN" ]; then
  cmake -S "$ROOT_DIR/legacy/qt/qt" -B "$ROOT_DIR/legacy/qt/qt/build" -G Ninja -DCMAKE_BUILD_TYPE=Release
  cmake --build "$ROOT_DIR/legacy/qt/qt/build"
fi

# Smoke check binary launch headless
QT_QPA_PLATFORM=offscreen timeout 2s "$BIN" || true

# 1. Build .deb via dpkg-deb
DEB_DIR="/tmp/arke_deb"
rm -rf "$DEB_DIR"
mkdir -p "$DEB_DIR/DEBIAN" \
         "$DEB_DIR/usr/bin" \
         "$DEB_DIR/usr/share/applications" \
         "$DEB_DIR/usr/share/icons/hicolor/256x256/apps" \
         "$DEB_DIR/usr/share/icons/hicolor/scalable/apps"

cp "$BIN" "$DEB_DIR/usr/bin/arke"
chmod 755 "$DEB_DIR/usr/bin/arke"
cp "$ROOT_DIR/legacy/qt/assets/logo_icon.png" "$DEB_DIR/usr/share/icons/hicolor/256x256/apps/ark-e.png"
cp "$ROOT_DIR/legacy/qt/assets/logo.svg" "$DEB_DIR/usr/share/icons/hicolor/scalable/apps/ark-e.svg"

cat > "$DEB_DIR/usr/share/applications/ark-e.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=ARK-E
GenericName=Personal Memory Archive
Comment=Personal Offline Memory Archive
Exec=/usr/bin/arke
Icon=ark-e
Terminal=false
Categories=Utility;Graphics;
StartupWMClass=ArkE
EOF

INSTALLED_KB=$(du -ks "$DEB_DIR/usr" | awk '{print $1}')
cat > "$DEB_DIR/DEBIAN/control" <<EOF
Package: arke
Version: 1.0.0
Section: utils
Priority: optional
Architecture: amd64
Installed-Size: ${INSTALLED_KB}
Depends: libqt6widgets6 (>= 6.2), libqt6gui6 (>= 6.2), libqt6core6 (>= 6.2)
Maintainer: Mohsen Jafari <mh3n.com>
Homepage: https://dahgan.com
Description: ARK-E Personal Offline Memory Archive
 Lightweight C++20 Qt6 desktop memory vault with 34 mh3nj themes, 9 languages,
 threaded replies, Gift card export, ZIP backups, and system tray support.
EOF

dpkg-deb --build --root-owner-group "$DEB_DIR" "$OUT/arke_1.0.0_amd64.deb"

# 2. Build .rpm via rpmbuild
RPM_TOP="/tmp/arke_rpm"
rm -rf "$RPM_TOP"
mkdir -p "$RPM_TOP"/{BUILD,RPMS,SOURCES,SPECS,SRPMS}

cat > "$RPM_TOP/SPECS/arke.spec" <<EOF
%define _binary_payload w9.gzdio
Name:           arke
Version:        1.0.0
Release:        1
Summary:        ARK-E Personal Offline Memory Archive
License:        MIT
URL:            https://dahgan.com
Requires:       qt6-qtbase-gui

%description
Lightweight C++20 Qt6 desktop personal offline memory archive with 34 mh3nj themes,
9 languages, threaded replies, Gift PNG export, and system tray integration.

%install
mkdir -p %{buildroot}/usr/bin
mkdir -p %{buildroot}/usr/share/applications
mkdir -p %{buildroot}/usr/share/icons/hicolor/256x256/apps
install -m 755 "$BIN" %{buildroot}/usr/bin/arke
install -m 644 "$ROOT_DIR/legacy/qt/assets/logo_icon.png" %{buildroot}/usr/share/icons/hicolor/256x256/apps/ark-e.png
install -m 644 "$DEB_DIR/usr/share/applications/ark-e.desktop" %{buildroot}/usr/share/applications/ark-e.desktop

%files
/usr/bin/arke
/usr/share/applications/ark-e.desktop
/usr/share/icons/hicolor/256x256/apps/ark-e.png
EOF

rpmbuild --define "_topdir $RPM_TOP" -bb "$RPM_TOP/SPECS/arke.spec"
cp "$RPM_TOP/RPMS/x86_64/arke-1.0.0-1.x86_64.rpm" "$OUT/arke-1.0.0-1.x86_64.rpm"

# 3. Build portable AppDir + self-contained AppImage
APPDIR="/tmp/ArkE.AppDir"
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/share/applications" "$APPDIR/usr/share/icons/hicolor/256x256/apps"
cp "$BIN" "$APPDIR/usr/bin/arke"
cp "$ROOT_DIR/legacy/qt/assets/logo_icon.png" "$APPDIR/ark-e.png"
cp "$ROOT_DIR/legacy/qt/assets/logo_icon.png" "$APPDIR/usr/share/icons/hicolor/256x256/apps/ark-e.png"
cp "$DEB_DIR/usr/share/applications/ark-e.desktop" "$APPDIR/ark-e.desktop"
cp "$DEB_DIR/usr/share/applications/ark-e.desktop" "$APPDIR/usr/share/applications/ark-e.desktop"
cat > "$APPDIR/AppRun" <<'EOF'
#!/usr/bin/env bash
HERE="$(dirname "$(readlink -f "$0")")"
exec "$HERE/usr/bin/arke" "$@"
EOF
chmod +x "$APPDIR/AppRun"

if command -v appimagetool >/dev/null 2>&1; then
  ARCH=x86_64 appimagetool --appimage-extract-and-run "$APPDIR" "$OUT/ArkE-x86_64.AppImage"
else
  # Create self-extracting AppImage executable archive (portable when appimagetool/FUSE is unavailable)
  cat > "$OUT/ArkE-x86_64.AppImage" <<'APPIMG_HDR'
#!/usr/bin/env bash
set -e
TMP_DIR="$(mktemp -d /tmp/arke-appimage.XXXXXX)"
trap 'rm -rf "$TMP_DIR"' EXIT
ARCHIVE_LINE=$(awk '/^__ARKE_PAYLOAD__$/ {print NR + 1; exit 0;}' "$0")
tail -n +"$ARCHIVE_LINE" "$0" | tar -xz -C "$TMP_DIR"
exec "$TMP_DIR/ArkE.AppDir/AppRun" "$@"
__ARKE_PAYLOAD__
APPIMG_HDR
  tar -cz -C /tmp ArkE.AppDir >> "$OUT/ArkE-x86_64.AppImage"
  chmod +x "$OUT/ArkE-x86_64.AppImage"
fi

rm -rf "$DEB_DIR" "$RPM_TOP" "$APPDIR"
ls -lh "$OUT"
