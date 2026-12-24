import XCTest

#if os(iOS)
// GUI-044: the fingers of a touch screen go through the gesture arena of the UI. A drag that starts on a tile scrolls the shelf of the tile sideways and presses nothing, and a long press on the card opens its menu. The test reads the decisions of the arena from the readout of the test, such as "Touch 1: scrollHorizontal of shelf-1 (slop)".
class GestureTests: TestProjectCase {
    // How far a drag travels, well past the slop of the arena, and how long a long press holds, past the time of the arena.
    static let drag: CGFloat = 160
    static let longPress: TimeInterval = 1.2
    // How long the test waits for a line that must not come, such as the tap of a tile that a drag started on.
    static let quiet: TimeInterval = 1.5
    // The most drags that bring a node of the list into view.
    static let reveals = 16

    override var code: String {
        "GUI-044"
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

    func testALongPressOnTheCardOpensItsMenu() throws {
        let card = reveal(element("Hold this card for its menu"))
        card.press(forDuration: Self.longPress)
        tap("Share")
        waitFor(element("The menu that the long press opened picked \"share\"."))
        waitFor(decision("longPress of menu \\(longPress\\)"))
    }

    // A line of the readout of the arena, such as "Touch 1: longPress of menu (longPress)".
    func decision(_ pattern: String) -> XCUIElement {
        element(matching: "Touch \\d+: \(pattern).*")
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
