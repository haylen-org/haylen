package com.haylen.plugins.nativedemo

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.PixelFormat
import android.hardware.HardwareBuffer
import android.media.ImageReader
import android.os.Build
import android.os.Handler
import android.os.HandlerThread
import android.os.SystemClock
import dev.haylen.plugin.HaylenVideoStream

// The picture of the demo in the video stream, with its waves moving and its sun floating, drawn 30 times per second on a thread of its own and pushed into the stream, the way a camera or a video decoder delivers its frames. From Android 13 the GPU draws each frame into a hardware buffer of an `ImageReader`, which the engine samples without a copy, and before it a `Canvas` draws into a `Bitmap`, whose pixels the engine copies, since only Android 13 hands over the fence of a frame that the GPU drew.
class NativeDemoVideo(private val stream: HaylenVideoStream) {
    private val thread = HandlerThread("native-demo-video").apply { start() }
    private val handler = Handler(thread.looper)
    private val scene = NativeDemoScene()
    private val started = SystemClock.uptimeMillis()
    private val frames = if (gpuFrames) GpuFrames() else null
    private val bitmap = if (frames == null) Bitmap.createBitmap(WIDTH, HEIGHT, Bitmap.Config.ARGB_8888) else null
    private val canvas = bitmap?.let { Canvas(it) }
    private var frame = 0

    // Each frame is due at its time since the start, so the video keeps 30 frames per second however long drawing takes.
    private val draw = object : Runnable {
        override fun run() {
            val seconds = frame.toFloat() / FPS
            if (frames != null) {
                frames.draw(seconds)
            } else if (bitmap != null && canvas != null) {
                scene.draw(canvas, WIDTH.toFloat(), HEIGHT.toFloat(), seconds)
                stream.push(bitmap, seconds.toDouble())
            }
            frame += 1
            handler.postAtTime(this, started + frame * 1000L / FPS)
        }
    }

    init {
        handler.post(draw)
    }

    // The reader closes on the thread of the video after the frame that it draws, and the engine still holds the buffers that it shows.
    fun stop() {
        handler.removeCallbacks(draw)
        handler.post { frames?.close() }
        thread.quitSafely()
    }

    // The hardware buffers of the frames, which the GPU draws through the canvas of the surface of the reader. A frame waits for its fence on the thread of the video, so the buffer reaches the engine finished, and goes back to the reader once the engine let go of it, which holds at most the frame it shows and the one after it.
    private inner class GpuFrames {
        private val reader = ImageReader.newInstance(WIDTH, HEIGHT, PixelFormat.RGBA_8888, BUFFERS, HardwareBuffer.USAGE_GPU_SAMPLED_IMAGE or HardwareBuffer.USAGE_GPU_COLOR_OUTPUT)

        init {
            reader.setOnImageAvailableListener({ ready -> push(ready) }, handler)
        }

        fun draw(seconds: Float) {
            val canvas = reader.surface.lockHardwareCanvas()
            scene.draw(canvas, WIDTH.toFloat(), HEIGHT.toFloat(), seconds)
            reader.surface.unlockCanvasAndPost(canvas)
        }

        fun close() {
            reader.close()
        }

        private fun push(ready: ImageReader) {
            val image = ready.acquireLatestImage() ?: return
            val buffer = image.hardwareBuffer
            if (buffer == null) {
                image.close()
                return
            }
            image.fence.use { it.awaitForever() }
            stream.push(buffer, null, image.dataSpace, image.timestamp / 1e9) {
                buffer.close()
                image.close()
            }
        }
    }

    companion object {
        const val WIDTH = 320
        const val HEIGHT = 180
        const val FPS = 30
        const val BUFFERS = 4

        // The kind of the buffers that the video hands over, or why it hands over pixels.
        val buffers: String
            get() = if (gpuFrames) "hardwareBuffer" else "Android 12 and earlier hand over no fence of a frame that the GPU drew, so the frames go as pixels."

        private val gpuFrames: Boolean
            get() = Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU
    }
}
