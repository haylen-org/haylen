import XCTest

#if os(iOS) || os(macOS)
// The list of the test "Long lists" scrolls under a drag or the wheel, and the entries that the screen reader reads move their frames with it, so VoiceOver finds each entry where the screen shows it.
class AccessibilityScrollTests: TestProjectCase {
    override var code: String {
        "GUI-022"
    }

    // The first entry of the list, which reads with its number, its name and what it holds, such as "1, Island 1, 3 chests and 23 palms".
    static let firstEntry = "1, Island 1, .*"

    func testAScrollMovesTheFramesOfTheEntries() throws {
        let entry = waitFor(element(matching: Self.firstEntry))
        let top = entry.frame.minY
#if os(macOS)
        entry.scroll(byDeltaX: 0, deltaY: -200)
#else
        let start = app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: entry.frame.midX, dy: entry.frame.midY))
        start.press(forDuration: 0.1, thenDragTo: start.withOffset(CGVector(dx: 0, dy: -120)))
#endif
        waitUntil("The frame of the entry \"Island 1\" stays at \(top) while the list scrolls, or the tree holds no entry any more.") {
            element(matching: ".*, Island .*").exists && (!entry.exists || abs(entry.frame.minY - top) > 1)
        }
        try saveScreenshot("accessibility-scrolled")
    }
}
#endif
