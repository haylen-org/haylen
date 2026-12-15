import XCTest

#if os(iOS)
// P3D-004: the test project, an app of landscape, comes back from the background after the device turned to portrait and back to landscape with its 3D view running, where an iPad shows the screen that asks to turn the device while its window is tall and an iPhone keeps the app in landscape.
class BackgroundTurnTests: TestProjectCase {
    override var code: String {
        "P3D-004"
    }

    override func tearDownApp() throws {
        XCUIDevice.shared.orientation = .landscapeLeft
        try super.tearDownApp()
    }

    func testTheAppComesBackFromTheBackgroundInEitherOrientation() throws {
        comeBack(turnedTo: .portrait)
        if isPad {
            waitFor(element(OrientationTests.turnCaption))
        } else {
            waitFor(element(code))
        }
        expectNoError()
        try saveScreenshot("back-in-portrait")

        comeBack(turnedTo: .landscapeLeft)
        XCTAssertTrue(element(OrientationTests.turnCaption).waitForNonExistence(timeout: Self.timeout), "The turn screen stays once the app comes back in landscape.")
        waitFor(element(code))
        expectNoError()
        try saveScreenshot("back-in-landscape")
    }

    // Sends the app to the background, turns the device there and brings the app back to the front.
    func comeBack(turnedTo orientation: UIDeviceOrientation) {
        goHome()
        XCUIDevice.shared.orientation = orientation
        app.activate()
        waitUntil("The app does not come back to the front.") {
            app.state == .runningForeground
        }
    }

    // The error screen shows in the first frames after the window of the app changed, so the test watches for it a few seconds.
    func expectNoError() {
        XCTAssertFalse(element("Copy report").waitForExistence(timeout: 5), "The app shows its error screen.")
    }
}
#endif
