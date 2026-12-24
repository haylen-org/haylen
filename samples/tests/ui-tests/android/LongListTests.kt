package com.haylen.app.uitests

import android.graphics.Point
import androidx.test.uiautomator.By
import java.util.regex.Pattern
import org.junit.Assert.assertTrue
import org.junit.Test

// GUI-022: a list of a hundred thousand entries scrolls under quick flicks while an accessibility service reads its tree, as TalkBack does, and the memory of the app stays where the first rounds left it.
class LongListTests : TestProjectCase() {
    companion object {
        // An entry of the list reads with its number, its name and what it holds, such as "1, Island 1, 3 chests and 23 palms".
        val FIRST_ENTRY: Pattern = Pattern.compile("1, Island 1, .*")
        val ANY_ENTRY: Pattern = Pattern.compile(".*, Island .*")
        // One round flicks the list down and back up over the same entries, so every page of them is loaded once the first rounds end.
        const val FLICKS = 6
        const val FLICK_STEPS = 12
        const val WARM_ROUNDS = 3
        const val ROUNDS = 10
        // How much the memory may move between two readings, which the system and the garbage collector of the process change by themselves, in kilobytes.
        const val TOLERANCE = 16 * 1024
        val TOTAL = Regex("""TOTAL(?: PSS)?:\s+(\d+)""")
    }

    override val code = "GUI-022"

    @Test
    fun theMemoryStaysWhileAScreenReaderFollowsTheList() {
        val top = waitFor(FIRST_ENTRY).visibleCenter
        repeat(WARM_ROUNDS) { round(top) }
        val before = memory()

        repeat(ROUNDS) { round(top) }
        val after = memory()
        assertTrue("The memory of the app grows from $before to $after kilobytes while the list scrolls over the same entries.", after - before <= TOLERANCE)
        saveScreenshot("long-list-memory")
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

    // The memory of the app in kilobytes, with its share of the pages that it holds with other processes.
    private fun memory(): Int {
        val report = device.executeShellCommand("dumpsys meminfo $identifier")
        val total = checkNotNull(TOTAL.find(report)) { "The system reports no memory of \"$identifier\"." }
        return total.groupValues[1].toInt()
    }
}
