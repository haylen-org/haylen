package com.haylen.plugins.homewatch.wear

import androidx.annotation.DrawableRes
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.size
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.dp
import androidx.wear.compose.foundation.lazy.TransformingLazyColumn
import androidx.wear.compose.foundation.lazy.rememberTransformingLazyColumnState
import androidx.wear.compose.material3.AppScaffold
import androidx.wear.compose.material3.Icon
import androidx.wear.compose.material3.ListHeader
import androidx.wear.compose.material3.MaterialTheme
import androidx.wear.compose.material3.ScreenScaffold
import androidx.wear.compose.material3.SurfaceTransformation
import androidx.wear.compose.material3.Text
import androidx.wear.compose.material3.lazy.rememberTransformationSpec
import androidx.wear.compose.material3.lazy.transformedHeight

// The one screen of the watch app: the scene of the home and a header for each room with its devices.
object HomeRoomsView {
    private val PADDING = PaddingValues(horizontal = 12.dp, vertical = 28.dp)

    @Composable
    fun Screen(link: HomeWatchLink) {
        MaterialTheme(colorScheme = HomePalette.SCHEME) {
            AppScaffold {
                Rooms(link)
            }
        }
    }

    @Composable
    private fun Rooms(link: HomeWatchLink) {
        val list = rememberTransformingLazyColumnState()
        val transformation = rememberTransformationSpec()
        val problem = link.problem
        val home = link.home

        ScreenScaffold(scrollState = list, contentPadding = PADDING) { padding ->
            TransformingLazyColumn(state = list, contentPadding = padding) {
                if (problem != null) {
                    item(key = "problem") { Line(R.drawable.phone_missing, problem, HomePalette.ORANGE) }
                }
                if (home != null) {
                    item(key = "scene") { Line(R.drawable.home, home.scene, HomePalette.SKY) }
                } else if (problem == null) {
                    item(key = "asking") { Line(R.drawable.home, "Asking the phone for the state of the home", HomePalette.MUTED) }
                }

                for (room in home?.rooms.orEmpty()) {
                    item(key = room.id) {
                        ListHeader(modifier = Modifier.fillMaxWidth().transformedHeight(this, transformation), transformation = SurfaceTransformation(transformation)) {
                            Text(room.name)
                        }
                    }
                    items(room.devices.size, key = { index -> room.devices[index].id }) { index ->
                        val modifier = Modifier.fillMaxWidth().transformedHeight(this, transformation)
                        HomeDeviceRow.Row(room, room.devices[index], link, modifier, SurfaceTransformation(transformation))
                    }
                }
            }
        }
    }

    @Composable
    private fun Line(@DrawableRes icon: Int, text: String, color: Color) {
        Row(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically) {
            Icon(painterResource(icon), contentDescription = null, modifier = Modifier.size(20.dp), tint = color)
            Text(text, color = color, style = MaterialTheme.typography.bodyMedium)
        }
    }
}
