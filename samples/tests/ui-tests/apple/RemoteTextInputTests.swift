import XCTest

#if os(tvOS)
// The search of the menu types through the keyboard of the Apple TV, which the remote opens on the field, and finds the test it names.
class RemoteTextInputTests: HaylenUITestCase {
    func testTheKeyboardOfTheSystemTypesIntoTheSearch() throws {
        let remote = XCUIRemote.shared
        waitFor(element(matching: "Search by code or title.*"))
        // The focus of a GUI belongs to the engine, which XCUITest does not read, so the test takes the path that the menu lays out. The menu opens with the focus on its first category, since no person opened a test before, and the search lies right above the list, one press of Up away, under the filter of dimensions.
        remote.press(.up)
        settle()
        try saveScreenshot("search-focused")
        remote.press(.select)
        // The keyboard of the system shows before it takes keys, which reach its text line once that line holds the keyboard focus, and the test goes on once the line shows what it typed.
        let line = app.textViews.matching(NSPredicate(format: "hasKeyboardFocus == true")).firstMatch
        waitUntil("The keyboard of the system does not open after Up from the first category and Select, so the search of the menu does not lie right above its list.") {
            line.exists
        }
        line.typeText("text fields")
        waitUntil("The text line of the keyboard of the system shows \"\(line.value ?? "")\" instead of \"text fields\".") {
            line.value as? String == "text fields"
        }
        try saveScreenshot("keyboard")
        remote.press(.menu)
        waitFor(element(matching: "GUI-005\\s+Text fields.*"))
        try saveScreenshot("search-results")
    }
}
#endif
