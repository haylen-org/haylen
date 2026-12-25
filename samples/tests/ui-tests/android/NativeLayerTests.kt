package com.haylen.app.uitests

import androidx.test.uiautomator.By
import java.util.regex.Pattern
import org.junit.Assert.assertTrue
import org.junit.Test

// PLG-033: a view of the plugin "native-demo" in a node of the layered mode lies where its node lies, a button of the GUI over its corner takes the pointer there, a tap on the view reaches the plugin, a screen reader reaches the view inside the element of its node, and the view follows its node as the list scrolls and flings. The directional pad of a remote enters and leaves the view, and a screen reader meets the views in the order of the cards.
class NativeLayerTests : TestProjectCase() {
    companion object {
        // How far the drag travels in pixels, well past the slop of the GUI, in slow steps so the app reads the finger in every frame.
        const val DRAG = 320
        const val DRAG_STEPS = 60
        const val ISLAND = "The island of the demo"
        const val ISLAND_TITLE = "The island in a canvas"
        const val PAGE_TITLE = "A web page"
        const val PAGE_BUTTON = "Tap the page"
        // The steps of a flick, few enough for the list to go on by itself once the finger lifts.
        const val FLICK_STEPS = 12
        // The most presses of the directional pad between the first control of the test and the island.
        const val PRESSES = 8
    }

    override val code = "PLG-033"

    @Test
    fun aViewFollowsItsNodeAndTakesTheFingerThatLandsOnIt() {
        expectCheck("The canvas of the plugin shows in its node")
        val island = waitFor(ISLAND)

        tap("Over the view")
        expectCheck("A button over a view takes the pointer there")

        island.click()
        expectCheck("A tap on a view reaches the plugin", containing = "\"video\"")

        // The drag starts on the title of the card, a node of the GUI, so it scrolls the list.
        val top = island.visibleBounds.top
        val title = waitFor(ISLAND_TITLE).visibleBounds
        device.swipe(title.centerX(), title.centerY(), title.centerX(), title.centerY() - DRAG, DRAG_STEPS)
        val moved = poll {
            val shown = element(Pattern.compile(Pattern.quote(ISLAND)))
            element(code) != null && (shown == null || shown.visibleBounds.top < top - 1)
        }
        assertTrue("The view stays at $top while the list that holds its node scrolls, or the whole test left the tree.", moved)
        saveScreenshot("native-layers-scrolled")
    }

    @Test
    fun aTapOnTheWebPageReachesThePlugin() {
        expectCheck("The page of the plugin shows in its node")
        waitFor(PAGE_BUTTON).click()
        expectCheck("A tap on a view reaches the plugin", containing = "\"page\"")
        saveScreenshot("native-layers-page")
    }

    @Test
    fun aViewComesBackWithItsNodeAfterAFlingAndLeavesWithTheTest() {
        expectCheck("The canvas of the plugin shows in its node")
        val island = waitFor(ISLAND).visibleBounds
        val title = waitFor(ISLAND_TITLE).visibleBounds

        device.swipe(title.centerX(), title.centerY() + DRAG, title.centerX(), title.centerY(), FLICK_STEPS)
        saveScreenshot("native-layers-fling")
        waitUntil("The view stays while a fling moves the list that holds its node.") { element(ISLAND)?.visibleBounds != island }

        device.waitForIdle(TIMEOUT)
        device.swipe(title.centerX(), title.centerY(), title.centerX(), title.centerY() + DRAG, FLICK_STEPS)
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
        var presses = 0
        waitUntil("The directional pad does not reach the island.") {
            val reached = device.hasObject(focused)
            if (!reached && presses < PRESSES) {
                presses += 1
                device.pressDPadDown()
            }
            reached
        }
        device.pressDPadCenter()
        expectCheck("A tap on a view reaches the plugin", containing = "\"video\"")

        device.pressDPadUp()
        waitUntil("The focus does not go back from the island to a control of the GUI.") {
            !device.hasObject(focused) && !labelOf(device.findObject(By.focused(true))).isNullOrEmpty()
        }
        saveScreenshot("native-layers-focus-back")
    }

    @Test
    fun aScreenReaderMeetsEachViewAfterItsTitle() {
        expectCheck("The page of the plugin shows in its node")
        val expected = listOf(ISLAND_TITLE, ISLAND, PAGE_TITLE, PAGE_BUTTON)
        waitUntil("The tree of the screen reader does not hold the views in the order of their cards.") {
            readingOrder().filter { it in expected }.distinct() == expected
        }
    }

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
