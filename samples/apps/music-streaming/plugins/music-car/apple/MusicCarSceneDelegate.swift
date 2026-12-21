import CarPlay
import UIKit

// The delegate of the scene of the car display, which the plugin declares with its "apple.scene" contribution, so the runtime hands it every CarPlay scene. CarPlay starts the app for its scene also without the phone, so the scene holds the engine while it is connected, which starts the app and its Lua when no window of the app started them.
@objc(MusicCarSceneDelegate)
final class MusicCarSceneDelegate: UIResponder, CPTemplateApplicationSceneDelegate {
    private var hold: HaylenEngineHold?

    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didConnect interfaceController: CPInterfaceController) {
        hold = MusicCarLibrary.shared.context?.holdEngine("car")
        MusicCarLibrary.shared.connect(interfaceController)
    }

    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didDisconnectInterfaceController interfaceController: CPInterfaceController) {
        MusicCarLibrary.shared.disconnect()
        hold?.release()
        hold = nil
    }
}
