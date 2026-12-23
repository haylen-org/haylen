package com.haylen.app.uitests

import org.junit.Test

// GUI-010: the back button closes an open menu, an alert, a dialog and a popover one at a time, while an alert that asks for an answer stays.
class OverlayTests : TestProjectCase() {
    override val code = "GUI-010"

    @Test
    fun backClosesOneOverlayAtATime() {
        // The menu of the save slot opens by itself as the test starts.
        waitFor("Duplicate")
        goBack()
        waitUntilGone("Duplicate")

        tap("Delete the save")
        waitFor("Delete the save?")
        goBack()
        waitFor("The alert answered \"keep\".")

        tap("Open a dialog with a check box")
        waitFor("Also delete the cloud copy")
        goBack()
        waitUntilGone("Also delete the cloud copy")

        tap("Wind")
        waitFor("A popover holds any screen, such as these controls.")
        goBack()
        waitUntilGone("A popover holds any screen, such as these controls.")
        waitFor("Wind")
    }

    @Test
    fun backKeepsAnAlertThatAsksForAnAnswer() {
        waitFor("Duplicate")
        goBack()
        waitUntilGone("Duplicate")

        tap("Open an alert that must be answered")
        waitFor("Before you sail")
        goBack()
        device.waitForIdle(TIMEOUT)
        tap("Accept")
        waitFor("The alert answered \"accept\".")
        saveScreenshot("overlays-answered")
    }
}
