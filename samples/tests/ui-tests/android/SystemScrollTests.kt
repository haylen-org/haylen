package com.haylen.app.uitests

import android.graphics.Rect
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

// GUI-057: a fling of the list of the GUI goes as far and as fast as one of a `RecyclerView` that the same movement of the finger flings, within the tolerance of the test.
class SystemScrollTests : TestProjectCase() {
    companion object {
        // The share by which the way and the time of the two flings may differ, since each list measures the speed of the finger from the touches of its own frames.
        const val TOLERANCE = 0.15
        // The milliseconds that a calm and a quick flick take over the same way. On a phone in landscape, whose way is short, a slower finger flings the list of the system less than half its height, too little to compare.
        val DURATIONS = listOf(150, 100)
        const val LEAST_HEIGHTS = 0.5
        val TOLD = Regex("""flung (\d+\.\d+) heights, .* in (\d+\.\d+) seconds""")
    }

    private class Fling(val heights: Double, val seconds: Double)

    override val code = "GUI-057"

    @Test
    fun aFlingOfTheGuiGoesLikeOneOfTheSystem() {
        val gui = waitFor("Haylen voyage 2").visibleBounds
        val system = waitFor("System voyage 2").visibleBounds

        for (duration in DURATIONS) {
            val ours = fling("The list of the GUI", gui, duration)
            val theirs = fling("The list of the system", system, duration)
            assertTrue("The flick of $duration milliseconds moved the list of the system only ${theirs.heights} heights.", theirs.heights > LEAST_HEIGHTS)
            assertEquals("The flings of $duration milliseconds go different ways.", theirs.heights, ours.heights, theirs.heights * TOLERANCE)
            assertEquals("The flings of $duration milliseconds take different times.", theirs.seconds, ours.seconds, theirs.seconds * TOLERANCE)
        }
        saveScreenshot("system-scroll")
    }

    // Flicks a list up from the place of one of its rows, waits until it rests and returns what the line under it tells of the fling.
    private fun fling(list: String, row: Rect, duration: Int): Fling {
        val before = waitForStart(list)
        swipe(row.centerX(), row.centerY(), row.centerX(), row.centerY() - row.top * 3 / 4, duration)

        var line = before
        waitUntil("The line \"$before\" tells of no new fling.") {
            line = waitForStart(list)
            line != before
        }
        val (heights, seconds) = checkNotNull(TOLD.find(line)) { "The line \"$line\" tells no way and no time." }.destructured
        return Fling(heights.toDouble(), seconds.toDouble())
    }
}
