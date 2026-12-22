#if os(macOS)
import XCTest

// GUI-016: the element of the control that holds the focus of the GUI reads as focused, as a control of AppKit with the keyboard focus does, and the arrow keys move it to the next control. A Mac Catalyst app tells it through the focus system of UIKit, whose focused item the Mac reads as the keyboard focus.
class MacFocusTests: TestProjectCase {
    override var code: String {
        "GUI-016"
    }

    func testTheElementOfTheFocusedButtonReadsAsFocused() throws {
        waitForFocus("N5")
        app.typeKey(XCUIKeyboardKey.rightArrow, modifierFlags: [])
        waitForFocus("N6")
        try saveScreenshot("focus-moved")
    }

    // Waits until the element with the label reads as focused, which XCUITest reads on a Mac as the keyboard focus of the element, and names the element that holds the focus instead when it never does.
    func waitForFocus(_ label: String, file: StaticString = #filePath, line: UInt = #line) {
        let target = app.descendants(matching: .any).matching(NSPredicate(format: "(label == %@ OR identifier == %@) AND hasKeyboardFocus == true", label, label)).firstMatch
        let focused = app.descendants(matching: .any).matching(NSPredicate(format: "hasKeyboardFocus == true")).firstMatch
        waitUntil("The element \"\(label)\" does not read as focused, while \"\(focused.exists ? focused.label : "nothing")\" does.", file: file, line: line) {
            target.exists
        }
    }
}
#endif
