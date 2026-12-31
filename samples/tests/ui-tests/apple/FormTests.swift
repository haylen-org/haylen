import XCTest

#if os(iOS)
import notify

// TXT-019: the fields of a form open the keyboard of what they hold, its return keys walk the form and send it, the fields keep what the person typed once the form is sent, and a password that the Passwords app keeps fills the email and the password of the sign in form.
class FormTests: TestProjectCase {
    // The Passwords app of the system, which keeps the saved sign in of the test.
    static let passwords = XCUIApplication(bundleIdentifier: "com.apple.Passwords")
    // The identifier of the button of the Passwords app that adds a password.
    static let newPassword = "NewPasswordButton"

    // The saved sign in of the test, which it keeps in the Passwords app before the form fills and removes when it ends.
    static let website = "haylen.dev"
    static let username = "ilha@haylen.dev"
    static let password = "mar-de-ilha"

    // The most saved sign ins that runs which ended half way may have left, and the most screens of the Passwords app between a category and its first screen.
    static let mostEntries = 10
    static let mostScreens = 5

    // The notifications of a simulator that say whether a face is enrolled and that show it the enrolled face, as the menu "Face ID" of the Simulator app does.
    static let enrollment = "com.apple.BiometricKit.enrollmentChanged"
    static let matchingFace = "com.apple.BiometricKit_Sim.pearl.match"

    // Whether the test can answer the Face ID that guards the saved passwords, which only a simulator lets it do.
    static var answersFaceId: Bool {
#if targetEnvironment(simulator)
        true
#else
        false
#endif
    }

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

    func testASavedPasswordFillsTheSignInForm() throws {
        guard #available(iOS 18, *) else {
            throw XCTSkip("The Passwords app, where the test keeps its sign in, comes with iOS 18.")
        }
        try XCTSkipUnless(Self.answersFaceId, "A device shows its saved passwords only to the face, the finger or the passcode of the person.")

        removeSavedPassword()
        addTeardownBlock { [self] in
            removeSavedPassword()
        }
        savePassword()

        // The list of the saved passwords closes by itself on a simulator without an enrolled face. The Passwords app asks for the face too, so the face is enrolled only while the form fills.
        let enrolled = setFaceEnrolled(true)
        addTeardownBlock { [self] in
            setFaceEnrolled(enrolled)
        }
        app.activate()

        // The app has no associated domain, so the keyboard offers every saved password behind its Passwords button. The person shows their face, picks the sign in of the test there and allows the app to use the password of a site.
        let email = waitFor(element("Email"))
        email.tap()
        waitFor(app.keyboards.firstMatch)
        waitFor(app.descendants(matching: .button).matching(NSPredicate(format: "label ==[c] %@", "Passwords")).firstMatch).tap()
        let saved = app.descendants(matching: .any).matching(NSPredicate(format: "label CONTAINS %@", Self.username)).firstMatch
        waitUntil("The list of the saved passwords does not show the sign in of the test.") {
            notify_post(Self.matchingFace)
            return saved.exists && saved.isHittable
        }
        saved.tap()
        waitFor(app.buttons["Use Password Once"].firstMatch).tap()

        let password = element("Password")
        let bullets = String(repeating: "\u{2022}", count: Self.password.count)
        waitUntil("The sign in form holds \"\(email.value as? String ?? "nothing")\" and \"\(password.value as? String ?? "nothing")\" instead of the saved sign in.") {
            email.value as? String == Self.username && password.value as? String == bullets
        }
        try saveScreenshot("form-autofilled")
    }

    // Enrolls a face on the simulator or takes it away, and returns whether one was enrolled before.
    @discardableResult
    func setFaceEnrolled(_ enrolled: Bool) -> Bool {
        var token: Int32 = 0
        var before: UInt64 = 0
        notify_register_check(Self.enrollment, &token)
        notify_get_state(token, &before)
        notify_set_state(token, enrolled ? 1 : 0)
        notify_post(Self.enrollment)
        notify_cancel(token)
        return before != 0
    }

    // Keeps the sign in of the test in the Passwords app, as a person adds a password there by hand.
    func savePassword() {
        let passwords = Self.passwords
        launchPasswords()
        waitFor(passwords.buttons[Self.newPassword]).tap()
        typeIntoPasswordsField("WebsiteTextField", Self.website)
        typeIntoPasswordsField("UserNameTextField", Self.username)
        typeIntoPasswordsField("PasswordTextField", Self.password)
        waitFor(passwords.buttons["SaveButton"]).tap()
        waitFor(passwords.descendants(matching: .any).matching(NSPredicate(format: "label CONTAINS %@", Self.username)).firstMatch)
    }

    // Removes every password of the website of the test from the Passwords app and from its deleted passwords, so the simulator keeps nothing of the test. It does nothing when the app keeps none.
    func removeSavedPassword() {
        let passwords = Self.passwords
        launchPasswords()
        removeEntries(from: "All", buttons: ["Edit", "Delete Password"])
        removeEntries(from: "Deleted", buttons: ["Delete"])
        passwords.terminate()
    }

    // Launches the Passwords app, and the first time it opens on a simulator closes the welcome that covers its categories and refuses the notifications that it then asks for.
    func launchPasswords() {
        let passwords = Self.passwords
        passwords.launch()
        let welcome = passwords.buttons["Continue"].firstMatch
        let add = passwords.buttons[Self.newPassword].firstMatch
        waitUntil("The Passwords app shows neither its categories nor its welcome.") {
            if Self.system.alerts.firstMatch.exists {
                answerAlert(.deny)
            } else if welcome.exists && welcome.isHittable {
                welcome.tap()
            }
            return !welcome.exists && add.exists && add.isHittable
        }
    }

    // Deletes every entry of the test in a category of the Passwords app with the buttons that lead to the deletion of one.
    func removeEntries(from category: String, buttons: [String]) {
        openPasswordsCategory(category)
        for _ in 0..<Self.mostEntries {
            guard let entry = savedEntry() else {
                return
            }

            entry.tap()
            for button in buttons {
                waitFor(Self.passwords.buttons[button]).tap()
            }
            confirmDeletion()
        }
        XCTAssertNil(savedEntry(), "The category \"\(category)\" of the Passwords app still holds the sign in of the test after \(Self.mostEntries) of them were deleted.")
    }

    // Opens a category of the Passwords app, such as "All" or "Deleted", from its first screen, which the back buttons of its navigation lead to.
    func openPasswordsCategory(_ name: String) {
        let passwords = Self.passwords
        let back = passwords.navigationBars.buttons["BackButton"]
        for _ in 0..<Self.mostScreens where back.exists && back.isHittable {
            // The bar of a screen that leaves still holds its back button while the screen slides away, so the next tap waits for that bar to go.
            let bar = passwords.navigationBars[passwords.navigationBars.firstMatch.identifier]
            back.tap()
            XCTAssertTrue(bar.waitForNonExistence(timeout: HaylenUiTestCase.timeout), "The Passwords app stays on its screen after a tap on its back button.")
        }
        waitFor(passwords.descendants(matching: .any).matching(NSPredicate(format: "label BEGINSWITH %@", name)).firstMatch).tap()
    }

    // The entry of the list that shows whose label names the website of the test, or nil once the list shows none.
    func savedEntry() -> XCUIElement? {
        let entry = Self.passwords.cells.matching(NSPredicate(format: "label CONTAINS %@", Self.website)).firstMatch
        return entry.waitForExistence(timeout: 2) ? entry : nil
    }

    // Answers the question of the Passwords app that confirms a deletion and waits until the question leaves.
    func confirmDeletion() {
        let confirmation = Self.passwords.sheets.buttons.matching(NSPredicate(format: "label BEGINSWITH %@", "Delete")).firstMatch
        waitFor(confirmation).tap()
        XCTAssertTrue(confirmation.waitForNonExistence(timeout: HaylenUiTestCase.timeout), "The Passwords app keeps asking to delete the password of the test.")
    }

    // Types the text into the field of the new password of the Passwords app with the identifier, in place of what the app suggests there, such as a strong password.
    func typeIntoPasswordsField(_ identifier: String, _ text: String) {
        let field = Self.passwords.textFields[identifier]
        waitFor(field).tap()
        let suggested = field.value as? String ?? ""
        if suggested != field.placeholderValue {
            field.typeText(String(repeating: XCUIKeyboardKey.delete.rawValue, count: suggested.count))
        }
        field.typeText(text)
    }

    // Taps the return key of the keyboard, which the keyboard names after the return key of the field.
    func pressReturnKey(_ label: String) {
        waitFor(app.keyboards.descendants(matching: .any).matching(NSPredicate(format: "label ==[c] %@", label)).firstMatch).tap()
    }
}
#endif
