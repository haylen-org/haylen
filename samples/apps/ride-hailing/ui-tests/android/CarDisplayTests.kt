package com.haylen.app.uitests

import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.Rect
import androidx.test.uiautomator.By
import org.junit.After
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.util.regex.Pattern
import kotlin.math.abs

// The car display of Android Automotive OS shows the city map that Haylen Rides draws on the surface of the navigation template of the Car App Library, while the window of the app on the phone side stays in the background. The test runs the car at night, whose map draws the route and the car in the yellow of the app, so the yellow pixels tell the route of a trip from the car alone. It previews the trips, starts the first one, follows the guidance and checks that the map keeps moving with the car, then ends the guidance.
class CarDisplayTests : HaylenUiTestCase() {
    companion object {
        const val CAR_ACTIVITY = "androidx.car.app.activity.CarAppActivity"
        // The yellow of the route and of the car at night, and how far a pixel of it may stray from that yellow.
        const val YELLOW = 0xFFC629
        const val YELLOW_TOLERANCE = 60
        // The route of a trip makes at least this many times the yellow pixels of the car alone.
        const val ROUTE_SHARE = 3
        // The share of the pixels of the map that must change between two captures a few seconds apart while the car drives.
        const val MOVED_SHARE = 0.01
        const val DRIVE_MILLISECONDS = 3_000L
        // The buttons and texts of the car display.
        const val ROUTES = "Routes"
        // The host of the car draws the button that starts a trip as an icon at the end of the row of the trip, without a text, so the test finds it by the view of the action of a row.
        val GO: Pattern = Pattern.compile(".*:id/car_ui_list_item_action_container")
        const val END = "End"
        const val TURN = "Turn "
        const val ARRIVE = "Arrive"
    }

    override val startsApp = false

    @After
    fun dayAgain() {
        device.executeShellCommand("cmd uimode night no")
    }

    @Test
    fun theCarDisplayShowsTheCityMapAndTheRouteOfATripWithTheAppInTheBackground() {
        val automotive = instrumentation.context.packageManager.hasSystemFeature(PackageManager.FEATURE_AUTOMOTIVE)
        assumeTrue("Only Android Automotive OS shows the car display of the Car App Library without the Android Auto app of Google Play.", automotive)

        // The window of the app opens first, and the car display then covers it, so the app draws the car display from the background.
        device.executeShellCommand("cmd uimode night yes")
        launchApp(emptyList())
        waitForApp()
        device.executeShellCommand("am start -n $identifier/$CAR_ACTIVITY")
        waitFor(ROUTES)
        waitUntil("The window of the app does not stop behind the car display.") { isStopped("dev.haylen.HaylenActivity") }

        // The window of the app draws into a surface view of its own, so the only one left once that window stopped is the map.
        val area = waitFor(By.clazz("android.view.SurfaceView").pkg(identifier), "the map of the car display").visibleBounds

        val car = settledYellow(area, "The map of the car display does not show the car.")
        saveScreenshot("car-display")

        tap(ROUTES)
        val go = waitFor(By.res(GO), "the button that starts the first trip")
        val previewed = settledYellow(area, "The map does not show the route of the previewed trip.")
        saveScreenshot("car-display-routes")
        assertTrue("The map does not show the route of the previewed trip: it holds $previewed yellow pixels against $car for the car alone.", previewed > car * ROUTE_SHARE)

        go.click()
        val maneuver = waitFor(Pattern.compile("^($TURN|$ARRIVE).*"))
        val guided = settledYellow(area, "The map does not show the route of the trip that drives.")
        saveScreenshot("car-display-guidance")
        assertTrue("The map does not show the route of the trip that drives: it holds $guided yellow pixels against $car for the car alone.", guided > car * ROUTE_SHARE)

        val before = capture(area)
        Thread.sleep(DRIVE_MILLISECONDS)
        val after = capture(area)
        val moved = changed(before, after)
        assertTrue("The map of the car display does not follow the car of \"${labelOf(maneuver)}\": $moved of the pixels changed in ${DRIVE_MILLISECONDS / 1000} seconds.", moved > MOVED_SHARE)

        tap(END)
        waitFor(ROUTES)
    }

    // Whether the activity of the app is stopped, as the activity manager reports it.
    private fun isStopped(activity: String): Boolean {
        val report = device.executeShellCommand("dumpsys activity activities $identifier")
        val record = report.substringAfter("$identifier/$activity", "").substringBefore("Hist #")
        return record.contains("state=STOPPED")
    }

    // The yellow pixels of the map once two captures in a row agree on them within a tenth.
    private fun settledYellow(area: Rect, message: String): Int {
        var last = -1
        var found = 0
        val steady = poll {
            val current = yellow(capture(area))
            val agrees = current > 0 && last > 0 && abs(current - last) * 10 <= last
            last = current
            found = current
            agrees
        }
        assertTrue(message, steady)
        return found
    }

    private fun yellow(picture: Bitmap): Int {
        var count = 0
        for (y in 0 until picture.height) {
            for (x in 0 until picture.width) {
                if (isYellow(picture.getPixel(x, y))) {
                    ++count
                }
            }
        }
        return count
    }

    // The share of the pixels that differ between two captures of the same size.
    private fun changed(first: Bitmap, second: Bitmap): Double {
        var count = 0
        for (y in 0 until first.height) {
            for (x in 0 until first.width) {
                if (first.getPixel(x, y) != second.getPixel(x, y)) {
                    ++count
                }
            }
        }
        return count.toDouble() / (first.width * first.height)
    }

    private fun capture(area: Rect): Bitmap {
        val screen = instrumentation.uiAutomation.takeScreenshot() ?: error("The system took no screenshot.")
        return Bitmap.createBitmap(screen, area.left, area.top, area.width(), area.height())
    }

    private fun isYellow(pixel: Int): Boolean {
        val red = abs(Color.red(pixel) - Color.red(YELLOW))
        val green = abs(Color.green(pixel) - Color.green(YELLOW))
        val blue = abs(Color.blue(pixel) - Color.blue(YELLOW))
        return red + green + blue < YELLOW_TOLERANCE
    }
}
