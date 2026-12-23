import XCTest

// The watch app of the plugin `home-watch` turns the lights of the living room on and off through the app of the phone, which does not run, so the first request wakes it in the background and its Lua changes the home.
@MainActor
final class HomeWatchTests: XCTestCase {
    static let timeout: TimeInterval = 60
    static let identifier = "com.haylen.app.home.watchkitapp"

    func testATapChangesTheHomeOfTheClosedAppOfThePhone() {
        let watch = XCUIApplication(bundleIdentifier: Self.identifier)
        watch.launch()
        let lights = watch.switches["living.lights"]
        XCTAssertTrue(lights.waitForExistence(timeout: Self.timeout), "The phone did not send the state of the home.")
        let before = value(of: lights)

        // The switch follows the answer of the phone alone, so it changes only once the home did.
        lights.tap()
        waitForValue(of: lights, toChangeFrom: before)
        XCTAssertFalse(watch.descendants(matching: .any)["problem"].exists)

        let changed = value(of: lights)
        lights.tap()
        waitForValue(of: lights, toChangeFrom: changed)
        XCTAssertEqual(value(of: lights), before)
    }

    private func value(of element: XCUIElement) -> String {
        element.value as? String ?? ""
    }

    private func waitForValue(of element: XCUIElement, toChangeFrom value: String) {
        let change = XCTNSPredicateExpectation(predicate: NSPredicate(format: "value != %@ AND enabled == true", value), object: element)
        XCTAssertEqual(XCTWaiter().wait(for: [change], timeout: Self.timeout), .completed, "The phone did not answer the switch.")
    }
}
