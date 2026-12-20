import XCTest

#if os(iOS)
// PRF-003: a choice of the settings screen that the app did not save reaches the disk when the app goes to the background, in the time that UIKit gives the app there, so the system suspends the app only once the write ended and the choice comes back after the system ends the suspended app.
class PreferencesBackgroundTests: TestProjectCase {
    // The choices of the difficulty, in their order from the start edge of its control.
    static let levels = ["Easy", "Normal", "Hard"]

    override var code: String {
        "PRF-003"
    }

    func testAChoiceComesBackAfterTheSystemEndsTheSuspendedApp() throws {
        let control = difficulty()
        let current = try XCTUnwrap(control.value as? String, "The difficulty shows no choice.")
        let chosen = current == "Hard" ? "Easy" : "Hard"
        try pick(chosen, in: control)
        waitUntil("The difficulty does not take \"\(chosen)\".") {
            control.value as? String == chosen
        }

        goHome()
        waitUntil("The system does not suspend the app in the background.") {
            app.state == .runningBackgroundSuspended
        }

        app.terminate()
        app.launch()
        waitFor(element(code))
        let restored = difficulty()
        waitUntil("The difficulty comes back as \"\(restored.value as? String ?? "nothing")\" instead of \"\(chosen)\".") {
            restored.value as? String == chosen
        }

        try saveScreenshot("difficulty-kept")
    }

    // The control of the difficulty, the one element whose value is one of its choices.
    func difficulty() -> XCUIElement {
        waitFor(app.descendants(matching: .any).matching(NSPredicate(format: "value IN %@", Self.levels)).firstMatch)
    }

    // Taps the middle of the segment of the choice.
    func pick(_ level: String, in control: XCUIElement) throws {
        let index = try XCTUnwrap(Self.levels.firstIndex(of: level), "The difficulty has no choice \"\(level)\".")
        let offset = (CGFloat(index) + 0.5) / CGFloat(Self.levels.count)
        control.coordinate(withNormalizedOffset: CGVector(dx: offset, dy: 0.5)).tap()
    }
}
#endif
