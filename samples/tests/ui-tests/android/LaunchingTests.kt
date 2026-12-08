package com.haylen.uitests

import org.junit.Test

// PLT-007: a launched app hears every single press, the B of a gamepad and the back button of Android among them, and leaves for the test project only through the hold of the player.
class LaunchingTests : TestProjectCase() {
    companion object {
        const val LAUNCHED = "This app was launched by another app"
    }

    override val code = "PLT-007"

    @Test
    fun singlePressesStayInTheLaunchedAppAndTheHoldLeavesIt() {
        tap("Launch the small app")
        waitFor(LAUNCHED)
        device.waitForIdle(TIMEOUT)

        // Android turns a B of a gamepad that the app leaves unhandled into back, which would have ended the launched app before the back that follows, so the app hears that back only when it kept B.
        device.executeShellCommand("input gamepad keyevent KEYCODE_BUTTON_B")
        device.pressBack()
        waitFor("Heard the escape key")
        waitFor(LAUNCHED)
        saveScreenshot("single-presses-kept")

        device.executeShellCommand("input keyboard keyevent --duration 2500 KEYCODE_ESCAPE")
        waitFor("Launch the small app")
        saveScreenshot("hold-left")
    }
}
