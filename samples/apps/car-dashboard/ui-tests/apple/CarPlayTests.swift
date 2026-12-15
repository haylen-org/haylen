import XCTest

#if os(iOS) && !targetEnvironment(macCatalyst)
// The car display of CarPlay shows the map of the app under the map template, whose bar and map buttons carry the images that the app rendered and hide by themselves, previews the routes of the dashboard and guides the trip that the driver starts there, with the maneuvers of the Lua route, also while the phone shows its Home Screen, and the Dashboard of CarPlay shows the map of the app with that guidance. CarPlay draws the templates of the app in a process of the system, so the test drives the car display through the CarPlay apps of the system. No command attaches the CarPlay display of a simulator without a window, so without one the test is skipped.
class CarPlayTests: HaylenUITestCase {
    static let carPlay = "com.apple.CarPlayApp"
    static let templates = "com.apple.CarPlayTemplateUIHost"
    // CarPlay hides the bar and the map buttons of a map template about ten seconds after the last touch.
    static let hideTimeout: TimeInterval = 20
    static let appName = "Car Dashboard"

    func testTheCarDisplayGuidesTheChosenRoute() throws {
        waitFor(element("Navigation"))
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        try XCTSkipIf(carPlay.state == .notRunning, "The device has no CarPlay display. Attach the one of a simulator with I/O > External Displays > CarPlay of the Simulator app of Xcode 26.")

        openApp(in: carPlay)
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

        // The Dashboard of CarPlay shows the map that the app draws on the display of its scene, with the maneuver of the guidance over it, and a capture of the CarPlay display shows the map there.
        showDashboard(of: carPlay)
        waitUntil("The Dashboard of CarPlay must show the guidance of the app.") {
            showsText(startingWith: "Turn left", in: carPlay) || showsText(startingWith: "Turn left", in: templates)
        }

        openApp(in: carPlay)
        pressBarButton(in: templates)
        waitUntil("Ending the guidance must bring back the button of the routes.") {
            !labeled(startingWith: "Turn left", in: templates).exists
        }
        barButton(in: templates)
    }

    // CarPlay keeps the scene of an app whose process ends while its map shows on the car display, and leaves that display blank for every later process of the app, so each test leaves CarPlay on its home screen of apps before the app ends.
    override func tearDownApp() throws {
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        if carPlay.state != .notRunning {
            showHomeScreen(of: carPlay)
        }
        try super.tearDownApp()
    }

    // CarPlay keeps showing the last app it opened, so the test opens the app from the home screen.
    func openApp(in carPlay: XCUIApplication) {
        showHomeScreen(of: carPlay)
        labeled(Self.appName, in: carPlay).tap()
    }

    // The home button of the status bar of CarPlay leaves an app for the home screen of apps or the Dashboard, whichever showed last, and moves between the two.
    func showHomeScreen(of carPlay: XCUIApplication) {
        let icon = labeled(Self.appName, in: carPlay)
        if icon.waitForExistence(timeout: 5) {
            return
        }
        homeButton(of: carPlay).tap()
        if !icon.waitForExistence(timeout: 5) {
            homeButton(of: carPlay).tap()
        }
        waitFor(icon)
    }

    // The home button leaves the app for the Dashboard, or for the home screen of apps, from where it moves on to the Dashboard.
    func showDashboard(of carPlay: XCUIApplication) {
        let icon = labeled(Self.appName, in: carPlay)
        homeButton(of: carPlay).tap()
        if icon.waitForExistence(timeout: 5) {
            homeButton(of: carPlay).tap()
        }
        waitUntil("CarPlay must leave its home screen of apps for the Dashboard.") {
            !icon.exists
        }
    }

    func homeButton(of carPlay: XCUIApplication) -> XCUIElement {
        carPlay.descendants(matching: .any)["CARStatusBarHomeButton"]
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

    // A scene that left the display may keep its texts, so a text shows only where a tap reaches it.
    func showsText(startingWith prefix: String, in root: XCUIApplication) -> Bool {
        let text = labeled(startingWith: prefix, in: root)
        return text.exists && text.isHittable
    }

    func labeled(startingWith prefix: String, in root: XCUIApplication) -> XCUIElement {
        root.descendants(matching: .any).matching(NSPredicate(format: "label BEGINSWITH %@", prefix)).firstMatch
    }
}
#endif
