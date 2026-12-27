#!/bin/sh
set -eu
prefix="$HOME/.local"
if [ -x "$prefix/bin/daynote" ];then "$prefix/bin/daynote" --quit;fi
rm -f "$prefix/bin/daynote" "$prefix/share/applications/daynote.desktop" "$prefix/share/icons/hicolor/scalable/apps/daynote.svg" "$HOME/.config/autostart/daynote.desktop"
if [ -d "$prefix/share/icons/hicolor" ]; then touch "$prefix/share/icons/hicolor"; fi
update-desktop-database "$prefix/share/applications" || :
echo "已卸载当前用户版本。数据和备份仍在 ~/.local/share/daynote/"
