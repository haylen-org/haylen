import CarPlay
import UIKit

// The delegate of the scene of the Dashboard of CarPlay, which the plugin declares with its "apple.scene" contribution and the key "CPSupportsDashboardNavigationScene" of the scene manifest, so CarPlay shows the map of the app in its Dashboard, under the maneuvers of the guidance, which CarPlay draws itself, or beside the shortcuts to the trips of the app while no guidance drives. The Dashboard takes no touch, and a tap there opens the app on the car display.
@objc(RidesCarDashboardDelegate)
final class RidesCarDashboardDelegate: UIResponder, CPTemplateApplicationDashboardSceneDelegate {
    func templateApplicationDashboardScene(_ templateApplicationDashboardScene: CPTemplateApplicationDashboardScene, didConnect dashboardController: CPDashboardController, to window: UIWindow) {
        RidesCarNavigator.shared.connectDashboard(dashboardController, window: window, scene: templateApplicationDashboardScene)
    }

    func templateApplicationDashboardScene(_ templateApplicationDashboardScene: CPTemplateApplicationDashboardScene, didDisconnect dashboardController: CPDashboardController, from window: UIWindow) {
        RidesCarNavigator.shared.disconnectDashboard()
    }

    func sceneWillEnterForeground(_ scene: UIScene) {
        RidesCarNavigator.shared.setShowing(true, of: .dashboard)
    }

    func sceneDidEnterBackground(_ scene: UIScene) {
        RidesCarNavigator.shared.setShowing(false, of: .dashboard)
    }
}
