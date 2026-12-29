package com.haylen.app.uitests

import android.graphics.Rect
import androidx.test.uiautomator.By
import org.junit.Assert.assertTrue
import org.junit.Test

// PLG-033: a view of the plugin "native-demo" in a node of the layered mode lies where its node lies, a button of the GUI over its corner takes the pointer there, a tap on the view reaches the plugin, a screen reader reaches the view inside the element of its node, and the view follows its node as the list scrolls and flings. The directional pad of a remote enters and leaves the view, and a screen reader meets the views in the order of the cards.
class NativeLayerTests : TestProjectCase() {
    companion object {
        // How far the drag travels in pixels, well past the slop of the GUI, slowly, so the app reads the finger in every frame.
        const val DRAG = 320
        const val DRAG_MILLISECONDS = 300
        const val ISLAND = "The island of the demo"
        const val ISLAND_TITLE = "The island in a canvas"
        const val PAGE_TITLE = "A web page"
        const val PAGE_BUTTON = "Tap the page"
        // The time of a flick, short enough for the list to go on by itself once the finger lifts.
        const val FLICK_MILLISECONDS = 60
        // The most presses of the directional pad between the first control of the test and the island.
        const val PRESSES = 8
        // The longest that a press takes to move the focus. The first one on a device with a touch screen only shows the focus ring.
        const val FOCUS_TIMEOUT = 3_000L
    }

    override val code = "PLG-033"

    @Test
    fun aViewFollowsItsNodeAndTakesTheFingerThatLandsOnIt() {
        expectCheck("The canvas of the plugin shows in its node")
        val island = waitFor(ISLAND).visibleBounds
        tap("Over the view")
        expectCheck("A button over a view takes the pointer there")

        tap(ISLAND)
        expectCheck("A tap on a view reaches the plugin", containing = "\"video\"")
        returnToStart(island)

        // The drag starts on the title of the lower card, a node of the GUI, so it scrolls the list.
        val top = island.top
        val title = waitFor(PAGE_TITLE).visibleBounds
        swipe(title.centerX(), title.centerY(), title.centerX(), title.centerY() - DRAG, DRAG_MILLISECONDS)
        val moved = poll {
            val shown = shownBounds(element(ISLAND))
            element(code) != null && (shown == null || shown.top < top - 1)
        }
        assertTrue("The view stays at $top while the list that holds its node scrolls, or the whole test left the tree.", moved)
        saveScreenshot("native-layers-scrolled")
    }

    @Test
    fun aTapOnTheWebPageReachesThePlugin() {
        expectCheck("The page of the plugin shows in its node")
        val island = waitFor(ISLAND).visibleBounds
        val title = waitFor(PAGE_TITLE).visibleBounds
        // The card with the code covers the button of the page on a small screen, where the web view still tells its place, so a drag brings the button above the card first.
        swipe(title.centerX(), title.centerY(), title.centerX(), title.centerY() - DRAG, DRAG_MILLISECONDS)
        reveal(PAGE_BUTTON, from = PAGE_TITLE).click()

        returnToStart(island)
        expectCheck("A tap on a view reaches the plugin", containing = "\"page\"")
        saveScreenshot("native-layers-page")
    }

    @Test
    fun aViewComesBackWithItsNodeAfterAFlingAndLeavesWithTheTest() {
        expectCheck("The canvas of the plugin shows in its node")
        val island = waitFor(ISLAND).visibleBounds
        val title = waitFor(ISLAND_TITLE).visibleBounds

        swipe(title.centerX(), title.centerY() + DRAG, title.centerX(), title.centerY(), FLICK_MILLISECONDS)
        saveScreenshot("native-layers-fling")
        waitUntil("The view stays while a fling moves the list that holds its node.") { element(ISLAND)?.visibleBounds != island }

        device.waitForIdle(TIMEOUT)
        swipe(title.centerX(), title.centerY(), title.centerX(), title.centerY() + DRAG, FLICK_MILLISECONDS)
        waitUntil("The view and its title do not come back to their place after the flings.") {
            element(ISLAND)?.visibleBounds == island && element(ISLAND_TITLE)?.visibleBounds == title
        }

        goBack()
        waitForList("PLG", "Plugins")
        waitUntilGone(ISLAND)
    }

    @Test
    fun theDirectionalPadEntersAndLeavesAView() {
        expectCheck("The canvas of the plugin shows in its node")
        val focused = By.desc(ISLAND).focused(true)
        for (press in 1..PRESSES) {
            if (device.hasObject(focused)) {
                break
            }

            // Each press waits for the focus that it moves, since a slow device tells it only after the next press would have left the island behind.
            val before = focusedLabel()
            device.pressDPadDown()
            poll(FOCUS_TIMEOUT) { focusedLabel() != before }
        }
        assertTrue("The directional pad does not reach the island. ${describeScreen()}", device.hasObject(focused))
        device.pressDPadCenter()
        expectCheck("A tap on a view reaches the plugin", containing = "\"video\"")

        device.pressDPadUp()
        waitUntil("The focus does not go back from the island to a control of the GUI.") {
            !device.hasObject(focused) && !focusedLabel().isNullOrEmpty()
        }
        saveScreenshot("native-layers-focus-back")
    }

    @Test
    fun aScreenReaderMeetsEachViewAfterItsTitle() {
        expectCheck("The page of the plugin shows in its node")
        expectOrder(ISLAND_TITLE, ISLAND, PAGE_TITLE)
        reveal(PAGE_BUTTON, from = PAGE_TITLE)
        expectOrder(PAGE_TITLE, PAGE_BUTTON)
    }

    private fun expectOrder(vararg expected: String) {
        waitUntil("The tree of the screen reader does not hold ${expected.joinToString { "\"$it\"" }} in the order of their cards.") {
            readingOrder().filter { it in expected }.distinct() == expected.toList()
        }
    }

    // The checks and the views share one list, which a small screen shows in parts, so a test that read a check or went to the page drags the list back until the island lies where it lay as the test opened.
    private fun returnToStart(island: Rect) {
        waitUntil("The list does not come back to its start.") {
            val returned = poll(REVEAL_TIMEOUT) { shownBounds(element(ISLAND)) == island }
            if (!returned) {
                swipe(island.centerX(), island.centerY(), island.centerX(), island.centerY() + DRAG, DRAG_MILLISECONDS)
            }
            returned
        }
    }

    private fun focusedLabel(): String? = labelOf(device.findObject(By.focused(true)))

    // The labels of the nodes of the window of the app in the order in which a screen reader walks through them, each node before its children.
    private fun readingOrder(): List<String> {
        val labels = mutableListOf<String>()
        val pending = ArrayDeque(listOfNotNull(instrumentation.uiAutomation.rootInActiveWindow))
        while (pending.isNotEmpty()) {
            val node = pending.removeLast()
            val label = node.contentDescription ?: node.text
            if (!label.isNullOrEmpty()) {
                labels.add(label.toString())
            }
            for (index in node.childCount - 1 downTo 0) {
                node.getChild(index)?.let { pending.addLast(it) }
            }
        }
        return labels
    }
}
