package com.lacajadeark

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.RectF
import android.view.MotionEvent
import android.view.VelocityTracker
import android.view.View
import android.widget.OverScroller
import kotlin.math.abs

/**
 * The music player: a cabinet made of the furniture of the Box, with a place of the game for the cover and a pipe for each of
 * the eight voices of the console, and the songs on a parchment. In points of the game, 270 from top to bottom.
 */
@SuppressLint("ViewConstructor")
class PlayerView(context: Context, val box: Jukebox, private val art: Art, private val cover: (Track, (Bitmap?) -> Unit) -> Unit, private val onLeave: () -> Unit) : View(context) {
    internal enum class Part { BACK, MIX, PREVIOUS, PLAY, NEXT, REPEAT }

    /** Pixels that something else takes at each side. */
    var aside: () -> Float = { 0f }

    // ---- what is seen ----

    private var picture: Bitmap? = null
    private var pictured: Track? = null
    private val peaks = FloatArray(8)
    private var on = box.track.ordinal
    private var scroll = 0f
    private val roll = OverScroller(context)

    private val ticker = object : Runnable {
        override fun run() {
            if (!isAttachedToWindow) return
            tick()
            postDelayed(this, 16)
        }
    }

    override fun onAttachedToWindow() {
        super.onAttachedToWindow()
        postDelayed(ticker, 16)
    }

    /** Once for each picture of the screen. */
    fun tick() {
        val before = box.track
        box.tick()
        if (keepScreenOn != box.playing) keepScreenOn = box.playing
        if (box.track != before) follow()
        for (i in 0 until 8) peaks[i] = maxOf(box.levels[i], peaks[i] - .012f)
        if (roll.computeScrollOffset()) scroll = roll.currY / 10f
        invalidate()
    }

    /** The list goes along with what sounds. */
    private fun follow() {
        on = box.track.ordinal
        show()
    }

    private fun show() {
        roll.forceFinished(true)
        scroll = scroll.coerceIn(on * ROW - listTall + ROW * 2, on * ROW - ROW).coerceIn(0f, most)
    }

    // ---- pad ----

    fun move(by: Int) {
        on = (on + by + Track.entries.size) % Track.entries.size
        show()
    }

    fun activate() = box.choose(Track.entries[on])
    fun skip(by: Int) = box.seek(box.shown + by * 10_000)

    fun next() {
        box.next()
        follow()
    }

    fun previous() {
        box.previous()
        follow()
    }

    // ---- places ----

    internal var scale = 1f
        private set
    /** Where there is height to spare the cover is large, and the pipes go under it. */
    private var high = false
    private val tall get() = if (high) TALL + MORE else TALL
    private val listTall get() = tall - 50
    private var left = 0f
    private var top = 0f
    private var right = 0f
    internal val parts = HashMap<Part, RectF>()
    internal val bar = RectF()
    private val list = RectF()
    private val most get() = maxOf(0f, Track.entries.size * ROW - listTall)

    override fun onDraw(canvas: Canvas) {
        // The hall of the Box, as in the menu it comes from.
        val whole = height / 270f
        canvas.save()
        canvas.scale(whole, whole)
        val w = width / whole
        canvas.save()
        canvas.scale(1.5f, 1.5f)
        art.hall(canvas, 0f, w / 1.5f, 0f, true, 216f)
        canvas.restore()
        art.fill(canvas, 0x90000000.toInt(), 0f, 0f, w, 270f)
        canvas.restore()

        val room = width - 2 * aside()
        high = height / (room / LEAST) >= TALL + MORE - 30
        scale = minOf(height / (tall + 20), room / LEAST)
        val across = minOf(room / scale - 8, 500f)
        left = Math.round((width / scale - across) / 2).toFloat()
        right = left + across
        top = Math.round((height / scale - tall) / 2).toFloat()
        canvas.save()
        canvas.scale(scale, scale)
        cabinet(canvas, left, top)
        songs(canvas, left + CABINET + 6, top, right)
        canvas.restore()
    }

    private fun cabinet(c: Canvas, x: Float, above: Float) {
        var y = above
        art.wood(c, x, y, x + CABINET, y + tall)
        art.edge(c, DARK, x + 5, y + 5, x + CABINET - 5, y + tall - 5)
        art.edge(c, Art.GOLDS[3], x + 6, y + 6, x + CABINET - 6, y + tall - 6)
        for (dx in listOf(9f, CABINET - 13)) for (dy in listOf(9f, tall - 13)) {  // nails
            art.fill(c, DARK, x + dx, y + dy, x + dx + 4, y + dy + 4)
            art.fill(c, Art.GOLDS[1], x + dx, y + dy, x + dx + 3, y + dy + 3)
        }
        art.centred(c, Texts(Say.MUSIC_BOX), x + CABINET / 2, y + 11, Art.Ink.CREAM)
        button(c, Part.BACK, x + 18, y + 9, x + 38, y + 27, BACK, 1f, false)

        val x0 = x + 14
        val y0 = y + 32
        val x1 = x + CABINET - 14
        val right = if (high) x1 else x0 + 128
        val under = y0 + (right - x0) * 7 / 8
        frame(c, x0, y0, right, under)
        val t = box.track
        if (pictured != t) {
            pictured = t
            picture = null
            cover(t) { if (pictured == t) picture = it }
        }
        picture?.let { art.picture(c, it, null, x0, y0, right, under, soft = true) }
        if (high) pipes(c, x0, under + 8, x1, y0 + 112 + MORE) else pipes(c, right + 8, y0, x1, under)
        y += tall - TALL

        frame(c, x0, y + 152, x1, y + 170)
        clip(c, x0 + 2, y + 152, x1 - 2, y + 170) { art.centred(c, t.title, (x0 + x1) / 2, y + 153, Art.Ink.GOLD) }

        bar.set(x0, y + 178, x1, y + 184)
        frame(c, bar.left, bar.top, bar.right, bar.bottom)
        val at = bar.left + (if (pulled >= 0) pulled else box.shown.toFloat() / maxOf(1, box.end)).coerceIn(0f, 1f) * bar.width()
        art.fill(c, Art.GOLDS[2], bar.left, bar.top, at, bar.bottom)
        art.fill(c, Art.GOLDS[1], bar.left, bar.top, at, bar.top + 2)
        c.save()
        c.translate(at, bar.centerY())
        for (i in 0..6) {  // a crystal
            val half = if (i <= 3) i + 1f else 7f - i
            art.fill(c, DARK, -half - 1, i * 2f - 8, half + 1, i * 2f - 4)
        }
        for (i in 0..5) {
            val half = if (i <= 2) i + 1f else 6f - i
            art.fill(c, Art.GOLDS[if (i < 2) 0 else if (i < 4) 1 else 2], -half, i * 2f - 6, half, i * 2f - 4)
        }
        c.restore()
        val now = if (pulled >= 0) (pulled * box.end).toInt() else box.shown
        art.text(c, clock(now), x0, y + 190, Art.Ink.CREAM)
        if (box.seeking) art.centred(c, Texts(Say.SEEKING), (x0 + x1) / 2, y + 190, Art.Ink.GOLD)
        clock(box.end).let { art.text(c, it, x1 - art.width(it), y + 190, Art.Ink.CREAM) }

        val b = y + 210
        button(c, Part.MIX, x0, b, x0 + 34, b + 28, MIX, 2f, box.shuffle)
        button(c, Part.PREVIOUS, x0 + 38, b, x0 + 76, b + 28, PREVIOUS, 2f, false)
        button(c, Part.PLAY, x0 + 80, b, x0 + 128, b + 28, if (box.playing) PAUSE else PLAY, 2f, false)
        button(c, Part.NEXT, x0 + 132, b, x0 + 170, b + 28, NEXT, 2f, false)
        button(c, Part.REPEAT, x0 + 174, b, x1, b + 28, if (box.repeat == Repeat.ONE) ONCE else REPEAT, 2f, box.repeat != Repeat.NO)
    }

    private fun clock(ms: Int) = "%d:%02d".format(ms / 60_000, ms / 1000 % 60)

    private fun frame(c: Canvas, x0: Float, y0: Float, x1: Float, y1: Float) {
        art.edge(c, DARK, x0 - 2, y0 - 2, x1 + 2, y1 + 2)
        art.edge(c, Art.rgb(214, 168, 84), x0 - 1, y0 - 1, x1 + 1, y1 + 1)
        art.fill(c, Art.rgb(24, 16, 14), x0, y0, x1, y1)
    }

    private inline fun clip(c: Canvas, x0: Float, y0: Float, x1: Float, y1: Float, draw: () -> Unit) {
        c.save()
        c.clipRect(x0, y0, x1, y1)
        draw()
        c.restore()
    }

    private fun pipes(c: Canvas, x0: Float, y0: Float, x1: Float, y1: Float) {
        frame(c, x0, y0, x1, y1)
        val step = (x1 - x0 - 2) / 8
        val rows = ((y1 - y0 - 4) / 4).toInt()
        for (i in 0 until 8) {
            val x = x0 + 2 + i * step
            val lit = Math.round(box.levels[i] * rows)
            val peak = Math.round(peaks[i] * rows)
            for (r in 0 until rows) {
                val y = y1 - 3 - (r + 1) * 4
                val color = when {
                    r < lit -> Art.GOLDS[3 - (r * 4 / rows).coerceAtMost(3)]
                    r == peak && peak > 0 -> Art.rgb(250, 240, 206)
                    else -> Art.rgb(52, 32, 22)
                }
                art.fill(c, color, x, y + 1, x + step - 2, y + 4)
            }
        }
    }

    private fun button(c: Canvas, part: Part, x0: Float, y0: Float, x1: Float, y1: Float, icon: List<String>, dot: Float, lit: Boolean) {
        val down = held == part
        art.wood(c, x0, y0, x1, y1, chosen = lit || down)
        val x = Math.round((x0 + x1 - icon[0].length * dot) / 2).toFloat()
        val y = Math.round((y0 + y1 - icon.size * dot) / 2).toFloat() + if (down) 1 else 0
        for (shadow in listOf(true, false)) icon.forEachIndexed { j, row ->
            row.forEachIndexed { i, on ->
                val by = if (shadow) dot / 2 else 0f
                if (on == '#') art.fill(c, if (shadow) DARK else if (lit) Art.GOLDS[0] else Art.Ink.CREAM.light, x + i * dot + by, y + j * dot + by, x + (i + 1) * dot + by, y + (j + 1) * dot + by)
            }
        }
        parts.getOrPut(part) { RectF() }.set(x0, y0, x1, y1)
    }

    private fun songs(c: Canvas, x0: Float, y0: Float, x1: Float) {
        art.parchment(c, x0, y0, x1, y0 + tall)
        list.set(x0 + 24, y0 + 25, x1 - 24, y0 + 25 + listTall)
        scroll = scroll.coerceIn(0f, most)
        clip(c, list.left, list.top, list.right, list.bottom) {
            for (t in Track.entries) {
                val y = list.top + t.ordinal * ROW - scroll
                if (y > list.bottom || y + ROW < list.top) continue
                val chosen = t.ordinal == on
                if (chosen) art.wood(c, list.left, y, list.right, y + ROW - 1, chosen = true)
                val sounds = t == box.track && (box.playing || box.ms > 0)
                val ink = if (sounds) (if (chosen) Art.Ink.GOLD else Art.Ink.CREAM) else if (chosen) Art.Ink.CREAM else Art.Ink.BROWN
                if (sounds) for (k in 0 until 3) {  // it beats with the first voices
                    val tall = 2 + box.levels[k * 2] * 9
                    art.fill(c, ink.light, list.left + 5 + k * 4, y + 14 - tall, list.left + 8 + k * 4, y + 14)
                } else {
                    val number = "${t.ordinal + 1}"
                    art.text(c, number, list.left + 18 - art.width(number), y, if (chosen) Art.Ink.GOLD else Art.Ink.PALE)
                }
                art.text(c, t.title, list.left + 23, y, ink)
                if (list.width() < TIMES) continue
                val time = clock(box.total(t))
                art.text(c, time, list.right - 5 - art.width(time), y, if (chosen) Art.Ink.GOLD else Art.Ink.PALE)
            }
        }
        // Where in the list one is.
        val part = listTall * listTall / (Track.entries.size * ROW)
        val y = list.top + scroll / maxOf(1f, most) * (listTall - part)
        art.fill(c, Art.rgb(150, 116, 62), list.right + 3, list.top, list.right + 5, list.bottom)
        art.fill(c, Art.rgb(62, 38, 20), list.right + 2, y, list.right + 6, y + part)
    }

    // ---- fingers ----

    private var held: Part? = null
    /** Along the bar while a finger drags it, 0 to 1. */
    private var pulled = -1f
    private var row = -1
    private var downY = 0f
    private var from = 0f
    private var dragged = false
    private var speed: VelocityTracker? = null

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        val x = event.x / scale
        val y = event.y / scale
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                held = parts.entries.firstOrNull { RectF(it.value).apply { inset(-2f, -3f) }.contains(x, y) }?.key
                dragged = false
                row = -1
                if (held == null && x in bar.left - 6..bar.right + 6 && y in bar.top - 7..bar.bottom + 7) pulled = ((x - bar.left) / bar.width()).coerceIn(0f, 1f)
                if (list.contains(x, y)) {
                    roll.forceFinished(true)
                    row = ((y - list.top + scroll) / ROW).toInt()
                    downY = y
                    from = scroll
                    speed = VelocityTracker.obtain().apply { addMovement(event) }
                }
            }
            MotionEvent.ACTION_MOVE -> {
                if (pulled >= 0) pulled = ((x - bar.left) / bar.width()).coerceIn(0f, 1f)
                if (row >= 0) {
                    speed?.addMovement(event)
                    if (abs(y - downY) > 5) dragged = true
                    if (dragged) scroll = (from + downY - y).coerceIn(0f, most)
                }
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                val done = event.actionMasked == MotionEvent.ACTION_UP
                val part = held
                held = null
                if (pulled >= 0) {
                    if (done) box.seek((pulled * box.end).toInt())
                    pulled = -1f
                } else if (row >= 0) {
                    if (done && !dragged && row < Track.entries.size) {
                        on = row
                        activate()
                    } else if (done) speed?.let {
                        it.computeCurrentVelocity(1000)
                        roll.fling(0, (scroll * 10).toInt(), 0, (-it.yVelocity / scale * 10).toInt(), 0, 0, 0, (most * 10).toInt())
                    }
                    speed?.recycle()
                    speed = null
                    row = -1
                } else if (done && part != null && parts[part]?.let { RectF(it).apply { inset(-6f, -6f) }.contains(x, y) } == true) when (part) {
                    Part.BACK -> onLeave()
                    Part.MIX -> box.mix()
                    Part.PREVIOUS -> previous()
                    Part.PLAY -> box.toggle()
                    Part.NEXT -> next()
                    Part.REPEAT -> box.nextRepeat()
                }
            }
        }
        invalidate()
        return true
    }

    private companion object {
        const val CABINET = 236f
        const val TALL = 250f
        const val LEAST = 472f
        const val ROW = 18f
        const val MORE = 116f
        const val TIMES = 196f
        val DARK = Art.rgb(40, 20, 16)
        val BACK = listOf("...#....", "..##....", ".#######", "########", ".#######", "..##....", "...#....")
        val PLAY = listOf("##......", "####....", "######..", "########", "######..", "####....", "##......")
        val PAUSE = listOf("###..###", "###..###", "###..###", "###..###", "###..###", "###..###", "###..###")
        val NEXT = listOf("#...#..#", "##..##.#", "###.####", "########", "###.####", "##..##.#", "#...#..#")
        val PREVIOUS = NEXT.map { it.reversed() }
        val MIX = listOf(".......#..", "###...####", "...#.#.#..", "....#.....", "...#.#.#..", "###...####", ".......#..")
        val REPEAT = listOf("......#...", ".########.", "#.....#..#", "#........#", "#..#.....#", ".########.", "...#......")
        val ONCE = listOf("......#...", ".########.", "#...#.#..#", "#..##....#", "#...#....#", "#..###...#", ".########.")
    }
}
