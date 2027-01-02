#!/bin/sh
# SPDX-FileCopyrightText: 2026 Dāvis (graavis)
# SPDX-License-Identifier: AGPL-3.0-only
# Puts older copies of Silver Lining, another plug-in and presets on a Mac or Linux test machine, or checks what an update left of them.
# For the build machines only: it writes to the real plug-in folders and uses sudo.  update-test.sh <plant|check>
set -eu
case "$(uname)" in
  Darwin) U="$HOME/Library/Audio/Plug-Ins/VST3"; S="/Library/Audio/Plug-Ins/VST3"; P="$HOME/Library/Audio/Presets"; kinds="vst3 component" ;;
  *) U="$HOME/.vst3"; S="/usr/lib/vst3"; P="$HOME/.vst3/presets"; kinds="vst3" ;;
esac
n="Silver Lining"
places() { u="$U"; s="$S"; [ "$1" = vst3 ] || { u="${U%VST3}Components"; s="${S%VST3}Components"; }; }
if [ "$1" = plant ]; then      # the last released version is already installed in the home folder
  for k in $kinds; do
    places "$k"; sudo mkdir -p "$s"; mkdir -p "$u/Dāvis" "$u/Other"
    cp -R "$u/$n.$k" "$u/$n 2.$k"; cp -R "$u/$n.$k" "$u/Dāvis/Renamed.$k"; sudo cp -R "$u/$n.$k" "$s/$n.$k"
    # another maker's plug-in that happens to have the same name must survive
    cp -R "$u/$n.$k" "$u/Other/$n.$k"; c="$u/Other/$n.$k/Contents"
    if [ "$(uname)" = Darwin ]; then /usr/libexec/PlistBuddy -c "Set :CFBundleIdentifier com.example.other" "$c/Info.plist"
    else sed 's/4476697353764C6E/4F74686572506C67/' "$c/Resources/moduleinfo.json" > "$c/x"; mv "$c/x" "$c/Resources/moduleinfo.json"; fi
    find "$u/" "$s/" -mindepth 1 -name "*.$k" -prune -print
  done
  for m in "Dāvis" "Dￄﾁvis" "Someone"; do mkdir -p "$P/$m/$n"; echo "$m" > "$P/$m/$n/My $m sound.vstpreset"; done
  exit 0
fi
bad=0; ok() { if eval "$2"; then echo "  ok    $1"; else echo "  FAIL  $1"; bad=1; fi; }
for k in $kinds; do
  places "$k"; found="$(find "$u/" "$s/" -mindepth 1 -name "*.$k" -prune -print 2>/dev/null | sed 's|//*|/|g' | sort)"; echo "$found"
  want="$(printf "%s\n" "$u/Other/$n.$k" "$u/$n.$k" | sort)"
  ok "$k: only the new one and the other maker's are left" '[ "$found" = "$want" ]'
done
N="$P/internetadraugi/$n"
ok "presets are in the new maker's folder" '[ -f "$N/My Dāvis sound.vstpreset" ] && [ -f "$N/My Dￄﾁvis sound.vstpreset" ] && [ "$(ls "$N" | wc -l)" -eq 2 ]'
ok "the old presets are still there" '[ -f "$P/Dāvis/$n/My Dāvis sound.vstpreset" ] && [ -f "$P/Someone/$n/My Someone sound.vstpreset" ]'
exit $bad
