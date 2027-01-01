package com.lacajadeark

import android.graphics.Bitmap
import android.graphics.BitmapShader
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.ColorFilter
import android.graphics.Matrix
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RadialGradient
import android.graphics.Rect
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.Typeface
import java.text.Normalizer

/**
 * Draws with what is in the player's own game: its letters, the wood, the marble and the velvet of Ark's Box, and
 * the parchment of the saved games. Everything in points of the game; the canvas makes them as big as needed.
 * Without a game yet ([game] null) it paints flat colours and writes with [letters].
 */
class Art(private val game: Game?, private val letters: Typeface?, private val spanish: Boolean) {
    enum class Ink(val light: Int, val shadow: Int) {
        BROWN(rgb(62, 38, 20), rgb(196, 170, 112)),
        CREAM(rgb(250, 240, 206), rgb(48, 30, 18)),
        GOLD(rgb(255, 206, 60), rgb(60, 28, 12)),
        FAINT(rgb(176, 150, 112), rgb(30, 18, 12)),
        RED(rgb(150, 40, 20), rgb(206, 176, 120)),
        PALE(rgb(130, 100, 62), rgb(190, 164, 108)),
    }

    /** A picture of the game, until it has been drawn again [times] as big. */
    private class Sheet(@Volatile var picture: Bitmap) {
        @Volatile var times = 1
    }

    private fun sheet(name: String) = game?.picture(name)?.let(::Sheet)

    private val font = game?.picture("font")
    private val box = sheet("box")
    private val spells = sheet("spells")
    private val parchment = sheet("parchment")
    private val roll = sheet("roll")
    private val logo = sheet("logo")
    /** The name of the game, drawn large; null if there is none. */
    @Volatile var title: Bitmap? = null

    /** The mark of those who made the game; null: only their name. */
    @Volatile var studio: Bitmap? = null
    /** What is behind Ark, painted as he is; null if there is none. */
    @Volatile var backdrop: Bitmap? = null
    /** Parchment with its edges torn, taller than wide, and lying. */
    @Volatile var vellum: Bitmap? = null
        set(value) {
            field = value
            lying = value?.let { Bitmap.createBitmap(it, 0, 0, it.width, it.height, Matrix().apply { setRotate(90f) }, true) }
        }
    private var lying: Bitmap? = null
    /** A board of wood, larger than any screen. */
    @Volatile var timber: Bitmap? = null
    /** What the lower screen is made of, by its name in assets/ark/caja: velvet, brass and the signs of its pages. */
    var fittings: ((String) -> Bitmap?)? = null
    /** The six steps of Ark running, one beside another, [Cover.FINER] times as large as the game's; null: those of the game. */
    @Volatile var runner: Bitmap? = null
    /** Ark in each [Look]. */
    @Volatile var looks: List<Bitmap?> = emptyList()
    private val icons = HashMap<Int, Bitmap?>()
    /** The drawings are others: those of the things are taken again. */
    fun restyle() = icons.clear()
    /** The open Box, with nothing in its fifteen holes; null, that of the game. */
    var casket: Bitmap? = null
    /** The things that are drawn by hand; the rest are those of the game. */
    var things: ((Int) -> Bitmap?)? = null
    private val sheets = HashMap<Ink, Sheet>()

    /** [name] twice as large, if it can be. */
    fun fine(name: String) = game?.large(name, 2)

    /** Behind the menu before the game; null until [refine] or without a game. */
    @Volatile var cover: Cover? = null
        private set

    /** The letters of the game drawn by [pen], which gets what points each one has. */
    private fun penned(pen: ((Int, Int) -> Boolean) -> android.graphics.Path): Penned? {
        val dots = IntArray(256 * 128).also { (font ?: return null).getPixels(it, 0, 256, 0, 0, 256, 128) }
        fun drawn(kind: Bitmap.Config, paint: Paint, on: (Int) -> Boolean) = Bitmap.createBitmap(256 * PEN, 128 * PEN, kind).also { to ->
            val canvas = Canvas(to)
            canvas.scale(PEN.toFloat(), PEN.toFloat())
            for (n in 0 until 128) {
                canvas.save()
                canvas.translate(n % 16 * 16f, n / 16 * 16f)
                canvas.drawPath(pen { x, y -> on(dots[(n / 16 * 16 + y) * 256 + n % 16 * 16 + x]) }, paint)
                canvas.restore()
            }
            to.setHasMipMap(true)
        }
        // The shadow goes under the letter too, so that nothing shows between them.
        val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        val shade = drawn(Bitmap.Config.ALPHA_8, paint) { it != 0 }
        val ink = drawn(Bitmap.Config.ALPHA_8, paint) { it == Color.WHITE }
        paint.shader = LinearGradient(0f, 4.5f, 0f, 13.5f, GOLDS, null, Shader.TileMode.CLAMP)
        return Penned(shade, ink, drawn(Bitmap.Config.ARGB_8888, paint) { it == Color.WHITE })
    }

    /** Draws everything again finer, which takes a second or so: not from the main thread. */
    fun refine() {
        val from = game ?: return
        penned = penned(Pen::draw)
        for ((name, sheet) in listOf("box" to box, "spells" to spells, "roll" to roll, "parchment" to parchment)) {
            if (sheet != null) from.large(name)?.let { replace(sheet, it) }
        }
        // The network does not see letters in it: it has its own way, see cpp/ark_logo.h.
        if (logo != null) from.picture("big logo")?.let { replace(logo, it) }
        cover = Cover.of(from, runner)
    }

    private fun replace(sheet: Sheet, by: Bitmap) = synchronized(sheet) {
        sheet.times = by.width / sheet.picture.width
        sheet.picture = by
    }

    /** The letters by [Pen]: what they cover with their shadow and without it, to be coloured, and those of gold. */
    private class Penned(val shade: Bitmap, val ink: Bitmap, val gold: Bitmap)

    @Volatile private var penned: Penned? = null
    private var bare: Penned? = null  // point by point, as the console has them
    private val dye = Paint(Paint.FILTER_BITMAP_FLAG)

    private val sharp = Paint().apply { isFilterBitmap = false }
    private val smooth = Paint().apply { isFilterBitmap = true }
    private val flat = Paint()
    private val write = Paint(Paint.ANTI_ALIAS_FLAG).apply { typeface = letters; textSize = 15f }
    private val from = Rect()
    private val to = RectF()

    // ---- letters ----

    private val left = IntArray(128)
    private val wide = IntArray(128)

    init {
        font?.let { f ->
            val dots = IntArray(256 * 128).also { f.getPixels(it, 0, 256, 0, 0, 256, 128) }
            for (n in 0 until 128) {
                val columns = (0 until 16).filter { x -> (0 until 16).any { y -> dots[(n / 16 * 16 + y) * 256 + n % 16 * 16 + x] != 0 } }
                left[n] = columns.firstOrNull() ?: 0
                wide[n] = if (columns.isEmpty()) 0 else columns.last() - columns.first() + 1
            }
            for (ink in Ink.entries) {
                val colored = IntArray(dots.size) { i ->
                    when (dots[i]) {
                        Color.WHITE -> if (ink == Ink.GOLD) GOLDS[((i / 256 % 16 - 3) / 3).coerceIn(0, 3)] else ink.light
                        Color.BLACK -> ink.shadow
                        else -> 0
                    }
                }
                sheets[ink] = Sheet(Bitmap.createBitmap(colored, 256, 128, Bitmap.Config.ARGB_8888))
            }
        }
    }

    /** Place of a letter in the game's font; -1 for a gap. */
    private fun place(c: Char): Int = when (c) {
        in 'A'..'Z' -> 0x21 + (c - 'A')
        in 'a'..'z' -> 0x41 + (c - 'a')
        in '0'..'9' -> 0x63 + (c - '0')
        else -> (if (spanish) SPANISH[c] else ENGLISH[c]) ?: SIGNS[c] ?: run {
            val bare = Normalizer.normalize(c.toString(), Normalizer.Form.NFD)[0]
            if (bare != c) place(bare) else -1
        }
    }

    /** The game's font has it, with or without its accent. */
    fun has(c: Char) = place(c) >= 0

    /** [text] with only letters that the game has: what comes from outside may bring others. */
    fun plain(text: String) = text.map { c -> if (c == ' ' || has(c)) "$c" else OTHERS[c] ?: "?" }.joinToString("")

    /** Other letters instead of those of the game; null, those. */
    var other: Paint? = null
        private set

    /** [type] for all that is written here. What it takes is measured against the letters of the game, for which every place is made. */
    fun dress(type: Lettering, assets: android.content.res.AssetManager) {
        bare = if (type == Lettering.AS_MADE) bare ?: penned(Pen::points) else null
        other = if (type == Lettering.AS_MADE || font == null) null else type.paint(assets, 1f).apply {
            isSubpixelText = true
            isLinearText = true
            letterSpacing = type.tight
            val all = "La caja guarda objetos, equipo y magia. Busca al Sabio de Krysta y sube al nivel 24 antes de entrar."
            textSize *= minOf(1f, gameWidth(all) / measureText(all))
        }
    }
    private val golden = LinearGradient(0f, 4.5f, 0f, 13.5f, GOLDS, null, Shader.TileMode.CLAMP)

    /** Never more than with the letters of the game: nothing gets out of its place. */
    fun width(text: String): Float {
        val own = gameWidth(text)
        return other?.let { minOf(own, Math.ceil(it.measureText(text).toDouble()).toFloat()) } ?: own
    }

    private fun gameWidth(text: String): Float {
        if (font == null) return write.measureText(text)
        var x = 0
        for (c in text) x += place(c).let { if (it < 0) GAP else wide[it] + 1 }
        return x.toFloat()
    }

    /** With the top of the 16 rows of a letter at [y]. Returns where it ends. */
    fun text(on: Canvas, text: String, x: Float, y: Float, ink: Ink = Ink.CREAM): Float {
        val sheet = sheets[ink]
        if (sheet == null) {
            write.color = if (ink == Ink.PALE) Ink.BROWN.light else ink.light
            on.drawText(text, x, y + 13, write)
            return x + write.measureText(text)
        }
        other?.let { return written(on, it, text, x, y, ink) }
        var at = x
        for (c in text) {
            val n = place(c)
            if (n < 0) {
                at += GAP
                continue
            }
            val sx = n % 16 * 16 + left[n]
            from.set(sx, n / 16 * 16, sx + wide[n], n / 16 * 16 + 16)
            to.set(at, y, at + wide[n], y + 16)
            (bare ?: penned)?.let { letter(on, it, ink) } ?: draw(on, sheet)
            at += wide[n] + 1
        }
        return at
    }

    private fun written(on: Canvas, paint: Paint, text: String, x: Float, y: Float, ink: Ink): Float {
        val long = paint.measureText(text)
        val room = width(text)
        on.save()
        on.translate(x, y)
        if (long > room) on.scale(room / long, 1f)
        paint.shader = null
        paint.color = ink.shadow
        on.drawText(text, .6f, Lettering.BASE / 4 + .6f, paint)
        paint.color = ink.light
        if (ink == Ink.GOLD) paint.shader = golden
        on.drawText(text, 0f, Lettering.BASE / 4, paint)
        on.restore()
        return x + room
    }

    /** With the letters of the game four times as large, as far one from another as there, for [Lettering.sample]. */
    fun sample(on: Canvas, text: String, x: Float, y: Float, ink: Int, shade: Int) {
        val f = font ?: return
        val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        text.forEachIndexed { i, c ->
            val n = place(c).takeIf { it >= 0 } ?: return@forEachIndexed
            on.save()
            on.translate(x + i * 12 * 4 * .8f, y)
            on.scale(4 * .8f, 4f)
            for ((color, all) in listOf(shade to true, ink to false)) {
                paint.color = color
                on.drawPath(Pen.points { dx, dy -> f.getPixel(n % 16 * 16 + dx, n / 16 * 16 + dy).let { if (all) it != 0 else it == Color.WHITE } }, paint)
            }
            on.restore()
        }
    }

    /** The letter that is at [from] in the font, to [to]. */
    private fun letter(on: Canvas, all: Penned, ink: Ink) {
        from.set(from.left * PEN, from.top * PEN, from.right * PEN, from.bottom * PEN)
        dye.color = ink.shadow
        on.drawBitmap(all.shade, from, to, dye)
        dye.color = ink.light
        on.drawBitmap(if (ink == Ink.GOLD) all.gold else all.ink, from, to, dye)
    }

    /** What is at [from] in the picture of the game, to [to]. */
    private fun draw(on: Canvas, sheet: Sheet) = synchronized(sheet) {
        val n = sheet.times
        if (n > 1) from.set(from.left * n, from.top * n, from.right * n, from.bottom * n)
        on.drawBitmap(sheet.picture, from, to, if (n > 1) smooth else sharp)
    }

    fun centred(on: Canvas, text: String, middle: Float, y: Float, ink: Ink = Ink.CREAM) =
        text(on, text, Math.round(middle - width(text) / 2).toFloat(), y, ink)

    /** In lines no wider than [most], cut between words. */
    fun lines(text: String, most: Float): List<String> {
        if ('\n' in text) return text.split('\n').flatMap { lines(it, most) }
        val out = mutableListOf("")
        for (word in text.split(' ')) {
            val longer = if (out.last().isEmpty()) word else "${out.last()} $word"
            if (width(longer) <= most || out.last().isEmpty()) out[out.lastIndex] = longer else out += word
        }
        return out
    }

    // ---- materials ----

    private fun tile(on: Canvas, picture: Sheet?, part: Rect, x0: Float, y0: Float, x1: Float, y1: Float, instead: Int) {
        if (picture == null) {
            flat.color = instead
            on.drawRect(x0, y0, x1, y1, flat)
            return
        }
        var y = y0
        while (y < y1) {
            val h = minOf(part.height().toFloat(), y1 - y)
            var x = x0
            while (x < x1) {
                val w = minOf(part.width().toFloat(), x1 - x)
                piece(on, picture, part.left, part.top, w, h, x, y)
                x += w
            }
            y += h
        }
    }

    private fun piece(on: Canvas, picture: Sheet, sx: Int, sy: Int, w: Float, h: Float, x: Float, y: Float) {
        // Parts of a point only at the edges of a window: never seen.
        from.set(sx, sy, sx + Math.ceil(w.toDouble()).toInt(), sy + Math.ceil(h.toDouble()).toInt())
        to.set(x, y, x + from.width(), y + from.height())
        draw(on, picture)
    }

    fun fill(on: Canvas, color: Int, x0: Float, y0: Float, x1: Float, y1: Float) {
        flat.color = color
        on.drawRect(x0, y0, x1, y1, flat)
    }

    /** A line of one point around, inside the limits. */
    fun edge(on: Canvas, color: Int, x0: Float, y0: Float, x1: Float, y1: Float) {
        fill(on, color, x0, y0, x1, y0 + 1)
        fill(on, color, x0, y1 - 1, x1, y1)
        fill(on, color, x0, y0 + 1, x0 + 1, y1 - 1)
        fill(on, color, x1 - 1, y0 + 1, x1, y1 - 1)
    }

    /** What is there of a large picture that covers all the screen: no piece of it is seen twice. False without the picture. */
    private fun cut(on: Canvas, picture: Bitmap?, x0: Float, y0: Float, x1: Float, y1: Float): Boolean {
        picture ?: return false
        val k = minOf(DOTS, picture.width / (x1 - x0), picture.height / (y1 - y0))
        val wide = (x1 - x0) * k
        val tall = (y1 - y0) * k
        val x = Math.floorMod((x0 * k).toInt(), (picture.width - wide).toInt() + 1)
        val y = Math.floorMod((y0 * k).toInt(), (picture.height - tall).toInt() + 1)
        from.set(x, y, x + wide.toInt(), y + tall.toInt())
        to.set(x0, y0, x1, y1)
        on.drawBitmap(picture, from, to, smooth)
        return true
    }

    /** A board of the furniture in the Box. */
    fun wood(on: Canvas, x0: Float, y0: Float, x1: Float, y1: Float, chosen: Boolean = false, dark: Boolean = false) {
        if (!cut(on, timber, x0, y0, x1, y1)) tile(on, box, WOOD, x0, y0, x1, y1, rgb(184, 104, 48))
        if (dark) fill(on, 0x80000000.toInt(), x0, y0, x1, y1)
        edge(on, rgb(40, 20, 16), x0, y0, x1, y1)
        if (!dark) {
            fill(on, rgb(240, 184, 104), x0 + 1, y0 + 1, x1 - 1, y0 + 2)
            fill(on, rgb(104, 56, 32), x0 + 1, y1 - 2, x1 - 1, y1 - 1)
        }
        if (chosen) {
            edge(on, GOLDS[1], x0, y0, x1, y1)
            edge(on, GOLDS[3], x0 + 1, y0 + 1, x1 - 1, y1 - 1)
        }
    }

    // ---- the box of the lower screen ----

    private val brush = Paint(Paint.ANTI_ALIAS_FLAG or Paint.DITHER_FLAG)
    private val quilted by lazy {
        fittings?.invoke("terciopelo")?.let {
            BitmapShader(it, Shader.TileMode.REPEAT, Shader.TileMode.REPEAT).apply { setLocalMatrix(Matrix().apply { setScale(150f / it.width, 150f / it.height) }) }
        }
    }
    // Of one point: each use of them stretches the canvas.
    private val dusk = RadialGradient(.5f, .4f, .75f, intArrayOf(0x10000000, 0x30100004, 0xB00D0003.toInt()), floatArrayOf(0f, .5f, 1f), Shader.TileMode.CLAMP)
    private val hollow = RadialGradient(.5f, .1f, 1f, rgb(109, 17, 25), rgb(33, 3, 6), Shader.TileMode.CLAMP)
    private val lit = RadialGradient(.5f, .45f, .72f, intArrayOf(rgb(255, 207, 106), rgb(194, 84, 28), rgb(125, 24, 26)), floatArrayOf(0f, .5f, 1f), Shader.TileMode.CLAMP)
    private val brass = LinearGradient(0f, 0f, 0f, 1f, intArrayOf(rgb(255, 233, 160), rgb(217, 162, 58), rgb(150, 98, 28)), floatArrayOf(0f, .5f, 1f), Shader.TileMode.CLAMP)
    private val dull = LinearGradient(0f, 0f, 0f, 1f, intArrayOf(rgb(196, 172, 112), rgb(158, 122, 58), rgb(112, 78, 34)), floatArrayOf(0f, .5f, 1f), Shader.TileMode.CLAMP)
    private val halo = RadialGradient(.5f, .5f, .5f, 0xC0FFD08A.toInt(), 0x00FFD08A, Shader.TileMode.CLAMP)

    private fun shaded(on: Canvas, by: Shader, x0: Float, y0: Float, x1: Float, y1: Float, round: Float) {
        // The shape is drawn in its own size and only the shader is stretched.
        by.setLocalMatrix(Matrix().apply { setScale(x1 - x0, y1 - y0); postTranslate(x0, y0) })
        brush.shader = by
        on.drawRoundRect(x0, y0, x1, y1, round, round, brush)
        brush.shader = null
    }

    private fun round(on: Canvas, color: Int, x0: Float, y0: Float, x1: Float, y1: Float, round: Float) {
        brush.color = color
        on.drawRoundRect(x0, y0, x1, y1, round, round, brush)
        brush.color = -1
    }

    /** The quilted velvet that lines the box. */
    fun lining(on: Canvas, x0: Float, y0: Float, x1: Float, y1: Float) {
        val q = quilted
        if (q == null) fill(on, rgb(110, 16, 24), x0, y0, x1, y1) else {
            brush.shader = q
            on.drawRect(x0, y0, x1, y1, brush)
        }
        shaded(on, dusk, x0, y0, x1, y1, 0f)
    }

    /** A light on the velvet, behind somebody. */
    fun halo(on: Canvas, x: Float, y: Float, wide: Float, tall: Float) = shaded(on, halo, x - wide / 2, y - tall / 2, x + wide / 2, y + tall / 2, 0f)

    /** A hollow with its brim of brass; [on]: with light inside. */
    fun cell(c: Canvas, x0: Float, y0: Float, x1: Float, y1: Float, on: Boolean = false) {
        val r = minOf(4f, (x1 - x0) / 6)
        round(c, rgb(36, 14, 6), x0 - 1.75f, y0 - 1.75f, x1 + 1.75f, y1 + 1.75f, r + 1.75f)
        round(c, if (on) rgb(255, 216, 115) else rgb(176, 122, 50), x0 - 1.1f, y0 - 1.1f, x1 + 1.1f, y1 + 1.1f, r + 1.1f)
        shaded(c, if (on) lit else hollow, x0, y0, x1, y1, r)
        if (!on) {
            c.save()
            c.clipRect(x0, y0, x1, y0 + 3)
            for (i in 1..3) round(c, 0x40000000, x0, y0, x1, y1 - i, r).also { c.clipRect(x0, y0, x1, y0 + 3f - i) }
            c.restore()
        }
    }

    /** A plate of brass for a name or a button; without [on], with less light. */
    fun plate(c: Canvas, x0: Float, y0: Float, x1: Float, y1: Float, on: Boolean = true, chosen: Boolean = false) {
        round(c, 0x60000000, x0 - .5f, y0 + .5f, x1 + .5f, y1 + 1.4f, 2.4f)
        round(c, if (chosen) rgb(255, 240, 190) else rgb(66, 34, 8), x0 - (if (chosen) 1.2f else .5f), y0 - (if (chosen) 1.2f else .5f), x1 + (if (chosen) 1.2f else .5f), y1 + (if (chosen) 1.2f else .5f), 2.6f)
        if (chosen) round(c, rgb(66, 34, 8), x0 - .4f, y0 - .4f, x1 + .4f, y1 + .4f, 2.2f)
        round(c, if (on) rgb(255, 244, 192) else rgb(206, 184, 130), x0, y0, x1, y1, 2f)
        shaded(c, if (on) brass else dull, x0 + .5f, y0 + .5f, x1 - .5f, y1 - .5f, 1.6f)
    }

    /** The brass at a corner of the box; [right] and [down]: at which one. */
    fun corner(on: Canvas, x: Float, y: Float, size: Float, right: Boolean, down: Boolean) {
        val p = fittings?.invoke("esquina") ?: return
        on.save()
        on.translate(x, y)
        on.scale(if (right) -1f else 1f, if (down) -1f else 1f)
        whole(on, p, 0f, 0f, size, size * p.height / p.width)
        on.restore()
    }

    /** One of the fittings, [size] across, with its middle there; false if there is none. */
    fun fitting(on: Canvas, name: String, x: Float, y: Float, size: Float): Boolean {
        val p = fittings?.invoke(name) ?: return false
        whole(on, p, x - size / 2, y - size / 2, x + size / 2, y + size / 2)
        return true
    }

    /** Red enamel with a letter on it, or a stud of brass. */
    fun disc(on: Canvas, x: Float, y: Float, r: Float, gold: Boolean = false) {
        brush.color = if (gold) rgb(66, 34, 8) else rgb(255, 233, 160)
        on.drawCircle(x, y, r, brush)
        brush.color = if (gold) rgb(240, 184, 74) else rgb(163, 39, 31)
        on.drawCircle(x, y, r - .8f, brush)
        if (gold) {
            brush.color = rgb(255, 240, 190)
            on.drawCircle(x - r * .25f, y - r * .25f, r * .28f, brush)
        }
        brush.color = -1
    }

    private val needle = android.graphics.Path()

    /** [toward]: degrees from the north, with the clock. [r]: of its case. */
    fun compass(on: Canvas, x: Float, y: Float, r: Float, toward: Float) {
        val p = fittings?.invoke("brujula") ?: return
        val k = r / 200  // its case is 200 of its pixels, with its middle at 220, 290
        whole(on, p, x - 220 * k, y - 290 * k, x + (p.width - 220) * k, y + (p.height - 290) * k)
        val names = if (Texts.language == "es") "NESO" else "NESW"
        for ((i, at) in listOf(0f to -.66f, .69f to 0f, 0f to .7f, -.69f to 0f).withIndex()) {
            fitted(on, names.substring(i, i + 1), x + at.first * r, y + at.second * r - 8, r * .3f, if (i == 0) Ink.RED else Ink.BROWN, r * .025f)
        }
        on.save()
        on.translate(x, y)
        on.rotate(toward)
        for ((end, light, dark) in listOf(Triple(-r * .52f, rgb(210, 54, 31), rgb(143, 27, 18)), Triple(r * .48f, rgb(233, 226, 208), rgb(167, 156, 134)))) for (half in listOf(1, -1)) {
            needle.rewind()
            needle.moveTo(0f, end)
            needle.lineTo(half * r * .09f, 0f)
            needle.lineTo(0f, 0f)
            needle.close()
            brush.color = if (half > 0) light else dark
            on.drawPath(needle, brush)
        }
        brush.color = rgb(58, 32, 6)
        on.drawCircle(0f, 0f, r * .1f, brush)
        brush.color = rgb(226, 174, 69)
        on.drawCircle(0f, 0f, r * .075f, brush)
        brush.color = -1
        on.restore()
    }

    /** As [centred], [size] times as large and never wider than [most]. */
    fun fitted(on: Canvas, text: String, middle: Float, y: Float, most: Float, ink: Ink = Ink.CREAM, size: Float = 1f) {
        val k = minOf(size, most / maxOf(1f, width(text)))
        on.save()
        on.translate(middle, y + 8)
        on.scale(k, k)
        text(on, text, -width(text) / 2, -8f, ink)
        on.restore()
    }

    /** Only the board, for the borders. */
    fun planks(on: Canvas, x0: Float, y0: Float, x1: Float, y1: Float) {
        if (!cut(on, timber, x0, y0, x1, y1)) tile(on, box, WOOD, x0, y0, x1, y1, rgb(184, 104, 48))
    }

    /** Dark boards behind everything; false without [timber]. */
    fun behind(on: Canvas, x0: Float, y0: Float, x1: Float, y1: Float): Boolean {
        if (!cut(on, timber, x0, y0, x1, y1)) return false
        fill(on, 0xB0120A08.toInt(), x0, y0, x1, y1)
        return true
    }

    /** The paper alone. */
    fun paper(on: Canvas, x0: Float, y0: Float, x1: Float, y1: Float) {
        val p = if (x1 - x0 > y1 - y0) lying else vellum
        if (p != null) {
            // Without its edges.
            from.set(p.width / 16, p.height / 16, p.width * 15 / 16, p.height * 15 / 16)
            to.set(x0, y0, x1, y1)
            on.drawBitmap(p, from, to, smooth)
        } else tile(on, parchment, PAPER, x0, y0, x1, y1, rgb(126, 106, 64))
    }

    /** An open parchment with its two rolls. */
    /** [clear]: lighter, for much to read. */
    fun parchment(on: Canvas, x0: Float, y0: Float, x1: Float, y1: Float, clear: Boolean = false) {
        if (vellum != null) return sheet(on, x0, y0, x1, y1)
        paper(on, x0 + 10, y0 + 12, x1 - 10, y1 - 12)
        if (clear) fill(on, 0xB0F0DCA8.toInt(), x0 + 10, y0 + 12, x1 - 10, y1 - 12)
        tile(on, parchment, LEFT_EDGE, x0 + 8, y0 + 12, x0 + 22, y1 - 12, rgb(74, 64, 40))
        tile(on, parchment, RIGHT_EDGE, x1 - 22, y0 + 12, x1 - 8, y1 - 12, rgb(74, 64, 40))
        for (y in listOf(y0, y1 - 23)) {
            val r = roll
            if (r == null) {
                fill(on, rgb(206, 184, 124), x0, y + 2, x1, y + 21)
                edge(on, rgb(92, 72, 40), x0, y + 2, x1, y + 21)
                continue
            }
            val end = minOf(50f, (x1 - x0) / 2)
            var x = x0 + end
            while (x < x1 - end) {
                val w = minOf(136f, x1 - end - x)
                piece(on, r, 52, 0, w, 23f, x, y)
                x += w
            }
            piece(on, r, 0, 0, end, 23f, x0, y)
            piece(on, r, 240 - end.toInt(), 0, end, 23f, x1 - end, y)
        }
    }

    /** The name of the game, [wide] points across. Returns how tall it is; 0 when there is none. */
    fun title(on: Canvas, x: Float, y: Float, wide: Float): Float {
        val t = title ?: return 0f
        val tall = wide * t.height / t.width
        whole(on, t, x, y, x + wide, y + tall)
        return tall
    }

    /** All of a picture, to there. */
    fun whole(on: Canvas, picture: Bitmap, x0: Float, y0: Float, x1: Float, y1: Float) {
        to.set(x0, y0, x1, y1)
        on.drawBitmap(picture, null, to, smooth)
    }

    /** Behind Ark, whose drawing is painted: assets/ark/fondo.webp if there is one, or dark velvet with light at [middle]. */
    fun stage(on: Canvas, x0: Float, y0: Float, x1: Float, y1: Float, middle: Float, floorOf: Float) {
        on.save()
        on.clipRect(x0, y0, x1, y1)
        val b = backdrop
        if (b != null) {
            val k = maxOf((x1 - x0) / b.width, (y1 - y0) / b.height)
            val x = (middle - b.width * k / 2).coerceIn(x1 - b.width * k, x0)
            whole(on, b, x, y1 - b.height * k, x + b.width * k, y1)
        } else {
            glow.shader = LinearGradient(0f, y0, 0f, y1, rgb(30, 14, 22), rgb(74, 30, 30), Shader.TileMode.CLAMP)
            on.drawRect(x0, y0, x1, y1, glow)
            glow.shader = RadialGradient(middle, y0 + (y1 - y0) * .42f, (y1 - y0) * .62f, intArrayOf(0xD0D8964C.toInt(), 0x60A05030, 0), floatArrayOf(0f, .5f, 1f), Shader.TileMode.CLAMP)
            on.drawRect(x0, y0, x1, y1, glow)
            if (floorOf < y1) {
                glow.shader = LinearGradient(0f, floorOf, 0f, y1, 0x90200C12.toInt(), 0x30200C12, Shader.TileMode.CLAMP)
                on.drawRect(x0, floorOf, x1, y1, glow)
            }
        }
        on.restore()
    }

    /** A sheet of real parchment, or the game's without one. */
    fun sheet(on: Canvas, x0: Float, y0: Float, x1: Float, y1: Float) {
        val p = (if (x1 - x0 > y1 - y0) lying else vellum) ?: return paper(on, x0, y0, x1, y1)
        whole(on, p, x0, y0, x1, y1)
    }

    /** The screen of what is saved, without what is written: the parchment on the sky of the cover. 1024 x 896; null without parchment. */
    fun board(): IntArray? {
        lying ?: return null
        val all = Bitmap.createBitmap(1024, 896, Bitmap.Config.ARGB_8888)
        val on = Canvas(all)
        on.scale(4f, 4f)
        Cover.sky(on, 256f, 224f, 0)
        val dark = Paint(Paint.ANTI_ALIAS_FLAG)
        for (n in 1..6) {
            dark.color = 0x22000000
            on.drawRoundRect(12f - n, 58f - n, 244f + n, 219f + n, 6f + n, 6f + n, dark)
        }
        sheet(on, 7f, 53f, 249f, 219f)
        return IntArray(1024 * 896).also { all.getPixels(it, 0, 1024, 0, 0, 1024, 896); all.recycle() }
    }

    /** The shadow of somebody who stands at [y]. */
    fun shadow(on: Canvas, middle: Float, y: Float, half: Float) {
        glow.shader = RadialGradient(0f, 0f, half * .8f, intArrayOf(0xB0000000.toInt(), 0x70000000, 0), floatArrayOf(0f, .6f, 1f), Shader.TileMode.CLAMP)
        on.save()
        on.translate(middle, y)
        on.scale(1f, .2f)
        on.drawCircle(0f, 0f, half * .8f, glow)
        on.restore()
    }

    private val glow = Paint(Paint.ANTI_ALIAS_FLAG or Paint.DITHER_FLAG)

    /** How much there is left of something. */
    fun bar(on: Canvas, x0: Float, y: Float, x1: Float, part: Float, light: Int, dark: Int) {
        fill(on, rgb(30, 18, 12), x0, y, x1, y + 7)
        edge(on, GOLDS[3], x0, y, x1, y + 7)
        val end = x0 + 1 + (x1 - x0 - 2) * part.coerceIn(0f, 1f)
        fill(on, dark, x0 + 1, y + 1, end, y + 6)
        fill(on, light, x0 + 1, y + 1, end, y + 3)
    }

    /** The name of the game as its own title writes it, [size] times as large, from its first point; false without a game. */
    fun logo(on: Canvas, x: Float, y: Float, size: Float): Boolean {
        val l = logo ?: return false
        on.save()
        on.translate(x - 2 * size, y)
        on.scale(size, size)
        piece(on, l, 0, 0, 160f, 72f, 0f, 0f)
        on.restore()
        return true
    }

    /** A dark hole in the wood for a thing. */
    fun slot(on: Canvas, x: Float, y: Float, size: Float) {
        fill(on, rgb(24, 16, 14), x, y, x + size, y + size)
        edge(on, rgb(150, 74, 34), x, y, x + size, y + size)
        fill(on, rgb(70, 34, 22), x + 1, y + 1, x + size - 1, y + 2)
    }

    fun chosen(on: Canvas, x: Float, y: Float, size: Float) {
        edge(on, GOLDS[0], x - 1, y - 1, x + size + 1, y + size + 1)
        edge(on, GOLDS[3], x - 2, y - 2, x + size + 2, y + size + 2)
    }

    /** The marble hall of the Box, as wide as it is asked, with its top at [y]. */
    fun hall(on: Canvas, x0: Float, x1: Float, y: Float, main: Boolean, rows: Float) {
        val b = box ?: return fill(on, rgb(24, 16, 14), x0, y, x1, y + rows)
        mirrored(on, b, x0, x1, y, rows, 216f, if (main) 0 else 256, if (main) HALL_TOP else 256 + HALL_TOP, 256)
    }

    /** The red velvet of the spells, 256 wide and 178 tall, with more velvet at the sides; larger if it has to be taller. */
    fun velvet(on: Canvas, x0: Float, x1: Float, y: Float, rows: Float) {
        val s = spells ?: return fill(on, rgb(120, 12, 12), x0, y, x1, y + rows)
        cloth(on, x0, y, x1, y + rows)
        // The rings are only once, between their two posts: more of them at the sides would look like more spells.
        val size = velvetSize(x1 - x0, rows)
        val half = 152 * size
        val middle = (x0 + x1) / 2
        val top = y + (rows - VELVET * size) / 2
        mirrored(on, s, maxOf(x0, middle - half), minOf(x1, middle + half), top, VELVET * size, VELVET, 0, HALL_TOP, 0)
    }

    fun velvetSize(width: Float, rows: Float) = minOf(rows / VELVET, width / 256).coerceAtLeast(1f)

    /** A piece 256 wide in the middle, and itself in a mirror at the sides as many times as it takes; [other], the mirror begins there in the picture. */
    private fun mirrored(on: Canvas, picture: Sheet, x0: Float, x1: Float, y: Float, rows: Float, most: Float, sx: Int, sy: Int, other: Int) {
        val size = maxOf(1f, rows / most)
        val middle = Math.round((x0 + x1) / 2).toFloat()
        val times = Math.ceil(((x1 - x0) / 2 / size - 128) / 256.0).toInt().coerceAtLeast(0)
        on.save()
        on.clipRect(x0, y, x1, y + rows)
        on.translate(middle, y)
        on.scale(size, size)
        for (i in -times..times) {
            val x = -128f + 256 * i
            val turned = i % 2 != 0
            on.save()
            if (turned) on.scale(-1f, 1f, x + 128, 0f)
            piece(on, picture, if (turned && other != 0) other else sx, if (turned && other != 0) other + HALL_TOP else sy, 256f, minOf(most, Math.ceil(rows / size.toDouble()).toFloat()), x, 0f)
            on.restore()
        }
        on.restore()
    }

    /** Only cloth, for the borders. */
    fun cloth(on: Canvas, x0: Float, y0: Float, x1: Float, y1: Float) = tile(on, spells, CLOTH, x0, y0, x1, y1, rgb(150, 16, 16))

    /** For the borders: one side of the main room, with its door in the middle and what is before it; 216 tall. */
    fun door(on: Canvas, middle: Float, y: Float, left: Boolean) {
        val b = box ?: return
        // From the wall to where the desk begins.
        val at = if (left) 0 else 130
        val wide = 132
        piece(on, b, at, HALL_TOP, wide.toFloat(), 216f, middle - (if (left) 66 else 202 - 130), y)
    }

    /** Not from the main thread: a place of the game takes its time. */
    fun load(name: String): Bitmap? = game?.picture(name)

    /** Something of the main room: the parchment on its easel, the chest, the open book. */
    fun thing(on: Canvas, what: Rect, middle: Float, centre: Float) {
        val w = what.width()
        val h = what.height()
        val x = Math.round(middle - w / 2f).toFloat()
        val y = Math.round(centre - h / 2f).toFloat()
        edge(on, rgb(40, 20, 16), x - 1, y - 1, x + w + 1, y + h + 1)
        box?.let { piece(on, it, what.left, what.top, w.toFloat(), h.toFloat(), x, y) }
    }

    fun icon(on: Canvas, id: Int, x: Float, y: Float, size: Float) {
        val picture = icons.getOrPut(id) { (if (game != null) things?.invoke(id) else null) ?: game?.large("icon:$id", 8) ?: game?.picture("icon:$id") } ?: return
        to.set(x, y, x + size, y + size)
        on.drawBitmap(picture, null, to, if (picture.width > 16) smooth else sharp)
    }

    /** A word on wood, below in a screen [w] wide and 270 high. */
    fun sign(c: Canvas, text: String, w: Float) {
        val half = width(text) / 2 + 12
        val middle = Math.round(w / 2).toFloat()
        wood(c, middle - half, 238f, middle + half, 262f)
        centred(c, text, middle, 242f)
    }

    fun picture(on: Canvas, picture: Bitmap, part: Rect?, x0: Float, y0: Float, x1: Float, y1: Float, soft: Boolean, tint: ColorFilter? = null) {
        to.set(x0, y0, x1, y1)
        val paint = if (soft) smooth else sharp
        paint.colorFilter = tint
        on.drawBitmap(picture, part, to, paint)
        paint.colorFilter = null
    }

    /** [tile] over and over in [where], as if one of them began at ([x], [y]), [size] times as large. */
    fun tiles(on: Canvas, tile: Bitmap, where: RectF, x: Float, y: Float, size: Float, soft: Boolean, tint: ColorFilter?) {
        val paint = Paint().apply { isFilterBitmap = soft; colorFilter = tint }
        paint.shader = BitmapShader(tile, Shader.TileMode.REPEAT, Shader.TileMode.REPEAT).apply {
            setLocalMatrix(Matrix().apply { setScale(size, size); postTranslate(x, y) })
        }
        on.drawRect(where, paint)
    }

    /** A magic rock of the game; false without one. */
    fun rock(on: Canvas, x: Float, y: Float, size: Float): Boolean {
        if (Drawn.on) {
            facets(on, ROCK, x, y, size / 16)
            return true
        }
        val r = rock ?: (game?.large("rock", 8) ?: game?.picture("rock"))?.also { rock = it } ?: return false
        picture(on, r, null, x, y, x + size, y + size, soft = r.width > 16)
        return true
    }
    private var rock: Bitmap? = null

    /** A cut gem, 9 by 11. Not the game's: ours. */
    /** Drawn with lines, so that it is as sharp as the screen. */
    private fun facets(on: Canvas, all: List<Pair<Int, FloatArray>>, x: Float, y: Float, k: Float) {
        val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        for ((color, at) in all) {
            val path = Path()
            for (i in at.indices step 2) if (i == 0) path.moveTo(x + at[0] * k, y + at[1] * k) else path.lineTo(x + at[i] * k, y + at[i + 1] * k)
            path.close()
            paint.color = color
            on.drawPath(path, paint)
        }
    }

    fun gem(on: Canvas, x: Float, y: Float) = if (Drawn.on) facets(on, FACETS, x, y, 1f) else GEM.forEachIndexed { row, line ->
        line.forEachIndexed { column, c ->
            val color = when (c) {
                '#' -> rgb(60, 28, 12)
                'a' -> GOLDS[0]
                'b' -> GOLDS[1]
                'c' -> GOLDS[2]
                'd' -> GOLDS[3]
                else -> return@forEachIndexed
            }
            fill(on, color, x + column, y + row, x + column + 1, y + row + 1)
        }
    }

    /** Two notes of music around a point, 32 by 30. Not the game's: ours. */
    fun notes(on: Canvas, middle: Float, centre: Float) {
        fun part(color: Int, by: Float) {
            fun bar(x0: Float, y0: Float, x1: Float, y1: Float) = fill(on, color, middle + x0 + by, centre + y0 + by, middle + x1 + by, centre + y1 + by)
            bar(-8f, -13f, -5f, 9f)
            bar(9f, -16f, 12f, 6f)
            for (i in 0 until 5) bar(-8f + i * 4, -13f - i * .75f, -4f + i * 4, -8f - i * .75f)
            for (x in listOf(-11f, 6f)) {
                val y = if (x < 0) 9f else 6f
                bar(x - 3, y - 2, x + 5, y + 3)
                bar(x - 1.5f, y - 3, x + 6, y + 2)
            }
        }
        part(rgb(60, 10, 12), 1.5f)
        part(GOLDS[1], 0f)
    }

    companion object {
        private const val PEN = 8  // times as big are the letters kept
        /** Of [timber] for each point. */
        private const val DOTS = 3.2f

        fun rgb(r: Int, g: Int, b: Int) = Color.rgb(r, g, b)

        /** What the letter [n] of the game is. */
        fun letter(n: Int, spanish: Boolean): String = when (n) {
            in 0x21..0x3A -> "${'A' + (n - 0x21)}"
            in 0x41..0x5A -> "${'a' + (n - 0x41)}"
            in 0x63..0x6C -> "${'0' + (n - 0x63)}"
            0x1E -> if (spanish) "" else "br"
            0x1F -> if (spanish) "" else "ir"
            0x40 -> if (spanish) "º" else "ed"
            else -> ((if (spanish) SPANISH else ENGLISH).entries.firstOrNull { it.value == n } ?: SIGNS.entries.firstOrNull { it.value == n })?.key?.toString().orEmpty()
        }
        val GOLDS = intArrayOf(rgb(255, 238, 120), rgb(255, 206, 60), rgb(244, 150, 36), rgb(206, 92, 24))

        /** The game shows the rooms of the Box from this row on. */
        const val VELVET = 178f
        private const val HALL_TOP = 5
        private const val GAP = 5
        private val OTHERS = mapOf('\u2019' to "'", '\u2018' to "'", '\u201C' to "\"", '\u201D' to "\"", '&' to "and", ';' to ",", '\u2013' to "-", '\u2014' to "-", '\u2026' to ".", '[' to "(", ']' to ")", '*' to "-", '_' to "-", '"' to "'")
        private val WOOD = Rect(50, 81, 78, 91)
        private val PAPER = Rect(48, 400, 208, 640)
        private val LEFT_EDGE = Rect(20, 400, 34, 640)
        private val RIGHT_EDGE = Rect(222, 400, 236, 640)
        private val CLOTH = Rect(28, 54, 44, 68)
        val EASEL = Rect(176, 127, 192, 153)
        val CHEST = Rect(128, 96, 144, 112)
        val BOOK = Rect(128, 126, 144, 137)
        private val SPANISH = mapOf('á' to 0x3B, 'é' to 0x3C, 'í' to 0x3D, 'ñ' to 0x3E, 'ó' to 0x3F, 'º' to 0x40, 'ú' to 0x5B, 'ü' to 0x5C, '¿' to 0x5D, '¡' to 0x5E)
        private val ENGLISH = mapOf('ü' to 0x3B, 'ä' to 0x3C, 'ö' to 0x3E)
        private val SIGNS = mapOf('?' to 0x60, '(' to 0x61, ')' to 0x62, '!' to 0x6D, ',' to 0x6E, ':' to 0x6F, '"' to 0x74, '\'' to 0x76, '*' to 0x7A, '+' to 0x7B, '-' to 0x7C, '/' to 0x7D, '&' to 0x7E, '.' to 0x7F,
            '→' to 0x70, '←' to 0x71, '↑' to 0x72, '↓' to 0x73, '%' to 0x79)
        private fun facet(r: Int, g: Int, b: Int, vararg at: Float) = rgb(r, g, b) to at

        /** The gem of gold, in 9 x 11: its edge, and then each face with its light. */
        private val FACETS = listOf(
            facet(60, 28, 12, 2.1f, 0f, 6.9f, 0f, 9f, 2.7f, 4.5f, 11f, 0f, 2.7f),
            facet(255, 246, 196, 2.5f, .7f, 4.5f, .7f, 3f, 2.8f, .9f, 2.8f),
            facet(255, 224, 120, 4.5f, .7f, 6f, 2.8f, 3f, 2.8f),
            facet(232, 176, 64, 4.5f, .7f, 6.5f, .7f, 8.1f, 2.8f, 6f, 2.8f),
            facet(255, 214, 104, .8f, 3.2f, 2.9f, 3.2f, 4.3f, 10f),
            facet(240, 186, 72, 3.1f, 3.2f, 5.9f, 3.2f, 4.5f, 10.1f),
            facet(176, 108, 30, 6.1f, 3.2f, 8.2f, 3.2f, 4.7f, 10f),
            facet(255, 252, 232, 1.5f, 3.6f, 2.3f, 3.6f, 3.1f, 6.6f),
        )

        /** The magic rock, in 16 x 16: three crystals of blue and a glint. */
        private val ROCK = listOf(
            facet(10, 18, 52, 7.9f, .2f, 11.4f, 4f, 11.5f, 5.6f, 13.4f, 5.2f, 15.6f, 8.2f, 14.2f, 13.6f, 8.2f, 15.8f, 2f, 13.8f, .4f, 8.8f, 2.4f, 6.2f, 4.4f, 6.8f, 4.5f, 4f),
            facet(70, 132, 226, 2.5f, 7.1f, 4.6f, 9.4f, 5.2f, 14f, 2.7f, 13.2f, 1.2f, 9f),
            facet(150, 204, 255, 2.5f, 7.1f, 4.6f, 9.4f, 3f, 10.2f, 1.2f, 9f),
            facet(40, 82, 176, 13.2f, 6.1f, 14.8f, 8.4f, 13.5f, 13f, 10.6f, 14f, 11.2f, 8.4f),
            facet(104, 166, 244, 13.2f, 6.1f, 12.8f, 9f, 11f, 13.8f, 11.2f, 8.4f),
            facet(196, 232, 255, 7.8f, 1.2f, 7.6f, 5.6f, 5.2f, 4.5f),
            facet(116, 180, 250, 7.8f, 1.2f, 10.6f, 4.4f, 7.6f, 5.6f),
            facet(92, 156, 242, 5.2f, 4.8f, 7.5f, 5.9f, 8f, 14.9f, 5.4f, 14.1f),
            facet(38, 78, 178, 10.7f, 4.7f, 7.8f, 5.9f, 8.3f, 14.9f, 10.8f, 14f),
            facet(222, 244, 255, 5.7f, 5.6f, 6.5f, 6f, 6.7f, 11.4f, 6f, 10.2f),
            facet(255, 255, 255, 12.6f, .4f, 13.1f, 2.1f, 14.8f, 2.6f, 13.1f, 3.1f, 12.6f, 4.8f, 12.1f, 3.1f, 10.4f, 2.6f, 12.1f, 2.1f),
        )
        private val GEM = listOf(
            "..#####..",
            ".#aabbc#.",
            "#aabbbcc#",
            "#a######d",
            "#aabbccd#",
            "#aabbccd#",
            ".#abbcd#.",
            ".#abbcd#.",
            "..#abd#..",
            "...#b#...",
            "....#....",
        )
    }
}
