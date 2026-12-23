import XCTest

#if os(iOS)
// The home stays as the person left it once the app ends, since the watch may start the app again without a window at any time.
class HomeStateTests: HaylenUiTestCase {
    override var launchArguments: [String] {
        ["--fresh-home"]
    }

    func testTheHomeStaysAsThePersonLeftItWhenTheAppStartsAgain() throws {
        tap("Security")
        waitFor(element("2 of 3 locked"))
        tap("Front door locked")
        waitFor(element("1 of 3 locked"))

        // The app writes the home when it goes to the background, and the system suspends it once it did.
        XCUIDevice.shared.press(.home)
        XCTAssertTrue(app.wait(for: .runningBackgroundSuspended, timeout: Self.timeout), "The app did not finish its work in the background.")
        app.terminate()

        app.launchArguments = []
        app.launch()
        tap("Security")
        waitFor(element("1 of 3 locked"))
    }
}
#endif
