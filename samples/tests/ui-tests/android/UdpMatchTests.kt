package com.haylen.app.uitests

import android.content.pm.PackageManager
import android.net.ConnectivityManager
import android.net.NetworkCapabilities
import android.os.Build
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assume.assumeTrue
import org.junit.Test

// NET-013: a match over UDP with the server of "ui-tests/server", which "haylen app test" plays on the computer that runs the tests. The match goes on as the same player while the device moves between Wi-Fi and mobile data, without joining again, and joins again as the same player after the app spent longer in the background than the server waits for a silent player. The emulator reaches the computer at 10.0.2.2, and a physical device has no address of it.
class UdpMatchTests : TestProjectCase() {
    companion object {
        const val PLAYER = "A player of the match"
        const val MESSAGES = "Messages in order"
        const val SERVER = "10.0.2.2:7400"
        // The messages of the server that show that the match goes on, about two seconds of it.
        const val MORE_MESSAGES = 20
        // The time in the background, longer than the 10 seconds after which the server ends the connection of a silent player and shorter than the 60 seconds in which it takes the player back.
        const val AWAY = 20_000L
        // Android 17 and later drop the packets to a local network, such as the one of the computer, of an app without this permission.
        const val LOCAL_NETWORK = "android.permission.ACCESS_LOCAL_NETWORK"
        const val LOCAL_NETWORK_API = 37
        // The values of the setting "wifi_on" of a device whose Wi-Fi is on, the second one in airplane mode.
        val WIFI_ON = listOf("1", "2")
        val HEARD = Regex("Messages back: (\\d+)\\.")
    }

    override val code = "NET-013"
    override val launchArguments: List<String>
        get() = super.launchArguments + listOf("--match-server", SERVER)
    override val grantedPermissions = if (Build.VERSION.SDK_INT >= LOCAL_NETWORK_API) listOf(LOCAL_NETWORK) else emptyList()

    // Whether the Wi-Fi of the device was on before the test changed it, or null while the test changed nothing.
    private var deviceWifi: Boolean? = null

    @After
    fun restoreWifi() {
        val enabled = deviceWifi ?: return
        device.executeShellCommand("svc wifi ${if (enabled) "enable" else "disable"}")
    }

    @Test
    fun theMatchGoesOnWhileTheDeviceChangesItsNetwork() {
        assumeServer()
        val features = instrumentation.context.packageManager
        val changes = features.hasSystemFeature(PackageManager.FEATURE_WIFI) && features.hasSystemFeature(PackageManager.FEATURE_TELEPHONY)
        assumeTrue("The device has either no Wi-Fi or no mobile data, so its network cannot change.", changes)

        deviceWifi = device.executeShellCommand("settings get global wifi_on").trim() in WIFI_ON
        useNetwork("enable", NetworkCapabilities.TRANSPORT_WIFI)
        val player = expectCheck(PLAYER, containing = "Joins: 1.")
        expectMoreMessages()
        useNetwork("disable", NetworkCapabilities.TRANSPORT_CELLULAR)
        expectMoreMessages()
        useNetwork("enable", NetworkCapabilities.TRANSPORT_WIFI)
        expectMoreMessages()
        assertEquals("The player joined the match again after the network changed.", player, expectCheck(PLAYER))
    }

    @Test
    fun thePlayerComesBackToTheMatchFromTheBackground() {
        assumeServer()
        val player = expectCheck(PLAYER, containing = "Joins: 1.").substringBefore(" Joins:")
        expectMoreMessages()
        goHome()
        Thread.sleep(AWAY)
        returnToApp()
        expectCheck(PLAYER, containing = "${player.substringAfterLast(". ")} Joins: 2.")
        expectMoreMessages()
    }

    private fun assumeServer() {
        assumeTrue("Only the emulator has an address of the computer that runs the tests, whose server plays the match.", isEmulator())
    }

    // Turns Wi-Fi on or off and waits until the network that the apps use is the one of the transport.
    private fun useNetwork(wifi: String, transport: Int) {
        device.executeShellCommand("svc wifi $wifi")
        val networks = instrumentation.context.getSystemService(ConnectivityManager::class.java)
        waitUntil("The network of the device does not change after \"svc wifi $wifi\".") {
            networks.getNetworkCapabilities(networks.activeNetwork)?.hasTransport(transport) == true
        }
    }

    // Waits until the server sent more messages back than the check counts now, all of them in order.
    private fun expectMoreMessages() {
        val before = messagesBack()
        waitUntil("The server sends no more messages back after $before of them.") { messagesBack() >= before + MORE_MESSAGES }
    }

    private fun messagesBack(): Int {
        val line = expectCheck(MESSAGES, containing = "Messages back: ")
        return HEARD.find(line)?.groupValues?.get(1)?.toInt() ?: error("The check \"$MESSAGES\" counts no messages. It reads \"$line\".")
    }
}
