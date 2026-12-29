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
}
#endif
