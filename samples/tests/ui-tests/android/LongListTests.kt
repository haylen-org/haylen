package com.haylen.app.uitests

import android.graphics.Point
import android.view.accessibility.AccessibilityNodeInfo
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.uiautomator.By
import java.util.regex.Pattern
import org.junit.Assert.assertEquals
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
        const val ENTRIES = 100_000
        // The entries that a service walks one by one, more than the list shows at once on a tablet.
        const val WALK = 40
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

    // TalkBack goes up from an entry to the node that scrolls it, reads how many entries it has, asks it for a page once it stands on the last entry that shows, and brings each entry into view as it moves on. The list holds only the entries around its view, so each move finds an entry that came with the one before.
    @Test
    fun aServiceWalksTheListByPagesAndByEntries() {
        waitForKeyboard()
        device.pressBack()
        waitUntil("The keyboard stays open after the back button.") { !isKeyboardShown() }
        waitFor(FIRST_ENTRY)
        val list = checkNotNull(listAround(1)) { "Nothing around the entry 1 scrolls." }
        assertEquals("The list tells another count than its entries.", ENTRIES, list.collectionInfo.rowCount)

        val last = shownPlaces().max()
        assertTrue("The list refuses a page toward its end.", list.performAction(AccessibilityNodeInfo.ACTION_SCROLL_FORWARD))
        waitUntil("The page of the list does not follow the entry $last.") { shownPlaces().let { it.isNotEmpty() && it.min() in 2..last + 1 && it.max() > last } }

        for (place in shownPlaces().max()..shownPlaces().max() + WALK) {
            waitUntil("The tree holds no entry $place as the service moves to it.") { findEntry(place) != null }
            findEntry(place)?.performAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_SHOW_ON_SCREEN.id)
            waitUntil("The entry $place does not come into view.") { shownPlaces().contains(place) }
        }
        saveScreenshot("long-list-walk")
    }

    // The entries of the list as an accessibility service reads them, each with its place, which counts from 1.
    private fun entries(): Map<Int, AccessibilityNodeInfo> {
        val root = InstrumentationRegistry.getInstrumentation().uiAutomation.rootInActiveWindow ?: return emptyMap()
        val found = mutableMapOf<Int, AccessibilityNodeInfo>()
        val pending = ArrayDeque(listOf(root))
        while (pending.isNotEmpty()) {
            val node = pending.removeFirst()
            if (node.contentDescription != null && ANY_ENTRY.matcher(node.contentDescription).matches()) {
                node.collectionItemInfo?.let { found[it.rowIndex + 1] = node }
            }
            (0 until node.childCount).mapNotNullTo(pending) { node.getChild(it) }
        }
        return found
    }

    private fun findEntry(place: Int): AccessibilityNodeInfo? = entries()[place]

    private fun shownPlaces(): List<Int> = entries().filterValues { it.isVisibleToUser }.keys.sorted()

    private fun listAround(place: Int): AccessibilityNodeInfo? = generateSequence(findEntry(place)) { it.parent }.firstOrNull { it.isScrollable }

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
