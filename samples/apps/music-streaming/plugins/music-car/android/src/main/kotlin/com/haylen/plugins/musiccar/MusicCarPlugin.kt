package com.haylen.plugins.musiccar

import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

// Native part of the Music Car plugin on Android. The `haylen` library creates it from the class that `haylen-plugins.json` names and loads it when the app process starts, also when Android Auto starts the process for the media browser service. Its handlers run on the main thread, where the library and the media session live.
class MusicCarPlugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        MusicCarLibrary.context = context

        context.addHandler("setItems") { params, reply ->
            val fields = params as JSONObject
            MusicCarLibrary.setItems(fields.getString("parent"), fields.getJSONArray("items"))
            reply.success(null)
        }

        context.addHandler("setNowPlaying") { params, reply ->
            MusicCarLibrary.setNowPlaying(params as JSONObject)
            reply.success(null)
        }
    }
}
