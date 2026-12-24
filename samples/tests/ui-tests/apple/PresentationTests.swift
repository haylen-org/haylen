import XCTest

#if os(iOS)
// GUI-036: a sheet that a finger dragged to its highest detent keeps its place while the device turns.
class PresentationTests: TestProjectCase {
    override var code: String {
        "GUI-036"
    }

    func testASheetKeepsItsPlaceWhileTheDeviceTurns() throws {
        tap("Page sheet")
        let title = waitFor(element("Ride details"))
        let middle = restingTop(of: title)
        drag(title, by: -middle * 0.75)
        let raised = restingTop(of: title)
        XCTAssertLessThan(raised, middle * 0.6, "The sheet does not rise to its highest detent.")
        try saveScreenshot("presentations-sheet-raised")

        turnDevice(.landscapeRight)
        XCTAssertEqual(restingTop(of: title), raised, accuracy: 2, "The sheet leaves its detent as the device turns.")
        turnDevice(.landscapeLeft)
        XCTAssertEqual(restingTop(of: title), raised, accuracy: 2, "The sheet leaves its detent as the device turns back.")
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
