#!/bin/sh
set -eu
cd "$(dirname "$0")"
[ -x build/daynote ] || make
prefix="$HOME/.local"
menu="$prefix/share/applications/daynote.desktop"
install -Dm755 build/daynote "$prefix/bin/daynote.new"
mv "$prefix/bin/daynote.new" "$prefix/bin/daynote"
install -Dm644 assets/daynote.svg "$prefix/share/icons/hicolor/scalable/apps/daynote.svg"
# Notify running desktops even when the scalable/apps directory already exists.
touch "$prefix/share/icons/hicolor"
install -Dm644 assets/daynote.desktop "$menu"
sed -i "s|^Exec=.*|Exec=\"$prefix/bin/daynote\"|" "$menu"
install -Dm644 "$menu" "$HOME/.config/autostart/daynote.desktop"
sed -i 's/^Exec=.*/& --background/' "$HOME/.config/autostart/daynote.desktop"
update-desktop-database "$prefix/share/applications" || :
echo "日笺已安装。请从应用菜单打开。"
