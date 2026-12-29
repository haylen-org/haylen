import Foundation

#if os(macOS)
import AppKit
#else
import UIKit
#endif

// The view `video` of the demo, the moving island. A node of the `layered` mode shows a canvas that CoreGraphics draws 30 times per second while it shows, and a node of the `stream` mode the frames that the demo pushes into a video stream of its own for the view. A tap on either sends the event `tapped`.
@MainActor
final class NativeDemoIslandView: NSObject, HaylenView {
    private let request: HaylenViewRequest
    private let canvas = NativeDemoIslandCanvas(frame: .zero)
    private var timer: Timer?
    private var video: NativeDemoVideo?
    private var frame = 0

    private init(request: HaylenViewRequest) {
        self.request = request
        super.init()
    }

    // The stream of a view takes the number of the view in its name, and a stream of the same name that an earlier app of the process opened serves the view again.
    static func make(_ request: HaylenViewRequest, context: HaylenPluginContext) -> (any HaylenView)? {
        let island = NativeDemoIslandView(request: request)
        if request.mode == "stream" {
            let name = "view-\(request.id)"
            guard let stream = context.openVideoStream(name, options: HaylenVideoStream.Options(format: .BGRA8, width: NativeDemoVideo.width, height: NativeDemoVideo.height)) else {
                request.fail("The view \"video\" could not open its video stream.")
                return nil
            }
            island.video = NativeDemoVideo(stream: stream)
            request.showStream(name)
            return island
        }

        island.canvas.tapped = { [unowned island] in
            island.tap()
        }
        island.setVisible(true)
        return island
    }

    #if os(macOS)
    var view: NSView {
        canvas
    }
    #else
    var view: UIView {
        canvas
    }
    #endif

    func setVisible(_ visible: Bool) {
        timer?.invalidate()
        timer = nil
        guard visible, video == nil else {
            return
        }
        let ticking = Timer(timeInterval: 1.0 / Double(NativeDemoVideo.fps), target: self, selector: #selector(advance), userInfo: nil, repeats: true)
        RunLoop.main.add(ticking, forMode: .common)
        timer = ticking
    }

    func pointer(_ event: [String: Any]) {
        if event["phase"] as? String == "up" {
            tap()
        }
    }

    func releaseView() {
        timer?.invalidate()
        timer = nil
        video?.stop()
        video = nil
    }

    private func tap() {
        request.emit("tapped", data: ["mode": request.mode])
    }

    @objc private func advance() {
        frame += 1
        canvas.seconds = CGFloat(frame) / CGFloat(NativeDemoVideo.fps)
    }
}
