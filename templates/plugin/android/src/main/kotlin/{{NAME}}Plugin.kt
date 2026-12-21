package {{KOTLIN_PACKAGE}}

import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

// Native part of the {{TITLE}} plugin on Android. The `haylen` library creates it from the class that `haylen-plugins.json` names and starts it when the app process starts.
class {{NAME}}Plugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        // Answers `{{ID}}.echo` with the message it receives, and sends it to the app again as the `{{ID}}.echoed` event.
        context.addHandler("echo") { params, reply ->
            val message = (params as JSONObject).getString("message")
            context.emit("echoed", JSONObject().put("message", message))
            reply.success(JSONObject().put("message", message))
        }
    }
}
