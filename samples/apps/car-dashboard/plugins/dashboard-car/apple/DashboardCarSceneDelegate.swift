import CarPlay
import UIKit

// The delegate of the scene of the car display, which the plugin declares with its "appleScene" contribution, so the runtime hands it every CarPlay scene and it shows the navigator there.
@objc(DashboardCarSceneDelegate)
final class DashboardCarSceneDelegate: UIResponder, CPTemplateApplicationSceneDelegate {
    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didConnect interfaceController: CPInterfaceController, to window: CPWindow) {
        DashboardCarNavigator.shared.connect(interfaceController, window: window)
    }

    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didDisconnect interfaceController: CPInterfaceController, from window: CPWindow) {
        DashboardCarNavigator.shared.disconnect()
    }
}
