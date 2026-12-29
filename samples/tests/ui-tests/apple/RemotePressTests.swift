import XCTest

#if os(tvOS)
// GUI-016: one press of the remote acts once while the element of the focused control holds the focus of UIKit. An arrow moves the focus of the GUI and of UIKit by one control, select presses one control and Menu goes back by one place, up to the Home Screen at the root of the app, where the presses reach the app through UIKit instead of GameController.
class RemotePressTests: TestProjectCase {
    override var code: String {
        "GUI-016"
    }

    func testNothingMovesTheFocusByItself() {
        waitForRestingFocus("N5")
        waitForRestingLabel("The focus is on N5 after 0 moves, .*")
    }

    func testEachArrowMovesTheFocusByOneControl() {
        waitForFocus("N5")
        let steps: [(XCUIRemote.Button, String, String)] = [(.right, "N6", "1 move"), (.up, "N2", "2 moves"), (.left, "N1", "3 moves"), (.down, "N5", "4 moves")]
        for (arrow, control, moves) in steps {
            XCUIRemote.shared.press(arrow)
            waitForFocus(control)
            waitForRestingLabel("The focus is on \(control) after \(moves), .*")
        }
    }

    func testSelectPressesTheFocusedControlOnce() {
        waitForFocus("N5")
        for press in 1...2 {
            XCUIRemote.shared.press(.select)
            waitForRestingLabel("The focus is on N5 after 0 moves, .* Press \(press) was on N5\\.")
        }
    }

    // The app moves the focus of its GUI into the scope and back, and the focus of UIKit goes with it.
    func testTheFocusOfUIKitFollowsTheAppIntoAScopeAndBack() {
        waitForFocus("N5")
        focus(waitFor(element("Enter the scope")), in: app)
        XCUIRemote.shared.press(.select)
        waitForRestingFocus("Inside 1")
        XCUIRemote.shared.press(.menu)
        waitForRestingFocus("Enter the scope")
        waitFor(element(matching: "The focus is on .* Cancel left the scope\\."))
    }

    // The list of the category and the menu each take one press of Menu, and the arrows and select act once in both, though the presses reach the menu, the root of the app, through UIKit.
    func testMenuGoesBackByOnePlaceUpToTheHomeScreen() {
        let remote = XCUIRemote.shared
        waitForFocus("N5")
        remote.press(.menu)
        waitForRestingFocus("GUI-016  Focus navigation")
        remote.press(.menu)
        waitForRestingFocus("Interface")

        remote.press(.right)
        waitForRestingFocus("Accessibility")
        remote.press(.left)
        waitForRestingFocus("Interface")
        remote.press(.select)
        waitForRestingFocus("GUI-001  Containers")
        remote.press(.menu)
        waitForFocus("Interface")
        remote.press(.menu)
        waitUntil("The Menu press at the root of the app does not go to the Home Screen.") { app.state != .runningForeground }
    }
}
#endif
