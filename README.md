# D11

A chip sound instrument with 56 presets sorted by instrument and a retro screen. It comes as a VST3 plugin for Windows, macOS and Linux, and as a program of its own for Windows and macOS.

![The screen](docs/screen.png)

| | Plugin | Program | |
|---|---|---|---|
| Windows (64 bit) | yes | yes | tested |
| macOS 11 or newer (Apple and Intel chips) | yes | yes | tested |
| Linux (64 bit, X11) | yes | no | tested |
| Android 13 or newer | no | yes, an app | tested, see [android](android/README.md) |
| iPadOS and iOS 16 or newer | no | yes, an app to build yourself | tested on an iPad, see [ios](ios/README.md) |

## Installing it

Download the zip for your system from [Releases](https://github.com/tuncersahinci/D11/releases) and unzip it.

- **Windows:** copy `D11.vst3` to `C:\Program Files\Common Files\VST3`. `D11.exe` runs from anywhere.
- **macOS:** copy `D11.vst3` to `~/Library/Audio/Plug-Ins/VST3` and `D11.app` to Applications. They are not signed with an Apple developer account, so macOS blocks them when they were downloaded. To allow just these two, in Terminal:

      xattr -cr ~/Library/Audio/Plug-Ins/VST3/D11.vst3 "/Applications/D11.app"

- **Linux:** copy `D11.vst3` to `~/.vst3`.

## Playing it

- **Left:** the categories: leads, winds, brass, keys, plucks, chords and pads, bass, drums, and MINE for your own sounds.
- **List:** click a sound. The arrows at the top go through all of them.
- **Settings on the right:** drag a row, or use the mouse wheel on it. The name box shows the value while you drag.
- **SAVE IT** keeps the sound as it is now under MINE. `x`, then `?`, removes it.
- **TYPE:** play with the computer keyboard. The piano shows which key plays which note. Always on when the program starts; in the plugin, click TYPE first.
- **Your own keys:** right-click a note, then press the key that should play it (Backspace: no key, Esc: leave it). Right-click TYPE to get the usual keys back.
- **OCT:** `-` and `+` move the piano and the typing by an octave, a click on the number goes back to 0. The left and right arrow keys do the same while TYPE is on.
- **Undo:** Ctrl+Z takes back the last thing you did, Ctrl+Y or Ctrl+Shift+Z brings it back (on a Mac also with Cmd): settings, choosing a sound, saving or removing your own, changed keys. A whole drag is one step, and 100 steps are kept. In a plugin host, click the plugin's screen first.
- **MIDI keyboards:** the program listens to every one that is connected.
- **Drums:** kick C2 (36), snare D2 (38), hat F#2 (42), crash C#3 (49). Coloured dots mark them on the piano.
- **Slide:** above zero, the sound plays one note at a time and glides between notes that overlap.
- In a plugin host the echo follows the tempo of the project, and every setting can be automated.

Your own sounds and keys are kept in `Documents\D11` (Windows), `~/Library/Application Support/D11` (macOS) or `~/.config/D11` (Linux).

## Building it

Everything is built on Windows, for all three systems. From Git Bash, in this folder, with Python installed:

    bash tools/get_compiler.sh      # once: the portable Zig compiler, about 100 MB, not kept in git
    bash build.sh                   # makes the plugin, the programs and a zip for each system in build/

## Testing it

    bash test/build.sh
    bash test/run.sh

Silent and without a window, on Windows: loads the plugin like a music program does, plays every preset, clicks and types on the screen, runs the program, and compares every preset with the stored reference. Needs NumPy and Pillow. On a Mac, `"D11.app/Contents/MacOS/D11" --test` checks the program's sound, screen and keyboard, also silently.

## What is where

| | |
|---|---|
| `src/engine.h`, `src/presets.h` | the sound: chip voices, bells, drums, echo, and the 56 presets |
| `src/screen.h` | the screen, drawn pixel by pixel, and the typing |
| `src/core.h` | what the plugin and the program share |
| `src/plugin.cpp`, `src/main.cpp` | the VST3 side, and the program |
| `src/windows.cpp`, `src/mac.cpp`, `src/linux.cpp` | windows, sound, MIDI and files on each system |
| `src/font.bin` | the pixel font (Pixel Operator), written by `tools/make_font.py` |
| `res/` | the icon, drawn by `tools/make_icon.py` |
| `android/` | the Android app: the same sound and screen, with touch keys, USB and Bluetooth MIDI, an arpeggiator, a looper and recording |
| `ios/` | the same app for iPad and iPhone |
| `mobile/` | what both of these apps share, and its tests: `bash mobile/test.sh` |
| `tools/pack.py` | puts the results into the shapes each system wants |
| `vst3/` | Steinberg's VST3 interfaces, MIT licence |

## Licence

[MIT](LICENSE): use it, change it and pass it on, as long as the copyright notice stays with it. The VST3 interfaces in `vst3/` are by Steinberg, also under the MIT licence.
