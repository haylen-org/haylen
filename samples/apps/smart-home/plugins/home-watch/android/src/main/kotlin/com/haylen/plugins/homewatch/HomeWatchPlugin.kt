package com.haylen.plugins.homewatch

import com.google.android.gms.common.GoogleApiAvailability
import com.google.android.gms.wearable.PutDataMapRequest
import com.google.android.gms.wearable.Wearable
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

// Native part of the plugin `home-watch` on Android phones. The `haylen` library creates it when the process of the app starts, also when a request of the watch starts the process for `HomeWatchService`. The method `answer` ends a request of the watch, and the method `share` puts the state of the home into the data layer, which keeps the newest one and brings it to the watch, also while the app of the watch does not run. What the data layer does not take reaches Lua as the event `failed`.
class HomeWatchPlugin : HaylenPlugin() {
    companion object {
        const val STATE_PATH = "/home/state"
    }

    override fun start(context: HaylenPluginContext) {
        HomeWatchRequests.context = context

        context.addHandler("answer") { params, reply ->
            HomeWatchRequests.answer(params as JSONObject)
            reply.success(null)
        }

        context.addHandler("share") { params, reply ->
            share(context, params as JSONObject)
            reply.success(null)
        }
    }

    // A phone without the Wear OS services pairs with no watch, so there is nobody to share the state with.
    private fun share(context: HaylenPluginContext, state: JSONObject) {
        val data = Wearable.getDataClient(context.application())
        val request = PutDataMapRequest.create(STATE_PATH)
        request.dataMap.putString("home", state.getString("home"))
        request.dataMap.putString("glance", state.getString("glance"))
        val item = request.asPutDataRequest().setUrgent()

        GoogleApiAvailability.getInstance().checkApiAvailability(data).addOnSuccessListener {
            data.putDataItem(item).addOnFailureListener { error ->
                context.emit("failed", JSONObject().put("message", "The watch did not take the state of the home: ${error.localizedMessage}"))
            }
        }
    }
}
