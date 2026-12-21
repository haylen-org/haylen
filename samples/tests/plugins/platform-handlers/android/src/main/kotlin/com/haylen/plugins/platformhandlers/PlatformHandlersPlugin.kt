package com.haylen.plugins.platformhandlers

import dev.haylen.plugin.HaylenCoroutines
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import kotlinx.coroutines.awaitCancellation
import kotlinx.coroutines.delay
import org.json.JSONObject

// Native part of the plugin `platform-handlers` on Android: suspending Kotlin handlers for a greeting, a typed refusal and a slow call that reports its cancellation, and a Java handler that throws.
class PlatformHandlersPlugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        HaylenCoroutines.addHandler(context, "greet") { params ->
            delay(50)
            val name = (params as? JSONObject)?.optString("name").orEmpty()
            mapOf("greeting" to "Hello, $name", "language" to "Kotlin")
        }
        HaylenCoroutines.addHandler(context, "refuse") {
            throw HaylenFailure("Kotlin refused on purpose.", "refused", mapOf("reason" to "requested"))
        }
        HaylenCoroutines.addHandler(context, "slow") {
            try {
                awaitCancellation()
            } finally {
                context.emit("cancelled", mapOf("language" to "Kotlin"))
            }
        }
        context.addHandler("explode", ExplodeHandler())
    }
}
