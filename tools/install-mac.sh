#!/bin/sh
# SPDX-FileCopyrightText: 2026 Dāvis (graavis)
# SPDX-License-Identifier: AGPL-3.0-only
# Signs the built plugins for this Mac only (ad-hoc) and installs them for the current user.
# Replaces only earlier Silver Lining builds.
set -e
cd "$(dirname "$0")/.."
A="build/SilverLining_artefacts/Release"; P="$HOME/Library/Audio/Plug-Ins"
put() {
  codesign --force --sign - "$1"
  mkdir -p "$(dirname "$2")"
  [ -e "$2" ] && rm -rf "$2"
  ditto "$1" "$2"
  codesign --verify --deep --strict "$2" && echo "installed: $2"
}
put "$A/AU/Silver Lining.component" "$P/Components/Silver Lining.component"
put "$A/VST3/Silver Lining.vst3" "$P/VST3/Silver Lining.vst3"
