#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p dist
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
mkdir -p "$root/DEBIAN"
chmod 755 "$root"
cat > "$root/DEBIAN/control" <<META
Package: daynote
Version: 1.1.1
Architecture: amd64
Maintainer: DayNote <daynote@localhost>
Section: utils
Priority: optional
Depends: libc6 (>= 2.35), libstdc++6, libqt5core5a, libqt5gui5, libqt5widgets5, libqt5network5, libqt5dbus5, libqt5sql5, libqt5sql5-sqlite, libqt5svg5, libicu70, libx11-6, libglib2.0-0, gsettings-desktop-schemas
Recommends: qttranslations5-l10n, gnome-shell-extension-appindicator
Description: DayNote desktop calendar, daily tasks and sticky notes
META
install -Dm755 build/daynote "$root/usr/bin/daynote"
install -Dm644 assets/daynote.svg "$root/usr/share/icons/hicolor/scalable/apps/daynote.svg"
install -Dm644 assets/daynote.desktop "$root/usr/share/applications/daynote.desktop"
install -Dm644 README.md "$root/usr/share/doc/daynote/README.md"
install -Dm644 LICENSE "$root/usr/share/doc/daynote/copyright"
for item in LICENSE assets/daynote.svg 验证记录.md docs/images/*.png; do install -Dm644 "$item" "$root/usr/share/doc/daynote/$item"; done
dpkg-deb --root-owner-group --build "$root" dist/daynote_1.1.1_amd64.deb
