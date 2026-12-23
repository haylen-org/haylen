package com.haylen.plugins.homewatch.wear

import org.json.JSONArray
import org.json.JSONObject

// The home as the app of the phone describes it: the scene that is active and the rooms with their devices.
data class HomeState(val scene: String, val rooms: List<Room>) {
    data class Device(val id: String, val kind: String, val name: String, val on: Boolean, val state: String)

    data class Room(val id: String, val name: String, val devices: List<Device>)

    companion object {
        // Throws a `JSONException` for a text that is no home.
        fun parse(text: String): HomeState {
            val home = JSONObject(text)
            return HomeState(home.getString("scene"), objects(home.getJSONArray("rooms")).map(::room))
        }

        private fun room(room: JSONObject): Room = Room(room.getString("id"), room.getString("name"), objects(room.getJSONArray("devices")).map(::device))

        private fun device(device: JSONObject): Device =
            Device(device.getString("id"), device.getString("kind"), device.getString("name"), device.getBoolean("on"), device.getString("state"))

        private fun objects(array: JSONArray): List<JSONObject> = List(array.length(), array::getJSONObject)
    }
}
