package com.haylen.app.uitests

import android.Manifest.permission.ACCESS_COARSE_LOCATION
import android.Manifest.permission.ACCESS_FINE_LOCATION
import java.util.Locale
import org.junit.Test

// PLG-017: after the permission dialog that the screen of the plugin shows, the plugin tells where the device is, which the runner simulates through test providers of the location, and shows a native map over the app at that place.
class LocationTests : TestProjectCase() {
    companion object {
        const val LATITUDE = 48.85837
        const val LONGITUDE = 2.29448
    }

    override val code = "PLG-017"
    override val revokedPermissions = listOf(ACCESS_FINE_LOCATION, ACCESS_COARSE_LOCATION)

    @Test
    fun thePlaceAndTheMapReachTheApp() {
        simulateLocation(LATITUDE, LONGITUDE)
        tap("Find the location")
        answerPermission(*ALLOW_LOCATION_WHILE_USING)
        expectCheck("The platform tells where the device is", containing = String.format(Locale.ROOT, "found %.5f, %.5f", LATITUDE, LONGITUDE))
        tap("Show the map")
        expectCheck("A native map shows over the app", containing = "placed a map drawn with")
        saveScreenshot("map")
    }
}
