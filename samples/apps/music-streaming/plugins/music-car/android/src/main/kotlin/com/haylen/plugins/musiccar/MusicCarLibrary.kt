package com.haylen.plugins.musiccar

import android.content.Intent
import android.media.MediaDescription
import android.media.browse.MediaBrowser
import android.service.media.MediaBrowserService
import android.util.Log
import androidx.core.content.ContextCompat
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONArray
import org.json.JSONObject

// The library of the app and what it plays, which the media browser service hands Android Auto. The app hands over the items of a folder when the service asks for them, which it does once for each folder, so a car that connects again lists them at once. Everything here lives on the main thread.
internal object MusicCarLibrary {
    const val ROOT = "root"
    private const val TAG = "music-car"

    var context: HaylenPluginContext? = null

    // The service while it runs, which Android Auto binds to and which plays in the foreground.
    var service: MusicCarService? = null

    // What plays, as the app sent it last, which a service that starts later shows at once.
    var track: JSONObject? = null
        private set

    private val items = HashMap<String, List<MediaBrowser.MediaItem>>()
    private val waiting = HashMap<String, MutableList<MediaBrowserService.Result<List<MediaBrowser.MediaItem>>>>()

    // Answers the list of a folder at once when the app handed it over, and asks the app for it otherwise, so the result waits until it arrives.
    fun load(parent: String, result: MediaBrowserService.Result<List<MediaBrowser.MediaItem>>) {
        val known = items[parent]
        if (known != null) {
            result.sendResult(known)
            return
        }

        result.detach()
        val asked = waiting.containsKey(parent)
        waiting.getOrPut(parent) { mutableListOf() }.add(result)
        if (!asked) {
            context?.emit("browse", JSONObject().put("parent", parent))
        }
    }

    // Keeps the items of a folder, answers whoever waits for them, and tells the car to list a folder again whose items changed.
    fun setItems(parent: String, list: JSONArray) {
        val application = checkNotNull(context).application()
        val media = (0 until list.length()).map { index -> item(application, list.getJSONObject(index)) }
        val known = items.containsKey(parent)
        items[parent] = media

        val answers = waiting.remove(parent)
        answers?.forEach { result -> result.sendResult(media) }
        if (known && answers == null) {
            service?.notifyChildrenChanged(parent)
        }
    }

    // Shows what plays through the service, and starts the service when the app plays while it does not run, such as from the phone, so the app keeps playing in the background.
    fun setNowPlaying(fields: JSONObject) {
        track = fields
        val running = service
        if (running != null) {
            running.show(fields)
            return
        }

        if (fields.optBoolean("playing")) {
            start()
        }
    }

    // Android lets an app start the service of its sound only from the foreground or right after a command of its media session, and a refusal leaves the sound to stop once Android freezes the app in the background.
    fun start() {
        val application = context?.application() ?: return
        try {
            ContextCompat.startForegroundService(application, Intent(application, MusicCarService::class.java))
        } catch (refused: IllegalStateException) {
            Log.w(TAG, "Android did not let the app keep its sound playing in the background, because it started playing while the app was in the background: ${refused.message}")
        }
    }

    private fun item(application: android.content.Context, fields: JSONObject): MediaBrowser.MediaItem {
        val id = fields.getString("id")
        val description = MediaDescription.Builder()
        description.setMediaId(id)
        description.setTitle(fields.getString("title"))
        description.setSubtitle(fields.optString("subtitle"))
        val artwork = fields.opt("artwork") as? ByteArray
        if (artwork != null) {
            description.setIconUri(MusicCarArtwork.publish(application, id, artwork))
        }

        val flags = if (fields.optBoolean("folder")) MediaBrowser.MediaItem.FLAG_BROWSABLE else MediaBrowser.MediaItem.FLAG_PLAYABLE
        return MediaBrowser.MediaItem(description.build(), flags)
    }
}
