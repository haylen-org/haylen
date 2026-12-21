package com.haylen.app.uitests

import java.util.regex.Pattern
import org.junit.Test

// The Native Demo plugin schedules a job of JobScheduler once the app launches with "--background-task", and the test runs that job while no process of the app runs, as Android runs it once its time comes: the job starts a background task, which starts the app without an activity and runs "source/background.lua", and the app that the test opens afterwards shows how the task ran and that the system heard its success.
class BackgroundTaskTests : HaylenUiTestCase() {
    companion object {
        const val JOB = 7301
        // The time that a process that Android stops in the background takes to go.
        const val STOP_TIMEOUT = 10_000L
    }

    override val launchArguments = listOf("--background-task")

    @Test
    fun theJobRunsTheBackgroundScriptAndTheSystemHearsItsFinish() {
        device.pressHome()
        device.executeShellCommand("am kill $identifier")
        waitUntil("The process of the app does not stop.", STOP_TIMEOUT) { device.executeShellCommand("pidof $identifier").isBlank() }
        device.executeShellCommand("cmd jobscheduler run -f $identifier $JOB")
        waitUntil("The job of the Native Demo plugin does not run to its end.") { device.executeShellCommand("cmd jobscheduler get-job-state $identifier $JOB").contains("unknown") }

        launchApp(emptyList())
        waitFor(Pattern.compile("Background task demoRefresh: background\\.lua ran for backgroundTask, background\\.lua finished it, the system heard success\\."))
        saveScreenshot("background-task")
    }
}
