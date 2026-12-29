package com.haylen.app.uitests

import android.os.Build
import android.os.SystemClock
import android.view.InputDevice
import android.view.MotionEvent
import org.junit.Assert.assertTrue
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
        const val SWIPE_MILLIS = 150L
        const val SWIPE_STEPS = 10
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
        swipeFromTheTop()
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

    // Swipes with events that carry their own times, so the swipe is as fast on a machine under load as on a quick one.
    private fun swipeFromTheTop() {
        val start = SystemClock.uptimeMillis() - SWIPE_MILLIS
        val x = device.displayWidth / 2f
        for (step in 0..SWIPE_STEPS) {
            val action = if (step == 0) MotionEvent.ACTION_DOWN else if (step == SWIPE_STEPS) MotionEvent.ACTION_UP else MotionEvent.ACTION_MOVE
            val event = MotionEvent.obtain(start, start + SWIPE_MILLIS * step / SWIPE_STEPS, action, x, device.displayHeight / 3f * step / SWIPE_STEPS, 0)
            event.source = InputDevice.SOURCE_TOUCHSCREEN
            val injected = instrumentation.uiAutomation.injectInputEvent(event, false)
            event.recycle()
            assertTrue("The system refused step $step of the swipe.", injected)
        }
    }

    private fun waitForBar(visible: Boolean) {
        waitUntil("The navigation bar does not ${if (visible) "show" else "hide"}.") { readBar() == visible }
    }

    private fun readBar(): Boolean? = BAR_STATE.find(device.executeShellCommand("dumpsys window displays"))?.groupValues?.get(2)?.toBoolean()
}
