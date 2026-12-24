#if os(iOS) || os(macOS)
import XCTest

// TXT-020: the system wraps the text of its hidden view at other places than the rows on screen, and the arrow keys still move the caret and the selection by the rows that a person sees, on an iPhone or an iPad with a keyboard and on a Mac as a macOS and as a Mac Catalyst app. Each row of the area "Rows" holds one word, so the letters typed after the keys tell where the caret went.
class TextRowTests: TestProjectCase {
    static let words = "lighthouse lighthouse lighthouse lighthouse lighthouse"

    override var code: String {
        "TXT-020"
    }

    func testTheArrowsMoveTheCaretByTheRowsOnScreen() throws {
        startInTheFirstWord()
        press(.downArrow)
        type("abc")
        expectText("lighthouse lighthabcouse lighthouse lighthouse lighthouse")
        press(.rightArrow, holding: .command)
        press(.leftArrow)
        type("s")
        expectText("lighthouse lighthabcouses lighthouse lighthouse lighthouse")
        try saveScreenshot("text-rows")
    }

    func testShiftMovesTheEndOfTheSelectionThatTheLastKeyMoved() throws {
        startInTheFirstWord()
        press(.downArrow, times: 2, holding: .shift)
        press(.leftArrow, holding: .shift)
        type("x")
        expectText("lightxthouse lighthouse lighthouse")
    }

    func testShiftMovesTheStartOfASelectionMadeBackward() throws {
        startInTheFirstWord()
        press(.downArrow, times: 2)
        press(.upArrow, times: 2, holding: .shift)
        press(.rightArrow, holding: .shift)
        type("x")
        expectText("lighthxhouse lighthouse lighthouse")
    }

    // Edits the area and moves the caret behind the first five letters of its first word, from wherever the tap placed it.
    func startInTheFirstWord() {
        expectText(Self.words)
        tap("Rows")
        press(.upArrow, times: 5)
        press(.leftArrow, holding: .command)
        press(.rightArrow, times: 5)
    }

    func press(_ key: XCUIKeyboardKey, times: Int = 1, holding modifiers: XCUIElement.KeyModifierFlags = []) {
        for _ in 0..<times {
            app.typeKey(key, modifierFlags: modifiers)
        }
    }

    // Types the letters with their keys right after the keys before them, as a person who types fast.
    func type(_ text: String) {
        for letter in text {
            app.typeKey(String(letter), modifierFlags: [])
        }
    }

    func expectText(_ text: String, file: StaticString = #filePath, line: UInt = #line) {
        let rows = waitFor(element("Rows"), file: file, line: line)
        waitUntil("The area reads \"\(rows.value as? String ?? "nothing")\" instead of \"\(text)\".", timeout: 10, file: file, line: line) {
            rows.value as? String == text
        }
    }
}
#endif
