# Silver Lining

Three knobs (Clean, Heat, Air) and four flavors that make music sound better at the same loudness. AU and VST3, built with JUCE 9.

- `src/dsp` sound engine, plain C++17 with no framework
- `src/plugin` JUCE wrapper and a plain temporary window
- `tools/test.sh` builds and runs all engine tests with only a C++ compiler
- `CMakeLists.txt` builds the plugin when JUCE 9.0.7 is in `./JUCE`

## Build on a Mac

CMake 3.22 or newer, then:

    cmake -S . -B build && cmake --build build -j 8 --target SilverLining_AU SilverLining_VST3
    tools/install-mac.sh

`hosttest` loads the finished AU or VST3 like a DAW does; `uitest` draws the window.

JUCE is used under the AGPLv3 for private testing. The project's own license is still to be decided, before publishing.
