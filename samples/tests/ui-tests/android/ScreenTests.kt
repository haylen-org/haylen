package com.haylen.app.uitests

import java.util.regex.Pattern
import org.junit.Test

// PLG-009: a screen of the plugin answers the call, covers the app, refuses a second screen, closes on a cancel and answers the app that starts again under it as "screenRestored". The launch arguments open the test again after the restart, as the person would.
class ScreenTests : TestProjectCase() {
    companion object {
        // The second after which the test restarts the app under the screen, with the time of a few frames.
        const val RESTART_DELAY = 2_000L
    }

    override val code = "PLG-009"

    @Test
    fun theScreenAnswersTheCallAndTheNextApp() {
        tap("Open the screen")
        tapButton("Confirm")
        expectCheck("The screen answers the call", containing = "The person confirmed")
        expectCheck("The app is covered while the screen shows")
        expectCheck("A second screen fails with \"busy\"")

        tap("Cancel after a second")
        expectCheck("A cancel closes the screen", containing = "The call failed with \"cancelled\"")

        // The app restarts a second after the screen covers it, from a timer that nothing outside the app shows, so the test answers the screen once that time passed.
        tap("Restart under it")
        waitFor(Pattern.compile("Decline", Pattern.CASE_INSENSITIVE))
        Thread.sleep(RESTART_DELAY)
        tapButton("Decline")
        expectCheck("The next app hears \"screenRestored\"", containing = "declined")
        expectCheck("The SwiftUI screen answers the call", "N/A")
        saveScreenshot("screen-answers")
    }
}
