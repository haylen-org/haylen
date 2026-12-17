package com.haylen.plugins.musiccar

import android.media.session.MediaSession
import android.os.Bundle
import org.json.JSONObject

// The commands of the media session, from the car, the media notification and the buttons of headsets, which reach the app as `music-car.command` by the names of its Lua API.
internal class MusicCarCommands : MediaSession.Callback() {
    private fun send(command: String, fill: (JSONObject) -> Unit = {}) {
        val payload = JSONObject().put("command", command)
        fill(payload)
        MusicCarLibrary.context?.emit("command", payload)
    }

    override fun onPlayFromMediaId(mediaId: String, extras: Bundle?) {
        send("playItem") { payload -> payload.put("item", mediaId) }
    }

    override fun onPlay() {
        send("play")
    }

    override fun onPause() {
        send("pause")
    }

    // A car stops the media of an app when another app plays, which the app takes as a pause, so it keeps its place in the queue.
    override fun onStop() {
        send("pause")
    }

    override fun onSkipToNext() {
        send("next")
    }

    override fun onSkipToPrevious() {
        send("previous")
    }

    override fun onSeekTo(position: Long) {
        send("seek") { payload -> payload.put("position", position / 1000.0) }
    }
}
