package com.haylen.app.uitests

import android.os.Build
import android.os.ParcelFileDescriptor
import java.io.OutputStream
import java.util.regex.Pattern
import org.junit.After
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Test

// INP-005: a controller of the list of known controllers has its buttons where the list puts them, and one that the list does not hold keeps the places that Android gives them. The command "uinput" of Android makes each controller out of the keys and the axes that it reports, so the test needs no hardware.
class GamepadTests : TestProjectCase() {
    companion object {
        // The numbers that Linux gives the buttons of a controller, and those of its sticks, triggers and hat.
        const val KEY_A = 304
        const val KEY_B = 305
        const val KEY_X = 307
        const val KEY_Y = 308
        const val KEY_L2 = 312
        val KEYS = listOf(KEY_A, KEY_B, KEY_X, KEY_Y, 310, 311, KEY_L2, 313, 314, 315, 316, 317, 318)
        val STICKS = listOf(0, 1, 2, 5)
        val TRIGGERS = listOf(9, 10)
        val HAT = listOf(16, 17)
        // The requests of "uinput" that name the kinds of events, the keys and the axes of a device, and the kinds of events of keys and axes.
        const val SET_EVENTS = 100
        const val SET_KEYS = 101
        const val SET_AXES = 103
        const val EVENT_KEY = 1
        const val EVENT_AXIS = 3
    }

    override val code = "INP-005"

    private var controller: ParcelFileDescriptor? = null
    private var orders: OutputStream? = null

    @Before
    fun requireVirtualControllers() {
        assumeTrue("The command \"uinput\" comes with Android 12 and later.", Build.VERSION.SDK_INT >= Build.VERSION_CODES.S)
    }

    // The device leaves once the command has no more orders to read.
    @After
    fun disconnect() {
        orders?.close()
        controller?.close()
    }

    // The 8BitDo SF30 Pro names its buttons by its labels, whose B lies at the bottom, and tells its triggers as keys.
    @Test
    fun aKnownControllerHasItsButtonsWhereTheListPutsThem() {
        connect("Haylen Known Controller", 0x2DC8, 0x6000)

        expectHeld(KEY_B, "south")
        expectHeld(KEY_Y, "west")
        expectHeld(KEY_X, "north")
        expectHeld(KEY_L2, "leftTrigger")
    }

    @Test
    fun anotherControllerKeepsThePlacesOfAndroid() {
        connect("Haylen Other Controller", 0x1209, 0x0001)

        expectHeld(KEY_A, "south")
        expectHeld(KEY_X, "west")
        expectHeld(KEY_Y, "north")
    }

    private fun connect(name: String, vendor: Int, product: Int) {
        val (answers, input) = instrumentation.uiAutomation.executeShellCommandRw("uinput -")
        controller = answers
        orders = ParcelFileDescriptor.AutoCloseOutputStream(input)

        val setup = listOf(SET_EVENTS to listOf(EVENT_KEY, EVENT_AXIS), SET_KEYS to KEYS, SET_AXES to STICKS + TRIGGERS + HAT)
        val configuration = setup.joinToString(",") { (type, data) -> """{"type":$type,"data":$data}""" }
        val axes = (STICKS.map { describe(it, -32768, 32767) } + TRIGGERS.map { describe(it, 0, 255) } + HAT.map { describe(it, -1, 1) }).joinToString(",")
        send("""{"id":1,"command":"register","name":"$name","vid":$vendor,"pid":$product,"bus":"bluetooth","configuration":[$configuration],"abs_info":[$axes]}""")
        waitFor(Pattern.compile("1 gamepad is connected, .* Nothing is held\\."))
    }

    private fun describe(axis: Int, minimum: Int, maximum: Int): String =
        """{"code":$axis,"info":{"value":0,"minimum":$minimum,"maximum":$maximum,"fuzz":0,"flat":0,"resolution":0}}"""

    // Holds the button until the app tells what it takes it for, and then lets it go.
    private fun expectHeld(key: Int, control: String) {
        press(key, true)
        waitFor(Pattern.compile("1 gamepad is connected, .* Held now: $control\\."))
        press(key, false)
        waitFor(Pattern.compile("1 gamepad is connected, .* Nothing is held\\."))
    }

    private fun press(key: Int, down: Boolean) {
        send("""{"id":1,"command":"inject","events":[$EVENT_KEY,$key,${if (down) 1 else 0},0,0,0]}""")
    }

    private fun send(order: String) {
        val stream = checkNotNull(orders) { "No virtual controller is connected." }
        stream.write((order + "\n").toByteArray())
        stream.flush()
    }
}
