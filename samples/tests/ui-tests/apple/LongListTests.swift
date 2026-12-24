import XCTest

#if os(iOS)
// The list of the test "Long lists" holds a hundred thousand entries, and quick flicks recycle its cells while the accessibility tree is read.
class LongListTests: TestProjectCase {
    // How many flicks the list takes while the tree is read.
    static let flicks = 20

    override var code: String {
        "GUI-022"
    }

    // The tests read the app through its accessibility tree as VoiceOver does, so the tree follows every flick. The status of the test counts the cells that the list recycles, which stay as many as fill its area.
    func testTheCellsStayWhileAScreenReaderFollowsTheList() throws {
        let entry = waitFor(element(matching: AccessibilityScrollTests.firstEntry)).frame
        flickUp(from: entry)
        let before = try cells()
        for _ in 0..<Self.flicks {
            flickUp(from: entry)
            XCTAssertTrue(element(matching: ".*, Island .*").exists, "The tree holds no entry of the list after a flick.")
        }
        XCTAssertLessThanOrEqual(try cells(), before * 2, "The list makes new cells as it scrolls instead of recycling the ones it has.")
        try saveScreenshot("long-list-cells")
    }

    func flickUp(from entry: CGRect) {
        let top = app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: entry.midX, dy: entry.midY))
        let bottom = app.coordinate(withNormalizedOffset: CGVector(dx: 0, dy: 0.7)).withOffset(CGVector(dx: entry.midX, dy: 0))
        bottom.press(forDuration: 0, thenDragTo: top, withVelocity: .fast, thenHoldForDuration: 0)
    }

    // The cells that the status line of the test counts, such as "The list shows islands 1 to 9 of 100,000, with 1 page loaded and 14 recycled cells.".
    func cells() throws -> Int {
        let line = waitFor(element(startingWith: "The list shows islands")).label
        let counted = try XCTUnwrap(line.firstMatch(of: /and (\d+) recycled cells/), "The line \"\(line)\" counts no cells.")
        return try XCTUnwrap(Int(counted.1))
    }
}
#endif
