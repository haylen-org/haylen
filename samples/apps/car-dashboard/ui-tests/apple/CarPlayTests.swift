import XCTest

#if os(iOS) && !targetEnvironment(macCatalyst)
// The car display of CarPlay previews the routes of the dashboard and guides the trip that the driver starts there, with the maneuvers of the Lua route. CarPlay draws the templates of the app in a process of the system, so the test drives the car display through the CarPlay apps of the system. No command attaches the CarPlay display of a simulator without a window, so without one the test is skipped.
class CarPlayTests: HaylenUITestCase {
    static let carPlay = "com.apple.CarPlayApp"
    static let templates = "com.apple.CarPlayTemplateUIHost"

    func testTheCarDisplayGuidesTheChosenRoute() throws {
        waitFor(element("Navigation"))
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        try XCTSkipIf(carPlay.state == .notRunning, "The device has no CarPlay display. Attach the one of a simulator with I/O > External Displays > CarPlay of the Simulator app of Xcode 26.")

        // CarPlay keeps showing the last app it opened, so the test opens the app from the home screen, which the home button of its status bar shows.
        let icon = labeled("Car Dashboard", in: carPlay)
        if !icon.waitForExistence(timeout: 5) {
            carPlay.descendants(matching: .any)["CARStatusBarHomeButton"].tap()
        }
        waitFor(icon).tap()
        let templates = XCUIApplication(bundleIdentifier: Self.templates)
        waitFor(labeled("Routes", in: templates)).tap()
        waitFor(labeled("Downtown", in: templates))
        waitFor(labeled("Go", in: templates)).tap()

        let firstTurn = waitFor(labeled(startingWith: "Turn right", in: templates))
        waitUntil("The guidance does not move on to the next maneuver once the car turns.") {
            !firstTurn.exists && labeled(startingWith: "Turn left", in: templates).exists
        }

        showBars(of: templates)
        waitFor(labeled("End", in: templates)).tap()
        waitFor(labeled("Routes", in: templates))
    }

    // CarPlay hides the bar of a map template a few seconds after the last touch, and a tap on the map shows it again, as it does for a driver.
    func showBars(of templates: XCUIApplication) {
        templates.windows.firstMatch.coordinate(withNormalizedOffset: CGVector(dx: 0.75, dy: 0.5)).tap()
    }

    func labeled(_ label: String, in root: XCUIApplication) -> XCUIElement {
        root.descendants(matching: .any).matching(NSPredicate(format: "label == %@", label)).firstMatch
    }

    func labeled(startingWith prefix: String, in root: XCUIApplication) -> XCUIElement {
        root.descendants(matching: .any).matching(NSPredicate(format: "label BEGINSWITH %@", prefix)).firstMatch
    }
}
#endif
