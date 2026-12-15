import CarPlay
import UIKit

// The delegate of the scene of the car display, which the plugin declares with its "appleScene" contribution, so the runtime hands it every CarPlay scene and it shows the navigator there.
@objc(DashboardCarSceneDelegate)
final class DashboardCarSceneDelegate: UIResponder, CPTemplateApplicationSceneDelegate {
    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didConnect interfaceController: CPInterfaceController, to window: CPWindow) {
        DashboardCarNavigator.shared.connect(interfaceController, window: window, style: templateApplicationScene.contentStyle)
    }

    // The car tells its day and night through the content style of the scene, which the map follows.
    func contentStyleDidChange(_ contentStyle: UIUserInterfaceStyle) {
        DashboardCarNavigator.shared.setContentStyle(contentStyle, of: .carplay)
    }

    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didDisconnect interfaceController: CPInterfaceController, from window: CPWindow) {
        DashboardCarNavigator.shared.disconnect()
    }

    func sceneWillEnterForeground(_ scene: UIScene) {
        DashboardCarNavigator.shared.setShowing(true, of: .carplay)
    }

    func sceneDidEnterBackground(_ scene: UIScene) {
        DashboardCarNavigator.shared.setShowing(false, of: .carplay)
    }
}
