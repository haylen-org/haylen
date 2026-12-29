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
        const val FLICK_MILLISECONDS = 60
        const val ROUNDS = 10
        // The start of the status line of the test, such as "The list shows islands 1 to 9 of 100,000, with 1 page loaded and 14 recycled cells.".
        const val STATUS = "The list shows islands"
        val CELLS = Regex("""and (\d+) recycled cells""")
    }

    override val code = "GUI-022"

    @Test
    fun theCellsStayWhileAScreenReaderFollowsTheList() {
        // The test focuses its number field, which edits and opens the keyboard over the list on a phone in landscape, so the back button hides the keyboard first, as a person does.
        waitForKeyboard()
        device.pressBack()
        waitUntil("The keyboard stays open after the back button.") { !isKeyboardShown() }
        val top = waitFor(FIRST_ENTRY).visibleCenter
        round(top)
        val before = cells()

        repeat(ROUNDS) { round(top) }
        val after = cells()
        assertTrue("The list goes from $before to $after cells as it scrolls instead of recycling the ones it has.", after <= before * 2)
        saveScreenshot("long-list-cells")
    }

    // The flicks go between the first and the last entry that the list shows, since the card with the code takes the lower part of a small screen.
    private fun round(top: Point) {
        val bottom = device.findObjects(By.desc(ANY_ENTRY)).mapNotNull { shownBounds(it) }.maxOf { it.centerY() }
        for (flick in 1..FLICKS) {
            swipe(top.x, bottom, top.x, top.y, FLICK_MILLISECONDS)
            // A flick may land in a page that still builds, whose rows read as placeholders until it arrives.
            waitUntil("The tree holds no entry of the list after flick $flick.") { device.hasObject(By.desc(ANY_ENTRY)) }
        }
        repeat(FLICKS) { swipe(top.x, top.y, top.x, bottom, FLICK_MILLISECONDS) }
        waitUntil("The list does not come back to its first entry.") {
            val back = element(FIRST_ENTRY) != null
            if (!back) {
                swipe(top.x, top.y, top.x, bottom, FLICK_MILLISECONDS)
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
