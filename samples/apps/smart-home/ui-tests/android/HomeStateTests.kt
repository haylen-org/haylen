package com.haylen.app.uitests

import org.junit.Test

// The home stays as the person left it once the app ends, since the watch may start the app again without an activity at any time.
class HomeStateTests : HaylenUiTestCase() {
    override val launchArguments = listOf("--fresh-home")

    @Test
    fun theHomeStaysAsThePersonLeftItWhenTheAppStartsAgain() {
        tap("Security")
        waitFor("2 of 3 locked")
        tap("Front door locked")
        waitFor("1 of 3 locked")

        // The app writes the home when it goes to the background, and Android kills only a process that finished its work there.
        goHome()
        waitUntil("The process of the app does not end in the background.") {
            device.executeShellCommand("am kill $identifier")
            device.executeShellCommand("pidof $identifier").isBlank()
        }

        launchApp(emptyList())
        tap("Security")
        waitFor("1 of 3 locked")
    }
}
