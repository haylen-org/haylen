import XCTest

#if os(iOS)
// The panel turns with the device and lays its cards out again in landscape and in portrait.
class OrientationTests: HaylenUiTestCase {
    // Every test starts with a home that nobody touched yet, whatever a run before it left.
    override var launchArguments: [String] {
        ["--fresh-home"]
    }

    override func tearDownApp() throws {
        XCUIDevice.shared.orientation = .portrait
        try super.tearDownApp()
    }

    func testThePanelTurnsWithTheDevice() throws {
        waitFor(element("Atrium House"))
        turnDevice(.landscapeLeft)
        waitFor(element("Energy use"))
        try saveScreenshot("landscape")
        turnDevice(.portrait)
        waitFor(element("Atrium House"))
        try saveScreenshot("portrait")
    }

    func testClimateSecurityAndPlaybackRespondToTouch() throws {
        waitFor(element("Atrium House"))

        tap("Climate")
        waitFor(element("21.5"))
        tap("Raise target temperature")
        waitFor(element("22.0"))
        let mode = waitFor(element("Climate mode"))
        mode.coordinate(withNormalizedOffset: CGVector(dx: 0.375, dy: 0.5)).tap()
        waitFor(element("Cooling"))
        try saveScreenshot("climate")

        tap("Security")
        waitFor(element("2 of 3 locked"))
        tap("Front door locked")
        waitFor(element("1 of 3 locked"))
        try saveScreenshot("security")

        tap("Devices")
        tap("Play")
        waitFor(element("Playing"), timeout: 12)
        tap("Pause")
        waitFor(element("Paused"))
        try saveScreenshot("devices")
    }

    func testLivingRoomCardOpensScenesAndRoomControls() throws {
        waitFor(element("Atrium House"))
        tap("Open scenes")
        tap("Movie scene")
        tap("Home")
        waitFor(element("Movie"))
        tap("Open living room controls")
        waitFor(element("Living room lights"))
    }
}
#endif
