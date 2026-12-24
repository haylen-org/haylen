package com.haylen.app.uitests

import android.content.pm.PackageManager
import androidx.test.uiautomator.By
import org.junit.Assert.assertTrue
import org.junit.Test

// GUI-016: the node of the control that holds the focus of the GUI reads as focused, as the node of a native control with the input focus does, and the directional pad moves it to the next control.
class FocusTests : TestProjectCase() {
    override val code = "GUI-016"

    @Test
    fun theNodeOfTheFocusedButtonReadsAsFocused() {
        waitForFocus("N5")
        // The first press on a device with a touch screen only shows the focus ring, and the second one moves the focus, while a television shows the ring from the start.
        if (!instrumentation.context.packageManager.hasSystemFeature(PackageManager.FEATURE_LEANBACK)) {
            device.pressDPadRight()
        }

        device.pressDPadRight()
        waitForFocus("N6")
        saveScreenshot("focus-moved")
    }

    // Waits until the node that reads as focused is the control with the label, and names the node that holds the focus instead when it never is.
    private fun waitForFocus(label: String) {
        var focused: String? = null
        val reached = poll {
            focused = labelOf(device.findObject(By.focused(true)))
            focused == label
        }
        assertTrue("The node \"$label\" does not read as focused, while \"$focused\" does. ${describeScreen()}", reached)
    }
}
