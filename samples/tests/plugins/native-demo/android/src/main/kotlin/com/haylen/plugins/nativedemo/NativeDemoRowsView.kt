package com.haylen.plugins.nativedemo

import android.content.Context
import android.graphics.Color
import android.os.SystemClock
import android.view.View
import android.view.ViewGroup
import android.widget.TextView
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView
import dev.haylen.plugin.HaylenView
import dev.haylen.plugin.HaylenViewRequest
import kotlin.math.abs
import org.json.JSONObject

// The view `rows` of the demo, a long list in a `RecyclerView`, which shows only in the `layered` mode. Once a fling of a finger rests, the view sends the event `rested` with the way it went in heights of the view and the seconds that the first nine tenths of that way took.
class NativeDemoRowsView private constructor(private val request: HaylenViewRequest) : HaylenView {
    private val list = RecyclerView(request.context())

    init {
        list.setBackgroundColor(Color.WHITE)
        list.layoutManager = LinearLayoutManager(request.context())
        list.adapter = Rows()
        list.addOnScrollListener(Listener(request))
    }

    override fun view(): View = list

    private class Row(val label: TextView) : RecyclerView.ViewHolder(label)

    private class Rows : RecyclerView.Adapter<Row>() {
        override fun getItemCount(): Int = ROWS

        override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): Row = Row(label(parent.context))

        override fun onBindViewHolder(holder: Row, position: Int) {
            holder.label.text = "System voyage ${position + 1}"
        }

        private fun label(context: Context): TextView {
            val label = TextView(context)
            val padding = (12 * context.resources.displayMetrics.density).toInt()
            label.setPadding(padding, padding, padding, padding)
            label.setTextColor(Color.BLACK)
            label.textSize = 16f
            label.layoutParams = RecyclerView.LayoutParams(RecyclerView.LayoutParams.MATCH_PARENT, RecyclerView.LayoutParams.WRAP_CONTENT)
            return label
        }
    }

    private data class Sample(val time: Long, val way: Int)

    // Follows the way of the list from the moment the finger lifts, when the list settles by itself, until it rests.
    private class Listener(private val request: HaylenViewRequest) : RecyclerView.OnScrollListener() {
        private val samples = mutableListOf<Sample>()

        override fun onScrolled(recyclerView: RecyclerView, dx: Int, dy: Int) {
            if (samples.isNotEmpty()) {
                samples.add(Sample(SystemClock.uptimeMillis(), samples.last().way + dy))
            }
        }

        override fun onScrollStateChanged(recyclerView: RecyclerView, newState: Int) {
            if (newState == RecyclerView.SCROLL_STATE_IDLE) {
                report(recyclerView.height)
            }

            samples.clear()
            if (newState == RecyclerView.SCROLL_STATE_SETTLING) {
                samples.add(Sample(SystemClock.uptimeMillis(), 0))
            }
        }

        private fun report(height: Int) {
            if (samples.isEmpty() || height == 0) {
                return
            }

            val distance = abs(samples.last().way)
            val reached = samples.first { abs(it.way) >= distance * PART }
            val seconds = (reached.time - samples.first().time) / 1000.0
            request.send("rested", JSONObject().put("heights", distance / height.toDouble()).put("seconds", seconds))
        }
    }

    companion object {
        private const val ROWS = 400
        private const val PART = 0.9

        fun make(request: HaylenViewRequest): HaylenView? {
            if (request.mode() != "layered") {
                request.fail("The view \"rows\" shows only in the layered mode, since the system scrolls it in the window.")
                return null
            }
            return NativeDemoRowsView(request)
        }
    }
}
