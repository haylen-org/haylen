import CoreGraphics

#if os(macOS)
import AppKit

// The canvas of the view `video`, which draws the island of the demo at its time and hears a click on it.
final class NativeDemoIslandCanvas: NSView {
    var seconds: CGFloat = 0 {
        didSet {
            needsDisplay = true
        }
    }

    var tapped: (() -> Void)?

    // A screen reader reaches the canvas inside the element of its node as a picture with its name.
    override init(frame: NSRect) {
        super.init(frame: frame)
        setAccessibilityElement(true)
        setAccessibilityRole(.image)
        setAccessibilityLabel(NativeDemoScene.accessibilityLabel)
    }

    required init?(coder: NSCoder) {
        nil
    }

    // The scene draws with the origin of a bitmap, at the bottom left, as an unflipped view does.
    override func draw(_ dirtyRect: NSRect) {
        guard let context = NSGraphicsContext.current?.cgContext else {
            return
        }
        NativeDemoScene.draw(in: context, width: bounds.width, height: bounds.height, seconds: seconds)
    }

    override func mouseUp(with event: NSEvent) {
        tapped?()
    }
}
#else
import UIKit

// The canvas of the view `video`, which draws the island of the demo at its time and hears a tap on it.
final class NativeDemoIslandCanvas: UIView {
    var seconds: CGFloat = 0 {
        didSet {
            setNeedsDisplay()
        }
    }

    var tapped: (() -> Void)?

    // A screen reader reaches the canvas inside the element of its node as a picture with its name.
    override init(frame: CGRect) {
        super.init(frame: frame)
        isAccessibilityElement = true
        accessibilityTraits = .image
        accessibilityLabel = NativeDemoScene.accessibilityLabel
    }

    required init?(coder: NSCoder) {
        nil
    }

    // UIKit draws a view from its top left, so the context turns back to the origin of a bitmap, at the bottom left, which the scene draws from.
    override func draw(_ rect: CGRect) {
        guard let context = UIGraphicsGetCurrentContext() else {
            return
        }
        context.translateBy(x: 0, y: bounds.height)
        context.scaleBy(x: 1, y: -1)
        NativeDemoScene.draw(in: context, width: bounds.width, height: bounds.height, seconds: seconds)
    }

    override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent?) {
        super.touchesEnded(touches, with: event)
        tapped?()
    }
}
#endif
