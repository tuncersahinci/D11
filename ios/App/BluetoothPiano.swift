import CoreBluetooth
import CoreMIDI

/// Finds Bluetooth MIDI keyboards and connects to the one of last time by itself, as the Android app does. Once connected, a keyboard belongs to the system, and MidiInput hears it.
final class BluetoothPiano: NSObject, ObservableObject, CBCentralManagerDelegate {
    struct Found: Identifiable { let id: UUID, name: String }
    enum State: Equatable { case idle, looking, connecting(UUID), failed(String) }

    @Published private(set) var state = State.idle
    @Published private(set) var found: [Found] = []
    private var central: CBCentralManager?
    private var near: [UUID: CBPeripheral] = [:]
    private var waiting: CBPeripheral?      // for the keyboard of last time, without a word
    private var held: CBPeripheral?
    private var running = false
    private var wanted = false
    private var heard = 0                   // how many Bluetooth keyboards the system has
    private var before = 0
    private var attempt = 0
    private static let midi = CBUUID(string: "03B80E5A-EDE8-4B33-A751-6CE34EC4C700")
    private var last: UUID? {
        get { UserDefaults.standard.string(forKey: "bluetooth").flatMap(UUID.init) }
        set { UserDefaults.standard.set(newValue?.uuidString, forKey: "bluetooth") }
    }

    var refused: Bool { [.denied, .restricted].contains(CBManager.authorization) }
    var off: Bool { central?.state == .poweredOff }

    func start() {
        running = true
        if last != nil { wake() }      // otherwise iOS would ask about Bluetooth before anybody wants it
        rest()
    }

    func stop() {
        running = false
        stopLooking()
        letGo()
    }

    func look() {
        wanted = true
        wake()
        guard central?.state == .poweredOn else { return notReady() }
        near = [:]
        found = []
        state = .looking
        central?.scanForPeripherals(withServices: [Self.midi])
        for known in central?.retrieveConnectedPeripherals(withServices: [Self.midi]) ?? [] { add(known, known.name) }      // these don't call out any more
    }

    /// Bluetooth takes a moment to start, and then the search begins. Or it never will, which has to be said.
    private func notReady() {
        switch central?.state {
        case .unsupported: wanted = false; state = .failed("This device has no Bluetooth for keyboards.")
        case .poweredOff, .unauthorized: state = .idle
        default: state = .looking
        }
    }

    func stopLooking() {
        wanted = false
        central?.stopScan()
        if state == .looking { state = .idle }
    }

    func connect(_ id: UUID) {
        guard let piano = near[id] else { return }
        stopLooking()
        letGo()
        state = .connecting(id)
        held = piano
        before = heard
        let mine = attempt
        central?.connect(piano)
        DispatchQueue.main.asyncAfter(deadline: .now() + 12) { [weak self] in
            guard let self, mine == attempt, state == .connecting(id) else { return }
            letGo()
            state = .failed("It did not answer. Is it connected to another app or phone?")
            rest()
        }
    }

    /// Disconnects, and doesn't connect by itself again.
    func forget() {
        if let id = last { MIDIBluetoothDriverDisconnect(id.uuidString as CFString) }
        last = nil
        letGo()
    }

    /// MidiInput tells how many Bluetooth keyboards it hears.
    func hears(_ count: Int) {
        let more = count > heard, none = count == 0 && heard > 0
        heard = count
        if more, let piano = held ?? waiting, piano.state == .connected { settled(piano) }
        if none { rest() }
    }

    private func wake() { if central == nil { central = CBCentralManager(delegate: self, queue: .main) } }

    /// Nothing to do but wait for the keyboard of last time. Waiting this way costs nothing and has no end.
    private func rest() {
        guard running, heard == 0, held == nil, waiting == nil, central?.state == .poweredOn, let last, let piano = central?.retrievePeripherals(withIdentifiers: [last]).first else { return }
        waiting = piano
        before = 0
        central?.connect(piano)
    }

    private func letGo() {
        attempt += 1
        for piano in [held, waiting] { if let piano { central?.cancelPeripheralConnection(piano) } }
        held = nil
        waiting = nil
    }

    /// The app's own connection has done its work when the system has one.
    private func settled(_ piano: CBPeripheral) {
        last = piano.identifier
        letGo()
        state = .idle
    }

    private func add(_ piano: CBPeripheral, _ name: String?) {
        near[piano.identifier] = piano
        let new = Found(id: piano.identifier, name: name ?? "Keyboard")
        if let i = found.firstIndex(where: { $0.id == new.id }) { if name != nil { found[i] = new } } else { found.append(new) }
    }

    // ---- what Bluetooth says ----

    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        objectWillChange.send()
        guard central.state == .poweredOn else { letGo(); near = [:]; found = []; state = .idle; if wanted { notReady() }; return }
        if wanted { look() }
        rest()
    }

    func centralManager(_: CBCentralManager, didDiscover piano: CBPeripheral, advertisementData: [String: Any], rssi _: NSNumber) {
        add(piano, advertisementData[CBAdvertisementDataLocalNameKey] as? String ?? piano.name)
    }

    func centralManager(_: CBCentralManager, didConnect piano: CBPeripheral) { handOver(piano, attempt, tries: 10) }

    /// The system takes over the connection, sometimes only when asked again.
    private func handOver(_ piano: CBPeripheral, _ mine: Int, tries: Int) {
        guard mine == attempt, piano === held || piano === waiting, tries > 0 else { return }
        if heard > before { return settled(piano) }
        MIDIBluetoothDriverActivateAllConnections()
        DispatchQueue.main.asyncAfter(deadline: .now() + 1) { [weak self] in self?.handOver(piano, mine, tries: tries - 1) }
    }

    func centralManager(_: CBCentralManager, didFailToConnect piano: CBPeripheral, error: Error?) { lost(piano, error) }
    func centralManager(_: CBCentralManager, didDisconnectPeripheral piano: CBPeripheral, error: Error?) { lost(piano, error) }

    private func lost(_ piano: CBPeripheral, _ error: Error?) {
        guard piano === held || piano === waiting else { return }
        if piano === held { state = .failed(error?.localizedDescription ?? "The connection was lost.") }
        letGo()
        DispatchQueue.main.asyncAfter(deadline: .now() + 2) { [weak self] in self?.rest() }
    }
}
