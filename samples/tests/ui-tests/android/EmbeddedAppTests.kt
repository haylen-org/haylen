package com.haylen.app.uitests

import android.view.KeyEvent
import org.junit.Test

// PLT-015: a tap on the view of the embedded app reaches the app and gives it the focus, a key of a keyboard then reaches the app, and the button of the project takes the focus back.
class EmbeddedAppTests : TestProjectCase() {
    companion object {
        // The view reads to screen readers as a play area named by the title of the app.
        const val VIEW = "Inside App"
    }

    override val code = "PLT-015"

    @Test
    fun theViewHandsTheAppItsTapsAndKeysWhileItHasTheFocus() {
        expectCheck("The app starts inside the view")
        tap(VIEW)
        expectCheck("A press on the view reaches the app")
        expectCheck("The app takes the focus")

        device.pressKeyCode(KeyEvent.KEYCODE_A)
        expectCheck("Keys reach the app", containing = "\"a\"")
        saveScreenshot("embedded-app-focused")

        tap("Give the focus back")
        expectCheck("The focus comes back to the project")
        saveScreenshot("embedded-app-left")
    }
}
