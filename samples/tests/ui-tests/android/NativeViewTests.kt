package com.haylen.app.uitests

import org.junit.Test

// PLG-032: the views of the stream mode keep drawing the frames of their streams while a fling moves the list of their cards, and a view that the plugin never adds shows its placeholder.
class NativeViewTests : TestProjectCase() {
    companion object {
        const val FIRST = "Video in color"
        const val SECOND = "Video in gray"
        const val FLICK_STEPS = 12
    }

    override val code = "PLG-032"

    @Test
    fun aFlingMovesTheCardsAndTheirViewsKeepDrawing() {
        expectCheck("The view draws the frames of its stream")
        expectCheck("A missing view shows its placeholder")
        val first = waitFor(FIRST).visibleBounds
        val second = waitFor(SECOND).visibleBounds

        device.swipe(second.centerX(), second.centerY(), second.centerX(), first.centerY(), FLICK_STEPS)
        saveScreenshot("native-views-fling")
        waitUntil("The fling does not move the cards.") { element(FIRST)?.visibleBounds != first }

        device.waitForIdle(TIMEOUT)
        device.swipe(second.centerX(), first.centerY(), second.centerX(), second.centerY(), FLICK_STEPS)
        waitUntil("The cards do not come back to their place after the flings.") { element(FIRST)?.visibleBounds == first }
        expectCheck("The view draws the frames of its stream")
        saveScreenshot("native-views-returned")
    }
}
