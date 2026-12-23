package com.haylen.app.uitests

import org.junit.Test

// GUI-037: the back button undoes what a link opened, the sheet of a new post, the detail of a chat and then its tab, and a place over the list of places.
class RouteTests : TestProjectCase() {
    companion object {
        const val ROOT = "The places of the island."
    }

    override val code = "GUI-037"

    @Test
    fun backUndoesWhatALinkOpened() {
        tap("haylendemo://post")
        waitFor("A sheet that a link presented.")
        goBack()
        waitUntilGone("A sheet that a link presented.")

        tap("haylendemo://place/harbor?zoom=3")
        waitFor("Zoom 3, from the query of the link.")
        goBack()
        waitFor(ROOT)

        tap("haylendemo://chat/ana")
        waitFor("Chat with ana")
        saveScreenshot("routes-chat")
        goBack()
        waitUntilGone("Chat with ana")
        goBack()
        waitFor(ROOT)
        goBack()
        waitForList("GUI", "Interface")
    }
}
