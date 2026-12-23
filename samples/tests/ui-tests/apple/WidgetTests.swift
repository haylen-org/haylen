import XCTest

#if os(iOS) && targetEnvironment(simulator)
// FIL-009: the app writes a note into its app group, and the widget of the plugin "native-demo", an extension that runs without the app and without the engine, shows the same note on the Home Screen.
class WidgetTests: TestProjectCase {
    static let kept = "The app group keeps the note"
    static let appName = "Haylen Tests"
    // The time a person holds an icon until its menu opens.
    static let hold: TimeInterval = 1.5

    override var code: String {
        "FIL-009"
    }

    override func tearDownApp() throws {
        XCUIDevice.shared.orientation = .portrait
        try super.tearDownApp()
    }

    func testTheWidgetShowsTheNoteThatTheAppWrote() throws {
        tap("Write another note")
        let line = expectCheck(Self.kept, containing: "says \"Note 2 of ")
        let note = try XCTUnwrap(line.components(separatedBy: "says \"").last?.components(separatedBy: "\".").first, "The check names no note. It reads \"\(line)\".")

        goHome()
        XCUIDevice.shared.orientation = .portrait
        addWidget()
        let shown = NSPredicate(format: "label CONTAINS %@ OR value CONTAINS %@", note, note)
        waitFor(Self.system.descendants(matching: .any).matching(shown).firstMatch)
    }

    // Adds the first widget of the app to the Home Screen as a person does: the menu of the icon opens the editing of the Home Screen, whose menu "Edit" opens the gallery, and the search of the gallery finds the widgets of the app by its name.
    func addWidget() {
        waitFor(Self.system.icons[Self.appName].firstMatch).press(forDuration: Self.hold)
        waitFor(Self.system.buttons["Edit Home Screen"].firstMatch).tap()
        waitFor(Self.system.buttons["Edit"].firstMatch).tap()
        waitFor(Self.system.buttons["Add Widget"].firstMatch).tap()
        let search = waitFor(Self.system.searchFields.firstMatch)
        search.tap()
        search.typeText(Self.appName)
        waitFor(Self.system.collectionViews.cells.matching(NSPredicate(format: "label CONTAINS %@", Self.appName)).firstMatch).tap()
        waitFor(Self.system.buttons.matching(NSPredicate(format: "label ENDSWITH %@", "Add Widget")).firstMatch).tap()
        waitFor(Self.system.buttons["Done"].firstMatch).tap()
    }
}
#endif
