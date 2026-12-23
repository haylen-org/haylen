package com.haylen.plugins.homewatch

import android.os.Handler
import android.os.Looper
import com.google.android.gms.tasks.Task
import com.google.android.gms.tasks.TaskCompletionSource
import dev.haylen.plugin.HaylenEmitOptions
import dev.haylen.plugin.HaylenEngineHold
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

// The requests of the watch that wait for Lua, which live on the main thread. Each one holds the engine, which starts the app without an activity when none runs, and reaches Lua as the retained event `request`. Lua ends it through the method `answer`, and one that Lua leaves unanswered for `ANSWER_SECONDS` gets a sentence that says so.
object HomeWatchRequests {
    private const val REASON = "watch"
    private const val ANSWER_SECONDS = 20L

    private class Request(val hold: HaylenEngineHold, val answer: TaskCompletionSource<ByteArray>, val bound: Runnable)

    // The context of the plugin, which it hands over as it starts, before Android creates a service of the process.
    @Volatile var context: HaylenPluginContext? = null

    private val main = Handler(Looper.getMainLooper())
    private val waiting = mutableMapOf<String, Request>()

    // Hands a request of the watch, `{id, device, on}`, to Lua, from any thread, and returns the task that carries the answer back.
    fun receive(request: JSONObject): Task<ByteArray> {
        val plugin = checkNotNull(context) { "The Home Watch plugin did not start, so nothing answers the watch." }
        val answer = TaskCompletionSource<ByteArray>()
        plugin.runOnMainThread {
            val id = request.getString("id")
            val bound = Runnable { end(id, JSONObject().put("error", "The app of the phone did not answer within $ANSWER_SECONDS seconds.")) }
            waiting[id] = Request(plugin.holdEngine(REASON), answer, bound)
            main.postDelayed(bound, ANSWER_SECONDS * 1_000)
            plugin.emit("request", request, HaylenEmitOptions.RETAIN)
        }
        return answer.task
    }

    // Sends the answer of Lua, `{id, home, glance}`, to the watch. An answer that comes after the bound of its request has nobody who waits for it, since the watch heard the sentence of the bound.
    fun answer(message: JSONObject) {
        val id = message.getString("id")
        if (!end(id, message)) {
            context?.emit("failed", JSONObject().put("message", "The watch waits for no answer to the request \"$id\"."))
        }
    }

    private fun end(id: String, message: JSONObject): Boolean {
        val request = waiting.remove(id) ?: return false
        main.removeCallbacks(request.bound)
        request.answer.setResult(message.toString().toByteArray())
        request.hold.release()
        return true
    }
}
