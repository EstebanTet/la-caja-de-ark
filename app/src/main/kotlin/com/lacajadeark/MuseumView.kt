package com.lacajadeark

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Rect
import android.graphics.RectF
import android.os.SystemClock
import android.view.MotionEvent
import android.view.VelocityTracker
import android.view.View
import android.widget.OverScroller
import java.util.concurrent.Executor
import kotlin.math.abs

/**
 * The museum: five halls and the music box, the pieces of each on its wall, and each piece with its picture and what is told of it. What has
 * not been seen while playing is a gap in the wall. In points of the game. [work]: where the pictures are made, one by one.
 */
@SuppressLint("ViewConstructor")
class MuseumView(
    context: Context, private val art: Art, private val game: Game, private val travels: Travels, private val work: Executor, private val onMusic: () -> Unit, private val onLeave: () -> Unit,
) : View(context) {
    /** Pixels that something else takes at each side. */
    var aside: () -> Float = { 0f }

    // ---- where one is ----

    internal var hall: Hall? = null
        private set
    /** The one that is being looked at closely. */
    internal var piece: Piece? = null
        private set
    private var on = 0
    private val pieces get() = hall?.pieces.orEmpty()
    private val known = Hall.entries.associateWith { h -> h.pieces.map(travels::knows) }

    private fun seen(n: Int) = known.getValue(hall!!)[n]

    /** The last one is that of the music box. */
    private fun door(n: Int) = if (n < Hall.entries.size) enter(Hall.entries[n]) else onMusic()

    private fun enter(which: Hall) {
        hall = which
        on = known.getValue(which).indexOf(true).coerceAtLeast(0)
        scroll = 0f
        show()
    }

    private fun open(n: Int) {
        on = n
        if (!seen(n)) return
        piece = pieces[n]
        movements = emptyList()
        worth = emptyList()
        movement = 0
        frames = emptyList()
        look(pieces[n])
    }

    /** False when there is nowhere to go back to. */
    fun back(): Boolean {
        when {
            piece != null -> {
                piece = null
                frames = emptyList()
                scene = null
                plate = null
                drawn = null
                show()
            }
            hall != null -> {
                on = hall!!.ordinal
                hall = null
            }
            else -> return false
        }
        invalidate()
        return true
    }

    // ---- pad ----

    fun move(x: Int, y: Int) {
        when {
            piece != null -> if (y != 0) turn(y) else change(x)
            hall == null -> {
                val to = on + x + y * across
                on = if (y == 0) to.mod(DOORS) else if (to in 0 until DOORS) to else on
            }
            else -> {
                val to = on + x + y * columns
                if (to in pieces.indices) on = to else if (y > 0 && on / columns < pieces.lastIndex / columns) on = pieces.lastIndex
                show()
            }
        }
        invalidate()
    }

    fun activate() {
        when {
            piece != null -> change(1)
            hall == null -> door(on)
            else -> open(on)
        }
        invalidate()
    }

    /** To another piece among those that are known, or to another hall. */
    fun turn(by: Int) {
        val now = hall ?: return
        if (piece == null) return enter(Hall.entries[(now.ordinal + by).mod(Hall.entries.size)]).also { invalidate() }
        var n = on
        do n = (n + by).mod(pieces.size) while (!seen(n))
        if (n != on) open(n)
        invalidate()
    }

    /** To another movement. */
    private fun change(by: Int) {
        if (by == 0 || movements.size < 2) return
        movement = (movement + by).mod(movements.size)
        drawnSince = SystemClock.uptimeMillis() - Drawn.STAY  // what is asked for is of the game
        look(movements[movement])
    }

    // ---- pictures ----

    private val small = HashMap<Piece, Bitmap?>()
    private var scene: Bitmap? = null
    /** The place behind somebody. */
    private var behind: Bitmap? = null
    private var plate: Bitmap? = null
    private var plateSince = 0L
    private var credit = ""
    private var worth = emptyList<String>()
    /** Drawn by hand; it takes turns with how the game has it. */
    private var drawn: Bitmap? = null
    private var drawnSince = 0L
    private val paint = android.graphics.Paint(android.graphics.Paint.FILTER_BITMAP_FLAG)
    internal var movements = emptyList<Movement>()
        private set
    private var movement = 0
    /** Those of the movement in sight, as they come. */
    private var frames = emptyList<Bitmap>()
    private var framesOf: Movement? = null
    private var since = 0L

    private fun movementsOf(piece: Piece) = piece.sets.flatMap { Movement.of(it, game.about("actor:$it"), if (it == piece.sets[0]) piece.pose else 0) }

    private fun <T> later(make: () -> T, then: (T) -> Unit) = work.execute {
        val made = make()
        post {
            then(made)
            invalidate()
        }
    }

    private fun look(at: Piece) {
        val here = { piece === at }
        scene = null
        behind = null
        plate = null
        drawn = null
        credit = ""
        if (at.sets.isNotEmpty()) later({ if (here()) Drawn.of(context.assets, at.sets) else null }) {
            if (here() && it != null) {
                drawn = it
                drawnSince = SystemClock.uptimeMillis()
            }
        }
        val alone = at.sets.isEmpty()
        later({ if (here()) game.picture(at.picture) else null }) { if (here()) if (alone) scene = it else behind = it }
        if (at.monster > 0) later({ game.about("monster:${at.monster}").split('\t') }) { if (here() && it.size == 4) worth = it }
        at.plate?.let { name ->
            later({ plateOf(name) }) { (picture, by) ->
                if (here()) {
                    plate = picture
                    plateSince = SystemClock.uptimeMillis()
                    credit = by
                }
            }
        }
        later({ if (here()) game.large(at.picture, 2) else null }) { if (here() && it != null) if (alone) scene = it else behind = it }
        if (!alone) later({ movementsOf(at) }) {
            if (!here() || it.isEmpty()) return@later
            movements = it
            look(it[0])
        }
    }

    private fun look(at: Movement) {
        val here = { framesOf === at }
        framesOf = at
        val made = arrayOfNulls<Bitmap>(at.times.size)
        // First as the game has them, and then drawn again: the finer ones take a while. As large as they are seen, if they are not too much to keep.
        val times = listOf(16, 8, 4).first { it == 4 || at.times.size * at.width * at.height * it * it <= MOST }
        for (fine in listOf(false, true)) at.times.indices.forEach { i ->
            later({ if (!here()) null else at.picture(i).let { if (fine) game.large(it, times) else game.picture(it) } }) {
                if (!here() || it == null) return@later
                made[i] = it
                if (made.all { m -> m != null }) {
                    if (!fine) since = SystemClock.uptimeMillis()
                    frames = made.map { m -> m!! }
                }
            }
        }
    }

    private fun plateOf(name: String): Pair<Bitmap?, String> = runCatching {
        val by = context.assets.open("museum/$name.txt").use { it.readBytes().decodeToString().trim() }
        context.assets.open("museum/$name.webp").use(BitmapFactory::decodeStream) to by.split('|').let { if (Texts.language == "es") it.first() else it.last() }
    }.getOrDefault(null to "")

    /** For the wall. It comes back here when it is made. */
    private fun small(of: Piece): Bitmap? {
        if (of !in small) {
            small[of] = null
            later({
                Drawn.of(context.assets, of.sets, 4)?.let { return@later it }
                val first = movementsOf(of).firstOrNull()
                if (first != null) game.picture(first.picture(0))
                else game.picture(of.picture)?.let { all ->
                    // The middle of it, no larger than it will be seen.
                    val side = minOf(all.width, all.height)
                    val part = Bitmap.createBitmap(all, (all.width - side) / 2, (all.height - side) / 2, side, side)
                    if (side > 192) Bitmap.createScaledBitmap(part, 192, 192, true) else part
                }
            }) { small[of] = it }
        }
        return small[of]
    }

    // ---- places ----

    internal var scale = 1f
        private set
    private var tall = LOW
    private var left = 0f
    private var top = 0f
    private var right = 0f
    /** Doors in a row. */
    private var across = 3
    private var columns = 1
    internal val spots = LinkedHashMap<String, RectF>()
    private val wall = RectF()
    private var scroll = 0f
    private val roll = OverScroller(context)
    private val most get() = maxOf(0f, ((pieces.size + columns - 1) / columns) * CELL - wall.height())

    private fun show() {
        roll.forceFinished(true)
        if (hall == null || columns < 1 || wall.isEmpty) return
        val y = on / columns * CELL
        scroll = scroll.coerceIn(y + CELL - wall.height(), maxOf(y, y + CELL - wall.height())).coerceIn(0f, most)
    }

    private fun spot(name: String, x0: Float, y0: Float, x1: Float, y1: Float) = spots.getOrPut(name) { RectF() }.set(x0, y0, x1, y1)

    override fun onDraw(canvas: Canvas) {
        if (roll.computeScrollOffset()) scroll = roll.currY / 10f
        art.backdrop(canvas, width, height)
        val room = width - 2 * aside()
        scale = minOf(height / (LOW + 20), room / LEAST)
        tall = height / scale - 20
        val across = minOf(room / scale - 8, 500f)
        left = Math.round((width / scale - across) / 2).toFloat()
        right = left + across
        top = 10f
        spots.clear()
        canvas.save()
        canvas.scale(scale, scale)
        header(canvas)
        val shown = piece
        when {
            shown != null -> piece(canvas, shown)
            hall != null -> wall(canvas)
            else -> halls(canvas)
        }
        canvas.restore()
        if (shown != null && (frames.size > 1 || plate != null || drawn != null) || !roll.isFinished) postInvalidateOnAnimation()
    }

    private fun header(c: Canvas) {
        art.wood(c, left, top, right, top + BAR)
        button(c, "back", left + 4, top + 3, left + 26, top + BAR - 3, BACK_ICON)
        art.centred(c, Texts(hall?.title ?: Say.MUSEUM), (left + right) / 2, top + 4, Art.Ink.CREAM)
        if (hall == null) return
        button(c, "after", right - 26, top + 3, right - 4, top + BAR - 3, RIGHT_ICON)
        button(c, "before", right - 50, top + 3, right - 28, top + BAR - 3, LEFT_ICON)
    }

    private fun button(c: Canvas, name: String, x0: Float, y0: Float, x1: Float, y1: Float, icon: List<String>) {
        art.button(c, x0, y0, x1, y1, icon, 1f, false, held == name)
        spot(name, x0, y0, x1, y1)
    }

    private fun halls(c: Canvas) {
        across = if (tall > 300) 2 else 3
        val rows = DOORS / across
        val wide = (right - left - 8 * (across - 1)) / across
        val high = minOf((tall - BAR - 24 - 8 * rows) / rows, wide * 1.7f)
        val y0 = top + BAR + 8 + (tall - BAR - 24 - (high + 8) * rows) / 2
        for (n in 0 until DOORS) {
            val x = left + n % across * (wide + 8)
            val y = y0 + n / across * (high + 8)
            val chosen = n == on
            art.wood(c, x, y, x + wide, y + high, chosen = chosen)
            art.frame(c, x + 8, y + 8, x + wide - 8, y + high - 42, chosen)
            spot("hall $n", x, y, x + wide, y + high)
            val ink = if (chosen) Art.Ink.GOLD else Art.Ink.CREAM
            if (n == Hall.entries.size) {
                c.within(x + 8, y + 8, x + wide - 8, y + high - 42) {
                    art.cloth(c, x + 8, y + 8, x + wide - 8, y + high - 42)
                    art.notes(c, x + wide / 2, y + (high - 34) / 2)
                }
                art.centred(c, Texts(Say.MUSIC_BOX), x + wide / 2, y + high - 38, ink)
                art.centred(c, "${Track.entries.size} ${Texts(Say.SONGS)}", x + wide / 2, y + high - 22, Art.Ink.CREAM)
                continue
            }
            val h = Hall.entries[n]
            val list = known.getValue(h)
            // Not the first monster: a ball.
            val shown = h.pieces.filterIndexed { i, _ -> list[i] }.let { if (h == Hall.MONSTERS) it.getOrNull(it.size * 2 / 3) else it.firstOrNull() }
            c.within(x + 8, y + 8, x + wide - 8, y + high - 42) {
                if (shown == null) art.centred(c, "?", x + wide / 2, y + high / 2 - 25, Art.Ink.GOLD)
                else hung(c, shown, x + 8, y + 8, x + wide - 8, y + high - 42, 3)
            }
            art.centred(c, Texts(h.title), x + wide / 2, y + high - 38, ink)
            art.centred(c, "${list.count { it }} ${Texts(Say.OF)} ${list.size}", x + wide / 2, y + high - 22, Art.Ink.CREAM)
        }
        art.centred(c, Texts(Say.FILLS), (left + right) / 2, y0 + (high + 8) * rows, Art.Ink.CREAM)
    }

    /** The small picture of a piece in its place: somebody stands in the middle, and a view fills all. */
    private fun hung(c: Canvas, of: Piece, x0: Float, y0: Float, x1: Float, y1: Float, times: Int) {
        val picture = small(of) ?: return
        val w = x1 - x0
        val h = y1 - y0
        if (of.sets.isEmpty()) return filling(c, picture, x0, y0, x1, y1)
        art.fill(c, Art.rgb(58, 40, 30), x0, y0, x1, y1)
        val drawn = Drawn.has(context.assets, of)
        val k = minOf(if (drawn) 9f else times.toFloat(), (w - 4) / picture.width, (h - 4) / picture.height).let { if (it >= 1 && !drawn) it.toInt().toFloat() else it }
        val x = x0 + (w - picture.width * k) / 2
        val y = y0 + (h - picture.height * k) / 2
        art.picture(c, picture, null, x, y, x + picture.width * k, y + picture.height * k, soft = k < 1 || drawn)
    }

    /** As much of the picture as fills the place, from its middle. */
    private fun filling(c: Canvas, picture: Bitmap, x0: Float, y0: Float, x1: Float, y1: Float) {
        val k = maxOf((x1 - x0) / picture.width, (y1 - y0) / picture.height)
        val w = ((x1 - x0) / k).toInt().coerceIn(1, picture.width)
        val h = ((y1 - y0) / k).toInt().coerceIn(1, picture.height)
        val x = (picture.width - w) / 2
        val y = (picture.height - h) / 2
        art.picture(c, picture, Rect(x, y, x + w, y + h), x0, y0, x1, y1, soft = true)
    }

    /** As [filling], but what does not fit goes by, there and back: none of it is lost. */
    private fun drifting(c: Canvas, picture: Bitmap, x0: Float, y0: Float, x1: Float, y1: Float) {
        val k = maxOf((x1 - x0) / picture.width, (y1 - y0) / picture.height)
        val over = maxOf(picture.width * k - (x1 - x0), picture.height * k - (y1 - y0))
        // From the middle, some points a second, resting at the ends.
        val turn = (SystemClock.uptimeMillis() - plateSince) / 1000f * PACE / maxOf(over, 1f) * 2
        val at = (.5f - .62f * kotlin.math.sin(turn)).coerceIn(0f, 1f)
        val x = x0 - (picture.width * k - (x1 - x0)) * at
        val y = y0 - (picture.height * k - (y1 - y0)) * at
        c.within(x0, y0, x1, y1) { art.picture(c, picture, null, x, y, x + picture.width * k, y + picture.height * k, soft = true) }
    }

    private fun wall(c: Canvas) {
        val y0 = top + BAR + 6
        val y1 = top + tall
        art.planks(c, left, y0, right, y1)
        art.edge(c, DARK, left, y0, right, y1)
        wall.set(left + 8, y0 + 4, right - 14, y1 - 28)
        columns = (wall.width() / CELL).toInt()
        val step = wall.width() / columns
        scroll = scroll.coerceIn(0f, most)
        c.within(wall.left, wall.top, wall.right, wall.bottom) {
            pieces.forEachIndexed { n, p ->
                val x = wall.left + n % columns * step
                val y = wall.top + n / columns * CELL - scroll
                if (y > wall.bottom || y + CELL < wall.top) return@forEachIndexed
                val x1 = x + step - 5
                val under = y + CELL - 5
                if (n == on) art.fill(c, Art.GOLDS[1], x + 1, y + 1, x1 + 4, under + 4)
                art.frame(c, x + 5, y + 5, x1, under, n == on)
                if (seen(n)) c.within(x + 5, y + 5, x1, under) { hung(c, p, x + 5, y + 5, x1, under, 1) }
                else art.centred(c, "?", (x + 5 + x1) / 2, y + CELL / 2 - 8, Art.Ink.PALE)
            }
        }
        if (most > 0) {
            val part = wall.height() * wall.height() / (wall.height() + most)
            val y = wall.top + scroll / most * (wall.height() - part)
            art.fill(c, DARK, right - 10, wall.top, right - 6, wall.bottom)
            art.fill(c, Art.GOLDS[2], right - 10, y, right - 6, y + part)
        }
        art.frame(c, left + 8, y1 - 22, right - 8, y1 - 5)
        val name = if (seen(on)) pieces[on].name else Texts(Say.UNKNOWN)
        art.text(c, name, left + 14, y1 - 22, if (seen(on)) Art.Ink.GOLD else Art.Ink.CREAM)
        val count = "${known.getValue(hall!!).count { it }} ${Texts(Say.OF)} ${pieces.size}"
        art.text(c, count, right - 14 - art.width(count), y1 - 22, Art.Ink.CREAM)
    }

    private fun piece(c: Canvas, p: Piece) {
        val y0 = top + BAR + 6
        val y1 = top + tall
        val middle = Math.round(left + (right - left) * .53f).toFloat()
        art.wood(c, left, y0, middle, y1)
        val x0 = left + 9
        val x1 = middle - 9
        var under = y1 - 9
        if (plate != null) {
            val lines = art.lines(credit, x1 - x0)
            under -= 22 + 16 * lines.size
            val half = (x0 + x1) / 2
            for ((picture, from, to, name) in listOf(Seen(plate, x0, half - 4, if (p.plate in LEGENDS) Say.IN_LEGEND else Say.IN_LIFE), Seen(scene, half + 4, x1, Say.IN_GAME))) {
                art.frame(c, from, y0 + 9, to, under)
                picture?.let { if (it === plate) drifting(c, it, from, y0 + 9, to, under) else filling(c, it, from, y0 + 9, to, under) }
                art.centred(c, Texts(name), (from + to) / 2, under + 4, Art.Ink.GOLD)
            }
            lines.forEachIndexed { i, line -> art.centred(c, line, half, under + 20 + 16 * i, Art.Ink.CREAM) }
        } else {
            if (movements.size > 1) under -= 24
            art.frame(c, x0, y0 + 9, x1, under)
            if (p.sets.isEmpty()) scene?.let { filling(c, it, x0, y0 + 9, x1, under) } else c.within(x0, y0 + 9, x1, under) { moving(c, x0, y0 + 9, x1, under) }
            if (movements.size > 1) {
                button(c, "less", x0 - 2, under + 6, x0 + 28, under + 25, LEFT_ICON)
                button(c, "more", x1 - 28, under + 6, x1 + 2, under + 25, RIGHT_ICON)
                art.centred(c, "${Texts(Say.MOVEMENT)} ${movement + 1} ${Texts(Say.OF)} ${movements.size}", (x0 + x1) / 2, under + 8, Art.Ink.CREAM)
            }
        }
        told(c, p, middle + 6, y0, right, y1)
    }

    private data class Seen(val picture: Bitmap?, val from: Float, val to: Float, val name: Say)

    private fun moving(c: Canvas, x0: Float, y0: Float, x1: Float, y1: Float) {
        behind?.let {
            filling(c, it, x0, y0, x1, y1)
            art.fill(c, 0x90000000.toInt(), x0, y0, x1, y1)
        }
        val now = framesOf?.takeIf { frames.size == it.times.size && movements.isNotEmpty() }
        val seen = drawn?.let { if (now == null) 1f else Drawn.seen(SystemClock.uptimeMillis() - drawnSince) } ?: 0f
        drawn?.takeIf { seen > 0 }?.let {
            val k = minOf((x1 - x0 - 12) / it.width, (y1 - y0 - 12) / it.height)
            val x = (x0 + x1 - it.width * k) / 2
            val y = (y0 + y1 - it.height * k) / 2
            paint.alpha = (seen * 255).toInt()
            c.drawBitmap(it, null, RectF(x, y, x + it.width * k, y + it.height * k), paint)
        }
        if (now == null || seen == 1f) return
        val veil = if (seen > 0) c.saveLayerAlpha(x0, y0, x1, y1, ((1 - seen) * 255).toInt()) else -1
        var t = ((SystemClock.uptimeMillis() - since) / 20 % maxOf(1, now.times.sum())).toInt()
        var n = 0
        while (n < frames.lastIndex && t >= now.times[n]) t -= now.times[n++]
        // As large as the first movement lets it be, for it not to jump from one to another.
        val w = now.width
        val h = now.height
        val k = listOf(movements[0], now).minOf { minOf((x1 - x0 - 12) / it.width, (y1 - y0 - 12) / it.height) }.coerceAtMost(4f).let { if (it >= 1) it.toInt().toFloat() else it }
        val x = Math.round((x0 + x1 - w * k) / 2).toFloat()
        val y = Math.round((y0 + y1 - h * k) / 2).toFloat()
        val picture = frames[n]
        art.picture(c, picture, null, x, y, x + w * k, y + h * k, soft = picture.width > w || k < 1)
        if (veil >= 0) c.restoreToCount(veil)
    }

    /** False when it does not fit. */
    internal var fits = true
        private set

    private fun told(c: Canvas, p: Piece, x0: Float, y0: Float, x1: Float, y1: Float) {
        art.parchment(c, x0, y0, x1, y1, clear = true)
        val from = x0 + 27
        val to = x1 - 27
        var y = y0 + 25
        for (line in art.lines(p.name, to - from)) {
            art.centred(c, line, (from + to) / 2, y, Art.Ink.BROWN)
            y += LINE
        }
        art.fill(c, Art.rgb(150, 112, 62), from, y + 2, to, y + 3)
        y += 8
        if (worth.size == 4) {
            val half = (from + to) / 2 + 4
            for ((i, name) in listOf(Say.FULL_LEVEL, Say.LIFE, Say.POINTS, Say.GEMS).withIndex()) {
                val start = if (i % 2 == 0) from else half
                val end = if (i % 2 == 0) half - 8 else to
                art.text(c, Texts(name), start, y, Art.Ink.BROWN)
                art.text(c, worth[i], end - art.width(worth[i]), y, Art.Ink.BROWN)
                if (i % 2 == 1) y += LINE
            }
            y += 4
        }
        // A paragraph for each sentence, with as much air as there is room for.
        val said = p.text.split(SENTENCE).map { art.lines(it, to - from) }
        val count = said.sumOf { it.size }
        val spare = y1 - 26 - y - LINE * count
        val gap = if (said.size > 1) (spare / (said.size - 1)).coerceIn(0f, 7f) else 0f
        val high = LINE + ((spare - gap * (said.size - 1)) / count).coerceIn(0f, 3f)
        for (lines in said) {
            for (line in lines) {
                art.text(c, line, from, Math.round(y).toFloat(), Art.Ink.BROWN)
                y += high
            }
            y += gap
        }
        fits = y - gap <= y1 - 20 + .01f
    }

    // ---- fingers ----

    private var held: String? = null
    private var downX = 0f
    private var downY = 0f
    private var from = 0f
    private var dragged = false
    private var speed: VelocityTracker? = null

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        val x = event.x / scale
        val y = event.y / scale
        val onWall = hall != null && piece == null && wall.contains(downX, downY)
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                held = spots.entries.firstOrNull { RectF(it.value).apply { inset(-3f, -4f) }.contains(x, y) }?.key
                downX = x
                downY = y
                dragged = false
                from = scroll
                roll.forceFinished(true)
                speed?.recycle()
                speed = VelocityTracker.obtain().apply { addMovement(event) }
            }
            MotionEvent.ACTION_MOVE -> {
                speed?.addMovement(event)
                if (maxOf(abs(y - downY), abs(x - downX)) > 6) dragged = true
                if (dragged && onWall && held == null) scroll = (from + downY - y).coerceIn(0f, most)
            }
            MotionEvent.ACTION_UP -> {
                val name = held
                held = null
                if (name != null) {
                    if (spots[name]?.let { RectF(it).apply { inset(-6f, -6f) }.contains(x, y) } == true) press(name)
                } else if (onWall && !dragged) {
                    val n = ((downY - wall.top + scroll) / CELL).toInt() * columns + ((downX - wall.left) / (wall.width() / columns)).toInt().coerceAtMost(columns - 1)
                    if (n in pieces.indices) open(n)
                } else if (onWall) speed?.let {
                    it.computeCurrentVelocity(1000)
                    roll.fling(0, (scroll * 10).toInt(), 0, (-it.yVelocity / scale * 10).toInt(), 0, 0, 0, (most * 10).toInt())
                } else if (piece != null && dragged && abs(x - downX) > 40) turn(if (x < downX) 1 else -1)
            }
            MotionEvent.ACTION_CANCEL -> held = null
        }
        invalidate()
        return true
    }

    private fun press(name: String) {
        when (name) {
            "back" -> if (!back()) onLeave()
            "before" -> turn(-1)
            "after" -> turn(1)
            "less" -> change(-1)
            "more" -> change(1)
            else -> door(name.removePrefix("hall ").toInt())
        }
    }

    private companion object {
        /** Points of all the pictures of a movement together. */
        const val MOST = 12_000_000
        /** Points a second that a plate goes by. */
        const val PACE = 9f
        /** Plates of what never was. */
        val LEGENDS = setOf("yeti", "mu")
        val DOORS = Hall.entries.size + 1
        const val LOW = 250f
        const val LEAST = 472f
        const val BAR = 24f
        const val CELL = 60f
        const val LINE = 15f
        val SENTENCE = Regex("(?<=[.!?])(?<!Mme\\.)(?<!Mr\\.) (?=[A-ZÁÉÍÓÚÑ¿¡])")
    }
}
