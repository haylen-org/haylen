package com.haylen.plugins.homewatch.wear

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.viewModels

// The watch app of Haylen Home, which lists the rooms of the home and turns their devices on and off through the app of the phone. It asks for the state of the home each time it comes to the front.
class HomeWatchActivity : ComponentActivity() {
    private val link: HomeWatchLink by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { HomeRoomsView.Screen(link) }
    }

    override fun onStart() {
        super.onStart()
        link.refresh()
    }
}
