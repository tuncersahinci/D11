import Foundation

/// What the player has chosen, kept between starts.
final class Settings: ObservableObject {
    enum KeySize: Int, CaseIterable {
        case small, medium, large
        var name: String { ["Small", "Medium", "Large"][rawValue] }
        var millimetres: CGFloat { [7.5, 9.5, 14][rawValue] }
    }

    @Published var evenTouch: Bool { didSet { store.set(evenTouch, forKey: "evenTouch") } }
    @Published var keySize: KeySize { didSet { store.set(keySize.rawValue, forKey: "keySize") } }
    @Published var countIn: Bool { didSet { store.set(countIn, forKey: "countIn"); Synth.countIn = countIn } }
    @Published var background: Bool { didSet { store.set(background, forKey: "background") } }
    @Published var metronome = false { didSet { Synth.metronome = metronome } }      // off at every start: nobody wants clicks when opening an app
    private let store = UserDefaults.standard

    init() {
        evenTouch = store.bool(forKey: "evenTouch")
        keySize = KeySize(rawValue: store.object(forKey: "keySize") as? Int ?? 1) ?? .medium
        countIn = store.bool(forKey: "countIn")
        background = store.bool(forKey: "background")
        Synth.countIn = countIn
    }
}
