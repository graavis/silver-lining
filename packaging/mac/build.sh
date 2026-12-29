#!/bin/sh
# SPDX-FileCopyrightText: 2026 Dāvis (graavis)
# SPDX-License-Identifier: AGPL-3.0-only
# Makes dist/Silver-Lining-<version>.pkg from the built plugins.  packaging/mac/build.sh
# Signed for no one in particular (ad-hoc). With Apple certificates: SIGN_APP="Developer ID Application: ..." SIGN_PKG="Developer ID Installer: ..."
set -eu
cd "$(dirname "$0")/../.."
V="$(sed -n 's/^project(SilverLining VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
A="build/SilverLining_artefacts/Release"; B="build/pkg"; rm -rf "$B"; mkdir -p "$B/root/Components" "$B/root/VST3" "$B/res" dist
ditto "$A/AU/Silver Lining.component" "$B/root/Components/Silver Lining.component"
ditto "$A/VST3/Silver Lining.vst3" "$B/root/VST3/Silver Lining.vst3"
for p in "$B/root/Components/Silver Lining.component" "$B/root/VST3/Silver Lining.vst3"; do
  mkdir -p "$p/Contents/Resources"; cat LICENSE THIRD-PARTY-LICENSES.txt > "$p/Contents/Resources/Licenses.txt"
  codesign --force --timestamp=none --sign "${SIGN_APP:--}" "$p"; codesign --verify --strict "$p"
done
# never "relocatable": otherwise macOS may update a copy it finds elsewhere, such as in a build folder
pkgbuild --analyze --root "$B/root" "$B/parts.plist" >/dev/null
i=0; while /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$B/parts.plist" 2>/dev/null; do
  /usr/libexec/PlistBuddy -c "Set :$i:BundleIsVersionChecked false" "$B/parts.plist"; i=$((i + 1)); done
[ "$i" = 2 ] || { echo "expected 2 plugins, found $i"; exit 1; }
cp packaging/mac/welcome.html "$B/res/"
chmod +x packaging/mac/scripts/postinstall
pkgbuild --root "$B/root" --component-plist "$B/parts.plist" --scripts packaging/mac/scripts --identifier com.davis.silverlining.pkg \
  --version "$V" --install-location "/Library/Audio/Plug-Ins" "$B/Component.pkg"
productbuild --distribution packaging/mac/distribution.xml --package-path "$B" --resources "$B/res" ${SIGN_PKG:+--sign "$SIGN_PKG"} "dist/Silver-Lining-$V-Mac.pkg"
