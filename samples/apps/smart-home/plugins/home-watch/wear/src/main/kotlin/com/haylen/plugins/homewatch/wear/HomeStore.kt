package com.haylen.plugins.homewatch.wear

import android.content.ComponentName
import android.content.Context
import android.content.SharedPreferences
import androidx.core.content.edit
import androidx.wear.tiles.TileService
import androidx.wear.watchface.complications.datasource.ComplicationDataSourceUpdateRequester

// The last state of the home that the phone sent, which the watch keeps, so the app, the tile and the complication show it while the phone is out of reach. Whatever brings a new state writes it here, and the app follows the store.
class HomeStore(private val context: Context) {
    companion object {
        private const val FILE = "home"
        private const val HOME = "home"
        private const val GLANCE = "glance"
    }

    private val kept: SharedPreferences = context.getSharedPreferences(FILE, Context.MODE_PRIVATE)

    fun home(): HomeState? = kept.getString(HOME, null)?.let(HomeState::parse)

    fun glance(): HomeGlance? = kept.getString(GLANCE, null)?.let(HomeGlance::parse)

    // Keeps the state and asks the system to draw the tile and the complication again when the glance changed. Throws a `JSONException` for texts that this version of the app does not understand and keeps the state before them.
    fun keep(home: String, glance: String) {
        HomeState.parse(home)
        HomeGlance.parse(glance)
        val glanceChanged = kept.getString(GLANCE, null) != glance
        kept.edit {
            putString(HOME, home)
            putString(GLANCE, glance)
        }

        if (glanceChanged) {
            TileService.getUpdater(context).requestUpdate(HomeTileService::class.java)
            ComplicationDataSourceUpdateRequester.create(context, ComponentName(context, HomeComplicationService::class.java)).requestUpdateAll()
        }
    }

    // The system holds the listener weakly, so whoever follows the store keeps it.
    fun follow(listener: SharedPreferences.OnSharedPreferenceChangeListener) {
        kept.registerOnSharedPreferenceChangeListener(listener)
    }

    fun unfollow(listener: SharedPreferences.OnSharedPreferenceChangeListener) {
        kept.unregisterOnSharedPreferenceChangeListener(listener)
    }
}
