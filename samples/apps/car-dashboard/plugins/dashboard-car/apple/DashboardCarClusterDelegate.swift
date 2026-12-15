import CarPlay
import UIKit

// The delegate of the scene of the instrument cluster of CarPlay, which the plugin declares with its "appleScene" contribution and the key "CPSupportsInstrumentClusterNavigationScene" of the scene manifest, so a car whose cluster shows maps shows the map of the app there, under the maneuvers of the guidance, which CarPlay draws itself. The cluster hands its window to the delegate of its controller once the car shows it, and its zoom comes from the controls of the car.
@objc(DashboardCarClusterDelegate)
final class DashboardCarClusterDelegate: UIResponder, CPTemplateApplicationInstrumentClusterSceneDelegate, CPInstrumentClusterControllerDelegate {
    private var style = UIUserInterfaceStyle.unspecified

    func templateApplicationInstrumentClusterScene(_ templateApplicationInstrumentClusterScene: CPTemplateApplicationInstrumentClusterScene, didConnect instrumentClusterController: CPInstrumentClusterController) {
        style = templateApplicationInstrumentClusterScene.contentStyle
        instrumentClusterController.inactiveDescriptionVariants = ["Choose a route on the car display", "Choose a route"]
        instrumentClusterController.delegate = self
    }

    func templateApplicationInstrumentClusterScene(_ templateApplicationInstrumentClusterScene: CPTemplateApplicationInstrumentClusterScene, didDisconnectInstrumentClusterController instrumentClusterController: CPInstrumentClusterController) {
        DashboardCarNavigator.shared.removeMap(of: .cluster)
    }

    func contentStyleDidChange(_ contentStyle: UIUserInterfaceStyle) {
        style = contentStyle
        DashboardCarNavigator.shared.setContentStyle(contentStyle, of: .cluster)
    }

    func sceneWillEnterForeground(_ scene: UIScene) {
        DashboardCarNavigator.shared.setShowing(true, of: .cluster)
    }

    func sceneDidEnterBackground(_ scene: UIScene) {
        DashboardCarNavigator.shared.setShowing(false, of: .cluster)
    }

    // CarPlay calls the delegate of the controller on the main thread, although the protocol names no actor.
    nonisolated func instrumentClusterControllerDidConnect(_ instrumentClusterWindow: UIWindow) {
        MainActor.assumeIsolated {
            DashboardCarNavigator.shared.showMap(on: .cluster, in: instrumentClusterWindow, style: style)
        }
    }

    nonisolated func instrumentClusterControllerDidDisconnectWindow(_ instrumentClusterWindow: UIWindow) {
        MainActor.assumeIsolated {
            DashboardCarNavigator.shared.removeMap(of: .cluster)
        }
    }

    nonisolated func instrumentClusterControllerDidZoom(in instrumentClusterController: CPInstrumentClusterController) {
        MainActor.assumeIsolated {
            DashboardCarNavigator.shared.zoomCluster("in")
        }
    }

    nonisolated func instrumentClusterControllerDidZoomOut(_ instrumentClusterController: CPInstrumentClusterController) {
        MainActor.assumeIsolated {
            DashboardCarNavigator.shared.zoomCluster("out")
        }
    }
}
