package com.haylen.plugins.homewatch.wear

import android.app.PendingIntent
import android.content.Intent
import android.graphics.drawable.Icon
import androidx.wear.watchface.complications.data.ComplicationData
import androidx.wear.watchface.complications.data.ComplicationText
import androidx.wear.watchface.complications.data.ComplicationType
import androidx.wear.watchface.complications.data.LongTextComplicationData
import androidx.wear.watchface.complications.data.MonochromaticImage
import androidx.wear.watchface.complications.data.NoDataComplicationData
import androidx.wear.watchface.complications.data.PlainComplicationText
import androidx.wear.watchface.complications.data.RangedValueComplicationData
import androidx.wear.watchface.complications.data.ShortTextComplicationData
import androidx.wear.watchface.complications.datasource.ComplicationDataSourceService
import androidx.wear.watchface.complications.datasource.ComplicationRequest

// The complication of Haylen Home in each of its forms on the face: the lights that are on, with the scene and the doors where there is room for them. The store asks for new data whenever the glance changes, and a tap opens the app.
class HomeComplicationService : ComplicationDataSourceService() {
    override fun onComplicationRequest(request: ComplicationRequest, listener: ComplicationRequestListener) {
        val glance = HomeStore(this).glance()
        listener.onComplicationData(if (glance == null) NoDataComplicationData() else data(request.complicationType, glance))
    }

    override fun getPreviewData(type: ComplicationType): ComplicationData? = data(type, HomeGlance.SAMPLE)

    // The data of a form that the manifest lists, or null for any other one.
    private fun data(type: ComplicationType, glance: HomeGlance): ComplicationData? {
        val lights = text("${glance.lightsOn} of ${glance.lights} lights on")
        val doors = "${glance.doorsLocked} of ${glance.doors} doors locked"
        val symbol = MonochromaticImage.Builder(Icon.createWithResource(this, R.drawable.lights)).build()
        val count = text(glance.lightsOn.toString())

        return when (type) {
            ComplicationType.SHORT_TEXT -> ShortTextComplicationData.Builder(count, lights).setMonochromaticImage(symbol).setTapAction(open()).build()

            ComplicationType.RANGED_VALUE -> {
                val most = glance.lights.coerceAtLeast(1).toFloat()
                RangedValueComplicationData.Builder(glance.lightsOn.toFloat(), 0.0f, most, lights).setText(count).setMonochromaticImage(symbol).setTapAction(open()).build()
            }

            ComplicationType.LONG_TEXT -> {
                val readings = "${glance.lightsOn} of ${glance.lights} lights on, $doors"
                LongTextComplicationData.Builder(text(readings), text("${glance.scene}, $readings")).setTitle(text(glance.scene)).setMonochromaticImage(symbol).setTapAction(open()).build()
            }

            else -> null
        }
    }

    private fun text(value: String): ComplicationText = PlainComplicationText.Builder(value).build()

    private fun open(): PendingIntent = PendingIntent.getActivity(this, 0, Intent(this, HomeWatchActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
}
