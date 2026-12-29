#!/bin/sh
# Baut aus dist/Linux ein .deb (amd64) und ein AppImage (x86_64).
# In WSL (Ubuntu) im Repo ausfuehren:
#   sh app/tools/package_linux_packages.sh [Version]
# Voraussetzung: dist/Linux existiert (Windows: tools\package.ps1 -Platform Linux).
# Laedt appimagetool bei Bedarf nach ~/.bf/pkg; Icon: tools/art/blechfussball_icon.png.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
SRC="$REPO/dist/Linux"
DIST="$REPO/dist"
ICON="$HERE/art/blechfussball_icon.png"
VERSION=${1:-0.1.3-alpha1}
WORK=${WORK:-$HOME/.bf/pkg}
rm -rf "$WORK"
mkdir -p "$WORK"

copy_payload() {
  dest="$1"
  mkdir -p "$dest/usr/lib/blechfussball"
  cp -a "$SRC/Blechfussball.sh" "$SRC/Blechfussball" "$SRC/Engine" "$SRC/NOTICES.txt" "$dest/usr/lib/blechfussball/"
  rm -f "$dest/usr/lib/blechfussball/Blechfussball/Binaries/Linux/"*.debug "$dest/usr/lib/blechfussball/Blechfussball/Binaries/Linux/"*.sym
  # Aus /mnt/c kommt alles als 777 an: im Paket nicht fuer alle beschreibbar.
  chmod -R u+rwX,go+rX,go-w "$dest/usr"
}

write_desktop() {
  cat > "$1" <<'EOF'
[Desktop Entry]
Type=Application
Name=Blechfussball
Comment=Natives 3D-Soccar-Spiel (1v1 bis 4v4, Online ueber Host)
Exec=blechfussball
Icon=blechfussball
Terminal=false
Categories=Game;
StartupNotify=true
EOF
}

write_launcher() {
  cat > "$1" <<'EOF'
#!/bin/sh
PREFIX=$(dirname "$(dirname "$(readlink -f "$0")")")
exec "$PREFIX/lib/blechfussball/Blechfussball.sh" "$@"
EOF
  chmod 755 "$1"
}

# ---------- .deb ----------
DEB="$WORK/deb/blechfussball"
mkdir -p "$DEB/DEBIAN" "$DEB/usr/bin" "$DEB/usr/share/applications" "$DEB/usr/share/icons/hicolor/256x256/apps" "$DEB/usr/share/doc/blechfussball"
copy_payload "$DEB"
write_launcher "$DEB/usr/bin/blechfussball"
write_desktop "$DEB/usr/share/applications/blechfussball.desktop"
cp "$ICON" "$DEB/usr/share/icons/hicolor/256x256/apps/blechfussball.png"
cp "$SRC/NOTICES.txt" "$DEB/usr/share/doc/blechfussball/NOTICES.txt"
cat > "$DEB/usr/share/doc/blechfussball/copyright" <<'EOF'
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: Blechfussball
Source: https://github.com/manuelalfred92/blechfussball-unreal

Files: *
Copyright: Blechfussball-Projekt
License: siehe NOTICES.txt und die Lizenzdateien der mitgelieferten Bestandteile
EOF
SIZE_KB=$(du -sk "$DEB/usr" | cut -f1)
cat > "$DEB/DEBIAN/control" <<EOF
Package: blechfussball
Version: $VERSION
Section: games
Priority: optional
Architecture: amd64
Maintainer: manuelalfred92 <manuelalfred92@users.noreply.github.com>
Installed-Size: $SIZE_KB
Depends: libc6 (>= 2.28), libgcc-s1, libvulkan1, libasound2 | libasound2t64, libpulse0, libx11-6, libxcursor1, libxext6, libxfixes3, libxi6, libxinerama1, libxrandr2, libxrender1, libudev1, libgl1, libegl1, libgbm1, libdrm2, libxkbcommon0, libwayland-client0
Recommends: mesa-vulkan-drivers
Description: Blechfussball - 3D-Soccar-Spiel (Alpha)
 Natives 3D-Blechfussball-Spiel mit Physik auf RocketSim-Basis: 1v1 bis 4v4,
 offline gegen Bots, online ueber Host (Listen-Server), Training.
EOF
chmod 644 "$DEB/DEBIAN/control"
dpkg-deb --root-owner-group -Zxz -z6 -b "$DEB" "$DIST/blechfussball_${VERSION}_amd64.deb"
ls -l "$DIST/blechfussball_${VERSION}_amd64.deb"

# ---------- AppImage ----------
APPDIR="$WORK/AppDir"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/share/applications" "$APPDIR/usr/share/icons/hicolor/256x256/apps"
copy_payload "$APPDIR"
write_launcher "$APPDIR/usr/bin/blechfussball"
write_desktop "$APPDIR/blechfussball.desktop"
cp "$APPDIR/blechfussball.desktop" "$APPDIR/usr/share/applications/blechfussball.desktop"
cp "$ICON" "$APPDIR/blechfussball.png"
cp "$ICON" "$APPDIR/usr/share/icons/hicolor/256x256/apps/blechfussball.png"
cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
HERE=$(dirname "$(readlink -f "$0")")
exec "$HERE/usr/bin/blechfussball" "$@"
EOF
chmod 755 "$APPDIR/AppRun"
TOOL=${APPIMAGETOOL:-$HOME/.bf/appimagetool-x86_64.AppImage}
if [ ! -s "$TOOL" ]; then
  mkdir -p "$(dirname "$TOOL")"
  curl -sL --retry 2 -o "$TOOL" "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage"
fi
chmod +x "$TOOL"
cd "$WORK"
"$TOOL" --appimage-extract > "$WORK/extract.log" 2>&1
ARCH=x86_64 ./squashfs-root/AppRun "$APPDIR" "$DIST/Blechfussball-Alpha-x86_64.AppImage" > "$WORK/appimage.log" 2>&1 || { echo "APPIMAGE FAIL"; tail -25 "$WORK/appimage.log"; exit 1; }
chmod 755 "$DIST/Blechfussball-Alpha-x86_64.AppImage"
ls -l "$DIST/Blechfussball-Alpha-x86_64.AppImage"
echo BUILD_DONE
