package com.haylen.app.uitests

import android.graphics.Point
import android.graphics.Rect
import androidx.test.uiautomator.By
import androidx.test.uiautomator.StaleObjectException
import androidx.test.uiautomator.UiObject2
import java.util.regex.Pattern
import kotlin.math.abs
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test

// GUI-044: the fingers of a touch screen go through the gesture arena of the UI. A tap presses a tile, a drag that starts on a tile scrolls the shelf of the tile sideways or the list around it up and down and presses nothing, a long press on the card opens its menu, and the slider and the stick of the list keep their finger while the list stays. The test reads the decisions of the arena from the readout of the test, such as "Touch 1: scrollVertical of list (slop)".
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
        const val STICK_CAPTION = "A stick in the list claims its finger, so the list never scrolls under it."
        const val HEADING = "Shelves, a menu, a slider and a stick in a list"
    }

    override val code = "GUI-044"

    @Test
    fun aTapPressesATile() {
        tap("Recent 1")
        waitFor("Recent 1 took a tap.")
        waitFor(decision("tap of tile-1-1"))
    }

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
    fun aDragThatStartsOnATileScrollsTheListAndPressesNothing() {
        val start = waitFor("Recent 2").visibleBounds
        drag(Point(start.centerX(), start.centerY()), 0, -DRAG)
        waitFor(decision("scrollVertical of list \\(slop\\)"))
        expectQuiet("Recent 2 took a tap.")
        val moved = element("Recent 2")?.visibleBounds
        assertTrue("The list does not scroll under the finger.", moved == null || moved.top < start.top - 1)
    }

    @Test
    fun aLongPressOnTheCardOpensItsMenu() {
        val card = reveal { element("Hold this card for its menu") }.visibleBounds
        device.swipe(card.centerX(), card.centerY(), card.centerX(), card.centerY(), LONG_PRESS_STEPS)
        tap("Share")
        waitFor("The menu that the long press opened picked \"share\".")
        waitFor(decision("longPress of menu \\(longPress\\)"))
    }

    @Test
    fun theSliderKeepsItsFingerWhileTheListStays() {
        val slider = reveal { device.findObject(By.clazz("android.widget.SeekBar")) }.visibleBounds
        drag(Point(slider.centerX(), slider.centerY()), DRAG / 2, DRAG / 2)
        waitForStart("The slider moved to ")
        expectNewestDecision("claim of volume \\(claimed\\)")
        val stayed = device.findObject(By.clazz("android.widget.SeekBar"))?.visibleBounds
        assertTrue("The list scrolls under the finger of the slider.", stayed != null && abs(stayed.top - slider.top) <= 1)
    }

    // The stick of the list lies left of its caption and keeps the finger that pressed it past its circle, so the list never scrolls under it.
    @Test
    fun theStickKeepsItsFingerPastItsCircle() {
        val caption = reveal { element(STICK_CAPTION) }.visibleBounds
        drag(stickOf(caption), DRAG, -DRAG)
        expectNewestDecision("claim of listStick \\(claimed\\)")
        val stayed = element(STICK_CAPTION)?.visibleBounds
        assertTrue("The list scrolls under the finger of the stick.", stayed != null && abs(stayed.top - caption.top) <= 1)
        saveScreenshot("gestures-stick-kept")
    }

    // A line of the readout of the arena, such as "Touch 1: claim of volume (claimed)".
    private fun decision(pattern: String): Pattern = Pattern.compile("Touch \\d+: $pattern.*")

    private fun drag(from: Point, dx: Int, dy: Int) {
        device.swipe(from.x, from.y, from.x + dx, from.y + dy, DRAG_STEPS)
        Thread.sleep(1_000)
    }

    private fun expectQuiet(label: String) {
        Thread.sleep(QUIET)
        assertNull("The line \"$label\" came.", element(label))
    }

    // Waits until the newest decision of the readout, its top line, matches the pattern, and checks that no later decision, such as a scroll of the list, takes its place. The readout keeps the decisions of the drags that brought the node into view, so only its top line tells who took the finger.
    private fun expectNewestDecision(pattern: String) {
        val expected = decision(pattern)
        var newest = ""
        val decided = poll {
            newest = newestDecision()
            expected.matcher(newest).matches()
        }
        assertTrue("The newest decision of the arena reads \"$newest\" instead of \"$pattern\". ${describeScreen()}", decided)
        Thread.sleep(QUIET)
        newest = newestDecision()
        assertTrue("A later decision of the arena, \"$newest\", took the finger.", expected.matcher(newest).matches())
    }

    // The top line of the readout of the arena, which shows the newest decision first.
    private fun newestDecision(): String {
        val lines = decision(".*")
        var newest: Pair<Int, String>? = null
        for (node in device.findObjects(By.desc(lines)) + device.findObjects(By.text(lines))) {
            val top = shownBounds(node)?.top ?: continue
            val label = labelOf(node) ?: continue
            if (newest == null || top < newest.first) {
                newest = top to label
            }
        }
        return newest?.second ?: ""
    }

    // The size of a unit of the UI in pixels of the screen, which the first tile of the shelves, 180 units wide, tells while it shows as the test opens.
    private var unit = 0f

    @Before
    fun measureUnit() {
        unit = waitFor("Recent 1").visibleBounds.width() / 180f
    }

    // The middle of the stick, whose radius is 60 units of the UI, one gap of 24 units left of its caption.
    private fun stickOf(caption: Rect): Point = Point((caption.left - (24 + 60) * unit).toInt(), caption.centerY())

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
