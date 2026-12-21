import XCTest

// PLG-009: a screen of the plugin answers the call, covers the app, refuses a second screen, closes on a cancel, answers the app that starts again under it as "screenRestored", and shows in SwiftUI too. The launch arguments open the test again after the restart, as the person would.
class ScreenTests: TestProjectCase {
    // The second after which the test restarts the app under the screen, with the time of a few frames.
    static let restartDelay: TimeInterval = 2

    override var code: String {
        "PLG-009"
    }

    func testTheScreenAnswersTheCallAndTheNextApp() throws {
        activate("Open the screen")
        activate(app.buttons["Confirm"])
        expectCheck("The screen answers the call", containing: "The person confirmed")
        expectCheck("The app is covered while the screen shows")
        expectCheck("A second screen fails with \"busy\"")

        activate("Cancel after a second", after: [.down])
        expectCheck("A cancel closes the screen", containing: "The call failed with \"cancelled\"")

        // The app restarts a second after the screen covers it, from a timer that nothing outside the app shows, so the test answers the screen once that time passed.
        activate("Restart under it", after: [.down])
        waitFor(app.buttons["Decline"])
        Thread.sleep(forTimeInterval: Self.restartDelay)
        activate(app.buttons["Decline"])
        expectCheck("The next app hears \"screenRestored\"", containing: "declined")

        // The app that starts again under the screen focuses "Open the screen", and the focus skips "Open by redirect", which only the web offers.
        activate("Open in SwiftUI", after: [.down, .down, .down])
        activate(app.buttons["Confirm"])
        expectCheck("The SwiftUI screen answers the call", containing: "The person confirmed")
        try saveScreenshot("screen-answers")
    }
}
