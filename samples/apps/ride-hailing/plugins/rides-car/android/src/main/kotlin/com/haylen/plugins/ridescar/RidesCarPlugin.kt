package com.haylen.plugins.ridescar

import dev.haylen.HaylenBridge
import dev.haylen.HaylenPlugin
import dev.haylen.HaylenPluginContext
import org.json.JSONException
import org.json.JSONObject

// The native part of the plugin on Android, where the car display is the map surface that the Car App Library hands a navigation app on Android Auto and Android Automotive OS. The navigator keeps what the app hands over for the process, so a car display that opens later shows it at once.
class RidesCarPlugin : HaylenPlugin() {
    override fun onLoad(context: HaylenPluginContext) {
        plugin = context
        val navigator = RidesCarNavigator
        context.register("setTrips", { params, reply -> answer("setTrips", reply) { navigator.setTrips(RidesCarNavigator.readTrips(params as JSONObject)) } }, HaylenBridge.Threading.MAIN)
        context.register("startGuidance", { params, reply -> answer("startGuidance", reply) { navigator.start(RidesCarNavigator.readGuidance(params as JSONObject)) } }, HaylenBridge.Threading.MAIN)
        context.register("updateGuidance", { params, reply -> answer("updateGuidance", reply) { navigator.update(RidesCarNavigator.readProgress(params as JSONObject)) } }, HaylenBridge.Threading.MAIN)
        context.register("endGuidance", { _, reply -> answer("endGuidance", reply) { navigator.end() } }, HaylenBridge.Threading.MAIN)
        context.register("setButtonImages", { params, reply -> setButtonImages(context, params as JSONObject, reply) }, HaylenBridge.Threading.BACKGROUND)
    }

    // Decodes the images on the background thread, then hands them to the navigator on the main thread.
    private fun setButtonImages(context: HaylenPluginContext, params: JSONObject, reply: HaylenBridge.Reply) {
        val images = try {
            RidesCarNavigator.readButtonImages(params)
        } catch (error: IllegalArgumentException) {
            reply.failure(error.message, "invalidParams", null)
            return
        } catch (error: JSONException) {
            reply.failure(mismatch("setButtonImages"), "invalidParams", null)
            return
        }
        context.runOnMainThread { answer("setButtonImages", reply) { RidesCarNavigator.setButtonImages(images) } }
    }

    // Runs a change of the navigator on the main thread and answers whether a car display shows now, or fails the call with the code `invalidParams` and the reason.
    private fun answer(method: String, reply: HaylenBridge.Reply, change: () -> Unit) {
        try {
            change()
        } catch (error: IllegalArgumentException) {
            reply.failure(error.message, "invalidParams", null)
            return
        } catch (error: JSONException) {
            reply.failure(mismatch(method), "invalidParams", null)
            return
        }

        reply.success(JSONObject().put("connected", RidesCarNavigator.isConnected()))
    }

    private fun mismatch(method: String): String = "The parameters of \"$method\" lack a field of the Lua API of the plugin \"rides-car\" or hold one of another type."

    companion object {
        // The context of the plugin, through which the session holds the engine, the map screen adds the car display and the navigator sends the events of the car.
        @Volatile var plugin: HaylenPluginContext? = null
    }
}
