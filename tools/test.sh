#!/bin/sh
# Builds and runs every engine test with only a C++ compiler.
# Independent parts run side by side; the speed test runs alone afterwards so its numbers are honest.
cd "$(dirname "$0")/.." || exit 1
mkdir -p build-test/log && rm -f build-test/log/*.txt
${CXX:-c++} -std=c++17 -O3 -Wall -Wextra src/dsp/Engine.cpp tools/sltest.cpp -o build-test/sltest || exit 1
{ for r in 96000 48000 44100; do for s in sine noise pink drums overdrums mix hot; do echo "7 $r $s"; echo "1 $r $s"; done; done
  for n in 2 3 4 5 8; do echo "$n"; done; } |
xargs -P "${JOBS:-10}" -I{} sh -c 'set -- $1; f="build-test/log/$1-$2-$3.txt"; ./build-test/sltest "$@" > "$f" 2>&1 || echo "PART FAILED: $*" >> "$f"' _ {}
./build-test/sltest 6 > build-test/log/6.txt 2>&1 || echo "PART FAILED: 6" >> build-test/log/6.txt
cat build-test/log/*.txt | grep -v '^$'
! grep -q "PART FAILED" build-test/log/*.txt
