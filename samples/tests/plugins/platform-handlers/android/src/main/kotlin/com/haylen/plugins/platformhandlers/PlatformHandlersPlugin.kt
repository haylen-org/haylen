package com.haylen.plugins.platformhandlers

import dev.haylen.HaylenBridge
import dev.haylen.HaylenCoroutines
import dev.haylen.HaylenPlugin
import dev.haylen.HaylenPluginContext
import kotlinx.coroutines.awaitCancellation
import kotlinx.coroutines.delay
import org.json.JSONObject

// Native part of the plugin `platform-handlers` on Android: suspending Kotlin handlers for a greeting, a typed refusal and a slow call that reports its cancellation, and a Java handler that throws.
class PlatformHandlersPlugin : HaylenPlugin() {
    override fun onLoad(context: HaylenPluginContext) {
        HaylenCoroutines.register(context, "greet") { params ->
            delay(50)
            val name = (params as? JSONObject)?.optString("name").orEmpty()
            mapOf("greeting" to "Hello, $name", "language" to "Kotlin")
        }
        HaylenCoroutines.register(context, "refuse") {
            throw HaylenBridge.Failure("Kotlin refused on purpose.", "refused", mapOf("reason" to "requested"))
        }
        HaylenCoroutines.register(context, "slow") {
            try {
                awaitCancellation()
            } finally {
                context.emit("cancelled", mapOf("language" to "Kotlin"))
            }
        }
        context.register("explode", ExplodeHandler())
    }
}
