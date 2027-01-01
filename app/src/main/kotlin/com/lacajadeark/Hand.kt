package com.lacajadeark

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RadialGradient
import android.graphics.Shader
import android.view.View

/** The thing that the button X uses, in a ring over the picture, and at its sides those that L and R bring: see [turn]. */
class Hand(context: Context) : View(context) {
    /** One of the things that can be at hand; 0 is none. */
    data class One(val id: Int, val count: Int)

    var art: Art? = null
        set(value) {
            field = value
            invalidate()
        }
    /** What the buttons are called: that of the left, that of the middle and that of the right. */
    var names = listOf("L", "X", "R")
        set(value) {
            if (field != value) invalidate()
            field = value
        }

    private var all = listOf(One(0, 0))
    private var at = 0
    /** How far the ring still has to go, in places, and since when. */
    private var from = 0f
    private var since = 0L

    val chosen get() = all[at].id

    fun show(things: List<State.Thing>, now: Int) {
        val have = things.filter { it.id in 0x10 until PASSIVE }.map { One(it.id, it.count) }
        // With nothing at hand that is a place more, until something is.
        val new = if (have.any { it.id == now }) have else listOf(One(0, 0)) + have
        val place = new.indexOfFirst { it.id == now }.coerceAtLeast(0)
        if (new == all && place == at) return
        all = new
        at = place
        invalidate()
    }

    /** To the next one, or to the one before. Returns which. */
    fun turn(by: Int): Int {
        at = (at + by).mod(all.size)
        if (all.size > 1) {
            from = by.toFloat()
            since = android.os.SystemClock.uptimeMillis()
        }
        invalidate()
        return chosen
    }

    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)

    private fun ring(c: Canvas, x: Float, y: Float, r: Float, lit: Float) {
        fun mix(a: Int, b: Int) = (a + (b - a) * lit).toInt()
        paint.shader = null
        paint.color = Art.rgb(40, 20, 8)
        c.drawCircle(x, y, r, paint)
        paint.shader = android.graphics.LinearGradient(x, y - r, x, y + r,
            intArrayOf(Art.rgb(mix(190, 255), mix(150, 238), mix(70, 160)), Art.rgb(mix(122, 222), mix(82, 160), mix(28, 52)), Art.rgb(mix(160, 250), mix(118, 206), mix(50, 104))), null, Shader.TileMode.CLAMP)
        c.drawCircle(x, y, r - .7f, paint)
        paint.shader = null
        paint.color = Art.rgb(52, 26, 10)
        c.drawCircle(x, y, r - 2.3f, paint)
        paint.shader = RadialGradient(x, y - r * .2f, r, Art.rgb(mix(74, 122), mix(20, 28), mix(20, 26)), Art.rgb(mix(28, 44), mix(8, 10), mix(10, 12)), Shader.TileMode.CLAMP)
        c.drawCircle(x, y, r - 2.9f, paint)
        paint.shader = null
    }

    private fun thing(c: Canvas, art: Art, one: One, x: Float, y: Float, r: Float) {
        val size = r * 1.3f
        if (one.id != 0) art.icon(c, one.id, x - size / 2, y - size / 2, size)
        if (one.count > 1) art.fitted(c, "${one.count}", x + r * .62f, y + r * .1f, r * .9f, Art.Ink.GOLD, r / 17f)
    }

    private fun key(c: Canvas, art: Art, name: String, x: Float, y: Float) {
        val half = maxOf(5.5f, name.length * 3f + 2f)
        art.plate(c, x - half, y - 5f, x + half, y + 5f)
        art.fitted(c, name, x, y - 6.2f, half * 2 - 3, Art.Ink.BROWN, .68f)
    }

    override fun onDraw(c: Canvas) {
        val art = art ?: return
        // As tall as the picture, 224 points; its middle is that of the game.
        val k = height / 224f
        val x = width / 2f / k
        c.save()
        c.scale(k, k)
        val gone = ((android.os.SystemClock.uptimeMillis() - since) / TURN_MS).coerceIn(0f, 1f)
        val left = from * (1 - gone) * (1 - gone)
        for (side in listOf(-1, 1)) {
            ring(c, x + side * APART, TOP + 2, SMALL, 0f)
            if (all.size > 1) {
                c.save()
                c.translate(x + side * APART + left * 7, 0f)
                thing(c, art, all[(at + side).mod(all.size)], 0f, TOP + 2, SMALL)
                c.restore()
            }
        }
        ring(c, x, TOP, BIG, 1f)
        thing(c, art, all[at], x + left * 9, TOP, BIG)
        key(c, art, names[0], x - APART, TOP + 2 + SMALL + 2)
        key(c, art, names[1], x, TOP + BIG + 2)
        key(c, art, names[2], x + APART, TOP + 2 + SMALL + 2)
        c.restore()
        if (gone < 1 && from != 0f) postInvalidateOnAnimation()
    }

    private companion object {
        /** From this one on they are not used: it is enough to carry them. */
        const val PASSIVE = 0x7C
        const val TOP = 22f
        const val BIG = 15f
        const val SMALL = 11f
        const val APART = 29f
        const val TURN_MS = 160f
    }
}
