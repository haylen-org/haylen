import CarPlay
import UIKit

// The delegate of the scene of the car display, which the plugin declares with its "apple.scene" contribution, so the runtime hands it every CarPlay scene and it shows the navigator there.
@objc(RidesCarSceneDelegate)
final class RidesCarSceneDelegate: UIResponder, CPTemplateApplicationSceneDelegate {
    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didConnect interfaceController: CPInterfaceController, to window: CPWindow) {
        RidesCarNavigator.shared.connect(interfaceController, window: window, style: templateApplicationScene.contentStyle)
    }

    // The car tells its day and night through the content style of the scene, which the map follows.
    func contentStyleDidChange(_ contentStyle: UIUserInterfaceStyle) {
        RidesCarNavigator.shared.setContentStyle(contentStyle, of: .carplay)
    }

    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didDisconnect interfaceController: CPInterfaceController, from window: CPWindow) {
        RidesCarNavigator.shared.disconnect()
    }

    func sceneWillEnterForeground(_ scene: UIScene) {
        RidesCarNavigator.shared.setShowing(true, of: .carplay)
    }

    func sceneDidEnterBackground(_ scene: UIScene) {
        RidesCarNavigator.shared.setShowing(false, of: .carplay)
    }
}
