import XCTest

#if os(iOS)
// GUI-036: a sheet follows the finger that drags it, rests at its detents, keeps its place while the device turns and leaves with a drag down, and a presentation hands its result to the test.
class PresentationTests: TestProjectCase {
    override var code: String {
        "GUI-036"
    }

    func testASheetRestsAtItsDetentsAndLeavesWithTheFinger() throws {
        tap("Page sheet")
        let title = waitFor(element("Ride details"))
        let middle = restingTop(of: title)

        drag(title, by: -middle * 0.75)
        let raised = restingTop(of: title)
        XCTAssertLessThan(raised, middle * 0.6, "The sheet does not rise to its highest detent.")
        try saveScreenshot("presentations-sheet-raised")

        drag(title, by: middle - raised)
        XCTAssertEqual(restingTop(of: title), middle, accuracy: 2, "The sheet does not come back to its lowest detent.")
        drag(title, by: app.frame.height - middle)
        waitUntilGone("Ride details")
    }

    func testASheetBesideTheAppTellsItsDetent() throws {
        tap("Sheet beside the app")
        let title = waitFor(element("Map layers"))
        drag(title, by: -restingTop(of: title) * 0.75)
        waitFor(element("The sheet rests at detent 2."))
        drag(title, by: app.frame.height * 0.4)
        waitFor(element("The sheet rests at detent 1."))
    }

    func testASheetKeepsItsPlaceWhileTheDeviceTurns() throws {
        tap("Page sheet")
        let title = waitFor(element("Ride details"))
        let middle = restingTop(of: title)
        drag(title, by: -middle * 0.75)
        let raised = restingTop(of: title)

        turnDevice(.landscapeRight)
        XCTAssertEqual(restingTop(of: title), raised, accuracy: 2, "The sheet leaves its detent as the device turns.")
        turnDevice(.landscapeLeft)
        XCTAssertEqual(restingTop(of: title), raised, accuracy: 2, "The sheet leaves its detent as the device turns back.")
    }

    func testAPickerHandsItsColorBack() throws {
        tap("Pick a color")
        tap("Teal")
        waitFor(element("The picker returned \"teal\"."))
        tap("Pick a color")
        waitFor(element("Teal"))
        tapBeside()
        waitFor(element("The picker closed without a color."))
    }

    // The top of an element once it stays for a moment, such as the title of a sheet that glides to its detent.
    func restingTop(of target: XCUIElement) -> CGFloat {
        var top = CGFloat.nan
        waitUntil("The \(target.description) never comes to rest.") {
            let before = top
            top = target.frame.minY
            RunLoop.current.run(until: Date().addingTimeInterval(0.3))
            return top == before
        }
        return top
    }
}
#endif
