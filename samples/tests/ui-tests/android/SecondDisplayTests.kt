package com.haylen.app.uitests

import java.util.regex.Pattern
import org.junit.After
import org.junit.Assert.assertNull
import org.junit.Before
import org.junit.Test

// PLT-009: the scoreboard and the GUI take turns on a second display, where Android shows one presentation at a time, so each output takes over the window of the one that closes in the same frame. The display is an overlay of the developer options, which every device shows without hardware.
class SecondDisplayTests : TestProjectCase() {
    companion object {
        const val SETTING = "overlay_display_devices"
        const val DISPLAY = "1280x720/213"
        const val TURNS = 5
        // The status line of the scoreboard, and that of the GUI, which also counts the presses of its button.
        val SCOREBOARD: Pattern = Pattern.compile("The output is shown, 1280 by 720 pixels at [0-9.]+x\\.")
        val GUI: Pattern = Pattern.compile("The output is shown, 1280 by 720 pixels at [0-9.]+x\\. Its button was pressed 0 times\\.")
    }

    override val code = "PLT-009"

    private var before = ""

    @Before
    fun connectTheDisplay() {
        before = device.executeShellCommand("settings get global $SETTING").trim()
        device.executeShellCommand("settings put global $SETTING $DISPLAY")
    }

    @After
    fun disconnectTheDisplay() {
        val command = if (before == "null") "settings delete global $SETTING" else "settings put global $SETTING $before"
        device.executeShellCommand(command)
    }

    @Test
    fun anOutputTakesOverTheWindowOfTheOneThatCloses() {
        waitUntil("The second display does not show the scoreboard.") {
            tap("Open on the next display")
            poll(SETTLE_TIMEOUT) { element(SCOREBOARD) != null }
        }

        repeat(TURNS) {
            tap("Open a GUI on it")
            waitFor(GUI)
            tap("Open on the next display")
            waitFor(SCOREBOARD)
        }
        assertNull("The second display refused an output.", element("outputClosed unsupported"))
        saveScreenshot("second-display")
    }
}
