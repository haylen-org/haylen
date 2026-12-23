package com.haylen.app.uitests

import java.util.regex.Pattern
import org.junit.Test

// GUI-023: a message takes no back button, so back closes the alert under the message and then leaves the test, and the action of a snackbar answers a tap.
class MessageTests : TestProjectCase() {
    companion object {
        const val STICKY = "This message stays until it is let go"
        val TOASTS: Pattern = Pattern.compile(".*(Wood stored in the camp|A storm comes at dusk).*", Pattern.DOTALL)
    }

    override val code = "GUI-023"

    @Test
    fun backPassesAMessageAndClosesTheAlertUnderIt() {
        tap("One that stays")
        waitFor(STICKY)
        tap("Open the alert")
        waitFor("Set sail now?")

        goBack()
        waitFor("The alert answered \"wait\".")
        waitFor(STICKY)
        saveScreenshot("messages-alert-closed")
        goBack()
        waitForList("GUI", "Interface")
    }

    @Test
    fun theActionOfASnackbarLetsItGo() {
        // The two toasts that the test opens with leave after eight seconds, so their lines never take the place of the line of the snackbar.
        waitUntil("The toasts that the test opens with stay.") { element(TOASTS) == null }
        tap("Delete the map")
        tap("Undo")
        waitFor("Message 3 left, action.")
        waitUntilGone("Undo")
    }
}
