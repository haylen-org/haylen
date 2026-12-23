import XCTest

#if os(iOS)
// GUI-045: a finger that drags the list of the morning past its end scrolls the page of the day around it with the rest of the same drag, and a finger that drags back moves the list first and then the page.
class NestedScrollTests: TestProjectCase {
    // The seconds that a finger rests before it lifts, so the content never flings.
    static let rest: TimeInterval = 0.3

    override var code: String {
        "GUI-045"
    }

    func testADragPastTheEndOfTheListScrollsThePageAroundIt() throws {
        let page = waitFor(element("Evening voyage 1"))
        let top = page.frame.minY
        let row = waitFor(element("Morning voyage 3")).frame

        // The eight rows of the list show about four and a half at once, so this drag passes the end of the list by about the height of a row.
        let distance = row.height * 6
        drag(from: row, by: -distance)
        waitUntil("The page stays at \(page.frame.minY) while the list is at its end.") { page.exists && page.frame.minY < top - 1 }
        try saveScreenshot("nested-scroll-past-the-end")

        drag(from: waitFor(element("Morning voyage 8")).frame, by: distance)
        waitUntil("The page and its list do not come back to their start.") {
            let first = element("Morning voyage 1")
            return first.exists && !first.frame.isEmpty && abs(page.frame.minY - top) <= 1
        }
    }

    // Drags a finger up or down from the middle of a row and rests it before it lifts.
    func drag(from row: CGRect, by distance: CGFloat) {
        let start = app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: row.midX, dy: row.midY))
        let end = start.withOffset(CGVector(dx: 0, dy: distance))
        start.press(forDuration: 0.05, thenDragTo: end, withVelocity: .slow, thenHoldForDuration: Self.rest)
    }
}
#endif
