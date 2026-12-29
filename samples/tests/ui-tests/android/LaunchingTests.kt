package com.haylen.app.uitests

import android.content.pm.PackageManager
import android.os.Build
import org.junit.Assume.assumeTrue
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
        waitFor("No press yet")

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

    // The remotes of many Android TVs have no play and pause, so a launcher lets a held back leave, while a press of it still belongs to the launched app. The back of a phone or a tablet is a gesture, which the app hears once it completes, so nobody holds it.
    @Test
    fun theHeldBackOfARemoteLeavesTheLaunchedAppWhenTheLauncherAsksForIt() {
        assumeTrue("Only an Android TV has a remote whose back button a person holds.", instrumentation.context.packageManager.hasSystemFeature(PackageManager.FEATURE_LEANBACK))
        assumeTrue("Android 13 reports only the release of back, so no hold of it reaches an app.", Build.VERSION.SDK_INT != Build.VERSION_CODES.TIRAMISU)
        tap("Launch it with the hold of Back")
        waitFor(LAUNCHED)
        waitFor("No press yet")

        device.executeShellCommand("input dpad keyevent KEYCODE_BACK")
        waitFor("Heard the escape key")
        waitFor(LAUNCHED)

        device.executeShellCommand("input dpad keyevent --duration 2500 KEYCODE_BACK")
        waitFor("Launch the small app")
        saveScreenshot("held-back-left")
    }
}
