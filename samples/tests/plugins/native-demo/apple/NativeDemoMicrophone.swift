import Foundation

#if !os(tvOS)
import AVFoundation

// The microphone of the device through AVAudioEngine, whose input arrives as blocks of 32-bit floats on the thread of the audio system, which pushes the first channel into the stream and reports the level about ten times per second from that thread. It is safe to share between threads, since only that thread pushes samples and measures the level, while the engine starts and stops on the main thread. The app asks the audio session for the recording before it starts the microphone.
final class NativeDemoMicrophone: @unchecked Sendable {
    let sampleRate: Int

    private let engine = AVAudioEngine()
    private let stream: HaylenAudioStream
    private var measured = 0
    private var squares: Float = 0

    @MainActor
    init(context: HaylenPluginContext, level: @escaping @Sendable (Double) -> Void) throws {
        let format = engine.inputNode.outputFormat(forBus: 0)
        guard format.sampleRate > 0, format.channelCount > 0 else {
            throw HaylenFailure("This device has no microphone.", code: "unsupported")
        }
        sampleRate = Int(format.sampleRate)
        guard let opened = context.openAudioStream("microphone", options: HaylenAudioStream.Options(sampleRate: sampleRate, channels: 1, format: .float32, capacity: sampleRate)) else {
            throw HaylenFailure("The audio stream \"microphone\" did not open.", code: "streamFailed")
        }
        stream = opened
        let blocksPerLevel = sampleRate / 10
        engine.inputNode.installTap(onBus: 0, bufferSize: 1024, format: format) { @Sendable [unowned self] buffer, _ in
            guard let samples = buffer.floatChannelData?[0] else {
                return
            }
            let frames = Int(buffer.frameLength)
            self.stream.push(samples, frames: frames)
            for index in 0..<frames {
                self.squares += samples[index] * samples[index]
            }
            self.measured += frames
            if self.measured >= blocksPerLevel {
                level(Double((self.squares / Float(self.measured)).squareRoot()))
                self.measured = 0
                self.squares = 0
            }
        }
        try engine.start()
    }

    @MainActor
    func stop() {
        engine.inputNode.removeTap(onBus: 0)
        engine.stop()
    }
}
#endif
