package com.haylen.plugins.homewatch.wear

import androidx.compose.ui.graphics.Color
import androidx.wear.compose.material3.ColorScheme

// The colors of the panel of Haylen Home that the watch app shares, on the black of the watch.
object HomePalette {
    val RAISED = Color(0xFF232732)
    val MUTED = Color(0xFFABB6C9)
    val SKY = Color(0xFF41BFFE)
    val TEAL = Color(0xFF43E4CD)
    val CORAL = Color(0xFFFF699D)
    val ORANGE = Color(0xFFFFAF5B)

    val SCHEME = ColorScheme(
        primary = SKY,
        onPrimary = Color.Black,
        surfaceContainer = RAISED,
        onSurface = Color.White,
        onSurfaceVariant = MUTED,
        background = Color.Black,
        onBackground = Color.White,
    )
}
