package com.haylen.app.uitests

import android.graphics.Point
import androidx.test.uiautomator.By
import java.util.regex.Pattern
import org.junit.Assert.assertTrue
import org.junit.Test

// GUI-022: a list of a hundred thousand entries scrolls under quick flicks while an accessibility service reads its tree, as TalkBack does, and the list recycles its cells instead of making new ones.
class LongListTests : TestProjectCase() {
    companion object {
        // An entry of the list reads with its number, its name and what it holds, such as "1, Island 1, 3 chests and 23 palms".
        val FIRST_ENTRY: Pattern = Pattern.compile("1, Island 1, .*")
        val ANY_ENTRY: Pattern = Pattern.compile(".*, Island .*")
        // One round flicks the list down and back up over the same entries, so every page of them is loaded once the first rounds end.
        const val FLICKS = 6
        const val FLICK_STEPS = 12
        const val ROUNDS = 10
        // The start of the status line of the test, such as "The list shows islands 1 to 9 of 100,000, with 1 page loaded and 14 recycled cells.".
        const val STATUS = "The list shows islands"
        val CELLS = Regex("""and (\d+) recycled cells""")
    }

    override val code = "GUI-022"

    @Test
    fun theCellsStayWhileAScreenReaderFollowsTheList() {
        val top = waitFor(FIRST_ENTRY).visibleCenter
        round(top)
        val before = cells()

        repeat(ROUNDS) { round(top) }
        val after = cells()
        assertTrue("The list goes from $before to $after cells as it scrolls instead of recycling the ones it has.", after <= before * 2)
        saveScreenshot("long-list-cells")
    }

    private fun round(top: Point) {
        val bottom = device.displayHeight * 3 / 4
        for (flick in 1..FLICKS) {
            device.swipe(top.x, bottom, top.x, top.y, FLICK_STEPS)
            assertTrue("The tree holds no entry of the list after flick $flick.", device.hasObject(By.desc(ANY_ENTRY)))
        }
        repeat(FLICKS) { device.swipe(top.x, top.y, top.x, bottom, FLICK_STEPS) }
        waitUntil("The list does not come back to its first entry.") {
            val back = element(FIRST_ENTRY) != null
            if (!back) {
                device.swipe(top.x, top.y, top.x, bottom, FLICK_STEPS)
            }
            back
        }
    }

    // The cells that the status line of the test counts.
    private fun cells(): Int {
        val line = waitForStart(STATUS)
        val counted = checkNotNull(CELLS.find(line)) { "The line \"$line\" counts no cells." }
        return counted.groupValues[1].toInt()
    }
}
