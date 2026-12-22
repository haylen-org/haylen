#if os(iOS) || os(macOS)
import XCTest

// PLT-015: a press on the view of the embedded app reaches the app and gives it the focus, a key then reaches the app, and the button of the project takes the focus back, on an iPhone or an iPad and on a Mac as a macOS and as a Mac Catalyst app.
class EmbeddedAppTests: TestProjectCase {
    // The view reads to screen readers as a play area named by the title of the app.
    static let view = "Inside App"

    override var code: String {
        "PLT-015"
    }

    func testTheViewHandsTheAppItsPressesAndKeysWhileItHasTheFocus() throws {
        _ = expectCheck("The app starts inside the view")
        tap(Self.view)
        _ = expectCheck("A press on the view reaches the app")
        _ = expectCheck("The app takes the focus")

        app.typeKey("a", modifierFlags: [])
        _ = expectCheck("Keys reach the app", containing: "\"a\"")
        try saveScreenshot("embedded-app-focused")

        tap("Give the focus back")
        _ = expectCheck("The focus comes back to the project")
        try saveScreenshot("embedded-app-left")
    }
}
#endif
