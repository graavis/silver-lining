# Silver Lining

Three knobs that make music sound better, at the same loudness.

![The Silver Lining window](docs/window.png)

Put it on a song, a group or a single track, pick a flavor and drag the shapes. The volume is matched to what went in, so what you hear is the sound changing and not just getting louder.

| Knob | What it does |
|---|---|
| **Clean** | Listens to the music and evens it out: less mud, less harshness, a more balanced tone. |
| **Heat** | Saturation and compression: warmer, thicker, more glued together. |
| **Air** | Adds new high end and width: brighter, more open. |

| Flavor | Character |
|---|---|
| **A Warm** | Thick lows and a soft top |
| **B Punch** | Tight, forward, drums jump out |
| **C Shine** | Bright, wide and open |
| **D Dirt** | Dense and gritty, crunchy when Heat is all the way up |

Drag a shape up or right for more, down or left for less. Hold Shift for fine moves, double-click to go back to the flavor's own setting. The scroll wheel and arrow keys work too. Drag the bottom right corner to resize the window.

With all three knobs at 0 the sound passes through untouched. Silver Lining adds about 3 ms of delay, and music apps make up for it on playback.

## Install

Close your music app, download the zip for your system from [Releases](../../releases), unzip it and copy the plugin:

| System | Format | Copy to |
|---|---|---|
| Mac, macOS 11 or later, Apple silicon or Intel | Audio Unit: `Silver Lining.component` | `~/Library/Audio/Plug-Ins/Components` |
| | VST3: `Silver Lining.vst3` | `~/Library/Audio/Plug-Ins/VST3` |
| Windows 10 or 11, 64-bit | VST3: the whole `Silver Lining.vst3` folder | `C:\Program Files\Common Files\VST3` |
| Linux, 64-bit Intel or AMD, glibc 2.35 or later | VST3: the whole `Silver Lining.vst3` folder | `~/.vst3` |

In Logic it is under Audio FX > Audio Units > Dāvis.

**Mac:** the plugin is not signed with an Apple Developer ID, so macOS blocks it after a download. Once it is in place, open Terminal and run these two lines, then start your music app again:

    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Silver Lining.component"
    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Silver Lining.vst3"

This tells macOS that you trust these two files. Only do it for a copy you downloaded from this page. You can check your download against `SHA256SUMS.txt` in the same release.

## What has been tested

- **Mac:** used on an Apple silicon Mac, in a test host and with Apple's `auval`.
- **Windows and Linux:** built and checked by machines only. No person has used it there yet.

If something is wrong, please [open an issue](../../issues).

## Build

You need CMake 3.22 or later and a C++17 compiler: Xcode or its command line tools, Visual Studio 2022, or GCC. On Linux, also the packages listed in [the workflow](.github/workflows/build.yml).

    git clone --recurse-submodules <address of this repository>
    cd silver-lining
    cmake -S . -B build
    cmake --build build --config Release --parallel --target SilverLining_All

The plugins end up in `build/SilverLining_artefacts/Release`. On a Mac, `tools/install-mac.sh` signs them for that Mac and installs them.

| Where | What |
|---|---|
| `src/dsp` | The sound engine, plain C++17 with no framework |
| `src/plugin` | The plugin (`Processor.h`), its window (`Editor.h`), the living shapes (`Stage.h`), the update notice (`Updates.h`) |
| `tools/test.sh` | Builds and runs all engine tests with only a C++ compiler |
| `tools/hosttest.cpp` | Loads the finished plugin like a music app does |
| `tools/uitest.cpp` | Draws the window in many states and checks its controls |
| `tools/updatetest.cpp` | Checks the update notice against a fake server on your own computer |
| `tools/measure.cpp`, `tools/thd.cpp`, `tools/song.sh` | Tuning tools |
| `tools/use-version.sh` | Puts an older build from a local `releases` folder back on a Mac |

**Update notice.** Silver Lining can show a small notice when a newer version is out. It asks GitHub for the newest version number at most once a day, only when you open its window, and sends nothing about you or your music. It never downloads or installs anything. It is off while `SILVERLINING_UPDATE_REPO` in `CMakeLists.txt` is empty, and then the plugin never uses the network. To see the notice while developing, start your music app with `SILVERLINING_FAKE_UPDATE=9.9.9` in its environment.

**Releases.** Pushing a tag such as `v0.5.0` that matches the version in `CMakeLists.txt` builds everything and prepares a draft release. Nothing is public until a person publishes the draft.

## License

Silver Lining is free software under the [GNU Affero General Public License, version 3](LICENSE). You can use, study, share and change it. If you share a changed version, share its source code under the same license.

It is built with [JUCE](https://juce.com), also under the AGPLv3. The typeface is [Unbounded](https://github.com/googlefonts/unbounded), under the [SIL Open Font License](assets/font/OFL.txt). These and all other parts are listed in [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt).

VST is a registered trademark of Steinberg Media Technologies GmbH.
