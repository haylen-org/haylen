import XCTest

#if os(iOS)
// TXT-019: the fields of a form open the keyboard of what they hold, its return keys walk the form and send it, the fields keep what the person typed once the form is sent, and a password that the Passwords app keeps fills the email and the password of the sign in form.
class FormTests: TestProjectCase {
    // The Passwords app of the system, which keeps the saved sign in of the test.
    static let passwords = XCUIApplication(bundleIdentifier: "com.apple.Passwords")

    // The saved sign in of the test, which it keeps in the Passwords app before the form fills and removes when it ends.
    static let website = "haylen.dev"
    static let username = "ilha@haylen.dev"
    static let password = "mar-de-ilha"

    // The most saved sign ins that runs which ended half way may have left.
    static let mostEntries = 10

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

#if targetEnvironment(simulator)
    // The system asks for the face of the person before it fills a password, which only a simulator takes from a test.
    func testASavedPasswordFillsTheSignInForm() throws {
        guard #available(iOS 18, *) else {
            throw XCTSkip("The Passwords app, where the test keeps its sign in, comes with iOS 18.")
        }

        removeSavedPassword()
        addTeardownBlock { [self] in
            setFaceEnrolled(false)
            removeSavedPassword()
        }
        savePassword()
        setFaceEnrolled(true)
        app.activate()

        // The app has no associated domain, so the keyboard offers every saved password behind its Passwords button, and the person picks the sign in of the test there.
        let email = waitFor(element("Email"))
        email.tap()
        waitFor(app.keyboards.firstMatch)
        waitFor(app.descendants(matching: .button).matching(NSPredicate(format: "label ==[c] %@", "Passwords")).firstMatch).tap()
        // The face stays in front of the phone until the system shows the saved passwords.
        let saved = app.descendants(matching: .any).matching(NSPredicate(format: "label CONTAINS %@", Self.username)).firstMatch
        waitUntil("The system does not show the saved sign in after it saw the face.") {
            if !saved.exists {
                showFace()
            }
            return saved.exists
        }
        saved.tap()

        let password = element("Password")
        let bullets = String(repeating: "\u{2022}", count: Self.password.count)
        waitUntil("The sign in form holds \"\(email.value as? String ?? "nothing")\" and \"\(password.value as? String ?? "nothing")\" instead of the saved sign in.") {
            email.value as? String == Self.username && password.value as? String == bullets
        }
        try saveScreenshot("form-autofilled")
    }
#endif

    // Keeps the sign in of the test in the Passwords app, as a person adds a password there by hand. The app suggests a password of its own, which the one of the test takes the place of.
    func savePassword() {
        let passwords = Self.passwords
        launchPasswords()
        waitFor(passwords.buttons["NewPasswordButton"]).tap()
        typeIntoPasswordsField("UserNameTextField", Self.username)
        typeIntoPasswordsField("PasswordTextField", Self.password)
        typeIntoPasswordsField("WebsiteTextField", Self.website)
        waitFor(passwords.buttons["SaveButton"]).tap()
        waitFor(passwords.descendants(matching: .any).matching(NSPredicate(format: "label CONTAINS %@", Self.username)).firstMatch)
    }

    // Removes every password of the website of the test from the Passwords app and from its deleted passwords, so the simulator keeps nothing of the test. It does nothing when the app keeps none.
    func removeSavedPassword() {
        launchPasswords()
        removeEntries(from: "AllTile")
        removeEntries(from: "DeletedTile")
        Self.passwords.terminate()
    }

    // Launches the Passwords app at its categories, and the first time it opens on a simulator closes the welcome that covers them and refuses the notifications that it then asks for. The app opens on the screen it was left on, whose back buttons lead to the categories.
    func launchPasswords() {
        let passwords = Self.passwords
        passwords.launch()
        let welcome = passwords.buttons["Continue"].firstMatch
        let all = passwords.buttons["AllTile"]
        let back = passwords.navigationBars.buttons["BackButton"]
        waitUntil("The Passwords app shows neither its categories nor its welcome.") {
            if Self.system.alerts.firstMatch.exists {
                answerAlert(.deny)
            } else if welcome.exists && welcome.isHittable {
                welcome.tap()
            } else if back.exists && back.isHittable {
                back.tap()
            }
            return !welcome.exists && all.exists && all.isHittable
        }
    }

    // Deletes every entry of the test in a category of the Passwords app, "AllTile" or "DeletedTile", by a swipe over the entry, and goes back to the categories.
    func removeEntries(from category: String) {
        let passwords = Self.passwords
        waitFor(passwords.buttons[category]).tap()
        for _ in 0..<Self.mostEntries {
            guard let entry = savedEntry() else {
                break
            }

            entry.swipeLeft()
            waitFor(passwords.buttons["Delete"].firstMatch).tap()
            confirmDeletion()
        }
        XCTAssertNil(savedEntry(), "The category \"\(category)\" of the Passwords app still holds the sign in of the test after \(Self.mostEntries) of them were deleted.")
        waitFor(passwords.navigationBars.buttons["BackButton"]).tap()
    }

    // The entry of the list that shows whose label names the website of the test, or nil once the list shows none.
    func savedEntry() -> XCUIElement? {
        let entry = Self.passwords.cells.buttons.matching(NSPredicate(format: "label CONTAINS %@", Self.website)).firstMatch
        return entry.waitForExistence(timeout: 2) ? entry : nil
    }

    // Answers the question of the Passwords app that confirms a deletion and waits until the question leaves.
    func confirmDeletion() {
        let confirmation = Self.passwords.buttons["ConfirmationDialogDeleteButton"].firstMatch
        waitFor(confirmation).tap()
        XCTAssertTrue(confirmation.waitForNonExistence(timeout: HaylenUiTestCase.timeout), "The Passwords app keeps asking to delete the password of the test.")
    }

    // Types the text into the field of the new password of the Passwords app with the identifier, in place of what the field holds.
    func typeIntoPasswordsField(_ identifier: String, _ text: String) {
        let field = waitFor(Self.passwords.textFields[identifier])
        field.tap()
        let held = field.value as? String ?? ""
        let suggested = held == field.placeholderValue ? "" : held
        field.typeText(String(repeating: XCUIKeyboardKey.delete.rawValue, count: suggested.count) + text)
    }

    // Taps the return key of the keyboard, which the keyboard names after the return key of the field.
    func pressReturnKey(_ label: String) {
        waitFor(app.keyboards.descendants(matching: .any).matching(NSPredicate(format: "label ==[c] %@", label)).firstMatch).tap()
    }
}
#endif
