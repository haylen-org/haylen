package com.haylen.app.uitests

import java.util.regex.Pattern
import org.junit.Assert.assertTrue
import org.junit.Test

// PLG-033: a view of the plugin "native-demo" in a node of the layered mode lies where its node lies, a button of the GUI over its corner takes the pointer there, a tap on the view reaches the plugin, a screen reader reaches the view inside the element of its node, and the view follows its node as the list scrolls.
class NativeLayerTests : TestProjectCase() {
    companion object {
        // How far the drag travels in pixels, well past the slop of the GUI, in slow steps so the app reads the finger in every frame.
        const val DRAG = 320
        const val DRAG_STEPS = 60
        const val ISLAND = "The island of the demo"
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
        val title = waitFor("The island in a canvas").visibleBounds
        device.swipe(title.centerX(), title.centerY(), title.centerX(), title.centerY() - DRAG, DRAG_STEPS)
        val moved = poll {
            val shown = element(Pattern.compile(Pattern.quote(ISLAND)))
            shown == null || shown.visibleBounds.top < top - 1
        }
        assertTrue("The view stays at $top while the list that holds its node scrolls.", moved)
        saveScreenshot("native-layers-scrolled")
    }

    @Test
    fun aTapOnTheWebPageReachesThePlugin() {
        expectCheck("The page of the plugin shows in its node")
        waitFor("Tap the page").click()
        expectCheck("A tap on a view reaches the plugin", containing = "\"page\"")
        saveScreenshot("native-layers-page")
    }
}
