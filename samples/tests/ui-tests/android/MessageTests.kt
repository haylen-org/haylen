package com.haylen.app.uitests

import org.junit.Test

// GUI-023: a message takes no back button, so back closes the alert under the message and then leaves the test.
class MessageTests : TestProjectCase() {
    companion object {
        const val STICKY = "This message stays until it is let go"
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
}
