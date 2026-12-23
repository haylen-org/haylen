package com.haylen.plugins.homewatch.wear

import android.content.ComponentName
import androidx.annotation.DrawableRes
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.toArgb
import androidx.wear.protolayout.DimensionBuilders.expand
import androidx.wear.protolayout.LayoutElementBuilders.LayoutElement
import androidx.wear.protolayout.ModifiersBuilders.Clickable
import androidx.wear.protolayout.TimelineBuilders.Timeline
import androidx.wear.protolayout.layout.androidImageResource
import androidx.wear.protolayout.layout.imageResource
import androidx.wear.protolayout.material3.ColorScheme
import androidx.wear.protolayout.material3.MaterialScope
import androidx.wear.protolayout.material3.buttonGroup
import androidx.wear.protolayout.material3.icon
import androidx.wear.protolayout.material3.iconDataCard
import androidx.wear.protolayout.material3.primaryLayout
import androidx.wear.protolayout.material3.text
import androidx.wear.protolayout.material3.textEdgeButton
import androidx.wear.protolayout.ActionBuilders.launchAction
import androidx.wear.protolayout.modifiers.clickable
import androidx.wear.protolayout.types.argb
import androidx.wear.protolayout.types.layoutString
import androidx.wear.tiles.Material3TileService
import androidx.wear.tiles.RequestBuilders.TileRequest
import androidx.wear.tiles.TileBuilders.Tile

// The tile of Haylen Home: the scene over the lights that are on and the doors that are locked, each of which opens the app, as the button at the edge does. The store asks for a new tile whenever the glance changes.
class HomeTileService : Material3TileService(allowDynamicTheme = false, defaultColorScheme = COLORS) {
    companion object {
        private val COLORS = ColorScheme(
            primary = HomePalette.SKY.toArgb().argb,
            onPrimary = Color.Black.toArgb().argb,
            surfaceContainer = HomePalette.RAISED.toArgb().argb,
            onSurface = Color.White.toArgb().argb,
            onSurfaceVariant = HomePalette.MUTED.toArgb().argb,
        )
    }

    override suspend fun MaterialScope.tileResponse(requestParams: TileRequest): Tile {
        val open = clickable(launchAction(ComponentName(this@HomeTileService, HomeWatchActivity::class.java)), "open")
        return Tile.Builder().setTileTimeline(Timeline.fromLayoutElement(layout(HomeStore(this@HomeTileService).glance(), open))).build()
    }

    private fun MaterialScope.layout(glance: HomeGlance?, open: Clickable): LayoutElement = primaryLayout(
        titleSlot = { text((glance?.scene ?: "Haylen Home").layoutString) },
        mainSlot = { if (glance == null) text("Open the app to see the home".layoutString, maxLines = 3) else readings(glance, open) },
        bottomSlot = { textEdgeButton(onClick = open) { text("Open".layoutString) } },
    )

    private fun MaterialScope.readings(glance: HomeGlance, open: Clickable): LayoutElement = buttonGroup {
        buttonGroupItem { reading(R.drawable.lights, HomePalette.ORANGE, "${glance.lightsOn}/${glance.lights}", "On", open) }
        buttonGroupItem { reading(R.drawable.doors, HomePalette.TEAL, "${glance.doorsLocked}/${glance.doors}", "Locked", open) }
    }

    private fun MaterialScope.reading(@DrawableRes symbol: Int, color: Color, value: String, meaning: String, open: Clickable): LayoutElement = iconDataCard(
        onClick = open,
        title = { text(value.layoutString) },
        content = { text(meaning.layoutString) },
        secondaryIcon = { icon(imageResource(androidImageResource(symbol)), tintColor = color.toArgb().argb) },
        width = expand(),
        height = expand(),
    )
}
