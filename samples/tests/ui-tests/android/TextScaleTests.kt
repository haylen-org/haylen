package com.haylen.app.uitests

import android.content.res.Configuration
import android.util.TypedValue
import java.util.Locale
import java.util.regex.Pattern
import kotlin.math.abs
import org.junit.After
import org.junit.Assert.assertTrue
import org.junit.Test

// GUI-040: the text of the UI takes the sizes that the system gives text of each family at every font scale, which Android 14 and newer grow less for large text than for small text. The test project measures the lines of its labels and prints the size each one draws at, and the test compares each size with the size that the system gives text of that size.
class TextScaleTests : TestProjectCase() {
    companion object {
        // The font scales of the settings of the system, from the normal size to the largest.
        val FONT_SCALES = listOf(1.0f, 1.3f, 2.0f)
        // A size of the line of the check, such as "title of 22.00 points draws at 25.30 points within 0.85 points", where the last size is what one pixel of the line of the label stands for.
        val SIZE: Pattern = Pattern.compile("(\\w+) of ([0-9.]+) points draws at ([0-9.]+) points within ([0-9.]+) points")
        // The families that the line measures.
        const val FAMILIES = 3
        // How far a size may lie from the size of the system, as a share of it, besides the size that one pixel of the line stands for.
        const val TOLERANCE = 0.01f
        const val CHECK = "The text follows the text size of the system"
    }

    override val code = "GUI-040"

    // The font scale that the device had before the test changed it, or "null" on a device whose settings hold none.
    private var deviceScale: String? = null

    @After
    fun restoreFontScale() {
        val scale = deviceScale ?: return
        device.executeShellCommand(if (scale == "null") "settings delete system font_scale" else "settings put system font_scale $scale")
    }

    @Test
    fun theTextOfTheUiTakesTheSizesOfTheSystem() {
        deviceScale = device.executeShellCommand("settings get system font_scale").trim()
        for (scale in FONT_SCALES) {
            setFontScale(scale)
            var line = ""
            val matched = poll {
                line = labelOf(check(CHECK)) ?: ""
                line.startsWith("Pass: ") && matchesSystem(line, scale)
            }
            assertTrue("At the font scale $scale the check reads \"$line\".", matched)
            saveScreenshot(String.format(Locale.ROOT, "text-scale-%.1f", scale))
        }
    }

    private fun setFontScale(scale: Float) {
        device.executeShellCommand(String.format(Locale.ROOT, "settings put system font_scale %.2f", scale))
    }

    // Whether every size of the line is the size that the system gives text of its size at the font scale, in density-independent pixels, which are the points of the UI on Android.
    private fun matchesSystem(line: String, scale: Float): Boolean {
        val context = instrumentation.targetContext
        val configuration = Configuration(context.resources.configuration)
        configuration.fontScale = scale
        val metrics = context.createConfigurationContext(configuration).resources.displayMetrics
        val matcher = SIZE.matcher(line)
        var count = 0
        while (matcher.find()) {
            val size = matcher.group(2)!!.toFloat()
            val drawn = matcher.group(3)!!.toFloat()
            val pixel = matcher.group(4)!!.toFloat()
            val system = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, size, metrics) / metrics.density
            if (abs(drawn - system) > system * TOLERANCE + pixel) {
                return false
            }
            count++
        }
        return count == FAMILIES
    }
}
