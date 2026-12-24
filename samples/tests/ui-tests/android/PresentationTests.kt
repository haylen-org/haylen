package com.haylen.app.uitests

import org.junit.Test

// GUI-036: a finger raises a sheet to its highest detent, and once the back button hid the keyboard, it lets a screen with unsaved work ask before it closes.
class PresentationTests : TestProjectCase() {
    companion object {
        // The steps of about five milliseconds of a drag that the sheet follows.
        const val DRAG_STEPS = 60
    }

    override val code = "GUI-036"

    @Test
    fun aFingerRaisesASheetToItsHighestDetent() {
        tap("Sheet beside the app")
        val title = waitFor("Map layers").visibleBounds
        device.swipe(title.centerX(), title.centerY(), title.centerX(), device.displayHeight / 8, DRAG_STEPS)
        waitFor("The sheet rests at detent 2.")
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
