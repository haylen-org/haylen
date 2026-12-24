package com.haylen.app.uitests

import android.graphics.Point
import android.graphics.Rect
import androidx.test.uiautomator.By
import androidx.test.uiautomator.StaleObjectException
import androidx.test.uiautomator.UiObject2
import java.util.regex.Pattern
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

// GUI-044: the fingers of a touch screen go through the gesture arena of the UI. A drag that starts on a tile scrolls the shelf of the tile sideways and presses nothing, and a long press on the card opens its menu. The test reads the decisions of the arena from the readout of the test, such as "Touch 1: scrollHorizontal of shelf-1 (slop)".
class GestureTests : TestProjectCase() {
    companion object {
        // How far a drag travels in pixels, well past the slop of the arena, in slow steps so the app reads the finger in every frame.
        const val DRAG = 320
        const val DRAG_STEPS = 60
        // A press that holds still this many steps of about five milliseconds lasts past the long press of the arena.
        const val LONG_PRESS_STEPS = 240
        // How long the test waits for a line that must not come, such as the tap of a tile that a drag started on.
        const val QUIET = 1_500L
        // The most drags that bring a node of the list into view.
        const val REVEALS = 16
        const val HEADING = "Shelves, a menu, a slider and a stick in a list"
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
        val card = reveal { element("Hold this card for its menu") }.visibleBounds
        device.swipe(card.centerX(), card.centerY(), card.centerX(), card.centerY(), LONG_PRESS_STEPS)
        tap("Share")
        waitFor("The menu that the long press opened picked \"share\".")
        waitFor(decision("longPress of menu \\(longPress\\)"))
    }

    // A line of the readout of the arena, such as "Touch 1: longPress of menu (longPress)".
    private fun decision(pattern: String): Pattern = Pattern.compile("Touch \\d+: $pattern.*")

    private fun drag(from: Point, dx: Int, dy: Int) {
        device.swipe(from.x, from.y, from.x + dx, from.y + dy, DRAG_STEPS)
        Thread.sleep(1_000)
    }

    private fun expectQuiet(label: String) {
        Thread.sleep(QUIET)
        assertNull("The line \"$label\" came.", element(label))
    }

    // Scrolls the list up until the node shows, since a node that the list keeps out of view has no area. Each drag starts on the lowest button or text of the list, which never keeps the finger as the slider and the stick do. Once the list reached its end, a drag from its heading scrolls the page of the test, whose code card covers the end of the list on a phone.
    private fun reveal(find: () -> UiObject2?): UiObject2 {
        val column = waitFor(HEADING).visibleBounds
        repeat(REVEALS) {
            val found = find()
            if (found != null && !found.visibleBounds.isEmpty) {
                return found
            }

            val start = scrollStart(column)
            dragUp(start)
            val heading = shownBounds(device.findObject(By.text(HEADING)))
            if (scrollStart(column) == start && heading != null) {
                dragUp(Point(heading.centerX(), heading.centerY()))
            }
        }
        throw AssertionError("The list does not bring the node into view.")
    }

    private fun dragUp(start: Point) {
        device.swipe(start.x, start.y, start.x, start.y - DRAG, DRAG_STEPS)
        Thread.sleep(1_000)
    }

    // The part of the node that shows, or nothing for a node that left the screen or the tree.
    private fun shownBounds(node: UiObject2?): Rect? {
        val bounds = try {
            node?.visibleBounds
        } catch (stale: StaleObjectException) {
            null
        }
        return bounds?.takeUnless { it.isEmpty }
    }

    // The middle of the lowest button or text that shows in the column of the list.
    private fun scrollStart(column: Rect): Point {
        val shown = mutableListOf<Rect>()
        for (node in device.findObjects(By.clazz(Pattern.compile("android\\.widget\\.(Button|TextView)")))) {
            val bounds = shownBounds(node) ?: continue
            if (bounds.left >= column.left - 1 && bounds.right <= column.right + 1) {
                shown.add(bounds)
            }
        }
        val lowest = shown.maxByOrNull { it.centerY() } ?: column
        return Point(lowest.centerX(), lowest.centerY())
    }
}
