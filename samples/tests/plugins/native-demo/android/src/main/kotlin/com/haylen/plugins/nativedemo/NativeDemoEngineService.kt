package com.haylen.plugins.nativedemo

import android.app.Service
import android.content.Intent
import android.graphics.PixelFormat
import android.media.ImageReader
import android.os.Bundle
import android.os.Handler
import android.os.HandlerThread
import android.os.IBinder
import android.os.Looper
import android.os.Message
import android.os.Messenger
import dev.haylen.plugin.HaylenDisplay
import dev.haylen.plugin.HaylenEngineHold
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

// A service that a client binds to, the way a car binds to the service of a navigation or media app, which holds the engine while it is bound, so the app runs without an activity, and shows the app on a display of the plugin whose surface an image reader reads, as a car display would show it. The client asks it through a messenger for the last report of the app and for the color in the middle of the display, and to close the activity of the app.
class NativeDemoEngineService : Service() {
    private val reading = HandlerThread("native-demo-display").apply { start() }
    private val messenger = Messenger(Handler(Looper.getMainLooper()) { message -> answer(message) })
    private var hold: HaylenEngineHold? = null
    private var reader: ImageReader? = null
    private var display: HaylenDisplay? = null

    @Volatile private var color = ""

    override fun onBind(intent: Intent): IBinder {
        val plugin = context ?: throw IllegalStateException("The Native Demo plugin did not load, so its service holds no engine.")
        hold = plugin.holdEngine(REASON)
        val surfaceReader = ImageReader.newInstance(WIDTH, HEIGHT, PixelFormat.RGBA_8888, 2)
        surfaceReader.setOnImageAvailableListener({ source -> source.acquireLatestImage()?.use { image -> color = middleColor(image) } }, Handler(reading.looper))
        reader = surfaceReader
        display = plugin.addDisplay(DISPLAY, "Service display", surfaceReader.surface, WIDTH, HEIGHT, resources.displayMetrics.density)
        return messenger.binder
    }

    // The display goes before its surface, and the hold last, so the app lets go of the surface while it still runs.
    override fun onUnbind(intent: Intent): Boolean {
        display?.remove()
        display = null
        reader?.close()
        reader = null
        hold?.release()
        hold = null
        return false
    }

    override fun onDestroy() {
        reading.quitSafely()
        super.onDestroy()
    }

    private fun answer(message: Message): Boolean {
        if (message.what == CLOSE_ACTIVITY) {
            context?.activity()?.finish()
            return true
        }
        if (message.what != ASK_REPORT) {
            return false
        }

        val reply = Message.obtain(null, ASK_REPORT)
        reply.data = Bundle().apply {
            putString(REPORT_KEY, report.toString())
            putString(COLOR_KEY, color)
        }
        message.replyTo.send(reply)
        return true
    }

    // The pixel in the middle of the image, as "#RRGGBB".
    private fun middleColor(image: android.media.Image): String {
        val plane = image.planes[0]
        val offset = (HEIGHT / 2) * plane.rowStride + (WIDTH / 2) * plane.pixelStride
        val buffer = plane.buffer
        val red = buffer.get(offset).toInt() and 0xFF
        val green = buffer.get(offset + 1).toInt() and 0xFF
        val blue = buffer.get(offset + 2).toInt() and 0xFF
        return String.format("#%02X%02X%02X", red, green, blue)
    }

    companion object {
        // The reason of the hold, which the app reads with `haylen.launchReason()`, and the name of the display, `native-demo.service` for the app.
        const val REASON = "demoService"
        const val DISPLAY = "service"
        const val WIDTH = 320
        const val HEIGHT = 180

        // The message that asks for the report, whose answer carries the report as JSON and the color of the display.
        const val ASK_REPORT = 1
        const val REPORT_KEY = "report"
        const val COLOR_KEY = "color"

        // The message that closes the activity of the app, as the person closes it.
        const val CLOSE_ACTIVITY = 2

        // The context of the plugin, which it hands over as it loads, and the last report of the app, which its method `engineReport` keeps.
        @Volatile var context: HaylenPluginContext? = null

        @Volatile var report = JSONObject()
    }
}
