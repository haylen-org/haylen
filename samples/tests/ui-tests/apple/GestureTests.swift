import XCTest

#if os(iOS)
// GUI-044: the fingers of a touch screen go through the gesture arena of the UI. A tap presses a tile, a drag that starts on a tile scrolls the shelf of the tile sideways or the list around it up and down and presses nothing, a long press on the card opens its menu, and the slider and the stick of the list keep their finger while the list stays. The test reads the decisions of the arena from the readout of the test, such as "Touch 1: scrollVertical of list (slop)".
class GestureTests: TestProjectCase {
    // How far a drag travels, well past the slop of the arena, and how long a long press holds, past the time of the arena.
    static let drag: CGFloat = 160
    static let longPress: TimeInterval = 1.2
    // How long the test waits for a line that must not come, such as the tap of a tile that a drag started on.
    static let quiet: TimeInterval = 1.5
    // The most drags that bring a node of the list into view.
    static let reveals = 16

    // The size of a unit of the UI in points of the screen, which the first tile of the shelves, 180 units wide, tells while it shows as the test opens.
    var unit: CGFloat = 0

    override var code: String {
        "GUI-044"
    }

    override func setUp() async throws {
        try await super.setUp()
        unit = waitFor(element("Recent 1")).frame.width / 180
    }

    func testATapPressesATile() throws {
        tap("Recent 1")
        waitFor(element("Recent 1 took a tap."))
        waitFor(decision("tap of tile-1-1"))
    }

    func testADragThatStartsOnATileScrollsItsShelfAndPressesNothing() throws {
        let tile = waitFor(element("Recent 2"))
        let start = tile.frame.minX
        drag(from: tile, by: CGVector(dx: -Self.drag, dy: 0))
        waitFor(decision("scrollHorizontal of shelf-1 \\(slop\\)"))
        expectQuiet(element("Recent 2 took a tap."))
        XCTAssertTrue(!tile.exists || tile.frame.minX < start - 1, "The shelf does not scroll under the finger.")
        try saveScreenshot("gestures-shelf-scrolled")
    }

    func testADragThatStartsOnATileScrollsTheListAndPressesNothing() throws {
        let tile = waitFor(element("Recent 2"))
        let top = tile.frame.minY
        drag(from: tile, by: CGVector(dx: 0, dy: -Self.drag))
        waitFor(decision("scrollVertical of list \\(slop\\)"))
        expectQuiet(element("Recent 2 took a tap."))
        XCTAssertTrue(!tile.exists || tile.frame.minY < top - 1, "The list does not scroll under the finger.")
    }

    func testALongPressOnTheCardOpensItsMenu() throws {
        let card = reveal(element("Hold this card for its menu"))
        card.press(forDuration: Self.longPress)
        tap("Share")
        waitFor(element("The menu that the long press opened picked \"share\"."))
        waitFor(decision("longPress of menu \\(longPress\\)"))
    }

    func testTheSliderKeepsItsFingerWhileTheListStays() throws {
        let slider = reveal(self.slider())
        let top = slider.frame.minY
        drag(from: slider, by: CGVector(dx: Self.drag / 2, dy: Self.drag / 2))
        waitFor(element(startingWith: "The slider moved to "))
        expectNewestDecision("claim of volume \\(claimed\\)")
        XCTAssertEqual(self.slider().frame.minY, top, accuracy: 1, "The list scrolls under the finger of the slider.")
    }

    // The stick of the list lies left of its caption and keeps the finger that pressed it past its circle, so the list never scrolls under it.
    func testTheStickKeepsItsFingerPastItsCircle() throws {
        let caption = reveal(element("A stick in the list claims its finger, so the list never scrolls under it."))
        let top = caption.frame.minY
        let place = stickOf(caption.frame)
        let stick = app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: place.x, dy: place.y))
        stick.press(forDuration: 0.1, thenDragTo: stick.withOffset(CGVector(dx: Self.drag, dy: -Self.drag)))
        expectNewestDecision("claim of listStick \\(claimed\\)")
        XCTAssertEqual(caption.frame.minY, top, accuracy: 1, "The list scrolls under the finger of the stick.")
        try saveScreenshot("gestures-stick-kept")
    }

    // The middle of the stick, whose radius is 60 units of the UI, one gap of 24 units left of its caption.
    func stickOf(_ caption: CGRect) -> CGPoint {
        CGPoint(x: caption.minX - (24 + 60) * unit, y: caption.midY)
    }

    // The slider of the list, the one element of the test whose value is a number, which UIKit reports as an adjustable element of no particular type.
    func slider() -> XCUIElement {
        app.descendants(matching: .any).matching(NSPredicate(format: "value MATCHES %@", "[0-9.]+")).firstMatch
    }

    // A line of the readout of the arena, such as "Touch 1: claim of volume (claimed)".
    func decision(_ pattern: String) -> XCUIElement {
        element(matching: "Touch \\d+: \(pattern).*")
    }

    // Waits until the newest decision of the readout, its top line, matches the pattern, and checks that no later decision, such as a scroll of the list, takes its place.
    func expectNewestDecision(_ pattern: String, file: StaticString = #filePath, line: UInt = #line) {
        let expected = NSPredicate(format: "SELF MATCHES %@", "Touch \\d+: \(pattern).*")
        let matches = { (label: String) in expected.evaluate(with: label) }
        waitUntil("The newest decision of the arena reads \"\(newestDecision())\" instead of \"\(pattern)\".", file: file, line: line) { matches(newestDecision()) }
        RunLoop.current.run(until: Date().addingTimeInterval(Self.quiet))
        let newest = newestDecision()
        XCTAssertTrue(matches(newest), "A later decision of the arena, \"\(newest)\", took the finger.", file: file, line: line)
    }

    // The top line of the readout of the arena, which shows the newest decision first.
    func newestDecision() -> String {
        let lines = app.staticTexts.matching(NSPredicate(format: "label MATCHES %@", "Touch \\d+: .*")).allElementsBoundByIndex
        return lines.min(by: { $0.frame.minY < $1.frame.minY })?.label ?? ""
    }

    // Drags a finger from the place of the element on the screen, since a point of the element would follow the content that the drag moves.
    func drag(from target: XCUIElement, by offset: CGVector) {
        let start = app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: target.frame.midX, dy: target.frame.midY))
        start.press(forDuration: 0.1, thenDragTo: start.withOffset(offset))
        RunLoop.current.run(until: Date().addingTimeInterval(1))
    }

    func expectQuiet(_ target: XCUIElement, file: StaticString = #filePath, line: UInt = #line) {
        RunLoop.current.run(until: Date().addingTimeInterval(Self.quiet))
        XCTAssertFalse(target.exists, "The line \"\(target.exists ? target.label : "")\" came.", file: file, line: line)
    }

    // Scrolls the list up until the element shows, since an element that the list keeps out of view has no area. Each drag starts on the lowest button or text of the list, which never keeps the finger as the slider and the stick do. Once the list reached its end, a drag from its heading scrolls the page of the test, whose code card covers the end of the list on a phone.
    @discardableResult
    func reveal(_ target: XCUIElement, file: StaticString = #filePath, line: UInt = #line) -> XCUIElement {
        let heading = element("Shelves, a menu, a slider and a stick in a list")
        let column = waitFor(heading, file: file, line: line).frame
        for _ in 0 ..< Self.reveals {
            if target.exists && !target.frame.isEmpty {
                return target
            }

            let start = scrollStart(in: column)
            dragUp(from: start)
            if scrollStart(in: column) == start && heading.exists && !heading.frame.isEmpty {
                dragUp(from: CGPoint(x: heading.frame.midX, y: heading.frame.midY))
            }
        }

        XCTFail("The list does not bring \"\(target.label)\" into view.", file: file, line: line)
        return target
    }

    func dragUp(from point: CGPoint) {
        let start = app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: point.x, dy: point.y))
        start.press(forDuration: 0.1, thenDragTo: start.withOffset(CGVector(dx: 0, dy: -Self.drag)))
        RunLoop.current.run(until: Date().addingTimeInterval(1))
    }

    // The middle of the lowest button or text that shows in the column of the list.
    func scrollStart(in column: CGRect) -> CGPoint {
        let shown = (app.buttons.allElementsBoundByIndex + app.staticTexts.allElementsBoundByIndex).map(\.frame).filter { frame in
            !frame.isEmpty && frame.minX >= column.minX - 1 && frame.maxX <= column.maxX + 1
        }
        let lowest = shown.max(by: { $0.midY < $1.midY }) ?? column
        return CGPoint(x: lowest.midX, y: lowest.midY)
    }
}
#endif
