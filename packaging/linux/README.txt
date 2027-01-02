Silver Lining @VERSION@ for Linux
Three knobs that make music sound better.

You need: 64-bit Linux on an Intel or AMD computer, from about 2022 or later (glibc 2.35, such as Ubuntu 22.04, Debian 12 or
Fedora 36), and a music app that loads VST3 effects, such as REAPER, Bitwig Studio or Ardour.

To install
1. Close your music app.
2. Open a terminal in this folder and run:  ./install.sh
   It puts Silver Lining in ~/.vst3 and removes every older copy. Your songs, settings and presets stay.
   Or copy the "Silver Lining.vst3" folder into ~/.vst3 yourself.
3. Open your music app and find Silver Lining among the VST3 effects. If it is missing, rescan plug-ins.

To remove it:  ./install.sh remove

License
Silver Lining is free software under the GNU AGPL, version 3. The source code is at https://github.com/graavis/silver-lining
All licenses are in "Silver Lining.vst3/Contents/Resources/Licenses.txt".
VST is a registered trademark of Steinberg Media Technologies GmbH.
