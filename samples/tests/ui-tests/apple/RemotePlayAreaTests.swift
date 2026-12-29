import XCTest

#if os(tvOS)
// INP-006: the play area of a game takes the arrows of the remote for itself while it holds the focus, each press once, and keeps the focus. The remote of a simulator reaches the app as keys alone, so its select is no button of the game there. Play and pause moves the focus to the controls, whose arrows no longer reach the game, and Menu goes back once.
class RemotePlayAreaTests: TestProjectCase {
    override var code: String {
        "INP-006"
    }

    func testThePlayAreaTakesEveryPressOnce() {
        let remote = XCUIRemote.shared
        waitForRestingLabel(".* Presses: move 0, jump 0, dash 0\\.")
        waitForPlayArea()
        for (index, arrow) in [XCUIRemote.Button.right, .left, .up, .down].enumerated() {
            remote.press(arrow)
            waitForRestingLabel(".* Presses: move \(index + 1), jump 0, dash 0\\.")
            waitForPlayArea()
        }

        remote.press(.playPause)
        waitForRestingFocus("Back")
        remote.press(.down)
        waitUntil("The down arrow does not move the focus of the controls.") { !element("Back").hasFocus }
        waitForRestingLabel(".* Presses: move 4, jump 0, dash \\d\\.")

        remote.press(.menu)
        waitForRestingFocus("INP-006  Action map")
    }

    // The play area is the one element of the test without a label that holds the focus.
    func waitForPlayArea(file: StaticString = #filePath, line: UInt = #line) {
        let focused = app.descendants(matching: .any).matching(NSPredicate(format: "hasFocus == true")).firstMatch
        waitUntil("The element \"\(focused.exists ? focused.label : "nothing")\" holds the focus of UIKit instead of the play area.", file: file, line: line) { focused.exists && focused.label.isEmpty }
    }
}
#endif
