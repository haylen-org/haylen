package com.haylen.app.uitests

import org.junit.Test

// GUI-036: the back button closes the presentation on top and nothing under it, moves a sheet that is not modal down to its lowest detent before it leaves the test, and lets a screen with unsaved work ask first.
class PresentationTests : TestProjectCase() {
    companion object {
        // The button of each presentation with the title that its screen shows.
        val PRESENTATIONS = listOf(
            "Sheet at half or nearly all of the screen" to "Up next",
            "Page sheet" to "Ride details",
            "Form sheet" to "Sign in",
            "Full screen cover" to "Camera",
            "Dialog with fields" to "Rename the island",
            "Drawer from the start edge" to "Places",
            "Popover of the pen" to "Pen",
        )
        // The steps of about five milliseconds of a drag that the sheet follows.
        const val DRAG_STEPS = 60
    }

    override val code = "GUI-036"

    @Test
    fun backClosesEachPresentationAndKeepsTheTest() {
        for ((button, title) in PRESENTATIONS) {
            tap(button)
            waitFor(title)
            goBack()
            waitUntilGone(title)
            waitFor(button)
        }
    }

    @Test
    fun backAnswersAnAlertAnActionSheetAndAPickerAsACancel() {
        tap("Delete the island")
        waitFor("Delete the island?")
        goBack()
        waitFor("The alert chose \"keep\".")

        tap("Action sheet")
        waitFor("Share the island")
        goBack()
        waitFor("The action sheet chose \"cancel\".")

        tap("Pick a color")
        waitFor("Teal")
        goBack()
        waitFor("The picker closed without a color.")
    }

    @Test
    fun backLowersASheetBesideTheAppBeforeItLeavesTheTest() {
        tap("Sheet beside the app")
        val title = waitFor("Map layers").visibleBounds
        device.swipe(title.centerX(), title.centerY(), title.centerX(), device.displayHeight / 8, DRAG_STEPS)
        waitFor("The sheet rests at detent 2.")
        saveScreenshot("presentations-sheet-raised")

        goBack()
        waitFor("The sheet rests at detent 1.")
        waitFor("Map layers")
        goBack()
        waitForList("GUI", "Interface")
    }

    @Test
    fun backAsksBeforeAWrittenNoteCloses() {
        tap("Write a note that asks before it closes")
        tap("Type something, then try to close the sheet")
        waitForKeyboard()
        type("sail")
        device.pressBack()
        waitUntil("The keyboard stays after back.") { !isKeyboardShown() }

        goBack()
        waitFor("Discard the note?")
        goBack()
        waitUntilGone("Discard the note?")
        waitFor("New note")

        goBack()
        tap("Discard")
        waitUntilGone("New note")
        waitFor("The note was discarded.")
    }
}
