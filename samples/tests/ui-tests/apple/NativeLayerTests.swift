import XCTest

#if os(iOS) || os(macOS)
// PLG-033: a view of the plugin "native-demo" in a node of the layered mode lies where its node lies, a button of the GUI over its corner takes the pointer there, a tap on the view reaches the plugin, a screen reader reaches the view inside the element of its node, and the view follows its node as the list scrolls.
class NativeLayerTests: TestProjectCase {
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
        let page = app.webViews.firstMatch
        let button = waitFor(app.webViews.buttons["Tap the page"])
        // WebKit tells the elements of a page their new place only as a finger scrolls a scroll view of UIKit around the page or as the page changes its size, so the test keeps where the button lies in the page and taps that point of the view, whose own place is right.
        let place = CGVector(dx: button.frame.midX - page.frame.minX, dy: button.frame.midY - page.frame.minY)
        // A small screen shows only the first card of the list, so the test scrolls to the page as a person does. The text under the page has no area while it lies out of sight.
        if waitFor(element("The end of the list")).frame.isEmpty {
            scrollList()
            scrollList(from: "A web page", by: 80)
        }

        let point = page.coordinate(withNormalizedOffset: .zero).withOffset(place)
#if os(macOS)
        point.click()
#else
        point.tap()
#endif
        expectCheck("A tap on a view reaches the plugin", containing: "\"page\"")
        try saveScreenshot("native-layers-page")
    }

    // Scrolls the list by a drag that starts on the title of a card, a node of the GUI, so it scrolls on every platform.
    func scrollList(from card: String = "The island in a canvas", by distance: CGFloat = 160) {
        let title = waitFor(element(card))
#if os(macOS)
        title.scroll(byDeltaX: 0, deltaY: -distance)
#else
        drag(title, by: -distance)
#endif
    }
}
#endif
