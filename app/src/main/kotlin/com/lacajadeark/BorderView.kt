package com.lacajadeark

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.RectF
import android.graphics.Shader
import android.os.Handler
import android.os.Looper
import android.view.View

/**
 * What fills a wide screen at both sides of a picture of 4:3. [drawn]: a picture of ours, in assets/borders.
 * The rest are the simple ones, made with what the game has; [scene]: a place of it, by its map, column and row.
 */
enum class Border(val title: Say, val scene: String? = null, val drawn: String? = null) {
    CHEST(Say.CHEST, drawn = "chest"),
    VILLAGE(Say.VILLAGE, drawn = "village"),
    UNDERWORLD(Say.UNDERWORLD, drawn = "underworld"),
    TOWERS(Say.TOWERS, drawn = "towers"),
    TREE(Say.TREE, drawn = "tree"),
    HIGHLANDS(Say.HIGHLANDS, drawn = "highlands"),
    MOUNTAIN(Say.MOUNTAIN, drawn = "snow"),
    FORTRESS(Say.FORTRESS, drawn = "castle"),
    PROGRESS(Say.PROGRESS, drawn = "progress"),
    LIGHT(Say.LIGHT, drawn = "light"),
    TV_GREY(Say.TV_GREY, drawn = "tvgrey"),
    TV_BLACK(Say.TV_BLACK, drawn = "tvblack"),
    HALL(Say.HALL),
    ARMOURY(Say.ARMOURY),
    VELVET(Say.VELVET),
    PARCHMENT(Say.PARCHMENT),
    WOOD(Say.WOOD),
    CRYSTA(Say.CRYSTA, "10:4:20"),
    JUNGLE(Say.JUNGLE, "350:10:14"),
    NIGHT(Say.NIGHT, "412:2:8"),
    SNOW(Say.SNOW, "373:17:14"),
    CANYON(Say.CANYON, "531:35:2"),
    CASTLE(Say.CASTLE, "471:0:2"),
    MACHINES(Say.MACHINES, "558:4:16"),
    BLACK(Say.BLACK);

    /** Fifteen blocks for the widest telephone; 34 are the height of the screen at half a point for each one. */
    val picture get() = scene?.let { "scene:$it:15:34" }

    /** Both sides together; there is a wide one for the telephones that are longer than 16:9. */
    fun file(wide: Boolean) = drawn?.let { "borders/$it-${if (wide) "wide" else "narrow"}.webp" }
}

/** Drawn in points of the game, 270 from top to bottom. The places are twice as fine, and darker: they are behind. */
class BorderView(context: Context) : View(context) {
    var art: Art? = null
        set(value) {
            field = value
            scene = null
            look()
        }
    var border = Border.CHEST
        set(value) {
            if (field == value) return
            field = value
            look()
        }

    /** The place of the picture is one of 16:9. */
    var roomy = false
        set(value) {
            if (field == value) return
            field = value
            invalidate()
        }

    /** The scene that is seen fills it. */
    var wide = false
        set(value) {
            if (field == value) return
            field = value
            invalidate()
        }

    /** Before the game begins there is none. */
    var off = false
        set(value) {
            if (field == value) return
            field = value
            invalidate()
        }

    private var scene: Pair<Border, Bitmap>? = null

    /** The game takes a moment to be read. */
    private fun look() {
        invalidate()
        val which = border
        val from = art
        val name = which.picture ?: return
        if (scene?.first == which) return
        Thread {
            val picture = from?.load(name) ?: return@Thread
            val large = from.fine(name)
            main.post {
                if (which != border || from !== art) return@post
                scene = which to (large ?: picture)
                invalidate()
            }
        }.start()
    }

    private val main = Handler(Looper.getMainLooper())
    private val shade = Paint()

    override fun onDraw(canvas: Canvas) {
        val scale = height / MenuView.H
        val w = width / scale
        val tall = if (roomy) minOf(MenuView.H, w * 9 / 16) else minOf(MenuView.H, w * 3 / 4)
        val side = (w - tall * if (roomy && wide) 16f / 9 else 4f / 3) / 2
        if (side <= 0) return
        shade.shader = null
        shade.color = Art.rgb(0, 0, 0)
        canvas.drawRect(0f, 0f, side * scale, height.toFloat(), shade)
        canvas.drawRect(width - side * scale, 0f, width.toFloat(), height.toFloat(), shade)
        val art = art
        if (off || side < 8 || border == Border.BLACK) return
        val sides = border.file(side / MenuView.H > 0.32f)?.let(::read)
        canvas.scale(scale, scale)
        if (sides != null) {
            drawn(canvas, sides, w, side)
            return
        }
        if (art == null) return
        for (left in listOf(true, false)) {
            val x0 = if (left) 0f else w - side
            val x1 = x0 + side
            val inner = if (left) x1 else x0
            canvas.save()
            canvas.clipRect(x0, 0f, x1, MenuView.H)
            side(canvas, art, x0, x1, left)
            // Darker towards the picture, that seems to be over it.
            val far = if (left) inner - 14 else inner + 14
            shade.shader = LinearGradient(inner, 0f, far, 0f, 0xA0000000.toInt(), 0, Shader.TileMode.CLAMP)
            canvas.drawRect(x0, 0f, x1, MenuView.H, shade)
            RAIL.forEachIndexed { i, color ->
                val x = if (left) inner - i - 1 else inner + i
                art.fill(canvas, color, x, 0f, x + 1, MenuView.H)
            }
            canvas.restore()
        }
    }

    private var last: Pair<String, Bitmap>? = null

    /** Only one is kept. */
    private fun read(file: String): Bitmap? {
        last?.let { if (it.first == file) return it.second }
        return context.assets.open(file).use(BitmapFactory::decodeStream)?.also { last = file to it }
    }

    private val dots = Paint()

    /** The two halves of [picture], each filling its side: a little stretched, or cut where it would be too much. */
    private fun drawn(c: Canvas, picture: Bitmap, w: Float, side: Float) {
        val half = picture.width / 2
        val tall = picture.height
        dots.isFilterBitmap = tall > 400  // the fine ones; the others are of large dots
        val across = side / MenuView.H * tall  // columns that would fit
        val columns = if (across < half * 0.88f) across.toInt() else half
        val rows = if (across > half * 1.12f) (half / side * MenuView.H).toInt() else tall
        val top = (tall - rows) / 2
        c.drawBitmap(picture, Rect(half - columns, top, half, top + rows), RectF(0f, 0f, side, MenuView.H), dots)
        c.drawBitmap(picture, Rect(half, top, half + columns, top + rows), RectF(w - side, 0f, w, MenuView.H), dots)
        for (left in listOf(true, false)) {
            val inner = if (left) side else w - side
            shade.shader = LinearGradient(inner, 0f, if (left) inner - 6 else inner + 6, 0f, 0xB0000000.toInt(), 0, Shader.TileMode.CLAMP)
            c.drawRect(if (left) side - 6 else inner, 0f, if (left) side else inner + 6, MenuView.H, shade)
        }
    }

    private fun side(c: Canvas, art: Art, x0: Float, x1: Float, left: Boolean) {
        val middle = Math.round((x0 + x1) / 2).toFloat()
        val h = MenuView.H
        when (border) {
            Border.HALL -> {
                art.door(c, middle, BAND, left)
                for (y in listOf(0f, h - BAND)) {
                    art.planks(c, x0, y, x1, y + BAND)
                    art.fill(c, 0x30000000, x0, y, x1, y + BAND)
                    val line = if (y == 0f) BAND - 3 else y
                    listOf(RAIL[0], RAIL[1], RAIL[2]).forEachIndexed { i, color -> art.fill(c, color, x0, line + i, x1, line + i + 1) }
                    art.gem(c, middle - 5, y + BAND / 2 - 5)
                }
            }
            Border.ARMOURY -> {
                art.planks(c, x0, 0f, x1, h)
                art.fill(c, 0x38000000, x0, 0f, x1, h)
                column(c, art, middle, if (left) SPEARS else SUITS)
            }
            Border.VELVET -> {
                art.cloth(c, x0, 0f, x1, h)
                art.fill(c, 0x70000000, x0, 0f, x1, h)
                column(c, art, middle, if (left) RINGS else PINS)
            }
            Border.PARCHMENT -> {
                art.planks(c, x0, 0f, x1, h)
                art.fill(c, 0x80000000.toInt(), x0, 0f, x1, h)
                val half = minOf((x1 - x0) / 2 - 3, 46f)
                art.parchment(c, Math.round(middle - half).toFloat(), 6f, Math.round(middle + half).toFloat(), h - 6)
            }
            Border.WOOD -> {
                art.planks(c, x0, 0f, x1, h)
                // Boards nailed one over the other.
                for (n in 0..9) {
                    art.fill(c, Art.rgb(240, 184, 104), x0, n * 27f, x1, n * 27f + 1)
                    art.fill(c, Art.rgb(72, 36, 22), x0, n * 27f + 26, x1, n * 27f + 27)
                }
                art.fill(c, 0x30000000, x0, 0f, x1, h)
            }
            else -> {
                val picture = scene?.takeIf { it.first == border }?.second ?: return
                // A block of the ground is 16 points of the game, and here 8: the picture is 34 blocks tall.
                val half = MenuView.H * picture.width / picture.height / 2
                c.save()
                // The other side, as in a mirror.
                if (!left) c.scale(-1f, 1f, middle, 0f)
                art.picture(c, picture, null, middle - half, 0f, middle + half, MenuView.H, soft = picture.height > 600)
                c.restore()
                art.fill(c, 0x48000000, x0, 0f, x1, h)
            }
        }
    }

    /** Five things of the Box, each in its place. */
    private fun column(c: Canvas, art: Art, middle: Float, things: List<Int>) = things.forEachIndexed { i, id ->
        val y = 13f + i * 50
        val x = middle - 22
        art.slot(c, x, y, 44f)
        art.edge(c, Art.GOLDS[3], x - 1, y - 1, x + 45, y + 45)
        art.icon(c, id, x + 6, y + 6, 32f)
    }

    private companion object {
        const val BAND = 27f
        val RAIL = listOf(Art.rgb(40, 20, 16), Art.GOLDS[3], Art.GOLDS[1], Art.rgb(40, 20, 16))
        val SPEARS = listOf(0x80, 0x82, 0x83, 0x86, 0x88)
        val SUITS = listOf(0xA0, 0xA1, 0xA3, 0xA5, 0xA7)
        val RINGS = listOf(1, 2, 3, 4, 5)
        val PINS = listOf(10, 11, 12, 13, 14)
    }
}
