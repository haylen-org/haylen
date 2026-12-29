package com.haylen.app.uitests

import android.view.KeyEvent
import androidx.test.uiautomator.By
import org.junit.Assert.assertTrue
import org.junit.Test

// TXT-020: the system wraps the text of its hidden field at other places than the rows on screen, and the arrow keys of a keyboard still move the caret and the selection by the rows that a person sees. Each row of the area holds one word, so the letters typed after the keys tell where the caret went.
class TextRowTests : TestProjectCase() {
    companion object {
        const val WORDS = "lighthouse lighthouse lighthouse lighthouse lighthouse"
        // Every text that the area holds during a test starts with these letters, and no other field of the test does.
        const val START = "light"
    }

    override val code = "TXT-020"

    @Test
    fun theArrowsMoveTheCaretByTheRowsOnScreen() {
        startInTheFirstWord()
        press(KeyEvent.KEYCODE_DPAD_DOWN)
        type("abc")
        expectText("lighthouse lightabchouse lighthouse lighthouse lighthouse")
        press(KeyEvent.KEYCODE_MOVE_END)
        press(KeyEvent.KEYCODE_DPAD_LEFT)
        type("s")
        expectText("lighthouse lightabchouses lighthouse lighthouse lighthouse")
        saveScreenshot("text-rows")
    }

    @Test
    fun shiftMovesTheEndOfTheSelectionThatTheLastKeyMoved() {
        startInTheFirstWord()
        press(KeyEvent.KEYCODE_DPAD_DOWN, 2, shift = true)
        press(KeyEvent.KEYCODE_DPAD_LEFT, 1, shift = true)
        type("x")
        expectText("lightxthouse lighthouse lighthouse")
    }

    @Test
    fun shiftMovesTheStartOfASelectionMadeBackward() {
        startInTheFirstWord()
        press(KeyEvent.KEYCODE_DPAD_DOWN, 2)
        press(KeyEvent.KEYCODE_DPAD_UP, 2, shift = true)
        press(KeyEvent.KEYCODE_DPAD_RIGHT, 1, shift = true)
        type("x")
        expectText("lighthxhouse lighthouse lighthouse")
    }

    // Edits the area and moves the caret behind the first five letters of its first word, from wherever the tap placed it.
    private fun startInTheFirstWord() {
        reveal(WORDS, from = "A password").click()
        waitForKeyboard()
        press(KeyEvent.KEYCODE_DPAD_UP, 5)
        press(KeyEvent.KEYCODE_MOVE_HOME)
        press(KeyEvent.KEYCODE_DPAD_RIGHT, 5)
    }

    // Presses the key, with the shift key held down around it as a person holds it, since a shift that no key holds never reaches the field on Android 17.
    private fun press(key: Int, times: Int = 1, shift: Boolean = false) {
        repeat(times) {
            val pressed = if (shift) device.pressKeyCodes(intArrayOf(KeyEvent.KEYCODE_SHIFT_LEFT, key), KeyEvent.META_SHIFT_ON or KeyEvent.META_SHIFT_LEFT_ON) else device.pressKeyCode(key)
            assertTrue("The system refused the key ${KeyEvent.keyCodeToString(key)}.", pressed)
        }
    }

    // Reads the area alone, since the keyboard of the system offers words that start the same.
    private fun expectText(text: String) {
        var shown: String? = null
        val settled = poll {
            shown = labelOf(device.findObject(By.pkg(identifier).textStartsWith(START)))
            shown == text
        }
        assertTrue("The area reads \"$shown\" instead of \"$text\". ${describeScreen()}", settled)
    }
}
