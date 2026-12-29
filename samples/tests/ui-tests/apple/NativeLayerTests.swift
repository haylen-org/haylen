import XCTest

#if os(iOS) || os(macOS)
// PLG-033: a view of the plugin "native-demo" in a node of the layered mode lies where its node lies, a button of the GUI over its corner takes the pointer there, a tap on the view reaches the plugin, a screen reader reaches the view inside the element of its node, and the view follows its node as the list scrolls.
class NativeLayerTests: TestProjectCase {
    // The most drags that bring the second card of the list into view on the smallest screen, and the share of the height of the window that the list covers on every screen, above the card with the code.
    static let scrolls = 3
    static let listEnd = 0.6

    override var code: String {
        "PLG-033"
    }

    func testAViewFollowsItsNodeAndTakesThePointerThatLandsOnIt() throws {
        expectCheck("The canvas of the plugin shows in its node")
        let island = waitFor(element("The island of the demo"))

        tap("Over the view")
        expectCheck("A button over a view takes the pointer there")

#if os(macOS)
        island.click()
#else
        island.tap()
#endif
        expectCheck("A tap on a view reaches the plugin", containing: "\"video\"")

        let top = island.frame.minY
        scrollList()
        waitUntil("The view stays at \(top) while the list that holds its node scrolls, or the whole test left the tree.") {
            element(code).exists && (!island.exists || abs(island.frame.minY - top) > 1)
        }
        try saveScreenshot("native-layers-scrolled")
    }

    func testATapOnTheWebPageReachesThePlugin() throws {
        expectCheck("The page of the plugin shows in its node")
        let button = waitFor(app.webViews.buttons["Tap the page"])
        // A small screen shows only the first card of the list, whose clip UIKit does not count as it tells what a tap reaches, so the test scrolls until the page lies above the end of the list, as a person does.
        let page = app.webViews.firstMatch
        for _ in 0..<Self.scrolls where page.frame.midY > app.windows.firstMatch.frame.height * Self.listEnd {
            scrollList()
        }
#if os(macOS)
        button.click()
#else
        // iOS leaves the elements of a web page where the page lay before code moved its view, so the test taps the place that the button has in the view.
        let content = app.webViews.otherElements["A page of the native demo"]
        page.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: button.frame.midX - content.frame.minX, dy: button.frame.midY - content.frame.minY)).tap()
#endif
        expectCheck("A tap on a view reaches the plugin", containing: "\"page\"")
        try saveScreenshot("native-layers-page")
    }

    // Scrolls the list by a drag that starts on the title of its first card, a node of the GUI, so it scrolls on every platform.
    func scrollList() {
        let title = waitFor(element("The island in a canvas"))
#if os(macOS)
        title.scroll(byDeltaX: 0, deltaY: -200)
#else
        let start = app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: title.frame.midX, dy: title.frame.midY))
        start.press(forDuration: 0.1, thenDragTo: start.withOffset(CGVector(dx: 0, dy: -160)))
#endif
    }
}
#endif
