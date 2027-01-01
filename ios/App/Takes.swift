import AVFoundation

/// Turns a finished recording into an .m4a in the app's folder, which the Files app shows as D11.
enum Takes {
    static func save(_ pcm: URL, rate: Double) throws -> URL {
        let time = DateFormatter()
        time.locale = Locale(identifier: "en_US_POSIX")
        time.dateFormat = "yyyy-MM-dd HH.mm.ss"
        let name = "D11 \(time.string(from: Date())).m4a"
        let unfinished = pcm.deletingPathExtension().appendingPathExtension("m4a")
        defer { try? FileManager.default.removeItem(at: unfinished) }
        try encode(pcm, rate, to: unfinished)
        let done = URL.documentsDirectory.appendingPathComponent(name)
        try FileManager.default.moveItem(at: unfinished, to: done)
        return done
    }

    private static func encode(_ pcm: URL, _ rate: Double, to url: URL) throws {
        let settings: [String: Any] = [AVFormatIDKey: kAudioFormatMPEG4AAC, AVSampleRateKey: rate, AVNumberOfChannelsKey: 1, AVEncoderBitRateKey: 160_000]
        let out = try AVAudioFile(forWriting: url, settings: settings, commonFormat: .pcmFormatInt16, interleaved: true)      // complete when it is let go
        let input = try FileHandle(forReadingFrom: pcm)
        defer { try? input.close() }
        let most = 1 << 15
        guard let buffer = AVAudioPCMBuffer(pcmFormat: out.processingFormat, frameCapacity: AVAudioFrameCount(most)), let samples = buffer.int16ChannelData?[0] else { throw CocoaError(.fileWriteUnknown) }
        while let part = try input.read(upToCount: most * 2), part.count > 1 {
            _ = part.copyBytes(to: UnsafeMutableBufferPointer(start: samples, count: most))
            buffer.frameLength = AVAudioFrameCount(part.count / 2)
            try out.write(from: buffer)
        }
    }
}
