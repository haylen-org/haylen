package com.haylen.app.uitests

import android.os.Build
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Test

// SAF-006: the app takes the whole screen until it shows the navigation bar, and the bar hides again by itself after a swipe from the edge, after the keyboard and after another app.
class NavigationBarTests : TestProjectCase() {
    companion object {
        const val SWITCH = "Navigation bar of Android"
        const val FORM_CODE = "TXT-020"
        const val FIELD = "The tide comes in twice a day"
        // Android takes a swipe from an edge for one that shows the bars only when its events lie within half a second.
        const val SWIPE_MILLISECONDS = 150
        // The state of the navigation bar in the report of the window manager, "dumpsys window displays", which names its source of insets "ITYPE_NAVIGATION_BAR" up to Android 13 and "navigationBars" from Android 14.
        val BAR_STATE = Regex("InsetsSource .*type=(ITYPE_NAVIGATION_BAR|navigationBars) .*visible=(true|false)")
    }

    override val code = "SAF-006"

    @Before
    fun requireTheBar() {
        assumeTrue("The window manager reports the state of the system bars from Android 11.", Build.VERSION.SDK_INT >= Build.VERSION_CODES.R)
        assumeTrue("This device has no navigation bar.", readBar() != null)
    }

    @Test
    fun theBarShowsOnlyWhileTheAppShowsIt() {
        waitForBar(false)
        saveScreenshot("navigation-bar-hidden")
        tap(SWITCH)
        waitForBar(true)
        tap(SWITCH)
        waitForBar(false)
    }

    @Test
    fun aSwipeFromTheEdgeShowsTheBarForAMoment() {
        waitForBar(false)
        swipe(device.displayWidth / 2, 0, device.displayWidth / 2, device.displayHeight / 3, SWIPE_MILLISECONDS)
        waitForBar(true)
        waitForBar(false)
    }

    @Test
    fun theBarHidesAgainAfterTheKeyboardAndAnotherApp() {
        launchApp(listOf("--test", FORM_CODE))
        waitFor(FIELD).click()
        waitForKeyboard()
        device.pressBack()
        waitUntil("The keyboard stays after back.") { !isKeyboardShown() }
        waitForBar(false)

        goHome()
        waitForBar(true)
        returnToApp()
        waitForBar(false)
    }

    private fun waitForBar(visible: Boolean) {
        waitUntil("The navigation bar does not ${if (visible) "show" else "hide"}.") { readBar() == visible }
    }

    private fun readBar(): Boolean? = BAR_STATE.find(device.executeShellCommand("dumpsys window displays"))?.groupValues?.get(2)?.toBoolean()
}
