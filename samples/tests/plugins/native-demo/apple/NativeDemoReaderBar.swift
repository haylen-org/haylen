#if os(iOS) && !targetEnvironment(macCatalyst)
import UIKit

// A bar above the app that asks elements of the GUI to scroll the way VoiceOver does when three fingers swipe, which no UI test can do by itself. The launch argument "--reader-bar=<label>,<label>" names the elements, and each one gets a button for a swipe to the left and one to the right, such as "Swipe left on Room 1". The window of the bar covers only the bar, so every other touch reaches the app.
@MainActor
final class NativeDemoReaderBar {
    private static let argument = "--reader-bar="

    private let window: UIWindow

    // Nothing without the launch argument.
    init?(scene: UIWindowScene) {
        guard let argument = ProcessInfo.processInfo.arguments.first(where: { $0.hasPrefix(Self.argument) }) else {
            return nil
        }

        window = UIWindow(windowScene: scene)
        window.windowLevel = .alert
        window.frame = CGRect(x: 80, y: 0, width: 480, height: 36)
        window.backgroundColor = .systemBackground

        let labels = argument.dropFirst(Self.argument.count).split(separator: ",").map(String.init)
        let bar = UIStackView(arrangedSubviews: labels.flatMap { [button("Swipe left on \($0)", $0, .left), button("Swipe right on \($0)", $0, .right)] })
        bar.distribution = .fillEqually
        bar.frame = window.bounds
        let controller = UIViewController()
        controller.view.addSubview(bar)
        window.rootViewController = controller
        window.isHidden = false
    }

    private func button(_ title: String, _ label: String, _ direction: UIAccessibilityScrollDirection) -> UIButton {
        UIButton(configuration: .plain(), primaryAction: UIAction(title: title) { [unowned self] _ in self.swipe(label, direction) })
    }

    private func swipe(_ label: String, _ direction: UIAccessibilityScrollDirection) {
        let windows = window.windowScene?.windows.filter { $0 !== window } ?? []
        _ = windows.lazy.compactMap { Self.element(label, in: $0) }.first?.accessibilityScroll(direction)
    }

    // The element with the label in the view or in one below it, whichever view of the app holds it.
    private static func element(_ label: String, in view: UIView) -> NSObject? {
        let count = view.accessibilityElementCount()
        let own = count == NSNotFound ? [] : (0..<count).compactMap { view.accessibilityElement(at: $0) as? NSObject }

        return own.first { $0.accessibilityLabel == label } ?? view.subviews.lazy.compactMap { element(label, in: $0) }.first
    }
}
#endif
