import XCTest

#if os(tvOS)
// PLT-007: a launched app hears a tap of the Menu button of the remote as the escape key and keeps playing, and a hold of play and pause leaves it for the test project.
class LaunchingTests: TestProjectCase {
    static let launched = "This app was launched by another app"

    override var code: String {
        "PLT-007"
    }

    func testTheMenuTapStaysInTheLaunchedAppAndThePlayPauseHoldLeavesIt() throws {
        let remote = XCUIRemote.shared
        activate("Launch the small app")
        waitFor(element(Self.launched))
        waitFor(element("No press yet"))

        remote.press(.menu)
        waitFor(element("Heard the escape key"))
        waitFor(element(Self.launched))
        try saveScreenshot("menu-kept")

        remote.press(.playPause, forDuration: 2.5)
        waitFor(element("Launch the small app"))
        try saveScreenshot("hold-left")
    }
}
#endif
