# Silver Lining

Three knobs (Clean, Heat, Air) and four flavors that make music sound better at the same loudness. AU and VST3, built with JUCE 9.

- `src/dsp` sound engine, plain C++17 with no framework
- `src/plugin` JUCE wrapper and a plain temporary window
- `tools/test.sh` builds and runs all engine tests with only a C++ compiler
- `CMakeLists.txt` builds the plugin when JUCE 9.0.7 is in `./JUCE`

Status: the engine is tested. The plugin wrapper has not been compiled yet.
