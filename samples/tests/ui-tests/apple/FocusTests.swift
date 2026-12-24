import XCTest

#if os(iOS) || os(tvOS)
// GUI-016: the element of the control that holds the focus of the GUI holds the focus of UIKit, which XCUITest reads as "hasFocus", and the remote of the Apple TV or the arrow keys of a keyboard on an iPad move it to the next control.
class FocusTests: TestProjectCase {
    override var code: String {
        "GUI-016"
    }

    func testTheElementOfTheFocusedButtonHoldsTheFocusOfUIKit() throws {
#if os(iOS)
        try XCTSkipIf(UIDevice.current.userInterfaceIdiom != .pad, "UIKit moves its focus with a keyboard only on an iPad, so the elements of an iPhone hold no focus of UIKit.")
#endif
        waitForFocus("N5")
#if os(tvOS)
        XCUIRemote.shared.press(.right)
#else
        // The first arrow on a device with a touch screen only shows the focus ring, and the second one moves the focus.
        app.typeKey(XCUIKeyboardKey.rightArrow, modifierFlags: [])
        app.typeKey(XCUIKeyboardKey.rightArrow, modifierFlags: [])
#endif
        waitForFocus("N6")
        try saveScreenshot("focus-moved")
    }

    // Waits until the element with the label holds the focus of UIKit, and names the element that holds it instead when it never does.
    func waitForFocus(_ label: String, file: StaticString = #filePath, line: UInt = #line) {
        let target = app.descendants(matching: .any).matching(NSPredicate(format: "(label == %@ OR identifier == %@) AND hasFocus == true", label, label)).firstMatch
        let focused = app.descendants(matching: .any).matching(NSPredicate(format: "hasFocus == true")).firstMatch
        waitUntil("The element \"\(label)\" does not hold the focus of UIKit, while \"\(focused.exists ? focused.label : "nothing")\" does.", file: file, line: line) {
            target.exists
        }
    }
}
#endif
