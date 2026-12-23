package com.haylen.plugins.homewatch.wear

import android.app.Application
import android.content.SharedPreferences
import android.os.Handler
import android.os.Looper
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import com.google.android.gms.common.api.ApiException
import com.google.android.gms.wearable.CapabilityClient
import com.google.android.gms.wearable.Wearable
import com.google.android.gms.wearable.WearableStatusCodes
import java.util.UUID
import org.json.JSONException
import org.json.JSONObject

// The link of the watch app to the app of the phone, which lives on the main thread. A request goes to the phone that names the capability of the app and wakes the app there in the background, and its answer brings the new state of the home. A request without an answer ends after `ANSWER_SECONDS`, such as when the system ended the app of the phone in between, so no switch waits for good.
class HomeWatchLink(application: Application) : AndroidViewModel(application) {
    companion object {
        const val OTHER_VERSION = "Update the app on the phone and on the watch, which do not understand each other."
        private const val CAPABILITY = "home_panel"
        private const val REQUEST_PATH = "/home/request"
        // Longer than the bound of the phone, whose sentence says more.
        private const val ANSWER_SECONDS = 30L
    }

    // A request that waits for its answer, with the device that it turns on or off, if any.
    private class Request(val device: String?, val bound: Runnable)

    private val store = HomeStore(application)
    private val main = Handler(Looper.getMainLooper())
    private val waiting = mutableStateMapOf<String, Request>()
    private val follower = SharedPreferences.OnSharedPreferenceChangeListener { _, _ -> home = store.home() }

    var home: HomeState? by mutableStateOf(store.home())
        private set

    // What went wrong with the last request, until the next one gets its answer.
    var problem: String? by mutableStateOf(null)
        private set

    init {
        store.follow(follower)
    }

    override fun onCleared() {
        store.unfollow(follower)
        waiting.values.forEach { main.removeCallbacks(it.bound) }
    }

    fun isWaiting(device: HomeState.Device): Boolean = waiting.values.any { it.device == device.id }

    // Asks the phone for the state of the home.
    fun refresh() {
        send(null, JSONObject())
    }

    // Asks the phone to turn the device on or off. The switch follows the state that comes back, so it never shows what the home did not do, and a device takes one request at a time.
    fun turn(device: HomeState.Device, on: Boolean) {
        if (!isWaiting(device)) {
            send(device.id, JSONObject().put("device", device.id).put("on", on))
        }
    }

    private fun send(device: String?, request: JSONObject) {
        val id = UUID.randomUUID().toString()
        val bound = Runnable { end(id, "The phone did not answer. Try again.") }
        waiting[id] = Request(device, bound)
        main.postDelayed(bound, ANSWER_SECONDS * 1_000)

        val capabilities = Wearable.getCapabilityClient(getApplication<Application>())
        capabilities.getCapability(CAPABILITY, CapabilityClient.FILTER_REACHABLE)
            .addOnSuccessListener { phones ->
                val phone = phones.nodes.firstOrNull { it.isNearby } ?: phones.nodes.firstOrNull()
                if (phone == null) {
                    end(id, "No phone with this app is in reach.")
                } else {
                    sendTo(phone.id, id, request.put("id", id))
                }
            }
            .addOnFailureListener { error -> end(id, sentence(error)) }
    }

    private fun sendTo(phone: String, id: String, request: JSONObject) {
        Wearable.getMessageClient(getApplication<Application>()).sendRequest(phone, REQUEST_PATH, request.toString().toByteArray())
            .addOnSuccessListener { answer -> take(id, JSONObject(String(answer))) }
            .addOnFailureListener { error -> end(id, sentence(error)) }
    }

    // Takes the answer of the phone: the state of the home or the sentence of a request that failed. An answer that comes after the bound of its request still brings the state.
    private fun take(id: String, answer: JSONObject) {
        if (answer.has("error")) {
            end(id, answer.getString("error"))
            return
        }

        try {
            store.keep(answer.getString("home"), answer.getString("glance"))
            end(id, null)
        } catch (error: JSONException) {
            end(id, OTHER_VERSION)
        }
    }

    // Ends the wait of a request with what went wrong, or with null once its answer arrived.
    private fun end(id: String, reason: String?) {
        waiting.remove(id)?.let { main.removeCallbacks(it.bound) }
        problem = reason
    }

    private fun sentence(error: Exception): String =
        if (error is ApiException && error.statusCode == WearableStatusCodes.TARGET_NODE_NOT_CONNECTED) {
            "The phone is out of reach."
        } else {
            "The phone did not take the request: ${error.localizedMessage}"
        }
}
