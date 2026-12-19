package com.haylen.plugins.musiccar

import dev.haylen.HaylenPlugin
import dev.haylen.HaylenPluginContext
import org.json.JSONObject

// Native part of the Music Car plugin on Android. The `haylen` library creates it from the class that `haylen-plugins.json` names and loads it when the app process starts, also when Android Auto starts the process for the media browser service. Its handlers run on the main thread, where the library and the media session live.
class MusicCarPlugin : HaylenPlugin() {
    override fun onLoad(context: HaylenPluginContext) {
        MusicCarLibrary.context = context

        context.register("setItems") { params, reply ->
            val fields = params as JSONObject
            MusicCarLibrary.setItems(fields.getString("parent"), fields.getJSONArray("items"))
            reply.success(null)
        }

        context.register("setNowPlaying") { params, reply ->
            MusicCarLibrary.setNowPlaying(params as JSONObject)
            reply.success(null)
        }
    }
}
