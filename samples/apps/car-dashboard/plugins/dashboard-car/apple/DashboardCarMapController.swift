import UIKit

// The base view of the car display, which the plugin hands the engine as the display `dashboard-car.carplay`, so the app draws its own map over the whole car display under the panels of CarPlay. The safe area of the view follows the panels and the buttons that CarPlay draws over the map, so the part that nothing covers becomes the work area of the display, and the content style of the scene of CarPlay, the day and night of the car, becomes the appearance of the display.
@MainActor
final class DashboardCarMapController: UIViewController {
    private static let waitingColor = UIColor(red: 0.055, green: 0.078, blue: 0.188, alpha: 1)

    private let context: HaylenPluginContext?
    private var display: HaylenDisplay?

    var style: UIUserInterfaceStyle {
        didSet {
            follow()
        }
    }

    init(context: HaylenPluginContext?, style: UIUserInterfaceStyle) {
        self.context = context
        self.style = style
        super.init(nibName: nil, bundle: nil)
    }

    @available(*, unavailable)
    required init?(coder: NSCoder) {
        nil
    }

    // The color shows only until the first frame of the app reaches the display, or while no app runs, such as when the person opens the app from the car before the phone.
    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = Self.waitingColor
        display = context?.addDisplay("carplay", title: "CarPlay", view: view)
        follow()
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
        follow()
    }

    override func viewSafeAreaInsetsDidChange() {
        super.viewSafeAreaInsetsDidChange()
        follow()
    }

    var isShowing: Bool {
        get { display?.isForeground ?? false }
        set { display?.isForeground = newValue }
    }

    func postPan(_ translation: CGPoint, phase: HaylenDisplay.ScrollPhase) {
        display?.postScroll(translation, phase: phase)
    }

    func postKey(_ key: String, pressed: Bool) {
        display?.postKey(key, pressed: pressed)
    }

    func remove() {
        display?.remove()
        display = nil
    }

    private func follow() {
        guard let display else {
            return
        }

        display.workArea = view.bounds.inset(by: view.safeAreaInsets)
        display.appearance = style
    }
}
