import SwiftUI

/// The settings. The sound stays on, to try them.
struct SettingsScreen: View {
    @ObservedObject var session: Session
    @ObservedObject var settings: Settings
    @ObservedObject var bluetooth: BluetoothPiano
    let close: () -> Void

    init(_ session: Session, close: @escaping () -> Void) {
        self.session = session
        settings = session.settings
        bluetooth = session.bluetooth
        self.close = close
    }

    var body: some View {
        NavigationStack {
            Form {
                keyboards
                search
                keys
                rhythm
                sound
            }
            .navigationTitle("Settings")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Done", action: close) } }
        }
        .tint(Color(red: 1, green: 0.76, blue: 0.29))
        .preferredColorScheme(.dark)
        .onDisappear { bluetooth.stopLooking() }
    }

    private var keys: some View {
        Section {
            Picker("Loudness", selection: $settings.evenTouch) {
                Text("Louder Toward the Front").tag(false)
                Text("Always the Same").tag(true)
            }
            LabeledContent("Key Size") {
                Picker("Key Size", selection: $settings.keySize) { ForEach(Settings.KeySize.allCases, id: \.self) { Text($0.name) } }
                    .pickerStyle(.segmented)
                    .fixedSize()
            }
        } header: { Text("Keys on the Screen") }
    }

    private var rhythm: some View {
        Section {
            Toggle("Metronome", isOn: $settings.metronome)
            Toggle("Count-In Before a Loop", isOn: $settings.countIn)
        } header: { Text("Rhythm") } footer: { Text("Both follow the BPM. You hear the clicks, but they are never in a loop or a recording. A loop started with them ends on the beat.") }
    }

    private var sound: some View {
        Section {
            Toggle("Keep Playing in the Background", isOn: $settings.background)
        } header: { Text("Sound") } footer: { Text("For a connected keyboard, a loop or a recording while you use another app. It stops after ten quiet minutes, to save the battery.") }
    }

    private var keyboards: some View {
        Section {
            if session.devices.isEmpty { Text("None").foregroundStyle(.secondary) }
            ForEach(session.devices, id: \.self) { device in
                HStack {
                    Label(device.name, systemImage: "pianokeys")
                    Spacer()
                    if device.bluetooth { Button("Disconnect", role: .destructive) { bluetooth.forget() }.buttonStyle(.borderless) }
                }
            }
        } header: { Text("Connected Keyboards") } footer: { Text("A USB keyboard connects by itself when it is plugged in.") }
    }

    private var search: some View {
        Section {
            if bluetooth.refused {
                Button("Allow Bluetooth in Settings") { UIApplication.shared.open(URL(string: UIApplication.openSettingsURLString)!) }
            } else if bluetooth.state == .looking {
                HStack { Text("Looking…").foregroundStyle(.secondary); Spacer(); ProgressView() }
            } else {
                Button { bluetooth.look() } label: { Label("Find a Bluetooth Keyboard", systemImage: "dot.radiowaves.left.and.right") }
            }
            ForEach(bluetooth.found) { piano in
                Button { bluetooth.connect(piano.id) } label: {
                    HStack { Text(piano.name); Spacer(); if bluetooth.state == .connecting(piano.id) { ProgressView() } else { Text("Connect").foregroundStyle(.secondary) } }
                }
                .disabled(isConnecting)
            }
        } header: { Text("Bluetooth") } footer: { Text(hint) }
    }

    private var isConnecting: Bool { if case .connecting = bluetooth.state { return true } else { return false } }

    private var hint: String {
        if case .failed(let why) = bluetooth.state { return why }
        if bluetooth.off { return "Bluetooth is switched off." }
        return "Switch the keyboard's Bluetooth on, and make sure no other app or phone is connected to it. It needs no pairing in the Settings app, and next time it connects by itself."
    }
}
