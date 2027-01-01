package com.lacajadeark

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import android.os.Handler
import android.os.Looper
import android.view.PixelCopy
import android.view.SurfaceView
import android.view.View

/** The game, stopped, for the lower screen while what this one has is on the main one. */
class StillView(context: Context) : View(context) {
    var art: Art? = null
        set(value) {
            field = value
            invalidate()
        }

    internal var picture: Bitmap? = null
        private set
    private var spare: Bitmap? = null
    private var of: SurfaceView? = null
    private val paint = Paint(Paint.FILTER_BITMAP_FLAG)
    private val hand = Handler(Looper.getMainLooper())
    private val again = Runnable { take() }

    init {
        visibility = GONE
    }

    /** Shows what [game] has, and goes on looking: its looks, or the moment of the game, may change meanwhile. */
    fun show(game: SurfaceView) {
        of = game
        visibility = VISIBLE
        take()
        hand.postDelayed(again, 150)  // the last pictures may have been on their way
    }

    fun hide() {
        of = null
        hand.removeCallbacks(again)
        visibility = GONE
        picture = null
        spare = null
    }

    private fun take() {
        val from = of ?: return
        hand.removeCallbacks(again)
        hand.postDelayed(again, EVERY_MS)
        if (from.width < 1 || from.height < 1 || from.holder.surface?.isValid != true) return
        val k = if (width > 0 && height > 0) minOf(1f, width / from.width.toFloat(), height / from.height.toFloat()) else 1f
        val w = Math.round(from.width * k).coerceAtLeast(1)
        val h = Math.round(from.height * k).coerceAtLeast(1)
        val to = spare?.takeIf { it.width == w && it.height == h } ?: Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        spare = null
        runCatching { PixelCopy.request(from, to, { took(from, to, it) }, hand) }
    }

    internal fun took(from: SurfaceView, one: Bitmap, how: Int) {
        if (of !== from) return
        // A window just made is black until the game goes on: what there was is still right.
        if (how != PixelCopy.SUCCESS || picture != null && black(one)) {
            spare = one
            return
        }
        spare = picture
        picture = one
        invalidate()
    }

    private fun black(one: Bitmap): Boolean {
        for (y in 0 until 24) for (x in 0 until 24) if (one.getPixel((x * 2 + 1) * one.width / 48, (y * 2 + 1) * one.height / 48) and 0xF8F8F8 != 0) return false
        return true
    }

    override fun onDraw(canvas: Canvas) {
        canvas.drawColor(0xFF000000.toInt())
        picture?.let {
            val k = minOf(width / it.width.toFloat(), height / it.height.toFloat())
            val x = (width - it.width * k) / 2
            val y = (height - it.height * k) / 2
            canvas.drawBitmap(it, null, RectF(x, y, x + it.width * k, y + it.height * k), paint)
        }
        val art = art ?: return
        val scale = height / MenuView.H
        canvas.save()
        canvas.scale(scale, scale)
        art.fill(canvas, 0x70000000, 0f, 0f, width / scale, MenuView.H)
        art.sign(canvas, Texts(Say.PAUSE), width / scale)
        canvas.restore()
    }

    private companion object {
        const val EVERY_MS = 700L
    }
}
