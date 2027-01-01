import UIKit

/// Layout and touch.
final class SynthView: UIView {
    var openSettings: () -> Void = {}
    var messageTapped: (CGRect) -> Void = { _ in }
    private let session: Session
    private let panel = Picture(480, 206)
    private let bar = Picture(480, 3 * 26)
    private let piano = Piano()
    private var link: CADisplayLink?
    private var frames = 0
    private var played: UInt32 = 0

    private enum Part { case panel, list, bar, map }
    private var notes: [UITouch: Int] = [:]
    private var holds: [UITouch: Part] = [:]
    private var listY: CGFloat = 0
    private var listMoved = false

    init(_ session: Session) {
        self.session = session
        super.init(frame: .zero)
        backgroundColor = UIColor(named: "Back")
        isMultipleTouchEnabled = true
        layer.addSublayer(panel.layer)
        layer.addSublayer(bar.layer)
        addSubview(piano)
    }

    required init?(coder: NSCoder) { fatalError("made in code") }

    func run(_ on: Bool) {
        link?.invalidate()
        link = nil
        guard on else { return }
        link = CADisplayLink(target: self, selector: #selector(tick))
        link?.preferredFrameRateRange = CAFrameRateRange(minimum: 30, maximum: 60, preferred: 60)
        link?.add(to: .main, forMode: .common)
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        arrange()
    }

    @objc private func tick() {
        frames += 1
        if frames % 2 == 0 { arrange() } else { piano.update(keys: piano.keys, map: piano.map, whites: whites) }
        if Synth.played != played { played = Synth.played; session.keepScreenOn() }
        #if DEBUG
        if frames % 60 == 0 { NSLog("d11: %@", Synth.describe) }
        #endif
    }

    // ---- layout ----

    private var whites = 14

    /// How many points a millimetre has. iOS doesn't tell, but there are only a few kinds of screens.
    private var mm: CGFloat {
        guard let screen = window?.screen else { return 5.2 }
        let perInch: CGFloat = traitCollection.userInterfaceIdiom == .pad ? (min(screen.nativeBounds.width, screen.nativeBounds.height) == 1488 ? 326 : 264) : screen.scale > 2 ? 460 : 326      // 1488: the iPad mini
        return perInch / screen.nativeScale / 25.4
    }

    private func arrange() {
        let mm = mm, safe = safeAreaInsets
        let area = CGRect(x: safe.left, y: safe.top, width: bounds.width - safe.left - safe.right, height: bounds.height - safe.top)      // keys go down to the edge
        guard area.width > 50, area.height > 50 else { return }
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        defer { CATransaction.commit() }

        let w = area.width, full = w / 480
        let narrow = area.height > w && full * 26 < 7 * mm      // the controls in three rows, where one would be too small for fingers
        let barW = narrow ? 240 : 480, barScale = w / CGFloat(barW), barHeight = barScale * (narrow ? 78 : 26)
        let mapHeight = (narrow ? 5 : 6) * mm
        let roomy = area.height - full * 206 - barHeight - mapHeight > 28 * mm

        Synth.roomy(roomy)
        panel.fill(480, Synth.drawPanel)
        let scale = min(full, (area.height - mapHeight - 14 * mm) / CGFloat(panel.h + 26))
        panel.put(area.minX + (w - 480 * scale) / 2, area.minY, scale: scale)
        let rows = narrow && roomy
        bar.fill(rows ? 240 : 480) { Synth.drawBar($0, width: rows ? 240 : 480) }
        let s = rows ? barScale : scale
        bar.put(area.minX + (w - CGFloat(bar.w) * s) / 2, panel.place.maxY, scale: s)

        let rest = area.maxY - bar.place.maxY - mapHeight - mm
        whites = min(36, max(7, Int(w / (session.settings.keySize.millimetres * mm))))
        let height = min(rest, w / CGFloat(whites) * 5.7)
        let keys = CGRect(x: area.minX, y: area.maxY - height, width: w, height: height)
        piano.update(keys: keys, map: CGRect(x: area.minX, y: keys.minY - mm - mapHeight, width: w, height: mapHeight), whites: whites)
    }

    // ---- touch ----

    private func press(_ finger: UITouch, _ p: CGPoint) {
        let n = piano.note(at: p)
        if notes[finger] == n { return }
        release(finger)
        notes[finger] = n
        Synth.note(Int32(n), velocity: session.settings.evenTouch ? 0.8 : piano.velocity(n, p.y), on: true)
    }

    private func release(_ finger: UITouch) {
        guard let n = notes.removeValue(forKey: finger), !notes.values.contains(n) else { return }
        Synth.note(Int32(n), velocity: 0, on: false)
    }

    func releaseAll() {
        notes.keys.forEach(release)
        holds.keys.forEach { letGo($0, nil) }
    }

    override func touchesBegan(_ touches: Set<UITouch>, with _: UIEvent?) { touches.forEach { touch($0, $0.location(in: self)) } }

    override func touchesMoved(_ touches: Set<UITouch>, with _: UIEvent?) {
        for t in touches {
            let p = t.location(in: self)
            if notes[t] != nil { press(t, p) } else if let part = holds[t] { drag(part, p) }
        }
    }

    override func touchesEnded(_ touches: Set<UITouch>, with _: UIEvent?) { touches.forEach { release($0); letGo($0, $0.location(in: self)) } }
    override func touchesCancelled(_ touches: Set<UITouch>, with _: UIEvent?) { touches.forEach { release($0); letGo($0, nil) } }

    private func touch(_ t: UITouch, _ p: CGPoint) {
        if p.y >= piano.keys.minY { return press(t, p) }
        let part: Part
        if p.y >= piano.map.minY { part = .map }
        else if bar.place.contains(p) { part = .bar }
        else if !panel.place.contains(p) { return }
        else { part = panel.h == 206 && (106..<233).contains(panel.x(p.x)) && (34..<182).contains(panel.y(p.y)) ? .list : .panel }
        let busy = holds.values
        if busy.contains(part) || (part == .list || part == .panel) && (busy.contains(.list) || busy.contains(.panel)) { return }
        holds[t] = part
        switch part {
        case .map: Synth.octave = piano.octave(at: p.x)
        case .panel:
            switch Synth.downX(Int32(panel.x(p.x)), y: Int32(panel.y(p.y))) {
            case 1: openSettings()
            case 2: messageTapped(CGRect(origin: p, size: .zero).insetBy(dx: -20, dy: -20))
            default: break
            }
        case .list: listY = p.y; listMoved = false
        case .bar:
            switch Synth.barDownX(Int32(bar.x(p.x)), y: Int32(bar.y(p.y))) {
            case 1: session.toggleRecording()
            case 4: openSettings()
            default: break
            }
        }
    }

    private func drag(_ part: Part, _ p: CGPoint) {
        switch part {
        case .map: Synth.octave = piano.octave(at: p.x)
        case .panel: Synth.moveX(Int32(panel.x(p.x)), y: Int32(panel.y(p.y)))
        case .bar: Synth.barMove(Int32(bar.x(p.x)))
        case .list:
            let row = 18 * panel.place.height / CGFloat(panel.h), rows = Int((listY - p.y) / row)
            if rows == 0 { return }
            Synth.scroll(Int32(rows))
            listY -= CGFloat(rows) * row
            listMoved = true
        }
    }

    private func letGo(_ t: UITouch, _ p: CGPoint?) {
        switch holds.removeValue(forKey: t) {
        case nil, .map: break
        case .bar: Synth.barUp()
        case .panel: Synth.up()
        case .list: if let p, !listMoved { _ = Synth.downX(Int32(panel.x(p.x)), y: Int32(panel.y(p.y))); Synth.up() }
        }
    }
}
