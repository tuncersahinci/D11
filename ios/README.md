# D11 for iPad and iPhone

The engine, presets and screen of `../src`, unchanged, and what they share with the Android app in `../mobile`. iOS 16 or newer.

![The app](../docs/ios.png)

It plays like the [Android app](../android/README.md): touch keys, MIDI keyboards, ARP, BPM, LOOP and REC. What is different:

- **Bluetooth MIDI keyboards:** tap the gear, then Find a Bluetooth Keyboard. Next time it connects by itself. The same screen lists what is connected. USB keyboards connect by themselves.
- **Also behind the gear:** the size of the keys, whether they are louder toward the front or always the same, a metronome, four clicks before a loop, and sound that goes on while another app is in front. The clicks are never in a loop or a recording.
- **REC** saves an .m4a that the Files app shows under On My iPad, D11; tap the message to share it.
- **LOOP:** tap, play, tap END LOOP, and it repeats while you play along. ADD MORE records on top until DONE. CLEAR throws it away.
- It also sounds with the silent switch on, and along with music from other apps.
- **Chords with four or five fingers** on an iPad can be taken for a gesture that leaves the app. Settings, Multitasking & Gestures, Four & Five Finger Gestures turns that off.

## Building

Needs Xcode and [XcodeGen](https://github.com/yonaskolb/XcodeGen) (`brew install xcodegen`). In this folder:

    bash generate.sh               # makes D11.xcodeproj
    bash generate.sh TEAMID        # the same, for a real iPad or iPhone: with your Apple team

Then open `D11.xcodeproj` and run it. `bash ../mobile/test.sh` checks the sound without a device.

## What is where

| | |
|---|---|
| `App/Synth.mm` | sound out (AVAudioEngine) and the bridge to Swift |
| `App/Session.swift` | sound, MIDI and recording while the app is in front, or longer if the player wants that |
| `App/SynthView.swift`, `App/Piano.swift` | layout, touch, the keys |
| `App/MidiInput.swift`, `App/BluetoothPiano.swift` | every connected MIDI keyboard; finding one on Bluetooth and keeping it |
| `App/Settings.swift`, `App/SettingsScreen.swift` | what the player has chosen, and the screen for it |
| `App/Takes.swift` | recordings |
