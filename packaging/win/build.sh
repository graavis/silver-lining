#!/bin/sh
# SPDX-FileCopyrightText: 2026 Dāvis (graavis)
# SPDX-License-Identifier: AGPL-3.0-only
# Makes dist/Silver-Lining-<version>-Windows.zip (the installer, a readme and the plain plugin) from the built plugin.
# Needs NSIS 3 and 7-Zip, and a shell such as Git Bash.
set -eu
cd "$(dirname "$0")/../.."
V="$(sed -n 's/^project(SilverLining VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"; N="Silver-Lining-$V-Windows"; D="build/package/$N"
rm -rf build/package; mkdir -p "$D" dist; cp -R "build/SilverLining_artefacts/Release/VST3/Silver Lining.vst3" "$D/"
mkdir -p "$D/Silver Lining.vst3/Contents/Resources"; cat LICENSE THIRD-PARTY-LICENSES.txt > "$D/Silver Lining.vst3/Contents/Resources/Licenses.txt"
sed "s/@VERSION@/$V/" packaging/win/README.txt | sed 's/$/\r/' > "$D/README.txt"
M="$(command -v makensis || echo '/c/Program Files (x86)/NSIS/makensis.exe')"
full() { if command -v cygpath > /dev/null; then cygpath -w "$PWD/$1"; else echo "$PWD/$1"; fi; }     # NSIS on Windows wants C:\\like\\this
SIZE="$(du -sk "$D/Silver Lining.vst3" | cut -f1)"
"$M" -V2 -INPUTCHARSET UTF8 -DVER="$V" -DSIZE="$SIZE" -DBUNDLE="$(full "$D/Silver Lining.vst3")" -DOUT="$(full "$D/Silver Lining $V Setup.exe")" packaging/win/installer.nsi
rm -f "dist/$N.zip"; (cd build/package && 7z a -tzip "../../dist/$N.zip" "$N" > /dev/null)
