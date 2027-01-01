# D11 for Android

The engine, presets and screen of `../src`, unchanged, with what a phone needs around them. Most of that is in `../mobile`, shared with the [iOS app](../ios/README.md). Android 13 or newer, 64 bit ARM.

![The app](../docs/android.png)

- **Keys on the screen**, several at once. Further down on a key is louder. The small keyboard above shows all 88 and moves the big one.
- **A MIDI keyboard on USB** plays when it is plugged in, with touch and the sustain pedal.
- **ARP** plays the held notes one after the other: up, down, both, random, or CHIP, so fast that they melt into a chord. The pedal keeps it going.
- **BPM**: tap `-` and `+`, or drag. Also sets the echo.
- **LOOP**: tap to start, tap to end, and it repeats, up to a minute. Tap again to add on top, hold to clear. With ARP on it ends on the beat.
- **REC** saves what you hear to Music/D11 as .m4a; tap the message to share it.
- **SOUND / KEYS** switches between the settings and big keys where both don't fit.

## Building

Needs JDK 17 and the Android SDK (`ANDROID_HOME`) with platform 36, NDK 29.0.14206865 and CMake 3.31.6. In this folder:

    ./gradlew assembleRelease      # app/build/outputs/apk/release/app-release.apk
    bash ../mobile/test.sh         # the sound, without a phone

Without a key of your own it is signed with the debug key of this computer. For a release: `-Pdd11.keystore=FILE -Pdd11.password=...`, alias `dd11`.

The debug build brings a fake MIDI piano and fake fingers to test with, see `app/src/debug`.

## What is where

| | |
|---|---|
| `../mobile/rig.h` | everything between keys and samples; `arp.h`, `looper.h`, `midi.h`, `recorder.h` are its parts |
| `../mobile/panel.h` | the original screen without its piano, and the extra row of controls |
| `cpp/app.cpp` | sound out (Oboe) and the bridge to Kotlin |
| `Session.kt` | keeps sound and MIDI alive while any screen of the app shows |
| `SynthView.kt`, `Piano.kt` | layout, touch, the keys |

The app contains [Oboe](https://github.com/google/oboe) (Apache License 2.0).
