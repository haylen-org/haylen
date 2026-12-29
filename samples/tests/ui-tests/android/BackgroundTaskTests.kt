package com.haylen.app.uitests

import java.util.regex.Pattern
import org.junit.Test

// The Native Demo plugin schedules a job of JobScheduler once the app launches with "--background-task", and the test runs that job while no process of the app runs, as Android runs it once its time comes: the job starts a background task, which starts the app without an activity and runs "source/background.lua", and the app that the test opens afterwards shows how the task ran and that the system heard its success.
class BackgroundTaskTests : HaylenUiTestCase() {
    companion object {
        const val JOB = 7301
    }

    override val launchArguments = listOf("--background-task")

    @Test
    fun theJobRunsTheBackgroundScriptAndTheSystemHearsItsFinish() {
        waitUntil("The Native Demo plugin schedules no job.") { !hasNoJob() }
        // The plugin schedules the job before the first screen shows, so the test waits for that screen before it leaves the app.
        waitForStart("Haylen Tests")
        goHome()
        // The system stops only a process that is in the background, which the app reaches a while after the home screen shows.
        waitUntil("The process of the app does not stop.") {
            device.executeShellCommand("am kill $identifier")
            device.executeShellCommand("pidof $identifier").isBlank()
        }
        device.executeShellCommand("cmd jobscheduler run -f $identifier $JOB")
        waitUntil("The job of the Native Demo plugin does not run to its end.") { hasNoJob() }

        launchApp(emptyList())
        waitFor(Pattern.compile("Background task demoRefresh: background\\.lua ran for backgroundTask, background\\.lua finished it, the system heard success\\."))
        saveScreenshot("background-task")
    }

    // Whether the system knows no job of the plugin, before the plugin scheduled it and once it ran to its end.
    private fun hasNoJob(): Boolean = device.executeShellCommand("cmd jobscheduler get-job-state $identifier $JOB").contains("unknown")
}
