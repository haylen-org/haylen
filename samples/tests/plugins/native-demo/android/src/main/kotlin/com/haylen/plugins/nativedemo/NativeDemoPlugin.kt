package com.haylen.plugins.nativedemo

import android.Manifest
import android.content.ActivityNotFoundException
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.net.Uri
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.provider.OpenableColumns
import android.util.Log
import androidx.activity.result.ActivityResultLauncher
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import com.haylen.plugins.nativebase.NativeBase
import com.varn.VarnDataView
import dev.haylen.plugin.HaylenAudioStream
import dev.haylen.plugin.HaylenEmitOptions
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenHandlerOptions
import dev.haylen.plugin.HaylenPlacement
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import dev.haylen.plugin.HaylenReply
import dev.haylen.plugin.HaylenRequirements
import dev.haylen.plugin.HaylenScreen
import dev.haylen.plugin.HaylenVideoStream
import org.json.JSONObject
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.util.UUID

// Native part of the Native Demo plugin on Android, built on the views, dialogs and intents of the platform alone, with the simulations of SDKs in `NativeDemoDevice` and `NativeDemoStore`. The `haylen` library creates it from the class that `haylen-plugins.json` names and loads it when the app process starts.
class NativeDemoPlugin : HaylenPlugin() {
    private lateinit var context: HaylenPluginContext
    private val mainThread = Handler(Looper.getMainLooper())
    private var ticker: Runnable? = null
    private var ticks = 0
    private var bursts: Runnable? = null
    private var banner: NativeDemoBanner? = null
    private var bannerState = JSONObject()
    private var bannerTaps = 0
    private var picker: ActivityResultLauncher<Array<String>>? = null
    private var picking: HaylenReply? = null
    private lateinit var access: NativeDemoAccess
    private lateinit var device: NativeDemoDevice
    private var video: NativeDemoVideo? = null
    private var tone: NativeDemoTone? = null
    private var lastError: JSONObject? = null

    override fun start(context: HaylenPluginContext) {
        this.context = context
        access = NativeDemoAccess(context)
        access.register()
        device = NativeDemoDevice(context, access)
        device.register()
        NativeDemoStore(context).register()
        registerCalls()
        registerBytes()
        registerEvents()
        registerStreams()
        registerBanner()
        registerScreens()
        registerNotifications()
        registerRequirements()
        registerDependency()
        registerEngineService()
        NativeDemoViews.add(context)

        // The process goes on when an app stops, so the plugin ends what that app started.
        context.on("appStopping") { stopWork() }
        // The error screen of the app shows this error. The plugin keeps it and hands it to the next app when that app sends `start`.
        context.on("appErrorRaised") { fields ->
            lastError = JSONObject().put("message", fields.optString("message")).put("file", fields.optString("file")).put("line", fields.optInt("line")).put("language", LANGUAGE)
        }
        context.emit("loaded", JSONObject().put("language", LANGUAGE).put("platform", "android"), HaylenEmitOptions.RETAIN)
    }

    private fun registerCalls() {
        context.addHandler("echo") { params, reply ->
            reply.success(JSONObject().put("echo", (params as JSONObject).opt("value")).put("thread", threadName()).put("language", LANGUAGE))
        }

        // Handlers registered with the `BACKGROUND` threading share one background thread of the `haylen` library.
        context.addHandler("compute", HaylenHandlerOptions.BACKGROUND) { params, reply ->
            val primes = countPrimes((params as JSONObject).getInt("limit"))
            reply.success(JSONObject().put("primes", primes).put("thread", threadName()).put("detail", "the thread \"" + Thread.currentThread().name + "\"").put("language", LANGUAGE))
        }

        context.addHandler("fail") { _, reply ->
            reply.failure("The native demo failed on purpose.", "demoFailure", JSONObject().put("reason", "requested").put("language", LANGUAGE))
        }

        // The call never answers by itself, so only a cancel or a timeout of the app ends it, and the plugin tells the app that it heard it.
        context.addHandler("wait") { params, reply ->
            val token = (params as JSONObject).getInt("token")
            reply.onCancel { context.emit("waitCancelled", JSONObject().put("token", token).put("language", LANGUAGE)) }
        }

        context.addHandler("parameters") { _, reply -> reply.success(context.parameters()) }

        // Every app that loads the Lua API sends `start`, and the plugin hands it the error that stopped the app before it in the process.
        context.addHandler("start") { _, reply ->
            lastError?.let { context.emit("lastError", it, HaylenEmitOptions.RETAIN) }
            lastError = null
            reply.success(null)
        }
    }

    private fun stopWork() {
        stopTicking()
        stopBursts()
        video?.stop()
        video = null
        tone?.stop()
        tone = null
        banner?.remove()
        banner = null
        device.stop()
    }

    // The bytes of the app arrive as a `ByteArray` in the parameters, and a `ByteArray` in the answer crosses back as bytes.
    private fun registerBytes() {
        context.addHandler("echoBytes") { params, reply ->
            val data = (params as JSONObject).opt("data") as? ByteArray ?: throw HaylenFailure("The method \"echoBytes\" needs bytes.", "invalidParams", null)
            reply.success(JSONObject().put("data", data).put("size", data.size).put("thread", threadName()).put("language", LANGUAGE))
        }

        // The frame goes out in a data view whose memory the app uploads into a texture in place, and the view of Kotlin closes once the engine took its own reference from the reply.
        context.addHandler("captureFrame", HaylenHandlerOptions.BACKGROUND) { params, reply ->
            val width = (params as JSONObject).optInt("width")
            val height = params.optInt("height")
            if (width !in 1..2048 || height !in 1..2048) {
                throw HaylenFailure("The method \"captureFrame\" needs a width and a height from 1 to 2048.", "invalidParams", null)
            }
            val index = synchronized(this) { ++frames }
            VarnDataView.allocate(width.toLong() * height * 4).use { frame ->
                fillFrame(frame.buffer(), width, height, index)
                reply.success(JSONObject().put("frame", frame).put("width", width).put("height", height).put("index", index).put("language", LANGUAGE))
            }
        }

        // The view of the app arrives as a VarnDataView over the same memory, which Kotlin reads and marks in place through a direct buffer.
        context.addHandler("checksumView", HaylenHandlerOptions.BACKGROUND) { params, reply ->
            val view = (params as JSONObject).opt("view") as? VarnDataView ?: throw HaylenFailure("The method \"checksumView\" needs a data view.", "invalidParams", null)
            val bytes = view.buffer()
            var checksum = 0L
            while (bytes.hasRemaining()) {
                checksum = (checksum + (bytes.get().toInt() and 0xFF)) and 0xFFFFFFFFL
            }
            val mark = "NATIVE".toByteArray()
            if (bytes.capacity() >= mark.size) {
                bytes.rewind()
                bytes.put(mark)
            }
            reply.success(JSONObject().put("checksum", checksum).put("size", bytes.capacity()).put("mark", "NATIVE").put("language", LANGUAGE))
        }

        context.addHandler("generatedImage", HaylenHandlerOptions.BACKGROUND) { params, reply ->
            val width = (params as JSONObject).optInt("width")
            val height = params.optInt("height")
            if (width !in 1..2048 || height !in 1..2048) {
                throw HaylenFailure("The method \"generatedImage\" needs a width and a height from 1 to 2048.", "invalidParams", null)
            }
            reply.success(JSONObject().put("png", drawPicture(width, height)).put("width", width).put("height", height).put("drawnWith", "an Android Bitmap and Canvas").put("language", LANGUAGE))
        }
    }

    private fun registerEvents() {
        context.addHandler("burst") { params, reply ->
            val count = (params as JSONObject).getInt("count")
            val ticks = params.getInt("ticks")
            startBursts(count, ticks)
            reply.success(JSONObject().put("count", count).put("ticks", ticks).put("language", LANGUAGE))
        }

        context.addHandler("ticks") { params, reply ->
            val enabled = (params as JSONObject).getBoolean("enabled")
            val interval = params.getDouble("interval")
            stopTicking()
            if (enabled) {
                ticks = 0
                val delay = (interval * 1000).toLong()
                val tick = object : Runnable {
                    override fun run() {
                        ticks += 1
                        context.emit("tick", JSONObject().put("count", ticks).put("thread", threadName()).put("language", LANGUAGE))
                        mainThread.postDelayed(this, delay)
                    }
                }
                ticker = tick
                mainThread.postDelayed(tick, delay)
            }
            reply.success(JSONObject().put("enabled", enabled).put("interval", interval))
        }
    }

    private fun stopTicking() {
        ticker?.let { mainThread.removeCallbacks(it) }
        ticker = null
    }

    // Sends `count` batched events 30 times per second for `ticks` ticks, which reach the app as one list per frame, and then `burstDone`.
    private fun startBursts(count: Int, ticks: Int) {
        stopBursts()
        var tick = 0
        val burst = object : Runnable {
            override fun run() {
                for (index in 0 until count) {
                    context.emit("burst", JSONObject().put("tick", tick).put("index", index).put("language", LANGUAGE), HaylenEmitOptions.BATCHED)
                }
                tick += 1
                if (tick < ticks) {
                    mainThread.postDelayed(this, 1000L / 30)
                } else {
                    bursts = null
                    context.emit("burstDone", JSONObject().put("events", count * ticks).put("ticks", ticks).put("language", LANGUAGE))
                }
            }
        }
        bursts = burst
        mainThread.post(burst)
    }

    private fun stopBursts() {
        bursts?.let { mainThread.removeCallbacks(it) }
        bursts = null
    }

    // The picture pushes RGBA hardware buffers or bitmaps into the video stream `island` and the tone pushes floats into the audio stream `tone`, each from a thread of its own, which the app reads through `handle:videoStream` and `handle:audioStream`.
    private fun registerStreams() {
        context.addHandler("startVideo") { _, reply ->
            val stream = context.openVideoStream("island", HaylenVideoStream.Options(HaylenVideoStream.Format.RGBA8, NativeDemoVideo.WIDTH, NativeDemoVideo.HEIGHT))
            video?.stop()
            video = NativeDemoVideo(stream)
            reply.success(JSONObject().put("width", NativeDemoVideo.WIDTH).put("height", NativeDemoVideo.HEIGHT).put("fps", NativeDemoVideo.FPS).put("format", "RGBA").put("thread", "a HandlerThread").put("buffers", NativeDemoVideo.buffers).put("language", LANGUAGE))
        }

        context.addHandler("stopVideo") { _, reply ->
            video?.stop()
            video = null
            reply.success(null)
        }

        context.addHandler("startTone") { params, reply ->
            val stream = context.openAudioStream("tone", HaylenAudioStream.Options(NativeDemoTone.SAMPLE_RATE, 1, HaylenAudioStream.Format.FLOAT32, NativeDemoTone.SAMPLE_RATE))
            val frequency = (params as? JSONObject)?.optDouble("frequency", 440.0) ?: 440.0
            tone?.stop()
            tone = NativeDemoTone(frequency, stream)
            reply.success(JSONObject().put("frequency", frequency).put("sampleRate", NativeDemoTone.SAMPLE_RATE).put("channels", 1).put("format", "float32").put("language", LANGUAGE))
        }

        context.addHandler("stopTone") { _, reply ->
            tone?.stop()
            tone = null
            reply.success(null)
        }

        // The virtual controller of GameController exists only on iPhones and iPads, while Android reads the gamepads that connect to the device.
        for (method in listOf("showVirtualController", "hideVirtualController")) {
            context.addHandler(method) { _, reply ->
                reply.failure("Only iPhones and iPads with iOS 17 or later connect the virtual controller of GameController.", "unsupported", null)
            }
        }
    }

    private fun registerBanner() {
        context.addHandler("showBanner") { params, reply ->
            val json = params as JSONObject
            val anchor = when (json.getString("anchor")) {
                "top" -> HaylenPlacement.Anchor.TOP
                "bottom" -> HaylenPlacement.Anchor.BOTTOM
                else -> throw HaylenFailure("The anchor of the banner is \"top\" or \"bottom\", not \"${json.getString("anchor")}\".", "invalidAnchor", null)
            }
            val placement = HaylenPlacement(anchor)
            placement.reserve = json.getBoolean("reserve")
            placement.widthDp = NativeDemoBanner.WIDTH_DP
            placement.heightDp = NativeDemoBanner.HEIGHT_DP
            val activity = context.activity() ?: throw HaylenFailure("The app has no activity yet.", "noWindow", null)
            val current = banner
            if (current == null) {
                banner = NativeDemoBanner(activity, context.parameters().getString("greeting"), bannerColor(), context.overlay(), placement) {
                    bannerTaps += 1
                    context.emit("bannerTapped", JSONObject().put("count", bannerTaps).put("language", LANGUAGE))
                }
            } else {
                current.place(placement)
            }
            bannerState = JSONObject().put("anchor", json.getString("anchor")).put("reserve", placement.reserve).put("visible", banner!!.isVisible)
            reply.success(bannerState)
        }

        context.addHandler("setBannerVisible") { params, reply ->
            val current = banner ?: throw HaylenFailure("No banner shows. Call \"showBanner\" first.", "noBanner", null)
            current.isVisible = (params as JSONObject).getBoolean("visible")
            bannerState.put("visible", current.isVisible)
            reply.success(bannerState)
        }

        context.addHandler("removeBanner") { _, reply ->
            banner?.remove()
            banner = null
            reply.success(null)
        }
    }

    // The native screen covers the app while it shows, so the app stands still and stays silent until Close ends the cover. The document picker is an activity of its own, which pauses the app the usual way and answers through the Activity Result API.
    private fun registerScreens() {
        context.addHandler("showScreen") { params, reply ->
            val activity = context.activity() ?: throw HaylenFailure("The app has no activity yet.", "noWindow", null)
            val title = (params as JSONObject).optString("title", "Native screen")
            val color = bannerColor()
            val started = SystemClock.elapsedRealtime()
            val cover = context.coverApp()
            NativeDemoScreen(activity, title, color) {
                cover.release()
                reply.success(JSONObject().put("seconds", (SystemClock.elapsedRealtime() - started) / 1000.0))
            }.show()
        }

        // The confirm screen of the plugin, an AndroidX activity of its own that the activity of the app starts through the Activity Result API under the key `haylen.native-demo.confirm`. The engine covers the app before the screen shows and until it ends, the Back button ends it with the code `cancelled`, and a screen that the process ended under reaches the next app as `screenRestored`.
        context.addScreen("confirm", NativeDemoConfirm(), HaylenScreen.Input { params -> (params as JSONObject).put("color", bannerColor()) }, HaylenScreen.Output { confirmed -> JSONObject().put("confirmed", confirmed).put("via", "an AndroidX activity").put("language", LANGUAGE) })

        context.addHandler("pickFile") { _, reply ->
            val launcher = picker ?: throw HaylenFailure("The app has no activity yet.", "noWindow", null)
            try {
                launcher.launch(arrayOf("*/*"))
                picking = reply
            } catch (missing: ActivityNotFoundException) {
                reply.failure("No app on this device picks documents.", "unsupported", null)
            }
        }
    }

    // The notification comes after its seconds through an alarm, whether the app runs, waits in the background or was closed, once the person allowed the notifications of the app through the screen `notificationsPermission`.
    private fun registerNotifications() {
        context.addHandler("notify") { params, reply ->
            val json = params as JSONObject
            access.checkPermission("notifications")
            val identifier = NOTIFICATION_PREFIX + UUID.randomUUID()
            val seconds = json.getDouble("seconds")
            NativeDemoNotifier.schedule(context.application(), identifier, json.getString("title"), json.getString("body"), seconds)
            reply.success(JSONObject().put("identifier", identifier).put("seconds", seconds).put("language", LANGUAGE))
        }
    }

    // The plugin needs the permission to read the contacts, which its manifest leaves out on purpose, so the call shows how a requirement that the project of the app lacks fails with the code `unsupported` and lists what is missing in `data.missing`. An app that declares the permission gets the answer.
    private fun registerRequirements() {
        context.addHandler("requirementCheck") { _, reply ->
            context.requirements().require(HaylenRequirements.Requirement.permission(Manifest.permission.READ_CONTACTS))
            reply.success(JSONObject().put("met", true).put("language", LANGUAGE))
        }
    }

    // The app that the service starts without an activity reports what it does, which the service hands its client.
    private fun registerEngineService() {
        NativeDemoEngineService.context = context
        NativeDemoJob.context = context
        NativeDemoNotifier.plugin = context
        // The report runs on the main thread also while the app has no activity.
        context.addHandler("engineReport") { params, reply ->
            NativeDemoEngineService.report = params as JSONObject
            reply.success(JSONObject())
        }
    }

    // The plugin depends on the plugin `native-base`, whose module the Android backend adds to the dependencies of this module, so its Kotlin calls `NativeBase` directly.
    private fun registerDependency() {
        context.addHandler("dependency") { params, reply ->
            val text = NativeBase.describe((params as JSONObject).getString("text"))
            reply.success(JSONObject().put("text", text).put("language", LANGUAGE))
        }
    }

    // A pick that ends after the process ended reaches the launcher of the new activity, while no call of the new app waits for it.
    private fun onPicked(uri: Uri?) {
        val reply = picking
        picking = null
        if (reply == null) {
            Log.i(TAG, "The document picker answered ${if (uri == null) "nothing" else "\"$uri\""} after the app started again, and no call waits for it.")
            return
        }
        if (uri == null) {
            reply.success(null)
            return
        }
        val name = displayName(uri)
        if (name == null) {
            reply.failure("The picked document has no name.", "noName", null)
        } else {
            reply.success(JSONObject().put("name", name))
        }
    }

    private fun displayName(uri: Uri): String? {
        val activity = context.activity() ?: return null
        return activity.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { cursor ->
            if (cursor.moveToFirst()) cursor.getString(0) else null
        }
    }

    // The activity takes the launcher of the document picker before it starts, under a key that stays the same for every activity, so the result that Android delivers again after the end of the process finds it.
    // A link that launches the app arrives with the intent of the new activity, and one that reaches the running app arrives as a new intent. The retained event waits for the first listener either way.
    // The launch argument "--background-task" schedules the job of the plugin, which a test then runs as Android runs the work of a plugin in the background.
    override fun onActivityCreated(activity: AppCompatActivity, savedInstanceState: Bundle?) {
        picker = activity.activityResultRegistry.register(PICK_KEY, activity, ActivityResultContracts.OpenDocument(), ::onPicked)
        if (savedInstanceState == null) {
            openUrl(activity.intent)
            openNotification(activity.intent)
        }
        if (activity.intent.getStringArrayExtra(ARGUMENTS_EXTRA)?.contains("--background-task") == true) {
            NativeDemoJob.schedule(activity.applicationContext)
        }
    }

    override fun onNewIntent(intent: Intent) {
        openUrl(intent)
        openNotification(intent)
    }

    // The tap on a notification of the plugin reaches the app as `notificationOpened`, retained, so the tap that launched the app waits for the first listener.
    private fun openNotification(intent: Intent?) {
        if (intent?.action == NativeDemoNotifier.ACTION_OPENED) {
            context.emit("notificationOpened", JSONObject().put("identifier", intent.getStringExtra(NativeDemoNotifier.IDENTIFIER)).put("title", intent.getStringExtra(NativeDemoNotifier.TITLE)).put("action", "open").put("language", LANGUAGE), HaylenEmitOptions.RETAIN)
        }
    }

    private fun openUrl(intent: Intent?) {
        val url = intent?.data ?: return
        if (intent.action == Intent.ACTION_VIEW && url.scheme == context.parameters().getString("urlScheme")) {
            context.emit("urlOpened", JSONObject().put("url", url.toString()), HaylenEmitOptions.RETAIN)
        }
    }

    // The activity takes the views of the overlay and its launchers with it, so a new activity starts without a banner.
    override fun onActivityDestroyed(activity: AppCompatActivity) {
        banner = null
        device.activityDestroyed()
        picker = null
    }

    private fun bannerColor(): Int {
        val text = context.parameters().getString("bannerColor")
        if (!COLOR.matches(text)) {
            throw HaylenFailure("The parameter \"bannerColor\" must be a color as \"#RRGGBB\", not \"$text\".", "invalidColor", null)
        }
        return Color.parseColor(text)
    }

    private companion object {
        const val LANGUAGE = "Kotlin"
        const val TAG = "native-demo"
        const val PICK_KEY = "native-demo.pickFile"

        // The extra of the launch arguments of the app, which the activity reads too.
        const val ARGUMENTS_EXTRA = "dev.haylen.arguments"

        // The notifications of the plugin carry this prefix in their identifiers, as on Apple platforms.
        const val NOTIFICATION_PREFIX = "native-demo."
        val COLOR = Regex("#[0-9A-Fa-f]{6}")

        fun threadName(): String = if (Looper.myLooper() == Looper.getMainLooper()) "main" else "background"

        // The frames that "captureFrame" made, whose index moves the colors of the next one.
        var frames = 0

        // The colors of a frame of the camera that the demo simulates, which move with the index of the frame, the same on every platform.
        fun fillFrame(pixels: ByteBuffer, width: Int, height: Int, index: Int) {
            for (y in 0 until height) {
                for (x in 0 until width) {
                    val offset = (y * width + x) * 4
                    pixels.put(offset, (x * 255 / width + index * 3).toByte())
                    pixels.put(offset + 1, (y * 255 / height + index * 2).toByte())
                    pixels.put(offset + 2, ((x + y + index * 4) / 2).toByte())
                    pixels.put(offset + 3, 255.toByte())
                }
            }
        }

        // Draws the picture of the demo into a `Bitmap` and compresses it as a PNG file.
        fun drawPicture(width: Int, height: Int): ByteArray {
            val bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
            NativeDemoScene().draw(Canvas(bitmap), width.toFloat(), height.toFloat(), 0f)
            val png = ByteArrayOutputStream()
            bitmap.compress(Bitmap.CompressFormat.PNG, 100, png)
            bitmap.recycle()
            return png.toByteArray()
        }

        fun countPrimes(limit: Int): Int {
            if (limit <= 2) {
                return 0
            }
            val composite = BooleanArray(limit)
            var count = 0
            for (number in 2 until limit) {
                if (composite[number]) {
                    continue
                }
                count += 1
                var multiple = number.toLong() * number
                while (multiple < limit) {
                    composite[multiple.toInt()] = true
                    multiple += number
                }
            }
            return count
        }
    }
}
