import XCTest

#if os(iOS) && !targetEnvironment(macCatalyst)
// PLT-009: the scoreboard and the GUI open on the external display of the device, which UIKit connects as a scene of the app only because "window.externalDisplays" of the test project registers the accessory of external displays. A simulator shows its external display once "xcrun simctl io <device> screenConfig --display=external power on" turns it on, and without one the tests are skipped.
class SecondDisplayTests: TestProjectCase {
    override var code: String {
        "PLT-009"
    }

    func testTheScoreboardOpensOnTheExternalDisplay() throws {
        try open("Open on the next display")
        try saveScreenshot("second-display")
    }

    // VoiceOver reaches no element in the window of an external display, so the window of the app reads the GUI that shows there.
    func testTheWindowOfTheAppReadsTheGuiOfTheExternalDisplay() throws {
        try open("Open a GUI on it")
        waitFor(element("Press on this display"))
        waitFor(element("Pressed 0 times"))
        tap("Close the output")
        waitUntil("The window of the app still reads the GUI of the output that closed.") {
            !element("Press on this display").exists
        }
    }

    // Opens the output with the button and waits until the external display shows it.
    private func open(_ button: String) throws {
        tap(button)
        let opening = element(matching: "Opening on .*")
        let alone = element(startingWith: "Only the display of the window is connected.")
        waitUntil("The app neither opens the output nor tells that no other display is connected.") {
            opening.exists || alone.exists
        }
        try XCTSkipIf(alone.exists, "The device has no external display. Turn the one of a simulator on with \"xcrun simctl io <device> screenConfig --display=external power on\".")

        let status = element(matching: "(The output is .*|No output is open\\.)")
        var reported = ""
        waitUntil("The output does not show on the external display. The app reads \"\(reported)\".") {
            reported = status.exists ? status.label : ""
            return reported.range(of: "^The output is shown, \\d+ by \\d+ pixels at [0-9.]+x\\.", options: .regularExpression) != nil
        }
    }
}
#endif
