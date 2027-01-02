package com.lacajadeark

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RadialGradient
import android.graphics.Shader
import android.view.View

/** The thing that the button X uses, in a ring at the left of the picture, and at its sides those that two other buttons bring: see [turn]. */
class Hand(context: Context) : View(context) {
    /** One of the things that can be at hand; 0 is none. */
    data class One(val id: Int, val count: Int)

    var art: Art? = null
        set(value) {
            field = value
            middles.clear()
            invalidate()
        }
    /** A finger on one of those of the sides: -1 or 1. */
    var onTurn: (Int) -> Unit = {}
    /** Under the buttons of the screen that are in that corner. */
    var low = false
        set(value) {
            if (field != value) invalidate()
            field = value
        }

    /** What the buttons are called: that of the left, that of the middle and that of the right. */
    var names = listOf("L2", "X", "R2")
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
        if (one.id != 0) {
            val (dx, dy) = middle("icon ${one.id} $size", size) { art.icon(it, one.id, 0f, 0f, size) }
            art.icon(c, one.id, x - dx, y - dy, size)
        }
        if (one.count > 1) art.fitted(c, "${one.count}", x + r * .72f, y - r * 1.05f, r, Art.Ink.GOLD, .6f)
    }

    private val middles = HashMap<String, Pair<Float, Float>>()

    /** The middle of what [draw] really paints in a square of [size]: each letter and each thing leaves its own room around. */
    private fun middle(what: String, size: Float, draw: (Canvas) -> Unit): Pair<Float, Float> {
        middles[what]?.let { return it }
        val n = 96
        val seen = Bitmap.createBitmap(n, n, Bitmap.Config.ARGB_8888)
        Canvas(seen).apply { scale(n / size, n / size) }.let(draw)
        val dots = IntArray(n * n).also { seen.getPixels(it, 0, n, 0, 0, n, n) }
        val on = dots.indices.filter { dots[it] ushr 24 > 100 }
        if (on.isEmpty()) return size / 2 to size / 2  // it is not there yet
        return ((on.minOf { it % n } + on.maxOf { it % n } + 1) / 2f * size / n to (on.first() / n + on.last() / n + 1) / 2f * size / n).also { middles[what] = it }
    }

    private fun key(c: Canvas, art: Art, name: String, x: Float, y: Float) {
        if (name.isEmpty()) return
        val half = maxOf(4.5f, name.length * 2.5f + 1.5f)
        art.plate(c, x - half, y - 4f, x + half, y + 4f)
        val (dx, dy) = middle("key $name", 24f) { art.fitted(it, name, 12f, 4f, half * 2 - 2, Art.Ink.BROWN, .55f) }
        art.fitted(c, name, x + 12 - dx, y + 4 - dy, half * 2 - 2, Art.Ink.BROWN, .55f)
    }

    private val middleY get() = if (low) 92f else 50f

    /** -1, 0 or 1 for the ring that is there; null for none. */
    fun at(px: Float, py: Float): Int? {
        val k = height / 224f
        return (-1..1).firstOrNull { Math.hypot((px / k - LEFT - it * APART).toDouble(), (py / k - middleY - 3).toDouble()) < APART / 2 + 2 }
    }

    @android.annotation.SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: android.view.MotionEvent): Boolean {
        if (event.actionMasked != android.view.MotionEvent.ACTION_DOWN || alpha < .5f) return false
        val one = at(event.x, event.y) ?: return false
        if (one != 0) onTurn(one)
        return true
    }

    override fun onDraw(c: Canvas) {
        val art = art ?: return
        // As tall as the picture, 224 points.
        val k = height / 224f
        val x = LEFT
        val y = middleY
        c.save()
        c.scale(k, k)
        val gone = ((android.os.SystemClock.uptimeMillis() - since) / TURN_MS).coerceIn(0f, 1f)
        val left = from * (1 - gone) * (1 - gone)
        for (side in listOf(-1, 1)) {
            ring(c, x + side * APART, y + 1, SMALL, 0f)
            if (all.size > 1) {
                c.save()
                c.translate(x + side * APART + left * 5, 0f)
                thing(c, art, all[(at + side).mod(all.size)], 0f, y + 1, SMALL)
                c.restore()
            }
        }
        ring(c, x, y, BIG, 1f)
        thing(c, art, all[at], x + left * 7, y, BIG)
        key(c, art, names[0], x - APART, y + 1 + SMALL + 2)
        key(c, art, names[1], x, y + BIG + 2)
        key(c, art, names[2], x + APART, y + 1 + SMALL + 2)
        c.restore()
        if (gone < 1 && from != 0f) postInvalidateOnAnimation()
    }

    private companion object {
        /** From this one on they are not used: it is enough to carry them. */
        const val PASSIVE = 0x7C
        /** Where the one of the middle is. */
        const val LEFT = 36f
        const val BIG = 11.5f
        const val SMALL = 8.5f
        const val APART = 23f
        const val TURN_MS = 160f
    }
}
