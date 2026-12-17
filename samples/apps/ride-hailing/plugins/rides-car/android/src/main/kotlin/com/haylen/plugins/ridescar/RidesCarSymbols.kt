package com.haylen.plugins.ridescar

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import androidx.car.app.model.CarColor
import androidx.car.app.model.CarIcon
import androidx.core.graphics.drawable.IconCompat
import kotlin.math.cos
import kotlin.math.sin

// The symbols of the guidance that the car shows next to each maneuver: an arrow that turns left or right or a flag for the arrival, and the lanes before a turn, with the arrow of the lane to take in white and the others dim, and the arrow straight ahead of the button that starts a trip.
object RidesCarSymbols {
    // The side of the symbol of a maneuver and of each lane in pixels, the width of their strokes as a share of that side and the dim white of the ways not to take.
    private const val MANEUVER_SIZE = 128
    private const val LANE_SIZE = 96
    private const val STROKE = 0.11F
    private val dim = Color.argb(110, 255, 255, 255)

    // The car tints it like its own icons.
    val go: CarIcon by lazy {
        val size = MANEUVER_SIZE.toFloat()
        val bitmap = Bitmap.createBitmap(MANEUVER_SIZE, MANEUVER_SIZE, Bitmap.Config.ARGB_8888)
        drawArrow(Canvas(bitmap), stroke(Color.WHITE, size), size / 2, size, 0.0)
        CarIcon.Builder(IconCompat.createWithBitmap(bitmap)).setTint(CarColor.DEFAULT).build()
    }

    fun maneuver(kind: String): CarIcon {
        val size = MANEUVER_SIZE.toFloat()
        val bitmap = Bitmap.createBitmap(MANEUVER_SIZE, MANEUVER_SIZE, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bitmap)
        val paint = stroke(Color.WHITE, size)
        when (kind) {
            "left" -> drawArrow(canvas, paint, size / 2, size, -90.0)
            "right" -> drawArrow(canvas, paint, size / 2, size, 90.0)
            else -> drawFlag(canvas, paint, size)
        }
        return icon(bitmap)
    }

    // The lanes side by side, each with an arrow for every way it leads, with the way to take in white on the lane to take.
    fun lanes(lanes: List<RidesCarNavigator.Lane>): CarIcon {
        val size = LANE_SIZE.toFloat()
        val bitmap = Bitmap.createBitmap(LANE_SIZE * lanes.size, LANE_SIZE, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bitmap)
        for ((index, lane) in lanes.withIndex()) {
            val middle = size * index + size / 2
            for (angle in lane.angles) {
                val taken = lane.preferred && lane.highlighted == angle
                drawArrow(canvas, stroke(if (taken) Color.WHITE else dim, size), middle, size, angle)
            }
        }
        return icon(bitmap)
    }

    // A stem from the bottom to the middle that bends by the angle, in degrees from straight on, and ends in a head.
    private fun drawArrow(canvas: Canvas, paint: Paint, middle: Float, size: Float, angle: Double) {
        val radians = Math.toRadians(angle)
        val bend = size * 0.45F
        val reach = size * 0.3F
        val endX = middle + (sin(radians) * reach).toFloat()
        val endY = bend - (cos(radians) * reach).toFloat()
        val stem = Path()
        stem.moveTo(middle, size * 0.92F)
        stem.lineTo(middle, bend)
        stem.lineTo(endX, endY)
        canvas.drawPath(stem, paint)

        val head = size * 0.14F
        val left = radians + Math.PI * 0.75
        val right = radians - Math.PI * 0.75
        val tips = Path()
        tips.moveTo(endX + (sin(left) * head).toFloat(), endY - (cos(left) * head).toFloat())
        tips.lineTo(endX, endY)
        tips.lineTo(endX + (sin(right) * head).toFloat(), endY - (cos(right) * head).toFloat())
        canvas.drawPath(tips, paint)
    }

    // A pole with a flag, the symbol of the arrival.
    private fun drawFlag(canvas: Canvas, paint: Paint, size: Float) {
        val pole = size * 0.3F
        canvas.drawLine(pole, size * 0.9F, pole, size * 0.12F, paint)
        val flag = Paint(paint)
        flag.style = Paint.Style.FILL
        canvas.drawRect(pole, size * 0.12F, size * 0.78F, size * 0.5F, flag)
    }

    private fun stroke(color: Int, size: Float): Paint {
        val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        paint.color = color
        paint.style = Paint.Style.STROKE
        paint.strokeWidth = size * STROKE
        paint.strokeCap = Paint.Cap.ROUND
        paint.strokeJoin = Paint.Join.ROUND
        return paint
    }

    private fun icon(bitmap: Bitmap): CarIcon = CarIcon.Builder(IconCompat.createWithBitmap(bitmap)).build()
}
