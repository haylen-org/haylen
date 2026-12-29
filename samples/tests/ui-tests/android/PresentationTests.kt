package com.haylen.app.uitests

import org.junit.Test

// GUI-036: the back button first hides the keyboard, and then a screen with unsaved work asks before it closes.
class PresentationTests : TestProjectCase() {
    override val code = "GUI-036"

    @Test
    fun backAsksBeforeAWrittenNoteCloses() {
        reveal("Write a note that asks before it closes", from = "Form sheet").click()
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
