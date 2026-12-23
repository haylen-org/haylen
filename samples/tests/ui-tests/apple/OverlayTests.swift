import XCTest

#if os(iOS)
// GUI-010: a tap beside a menu and a popover closes it and presses nothing under it, and an alert answers with the button that the finger taps.
class OverlayTests: TestProjectCase {
    override var code: String {
        "GUI-010"
    }

    func testATapBesideClosesAMenuAndAPopover() throws {
        // The menu of the save slot opens by itself as the test starts.
        waitFor(element("Duplicate"))
        tapBeside()
        waitUntilGone("Duplicate")

        tap("Wind")
        waitFor(element("A popover holds any screen, such as these controls."))
        try saveScreenshot("overlays-popover")
        tapBeside()
        waitUntilGone("A popover holds any screen, such as these controls.")
    }

    func testAnAlertAnswersWithTheButtonThatWasTapped() throws {
        waitFor(element("Duplicate"))
        tapBeside()
        waitUntilGone("Duplicate")
        tap("Open an alert that must be answered")
        waitFor(element("Before you sail"))
        tapBeside()
        tap("Decline")
        waitFor(element("The alert answered \"decline\"."))
    }
}
#endif
