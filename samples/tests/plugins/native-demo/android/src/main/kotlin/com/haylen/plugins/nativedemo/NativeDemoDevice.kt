package com.haylen.plugins.nativedemo

import android.Manifest
import android.content.ActivityNotFoundException
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.ImageFormat
import android.hardware.camera2.CameraCaptureSession
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraDevice
import android.hardware.camera2.CameraManager
import android.hardware.camera2.params.OutputConfiguration
import android.hardware.camera2.params.SessionConfiguration
import android.location.Location
import android.location.LocationManager
import android.media.AudioFormat
import android.media.AudioRecord
import android.media.ImageReader
import android.media.MediaRecorder
import android.net.Uri
import android.os.Build
import android.os.CancellationSignal
import android.os.Handler
import android.os.HandlerThread
import android.os.Looper
import android.provider.Settings
import androidx.core.content.ContextCompat
import androidx.core.location.LocationManagerCompat
import dev.haylen.plugin.HaylenAudioStream
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenHandlerOptions
import dev.haylen.plugin.HaylenOverlay
import dev.haylen.plugin.HaylenPlacement
import dev.haylen.plugin.HaylenPluginContext
import dev.haylen.plugin.HaylenReply
import dev.haylen.plugin.HaylenVideoStream
import org.json.JSONObject
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.math.sqrt

// The device simulations of the demo on Android, which stand in for the SDKs of cameras, maps and sharing with the APIs of the platform alone: the camera of Camera2 into the video stream `camera` with photos as JPEG bytes, the microphone of `AudioRecord` into the audio stream `microphone` with its level, the location of `LocationManager`, a drawn map over the app, the share sheet and other apps through their intents. The handlers check the permissions that `NativeDemoAccess` asks the person for before they use the camera, the microphone or the location.
class NativeDemoDevice(private val context: HaylenPluginContext, private val access: NativeDemoAccess) {
    private val mainThread = Handler(Looper.getMainLooper())
    private var camera: Camera? = null
    // A camera opens only once the cameras before it closed, since many devices keep one camera open at a time and refuse the next one with the error ERROR_MAX_CAMERAS_IN_USE until the system released the last one. The newest request waits meanwhile, and a request that a newer one or a stop replaces fails with "cancelled".
    private var closingCameras = 0
    private var waitingCamera: CameraRequest? = null
    private var microphone: Microphone? = null
    private var map: HaylenOverlay.Panel? = null

    fun register() {
        registerCamera()
        registerMicrophone()
        registerLocation()
        registerSharing()
    }

    // Ends what an earlier app of the process left running.
    fun stop() {
        cancelWaitingCamera()
        closeCamera()
        microphone?.stop()
        microphone = null
        map?.remove()
        map = null
    }

    // The activity takes the views of the overlay with it.
    fun activityDestroyed() {
        map = null
    }

    private fun registerCamera() {
        context.addHandler("startCamera") { params, reply ->
            val facing = (params as? JSONObject)?.optString("facing").orEmpty()
            access.checkPermission("camera")
            val chosen = chooseCamera(facing)
            val stream = context.openVideoStream("camera", HaylenVideoStream.Options(HaylenVideoStream.Format.RGBA8, Camera.WIDTH, Camera.HEIGHT))
            cancelWaitingCamera()
            closeCamera()
            waitingCamera = CameraRequest(chosen, stream, reply)
            openWaitingCamera()
        }

        context.addHandler("stopCamera") { _, reply ->
            cancelWaitingCamera()
            closeCamera()
            reply.success(null)
        }

        context.addHandler("takePhoto", HaylenHandlerOptions.BACKGROUND) { _, reply ->
            val current = camera ?: throw HaylenFailure("The camera is off. Call \"startCamera\" first.", "cameraOff", null)
            val photo = current.photo() ?: throw HaylenFailure("The camera has no frame yet.", "noFrame", null)
            reply.success(JSONObject().put("jpeg", photo).put("width", Camera.WIDTH).put("height", Camera.HEIGHT).put("language", LANGUAGE))
        }
    }

    // Closes the camera that runs and opens the next one that waits once the system released it.
    private fun closeCamera() {
        val current = camera ?: return
        camera = null
        closingCameras += 1
        current.stop {
            mainThread.post {
                closingCameras -= 1
                openWaitingCamera()
            }
        }
    }

    // Opens the camera that waits once no camera closes.
    private fun openWaitingCamera() {
        val request = waitingCamera ?: return
        if (closingCameras > 0) {
            return
        }

        waitingCamera = null
        camera = Camera(context.application(), request.camera.id, request.stream, request::answer)
    }

    // The camera that faces the way the app asked, or without a facing the first camera that Camera2 lists. A device without a camera that faces that way fails, since another camera would show the app what it did not ask for.
    private fun chooseCamera(facing: String): ChosenCamera {
        val cameras = context.application().getSystemService(CameraManager::class.java)
        val listed = cameras.cameraIdList.map { ChosenCamera(it, facingOf(cameras.getCameraCharacteristics(it))) }
        if (listed.isEmpty()) {
            throw HaylenFailure("This device has no camera.", "unsupported", null)
        }

        if (facing.isEmpty()) {
            return listed.first()
        }

        return listed.firstOrNull { it.facing == facing } ?: throw HaylenFailure("This device has no camera that faces $facing.", "unsupported", null)
    }

    private fun facingOf(characteristics: CameraCharacteristics): String {
        return when (characteristics.get(CameraCharacteristics.LENS_FACING)) {
            CameraCharacteristics.LENS_FACING_FRONT -> "front"
            CameraCharacteristics.LENS_FACING_BACK -> "back"
            else -> "unspecified"
        }
    }

    // A camera of Camera2 and the way the system says it faces.
    private class ChosenCamera(val id: String, val facing: String)

    private fun cancelWaitingCamera() {
        waitingCamera?.answer("The camera stopped before it started.", "cancelled")
        waitingCamera = null
    }

    // A request of a camera that waits for the cameras before it to close, and the answer to its call.
    private class CameraRequest(val camera: ChosenCamera, val stream: HaylenVideoStream, private val reply: HaylenReply) {
        fun answer(failure: String?) {
            answer(failure, "cameraFailed")
        }

        fun answer(failure: String?, code: String) {
            if (failure != null) {
                reply.failure(failure, code, null)
                return
            }

            reply.success(JSONObject().put("width", Camera.WIDTH).put("height", Camera.HEIGHT).put("facing", camera.facing).put("language", LANGUAGE))
        }
    }

    private fun registerMicrophone() {
        context.addHandler("startMicrophone") { _, reply ->
            microphone?.stop()
            microphone = null
            val record = Microphone.open(access) ?: throw HaylenFailure("The microphone of this device does not record.", "unsupported", null)
            val stream = context.openAudioStream("microphone", HaylenAudioStream.Options(Microphone.SAMPLE_RATE, 1, HaylenAudioStream.Format.FLOAT32, Microphone.SAMPLE_RATE))
            microphone = Microphone(record, stream) { level -> context.emit("microphoneLevel", JSONObject().put("level", level).put("language", LANGUAGE)) }
            reply.success(JSONObject().put("sampleRate", Microphone.SAMPLE_RATE).put("channels", 1).put("language", LANGUAGE))
        }

        context.addHandler("stopMicrophone") { _, reply ->
            microphone?.stop()
            microphone = null
            reply.success(null)
        }
    }

    // One fix of the location, from the GPS where it is on and the person allowed the precise location, and from the network otherwise.
    private fun registerLocation() {
        context.addHandler("location") { _, reply ->
            locate(reply)
        }

        context.addHandler("showMap") { params, reply ->
            val json = params as JSONObject
            val anchor = when (json.getString("anchor")) {
                "top" -> HaylenPlacement.Anchor.TOP
                "bottom" -> HaylenPlacement.Anchor.BOTTOM
                else -> throw HaylenFailure("The anchor of the map is \"top\" or \"bottom\", not \"${json.getString("anchor")}\".", "invalidAnchor", null)
            }
            val activity = context.activity() ?: throw HaylenFailure("The app has no activity yet.", "noWindow", null)
            val placement = HaylenPlacement(anchor)
            placement.widthDp = 360
            placement.heightDp = 220
            placement.marginDp = 16f
            val latitude = json.getDouble("latitude")
            val longitude = json.getDouble("longitude")
            map?.remove()
            map = context.overlay().add(NativeDemoMap(activity, latitude, longitude), placement)
            reply.success(JSONObject().put("anchor", json.getString("anchor")).put("latitude", latitude).put("longitude", longitude).put("drawnWith", "an Android Canvas").put("language", LANGUAGE))
        }

        context.addHandler("removeMap") { _, reply ->
            map?.remove()
            map = null
            reply.success(null)
        }
    }

    private fun locate(reply: HaylenReply) {
        access.checkPermission("location")
        val locations = context.application().getSystemService(LocationManager::class.java)
        val precise = ContextCompat.checkSelfPermission(context.application(), Manifest.permission.ACCESS_FINE_LOCATION) == PackageManager.PERMISSION_GRANTED
        val providers = if (precise) listOf(LocationManager.GPS_PROVIDER, LocationManager.NETWORK_PROVIDER) else listOf(LocationManager.NETWORK_PROVIDER)
        val provider = providers.firstOrNull { locations?.isProviderEnabled(it) == true }
        if (locations == null || provider == null) {
            reply.failure("This device has no location turned on.", "unsupported", null)
            return
        }
        val cancel = CancellationSignal()
        reply.onCancel { cancel.cancel() }
        LocationManagerCompat.getCurrentLocation(locations, provider, cancel, ContextCompat.getMainExecutor(context.application())) { location: Location? ->
            if (location == null) {
                reply.failure("The location is unknown.", "locationUnknown", null)
            } else {
                reply.success(JSONObject().put("latitude", location.latitude).put("longitude", location.longitude).put("accuracy", location.accuracy.toDouble()).put("language", LANGUAGE))
            }
        }
    }

    // The share sheet is an activity of the system, which tells the app nothing about what the person picked.
    private fun registerSharing() {
        context.addHandler("share") { params, reply ->
            val json = params as JSONObject
            val activity = context.activity() ?: throw HaylenFailure("The app has no activity yet.", "noWindow", null)
            val text = json.getString("text") + (json.optString("url").takeIf { it.isNotEmpty() }?.let { " $it" } ?: "")
            val send = Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, text)
            activity.startActivity(Intent.createChooser(send, "Share"))
            reply.success(JSONObject().put("shared", JSONObject.NULL).put("language", LANGUAGE))
        }

        context.addHandler("openApp") { params, reply ->
            val kind = (params as JSONObject).getString("kind")
            val activity = context.activity() ?: throw HaylenFailure("The app has no activity yet.", "noWindow", null)
            val intent = when (kind) {
                "settings" -> Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", activity.packageName, null))
                "maps" -> Intent(Intent.ACTION_VIEW, Uri.parse("geo:-22.9519,-43.2105?q=-22.9519,-43.2105"))
                "mail" -> Intent(Intent.ACTION_SENDTO, Uri.parse("mailto:demo@example.com?subject=Native%20Demo"))
                else -> throw HaylenFailure("The app to open is \"settings\", \"maps\" or \"mail\", not \"$kind\".", "invalidApp", null)
            }
            val opened = try {
                activity.startActivity(intent)
                true
            } catch (missing: ActivityNotFoundException) {
                false
            }
            reply.success(JSONObject().put("opened", opened).put("language", LANGUAGE))
        }
    }

    // The camera through Camera2, whose YUV frames of 640 by 480 pixels arrive on a thread of their own and turn into RGBA pixels on another, which pushes them into the stream and keeps the newest one for a photo. It calls `started` once, with nothing once the capture runs or with the reason it does not.
    private class Camera(context: Context, id: String, private val stream: HaylenVideoStream, private val started: (String?) -> Unit) {
        private val thread = HandlerThread("native-demo-camera").apply { start() }
        private val handler = Handler(thread.looper)
        // The frames convert on a thread of their own, so the thread of the camera hands every buffer back at once even while a frame converts.
        private val conversion = HandlerThread("native-demo-camera-frames").apply { start() }
        private val conversionHandler = Handler(conversion.looper)
        private val converting = AtomicBoolean(false)
        private val reader = ImageReader.newInstance(WIDTH, HEIGHT, ImageFormat.YUV_420_888, 2)
        private val pixels = ByteBuffer.allocateDirect(WIDTH * HEIGHT * 4).order(ByteOrder.nativeOrder())
        private val newest = ByteArray(WIDTH * HEIGHT * 4)
        private var hasFrame = false
        // The planes of the frame that converts and its pixels. The thread of the camera fills the planes while no frame converts, and the thread of the conversion reads them and fills the pixels.
        private val luma = Plane()
        private val blue = Plane()
        private val red = Plane()
        private val converted = ByteArray(WIDTH * HEIGHT * 4)
        private var device: CameraDevice? = null
        private val opened = System.nanoTime()
        // The thread of the camera alone reads and writes these: whether `started` was called, whether the system released the camera and what runs once it did.
        private var answered = false
        private var released = false
        private var closed: (() -> Unit)? = null

        init {
            reader.setOnImageAvailableListener({ source -> receive(source) }, handler)
            open(context, id)
        }

        // The person may take the camera back while an earlier camera closes, so the camera that opens later checks it again and, without it, answers the refusal as a camera that the system released.
        private fun open(context: Context, id: String) {
            if (ContextCompat.checkSelfPermission(context, Manifest.permission.CAMERA) != PackageManager.PERMISSION_GRANTED) {
                handler.post {
                    released = true
                    answer("The person has not allowed the camera.")
                }
                return
            }

            val cameras = context.getSystemService(CameraManager::class.java)
            cameras.openCamera(id, object : CameraDevice.StateCallback() {
                override fun onOpened(camera: CameraDevice) {
                    device = camera
                    if (closed != null) {
                        camera.close()
                        return
                    }

                    val configured = object : CameraCaptureSession.StateCallback() {
                        override fun onConfigured(session: CameraCaptureSession) {
                            if (closed != null) {
                                return
                            }

                            val request = camera.createCaptureRequest(CameraDevice.TEMPLATE_PREVIEW).apply { addTarget(reader.surface) }
                            session.setRepeatingRequest(request.build(), null, handler)
                            answer(null)
                        }

                        override fun onConfigureFailed(session: CameraCaptureSession) {
                            answer("The camera refused the capture session.")
                        }
                    }
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
                        camera.createCaptureSession(SessionConfiguration(SessionConfiguration.SESSION_REGULAR, listOf(OutputConfiguration(reader.surface)), { handler.post(it) }, configured))
                    } else {
                        // Only Android 8.1 reaches the list of surfaces, below the check of Android 9, which brings the session configuration.
                        @Suppress("DEPRECATION")
                        camera.createCaptureSession(listOf(reader.surface), configured, handler)
                    }
                }

                override fun onDisconnected(camera: CameraDevice) {
                    camera.close()
                }

                override fun onError(camera: CameraDevice, error: Int) {
                    camera.close()
                    answer("The camera failed with the error $error.")
                }

                override fun onClosed(camera: CameraDevice) {
                    released = true
                    closed?.let { release(it) }
                }
            }, handler)
        }

        // Closes the camera, even one that still opens, and calls `then` on the thread of the camera once the system released it. The stop runs before the frames that wait for the thread, which a slow device piles up, so the system releases the camera at once.
        fun stop(then: () -> Unit) {
            handler.postAtFrontOfQueue {
                closed = then
                answer("The camera stopped before it started.")
                if (released) {
                    release(then)
                    return@postAtFrontOfQueue
                }

                device?.close()
            }
        }

        // Takes the newest frame while the camera runs and hands its buffer back to the reader at once. Its planes go to the thread of the conversion when no frame converts, and otherwise the frame drops, so the camera never waits for a buffer.
        private fun receive(source: ImageReader) {
            val image = source.acquireLatestImage() ?: return
            image.use {
                if (closed != null || converting.get()) {
                    return
                }

                val (lumaPlane, bluePlane, redPlane) = it.planes
                luma.take(lumaPlane)
                blue.take(bluePlane)
                red.take(redPlane)
            }

            converting.set(true)
            conversionHandler.post { convert() }
        }

        private fun answer(failure: String?) {
            if (answered) {
                return
            }

            answered = true
            started(failure)
        }

        // The frame that converts finishes before `then`, so nothing reaches the stream once the system released the camera.
        private fun release(then: () -> Unit) {
            reader.close()
            conversionHandler.post {
                conversion.quit()
                handler.post {
                    thread.quitSafely()
                    then()
                }
            }
        }

        // Encodes the newest frame as a JPEG file.
        fun photo(): ByteArray? {
            val copy = synchronized(newest) { if (hasFrame) newest.copyOf() else null } ?: return null
            val bitmap = Bitmap.createBitmap(WIDTH, HEIGHT, Bitmap.Config.ARGB_8888)
            bitmap.copyPixelsFromBuffer(ByteBuffer.wrap(copy))
            val jpeg = ByteArrayOutputStream()
            bitmap.compress(Bitmap.CompressFormat.JPEG, 80, jpeg)
            bitmap.recycle()
            return jpeg.toByteArray()
        }

        // Turns the copied planes of a YUV frame into RGBA pixels with the coefficients of BT.601.
        private fun convert() {
            var out = 0
            for (y in 0 until HEIGHT) {
                val lumaRow = y * luma.rowStride
                val blueRow = (y / 2) * blue.rowStride
                val redRow = (y / 2) * red.rowStride
                for (x in 0 until WIDTH) {
                    val brightness = (luma.bytes[lumaRow + x * luma.pixelStride].toInt() and 0xFF) - 16
                    val u = (blue.bytes[blueRow + (x / 2) * blue.pixelStride].toInt() and 0xFF) - 128
                    val v = (red.bytes[redRow + (x / 2) * red.pixelStride].toInt() and 0xFF) - 128
                    val scaled = 1.164f * brightness
                    converted[out] = clamp(scaled + 1.596f * v)
                    converted[out + 1] = clamp(scaled - 0.392f * u - 0.813f * v)
                    converted[out + 2] = clamp(scaled + 2.017f * u)
                    converted[out + 3] = OPAQUE
                    out += 4
                }
            }

            synchronized(newest) {
                converted.copyInto(newest)
                hasFrame = true
            }
            pixels.clear()
            pixels.put(converted)
            pixels.flip()
            stream.push(pixels, WIDTH, HEIGHT, WIDTH * 4, (System.nanoTime() - opened) / 1e9)
            converting.set(false)
        }

        private fun clamp(value: Float): Byte = value.toInt().coerceIn(0, 255).toByte()

        // A plane of a frame copied out of the buffer of the reader in one bulk read, at the same indices as the buffer, with the strides that find a pixel in it. The array stays from frame to frame while the size of the plane does not change.
        private class Plane {
            var bytes = ByteArray(0)
            var rowStride = 0
            var pixelStride = 0

            fun take(plane: android.media.Image.Plane) {
                val buffer = plane.buffer
                buffer.rewind()
                if (bytes.size != buffer.remaining()) {
                    bytes = ByteArray(buffer.remaining())
                }

                buffer.get(bytes)
                rowStride = plane.rowStride
                pixelStride = plane.pixelStride
            }
        }

        companion object {
            const val WIDTH = 640
            const val HEIGHT = 480
            const val OPAQUE: Byte = -1
        }
    }

    // The microphone through `AudioRecord`, whose mono floats a thread of its own reads in blocks of a hundredth of a second, pushes into the stream and measures about ten times per second.
    private class Microphone(private val record: AudioRecord, private val stream: HaylenAudioStream, private val level: (Double) -> Unit) {
        @Volatile
        private var running = true

        private val thread = Thread({
            val block = FloatArray(SAMPLE_RATE / 100)
            var squares = 0.0
            var measured = 0
            record.startRecording()
            while (running) {
                val frames = record.read(block, 0, block.size, AudioRecord.READ_BLOCKING)
                if (frames <= 0) {
                    continue
                }
                stream.push(block, frames)
                for (index in 0 until frames) {
                    squares += block[index] * block[index]
                }
                measured += frames
                if (measured >= SAMPLE_RATE / 10) {
                    level(sqrt(squares / measured))
                    squares = 0.0
                    measured = 0
                }
            }
            record.stop()
            record.release()
        }, "native-demo-microphone").apply { start() }

        fun stop() {
            running = false
        }

        companion object {
            const val SAMPLE_RATE = 44100

            // Returns a recorder of the microphone, or nothing when the device does not record, as an emulator without audio input. Fails as the check of the access fails where the person has not allowed the microphone.
            fun open(access: NativeDemoAccess): AudioRecord? {
                access.checkPermission("microphone")
                val size = maxOf(AudioRecord.getMinBufferSize(SAMPLE_RATE, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_FLOAT), SAMPLE_RATE / 5 * 4)
                val record = AudioRecord(MediaRecorder.AudioSource.MIC, SAMPLE_RATE, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_FLOAT, size)
                if (record.state == AudioRecord.STATE_INITIALIZED) {
                    return record
                }
                record.release()
                return null
            }
        }
    }

    private companion object {
        const val LANGUAGE = "Kotlin"
    }
}
