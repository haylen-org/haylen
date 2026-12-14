import XCTest

#if os(iOS) && !targetEnvironment(macCatalyst)
// The car display of CarPlay shows the map of the app under the map template, whose bar and map buttons carry the images that the app rendered and hide by themselves, previews the routes of the dashboard and guides the trip that the driver starts there, with the maneuvers of the Lua route, also while the phone shows its Home Screen. CarPlay draws the templates of the app in a process of the system, so the test drives the car display through the CarPlay apps of the system. No command attaches the CarPlay display of a simulator without a window, so without one the test is skipped.
class CarPlayTests: HaylenUITestCase {
    static let carPlay = "com.apple.CarPlayApp"
    static let templates = "com.apple.CarPlayTemplateUIHost"
    // CarPlay hides the bar and the map buttons of a map template about ten seconds after the last touch.
    static let hideTimeout: TimeInterval = 20

    func testTheCarDisplayGuidesTheChosenRoute() throws {
        waitFor(element("Navigation"))
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        try XCTSkipIf(carPlay.state == .notRunning, "The device has no CarPlay display. Attach the one of a simulator with I/O > External Displays > CarPlay of the Simulator app of Xcode 26.")

        open(appLabeled: "Car Dashboard", in: carPlay)
        let templates = XCUIApplication(bundleIdentifier: Self.templates)

        // The map buttons show the images of the app, and the bar and the buttons leave the whole display to the map until a tap brings them back.
        barButton(in: templates)
        let zoomIn = labeled("CPSMapButton1", in: templates)
        XCTAssertTrue(zoomIn.exists && labeled("CPSMapButton3", in: templates).exists, "The map buttons must show once the app handed over their images.")
        waitUntil("CarPlay must hide the bar and the map buttons by themselves.", timeout: Self.hideTimeout) {
            !bar(of: templates).buttons.firstMatch.exists && !zoomIn.exists
        }
        showBar(of: templates)
        waitFor(zoomIn)

        pressBarButton(in: templates)
        waitFor(labeled("Downtown", in: templates))
        waitFor(labeled("Go", in: templates)).tap()

        // The phone goes to its Home Screen, and the app keeps driving the car display, which still shows it.
        let firstTurn = waitFor(labeled(startingWith: "Turn right", in: templates))
        XCUIDevice.shared.press(.home)
        waitUntil("The guidance does not move on to the next maneuver once the car turns.") {
            !firstTurn.exists && labeled(startingWith: "Turn left", in: templates).exists
        }

        // The car follows Lake Drive along the lake, and the guidance counts down the distance to the next turn.
        let alongTheLake = templates.descendants(matching: .any).matching(NSPredicate(format: "label MATCHES %@", "^2[.,][0-4] (km|mi)$")).firstMatch
        waitFor(alongTheLake)

        pressBarButton(in: templates)
        waitUntil("Ending the guidance must bring back the button of the routes.") {
            !labeled(startingWith: "Turn left", in: templates).exists
        }
        barButton(in: templates)
    }

    // CarPlay keeps showing the last app it opened, so the test opens an app from the home screen, which the home button of its status bar shows.
    func open(appLabeled name: String, in carPlay: XCUIApplication) {
        let icon = labeled(name, in: carPlay)
        if !icon.waitForExistence(timeout: 5) {
            carPlay.descendants(matching: .any)["CARStatusBarHomeButton"].tap()
        }
        waitFor(icon).tap()
    }

    func bar(of templates: XCUIApplication) -> XCUIElement {
        templates.navigationBars["CPSMapTemplateView"]
    }

    // The bar holds one button at a time, an image of the app without a label, which shows again with a tap on the map when CarPlay hid the bar.
    @discardableResult
    func barButton(in templates: XCUIApplication) -> XCUIElement {
        let button = bar(of: templates).buttons.firstMatch
        if !button.waitForExistence(timeout: 3) {
            showBar(of: templates)
        }
        return waitFor(button)
    }

    // A tap on the map starts the time of the bar again, so the bar stays while the test presses its button.
    func pressBarButton(in templates: XCUIApplication) {
        showBar(of: templates)
        barButton(in: templates).tap()
    }

    func showBar(of templates: XCUIApplication) {
        templates.windows.firstMatch.coordinate(withNormalizedOffset: CGVector(dx: 0.6, dy: 0.5)).tap()
    }

    func labeled(_ label: String, in root: XCUIApplication) -> XCUIElement {
        root.descendants(matching: .any).matching(NSPredicate(format: "label == %@", label)).firstMatch
    }

    func labeled(startingWith prefix: String, in root: XCUIApplication) -> XCUIElement {
        root.descendants(matching: .any).matching(NSPredicate(format: "label BEGINSWITH %@", prefix)).firstMatch
    }
}
#endif
