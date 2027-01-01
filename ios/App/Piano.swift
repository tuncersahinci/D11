import UIKit

/// The keys to play on, and above them all 88 in small: what sounds, and which part the big ones show. Places are in the view around it.
final class Piano: UIView {
    private struct Look: Equatable { var keys = CGRect.zero, map = CGRect.zero, whites = 14, low = 0, drums = false, lit: [Bool] = [] }
    private var look = Look()
    var keys: CGRect { look.keys }
    var map: CGRect { look.map }

    override init(frame: CGRect) {
        super.init(frame: frame)
        isUserInteractionEnabled = false
        isOpaque = true
        contentMode = .redraw
    }

    required init?(coder: NSCoder) { fatalError("made in code") }

    /// Draws again only when something is different.
    func update(keys: CGRect, map: CGRect, whites: Int) {
        let drums = Synth.drums
        let new = Look(keys: keys, map: map, whites: whites, low: (drums ? 36 : 48) + 12 * Int(Synth.octave), drums: drums, lit: (0..<128).map { Synth.lit($0) })
        if new == look { return }
        look = new
        let place = keys.union(map)
        if frame != place { frame = place }
        setNeedsDisplay()
    }

    override func draw(_: CGRect) {
        guard let c = UIGraphicsGetCurrentContext() else { return }
        c.setFillColor(Self.color(0x181a1e))
        c.fill(bounds)
        c.translateBy(x: -frame.minX, y: -frame.minY)
        drawMap(c)
        let w = keys.width / CGFloat(look.whites), gap = w * 0.03
        for k in 0..<look.whites {
            let n = look.low + Self.white(k), x = keys.minX + CGFloat(k) * w, on = lit(n)
            box(c, x + gap, keys.minY, x + w - gap, keys.maxY, on ? 0xb07a20 : 0x9a9890)
            box(c, x + gap, keys.minY, x + w - gap, keys.maxY - w * (on ? 0.06 : 0.16), on ? Self.yellow : Self.ivory)
            if look.drums, let drum = Self.drums[n] { mark(c, drum, x + w / 2, keys.maxY - w * 0.28, w, keys.height * (1 - Self.blackH), 0x55585e) }
            else if n % 12 == 0 { text("C\(n / 12 - 1)", x + w / 2, keys.maxY - w * 0.35, w * 0.28, 0x55585e) }
        }
        for k in 1..<look.whites {
            let n = look.low + Self.white(k) - 1
            guard Self.isBlack(n) else { continue }
            let on = lit(n), width = w * Self.blackW, x = keys.minX + CGFloat(k) * w - width / 2, bottom = keys.minY + keys.height * Self.blackH
            box(c, x, keys.minY, x + width, bottom, on ? 0xf0805a : 0x0c0d0f)
            box(c, x + gap, keys.minY, x + width - gap, bottom - w * (on ? 0.06 : 0.16), on ? 0xffa860 : 0x34383e)
            if look.drums, let drum = Self.drums[n] { mark(c, drum, x + width / 2, bottom - w * 0.25, w, keys.height * Self.blackH, Self.ivory) }
        }
    }

    private func drawMap(_ c: CGContext) {
        let w = map.width / CGFloat(Self.mapWhites)
        let shown = mapX(look.low)...(mapX(look.low + Self.white(look.whites - 1)) + w)
        for black in [false, true] {
            for n in 21...108 where Self.isBlack(n) == black {
                let x = mapX(n)
                let color = lit(n) ? (black ? 0xf0805a : Self.yellow) : black ? 0x181a1e : shown.contains(x + w / 2) ? Self.ivory : 0x6c6f74
                if black { box(c, x + w * 0.2, map.minY, x + w * 0.8, map.minY + map.height * 0.6, color) } else { box(c, x + 0.5, map.minY, x + w - 0.5, map.maxY, color) }
            }
        }
    }

    private func mapX(_ n: Int) -> CGFloat {
        let k = n / 12 * 7 + Self.steps.lastIndex { $0 <= n % 12 }! - Self.firstWhite
        return map.minX + (CGFloat(k) + (Self.isBlack(n) ? 0.5 : 0)) * map.width / CGFloat(Self.mapWhites)
    }

    /// The octave that brings the part around this place under the big keys.
    func octave(at x: CGFloat) -> Int32 {
        let middle = (x - map.minX) / map.width * CGFloat(Self.mapWhites) + CGFloat(Self.firstWhite)
        let base: CGFloat = look.drums ? 3 : 4
        return Int32(min(3, max(-3, ((middle - CGFloat(look.whites) / 2) / 7 - base).rounded())))
    }

    func note(at p: CGPoint) -> Int {
        let at = (p.x - keys.minX) / keys.width * CGFloat(look.whites)
        if p.y < keys.minY + keys.height * Self.blackH {
            let edge = Int(at.rounded())
            if edge >= 1, edge < look.whites, abs(at - CGFloat(edge)) < Self.blackW / 2 {
                let n = look.low + Self.white(edge) - 1
                if Self.isBlack(n) { return n }
            }
        }
        return look.low + Self.white(min(look.whites - 1, max(0, Int(at))))
    }

    /// As on a real key: further to the front is louder.
    func velocity(_ n: Int, _ y: CGFloat) -> Float {
        let length = keys.height * (Self.isBlack(n) ? Self.blackH : 1)
        return 0.45 + 0.55 * Float(min(1, max(0, (y - keys.minY) / length / 0.85)))
    }

    private func lit(_ n: Int) -> Bool { look.lit.indices.contains(n) && look.lit[n] }

    private func mark(_ c: CGContext, _ drum: (name: String, color: Int), _ x: CGFloat, _ y: CGFloat, _ w: CGFloat, _ room: CGFloat, _ ink: Int) {
        if room > w { box(c, x - w * 0.1, y - w * 0.45, x + w * 0.1, y - w * 0.25, drum.color) }
        text(drum.name, x, y, w * 0.19, ink)
    }

    private func text(_ s: String, _ x: CGFloat, _ baseline: CGFloat, _ size: CGFloat, _ color: Int) {
        let font = UIFont.monospacedSystemFont(ofSize: size, weight: .regular)
        let t = NSAttributedString(string: s, attributes: [.font: font, .foregroundColor: UIColor(cgColor: Self.color(color))])
        t.draw(at: CGPoint(x: x - t.size().width / 2, y: baseline - font.ascender))
    }

    private func box(_ c: CGContext, _ l: CGFloat, _ t: CGFloat, _ r: CGFloat, _ b: CGFloat, _ color: Int) {
        c.setFillColor(Self.color(color))
        c.fill(CGRect(x: l, y: t, width: r - l, height: b - t))
    }

    private static let blackW: CGFloat = 0.62, blackH: CGFloat = 0.6
    private static let ivory = 0xe8e6dc, yellow = 0xffc24a
    private static let mapWhites = 52, firstWhite = 12
    private static let steps = [0, 2, 4, 5, 7, 9, 11]
    private static let drums: [Int: (name: String, color: Int)] = [36: ("KICK", 0x7be08a), 38: ("SNARE", 0x5ac8e0), 42: ("HAT", 0xe0b000), 49: ("CRASH", 0xb8a0f0)]
    private static func white(_ k: Int) -> Int { k / 7 * 12 + steps[k % 7] }
    private static func isBlack(_ n: Int) -> Bool { [1, 3, 6, 8, 10].contains(n % 12) }
    private static func color(_ c: Int) -> CGColor { CGColor(srgbRed: CGFloat(c >> 16 & 255) / 255, green: CGFloat(c >> 8 & 255) / 255, blue: CGFloat(c & 255) / 255, alpha: 1) }
}
