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
part() { echo "<dict><key>RootRelativeBundlePath</key><string>$1</string><key>BundleIsRelocatable</key><false/><key>BundleIsVersionChecked</key><false/><key>BundleHasStrictIdentifier</key><true/><key>BundleOverwriteAction</key><string>upgrade</string></dict>"; }
echo "<?xml version=\"1.0\" encoding=\"UTF-8\"?><plist version=\"1.0\"><array>$(part "Components/Silver Lining.component")$(part "VST3/Silver Lining.vst3")</array></plist>" > "$B/parts.plist"
cp packaging/mac/welcome.html "$B/res/"
chmod +x packaging/mac/scripts/preinstall packaging/mac/scripts/postinstall
pkgbuild --root "$B/root" --component-plist "$B/parts.plist" --scripts packaging/mac/scripts --identifier com.davis.silverlining.pkg \
  --version "$V" --install-location "/Library/Audio/Plug-Ins" "$B/Component.pkg"
productbuild --distribution packaging/mac/distribution.xml --package-path "$B" --resources "$B/res" ${SIGN_PKG:+--sign "$SIGN_PKG"} "dist/Silver-Lining-$V-Mac.pkg"
