package com.haylen.plugins.homewatch

import com.google.android.gms.tasks.Task
import com.google.android.gms.wearable.WearableListenerService
import org.json.JSONObject

// The service that Google Play services bind to for each request of the watch, whose manifest entry picks the path of the requests. The task that it returns carries the answer of Lua back.
class HomeWatchService : WearableListenerService() {
    override fun onRequest(nodeId: String, path: String, data: ByteArray): Task<ByteArray> = HomeWatchRequests.receive(JSONObject(String(data)))
}
