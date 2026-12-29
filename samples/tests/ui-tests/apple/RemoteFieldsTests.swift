import XCTest

#if os(tvOS)
// GUI-005: a person fills the fields of a page with the remote. The return key of the keyboard of the system closes it, and a return key labelled "next" opens the one of the next field, so every field that edits has its keyboard, and the page, its list and the menu hear the remote afterwards.
class RemoteFieldsTests: TestProjectCase {
    override var code: String {
        "GUI-005"
    }

    // The fields in the order of the page, each with the label of its return key, a text for it and whether that key opens the next field.
    static let fields: [(name: String, returnKey: String, text: String, opensNext: Bool)] = [
        ("text", "next", "ilha", true), ("number", "done", "12", false),
        ("decimal", "next", "3", true), ("phone", "go", "55", false),
        ("email", "send", "a", false), ("url", "go", "h", false), ("search", "search", "mapa", false),
    ]

    // How long the keyboard of the system may take to leave and the one of the next field to come.
    static let keyboardTime: TimeInterval = 5

    // The most rows of keys over the return key.
    static let keyboardRows = 8

    // The most entries of the list of used addresses that the test walks down.
    static let listedEntries = 16

    var line: XCUIElement {
        app.descendants(matching: .any).matching(NSPredicate(format: "hasKeyboardFocus == true")).firstMatch
    }

    func testEveryFieldEditsWithItsKeyboardAndTheRemoteReachesThePageAfterwards() throws {
        var opened = true
        for field in Self.fields {
            if !opened {
                focus(waitFor(element("Keyboard \"\(field.name)\"")), in: app)
                XCUIRemote.shared.press(.select)
            }
            if field.name == "email" {
                enterNewAddress()
            }
            waitForKeyboard(of: field.name)
            line.typeText(field.text)
            pressReturnKey(field.returnKey)
            opened = field.opensNext
        }
        waitUntil("The keyboard of the system stays after the last field.") { !line.exists }
        // The keyboard covers the page, so the fields show what reached them once the last one closed.
        for field in Self.fields {
            let edited = element("Keyboard \"\(field.name)\"")
            waitUntil("The field \"\(field.name)\" holds \"\(edited.exists ? edited.value ?? "" : "nothing")\" instead of \"\(field.text)\".") {
                edited.exists && (edited.value as? String)?.lowercased() == field.text
            }
        }
        waitFor(element("The field \"search\" reported \"submit\" with \"mapa\"."))
        try saveScreenshot("fields-filled")

        goBackToTheMenu()
    }

    // The Menu button closes the keyboard that a return key labelled "next" opened, and only the next press leaves the page.
    func testMenuClosesTheKeyboardOfTheNextFieldFirst() {
        waitForKeyboard(of: "text")
        pressReturnKey("next")
        waitForKeyboard(of: "number")
        XCUIRemote.shared.press(.menu)
        waitUntil("The keyboard of the system stays after Menu.") { !line.exists }
        rest()
        XCTAssertTrue(element(code).exists, "The Menu press that closes the keyboard leaves the page too.")

        goBackToTheMenu()
    }

#if targetEnvironment(simulator)
    // The Apple TV lists the addresses that a person used before in front of the keyboard of an email field, where one press picks an address and "Enter New" opens the keyboard. An Apple TV keeps the addresses of its owner there, so the test adds its own only to a simulator.
    func testAUsedAddressFillsTheField() {
        waitForKeyboard(of: "text")
        XCUIRemote.shared.press(.menu)
        waitUntil("The keyboard of the system stays after Menu.") { !line.exists }

        let address = "keeper@example.com"
        let field = element("Keyboard \"email\"")
        focus(waitFor(field), in: app)
        XCUIRemote.shared.press(.select)
        enterNewAddress()
        waitForKeyboard(of: "email")
        line.typeText(address)
        pressReturnKey("send")
        waitFor(element("The field \"email\" reported \"submit\" with \"\(address)\"."))

        for pick in ["Enter New", address] {
            waitForRestingFocus("Keyboard \"email\"")
            XCUIRemote.shared.press(.select)
            waitFor(listed(address))
            pressListed(pick)
            if pick == address {
                waitUntil("The list of the addresses stays after an address was picked.") { !listed("Enter New").exists }
            } else {
                waitForKeyboard(of: "email")
                XCUIRemote.shared.press(.menu)
                waitUntil("The keyboard of the system stays after Menu.") { !line.exists }
            }
        }
        waitUntil("The field holds \"\(field.value ?? "")\" instead of the address.") { field.value as? String == address }
        // UIKit gives a press to the keyboard until it has left the screen.
        rest()

        goBackToTheMenu()
    }
#endif

    // The entry of the list of the system whose text starts with the label, the cell that takes the focus.
    func listed(_ label: String) -> XCUIElement {
        app.cells.containing(NSPredicate(format: "label BEGINSWITH %@", label)).firstMatch
    }

    // Moves down the list of the system to the entry and picks it.
    func pressListed(_ label: String, file: StaticString = #filePath, line place: UInt = #line) {
        let entry = listed(label)
        for _ in 0..<Self.listedEntries where !entry.hasFocus {
            XCUIRemote.shared.press(.down)
            rest()
        }
        XCTAssertTrue(entry.hasFocus, "The focus does not reach \"\(label)\".", file: file, line: place)
        XCUIRemote.shared.press(.select)
    }

    // Opens the keyboard of an email field where the system lists the addresses that a person used before.
    func enterNewAddress() {
        if listed("Enter New").waitForExistence(timeout: Self.keyboardTime) {
            pressListed("Enter New")
        }
    }

    func waitForKeyboard(of name: String, file: StaticString = #filePath, line place: UInt = #line) {
        waitUntil("The field \"\(name)\" edits without the keyboard of the system.", timeout: Self.keyboardTime, file: file, line: place) {
            line.exists && (line.value as? String ?? "").isEmpty
        }
        rest()
        XCTAssertTrue(line.exists, "The keyboard of the field \"\(name)\" leaves by itself.", file: file, line: place)
    }

    // The return key lies under the rows of letters, whose focus the keyboard gives to itself as a whole, so the arrows go down until the key holds it.
    func pressReturnKey(_ label: String, file: StaticString = #filePath, line place: UInt = #line) {
        let key = waitFor(app.buttons.matching(NSPredicate(format: "label ==[c] %@", label)).firstMatch, file: file, line: place)
        for _ in 0..<Self.keyboardRows where !key.hasFocus {
            XCUIRemote.shared.press(.down)
            rest()
        }
        XCTAssertTrue(key.hasFocus, "The focus does not reach the return key \"\(label)\".", file: file, line: place)
        XCUIRemote.shared.press(.select)
    }

    // Goes from the page over its list to the menu, opens a category there and comes back, one press for each step.
    func goBackToTheMenu() {
        let remote = XCUIRemote.shared
        remote.press(.menu)
        waitForRestingFocus("GUI-005  Text fields")
        remote.press(.menu)
        waitForRestingFocus("Interface")
        remote.press(.select)
        waitForRestingList(of: "GUI")
        remote.press(.menu)
        waitForRestingFocus("Interface")
    }
}
#endif
