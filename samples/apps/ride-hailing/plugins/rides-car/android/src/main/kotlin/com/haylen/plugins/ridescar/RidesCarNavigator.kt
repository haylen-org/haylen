package com.haylen.plugins.ridescar

import android.graphics.BitmapFactory
import android.icu.util.LocaleData
import android.icu.util.ULocale
import androidx.car.app.model.CarColor
import androidx.car.app.model.CarIcon
import androidx.car.app.model.CarText
import androidx.car.app.model.DateTimeWithZone
import androidx.car.app.model.Distance
import androidx.car.app.navigation.NavigationManager
import androidx.car.app.navigation.NavigationManagerCallback
import androidx.car.app.navigation.model.LaneDirection
import androidx.car.app.navigation.model.Step
import androidx.car.app.navigation.model.TravelEstimate
import androidx.core.graphics.drawable.IconCompat
import org.json.JSONArray
import org.json.JSONObject
import java.util.TimeZone
import androidx.car.app.navigation.model.Lane as CarLane
import androidx.car.app.navigation.model.Maneuver as CarManeuver

// What Haylen Rides shows on the car display of Android Auto and Android Automotive OS: the trips that the routes screen previews and the guidance of the trip that drives, whose maneuvers and travel estimates come from the Lua route, with the buttons whose images the app renders. It keeps what the app hands over for the process, so a car display that opens later shows it at once. Everything runs on the main thread.
object RidesCarNavigator {
    class Trip(val id: Int, val name: String, val summary: String, val details: String, val distance: Double, val seconds: Double)

    class Lane(val angles: List<Double>, val highlighted: Double?, val preferred: Boolean)

    class Maneuver(val kind: String, val instruction: String, val shortInstruction: String, val road: String, val distance: Double, val seconds: Double, val lanes: List<Lane>)

    class Guidance(val trip: Int, val maneuvers: List<Maneuver>)

    class Progress(val maneuver: Int, val distance: Double, val seconds: Double, val tripDistance: Double, val tripSeconds: Double)

    // The units of the distances that the car shows, and the round steps of the short ones.
    private const val METERS_PER_KILOMETER = 1000.0
    private const val METERS_PER_MILE = 1609.344
    private const val METERS_PER_FOOT = 0.3048
    private const val METER_STEP = 10.0
    private const val FOOT_STEP = 50.0

    var trips: List<Trip> = emptyList()
        private set
    var guidance: Guidance? = null
        private set
    var progress: Progress? = null
        private set
    // The steps of the maneuvers of the guidance, with their symbols, which the car shows as they are.
    var steps: List<Step> = emptyList()
        private set
    // The glyph of each button, which the car draws on a button of its own and tints like its own icons, by day and by night alike.
    var buttonImages: Map<String, CarIcon> = emptyMap()
        private set

    // The map screen of the session that shows now, and the navigation manager of its car, which the guidance tells when it starts and ends.
    var mapScreen: RidesCarMapScreen? = null
    var navigation: NavigationManager? = null

    fun isConnected(): Boolean = mapScreen != null

    fun setTrips(list: List<Trip>) {
        trips = list
        mapScreen?.invalidate()
    }

    fun start(value: Guidance) {
        require(trips.any { it.id == value.trip }) { "The trip ${value.trip} is not one of the trips that \"setTrips\" handed over." }
        require(value.maneuvers.isNotEmpty()) { "The guidance of the trip ${value.trip} needs at least one maneuver." }

        guidance = value
        progress = null
        steps = value.maneuvers.map(::step)
        navigation?.navigationStarted()
        mapScreen?.invalidate()
    }

    fun update(value: Progress) {
        if (guidance == null) {
            return
        }

        progress = value
        mapScreen?.invalidate()
    }

    // Android Auto ends the navigation the same way for an arrival and a cancellation.
    fun end() {
        if (guidance != null) {
            navigation?.navigationEnded()
        }
        clearGuidance()
    }

    fun setButtonImages(images: Map<String, CarIcon>) {
        buttonImages = buttonImages + images
        mapScreen?.invalidate()
    }

    // A session of the car connected, so the guidance that drives already shows there as navigation.
    fun connect(screen: RidesCarMapScreen, manager: NavigationManager) {
        mapScreen = screen
        navigation = manager
        manager.setNavigationManagerCallback(object : NavigationManagerCallback {
            override fun onStopNavigation() {
                clearGuidance()
                send("guidanceEnded", JSONObject())
            }
        })
        if (guidance != null) {
            manager.navigationStarted()
        }
    }

    fun disconnect(screen: RidesCarMapScreen) {
        if (mapScreen !== screen) {
            return
        }

        mapScreen = null
        navigation = null
    }

    // The driver ends the guidance with the button of the car display.
    fun endByDriver() {
        navigation?.navigationEnded()
        clearGuidance()
        send("guidanceEnded", JSONObject())
    }

    // The driver starts a trip from its preview, which closes the previews.
    fun startTrip(id: Int) {
        send("preview", JSONObject())
        send("tripStarted", JSONObject().put("trip", id))
    }

    fun preview(id: Int?) {
        send("preview", if (id == null) JSONObject() else JSONObject().put("trip", id))
    }

    // A pinch or a zoom button zooms the map, by its factor or by a step.
    fun zoom(direction: String) {
        send("zoom", JSONObject().put("direction", direction))
    }

    fun zoomBy(factor: Float) {
        send("zoom", JSONObject().put("factor", factor.toDouble()))
    }

    fun recenter() {
        send("recenter", JSONObject())
    }

    // The travel estimate of a distance and a time from now, with the arrival in the time zone of the phone.
    fun estimate(meters: Double, seconds: Double): TravelEstimate {
        val arrival = DateTimeWithZone.create(System.currentTimeMillis() + (seconds * 1000).toLong(), TimeZone.getDefault())
        return TravelEstimate.Builder(displayed(meters), arrival).setRemainingTimeSeconds(seconds.toLong()).build()
    }

    // Shows a distance in the units and the steps that the person reads on the road, kilometers or miles to a tenth and meters or feet below one of them to a round step, since the car shows a distance as it carries it.
    fun displayed(meters: Double): Distance {
        val imperial = LocaleData.getMeasurementSystem(ULocale.getDefault()) != LocaleData.MeasurementSystem.SI
        val long = meters / if (imperial) METERS_PER_MILE else METERS_PER_KILOMETER
        if (long >= 1) {
            return Distance.create(Math.round(long * 10) / 10.0, if (imperial) Distance.UNIT_MILES else Distance.UNIT_KILOMETERS)
        }

        val short = if (imperial) meters / METERS_PER_FOOT else meters
        val step = if (imperial) FOOT_STEP else METER_STEP
        return Distance.create(Math.round(short / step) * step, if (imperial) Distance.UNIT_FEET else Distance.UNIT_METERS)
    }

    private fun clearGuidance() {
        guidance = null
        progress = null
        steps = emptyList()
        mapScreen?.invalidate()
    }

    // The step of a maneuver: its instruction, the short one where the long one does not fit, the turn with its symbol, the road after it and the lanes before it, with the lane to take.
    private fun step(maneuver: Maneuver): Step {
        val cue = CarText.Builder(maneuver.instruction).addVariant(maneuver.shortInstruction).build()
        val type = when (maneuver.kind) {
            "left" -> CarManeuver.TYPE_TURN_NORMAL_LEFT
            "right" -> CarManeuver.TYPE_TURN_NORMAL_RIGHT
            else -> CarManeuver.TYPE_DESTINATION
        }
        val turn = CarManeuver.Builder(type).setIcon(RidesCarSymbols.maneuver(maneuver.kind)).build()
        val step = Step.Builder(cue).setManeuver(turn).setRoad(maneuver.road)
        if (maneuver.lanes.isEmpty()) {
            return step.build()
        }

        for (lane in maneuver.lanes) {
            val directions = CarLane.Builder()
            for (angle in lane.angles) {
                directions.addDirection(LaneDirection.create(laneShape(angle), lane.preferred && lane.highlighted == angle))
            }
            step.addLane(directions.build())
        }
        step.setLanesImage(RidesCarSymbols.lanes(maneuver.lanes))
        return step.build()
    }

    private fun laneShape(angle: Double): Int = when (angle) {
        -90.0 -> LaneDirection.SHAPE_NORMAL_LEFT
        0.0 -> LaneDirection.SHAPE_STRAIGHT
        90.0 -> LaneDirection.SHAPE_NORMAL_RIGHT
        else -> LaneDirection.SHAPE_UNKNOWN
    }

    private fun send(event: String, payload: JSONObject) {
        RidesCarPlugin.plugin?.emit(event, payload)
    }

    // Reads `{trips = [{id, name, summary, details, distance, seconds}]}`, and throws an `IllegalArgumentException` that says what is wrong.
    fun readTrips(params: JSONObject): List<Trip> {
        val list = params.optJSONArray("trips") ?: throw IllegalArgumentException("The method \"setTrips\" needs a list of trips.")
        return objects(list).map { Trip(it.getInt("id"), it.getString("name"), it.getString("summary"), it.getString("details"), it.getDouble("distance"), it.getDouble("seconds")) }
    }

    fun readGuidance(params: JSONObject): Guidance {
        val list = params.optJSONArray("maneuvers") ?: throw IllegalArgumentException("The method \"startGuidance\" needs a list of maneuvers.")
        val maneuvers = objects(list).map { entry ->
            val lanes = entry.optJSONArray("lanes")?.let(::objects)?.map(::readLane) ?: emptyList()
            Maneuver(entry.getString("kind"), entry.getString("instruction"), entry.getString("shortInstruction"), entry.getString("road"), entry.getDouble("distance"), entry.getDouble("seconds"), lanes)
        }
        return Guidance(params.getInt("trip"), maneuvers)
    }

    fun readProgress(params: JSONObject): Progress {
        return Progress(params.getInt("maneuver"), params.getDouble("distance"), params.getDouble("seconds"), params.getDouble("tripDistance"), params.getDouble("tripSeconds"))
    }

    // Reads `{scale, images = [{name, style, png}]}` and decodes every image, so the main thread only shows them. The car tints the glyph, so the image of the day serves the night too.
    fun readButtonImages(params: JSONObject): Map<String, CarIcon> {
        val scale = params.optDouble("scale")
        val list = params.optJSONArray("images")
        if (list == null || scale.isNaN() || scale <= 0) {
            throw IllegalArgumentException("The method \"setButtonImages\" needs a scale and a list of images.")
        }

        val styles = mutableMapOf<String, MutableMap<String, CarIcon>>()
        for (entry in objects(list)) {
            val name = entry.optString("name")
            val style = entry.optString("style")
            val bytes = entry.opt("png") as? ByteArray
            val bitmap = bytes?.let { BitmapFactory.decodeByteArray(it, 0, it.size) }
            if (name.isEmpty() || (style != "light" && style != "dark") || bitmap == null) {
                throw IllegalArgumentException("Every image of \"setButtonImages\" needs a name, the style \"light\" or \"dark\" and the bytes of a PNG file.")
            }
            styles.getOrPut(name) { mutableMapOf() }[style] = CarIcon.Builder(IconCompat.createWithBitmap(bitmap)).setTint(CarColor.DEFAULT).build()
        }

        return styles.mapValues { (name, images) ->
            if ("dark" !in images) {
                throw IllegalArgumentException("The button \"$name\" of \"setButtonImages\" needs an image for the style \"dark\".")
            }
            images["light"] ?: throw IllegalArgumentException("The button \"$name\" of \"setButtonImages\" needs an image for the style \"light\".")
        }
    }

    private fun readLane(entry: JSONObject): Lane {
        val angles = entry.getJSONArray("angles")
        val highlighted = if (entry.has("highlighted")) entry.getDouble("highlighted") else null
        return Lane((0 until angles.length()).map { angles.getDouble(it) }, highlighted, entry.optBoolean("preferred"))
    }

    private fun objects(list: JSONArray): List<JSONObject> = (0 until list.length()).map { list.getJSONObject(it) }
}
