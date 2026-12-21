import Foundation
import ImageIO

#if !os(tvOS)
import AVFoundation

// The camera of the device through AVFoundation, whose frames arrive as BGRA pixel buffers of the size of the stream on a dispatch queue of its own, which pushes them into the stream and keeps the newest one for a photo. It is safe to share between threads, since the session runs and stops only on that queue once it is configured, the newest frame sits behind the lock and the stream takes frames from any thread.
final class NativeDemoCamera: NSObject, AVCaptureVideoDataOutputSampleBufferDelegate, @unchecked Sendable {
    static let width = 640
    static let height = 480

    private let session = AVCaptureSession()
    private let stream: HaylenVideoStream
    private let queue = DispatchQueue(label: "com.haylen.plugins.native-demo.camera")
    private let lock = NSLock()
    private var newest: CVPixelBuffer?
    // The way the system says the camera faces: "front", "back" or "unspecified", which the cameras of a Mac and the persona camera of visionOS report.
    let facing: String

    init(facing requested: String?, stream: HaylenVideoStream) throws {
        self.stream = stream
        #if os(visionOS)
        // Apple Vision Pro gives apps the camera of the persona of the wearer, which visionOS lists from version 2.1.
        guard #available(visionOS 2.1, *) else {
            throw HaylenFailure("visionOS gives apps a camera from version 2.1.", code: "unsupported")
        }
        #endif
        let device = try Self.device(facing: requested)
        facing = Self.facing(of: device)
        super.init()
        guard let input = try? AVCaptureDeviceInput(device: device), session.canAddInput(input) else {
            throw HaylenFailure("The camera of this device does not open.", code: "unsupported")
        }
        session.beginConfiguration()
        // The persona camera of visionOS chooses its own format.
        #if !os(visionOS)
        session.sessionPreset = .vga640x480
        #endif
        session.addInput(input)
        let output = AVCaptureVideoDataOutput()
        output.videoSettings = [kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32BGRA, kCVPixelBufferWidthKey as String: Self.width, kCVPixelBufferHeightKey as String: Self.height]
        output.alwaysDiscardsLateVideoFrames = true
        output.setSampleBufferDelegate(self, queue: queue)
        guard session.canAddOutput(output) else {
            throw HaylenFailure("The camera cannot deliver frames to the app.", code: "unsupported")
        }
        session.addOutput(output)
        session.commitConfiguration()
        queue.async {
            self.session.startRunning()
        }
    }

    func stop() {
        queue.async {
            self.session.stopRunning()
        }
    }

    // The camera that faces the way the app asked, or without a facing the default camera of the system. A device without a camera that faces that way fails, since another camera would show the app what it did not ask for.
    @available(visionOS 2.1, *)
    private static func device(facing: String?) throws -> AVCaptureDevice {
        guard let facing else {
            guard let device = AVCaptureDevice.default(for: .video) else {
                throw HaylenFailure("This device has no camera.", code: "unsupported")
            }
            return device
        }
        let position: AVCaptureDevice.Position = facing == "front" ? .front : .back
        guard let device = AVCaptureDevice.default(.builtInWideAngleCamera, for: .video, position: position) else {
            throw HaylenFailure("This device has no camera that faces \(facing).", code: "unsupported")
        }
        return device
    }

    @available(visionOS 2.1, *)
    private static func facing(of device: AVCaptureDevice) -> String {
        switch device.position {
        case .front:
            return "front"
        case .back:
            return "back"
        default:
            return "unspecified"
        }
    }

    func captureOutput(_ output: AVCaptureOutput, didOutput sampleBuffer: CMSampleBuffer, from connection: AVCaptureConnection) {
        guard let buffer = CMSampleBufferGetImageBuffer(sampleBuffer) else {
            return
        }
        lock.lock()
        newest = buffer
        lock.unlock()
        stream.push(buffer, timestamp: CMSampleBufferGetPresentationTimeStamp(sampleBuffer).seconds)
    }

    // Encodes the newest frame as a JPEG file with ImageIO.
    func photo() -> (jpeg: Data, width: Int, height: Int)? {
        lock.lock()
        let buffer = newest
        lock.unlock()
        guard let buffer else {
            return nil
        }
        CVPixelBufferLockBaseAddress(buffer, .readOnly)
        defer { CVPixelBufferUnlockBaseAddress(buffer, .readOnly) }
        let width = CVPixelBufferGetWidth(buffer)
        let height = CVPixelBufferGetHeight(buffer)
        let bitmap = CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue
        guard let context = CGContext(data: CVPixelBufferGetBaseAddress(buffer), width: width, height: height, bitsPerComponent: 8, bytesPerRow: CVPixelBufferGetBytesPerRow(buffer), space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: bitmap), let image = context.makeImage() else {
            return nil
        }
        let jpeg = NSMutableData()
        guard let destination = CGImageDestinationCreateWithData(jpeg as CFMutableData, "public.jpeg" as CFString, 1, nil) else {
            return nil
        }
        CGImageDestinationAddImage(destination, image, [kCGImageDestinationLossyCompressionQuality: 0.8] as CFDictionary)
        return CGImageDestinationFinalize(destination) ? (jpeg as Data, width, height) : nil
    }
}
#endif
