import XCTest

#if os(iOS)
// GUI-057: a fling of the list of the GUI goes as far and as fast as one of a scroll view of UIKit that the same movement of the finger flings, within the tolerance of the test.
class SystemScrollTests: TestProjectCase {
    // The share by which the way and the time of the two flings may differ, since each list measures the speed of the finger from the touches of its own frames.
    static let tolerance = 0.15
    // The speeds of the finger in points for each second, a calm and a quick flick.
    static let speeds: [CGFloat] = [800, 1600]

    override var code: String {
        "GUI-057"
    }

    func testAFlingOfTheGuiGoesLikeOneOfTheSystem() throws {
        // The lists stand side by side, so both flicks start at the height of one row and make the same movement, while the rows of the system are taller and a small screen shows only its first ones.
        let row = waitFor(element("Haylen voyage 4")).frame
        let gui = CGPoint(x: row.midX, y: row.midY)
        let system = CGPoint(x: waitFor(element("System voyage 1")).frame.midX, y: row.midY)
        // The finger moves almost up to the edge of the screen, so a quick flick lasts for enough touches that both lists measure its speed.
        let way = row.midY * 0.9

        for speed in Self.speeds {
            let ours = try fling("The list of the GUI", at: gui, by: way, speed: speed)
            let theirs = try fling("The list of the system", at: system, by: way, speed: speed)
            XCTAssertGreaterThan(theirs.heights, 0.5, "The flick at \(speed) points for each second hardly moved the list of the system.")
            XCTAssertEqual(ours.heights, theirs.heights, accuracy: theirs.heights * Self.tolerance, "The flings at \(speed) points for each second go different ways.")
            XCTAssertEqual(ours.seconds, theirs.seconds, accuracy: theirs.seconds * Self.tolerance, "The flings at \(speed) points for each second take different times.")
        }
        try saveScreenshot("system-scroll")
    }

    // Flicks a list up from a point by a way in points, waits until it rests and returns what the line under it tells of the fling.
    func fling(_ list: String, at point: CGPoint, by way: CGFloat, speed: CGFloat) throws -> (heights: Double, seconds: Double) {
        let line = waitFor(element(startingWith: list))
        let before = line.label
        let start = app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: point.x, dy: point.y))
        let end = start.withOffset(CGVector(dx: 0, dy: -way))
        start.press(forDuration: 0, thenDragTo: end, withVelocity: XCUIGestureVelocity(speed), thenHoldForDuration: 0)
        waitUntil("The line \"\(line.label)\" tells of no new fling.") { line.label != before }

        let told = try XCTUnwrap(line.label.firstMatch(of: /flung (\d+\.\d+) heights, .* in (\d+\.\d+) seconds/), "The line \"\(line.label)\" tells no way and no time.")
        return (heights: try XCTUnwrap(Double(told.1)), seconds: try XCTUnwrap(Double(told.2)))
    }
}
#endif
