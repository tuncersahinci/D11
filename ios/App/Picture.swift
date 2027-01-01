import UIKit

/// A picture made of big pixels, and where it is on the screen.
final class Picture {
    let layer = CALayer()
    private(set) var place = CGRect.zero
    private(set) var w: Int
    private(set) var h = 0
    private var pixels: [UInt32]

    init(_ maxW: Int, _ maxH: Int) {
        w = maxW
        pixels = [UInt32](repeating: 0, count: maxW * maxH)
        layer.magnificationFilter = .nearest
        layer.isOpaque = true
    }

    func fill(_ width: Int, _ draw: (UnsafeMutablePointer<UInt32>) -> Int32) {
        w = width
        h = Int(pixels.withUnsafeMutableBufferPointer { draw($0.baseAddress!) })
        let data = pixels.withUnsafeBytes { Data($0.prefix(w * h * 4)) }
        let info = CGBitmapInfo.byteOrder32Little.rawValue | CGImageAlphaInfo.noneSkipFirst.rawValue
        layer.contents = CGImage(width: w, height: h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: w * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGBitmapInfo(rawValue: info),
                                 provider: CGDataProvider(data: data as CFData)!, decode: nil, shouldInterpolate: false, intent: .defaultIntent)
    }

    func put(_ x: CGFloat, _ y: CGFloat, scale: CGFloat) {
        place = CGRect(x: x, y: y, width: CGFloat(w) * scale, height: CGFloat(h) * scale)
        if layer.frame != place { layer.frame = place }
    }

    func x(_ at: CGFloat) -> Int { Int((at - place.minX) * CGFloat(w) / place.width) }
    func y(_ at: CGFloat) -> Int { Int((at - place.minY) * CGFloat(h) / place.height) }
}
