package com.haylen.plugins.ridescar

import android.content.Intent
import android.content.res.Configuration
import androidx.car.app.Screen
import androidx.car.app.Session
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.LifecycleOwner
import dev.haylen.plugin.HaylenEngineHold

// A session of the car display, which holds the engine while it lasts, so Haylen Rides runs and draws its map in the car also while the phone shows another app, its screen is off or no activity of the app runs.
class RidesCarSession : Session() {
    private var hold: HaylenEngineHold? = null

    init {
        lifecycle.addObserver(object : DefaultLifecycleObserver {
            override fun onCreate(owner: LifecycleOwner) {
                val context = RidesCarPlugin.plugin ?: throw IllegalStateException("The plugin \"rides-car\" did not load, so the car display has no app to show.")
                hold = context.holdEngine(REASON)
            }

            override fun onDestroy(owner: LifecycleOwner) {
                hold?.release()
                hold = null
            }
        })
    }

    override fun onCreateScreen(intent: Intent): Screen = RidesCarMapScreen(carContext, lifecycle)

    // The night of the car changes the appearance of the display.
    override fun onCarConfigurationChanged(newConfiguration: Configuration) {
        RidesCarNavigator.mapScreen?.updateAppearance()
    }

    companion object {
        // The reason of the hold, which the app reads with `haylen.launchReason()` when the car started it.
        const val REASON = "car"
    }
}
