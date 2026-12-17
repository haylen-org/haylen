package com.haylen.app.uitests

import android.os.Build
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test

// The activity relaunches, as it does when the system applies a new palette of colors to every app: the app shows its test after every relaunch while it starts, and a relaunch while it runs keeps its state, here the small app that PLT-007 launched.
class RelaunchTests : HaylenUiTestCase() {
    companion object {
        const val CODE = "PLT-007"
        const val LAUNCH = "Launch the small app"
        const val LAUNCHED = "This app was launched by another app"
        // The setting of the palette of the system, which System UI applies to every app as a theme overlay that relaunches their activities.
        const val PALETTE_SETTING = "theme_customization_overlay_packages"
        val PALETTES = listOf("FF1E88E5", "FF43A047", "FFE53935", "FFFDD835")
        // The palette reaches the activities one to two seconds after the setting changes, so starting the app these times after each change lands the relaunch at different moments of its start.
        val LEADS = listOf(1_500L, 1_000L, 500L, 0L)
        const val ROUNDS = 8
        // The entries of the events log of the system for an activity that relaunches, resumed or not, and for the activity of the engine that resumes.
        val RELAUNCH = Regex("wm_relaunch(_resume)?_activity")
        val RESUME = Regex("wm_on_resume_called: \\[\\d+,dev\\.haylen\\.HaylenActivity,")
    }

    override val startsApp = false

    @Test
    fun theAppShowsItsTestAfterEveryRelaunchWhileItStarts() {
        assumeTrue("The palette of the system exists from Android 12, so an earlier version never relaunches the app for it.", Build.VERSION.SDK_INT >= Build.VERSION_CODES.S)
        val saved = device.executeShellCommand("settings get secure $PALETTE_SETTING").trim()
        val start = System.currentTimeMillis()
        try {
            for (round in 0 until ROUNDS) {
                device.executeShellCommand("am force-stop $identifier")
                setPalette(PALETTES[round % PALETTES.size])
                Thread.sleep(LEADS[round % LEADS.size])
                launchApp(listOf("--test", CODE))
                waitFor(CODE)
            }

            // The palette of the last round may relaunch the activity at any moment from here, so the test keeps no node or window of it.
            assertTrue("The palette of the system relaunched the app in no round, so the test did not relaunch it while it started.", countRelaunchesSince(start) > 0)
        } finally {
            restorePalette(saved)
        }
    }

    @Test
    fun theAppKeepsItsStateWhenTheActivityRelaunches() {
        assumeTrue("The palette of the system exists from Android 12, so an earlier version never relaunches the app for it.", Build.VERSION.SDK_INT >= Build.VERSION_CODES.S)
        launchApp(listOf("--test", CODE))
        tap(LAUNCH)
        waitFor(LAUNCHED)

        val saved = device.executeShellCommand("settings get secure $PALETTE_SETTING").trim()
        val start = System.currentTimeMillis()
        try {
            setPalette(PALETTES.first { !saved.contains(it) })
            waitUntil("The activity of the app does not relaunch after the palette of the system changed.") { countRelaunchesSince(start) > 0 }
            waitUntil("The activity that the palette relaunched does not resume.") { countSince(start) { RESUME.containsMatchIn(it) } > 0 }
            waitFor(LAUNCHED)
            assertNull("The app started again when its activity relaunched, so it lost the small app it had launched.", element(LAUNCH))
            saveScreenshot("relaunch-kept-state")
        } finally {
            restorePalette(saved)
        }
    }

    // The shell of the runner splits a command at its spaces, so the value of the setting holds none.
    private fun setPalette(color: String) {
        val value = "{\"android.theme.customization.system_palette\":\"$color\",\"android.theme.customization.theme_style\":\"TONAL_SPOT\"}"
        device.executeShellCommand("settings put secure $PALETTE_SETTING $value")
    }

    private fun restorePalette(saved: String) {
        if (saved == "null") {
            device.executeShellCommand("settings delete secure $PALETTE_SETTING")
        } else {
            device.executeShellCommand("settings put secure $PALETTE_SETTING $saved")
        }
    }

    private fun countRelaunchesSince(time: Long): Int = countSince(time) { RELAUNCH.containsMatchIn(it) && it.contains(identifier) }

    // The entries of the events log since the time, in milliseconds of the clock of the device, which the log reads as seconds since the epoch.
    private fun countSince(time: Long, picks: (String) -> Boolean): Int {
        val since = "%d.%03d".format(time / 1_000, time % 1_000)
        val events = device.executeShellCommand("logcat -d -b events -T $since")
        return events.lines().count(picks)
    }
}
