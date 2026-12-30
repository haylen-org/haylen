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

// The view `rows` of the demo, a long list in a `RecyclerView`, which shows only in the `layered` mode. It has no ground of its own, so what the GUI draws behind it shows through, and it takes the color of its text from the parameter `textColor`. Once a fling of a finger rests, the view sends the event `rested` with the way that the finger and the fling moved the list in heights of the view, and the seconds that it took from half to nine tenths of that way, which depend on no moment in which the finger lifted.
class NativeDemoRowsView private constructor(private val request: HaylenViewRequest) : HaylenView {
    private val list = RecyclerView(request.context())

    init {
        list.layoutManager = LinearLayoutManager(request.context())
        list.adapter = Rows(Color.parseColor(request.params().optString("textColor", "#FF000000")))
        list.addOnScrollListener(Listener(request))
    }

    override fun view(): View = list

    private class Row(val label: TextView) : RecyclerView.ViewHolder(label)

    private class Rows(private val textColor: Int) : RecyclerView.Adapter<Row>() {
        override fun getItemCount(): Int = ROWS

        override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): Row = Row(label(parent.context))

        override fun onBindViewHolder(holder: Row, position: Int) {
            holder.label.text = "System voyage ${position + 1}"
        }

        private fun label(context: Context): TextView {
            val label = TextView(context)
            val padding = (12 * context.resources.displayMetrics.density).toInt()
            label.setPadding(padding, padding, padding, padding)
            label.setTextColor(textColor)
            label.textSize = 16f
            label.layoutParams = RecyclerView.LayoutParams(RecyclerView.LayoutParams.MATCH_PARENT, RecyclerView.LayoutParams.WRAP_CONTENT)
            return label
        }
    }

    private data class Sample(val time: Long, val way: Int)

    // Follows the way of the list from the moment the finger drags it until it rests after its fling.
    private class Listener(private val request: HaylenViewRequest) : RecyclerView.OnScrollListener() {
        private val samples = mutableListOf<Sample>()
        // Whether the finger lifted and the list went on by itself.
        private var flung = false

        override fun onScrolled(recyclerView: RecyclerView, dx: Int, dy: Int) {
            if (samples.isNotEmpty()) {
                samples.add(Sample(SystemClock.uptimeMillis(), samples.last().way + dy))
            }
        }

        override fun onScrollStateChanged(recyclerView: RecyclerView, newState: Int) {
            when (newState) {
                RecyclerView.SCROLL_STATE_DRAGGING -> {
                    samples.clear()
                    samples.add(Sample(SystemClock.uptimeMillis(), 0))
                    flung = false
                }
                RecyclerView.SCROLL_STATE_SETTLING -> flung = true
                RecyclerView.SCROLL_STATE_IDLE -> {
                    report(recyclerView.height)
                    samples.clear()
                }
            }
        }

        private fun report(height: Int) {
            val distance = abs(samples.lastOrNull()?.way ?: 0)
            if (!flung || distance == 0 || height == 0) {
                return
            }

            val seconds = (reach(distance * TO) - reach(distance * FROM)) / 1000.0
            request.emit("rested", JSONObject().put("heights", distance / height.toDouble()).put("seconds", seconds))
        }

        // The time in milliseconds at which the list reached a way, on the line between the two samples around it.
        private fun reach(way: Double): Double {
            val index = samples.indexOfFirst { abs(it.way) >= way }
            val before = samples[index - 1]
            val after = samples[index]
            return before.time + (after.time - before.time) * (way - abs(before.way)) / (abs(after.way) - abs(before.way))
        }
    }

    companion object {
        private const val ROWS = 400
        // The parts of the way whose times tell the pace of a fling, since the last pixels crawl for as long as the system lets them.
        private const val FROM = 0.5
        private const val TO = 0.9

        fun make(request: HaylenViewRequest): HaylenView? {
            if (request.mode() != "layered") {
                request.fail("The view \"rows\" shows only in the layered mode, since the system scrolls it in the window.")
                return null
            }
            return NativeDemoRowsView(request)
        }
    }
}
