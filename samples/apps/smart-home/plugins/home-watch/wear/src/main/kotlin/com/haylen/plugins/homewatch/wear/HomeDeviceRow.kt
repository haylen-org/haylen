package com.haylen.plugins.homewatch.wear

import androidx.annotation.DrawableRes
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.wear.compose.material3.Icon
import androidx.wear.compose.material3.SurfaceTransformation
import androidx.wear.compose.material3.SwitchButton
import androidx.wear.compose.material3.SwitchButtonColors
import androidx.wear.compose.material3.SwitchButtonDefaults
import androidx.wear.compose.material3.Text

// A device of a room: its symbol in the color of its kind, its name with what it does now and the switch that turns it on or off.
object HomeDeviceRow {
    @Composable
    fun Row(room: HomeState.Room, device: HomeState.Device, link: HomeWatchLink, modifier: Modifier, transformation: SurfaceTransformation) {
        val waits = link.isWaiting(device)
        val state = if (waits) "Asking the phone" else device.state
        val description = "${room.name} ${device.name.lowercase()}, $state"

        SwitchButton(
            checked = device.on,
            onCheckedChange = { on -> link.turn(device, on) },
            modifier = modifier.semantics { contentDescription = description },
            enabled = !waits,
            colors = colors(device.kind),
            transformation = transformation,
            icon = { Icon(painterResource(symbol(device.kind)), contentDescription = null) },
            secondaryLabel = { Text(state) },
            label = { Text(device.name) },
        )
    }

    @Composable
    private fun colors(kind: String): SwitchButtonColors {
        val color = color(kind)
        return SwitchButtonDefaults.switchButtonColors(
            checkedContainerColor = HomePalette.RAISED,
            checkedContentColor = Color.White,
            checkedSecondaryContentColor = HomePalette.MUTED,
            checkedIconColor = color,
            checkedThumbColor = Color.Black,
            checkedThumbIconColor = color,
            checkedTrackColor = color,
            checkedTrackBorderColor = color,
            uncheckedContainerColor = HomePalette.RAISED,
            uncheckedContentColor = Color.White,
            uncheckedSecondaryContentColor = HomePalette.MUTED,
            uncheckedIconColor = HomePalette.MUTED,
        )
    }

    @DrawableRes
    private fun symbol(kind: String): Int = when (kind) {
        "blinds" -> R.drawable.blinds
        "washer" -> R.drawable.washer
        else -> R.drawable.lights
    }

    private fun color(kind: String): Color = when (kind) {
        "blinds" -> HomePalette.TEAL
        "washer" -> HomePalette.CORAL
        else -> HomePalette.ORANGE
    }
}
