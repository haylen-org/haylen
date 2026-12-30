import XCTest

#if os(tvOS)
// GUI-016: one press of the remote acts once while the element of the focused control holds the focus of UIKit. An arrow moves the focus of the GUI and of UIKit by one control, select presses one control and Menu goes back by one place, up to the Home Screen at the root of the app, where the presses reach the app through UIKit instead of GameController.
class RemotePressTests: TestProjectCase {
    // How long a person holds a press that is not quick, and how many times the test goes through the screens, since a press that a side missed only shows with the next one.
    static let holdTime: TimeInterval = 0.5
    static let rounds = 4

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

    // A press that the person holds is still down when its screen gives way to the next one, where back belongs to the system at the menu, the root of the app, and to the app everywhere else.
    func testPressesHeldAcrossAChangeOfTheScreenActOnce() {
        let remote = XCUIRemote.shared
        goBackToTheMenu()
        for _ in 0..<Self.rounds {
            remote.press(.select, forDuration: Self.holdTime)
            waitForRestingList(of: "GUI")
            remote.press(.select, forDuration: Self.holdTime)
            waitFor(element("GUI-001"))
            rest()
            remote.press(.menu, forDuration: Self.holdTime)
            waitForRestingList(of: "GUI")
            remote.press(.menu, forDuration: Self.holdTime)
            waitForRestingFocus("Interface")
        }
    }

    // The keyboard of the system takes the presses while the search of the menu edits, and a press that opens or closes it is still down when the side that hears it changes.
    func testPressesAroundTheKeyboardOfTheSystemActOnce() {
        let remote = XCUIRemote.shared
        goBackToTheMenu()
        for _ in 0..<Self.rounds {
            focus(waitFor(element(matching: "Search by code or title.*")), in: app)
            remote.press(.select, forDuration: Self.holdTime)
            let line = app.textViews.matching(NSPredicate(format: "hasKeyboardFocus == true")).firstMatch
            waitUntil("The keyboard of the system does not open after a held Select on the search of the menu.") { line.exists }
            // A field that the remote opens selects its text, so the word of the round before gives way to the one typed now.
            line.typeText("containers")
            remote.press(.menu, forDuration: Self.holdTime)
            waitUntil("The keyboard of the system stays after a held Menu.") { !line.exists }

            focus(waitFor(element("GUI-001  Containers")), in: app)
            remote.press(.select)
            waitFor(element("GUI-001"))
            rest()
            remote.press(.menu)
            waitForRestingList(of: "GUI")
        }
    }

    func goBackToTheMenu() {
        waitForFocus("N5")
        XCUIRemote.shared.press(.menu, forDuration: Self.holdTime)
        waitForRestingFocus("GUI-016  Focus navigation")
        XCUIRemote.shared.press(.menu, forDuration: Self.holdTime)
        waitForRestingFocus("Interface")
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
        waitForRestingList(of: "GUI")
        remote.press(.menu)
        waitForFocus("Interface")
        remote.press(.menu)
        waitUntil("The Menu press at the root of the app does not go to the Home Screen.") { app.state != .runningForeground }
    }
}
#endif
