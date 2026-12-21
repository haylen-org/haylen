import XCTest

#if os(iOS) && !targetEnvironment(macCatalyst)
// CarPlay starts the app for its Dashboard as its display attaches while the app is installed, without the phone, and gives the Dashboard scene only to that process, so the test connects the car again and attaches to that process for every check. The car display of CarPlay shows the city map of the app under the map template, whose bar and map buttons carry the images that the app rendered and hide by themselves, and previews the trips of the app. The Dashboard shows the map of the app with the shortcuts to its trips, and a shortcut previews its trip on the car display. The trip that the driver starts there is guided with the maneuvers of the Lua route while the phone shows its Home Screen, goes on after the person opens the app on the phone and leaves it for the Home Screen, and the Dashboard shows the map of the app with that guidance. When the person ends the app in the app switcher of the phone, CarPlay goes back to its home screen of apps and starts the app again for its scenes, so the app opens again on the car display. CarPlay draws the templates of the app in a process of the system, so the test drives the car display through the CarPlay apps of the system. Only the Simulator app attaches the CarPlay display of a simulator, so without one the test is skipped.
class CarPlayTests: HaylenUiTestCase {
    static let carPlay = "com.apple.CarPlayApp"
    static let templates = "com.apple.CarPlayTemplateUIHost"
    // CarPlay hides the bar and the map buttons of a map template about ten seconds after the last touch.
    static let hideTimeout: TimeInterval = 20
    static let appName = "Haylen Rides"
    static let firstTrip = "Home"
    // The car drives the trip home at city speed, so its turn and its arrival take about a minute.
    static let driveTimeout: TimeInterval = 120

    override var launchesApp: Bool {
        false
    }

    func testTheCarRunsTheAppAlone() throws {
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        try XCTSkipIf(carPlay.state == .notRunning, "The device has no CarPlay display. Attach the one of a simulator with I/O > External Displays > CarPlay of the Simulator app of Xcode 26.")
        connectCarPlay()
        waitUntil("CarPlay did not start the app for its Dashboard after the car connected again.") {
            app.state == .runningBackground
        }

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
        waitFor(labeled(Self.firstTrip, in: templates))
        waitFor(labeled("Go", in: templates))
        pressBarButton(in: templates)
        waitUntil("Closing the previews must bring back the button of the routes.") {
            !labeled("Go", in: templates).exists
        }

        // While no guidance drives, the Dashboard shows the map of the app with a shortcut to a trip, which opens the app on the car display with the route of the trip previewed. CarPlay draws the shortcuts in the process of its templates, beside the map that its home screen draws.
        let map = showDashboard(of: carPlay)
        waitUntil("The Dashboard must offer the shortcut to the first trip of the app.") {
            dashboardShows(startingWith: Self.firstTrip, of: carPlay, in: templates)
        }
        let shortcut = try shortcutButton(Self.firstTrip, in: templates)
        XCTAssertFalse(showsPlaceholder(map), "The Dashboard must show the map of the app instead of its icon.")
        shortcut.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5)).tap()
        // CarPlay slides the app with the preview over its Dashboard, which takes every press until it leaves the tree.
        waitUntil("The shortcut must open the app on the car display.") {
            !map.exists
        }
        let go = waitFor(labeled("Go", in: templates))
        // The windows of the Dashboard stay in the tree of the templates above the car display, where XCUITest finds no point of the button of the preview to tap, so the test taps its place.
        go.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5)).tap()

        // The app guides the trip on the car display while the phone shows its Home Screen: the car drives west along Ash Street and turns left onto Hill Street, and the guidance counts down the distance to the turn.
        let firstTurn = waitFor(labeled("Turn left onto Hill Street", in: templates))
        let toTheTurn = templates.descendants(matching: .any).matching(NSPredicate(format: "label MATCHES %@", "^[0-9]+ (m|ft)$")).firstMatch
        waitFor(toTheTurn)

        // The person opens the app on the phone and leaves it for the Home Screen, and the car display keeps the app running: the guidance counts the distance down while the app is in the background on the phone.
        app.activate()
        waitUntil("The app must open on the phone.") {
            app.state == .runningForeground
        }
        // The scene of the car display keeps the app in the foreground, so the phone shows its Home Screen once the icon of the app takes a tap there.
        XCUIDevice.shared.press(.home)
        let icon = Self.system.icons[Self.appName]
        waitUntil("The app must leave the phone for its Home Screen.") {
            icon.exists && icon.isHittable
        }
        let distances = distanceTexts(in: templates)
        waitUntil("The guidance must count the distance down while the app is in the background on the phone.", timeout: Self.driveTimeout) {
            distanceTexts(in: templates) != distances
        }

        // The Dashboard of CarPlay shows the map that the app draws on the display of its scene, with the maneuver of the guidance over it, and the guidance moves on to the arrival on the car display.
        showDashboard(of: carPlay)
        waitUntil("The Dashboard of CarPlay must show the guidance of the app.") {
            dashboardShows(startingWith: "Turn left", of: carPlay, in: templates)
        }
        openApp(in: carPlay)
        waitUntil("The guidance does not move on to the arrival once the car turns.", timeout: Self.driveTimeout) {
            !firstTurn.exists && labeled("Arrive at Home", in: templates).exists
        }
        pressBarButton(in: templates)
        waitUntil("Ending the guidance must bring back the button of the routes.") {
            !labeled("Arrive at Home", in: templates).exists
        }
        barButton(in: templates)
    }

    // The person ends the app in the app switcher of the phone while its map shows on the car display. CarPlay leaves the app for its home screen of apps and starts the app again in the background for its scenes, and the app that the driver opens again on the car display draws its map and hands over the images of its buttons.
    func testTheCarOpensTheAppAgainAfterThePhoneEndsIt() throws {
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        try XCTSkipIf(carPlay.state == .notRunning, "The device has no CarPlay display. Attach the one of a simulator with I/O > External Displays > CarPlay of the Simulator app of Xcode 26.")
        connectCarPlay()
        waitUntil("CarPlay did not start the app for its Dashboard after the car connected again.") {
            app.state == .runningBackground
        }
        openApp(in: carPlay)
        let templates = XCUIApplication(bundleIdentifier: Self.templates)
        barButton(in: templates)

        app.activate()
        waitUntil("The app must open on the phone.") {
            app.state == .runningForeground
        }
        endInAppSwitcher()
        waitUntil("CarPlay must start the app again for its scenes.") {
            app.state == .runningBackground
        }

        openApp(in: carPlay)
        barButton(in: templates)
        XCTAssertTrue(labeled("CPSMapButton1", in: templates).exists, "The map buttons must show the images of the app that CarPlay started again.")
    }

    // CarPlay keeps the scene of an app whose process ends while its map shows on the car display, and leaves that display blank for every later process of the app, so each test leaves CarPlay on its home screen of apps before the app ends.
    override func tearDownApp() throws {
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        if carPlay.state != .notRunning {
            showHomeScreen(of: carPlay)
        }
        try super.tearDownApp()
    }

    // The app switcher of a phone without a home button opens with a slow drag up from the bottom edge that holds for a moment, and a swipe that throws the card of the app up ends its process.
    func endInAppSwitcher() {
        let bottom = Self.system.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.995))
        let middle = Self.system.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.55))
        bottom.press(forDuration: 0.1, thenDragTo: middle, withVelocity: .slow, thenHoldForDuration: 1)
        let card = Self.system.descendants(matching: .any).matching(NSPredicate(format: "identifier BEGINSWITH %@", "card:\(identifier!):")).firstMatch
        waitFor(card).swipeUp(velocity: .fast)
        waitUntil("The app switcher must end the app.") {
            !card.exists
        }
    }

    // CarPlay keeps showing the last app it opened, so the test opens the app from the home screen.
    func openApp(in carPlay: XCUIApplication) {
        showHomeScreen(of: carPlay)
        labeled(Self.appName, in: carPlay).tap()
    }

    // The home button of the status bar of CarPlay leaves an app for the home screen of apps or the Dashboard, whichever showed last, and moves between the two. Both keep the other in the tree beside the display, so a screen shows only where a tap reaches it.
    func showHomeScreen(of carPlay: XCUIApplication) {
        show(labeled(Self.appName, in: carPlay), of: carPlay, "CarPlay must show its home screen of apps.")
    }

    // The map of the Dashboard is the place where the Dashboard shows the map of the app, or its icon.
    @discardableResult
    func showDashboard(of carPlay: XCUIApplication) -> XCUIElement {
        let map = carPlay.descendants(matching: .any)["CARAppTodayViewMapView"]
        show(map, of: carPlay, "CarPlay must show its Dashboard.")
        return map
    }

    func show(_ element: XCUIElement, of carPlay: XCUIApplication, _ message: String) {
        for _ in 0..<2 where !isShowing(element, timeout: 5) {
            homeButton(of: carPlay).tap()
        }
        waitUntil(message) {
            element.exists && element.isHittable
        }
    }

    // A screen of CarPlay slides in, so its elements take a tap only once it stopped.
    func isShowing(_ element: XCUIElement, timeout: TimeInterval) -> Bool {
        let shown = XCTNSPredicateExpectation(predicate: NSPredicate(format: "exists == true AND hittable == true"), object: element)
        return XCTWaiter.wait(for: [shown], timeout: timeout) == .completed
    }

    // A shortcut of the Dashboard is a button without a label that covers the name of its trip, so the test finds the button under the name, and taps its place, since XCUITest never counts the cards of the Dashboard as hittable.
    func shortcutButton(_ trip: String, in templates: XCUIApplication) throws -> XCUIElement {
        let name = waitFor(labeled(trip, in: templates))
        let center = CGPoint(x: name.frame.midX, y: name.frame.midY)
        let button = templates.buttons.allElementsBoundByIndex.first { $0.frame.contains(center) }
        return try XCTUnwrap(button, "The Dashboard must show a button under the name of the trip \"\(trip)\".")
    }

    // CarPlay shows the icon of an app in the middle of the map of the Dashboard while the app draws nothing there.
    func showsPlaceholder(_ map: XCUIElement) -> Bool {
        map.descendants(matching: .image).allElementsBoundByIndex.contains { image in
            image.frame.width < map.frame.width / 2 && abs(image.frame.midX - map.frame.midX) < 1 && abs(image.frame.midY - map.frame.midY) < 1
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

    // CarPlay draws the cards of the Dashboard, its shortcuts and its guidance, in windows of the process of its templates over the widgets of its home screen, which XCUITest never counts as hittable, so a text shows on the Dashboard when it lies in the frame of those widgets.
    func dashboardShows(startingWith prefix: String, of carPlay: XCUIApplication, in templates: XCUIApplication) -> Bool {
        let widgets = carPlay.descendants(matching: .any)["CARAppTodayViewWidgetContainer"].frame
        let texts = templates.descendants(matching: .any).matching(NSPredicate(format: "label BEGINSWITH %@", prefix)).allElementsBoundByIndex
        return texts.contains { widgets.contains($0.frame) }
    }

    // The distances of the travel estimates that the panels of the guidance show.
    func distanceTexts(in templates: XCUIApplication) -> [String] {
        let estimates = templates.descendants(matching: .any).matching(NSPredicate(format: "label MATCHES %@", "^[0-9]+([.,][0-9])? (m|ft|km|mi)$"))
        return estimates.allElementsBoundByIndex.map(\.label)
    }

    func labeled(startingWith prefix: String, in root: XCUIApplication) -> XCUIElement {
        root.descendants(matching: .any).matching(NSPredicate(format: "label BEGINSWITH %@", prefix)).firstMatch
    }
}
#endif
