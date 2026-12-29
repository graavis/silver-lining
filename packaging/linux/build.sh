#!/bin/sh
# SPDX-FileCopyrightText: 2026 Dāvis (graavis)
# SPDX-License-Identifier: AGPL-3.0-only
# Makes dist/Silver-Lining-<version>-Linux.tar.gz from the built plugin.
set -eu
cd "$(dirname "$0")/../.."
V="$(sed -n 's/^project(SilverLining VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"; N="Silver-Lining-$V-Linux"; D="build/package/$N"
rm -rf build/package; mkdir -p "$D" dist; cp -R "build/SilverLining_artefacts/Release/VST3/Silver Lining.vst3" "$D/"
mkdir -p "$D/Silver Lining.vst3/Contents/Resources"; cat LICENSE THIRD-PARTY-LICENSES.txt > "$D/Silver Lining.vst3/Contents/Resources/Licenses.txt"
strip --strip-unneeded "$D/Silver Lining.vst3/Contents/x86_64-linux/Silver Lining.so"
sed "s/@VERSION@/$V/" packaging/linux/README.txt > "$D/README.txt"; cp packaging/linux/install.sh "$D/"; chmod +x "$D/install.sh"
tar --owner=0 --group=0 -C build/package -czf "dist/$N.tar.gz" "$N"
