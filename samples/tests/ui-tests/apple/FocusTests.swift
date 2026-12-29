import XCTest

#if os(iOS) || os(tvOS)
// GUI-016: the element of the control that holds the focus of the GUI holds the focus of UIKit, which XCUITest reads as "hasFocus", and the focus of UIKit follows it when the remote of the Apple TV or a tap on an iPad moves it.
class FocusTests: TestProjectCase {
    override var code: String {
        "GUI-016"
    }

    func testTheElementOfTheFocusedButtonHoldsTheFocusOfUIKit() throws {
#if os(tvOS)
        waitForFocus("N5")
        XCUIRemote.shared.press(.right)
        waitForFocus("N6")
#else
        try XCTSkipIf(UIDevice.current.userInterfaceIdiom != .pad, "UIKit moves its focus with a keyboard only on an iPad, so the elements of an iPhone hold no focus of UIKit.")
        try skipWithoutFocusSystem()

        // The test types no key, since XCUITest takes the attached keyboard away until the next boot once it types one with a keyboard of its own.
        waitForFocus("N5")
        waitFor(element("Enter the scope")).tap()
        waitForFocus("Inside 1")
        waitFor(element("Leave")).tap()
        waitForFocus("Enter the scope")
#endif
        try saveScreenshot("focus-moved")
    }

#if os(iOS)
    // UIKit gives the window of the runner a focus system as it gives the window of the app one, so the runner knows whether there is a focus to read.
    func skipWithoutFocusSystem() throws {
        let windows = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.flatMap(\.windows)
        try XCTSkipIf(windows.allSatisfy { UIFocusSystem.focusSystem(for: $0) == nil }, "An iPad has a focus of UIKit only while a keyboard is attached, and this one has none.")
    }
#endif
}
#endif
