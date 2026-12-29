import XCTest

// The base of the UI tests that open one test of the test project, which the launch arguments "--test <code>" name, and read its checks. Each check is a card whose label is the line of its row, such as "Pass: The camera starts. The camera started at 640 by 480 pixels.".
class TestProjectCase: HaylenUiTestCase {
    // The code of the test that the app opens, such as "PLG-016".
    var code: String {
        preconditionFailure("A test class of the test project names the code of its test.")
    }

    override var launchArguments: [String] {
        ["--test", code]
    }

#if os(iOS)
    // The test project is an app of landscape.
    override var startOrientation: UIDeviceOrientation? {
        .landscapeLeft
    }
#endif

    override func setUp() async throws {
        try await super.setUp()
        waitFor(element(code))
    }

#if !os(tvOS)
    // Picks the item of the menu that shows with the title and waits until the menu closes. The menu bar of the Mac keeps items of the same titles in its closed menus, which take no click, so the item is the one that takes one.
    func pickMenuItem(_ title: String, file: StaticString = #filePath, line: UInt = #line) throws {
        let items = app.menuItems.matching(NSPredicate(format: "title == %@ OR label == %@", title, title))
        var shown: XCUIElement?
        waitUntil("No menu that shows holds the item \"\(title)\".", file: file, line: line) {
            shown = items.allElementsBoundByIndex.first { $0.isHittable }
            return shown != nil
        }
        let item = try XCTUnwrap(shown, file: file, line: line)
#if os(macOS)
        item.click()
#else
        item.tap()
#endif
        waitUntil("The menu stays after its item \"\(title)\" was picked.", file: file, line: line) {
            !items.allElementsBoundByIndex.contains { $0.isHittable }
        }
    }
#endif

#if os(iOS)
    // Drags an element up or down with a finger that rests before it lifts, so nothing flings.
    func drag(_ target: XCUIElement, by distance: CGFloat) {
        let start = target.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
        start.press(forDuration: 0.05, thenDragTo: start.withOffset(CGVector(dx: 0, dy: distance)), withVelocity: .slow, thenHoldForDuration: 0.3)
    }
#endif

#if os(iOS) || os(tvOS)
    // Waits until the element with the label holds the focus of UIKit, and names the element that holds it instead when it never does.
    func waitForFocus(_ label: String, file: StaticString = #filePath, line: UInt = #line) {
        let target = app.descendants(matching: .any).matching(NSPredicate(format: "(label == %@ OR identifier == %@) AND hasFocus == true", label, label)).firstMatch
        let focused = app.descendants(matching: .any).matching(NSPredicate(format: "hasFocus == true")).firstMatch
        waitUntil("The element \"\(label)\" does not hold the focus of UIKit, while \"\(focused.exists ? focused.label : "nothing")\" does.", file: file, line: line) {
            target.exists
        }
    }
#endif

#if os(tvOS)
    // How long a press of the remote has to show that it acts only once, and an app that nobody touches that nothing moves.
    static let restTime: TimeInterval = 2

    func rest() {
        RunLoop.current.run(until: Date().addingTimeInterval(Self.restTime))
    }

    // Waits until the element holds the focus of UIKit, and checks that it still does after a moment without a press.
    func waitForRestingFocus(_ label: String, file: StaticString = #filePath, line: UInt = #line) {
        waitForFocus(label, file: file, line: line)
        rest()
        let target = app.descendants(matching: .any).matching(NSPredicate(format: "(label == %@ OR identifier == %@) AND hasFocus == true", label, label)).firstMatch
        XCTAssertTrue(target.exists, "The element \"\(label)\" held the focus of UIKit and lost it without a press.", file: file, line: line)
    }

    // Waits until the list of a category stands with the focus on one of its tests, the one that a person opened last or else the first one, and checks that it still does after a moment without a press.
    func waitForRestingList(of prefix: String, file: StaticString = #filePath, line: UInt = #line) {
        let test = app.descendants(matching: .any).matching(NSPredicate(format: "label BEGINSWITH %@ AND hasFocus == true", "\(prefix)-")).firstMatch
        waitUntil("No test of the category \"\(prefix)\" holds the focus of UIKit.", file: file, line: line) { test.exists }
        rest()
        XCTAssertTrue(test.exists, "The list of the category \"\(prefix)\" lost the focus of UIKit without a press.", file: file, line: line)
    }

    // Waits until an element has a label that matches the regular expression, and checks that it still does after a moment without a press.
    func waitForRestingLabel(_ pattern: String, file: StaticString = #filePath, line: UInt = #line) {
        let target = waitFor(element(matching: pattern), file: file, line: line)
        rest()
        XCTAssertTrue(target.exists, "The element \"\(pattern)\" showed and changed without a press.", file: file, line: line)
    }
#endif

    // The card of the check with the name, in whatever state it is.
    func check(_ name: String) -> XCUIElement {
        let pattern = "(?s)(Waiting|Pass|Fail|Info|N/A): \(NSRegularExpression.escapedPattern(for: name))\\..*"
        return app.descendants(matching: .any).matching(NSPredicate(format: "label MATCHES %@", pattern)).firstMatch
    }

    // Waits until the check with the name reaches the state with a line that holds the text, and fails at once when the check fails instead. It returns the line of the check.
    @discardableResult
    func expectCheck(_ name: String, _ state: String = "Pass", containing text: String = "", timeout: TimeInterval = HaylenUiTestCase.timeout, file: StaticString = #filePath, line: UInt = #line) -> String {
        let card = check(name)
        let expected = "\(state): \(name)."
        waitUntil("The check \"\(name)\" does not reach \"\(state)\" with \"\(text)\". It reads \"\(card.exists ? card.label : "nothing")\".", timeout: timeout, file: file, line: line) {
            guard card.exists else {
                return false
            }

            let label = card.label
            return label.hasPrefix("Fail: ") || (label.hasPrefix(expected) && (text.isEmpty || label.contains(text)))
        }

        let settled = card.exists ? card.label : ""
        XCTAssertTrue(settled.hasPrefix(expected), "The check reads \"\(settled)\" instead of \"\(state)\".", file: file, line: line)
        return settled
    }
}
