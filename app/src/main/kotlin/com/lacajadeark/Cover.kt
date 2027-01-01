package com.lacajadeark

import android.graphics.Bitmap
import android.graphics.BitmapShader
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.PorterDuff
import android.graphics.PorterDuffXfermode
import android.graphics.RadialGradient
import android.graphics.Shader
import kotlin.math.PI
import kotlin.math.asin
import kotlin.math.atan2
import kotlin.math.cos
import kotlin.math.sin
import kotlin.random.Random

/**
 * What is behind the menu before the game: the two worlds of the story on one globe that turns, the one below with its lava
 * and its crystal and the one above, alive, with the same shape; and Ark running over it. In points of the menu.
 */
class Cover private constructor(above: Bitmap, below: Bitmap, private val steps: List<Bitmap>) {
    private val at = FloatArray(POINTS * 2)
    private val from = FloatArray(POINTS * 2)

    init {
        // The half that is seen, in rings around its middle, a little from above.
        for (ring in 0..RINGS) for (ray in 0..RAYS) {
            val far = sin(ring / RINGS.toDouble() * PI / 2)
            val turn = ray / RAYS.toDouble() * 2 * PI
            val x = far * cos(turn)
            val y = far * sin(turn)
            val z = Math.sqrt(maxOf(0.0, 1 - far * far))
            val i = (ring * (RAYS + 1) + ray) * 2
            at[i] = x.toFloat()
            at[i + 1] = y.toFloat()
            val up = -y * cos(LEAN) + z * sin(LEAN)
            val near = y * sin(LEAN) + z * cos(LEAN)
            // The whole map is seen at once and is there again behind: so the continents keep their shape.
            from[i] = (atan2(x, near) / PI).toFloat()
            from[i + 1] = (.5 - asin(up.coerceIn(-1.0, 1.0)) / PI).toFloat()
        }
    }

    private class World(picture: Bitmap) {
        val size = picture.width.toFloat()
        val shader = BitmapShader(picture.apply { setHasMipMap(true) }, Shader.TileMode.REPEAT, Shader.TileMode.CLAMP)
        val paint = Paint(Paint.FILTER_BITMAP_FLAG).also { it.shader = shader }
    }

    private val worlds = World(below) to World(above)
    private val lower = Below()
    private val place = Matrix()
    private val spots = FloatArray(at.size)
    private val inPicture = FloatArray(from.size)
    private var radius = 0f
    private val day = Paint().apply { xfermode = PorterDuffXfermode(PorterDuff.Mode.DST_IN) }
    private val round = Paint(Paint.ANTI_ALIAS_FLAG)
    private val glow = Paint(Paint.ANTI_ALIAS_FLAG)
    private val soft = Paint(Paint.FILTER_BITMAP_FLAG)

    /** Around the point (0, 0), [r] wide; [ms]: how long it has been turning. */
    private fun globe(c: Canvas, r: Float, ms: Long) {
        if (r != radius) {
            radius = r
            for (i in at.indices) spots[i] = at[i] * r
            day.shader = LinearGradient(-r * .30f, r * .34f, r * .16f, -r * .18f, 0, Color.BLACK, Shader.TileMode.CLAMP)
            round.shader = RadialGradient(r * .22f, -r * .26f, r * 1.28f, intArrayOf(0x20FFF4D0, 0, 0x50080410, 0xE0080410.toInt()), floatArrayOf(0f, .42f, .74f, 1f), Shader.TileMode.CLAMP)
            glow.shader = RadialGradient(0f, 0f, r * 1.2f, intArrayOf(0, 0x70FFD890, 0x20F49624, 0), floatArrayOf(.80f, .835f, .90f, 1f), Shader.TileMode.CLAMP)
        }
        c.drawCircle(0f, 0f, r * 1.2f, glow)
        world(c, worlds.first, ms)
        val whole = c.saveLayer(-r, -r, r, r, null)
        world(c, worlds.second, ms)
        c.drawRect(-r, -r, r, r, day)
        c.restoreToCount(whole)
        c.drawCircle(0f, 0f, r + .4f, round)
    }

    private fun world(c: Canvas, of: World, ms: Long, spots: FloatArray = this.spots) {
        for (i in from.indices) inPicture[i] = from[i] * of.size
        place.setTranslate(-(ms % TURN).toFloat() / TURN * of.size, 0f)
        of.shader.setLocalMatrix(place)
        c.drawVertices(Canvas.VertexMode.TRIANGLES, spots.size, spots, 0, inPicture, 0, null, 0, TRIANGLES, 0, TRIANGLES.size, of.paint)
    }

    /** The world below alone, with its own light: it has another size, so it keeps its own things. */
    private inner class Below {
        val spots = FloatArray(at.size)
        var radius = 0f
        val round = Paint(Paint.ANTI_ALIAS_FLAG)
        val glow = Paint(Paint.ANTI_ALIAS_FLAG)

        fun draw(c: Canvas, r: Float, ms: Long) {
            if (r != radius) {
                radius = r
                for (i in at.indices) spots[i] = at[i] * r
                round.shader = RadialGradient(-r * .20f, r * .24f, r * 1.28f, intArrayOf(0x18FFB060, 0, 0x58080410, 0xE8080410.toInt()), floatArrayOf(0f, .42f, .74f, 1f), Shader.TileMode.CLAMP)
                glow.shader = RadialGradient(0f, 0f, r * 1.3f, intArrayOf(0, 0x90FF7A30.toInt(), 0x30D03A14, 0), floatArrayOf(.74f, .775f, .86f, 1f), Shader.TileMode.CLAMP)
            }
            glow.alpha = (215 + 40 * sin(ms / 1400.0)).toInt()
            c.drawCircle(0f, 0f, r * 1.3f, glow)
            // The other way round than the one above.
            world(c, worlds.first, TURN - ms % TURN, spots)
            c.drawCircle(0f, 0f, r + .4f, round)
        }
    }

    /** For the other screen, [w] x [h]: the world below, which turns by itself under that of [draw]. */
    fun below(c: Canvas, w: Float, h: Float, ms: Long) {
        c.save()
        c.translate(w / 2, h / 2)
        lower.draw(c, minOf(w, h) * .36f, ms)
        c.restore()
    }

    /** The globe at the right of a screen [w] wide, with Ark on top. */
    fun draw(c: Canvas, w: Float, ms: Long) {
        val narrow = w < 400
        val r = minOf(150f, w * .38f)
        val x = Math.round(w * if (narrow) .72f else .70f).toFloat()
        val top = if (narrow) 96f else 58f
        c.save()
        c.translate(x, top + r)
        globe(c, r, ms)
        c.restore()
        val step = steps.getOrNull((ms / 160 % maxOf(1, steps.size)).toInt()) ?: return
        val wide = step.width / FINER.toFloat() * HERO
        val tall = step.height / FINER.toFloat() * HERO
        c.save()
        c.translate(x - wide / 2, top - tall + 3)
        c.scale(HERO / FINER, HERO / FINER)
        c.drawBitmap(step, 0f, 0f, soft)
        c.restore()
    }

    companion object {
        /** Null when the game does not give the pictures. It takes a while. */
        fun of(game: Game, runner: Bitmap?): Cover? {
            val above = world(game, "earth") ?: return null
            val below = world(game, "under earth") ?: return null
            return Cover(above, below, (0 until 6).mapNotNull { n -> runner?.let { Bitmap.createBitmap(it, n * it.width / 6, 0, it.width / 6, it.height) } ?: game.large("actor:-2:2:$n", FINER) }.onEach { it.setHasMipMap(true) })
        }

        /** All the points the game has of a world, in strips. Its colours have five bits each: so many are kept, and it is half as big. */
        private fun world(game: Game, name: String): Bitmap? {
            var whole: Bitmap? = null
            for (n in 0 until STRIPS) {
                val strip = game.picture("$name:$n") ?: return null
                val all = whole ?: Bitmap.createBitmap(strip.width, strip.height * STRIPS, Bitmap.Config.RGB_565).also { whole = it }
                Canvas(all).drawBitmap(strip, 0f, (n * strip.height).toFloat(), null)
                strip.recycle()
            }
            return whole
        }

        private const val STRIPS = 8
        private val STARS = Random(1995).let { r -> List(170) { floatArrayOf(r.nextFloat(), r.nextFloat(), r.nextFloat(), r.nextFloat()) } }
        private val dot = Paint()

        /** The sky, which is there also without the globe. */
        fun sky(c: Canvas, w: Float, h: Float, ms: Long) {
            c.drawColor(Art.rgb(9, 6, 14))
            for ((x, y, much, when_) in STARS) {
                val beat = .72f + .28f * sin(ms / 900.0 + when_ * 40).toFloat()
                dot.color = Art.rgb(255, 236, 200)
                dot.alpha = (255 * (.12f + .78f * much * much * much) * beat).toInt()
                val size = if (much > .93f) 1.5f else if (much > .6f) 1f else .75f
                c.drawRect(x * w, y * h, x * w + size, y * h + size, dot)
            }
        }

        private const val RINGS = 20
        private const val RAYS = 72
        private const val POINTS = (RINGS + 1) * (RAYS + 1)
        private const val LEAN = .22
        /** Milliseconds to see the whole map go by. */
        private const val TURN = 60_000L
        private const val HERO = 1.35f
        /** How many times as big Ark is drawn again. */
        const val FINER = 8
        private val TRIANGLES = ShortArray(RINGS * RAYS * 6).also { all ->
            var n = 0
            for (ring in 0 until RINGS) for (ray in 0 until RAYS) {
                val a = ring * (RAYS + 1) + ray
                val b = a + RAYS + 1
                for (i in intArrayOf(a, b, a + 1, a + 1, b, b + 1)) all[n++] = i.toShort()
            }
        }
    }
}
