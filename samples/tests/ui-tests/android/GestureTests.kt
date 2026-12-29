package com.haylen.app.uitests

import android.graphics.Point
import java.util.regex.Pattern
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

// GUI-044: the fingers of a touch screen go through the gesture arena of the UI. A drag that starts on a tile scrolls the shelf of the tile sideways and presses nothing, and a long press on the card opens its menu. The test reads the decisions of the arena from the readout of the test, such as "Touch 1: scrollHorizontal of shelf-1 (slop)".
class GestureTests : TestProjectCase() {
    companion object {
        // How far a drag travels in pixels, well past the slop of the arena, slowly, so the app reads the finger in every frame.
        const val DRAG = 320
        const val DRAG_MILLISECONDS = 300
        // A press that holds still for this time lasts past the long press of the arena.
        const val LONG_PRESS_MILLISECONDS = 1_200
        // How long the test waits for a line that must not come, such as the tap of a tile that a drag started on.
        const val QUIET = 1_500L
    }

    override val code = "GUI-044"

    @Test
    fun aDragThatStartsOnATileScrollsItsShelfAndPressesNothing() {
        val start = waitFor("Recent 2").visibleBounds
        drag(Point(start.centerX(), start.centerY()), -DRAG, 0)
        waitFor(decision("scrollHorizontal of shelf-1 \\(slop\\)"))
        expectQuiet("Recent 2 took a tap.")
        val moved = element("Recent 2")?.visibleBounds
        assertTrue("The shelf does not scroll under the finger.", moved == null || moved.left < start.left - 1)
        saveScreenshot("gestures-shelf-scrolled")
    }

    @Test
    fun aLongPressOnTheCardOpensItsMenu() {
        val card = reveal("Hold this card for its menu", from = "Favorites").visibleBounds
        swipe(card.centerX(), card.centerY(), card.centerX(), card.centerY(), LONG_PRESS_MILLISECONDS)
        tap("Share")
        waitFor("The menu that the long press opened picked \"share\".")
        waitFor(decision("longPress of menu \\(longPress\\)"))
    }

    // A line of the readout of the arena, such as "Touch 1: longPress of menu (longPress)".
    private fun decision(pattern: String): Pattern = Pattern.compile("Touch \\d+: $pattern.*")

    private fun drag(from: Point, dx: Int, dy: Int) {
        swipe(from.x, from.y, from.x + dx, from.y + dy, DRAG_MILLISECONDS)
        Thread.sleep(1_000)
    }

    private fun expectQuiet(label: String) {
        Thread.sleep(QUIET)
        assertNull("The line \"$label\" came.", element(label))
    }
}
