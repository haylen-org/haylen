import XCTest

#if os(iOS)
// TXT-020: a finger held on a word of a field selects it and opens the edit menu of the system, whose commands the field carries out, and its paste puts in what the clipboard holds without asking the person, since the person picked it.
class EditMenuTests: TestProjectCase {
    // The text that the title field starts with.
    static let title = "The tide comes in twice a day"
    // What the field keeps once the cut took its first word.
    static let rest = "tide comes in twice a day"

    override var code: String {
        "TXT-020"
    }

    func testSelectAllLetsTheKeyboardReplaceTheText() throws {
        let field = titleField()
        try pick("Select All", on: field)
        // The field names no `autocapitalize`, so its keyboard capitalizes the first letter of the sentence that replaces the text.
        typeOnKeyboard("ilha")
        waitUntil("The field reads \"\(field.value as? String ?? "nothing")\" instead of \"Ilha\".") {
            field.value as? String == "Ilha"
        }
        try saveScreenshot("edit-menu-select-all")
    }

    func testCutTakesTheWordOutOfTheField() throws {
        let field = titleField()
        try pick("Cut", on: field)
        waitUntil("The field keeps \"\(field.value as? String ?? "nothing")\" after the cut.") {
            (field.value as? String)?.trimmingCharacters(in: .whitespaces) == Self.rest
        }
        try saveScreenshot("edit-menu-cut")
    }

    func testPastePutsInTheClipboardWithoutAPrompt() throws {
        UIPasteboard.general.string = "Lighthouse"
        let field = titleField()
        try pick("Paste", on: field)
        let prompt = Self.system.alerts.firstMatch
        waitUntil("The field reads \"\(field.value as? String ?? "nothing")\" without the text of the clipboard, while the system asks \"\(prompt.exists ? prompt.label : "nothing")\".") {
            (field.value as? String ?? "").contains("Lighthouse")
        }
        try saveScreenshot("edit-menu-paste")
    }

    // The title field, which the test fills with its sentence.
    func titleField() -> XCUIElement {
        let field = waitFor(element("Title"))
        waitUntil("The title field reads \"\(field.value as? String ?? "nothing")\" instead of its sentence.") {
            field.value as? String == Self.title
        }
        return field
    }

    // Holds a finger on the first word of the field, which selects it and opens the edit menu, and picks the command of the menu.
    func pick(_ command: String, on field: XCUIElement) throws {
        field.coordinate(withNormalizedOffset: CGVector(dx: 0, dy: 0.5)).withOffset(CGVector(dx: 12, dy: 0)).press(forDuration: 1)
        try pickMenuItem(command)
    }
}
#endif
