package com.haylen.app.uitests

import android.graphics.Point
import android.graphics.Rect
import kotlin.math.abs
import org.junit.Test

// GUI-045: a finger that drags the list of the morning past its end scrolls the page of the day around it with the rest of the same drag, and a finger that drags back moves the list first and then the page.
class NestedScrollTests : TestProjectCase() {
    companion object {
        // The steps of about five milliseconds of a drag, so the app reads the finger in every frame, and as many for the rest before it lifts, so the content never flings.
        const val DRAG_STEPS = 60
    }

    override val code = "GUI-045"

    @Test
    fun aDragPastTheEndOfTheListScrollsThePageAroundIt() {
        val top = waitFor("Evening voyage 1").visibleBounds.top
        val row = waitFor("Morning voyage 3").visibleBounds

        // The eight rows of the list show about four and a half at once, so this drag passes the end of the list by about the height of a row.
        val distance = row.height() * 6
        drag(row, -distance)
        waitUntil("The page stays while the list is at its end.") { topOfPage()?.let { it < top - 1 } == true }
        saveScreenshot("nested-scroll-past-the-end")

        drag(waitFor("Morning voyage 8").visibleBounds, distance)
        waitUntil("The page and its list do not come back to their start.") {
            element("Morning voyage 1") != null && topOfPage()?.let { abs(it - top) <= 1 } == true
        }
    }

    private fun topOfPage(): Int? = element("Evening voyage 1")?.visibleBounds?.top

    // Drags a finger up or down from the middle of a row and rests it before it lifts.
    private fun drag(row: Rect, distance: Int) {
        val start = Point(row.centerX(), row.centerY())
        val end = Point(start.x, start.y + distance)
        device.swipe(arrayOf(start, end, end), DRAG_STEPS)
    }
}
