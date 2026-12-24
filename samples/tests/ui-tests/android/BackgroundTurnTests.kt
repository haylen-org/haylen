package com.haylen.app.uitests

import org.junit.Assert.assertFalse
import org.junit.Test

// P3D-004: the test project, an app of landscape, comes back from the home screen twice with its 3D view running. Android takes the surface of the app away while it is in the background and gives it a new one as it comes back, and the home screen of a phone stands in portrait, so the display of a phone turns on every way there and back.
class BackgroundTurnTests : TestProjectCase() {
    companion object {
        const val ROUNDS = 2
        // The error screen shows in the first frames of the app that came back, so the test watches for it a few seconds.
        const val ERROR_TIMEOUT = 5_000L
    }

    override val code = "P3D-004"

    @Test
    fun theAppComesBackFromTheBackgroundWithItsView() {
        for (round in 1..ROUNDS) {
            goHome()
            returnToApp()
            waitFor(code)
            assertFalse("The app shows its error screen after it came back.", poll(ERROR_TIMEOUT) { element("Copy report") != null })
            saveScreenshot("back-$round")
        }

        // The accessibility tree outlives the frames that built it, while only an app that still runs its frames goes back to its list.
        goBack()
        waitForList("P3D", "Physics 3D")
    }
}
