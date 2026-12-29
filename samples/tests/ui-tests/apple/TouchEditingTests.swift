import XCTest

#if os(iOS)
// TXT-020: a tap on the text area starts its editing, a drag on the text area keeps it editing, and the handle at the end of a selection drags that end along the line, so the edit menu that comes back acts on the longer selection.
class TouchEditingTests: TestProjectCase {
    // The text that the title field starts with, and the words that the paragraph starts with.
    static let title = "The tide comes in twice a day"
    static let paragraph = "The harbor opens at dawn"

    override var code: String {
        "TXT-020"
    }

    func testATapOnTheTextAreaEditsIt() throws {
        let notes = notesArea()
        notes.tap()
        waitFor(app.keyboards.firstMatch)
        typeOnKeyboard("sal")
        waitUntil("The text area reads \"\(notes.value as? String ?? "nothing")\" without the typed word.") {
            (notes.value as? String ?? "").contains("sal")
        }
        try saveScreenshot("touch-editing-text-area")
    }

    func testADragOnTheTextAreaKeepsItEditing() throws {
        let notes = notesArea()
        notes.tap()
        waitFor(app.keyboards.firstMatch)
        let from = notes.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.8))
        let to = notes.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.2))
        from.press(forDuration: 0.05, thenDragTo: to)
        typeOnKeyboard("mar")
        waitUntil("The text area reads \"\(notes.value as? String ?? "nothing")\" without the word typed after the drag.") {
            (notes.value as? String ?? "").contains("mar")
        }
        try saveScreenshot("touch-editing-dragged")
    }

    func testTheEndHandleDragsTheSelectionAlongTheLine() throws {
        let field = waitFor(element("Title"))
        waitUntil("The title field reads \"\(field.value as? String ?? "nothing")\" instead of its sentence.") {
            field.value as? String == Self.title
        }

        // The finger holds the first word, and the handle of its end hangs below the end of that word. The text grows with the field on a larger screen, so the handle lies at a share of the height of the field.
        let height = field.frame.height
        field.coordinate(withNormalizedOffset: CGVector(dx: 0, dy: 0.5)).withOffset(CGVector(dx: height * 0.5, dy: 0)).press(forDuration: 1)
        let handle = field.coordinate(withNormalizedOffset: CGVector(dx: 0, dy: 1)).withOffset(CGVector(dx: height * 0.84, dy: -height * 0.17))
        let lineEnd = field.coordinate(withNormalizedOffset: CGVector(dx: 1, dy: 1)).withOffset(CGVector(dx: -16, dy: -4))
        handle.press(forDuration: 0.3, thenDragTo: lineEnd)
        try pickMenuItem("Cut")
        waitUntil("The field keeps \"\(field.value as? String ?? "nothing")\", so the cut took no more than the held word.") {
            let value = field.value as? String ?? Self.title
            return value.count < Self.title.count - 4
        }
        try saveScreenshot("touch-editing-handle")
    }

    // The text area of the paragraph, which the test fills with its text.
    func notesArea() -> XCUIElement {
        let notes = waitFor(element("Notes"))
        waitUntil("The text area reads \"\(notes.value as? String ?? "nothing")\" instead of its paragraph.") {
            (notes.value as? String ?? "").hasPrefix(Self.paragraph)
        }
        return notes
    }
}
#endif
