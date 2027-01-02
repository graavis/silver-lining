<div align="center">

<img src="docs/pictures/hero.webp" width="842" alt="The Silver Lining window, with three pastel shapes wobbling to music while it switches between four flavors">

# Silver Lining

**Three knobs for when your song is bad and your mix is also bad.**<br>
Maybe this can save it. No guarantees.

[**Get it for Mac**](../../releases/latest/download/Silver-Lining-Mac.pkg) &nbsp;·&nbsp; [**Windows**](../../releases/latest/download/Silver-Lining-Windows.zip) &nbsp;·&nbsp; [**Linux**](../../releases/latest/download/Silver-Lining-Linux.tar.gz)

Free. Audio Unit and VST3. [How to install it](#install)

</div>

## Hi, I'm Dāvis and I can't code

Not in a modest way. I know nothing about coding, and I barely know anything about vibe-coding, which is supposed to be the version for people who know nothing about coding.

So I have to be upfront: an AI (Claude) wrote the code. I did the other half, which was listening to it, squinting at it and saying no. The goal was as little slop as possible. Genuine thought was attempted, and in places you can see it.

Silver Lining goes on a song, a group or a single track. Pick a flavor, drag the shapes, stop when it sounds good. It matches the loudness to what went in, so you can't be fooled by "louder", which is the oldest trick in the plugin business.

## Hear it

<div align="center">

<a href="docs/listen/tour.mp4?raw=true"><img src="docs/pictures/off.webp" width="560" alt="Silver Lining switched off and gray. Click to download the before and after video."></a>

**[▶ Get the before and after](docs/listen/tour.mp4?raw=true)** (35 seconds, sound on, small video)

</div>

First you get the song with Silver Lining off, all gray and sad. Then it comes on and goes through A, B, C and D. Same four bars every time, and no knobs were touched.

GitHub refuses to play files from a page like this one, so a click downloads a small video and you play it yourself, like it's 2004. The whole song, one version at a time:

| | | What to listen for |
|---|---|---|
| ▶ | [**Before**](docs/listen/before.mp4?raw=true) | Mud, a blanket over the speakers, everyone standing in the same spot |
| ▶ | [**A Warm**](docs/listen/a-warm.mp4?raw=true) | Thicker, rounder, softer on top |
| ▶ | [**B Punch**](docs/listen/b-punch.mp4?raw=true) | Less mud, and the drums step forward |
| ▶ | [**C Shine**](docs/listen/c-shine.mp4?raw=true) | The blanket comes off |
| ▶ | [**D Dirt**](docs/listen/d-dirt.mp4?raw=true) | The middle gets dense and a bit rude |

<sub>About the song: it's called "The Cloud Has Never Been to Illinois (It Is a Linux Server)". Nobody played it. It's twinkly guitars, bass, drums and the legally required trumpet, all calculated by a script and then mixed badly on purpose. Everything you hear and see in the videos is the real plugin at its default settings, and all five versions are within 0.6 LU of each other in loudness.</sub>

## The knobs

They are shapes. Bigger shape, more of the thing.

| | | |
|---|---|---|
| 🟡 | **Clean** | Listens to the music and evens it out: less mud, less harshness, a more balanced tone. The responsible one. |
| 🔴 | **Heat** | Saturation and compression: warmer, thicker, more glued together. Also hides three small tricks that keep the drums punching and help deep bass show up on speakers that don't have any. |
| 🔵 | **Air** | Adds new high end and width: brighter, more open. Too much of it is a lot. |

<div align="center">
<img src="docs/pictures/knobs-0.webp" width="410" alt="All three knobs at 0: small, calm shapes that don't touch"> <img src="docs/pictures/knobs-100.webp" width="410" alt="All three knobs at 100: big shapes piled on top of each other">

<sub>Left: everything at 0, the sound passes through untouched. Right: everything at 100, which is meant to be too much.</sub>
</div>

Drag a shape up or right for more, down or left for less. Hold Shift for fine moves and double-click to go back to the flavor's own setting. The scroll wheel and arrow keys work too. Drag the bottom right corner to resize the window.

It adds about 3 ms of delay, which music apps make up for on playback.

## The flavors

Each one is a different sound with its own starting point, and its own colors, because that was important to me.

| | |
|:---:|:---:|
| <a href="docs/listen/a-warm.mp4?raw=true"><img src="docs/pictures/a-warm.webp" alt="A Warm: yellow, coral and blue"></a><br>**A Warm**<br>Thick lows and a soft top | <a href="docs/listen/b-punch.mp4?raw=true"><img src="docs/pictures/b-punch.webp" alt="B Punch: pink, orange and lilac"></a><br>**B Punch**<br>Tight, forward, drums jump out |
| <a href="docs/listen/c-shine.mp4?raw=true"><img src="docs/pictures/c-shine.webp" alt="C Shine: mint, sky blue and pink"></a><br>**C Shine**<br>Bright, wide and open | <a href="docs/listen/d-dirt.mp4?raw=true"><img src="docs/pictures/d-dirt.webp" alt="D Dirt: peach, green and blue"></a><br>**D Dirt**<br>Dense and gritty, crunchy when Heat is all the way up |

## Evidence of genuine thought

My contribution to the engineering, more or less in full:

1. **Version one did too little.** Everything was so polite that only C, cranked all the way up, sounded kind of OK. So the whole thing got a lot stronger.
2. **D was a bit much.** It got thicker and less fuzzy. The crunch is still there, near the top of Heat, for people who go looking.
3. **A was way too scooped.** Fixed.
4. **C was 10% too bright.** That was the actual note. It is now 10% less bright.
5. **I had no opinion on B and D by then,** so they were left alone. Knowing when to stop is also a skill.
6. **There was a bleak black and red design.** It was ugly. The rules since then: white, grainy, pastel, friendly shapes.
7. **The little x that closes the update notice** needed to be centered, and then it needed a red circle. I stand by this.

The robot, to be fair, brought a few hundred automatic checks of the sound alone: that zero really means zero, that the loudness stays matched, that nothing clicks when you switch flavors.

## Install

Close your music app and get the download for your system:

| | Mac | Windows | Linux |
|---|---|---|---|
| Download | [Silver-Lining-Mac.pkg](../../releases/latest/download/Silver-Lining-Mac.pkg) | [Silver-Lining-Windows.zip](../../releases/latest/download/Silver-Lining-Windows.zip) | [Silver-Lining-Linux.tar.gz](../../releases/latest/download/Silver-Lining-Linux.tar.gz) |
| Format | Audio Unit and VST3 | VST3 | VST3 |
| Needs | macOS 11 or later, Apple silicon or Intel | 64-bit Windows 10 or 11 | A 64-bit Intel or AMD computer and glibc 2.35 or later, such as Ubuntu 22.04, Debian 12 or Fedora 36 |

The Mac and Windows installers are not signed, because signing costs money and this is free. Your computer will act like you're about to do something terrible the first time. Here's how to get past it:

- **Mac:** open the `.pkg`. If macOS blocks it, go to System Settings > Privacy & Security and choose Open Anyway. In Logic, Silver Lining is then under Audio FX > Audio Units > internetadraugi (up to version 0.4.2: Dāvis).
- **Windows:** unzip, and open the `.exe`. If Windows says it protected your PC, choose More info, then Run anyway.
- **Linux:** unpack the download. In a terminal in that folder, run `./install.sh`. It puts Silver Lining in `~/.vst3` and needs no administrator rights. `./install.sh remove` takes it out again.

Updating? Install over the old version. The installer removes every older copy of Silver Lining and keeps your songs, settings and presets. You can check your download against `SHA256SUMS.txt` under [Releases](../../releases).

<img align="right" src="docs/pictures/update-notice.webp" width="330" alt="Silver Lining with a small pink blob in the corner that says a new version is out">

**It tells you when there's a new version.** A small blob shows up in the corner with a download link. That's all it does: it asks GitHub for the newest version number at most once a day, only when you open the window, and sends nothing about you or your music.

<br clear="right">

## What has been tested

- **Mac:** used on an Apple silicon Mac, in a test host and with Apple's `auval`.
- **Windows and Linux:** built, installed and checked by machines only. No person has used it there yet. You could be the first, which is either an honor or a warning.

If something is wrong, please [open an issue](../../issues). Describe it in normal words. I won't understand the other kind.

## For people who can code

I've been told this part is important.

<details>
<summary><b>Build it yourself, and where everything is</b></summary>
<br>

You need CMake 3.22 or later and a C++17 compiler: Xcode or its command line tools, Visual Studio 2022, or GCC. On Linux, also the packages listed in [the workflow](.github/workflows/build.yml).

    git clone --recurse-submodules https://github.com/graavis/silver-lining
    cd silver-lining
    cmake -S . -B build
    cmake --build build --config Release --parallel --target SilverLining_All

The plugins end up in `build/SilverLining_artefacts/Release`. On a Mac, `tools/install-mac.sh` signs them for that Mac and installs them.

| Where | What |
|---|---|
| `src/dsp` | The sound engine, plain C++17 with no framework |
| `src/plugin` | The plugin (`Processor.h`), its window (`Editor.h`), the living shapes (`Stage.h`), the update notice (`Updates.h`) |
| `packaging` | The installers for the three systems |
| `tools/test.sh` | Builds and runs all engine tests with only a C++ compiler |
| `tools/hosttest.cpp` | Loads the finished plugin like a music app does |
| `tools/uitest.cpp` | Draws the window in many states and checks its controls |
| `tools/updatetest.cpp` | Checks the update notice against a fake server on your own computer |
| `tools/measure.cpp`, `tools/thd.cpp`, `tools/song.sh` | Tuning tools |
| `tools/use-version.sh` | Puts an older build from a local `releases` folder back on a Mac |

**Update notice.** Silver Lining can show a small notice when a newer version is out. It asks GitHub for the newest version number at most once a day, only when you open its window, and sends nothing about you or your music. It never downloads or installs anything. To build a copy that never uses the network, leave `SILVERLINING_UPDATE_REPO` in `CMakeLists.txt` empty. To see the notice while developing, start your music app with `SILVERLINING_FAKE_UPDATE=9.9.9` in its environment.

**Releases.** Raise the version in `CMakeLists.txt` and push it to `main`. When the build has passed, open Actions > Prepare release > Run workflow on GitHub. It puts the tested installers in a draft under Releases. Nothing is public until a person publishes the draft.

</details>

## License

Silver Lining is free software under the [GNU Affero General Public License, version 3](LICENSE). You can use, study, share and change it. If you share a changed version, share its source code under the same license.

It is built with [JUCE](https://juce.com), also under the AGPLv3. The typeface is [Unbounded](https://github.com/googlefonts/unbounded), under the [SIL Open Font License](assets/font/OFL.txt). These and all other parts are listed in [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt).

VST is a registered trademark of Steinberg Media Technologies GmbH.
