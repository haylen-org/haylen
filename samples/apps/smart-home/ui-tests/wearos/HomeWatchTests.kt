package com.haylen.app.uitests

import androidx.test.uiautomator.StaleObjectException
import java.util.regex.Pattern
import org.junit.Assert.assertNull
import org.junit.Test

// The Wear OS app of the plugin `home-watch` turns the lights of the living room on and off through the app of the phone, which does not run, so the first request wakes it in the background and its Lua changes the home.
class HomeWatchTests : HaylenUiTestCase() {
    companion object {
        const val LIGHTS = "Living room lights, "
        const val ASKING = "${LIGHTS}Asking the phone"
        // The first words of every sentence that the watch shows for a request that failed.
        val PROBLEM: Pattern = Pattern.compile("(The phone|No phone|The app of the phone) .*")
    }

    @Test
    fun aTapChangesTheHomeOfTheClosedAppOfThePhone() {
        var found: Boolean? = null
        waitUntil("The phone did not send the state of the home.") {
            found = isOn()
            found != null
        }
        val before = found!!

        // The switch follows the answer of the phone alone, so it changes only once the home did.
        tapLights()
        waitForLights(!before)
        assertNull("The watch shows a problem of the phone.", element(PROBLEM))
        saveScreenshot("home-watch")

        tapLights()
        waitForLights(before)
    }

    private fun tapLights() {
        tap(waitForStart(LIGHTS))
    }

    private fun waitForLights(on: Boolean) {
        waitUntil("The phone did not answer the switch.") { element(ASKING) == null && isOn() == on }
    }

    // Whether the lights are on, or null while the list draws them again.
    private fun isOn(): Boolean? = try {
        elementStartingWith(LIGHTS)?.isChecked
    } catch (stale: StaleObjectException) {
        null
    }
}
