#!/bin/sh
# SPDX-FileCopyrightText: 2026 Dāvis (graavis)
# SPDX-License-Identifier: AGPL-3.0-only
# use-version.sh 0.2.1   puts a stored version from releases/ back into your plugin folders
set -e
cd "$(dirname "$0")/.."; R="releases/$1"; P="$HOME/Library/Audio/Plug-Ins"
[ -d "$R/Silver Lining.component" ] && [ -d "$R/Silver Lining.vst3" ] || { echo "stored versions:"; ls releases; exit 1; }
rm -rf "$P/Components/Silver Lining.component" "$P/VST3/Silver Lining.vst3"
ditto "$R/Silver Lining.component" "$P/Components/Silver Lining.component"; ditto "$R/Silver Lining.vst3" "$P/VST3/Silver Lining.vst3"
echo "Silver Lining $1 is installed. Restart your DAW."
