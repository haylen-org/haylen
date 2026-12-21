package com.haylen.plugins.ridescar

import android.graphics.Rect
import androidx.car.app.AppManager
import androidx.car.app.CarContext
import androidx.car.app.Screen
import androidx.car.app.SurfaceCallback
import androidx.car.app.SurfaceContainer
import androidx.car.app.model.Action
import androidx.car.app.model.ActionStrip
import androidx.car.app.model.Template
import androidx.car.app.navigation.NavigationManager
import androidx.car.app.navigation.model.NavigationTemplate
import androidx.car.app.navigation.model.RoutingInfo
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleOwner
import dev.haylen.plugin.HaylenDisplay

// The map screen of the car display: a navigation template whose map is the surface that the Car App Library hands the app, which the plugin adds as the display `rides-car.androidAuto` of the engine, so Haylen Rides draws its city map there. The action strip opens the routes or ends the guidance, the map buttons zoom and pan, the guidance shows the maneuvers of the trip that drives, the pans of the car reach the engine as the scroll of the display and the part of the map that the car leaves free becomes the work area of the display. Everything runs on the main thread.
class RidesCarMapScreen(carContext: CarContext, private val session: Lifecycle) : Screen(carContext), SurfaceCallback {
    private var display: HaylenDisplay? = null
    private var freeArea: Rect? = null

    // The display shows the app while the car shows the session, the map or a screen over it such as the routes, which stop the map screen, and not while the driver uses another app of the car.
    private val visibility = object : DefaultLifecycleObserver {
        override fun onStart(owner: LifecycleOwner) {
            display?.setForeground(true)
        }

        override fun onStop(owner: LifecycleOwner) {
            display?.setForeground(false)
        }
    }

    init {
        carContext.getCarService(AppManager::class.java).setSurfaceCallback(this)
        RidesCarNavigator.connect(this, carContext.getCarService(NavigationManager::class.java))
        session.addObserver(visibility)
        lifecycle.addObserver(object : DefaultLifecycleObserver {
            override fun onDestroy(owner: LifecycleOwner) {
                session.removeObserver(visibility)
                removeDisplay()
                RidesCarNavigator.disconnect(this@RidesCarMapScreen)
            }
        })
    }

    override fun onGetTemplate(): Template {
        val navigator = RidesCarNavigator
        val strip = ActionStrip.Builder()
        if (navigator.guidance != null) {
            strip.addAction(action(END_TITLE, "end") { navigator.endByDriver() })
        } else {
            strip.addAction(action(ROUTES_TITLE, "routes") { screenManager.push(RidesCarRoutesScreen(carContext)) })
        }

        val template = NavigationTemplate.Builder()
        template.setActionStrip(strip.build())
        template.setMapActionStrip(mapActions())
        template.setPanModeListener(::panned)
        routing()?.let { template.setNavigationInfo(it) }
        tripEstimate()?.let { template.setDestinationTravelEstimate(it) }
        return template.build()
    }

    override fun onSurfaceAvailable(surfaceContainer: SurfaceContainer) {
        // A container without a surface gives the engine nothing to draw into, so the display waits for a container with one.
        val surface = surfaceContainer.surface ?: return
        val context = RidesCarPlugin.plugin ?: throw IllegalStateException("The plugin \"rides-car\" did not load, so the car display has no app to show.")
        removeDisplay()
        val density = surfaceContainer.dpi / DENSITY_DPI
        val added = context.addDisplay(DISPLAY, TITLE, surface, surfaceContainer.width, surfaceContainer.height, density)
        display = added
        freeArea?.let { added.setWorkArea(it) }
        added.setAppearance(appearance())
        added.setForeground(session.currentState.isAtLeast(Lifecycle.State.STARTED))
    }

    // An empty area is one that the car does not know yet, which leaves the whole surface free.
    override fun onVisibleAreaChanged(visibleArea: Rect) {
        if (visibleArea.isEmpty) {
            return
        }

        freeArea = Rect(visibleArea)
        display?.setWorkArea(visibleArea)
    }

    // The display goes before its surface, since `remove` returns once the engine let go of the surface.
    override fun onSurfaceDestroyed(surfaceContainer: SurfaceContainer) {
        removeDisplay()
    }

    // The car reports how far the content moved since the last report against the move of the finger, so the display hands the engine the move of the finger.
    override fun onScroll(distanceX: Float, distanceY: Float) {
        display?.postScroll(-distanceX, -distanceY, HaylenDisplay.ScrollPhase.NONE)
    }

    override fun onScale(focusX: Float, focusY: Float, scaleFactor: Float) {
        RidesCarNavigator.zoomBy(scaleFactor)
    }

    // The night of the car changes the appearance of the display.
    fun updateAppearance() {
        display?.setAppearance(appearance())
    }

    private fun appearance(): HaylenDisplay.Appearance = if (carContext.isDarkMode) HaylenDisplay.Appearance.DARK else HaylenDisplay.Appearance.LIGHT

    // A button of the action strip with its title and its glyph.
    private fun action(title: String, image: String, onClick: () -> Unit): Action {
        val action = Action.Builder().setTitle(title).setOnClickListener(onClick)
        RidesCarNavigator.buttonImages[image]?.let { action.setIcon(it) }
        return action.build()
    }

    // The maneuver that comes next with the distance to it, and the one after it, while a trip drives.
    private fun routing(): RoutingInfo? {
        val steps = RidesCarNavigator.steps
        val progress = RidesCarNavigator.progress
        val index = (progress?.maneuver ?: 1) - 1
        val guidance = RidesCarNavigator.guidance ?: return null
        if (index !in steps.indices) {
            return null
        }

        val distance = progress?.distance ?: guidance.maneuvers[index].distance
        val routing = RoutingInfo.Builder().setCurrentStep(steps[index], RidesCarNavigator.displayed(distance))
        steps.getOrNull(index + 1)?.let { routing.setNextStep(it) }
        return routing.build()
    }

    private fun tripEstimate() = RidesCarNavigator.guidance?.let { guidance ->
        val progress = RidesCarNavigator.progress
        val distance = progress?.tripDistance ?: guidance.maneuvers.sumOf { it.distance }
        val seconds = progress?.tripSeconds ?: guidance.maneuvers.sumOf { it.seconds }
        RidesCarNavigator.estimate(distance, seconds)
    }

    private fun removeDisplay() {
        display?.remove()
        display = null
    }

    companion object {
        // The map buttons of the map and of the routes: the zoom buttons once their images arrived, and the button that pans the map.
        fun mapActions(): ActionStrip {
            val strip = ActionStrip.Builder()
            RidesCarNavigator.buttonImages["zoomIn"]?.let { strip.addAction(Action.Builder().setIcon(it).setOnClickListener { RidesCarNavigator.zoom("in") }.build()) }
            RidesCarNavigator.buttonImages["zoomOut"]?.let { strip.addAction(Action.Builder().setIcon(it).setOnClickListener { RidesCarNavigator.zoom("out") }.build()) }
            val pan = Action.Builder(Action.PAN)
            RidesCarNavigator.buttonImages["pan"]?.let { pan.setIcon(it) }
            strip.addAction(pan.build())
            return strip.build()
        }

        // The end of the panning brings the map back to the car.
        fun panned(active: Boolean) {
            if (!active) {
                RidesCarNavigator.recenter()
            }
        }

        // The display that the app lists as `rides-car.androidAuto`, with the title that `display.list()` shows.
        const val DISPLAY = "androidAuto"
        const val TITLE = "Car display"
        const val ROUTES_TITLE = "Routes"
        const val END_TITLE = "End"

        // The dots per inch of a point of the screen.
        const val DENSITY_DPI = 160F
    }
}
