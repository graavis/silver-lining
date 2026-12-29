#!/bin/sh
# SPDX-FileCopyrightText: 2026 Dāvis (graavis)
# SPDX-License-Identifier: AGPL-3.0-only
# song.sh <sltest binary> <prefix>: render the reference clip per flavor at start values, 50 and 100 (all in parallel)
cd "$(dirname "$0")/.." || exit 1; S=${SONG:-build-test/song}
i=0; for n in Warm Punch Shine Dirt; do
  for k in "20 20 20" "50 50 50" "100 100 100" start; do
    if [ "$k" = start ]; then f=$(echo "$3" | cut -d, -f$((i+1))); t=start; else f=$k; t=${k%% *}; fi
    "$1" render $S/in.f32 "$S/$2-$n-$t.f32" 44100 $f $i > "$S/$2-$n-$t.log" &
  done; i=$((i+1)); done; wait
