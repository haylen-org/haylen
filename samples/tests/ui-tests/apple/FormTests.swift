import XCTest

#if os(iOS)
// TXT-019: the fields of a form open the keyboard of what they hold, its return keys walk the form and send it, and the fields keep what the person typed once the form is sent.
class FormTests: TestProjectCase {
    override var code: String {
        "TXT-019"
    }

    func testTheReturnKeysWalkTheSignInFormAndSendIt() throws {
        let email = waitFor(element("Email"))
        email.tap()
        waitFor(app.keyboards.keys["@"])
        typeOnKeyboard("ilha@haylen.dev")
        pressReturnKey("next")
        typeOnKeyboard("mar")
        pressReturnKey("go")

        waitFor(element("The form \"Sign in\" was submitted, so the system may offer to keep what it holds."))
        waitUntil("The keyboard stays open after the form was sent.") {
            !app.keyboards.firstMatch.exists
        }
        XCTAssertEqual(email.value as? String, "ilha@haylen.dev", "The email field loses its text once the form was sent.")
        XCTAssertEqual(element("Password").value as? String, "\u{2022}\u{2022}\u{2022}", "The password field does not keep one bullet for each of its characters.")
        try saveScreenshot("form-sent")
    }

    // Taps the return key of the keyboard, which the keyboard names after the return key of the field.
    func pressReturnKey(_ label: String) {
        waitFor(app.keyboards.descendants(matching: .any).matching(NSPredicate(format: "label ==[c] %@", label)).firstMatch).tap()
    }
}
#endif
