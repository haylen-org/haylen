import XCTest

#if os(iOS)
// GUI-023: a finger swipes a message away, and the action of a snackbar answers a tap.
class MessageTests: TestProjectCase {
    override var code: String {
        "GUI-023"
    }

    // The two toasts that the test opens with leave after eight seconds, so their lines never take the place of the lines of the messages that each test shows.
    override func setUp() async throws {
        try await super.setUp()
        let toasts = element(matching: "(?s).*(Wood stored in the camp|A storm comes at dusk).*")
        waitUntil("The toasts that the test opens with stay.") { !toasts.exists }
    }

    func testAFingerSwipesAMessageAway() throws {
        tap("One that stays")
        let message = waitFor(element(matching: "(?s).*This message stays until it is let go.*"))
        try saveScreenshot("messages-one-that-stays")
        message.swipeRight()
        waitFor(element("Message 3 left, swiped."))
        waitUntil("The message stays on the screen.") { !message.exists }
    }

    func testTheActionOfASnackbarLetsItGo() throws {
        tap("Delete the map")
        tap("Undo")
        waitFor(element("Message 3 left, action."))
        waitUntilGone("Undo")
    }
}
#endif
