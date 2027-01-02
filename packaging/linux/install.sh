#!/bin/sh
# SPDX-FileCopyrightText: 2026 Dāvis (graavis)
# SPDX-License-Identifier: AGPL-3.0-only
# Installs Silver Lining for you alone, in ~/.vst3, and removes every older copy. Needs administrator rights only if an older copy is
# in a system folder.
#   ./install.sh            install or update
#   ./install.sh remove     remove
set -eu
N="Silver Lining.vst3"; from="$(cd "$(dirname "$0")" && pwd)/$N"; dir="${HOME:?}/.vst3"; to="$dir/$N"
if [ "${1:-}" = remove ]; then rm -rf "$to"; echo "Silver Lining is removed."; exit 0; fi
[ "$(uname -m)" = x86_64 ] || { echo "Silver Lining needs a 64-bit Intel or AMD computer; this one is $(uname -m)."; exit 1; }
[ -f "$from/Contents/x86_64-linux/Silver Lining.so" ] || { echo "$N should be next to this script. Unpack the whole download first."; exit 1; }

# Every other Silver Lining, whatever its file is called. The plug-in's own ID, which ends in these digits, decides, not the name.
older() {
  for d in "$dir/" /usr/lib/vst3/ /usr/lib64/vst3/ /usr/local/lib/vst3/; do
    [ ! -d "$d" ] || find "$d" -mindepth 1 -maxdepth 4 -name "*.vst3" -prune -print 2>/dev/null
  done | while IFS= read -r p; do
    [ "$p" = "$to" ] || ! grep -qi '"CID": *"[0-9A-F]*4476697353764C6E"' "$p/Contents/Resources/moduleinfo.json" 2>/dev/null || printf '%s\n' "$p"
  done
}
mkdir -p "$dir"; rm -rf "$to.new"; cp -R "$from" "$to.new"
left="$(older)"
if [ -n "$left" ]; then
  while IFS= read -r p <&3; do
    echo "Removing an older Silver Lining: $p"
    rm -rf "$p" 2>/dev/null || { echo "That one is in a system folder, so this needs your administrator password."; sudo rm -rf "$p" || true; }
  done 3<<END
$left
END
  left="$(older)"
  [ -z "$left" ] || { rm -rf "$to.new"; echo "Nothing was installed, because this older copy could not be removed:"; echo "$left"; exit 1; }
fi
rm -rf "$to"; mv "$to.new" "$to"

# Music apps keep presets in a folder named after the plug-in's maker, which was "Dāvis" up to 0.4.2 (some apps garbled the ā).
# Copies them to the new maker's folder the first time. The old ones stay where they are.
new="$dir/presets/internetadraugi/Silver Lining"
if [ ! -e "$new" ]; then
  for old in "$dir/presets"/D*vis/"Silver Lining"; do [ ! -d "$old" ] || { mkdir -p "$new"; cp -Rp "$old/." "$new/"; }; done
fi
echo "Silver Lining is installed in $to"
echo "Restart your music app. If Silver Lining is missing there, rescan plug-ins."
