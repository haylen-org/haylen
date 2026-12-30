package com.haylen.app.uitests

import android.os.Build
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test

// The activity relaunches, as it does when the system applies a new palette of colors to every app: the app shows its test after every relaunch while it starts, and a relaunch while it runs keeps its state, here the small app that PLT-007 launched, and what the app asked of the window, here the status bar that SAF-005 shows while "haylen.json" hides it.
class RelaunchTests : HaylenUiTestCase() {
    companion object {
        const val CODE = "PLT-007"
        const val LAUNCH = "Launch the small app"
        const val LAUNCHED = "This app was launched by another app"
        const val STATUS_BAR_CODE = "SAF-005"
        const val STATUS_BAR_SHOWN = "The status bar is shown with light content over the %s color, and the safe area starts "
        const val NO_STATUS_BAR = " starts 0 units "
        const val PAPER = "Paper"
        // The setting of the palette of the system, which System UI applies to every app as a theme overlay that relaunches their activities.
        const val PALETTE_SETTING = "theme_customization_overlay_packages"
        val PALETTES = listOf("FF1E88E5", "FF43A047", "FFE53935", "FFFDD835")
        // The milliseconds from the start of the app to the change of the palette, below 0 for a change before it. The palette reaches the activities half a second to two seconds after the setting changes, and the activity starts later on a slow machine, so these times land the relaunch at different moments of the start on any machine.
        val CHANGES = listOf(-1_500L, -1_000L, -500L, 0L, 500L, 1_000L, 1_500L, 2_000L)
        const val LAUNCH_ROUNDS = 6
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
            for ((round, change) in CHANGES.withIndex()) {
                val palette = PALETTES[round % PALETTES.size]
                device.executeShellCommand("am force-stop $identifier")
                if (change <= 0L) {
                    setPalette(palette)
                    Thread.sleep(-change)
                    startApp(listOf("--test", CODE))
                } else {
                    startApp(listOf("--test", CODE))
                    Thread.sleep(change)
                    setPalette(palette)
                }

                waitForApp()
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

    @Test
    fun theStatusBarStaysWhenTheActivityRelaunches() {
        assumeTrue("The palette of the system exists from Android 12, so an earlier version never relaunches the app for it.", Build.VERSION.SDK_INT >= Build.VERSION_CODES.S)
        launchApp(listOf("--test", STATUS_BAR_CODE))
        waitForStatusBar("night")

        val saved = device.executeShellCommand("settings get secure $PALETTE_SETTING").trim()
        val start = System.currentTimeMillis()
        try {
            setPalette(PALETTES.first { !saved.contains(it) })
            waitUntil("The activity of the app does not relaunch after the palette of the system changed.") { countRelaunchesSince(start) > 0 }
            waitUntil("The activity that the palette relaunched does not resume.") { countSince(start) { RESUME.containsMatchIn(it) } > 0 }
            // Another color behind the bar makes the app read the safe area of the relaunched window, which the line that the app wrote before the relaunch cannot stand for.
            tap(PAPER)
            waitForStatusBar("paper")
        } finally {
            restorePalette(saved)
        }
    }

    // The middle launch may end before its window came, while the first one still holds its own, so the last one starts beside a window that goes.
    @Test
    fun theLastOfTwoLaunchesAtOnceShowsItsTest() {
        repeat(LAUNCH_ROUNDS) {
            launchApp(listOf("--test", STATUS_BAR_CODE))
            waitFor(STATUS_BAR_CODE)
            launchApp(listOf("--test", STATUS_BAR_CODE))
            launchApp(listOf("--test", CODE))
            waitFor(CODE)
        }
    }

    // The safe area starts below the status bar only while the window shows it.
    private fun waitForStatusBar(color: String) {
        waitUntil("The window does not show the status bar that the app shows over the $color color.") {
            labelOf(elementStartingWith(STATUS_BAR_SHOWN.format(color)))?.contains(NO_STATUS_BAR) == false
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

    private fun countSince(time: Long, picks: (String) -> Boolean): Int = logSince(time, "events").count(picks)
}
