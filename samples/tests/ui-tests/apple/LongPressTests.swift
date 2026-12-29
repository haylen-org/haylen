import XCTest

#if os(iOS) || os(tvOS)
// GUI-059: a press that rests on a control is one long press and no click, from a finger and from the remote of the Apple TV, while quick presses are clicks and count.
class LongPressTests: TestProjectCase {
    override var code: String {
        "GUI-059"
    }

    // How long a press rests on a control, and how long a click after it would have to show.
    static let holdTime: TimeInterval = 1
    static let clickTime: TimeInterval = 1

    func testAPressThatRestsIsNoClick() throws {
#if os(tvOS)
        waitForFocus("Save")
        XCUIRemote.shared.press(.select, forDuration: Self.holdTime)
        expectOnlyALongPress("On the button at .*, from the focus\\.")
        XCUIRemote.shared.press(.select)
        waitFor(element("Click"))
#else
        waitFor(element("Save")).press(forDuration: Self.holdTime)
        expectOnlyALongPress("On the button at .*, from touch\\.")
        waitFor(element("Map")).doubleTap()
        waitFor(element("Double click"))
        waitFor(element("On the row \"map\"."))
#endif
        try saveScreenshot("long-press")
    }

    func expectOnlyALongPress(_ place: String, file: StaticString = #filePath, line: UInt = #line) {
        waitFor(element(matching: place), file: file, line: line)
        XCTAssertFalse(element("Click").waitForExistence(timeout: Self.clickTime), "The long press is a click too.", file: file, line: line)
        XCTAssertTrue(element("Long press").exists, "The page does not show the long press as its last event.", file: file, line: line)
    }
}
#endif
