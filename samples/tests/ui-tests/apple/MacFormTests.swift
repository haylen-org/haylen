#if os(macOS)
import XCTest

// TXT-019: the fields of a form take the keys of the Mac, Tab moves to the next field of the form, Return in its last field sends it, and the fields keep what the person typed once the form is sent.
class MacFormTests: TestProjectCase {
    override var code: String {
        "TXT-019"
    }

    func testTabWalksTheSignInFormAndReturnSendsIt() throws {
        tap("Email")
        app.typeText("ilha@haylen.dev")
        app.typeKey(XCUIKeyboardKey.tab, modifierFlags: [])
        app.typeText("mar")
        app.typeKey(XCUIKeyboardKey.return, modifierFlags: [])

        waitFor(element("The form \"Sign in\" was submitted, so the system may offer to keep what it holds."))
        XCTAssertEqual(element("Email").value as? String, "ilha@haylen.dev", "The email field loses its text once the form was sent.")
        XCTAssertEqual(element("Password").value as? String, "\u{2022}\u{2022}\u{2022}", "The password field does not keep one bullet for each of its characters.")
        try saveScreenshot("mac-form-sent")
    }
}
#endif
