package com.haylen.plugins.ridescar

import android.text.SpannableString
import android.text.Spanned
import androidx.car.app.CarContext
import androidx.car.app.Screen
import androidx.car.app.model.Action
import androidx.car.app.model.DistanceSpan
import androidx.car.app.model.DurationSpan
import androidx.car.app.model.Header
import androidx.car.app.model.ItemList
import androidx.car.app.model.ListTemplate
import androidx.car.app.model.Row
import androidx.car.app.model.Template
import androidx.car.app.navigation.model.MapController
import androidx.car.app.navigation.model.MapWithContentTemplate
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.LifecycleOwner

// The previews of the trips beside the map: a list of the trips that the app hands over, each with its time, its distance and its route summary, and the button that starts the guidance of that trip. A tap on a trip shows its route on the map, which shows the first trip as the list opens, and going back closes the previews, so the map follows the car again.
class RidesCarRoutesScreen(carContext: CarContext) : Screen(carContext) {
    private var started = false

    init {
        lifecycle.addObserver(object : DefaultLifecycleObserver {
            override fun onCreate(owner: LifecycleOwner) {
                RidesCarNavigator.trips.firstOrNull()?.let { RidesCarNavigator.preview(it.id) }
            }

            override fun onDestroy(owner: LifecycleOwner) {
                if (!started) {
                    RidesCarNavigator.preview(null)
                }
            }
        })
    }

    override fun onGetTemplate(): Template {
        val trips = RidesCarNavigator.trips
        val header = Header.Builder().setTitle(TITLE).setStartHeaderAction(Action.BACK).build()
        val content = ListTemplate.Builder().setHeader(header)
        if (trips.isEmpty()) {
            content.setLoading(true)
        } else {
            val list = ItemList.Builder()
            for (trip in trips) {
                list.addItem(row(trip))
            }
            content.setSingleList(list.build())
        }

        val map = MapController.Builder().setMapActionStrip(RidesCarMapScreen.mapActions()).setPanModeListener(RidesCarMapScreen::panned)
        return MapWithContentTemplate.Builder().setContentTemplate(content.build()).setMapController(map.build()).build()
    }

    // A trip with its time and distance in the spans that the car formats, its summary, and the button that starts it.
    private fun row(trip: RidesCarNavigator.Trip): Row {
        val estimate = SpannableString("$ESTIMATE · $ESTIMATE")
        estimate.setSpan(DurationSpan.create(trip.seconds.toLong()), 0, 1, Spanned.SPAN_INCLUSIVE_INCLUSIVE)
        estimate.setSpan(DistanceSpan.create(RidesCarNavigator.displayed(trip.distance)), estimate.length - 1, estimate.length, Spanned.SPAN_INCLUSIVE_INCLUSIVE)
        val go = Action.Builder().setTitle(GO_TITLE).setIcon(RidesCarSymbols.go).setOnClickListener { start(trip.id) }.build()
        val row = Row.Builder().setTitle(trip.name).addText(estimate).addText("${trip.summary} · ${trip.details}")
        row.setOnClickListener { RidesCarNavigator.preview(trip.id) }
        row.addAction(go)
        return row.build()
    }

    private fun start(id: Int) {
        started = true
        RidesCarNavigator.startTrip(id)
        screenManager.pop()
    }

    companion object {
        const val TITLE = "Routes"
        const val GO_TITLE = "Go"

        // The character that a span of the time or of the distance of a trip replaces.
        const val ESTIMATE = "\u00a0"
    }
}
