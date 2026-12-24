import XCTest

#if os(iOS)
// GUI-023: a finger swipes a message away, and the action of a snackbar answers a tap.
class MessageTests: TestProjectCase {
    override var code: String {
        "GUI-023"
    }

    // The two toasts that the test opens with leave together after eight seconds, so their lines never take the place of the lines of the messages that each test shows. The code card of the test names the first one too, so the test waits for the second.
    override func setUp() async throws {
        try await super.setUp()
        let toast = element(matching: "(?s).*A storm comes at dusk.*")
        waitUntil("The toasts that the test opens with stay.") { !toast.exists }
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
