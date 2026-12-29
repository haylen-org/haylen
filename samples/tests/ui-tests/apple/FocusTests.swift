import XCTest

#if os(iOS)
import GameController
#endif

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
        try skipWithoutKeyboard()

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
    // How long the system may take to tell the runner of an attached keyboard.
    static let keyboardTime: TimeInterval = 10

    func skipWithoutKeyboard() throws {
        let attached = XCTNSPredicateExpectation(predicate: NSPredicate { _, _ in GCKeyboard.coalesced != nil }, object: nil)
        try XCTSkipIf(XCTWaiter().wait(for: [attached], timeout: Self.keyboardTime) != .completed, "An iPad has a focus of UIKit only while a keyboard is attached, and this one has none.")
    }
#endif
}
#endif
