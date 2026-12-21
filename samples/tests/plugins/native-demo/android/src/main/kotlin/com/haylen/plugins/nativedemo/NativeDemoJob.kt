package com.haylen.plugins.nativedemo

import android.app.job.JobInfo
import android.app.job.JobParameters
import android.app.job.JobScheduler
import android.app.job.JobService
import android.content.ComponentName
import android.content.Context
import dev.haylen.plugin.HaylenBackgroundTask
import dev.haylen.plugin.HaylenEmitOptions
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

// A job of JobScheduler that starts a background task of the engine, the way the `Worker` of a plugin of WorkManager does once Android runs its work: the app hears the task start, runs "source/background.lua" when no activity runs and finishes the task, which finishes the job and reaches the app as the retained event `backgroundTaskFinished`. Android stops a job once its time or its conditions end, which expires the task. The job waits a day before Android would run it by itself, so a test runs it at once with "cmd jobscheduler run".
class NativeDemoJob : JobService() {
    private var task: HaylenBackgroundTask? = null

    override fun onStartJob(parameters: JobParameters): Boolean {
        val plugin = context ?: throw IllegalStateException("The Native Demo plugin did not load, so its job starts no background task.")
        task = plugin.startBackgroundTask(NAME, SECONDS) { succeeded ->
            plugin.emit("backgroundTaskFinished", JSONObject().put("name", NAME).put("succeeded", succeeded), HaylenEmitOptions.RETAIN)
            jobFinished(parameters, false)
        }
        return true
    }

    override fun onStopJob(parameters: JobParameters): Boolean {
        task?.expire()
        task = null
        return false
    }

    companion object {
        const val ID = 7301
        const val NAME = "demoRefresh"

        // The seconds of the task, within the ten minutes that Android gives a job.
        const val SECONDS = 540.0
        const val LATENCY = 86_400_000L

        // The context of the plugin, which loads before Android runs the job in a process of its own.
        @Volatile var context: HaylenPluginContext? = null

        fun schedule(application: Context) {
            val job = JobInfo.Builder(ID, ComponentName(application, NativeDemoJob::class.java)).setMinimumLatency(LATENCY).build()
            application.getSystemService(JobScheduler::class.java).schedule(job)
        }
    }
}
