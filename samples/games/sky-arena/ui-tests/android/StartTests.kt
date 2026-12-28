package com.haylen.app.uitests

import java.util.regex.Pattern
import org.junit.Test

// The way into the sky and out of it with a finger: a tap starts a flight against bots, the button in the corner asks before the pilot leaves, and the menu comes back.
class StartTests : HaylenUiTestCase() {
    @Test
    fun aPilotFliesAndComesBackToTheMenu() {
        tap("Training")
        waitFor(Pattern.compile("Rank \\d+, .*"))
        saveScreenshot("sky")

        tap("Leave the match")
        tap("Leave")
        waitFor("Fly now")
    }
}
