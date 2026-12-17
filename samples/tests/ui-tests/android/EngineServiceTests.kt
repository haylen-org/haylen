package com.haylen.app.uitests

import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.ServiceConnection
import android.os.Handler
import android.os.HandlerThread
import android.os.IBinder
import android.os.Message
import android.os.Messenger
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

// The service of the Native Demo plugin, which the test binds the way a car binds the service of an app, holds the engine, so the app runs "main.lua" without an activity, plays its sound and draws a fixed color on the display of the service, whose middle pixel the service reads. An activity that opens joins that engine, and once the activity closes and Android destroys it the engine and its voice go on, until a new activity joins the same engine again.
class EngineServiceTests : HaylenUiTestCase() {
    companion object {
        const val SERVICE = "com.haylen.plugins.nativedemo.NativeDemoEngineService"
        const val ASK_REPORT = 1
        const val CLOSE_ACTIVITY = 2
        const val REPORT_KEY = "report"
        const val COLOR_KEY = "color"
        // The color that the app clears the display of the service to, as "harness.windowless" draws it.
        const val COLOR = 0x2A9D8F
        // The largest difference of a channel, which the conversions of the color to the surface of the display may cause.
        const val TOLERANCE = 6
        // The time that the cursor of the looping voice needs to move by a clear amount.
        const val PLAYING_WAIT = 1_000L
    }

    override val startsApp = false

    @Test
    fun theServiceRunsTheAppWithoutAnActivityAndActivitiesJoinItsEngine() {
        val client = Client(instrumentation.context)
        try {
            client.bind(identifier)
            val started = expectReport(client, "The app runs without an activity") { report -> report.optString("reason") == "demoService" && !report.getBoolean("startedWithWindow") && !report.getBoolean("attached") && report.getInt("detachedEvents") == 0 && report.optString("output") == "shown" }
            val token = started.getString("token")
            expectPlaying(client, token, attached = false)
            expectColor(client)

            launchApp(emptyList())
            expectReport(client, "The activity joins the engine of the service") { report -> report.getString("token") == token && report.getBoolean("attached") && report.getInt("attachedEvents") >= 1 }

            client.closeActivity()
            expectReport(client, "The engine goes on once the activity is destroyed") { report -> report.getString("token") == token && !report.getBoolean("attached") && report.getInt("detachedEvents") >= 1 }
            expectPlaying(client, token, attached = false)

            launchApp(emptyList())
            expectReport(client, "A new activity joins the same engine") { report -> report.getString("token") == token && report.getBoolean("attached") && report.getInt("attachedEvents") >= 2 }
            expectPlaying(client, token, attached = true)
            saveScreenshot("activity-joined-again")
        } finally {
            client.close()
        }
    }

    // Waits until the report of the app passes the condition, and returns it.
    private fun expectReport(client: Client, description: String, condition: (JSONObject) -> Boolean): JSONObject {
        var report = JSONObject()
        val reached = poll {
            report = client.ask().first
            report.has("token") && condition(report)
        }
        assertTrue("$description. The last report reads $report.", reached)
        return report
    }

    // The output of the app plays: its voice is active and its cursor moves while the engine stays the same. The app writes its report in its frames, which a loaded device may hold back for longer than the wait, so the report after the wait is the first one that the app wrote once the wait ended.
    private fun expectPlaying(client: Client, token: String, attached: Boolean) {
        val before = client.ask().first
        Thread.sleep(PLAYING_WAIT)
        val waited = client.ask().first.getInt("sequence")
        val after = expectReport(client, "The app writes no report after the one numbered $waited") { report -> report.getInt("sequence") > waited }
        assertEquals("The engine changed while the voice played. The report reads $after.", token, after.getString("token"))
        assertEquals("The app has a window that it should not have, or lacks one. The report reads $after.", attached, after.getBoolean("attached"))
        assertEquals("The audio output does not run. The report reads $after.", "running", after.getString("audio"))
        assertTrue("The voice of the app stopped. The report reads $after.", after.getBoolean("playing"))
        assertTrue("The cursor of the voice did not move from ${before.getDouble("cursor")}. The report reads $after.", before.getDouble("cursor") != after.getDouble("cursor"))
    }

    // The middle pixel of the display of the service holds the color that the app draws.
    private fun expectColor(client: Client) {
        var color = ""
        val matched = poll {
            color = client.ask().second
            color.length == 7 && near(Integer.parseInt(color.substring(1), 16), COLOR)
        }
        assertTrue("The display of the service shows \"$color\" instead of the color of the app.", matched)
    }

    private fun near(color: Int, expected: Int): Boolean {
        for (shift in listOf(16, 8, 0)) {
            val difference = ((color shr shift) and 0xFF) - ((expected shr shift) and 0xFF)
            if (kotlin.math.abs(difference) > TOLERANCE) {
                return false
            }
        }
        return true
    }

    // The connection to the service, which asks it for the last report of the app and the color of its display through a messenger whose answers arrive on a thread of their own, and asks it to close the activity of the app.
    private inner class Client(private val context: Context) : ServiceConnection {
        private val replies = HandlerThread("engine-service-replies").apply { start() }
        private val answers = LinkedBlockingQueue<Pair<JSONObject, String>>()
        private val connected = LinkedBlockingQueue<Messenger>()
        private val replyTo = Messenger(Handler(replies.looper) { message -> receive(message) })
        private var service: Messenger? = null
        private var bound = false

        fun bind(app: String) {
            val intent = Intent().setComponent(ComponentName(app, SERVICE))
            assertTrue("The service of the Native Demo plugin does not bind.", context.bindService(intent, this, Context.BIND_AUTO_CREATE))
            bound = true
            service = connected.poll(TIMEOUT, TimeUnit.MILLISECONDS)
            assertTrue("The service of the Native Demo plugin does not connect.", service != null)
        }

        fun ask(): Pair<JSONObject, String> {
            val message = Message.obtain(null, ASK_REPORT)
            message.replyTo = replyTo
            service!!.send(message)
            val answer = answers.poll(TIMEOUT, TimeUnit.MILLISECONDS)
            assertTrue("The service of the Native Demo plugin does not answer.", answer != null)
            return answer!!
        }

        // The activity of the app closes, as the person closes it, and Android destroys it.
        fun closeActivity() {
            service!!.send(Message.obtain(null, CLOSE_ACTIVITY))
        }

        fun close() {
            if (bound) {
                context.unbindService(this)
            }
            replies.quitSafely()
        }

        override fun onServiceConnected(name: ComponentName, binder: IBinder) {
            connected.add(Messenger(binder))
        }

        override fun onServiceDisconnected(name: ComponentName) {}

        private fun receive(message: Message): Boolean {
            val report = message.data.getString(REPORT_KEY) ?: "{}"
            answers.add(Pair(JSONObject(report), message.data.getString(COLOR_KEY) ?: ""))
            return true
        }
    }
}
