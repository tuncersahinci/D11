import UIKit

/// Sound, MIDI and recording, for as long as the app is in front.
final class Session {
    private(set) var last: URL?
    private(set) var devices: [MidiInput.Device] = [] { didSet {
        if devices == oldValue { return }
        devicesChanged()
        for new in devices where !oldValue.contains(new) { say("CONNECTED: \(new.name.uppercased())", for: 3) }
    } }
    var devicesChanged: () -> Void = {}
    private lazy var midi = MidiInput { [weak self] in self?.devices = $0 }
    private let take = FileManager.default.temporaryDirectory.appendingPathComponent("take.pcm")
    private var message: String?
    private var stayOn: Timer?

    init() {
        let files = URL.applicationSupportDirectory
        try? FileManager.default.createDirectory(at: files, withIntermediateDirectories: true)
        Synth.start(in: files.path, state: UserDefaults.standard.string(forKey: "state") ?? "")
    }

    func enter() {
        Synth.play()
        midi.start()
        keepScreenOn()
    }

    func leave() {
        if Synth.recording { finishTake() }
        midi.stop()
        Synth.stop()
        stayOn?.invalidate()
        UserDefaults.standard.set(Synth.state, forKey: "state")
    }

    /// Playing a connected piano doesn't touch the screen, so the screen stays on until nothing was played for a while.
    func keepScreenOn() {
        UIApplication.shared.isIdleTimerDisabled = true
        stayOn?.invalidate()
        stayOn = .scheduledTimer(withTimeInterval: 10 * 60, repeats: false) { _ in UIApplication.shared.isIdleTimerDisabled = false }
    }

    func toggleRecording() {
        if Synth.recording { return finishTake() }
        last = nil
        message = nil
        Synth.say("")
        if !Synth.record(take.path) { say("CAN'T RECORD NOW", for: 3) }
    }

    private func finishTake() {
        Synth.recordStop()
        let pcm = take.deletingLastPathComponent().appendingPathComponent("take-\(UUID().uuidString).pcm")
        try? FileManager.default.moveItem(at: take, to: pcm)
        say("SAVING...", for: 60)
        let time = UIApplication.shared.beginBackgroundTask()      // the app may be on its way out
        let rate = Synth.rate
        DispatchQueue.global(qos: .userInitiated).async {
            let saved = try? Takes.save(pcm, rate: rate)
            try? FileManager.default.removeItem(at: pcm)
            DispatchQueue.main.async {
                self.last = saved
                self.say(saved != nil ? "SAVED: TAP TO SHARE" : "COULD NOT SAVE", for: 10)
                UIApplication.shared.endBackgroundTask(time)
            }
        }
    }

    private func say(_ text: String, for seconds: Double) {
        if text.hasPrefix("CONNECTED"), last != nil || message == "SAVING..." { return }      // the recording is more important
        message = text
        Synth.say(text)
        DispatchQueue.main.asyncAfter(deadline: .now() + seconds) { [weak self] in
            guard let self, message == text else { return }
            message = nil
            last = nil
            Synth.say("")
        }
    }
}
