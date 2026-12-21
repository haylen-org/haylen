package com.haylen.app.uitests

import java.util.regex.Pattern
import org.junit.Test

// The back button of Android leaves a test for the list of its category, whose title shows.
class BackTests : TestProjectCase() {
    override val code = "PLG-015"

    @Test
    fun backLeavesTheTestForItsList() {
        // The activity takes back once the app asked for it, which reaches the main thread after the first frames, so the press waits until the screen settled.
        device.waitForIdle(TIMEOUT)
        device.pressBack()
        waitFor(Pattern.compile("PLG\\s+Plugins,.*", Pattern.DOTALL))
        saveScreenshot("back")
    }
}
