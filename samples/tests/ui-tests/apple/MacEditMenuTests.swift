#if os(macOS)
import XCTest

// TXT-020: a right click on a field opens the edit menu of the system, whose commands the field carries out: Select All selects its text, Cut empties it and Paste puts back what the cut took, without asking the person, since the person picked it.
class MacEditMenuTests: TestProjectCase {
    // The text that the title field starts with.
    static let title = "The tide comes in twice a day"

    override var code: String {
        "TXT-020"
    }

    func testTheCommandsOfTheMenuCutAndPasteTheText() throws {
        let field = waitFor(element("Title"))
        waitUntil("The title field reads \"\(field.value as? String ?? "nothing")\" instead of its sentence.") {
            field.value as? String == Self.title
        }

        try pick("Select All", on: field)
        try pick("Cut", on: field)
        waitUntil("The field keeps \"\(field.value as? String ?? "nothing")\" after the cut of all its text.") {
            field.value as? String == ""
        }

        try pick("Paste", on: field)
        waitUntil("The field reads \"\(field.value as? String ?? "nothing")\" instead of the text that the cut took.") {
            field.value as? String == Self.title
        }
        try saveScreenshot("mac-edit-menu")
    }

    // Opens the edit menu with a right click on the field and picks the command.
    func pick(_ command: String, on field: XCUIElement) throws {
        field.rightClick()
        try pickMenuItem(command)
    }
}
#endif
