package com.haylen.app.uitests

import org.junit.Test

// The back button of Android leaves a test for the list of its category, whose title shows.
class BackTests : TestProjectCase() {
    override val code = "PLG-015"

    @Test
    fun backLeavesTheTestForItsList() {
        goBack()
        waitForList("PLG", "Plugins")
        saveScreenshot("back")
    }
}
