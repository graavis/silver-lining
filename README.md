# Silver Lining

Three knobs (Clean, Heat, Air) and four flavors that make music sound better at the same loudness: adaptive EQ, three-band compression, gentle saturation, exciter and width. AU and VST3, built with JUCE 9.

- `src/dsp` sound engine, plain C++17 with no framework
- `src/plugin` the plugin (`Processor.h`), its window (`Editor.h`) and the drawing of the living shapes (`Stage.h`)
- `assets/font` Unbounded, under the SIL Open Font License (`OFL.txt`), embedded in the plugin
- `tools/test.sh` builds and runs all engine tests with only a C++ compiler
- `CMakeLists.txt` builds the plugin when JUCE 9.0.7 is in `./JUCE`

## Build on a Mac

CMake 3.22 or newer, then:

    cmake -S . -B build && cmake --build build -j 8 --target SilverLining_AU SilverLining_VST3
    tools/install-mac.sh

`hosttest` loads the finished AU or VST3 like a DAW does; `uitest` draws the window in many states and checks its controls. `hosttest ... --window FOLDER` opens the real window, takes pictures and measures CPU; `--render FILE` writes audio to compare versions bit by bit.

JUCE is used under the AGPLv3 for private testing. The project's own license is still to be decided, before publishing.

## Tuning tools

- `tools/song.sh` renders a clip through every flavor at several knob settings (needs `build-test/song/in.f32`, 44.1 kHz stereo float)
- `tools/measure.cpp` compares renders with the original: tone per band, crest, dynamics, width, mono
- `tools/thd.cpp` measures distortion

## Going back to an older version

Built plugins are kept in `releases/` (not in git). `tools/use-version.sh 0.2.1` puts that version back.
