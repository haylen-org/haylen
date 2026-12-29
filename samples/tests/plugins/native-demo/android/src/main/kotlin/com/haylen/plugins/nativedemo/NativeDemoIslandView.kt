package com.haylen.plugins.nativedemo

import android.content.Context
import android.graphics.Canvas
import android.view.MotionEvent
import android.view.View
import dev.haylen.plugin.HaylenPluginContext
import dev.haylen.plugin.HaylenVideoStream
import dev.haylen.plugin.HaylenView
import dev.haylen.plugin.HaylenViewRequest
import org.json.JSONObject

// The view `video` of the demo, the moving island. A node of the `layered` or the `texture` mode shows a view that draws the island at every frame of the display while it shows, and a node of the `stream` mode the frames that the demo pushes into a video stream of its own for the view. A tap on either sends the event `tapped`.
class NativeDemoIslandView private constructor(private val request: HaylenViewRequest) : HaylenView {
    private var canvas: Island? = null
    private var video: NativeDemoVideo? = null

    override fun view(): View? = canvas

    override fun setVisible(visible: Boolean) {
        canvas?.setRunning(visible)
    }

    override fun pointer(event: JSONObject) {
        if (event.optString("phase") == "up") {
            tap()
        }
    }

    override fun release() {
        canvas?.setRunning(false)
        video?.stop()
        video = null
    }

    private fun tap() {
        request.emit("tapped", JSONObject().put("mode", request.mode()))
    }

    // The island, which draws itself again at every frame of the display while it runs, with the time since it started, and clicks when a finger that landed on it lifts there.
    private class Island(context: Context) : View(context) {
        private val scene = NativeDemoScene()
        private var started = 0L
        private var running = false

        // A screen reader reaches the island inside the element of its node by its name.
        init {
            isClickable = true
            contentDescription = "The island of the demo"
        }

        fun setRunning(value: Boolean) {
            running = value
            started = System.nanoTime()
            invalidate()
        }

        override fun onDraw(canvas: Canvas) {
            val seconds = (System.nanoTime() - started) / 1e9f
            scene.draw(canvas, width.toFloat(), height.toFloat(), seconds)
            if (running) {
                postInvalidateOnAnimation()
            }
        }

        override fun onTouchEvent(event: MotionEvent): Boolean {
            val inside = event.x in 0f..width.toFloat() && event.y in 0f..height.toFloat()
            if (event.actionMasked == MotionEvent.ACTION_UP && inside) {
                performClick()
            }
            return true
        }

        override fun performClick(): Boolean {
            super.performClick()
            return true
        }
    }

    companion object {
        // The stream of a view takes the number of the view in its name, and a stream of the same name that an earlier app of the process opened serves the view again.
        fun make(request: HaylenViewRequest, context: HaylenPluginContext): HaylenView {
            val island = NativeDemoIslandView(request)
            if (request.mode() == "stream") {
                val name = "view-" + request.id()
                val stream = context.openVideoStream(name, HaylenVideoStream.Options(HaylenVideoStream.Format.RGBA8, NativeDemoVideo.WIDTH, NativeDemoVideo.HEIGHT))
                island.video = NativeDemoVideo(stream)
                request.showStream(name)
                return island
            }

            val view = Island(request.context())
            view.setOnClickListener { island.tap() }
            view.setRunning(true)
            island.canvas = view
            return island
        }
    }
}
