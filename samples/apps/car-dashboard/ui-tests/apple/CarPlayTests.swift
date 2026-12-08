import XCTest

#if os(iOS) && !targetEnvironment(macCatalyst)
// The car display of CarPlay previews the routes of the dashboard and guides the trip that the driver starts there, with the maneuvers of the Lua route. CarPlay draws the templates of the app in a process of the system, so the test drives the car display through the CarPlay apps of the system. No public tool attaches the CarPlay display of a simulator without a window of the device tools of Xcode, so without one the test is skipped.
class CarPlayTests: HaylenUITestCase {
    static let carPlay = "com.apple.CarPlayApp"
    static let templates = "com.apple.CarPlayTemplateUIHost"

    func testTheCarDisplayGuidesTheChosenRoute() throws {
        waitFor(element("Navigation"))
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        try XCTSkipIf(carPlay.state == .notRunning, "The device has no CarPlay display. Attach the one of a simulator from the window of the device tools of Xcode.")

        waitFor(labeled("Car Dashboard", in: carPlay)).tap()
        let templates = XCUIApplication(bundleIdentifier: Self.templates)
        waitFor(labeled("Routes", in: templates)).tap()
        waitFor(labeled("Via Nations Avenue and Lake Drive", in: templates))
        waitFor(labeled("Go", in: templates)).tap()

        let firstTurn = waitFor(labeled(startingWith: "Turn right", in: templates))
        waitFor(labeled("End", in: templates))
        waitUntil("The guidance does not move on to the next maneuver once the car turns.") {
            !firstTurn.exists && labeled(startingWith: "Turn left", in: templates).exists
        }

        labeled("End", in: templates).tap()
        waitFor(labeled("Routes", in: templates))
    }

    func labeled(_ label: String, in root: XCUIApplication) -> XCUIElement {
        root.descendants(matching: .any).matching(NSPredicate(format: "label == %@", label)).firstMatch
    }

    func labeled(startingWith prefix: String, in root: XCUIApplication) -> XCUIElement {
        root.descendants(matching: .any).matching(NSPredicate(format: "label BEGINSWITH %@", prefix)).firstMatch
    }
}
#endif
