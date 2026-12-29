package com.haylen.app.uitests

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

// GUI-057: a flick moves the list of the GUI as far and as fast as a `RecyclerView`, within the tolerance of the test.
class SystemScrollTests : TestProjectCase() {
    companion object {
        // The share by which the way and the time of the two flings may differ, since each list measures the speed of the finger from the touches of its own frames.
        const val TOLERANCE = 0.15
        // The milliseconds that a calm and a quick flick take over the same way.
        val DURATIONS = listOf(150, 100)
        const val LEAST_HEIGHTS = 0.5
        val TOLD = Regex("""flung (\d+\.\d+) heights, .* in (\d+\.\d+) seconds""")
    }

    private class Fling(val heights: Double, val seconds: Double)

    override val code = "GUI-057"

    @Test
    fun aFlingOfTheGuiGoesLikeOneOfTheSystem() {
        // The lists stand side by side, so both flicks start at the height of one row and make the same movement, while the rows of the system are taller and a small screen shows only its first ones.
        val row = waitFor("Haylen voyage 4").visibleBounds
        val system = waitFor("System voyage 1").visibleBounds
        val way = row.centerY() * 9 / 10

        for (duration in DURATIONS) {
            val ours = fling("The list of the GUI", row.centerX(), row.centerY(), way, duration)
            val theirs = fling("The list of the system", system.centerX(), row.centerY(), way, duration)
            assertTrue("The flick of $duration milliseconds moved the list of the system only ${theirs.heights} heights.", theirs.heights > LEAST_HEIGHTS)
            assertEquals("The flings of $duration milliseconds go different ways.", theirs.heights, ours.heights, theirs.heights * TOLERANCE)
            assertEquals("The flings of $duration milliseconds take different times.", theirs.seconds, ours.seconds, theirs.seconds * TOLERANCE)
        }
        saveScreenshot("system-scroll")
    }

    // Flicks a list up from a place by a way in pixels, waits until it rests and returns what the line under it tells of the fling.
    private fun fling(list: String, x: Int, y: Int, way: Int, duration: Int): Fling {
        val before = waitForStart(list)
        swipe(x, y, x, y - way, duration)

        var line = before
        waitUntil("The line \"$before\" tells of no new fling.") {
            line = waitForStart(list)
            line != before
        }
        val (heights, seconds) = checkNotNull(TOLD.find(line)) { "The line \"$line\" tells no way and no time." }.destructured
        return Fling(heights.toDouble(), seconds.toDouble())
    }
}
