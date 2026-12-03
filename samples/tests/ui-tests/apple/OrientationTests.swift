import XCTest

#if os(iOS)
// An iPad turns and resizes the window of every app, so the test project, an app of landscape, asks to turn the device while a tall window fills the screen, and fits its whole design into a tall window beside another app.
class OrientationTests: HaylenUITestCase {
    static let turnCaption = "Turn your device to landscape."

    var multitasking: Multitasking?

    // The test project is an app of landscape.
    override var startOrientation: UIDeviceOrientation? {
        .landscapeLeft
    }

    override func setUp() async throws {
        try await super.setUp()
        try XCTSkipUnless(isPad, "Only an iPad gives an app of landscape a window of the other shape.")
    }

    override func tearDown() async throws {
        if let multitasking {
            arrangeWindow("Fill")
            setMultitasking(multitasking)
        }
        XCUIDevice.shared.orientation = .landscapeLeft
        try await super.tearDown()
    }

    func testATallWindowThatFillsTheScreenAsksToTurnTheDevice() throws {
        turnDevice(.portrait)
        waitFor(element(Self.turnCaption))
        try saveScreenshot("turn-screen")

        turnDevice(.landscapeLeft)
        XCTAssertTrue(element(Self.turnCaption).waitForNonExistence(timeout: Self.timeout), "The turn screen stays once the device turns to landscape.")
        waitFor(element("Platform"))
        try saveScreenshot("landscape")
    }

    func testATallWindowBesideAnotherAppFitsTheWholeDesign() throws {
        multitasking = setMultitasking(.windowedApps)
        // A window that fills the screen hides its controls, so a drag of its corner makes it a window of its own first.
        resizeWindow(by: CGVector(dx: -300, dy: -300))
        arrangeWindow("Left")
        waitUntil("The window of the app does not become tall at the left half of the screen.") {
            let frame = windowFrame
            return frame.height > frame.width
        }

        waitFor(element("Platform"))
        XCTAssertFalse(element(Self.turnCaption).exists, "A tall window that does not fill the screen shows the app instead of the turn screen.")
        try saveScreenshot("tall-window")
    }
}
#endif
