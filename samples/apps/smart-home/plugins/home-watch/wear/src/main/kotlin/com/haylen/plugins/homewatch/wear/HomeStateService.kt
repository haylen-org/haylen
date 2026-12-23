package com.haylen.plugins.homewatch.wear

import android.util.Log
import com.google.android.gms.wearable.DataEvent
import com.google.android.gms.wearable.DataEventBuffer
import com.google.android.gms.wearable.DataMapItem
import com.google.android.gms.wearable.WearableListenerService
import org.json.JSONException

// Keeps the state that the phone shares after its own changes, whose path the manifest picks. Google Play services bind to it also while the app does not run, so the tile and the complication follow the home.
class HomeStateService : WearableListenerService() {
    override fun onDataChanged(events: DataEventBuffer) {
        for (event in events) {
            if (event.type == DataEvent.TYPE_CHANGED) {
                keep(DataMapItem.fromDataItem(event.dataItem))
            }
        }
    }

    private fun keep(item: DataMapItem) {
        val home = item.dataMap.getString("home", "")
        val glance = item.dataMap.getString("glance", "")
        try {
            HomeStore(this).keep(home, glance)
        } catch (error: JSONException) {
            Log.e("home-watch", HomeWatchLink.OTHER_VERSION, error)
        }
    }
}
