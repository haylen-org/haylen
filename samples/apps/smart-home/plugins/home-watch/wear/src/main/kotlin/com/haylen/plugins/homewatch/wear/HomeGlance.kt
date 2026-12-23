package com.haylen.plugins.homewatch.wear

import org.json.JSONObject

// The few readings of the home that the tile and the complication show.
data class HomeGlance(val scene: String, val lightsOn: Int, val lights: Int, val doorsLocked: Int, val doors: Int) {
    companion object {
        // What the pickers of the system show before the phone sent anything.
        val SAMPLE = HomeGlance(scene = "Arrive home", lightsOn = 9, lights = 11, doorsLocked = 2, doors = 3)

        // Throws a `JSONException` for a text that is no glance.
        fun parse(text: String): HomeGlance {
            val glance = JSONObject(text)
            return HomeGlance(glance.getString("scene"), glance.getInt("lightsOn"), glance.getInt("lights"), glance.getInt("doorsLocked"), glance.getInt("doors"))
        }
    }
}
