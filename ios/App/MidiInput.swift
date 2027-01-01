import CoreMIDI

/// Listens to every MIDI device that is connected, and to those plugged in later.
final class MidiInput {
    struct Device: Hashable { let name: String, bluetooth: Bool }
    private let changed: ([Device]) -> Void
    private var client = MIDIClientRef()
    private var port = MIDIPortRef()
    private var open: [MIDIEndpointRef: Device] = [:]
    private var again: Timer?
    private var running = false

    init(changed: @escaping ([Device]) -> Void) {
        self.changed = changed
        MIDIClientCreateWithBlock("D11" as CFString, &client) { [weak self] message in
            if message.pointee.messageID == .msgSetupChanged { DispatchQueue.main.async { self?.look() } }
        }
        MIDIInputPortCreateWithBlock(client, "keys" as CFString, &port) { list, _ in
            for packet in list.unsafeSequence() {
                let count = Int32(packet.pointee.length)
                UnsafeRawPointer(packet).advanced(by: MemoryLayout<MIDIPacket>.offset(of: \.data)!).withMemoryRebound(to: UInt8.self, capacity: Int(count)) { Synth.midi($0, count: count) }
            }
        }
    }

    func start() {
        if running { return }
        running = true
        look()
        again = .scheduledTimer(withTimeInterval: 2, repeats: true) { [weak self] _ in self?.look() }      // the system's word about changes can come too early, or not at all
    }

    func stop() {
        running = false
        again?.invalidate()
        open.keys.forEach { MIDIPortDisconnectSource(port, $0) }
        open = [:]
    }

    private func look() {
        guard running else { return }
        let now = (0..<MIDIGetNumberOfSources()).map(MIDIGetSource).filter { $0 != 0 && !isNetwork($0) && !isOffline($0) }
        for gone in open.keys where !now.contains(gone) {
            MIDIPortDisconnectSource(port, gone)
            open[gone] = nil
            Synth.midiOff()
        }
        for new in now where open[new] == nil && MIDIPortConnectSource(port, new, nil) == noErr { open[new] = Device(name: name(new), bluetooth: text(new, kMIDIPropertyDriverOwner)?.contains("Bluetooth") ?? false) }
        changed(now.compactMap { open[$0] }.reduce(into: []) { if !$0.contains($1) { $0.append($1) } })
    }

    /// Always there, also without any piano behind it.
    private func isNetwork(_ source: MIDIEndpointRef) -> Bool { text(source, kMIDIPropertyDriverOwner) == "com.apple.AppleMIDIRTPDriver" }

    /// A paired keyboard that is switched off.
    private func isOffline(_ source: MIDIEndpointRef) -> Bool {
        var off: Int32 = 0
        return MIDIObjectGetIntegerProperty(source, kMIDIPropertyOffline, &off) == noErr && off != 0
    }

    private func name(_ source: MIDIEndpointRef) -> String {
        var entity = MIDIEntityRef(), device = MIDIDeviceRef()
        if MIDIEndpointGetEntity(source, &entity) == noErr, MIDIEntityGetDevice(entity, &device) == noErr, let name = text(device, kMIDIPropertyName) { return name }
        return text(source, kMIDIPropertyDisplayName) ?? "KEYBOARD"
    }

    private func text(_ object: MIDIObjectRef, _ what: CFString) -> String? {
        var value: Unmanaged<CFString>?
        return MIDIObjectGetStringProperty(object, what, &value) == noErr ? value?.takeRetainedValue() as String? : nil
    }
}
