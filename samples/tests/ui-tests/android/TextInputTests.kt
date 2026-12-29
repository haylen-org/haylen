package com.haylen.app.uitests

import android.graphics.Rect
import android.text.InputType
import android.view.KeyEvent
import androidx.test.uiautomator.UiObject2
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import java.util.regex.Pattern

// The address field of the test "Text fields" types through the keys of the keyboard of the system: each key types once, Backspace deletes, the keyboard stays open when the field is tapped again, comes back after it hid, starts once on the field that takes the focus from it, the field keeps its text and its focus when the device turns, and the keys of undo and redo of a hardware keyboard step through its edits. The keyboard covers the status line of the test on a phone in landscape, so the tests read the text of the field itself. A field without autocorrection asks the keyboard for no suggestions, and the text area, which takes autocorrection, asks for corrections.
class TextInputTests : HaylenUiTestCase() {
    companion object {
        // The fields by the labels over them, which name their keyboards.
        const val FIELD = "Keyboard \"url\""
        const val EMAIL = "Keyboard \"email\""
        // The time during which the tests watch that the keyboard stays, after a tap or a turn that could close it.
        const val WATCH = 1_500L
        const val DIARY = "Dear diary,"
        // Each start of the keyboard on a field, in the report of the input method service, "dumpsys input_method", as Android 8.1 and later print it: the uptime of the start, the window of the app that it starts in and the input type of the field.
        val START_INPUT = Regex("StartInput #\\d+:\\s+time=[^\\n]*\\(timestamp=(\\d+)\\)[^\\n]*\\n[^\\n]*\\n\\s+targetWin=\\S+ \\[([^\\]]+)\\][^\\n]*\\n[^\\n]*\\n\\s+inputType=0x([0-9a-fA-F]+)")
    }

    override val launchArguments = listOf("--test", "GUI-005")

    // Where the address field lies while no keyboard lifts the test over itself.
    private val rest = Rect()

    // The test focuses its first field, which edits and opens the keyboard over the address field on a phone in landscape, so the back button hides the keyboard before the tests tap the address field, as a person does.
    @Before
    fun openTheAddressField() {
        waitForKeyboard()
        device.pressBack()
        assertTrue("The keyboard stays open after the back button.", poll { !isKeyboardShown() })
        rest.set(waitFor(FIELD).visibleBounds)
        startTyping()
    }

    @Test
    fun eachKeyTypesOnceAndBackspaceDeletes() {
        type("oi")
        expectText("oi")
        pressKey("Delete")
        expectText("o")
        type("la")
        expectText("ola")
        saveScreenshot("text-typed")
    }

    // The hidden field keeps no history, so the keys reach the one that the UI keeps, where a deletion is a step apart from the letters before it.
    @Test
    fun theKeysOfUndoStepThroughTheEditsOfTheField() {
        val control = KeyEvent.META_CTRL_ON
        for (key in listOf(KeyEvent.KEYCODE_O, KeyEvent.KEYCODE_I, KeyEvent.KEYCODE_DEL)) {
            pressHardwareKey(key)
        }

        expectText("o")
        pressHardwareKey(KeyEvent.KEYCODE_Z, control)
        expectText("oi")
        pressHardwareKey(KeyEvent.KEYCODE_Z, control or KeyEvent.META_SHIFT_ON)
        expectText("o")
        pressHardwareKey(KeyEvent.KEYCODE_Z, control)
        expectText("oi")
        pressHardwareKey(KeyEvent.KEYCODE_Y, control)
        expectText("o")
        saveScreenshot("text-undone")
    }

    // A keyboard app may keep steps of its own, which take back one letter, so the field hears the keys of undo before it.
    @Test
    fun oneUndoTakesBackTheLettersTypedWithoutAPause() {
        device.executeShellCommand("input text hello")
        expectText("hello")
        pressHardwareKey(KeyEvent.KEYCODE_Z, KeyEvent.META_CTRL_ON)
        expectText("")
        pressHardwareKey(KeyEvent.KEYCODE_Y, KeyEvent.META_CTRL_ON)
        expectText("hello")
    }

    // The text area takes autocorrection, so a keyboard may compose the word there or commit each letter as it comes, and one undo takes the whole word back either way. The keyboard then starts over on the text that the undo leaves and never types the word again.
    @Test
    fun anUndoTakesBackAWordThatTheKeyboardOfTheSystemTyped() {
        device.pressBack()
        assertTrue("The keyboard stays open after the back button.", poll { !isKeyboardShown() })
        waitForRest()
        waitForDiary().click()
        waitForKeyboard()
        val before = labelOf(waitForDiary()) ?: ""

        typeWord("mar")
        expectDiary("The diary does not take the word.") { text -> text.length == before.length + 3 }
        pressHardwareKey(KeyEvent.KEYCODE_Z, KeyEvent.META_CTRL_ON)
        expectDiary("The undo does not take back the word that the keyboard typed.") { text -> text == before }
        type("n")
        expectDiary("The letter after the undo does not come alone.") { text -> text.length == before.length + 1 }
        saveScreenshot("word-undone")
    }

    @Test
    fun theKeyboardStaysOpenWhenTheFieldIsTappedAgain() {
        type("mar")
        expectText("mar")
        waitFor(FIELD).click()
        watchTheKeyboard("The keyboard closes when the field that edits is tapped again.")
        type("e")
        expectText("mare")
        saveScreenshot("keyboard-stays")
    }

    @Test
    fun theKeyboardComesBackAfterItHid() {
        type("ilha")
        expectText("ilha")

        // The back button hides the keyboard while the field goes on editing, and a tap on the field shows it again.
        device.pressBack()
        assertTrue("The keyboard stays open after the back button.", poll { !isKeyboardShown() })
        startTyping()
        type("s")
        expectText("ilhas")

        // The keyboard comes back with the app.
        goHome()
        returnToApp()
        waitForKeyboard()
        type("e")
        expectText("ilhase")
        saveScreenshot("keyboard-back")
    }

    // A field that takes the focus from the field that edits starts the keyboard once, on its own keyboard and text, as the next field of a form does, so the keyboard reads the field and types in the case it shows.
    @Test
    fun theKeyboardStartsOnceOnTheFieldThatTakesTheFocus() {
        val before = startInputs().maxOfOrNull { start -> start.first } ?: 0L
        waitFor(EMAIL).click()
        val email = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS
        assertTrue("The email field never edits.", poll { editorInputType() and (InputType.TYPE_MASK_CLASS or InputType.TYPE_MASK_VARIATION) == email })
        val starts = startInputs().filter { start -> start.first > before }.map { start -> start.second }
        assertEquals("The keyboard starts on the fields ${starts.joinToString { type -> "0x" + Integer.toHexString(type) }} after the tap on the email field.", 1, starts.size)
        assertEquals("The keyboard starts on another field than the email field.", email, starts.single() and (InputType.TYPE_MASK_CLASS or InputType.TYPE_MASK_VARIATION))
        type("mar")
        expectText("mar", EMAIL)
    }

    // The test project shows only landscape, so the device turns from one side of landscape to the other, which the app follows by the sensor.
    @Test
    fun theFieldKeepsItsTextAndItsFocusWhenTheDeviceTurns() {
        type("mar")
        expectText("mar")
        turnDevice((device.displayRotation + 2) % 4)
        watchTheKeyboard("The keyboard closes when the device turns.")
        expectText("mar")
        assumeKeyboardShowsAfterTurns()
        type("e")
        expectText("mare")
        saveScreenshot("text-turned")
    }

    @Test
    fun aFieldAsksForSuggestionsOnlyWithAutocorrection() {
        val field = editorInputType()
        assertEquals("The address field asks the keyboard for suggestions.", InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS, field and InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS)
        assertEquals("The address field asks the keyboard for corrections.", 0, field and InputType.TYPE_TEXT_FLAG_AUTO_CORRECT)

        device.pressBack()
        assertTrue("The keyboard stays open after the back button.", poll { !isKeyboardShown() })
        waitForRest()
        waitForDiary().click()
        waitForKeyboard()
        var area = 0
        assertTrue("The text area never edits with the keyboard of text areas.", poll {
            area = editorInputType()
            area and InputType.TYPE_TEXT_FLAG_MULTI_LINE != 0
        })
        assertEquals("The text area, which takes autocorrection, asks the keyboard for no suggestions.", 0, area and InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS)
        assertEquals("The text area, which takes autocorrection, asks the keyboard for no corrections.", InputType.TYPE_TEXT_FLAG_AUTO_CORRECT, area and InputType.TYPE_TEXT_FLAG_AUTO_CORRECT)
    }

    // The starts of the keyboard in the window of the app that the input method service remembers, each as its uptime and the input type of its field.
    private fun startInputs(): List<Pair<Long, Int>> {
        val report = device.executeShellCommand("dumpsys input_method")
        val starts = START_INPUT.findAll(report).filter { start -> start.groupValues[2] == identifier }
        return starts.map { start -> Pair(start.groupValues[1].toLong(), start.groupValues[3].toLong(16).toInt()) }.toList()
    }

    // The input type of the field that the keyboard edits, as the input method service of the system reports it.
    private fun editorInputType(): Int {
        val report = device.executeShellCommand("dumpsys input_method")
        val editor = Regex("curEditorInfo:\\s+inputType=0x([0-9a-fA-F]+)").find(report) ?: error("The input method service reports no field that the keyboard edits.")
        return editor.groupValues[1].toLong(16).toInt()
    }

    private fun pressHardwareKey(key: Int, held: Int = 0) {
        assertTrue("The system refused the key ${KeyEvent.keyCodeToString(key)}.", device.pressKeyCode(key, held))
    }

    // The keyboard that goes leaves the test sinking back over the next frames, so a tap waits for the fields to lie where a person sees them come to rest.
    private fun waitForRest() {
        assertTrue("The address field does not come back to its place after the keyboard hid.", poll { shownBounds(element(FIELD)) == rest })
    }

    private fun startTyping() {
        waitForRest()
        waitFor(FIELD).click()
        waitForKeyboard()
    }

    // Fails when the keyboard closes while the test watches it.
    private fun watchTheKeyboard(message: String) {
        val deadline = System.currentTimeMillis() + WATCH
        while (System.currentTimeMillis() < deadline) {
            assertTrue(message, isKeyboardShown())
            Thread.sleep(POLL)
        }
    }

    private fun waitForDiary(): UiObject2 = waitFor(Pattern.compile(Pattern.quote(DIARY) + ".*", Pattern.DOTALL))

    private fun expectDiary(message: String, matches: (String) -> Boolean) {
        var shown: String? = null
        val settled = poll {
            shown = labelOf(waitForDiary())
            matches(shown ?: "")
        }
        assertTrue("$message It shows \"$shown\". ${describeScreen()}", settled)
    }

    // Waits until the field with the label, the address field by default, shows the text.
    private fun expectText(text: String, label: String = FIELD) {
        var shown: String? = null
        val settled = poll {
            shown = labelOf(element(label))
            shown == text
        }
        assertTrue("The field \"$label\" shows \"$shown\" instead of \"$text\". ${describeScreen()}", settled)
    }
}
