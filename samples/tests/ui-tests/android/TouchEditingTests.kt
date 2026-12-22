package com.haylen.app.uitests

import androidx.test.uiautomator.By
import androidx.test.uiautomator.UiObject2
import org.junit.Assert.assertTrue
import org.junit.Test
import java.util.regex.Pattern

// TXT-020: a finger held on a word of a field selects it and opens the floating edit menu of the system, whose commands the field carries out, a tap on the text area starts its editing, and a drag that scrolls the text area keeps it editing.
class TouchEditingTests : TestProjectCase() {
    companion object {
        const val TITLE = "The tide comes in twice a day"
        const val PARAGRAPH = "The harbor opens at dawn"
        // The time a finger holds a word, past the long press of the system and of the UI.
        const val HOLD = 1_200L
        // The steps of a swipe of UI Automator, each about five milliseconds long.
        const val SWIPE_STEP_MILLIS = 5L
        val SELECT_ALL: Pattern = Pattern.compile("(?i)select all")
    }

    override val code = "TXT-020"

    @Test
    fun holdingAWordOpensTheEditMenuOfTheSystem() {
        val field = waitFor(TITLE)
        val bounds = field.visibleBounds
        val x = bounds.left + bounds.height() * 6 / 10
        device.swipe(x, bounds.centerY(), x, bounds.centerY(), (HOLD / SWIPE_STEP_MILLIS).toInt())
        waitFor(By.text(SELECT_ALL), "the command \"Select all\" of the edit menu").click()
        waitForKeyboard()
        type("ilha")
        expectField("ilha", "ilha")
        saveScreenshot("touch-editing-edit-menu")
    }

    @Test
    fun aTapOnTheTextAreaEditsIt() {
        val notes = notesArea()
        notes.click()
        waitForKeyboard()
        type("sal")
        expectField(PARAGRAPH, "sal")
        saveScreenshot("touch-editing-text-area")
    }

    @Test
    fun aDragThatScrollsTheTextAreaKeepsItEditing() {
        val notes = notesArea()
        notes.click()
        waitForKeyboard()
        val bounds = notes.visibleBounds
        device.swipe(bounds.centerX(), bounds.bottom - bounds.height() / 5, bounds.centerX(), bounds.top + bounds.height() / 5, 40)
        assertTrue("The keyboard closed once a drag scrolled the text area.", poll { isKeyboardShown() })
        type("mar")
        expectField(PARAGRAPH, "mar")
        saveScreenshot("touch-editing-scrolled")
    }

    private fun notesArea(): UiObject2 = waitFor(Pattern.compile(Pattern.quote(PARAGRAPH) + ".*", Pattern.DOTALL))

    // Waits until the field whose text starts with the prefix holds the word.
    private fun expectField(prefix: String, word: String) {
        var shown: String? = null
        val settled = poll {
            shown = labelOf(elementStartingWith(prefix))
            shown?.contains(word) == true
        }
        assertTrue("No field that starts with \"$prefix\" holds \"$word\", and the last one read \"$shown\". ${describeScreen()}", settled)
    }
}
