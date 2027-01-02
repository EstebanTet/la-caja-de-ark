package com.lacajadeark

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Shader
import android.os.SystemClock
import android.view.MotionEvent
import android.view.View

/**
 * The menus, over the game or before it: a parchment with a list, moved with the pad or with a finger. Lists open
 * over other lists and go back to them. Drawn in points of the game, 270 from top to bottom.
 */
class MenuView(context: Context) : View(context) {
    /** [value]: what is chosen now, which [change] moves to the next (1) or the one before (-1). [picture]: beside the list. */
    /** [foot]: on the cover it goes below, small, by the number of the version. [button]: in the middle, as what closes the list. */
    class Row(val label: String, val value: String? = null, val picture: (() -> Bitmap?)? = null, val change: ((Int) -> Unit)? = null, val foot: Boolean = false, val done: Boolean = false, val slide: Slide? = null, val button: Boolean = false, val act: () -> Unit = {})

    /** One of [all], from the least at the left to the most at the right: with the finger on the bar, or one by one with the pad. */
    class Slide(val all: List<Int>, val now: Int, val set: (Int) -> Unit) {
        val at get() = all.indices.minBy { Math.abs(all[it] - now) }
        fun put(i: Int) = i.coerceIn(0, all.size - 1).let { if (all[it] != now) set(all[it]) }
    }

    /** [leave]: instead of going back. [clear]: what is behind is seen as it is. [onRow]: gets the row that is on now. [tell]: what is said of it, instead of [note], in four lines at most. [pad]: the buttons of the screen are seen at its sides. */
    class Page(val title: String, val note: String = "", val leave: (() -> Unit)? = null, val clear: Boolean = false, val tell: ((Int) -> String)? = null, val onRow: ((Int) -> Unit)? = null, val pad: Boolean = false, val rows: () -> List<Row>) {
        var index = 0
        /** How far down its note is, when it is longer than the parchment. */
        var down = 0f
    }

    var art: Art? = null
        set(value) {
            field = value
            invalidate()
        }

    /** The cover behind, instead of the game. */
    var start = false
    /** Of the app, for the cover. */
    var version = ""

    /** The game waits, with the menu on the other screen. */
    var waits = false
        set(value) {
            field = value
            invalidate()
        }

    /** Pixels that something else takes at each side. */
    var aside: () -> Float = { 0f }

    private val pages = ArrayList<Page>()
    private var rows = emptyList<Row>()
    val isOpen get() = pages.isNotEmpty()
    internal val chosen get() = pages.lastOrNull()?.let { rows.getOrNull(it.index) }?.label
    val onPad get() = pages.lastOrNull()?.pad == true

    /** Where the list is, in pixels, when there are buttons around it. */
    var onPlace: (RectF) -> Unit = {}

    /** There is another list, or it says something else. */
    var onUpdate: () -> Unit = {}

    /** B on the first page, when it does not say itself what to do. */
    var onClose: () -> Unit = {}

    fun open(page: Page) {
        pages += page
        update()
    }

    /** Closes all there is and opens [page] alone. */
    fun only(page: Page) {
        pages.clear()
        open(page)
    }

    fun closeAll() {
        pages.clear()
        update()
    }

    fun back() {
        val page = pages.lastOrNull() ?: return
        page.leave?.let { return it() }
        if (pages.size == 1) onClose() else drop()
    }

    /** Only the last list goes. */
    fun drop() {
        pages.removeLastOrNull()
        update()
    }

    /** What the rows say has changed. */
    fun update() {
        val page = pages.lastOrNull()
        rows = page?.rows?.invoke().orEmpty()
        deepest = 0f  // until it is drawn
        if (page != null) page.index = page.index.coerceIn(0, maxOf(0, rows.size - 1))
        onUpdate()
        invalidate()
    }

    fun move(by: Int) {
        val page = pages.lastOrNull() ?: return
        // A long note is read first, and then come the rows.
        if (if (by > 0) page.down < deepest else page.index == 0 && page.down > 0) return read(page, page.down + by * 3 * LINE)
        if (rows.isEmpty()) return
        page.index = (page.index + by + rows.size) % rows.size
        page.onRow?.invoke(page.index)
        invalidate()
    }

    /** How far down the note of the page goes. */
    private var deepest = 0f
    private var noted = RectF()

    private fun read(page: Page, at: Float) {
        page.down = at.coerceIn(0f, deepest)
        invalidate()
    }

    fun change(by: Int) {
        val row = rows.getOrNull(pages.lastOrNull()?.index ?: return) ?: return
        row.slide?.let { it.put(it.at + by) } ?: row.change?.invoke(by) ?: return
        update()
    }

    fun activate() {
        val row = rows.getOrNull(pages.lastOrNull()?.index ?: return) ?: return
        if (row.change != null || row.slide != null) change(1) else row.act()
    }

    // ---- a word that goes away by itself ----

    private var word = ""
    private val forget = Runnable {
        word = ""
        invalidate()
    }

    fun say(text: String) {
        word = text
        removeCallbacks(forget)
        postDelayed(forget, 2200)
        invalidate()
    }

    // ---- drawing ----

    private var scale = 1f
    private var zoom = 1f
    private var most = 1
    private var step = ROW
    private val places = ArrayList<Pair<RectF, Int>>()
    /** The bars of the rows that have one, from end to end. */
    private val bars = HashMap<Int, RectF>()
    /** Where a finger goes back. */
    private val leaves = RectF()

    override fun onDraw(canvas: Canvas) {
        places.clear()
        bars.clear()
        leaves.setEmpty()
        noted.setEmpty()
        deepest = 0f
        val art = art ?: return
        scale = height / H
        val w = width / scale
        canvas.save()
        canvas.scale(scale, scale)
        if (pages.lastOrNull()?.clear == true) {
            // Nothing over what is being chosen.
        } else if (start) {
            val ms = SystemClock.uptimeMillis()
            Cover.sky(canvas, w, H, ms)
            art.cover?.draw(canvas, w, ms)
            if (pages.size > 1) art.fill(canvas, 0x90000000.toInt(), 0f, 0f, w, H)
            postInvalidateOnAnimation()
        } else if (isOpen || waits) {
            art.fill(canvas, if (isOpen) 0xA0000000.toInt() else 0x70000000, 0f, 0f, w, H)
            if (!isOpen && word.isEmpty()) art.sign(canvas, Texts(Say.PAUSE), w)
        }
        pages.lastOrNull()?.let {
            val wide = if (rows.any { r -> r.picture != null }) 430f else 300f
            zoom = if (it.pad) .75f else ((w - 2 * aside() / scale) / wide).coerceIn(.5f, 1f)
            if (start && pages.size == 1 && it.note.isEmpty()) {
                zoom = 1f
                titles(canvas, art, it, w)
            } else {
                canvas.save()
                canvas.scale(zoom, zoom, w / 2, H / 2)
                list(canvas, art, it, w)
                canvas.restore()
            }
        }
        if (word.isNotEmpty()) art.sign(canvas, word, w)
        canvas.restore()
    }

    private val shade = Paint()

    /** The name and the first list, straight on the cover. */
    private fun titles(c: Canvas, art: Art, page: Page, w: Float) {
        val left = Math.round(maxOf(aside() / scale + 14, w * .07f)).toFloat()
        val listed = rows.filter { !it.foot }  // the one below is the last
        val wide = listed.maxOf { art.width(it.label) } + 60
        shade.shader = LinearGradient(left + wide * .7f, 0f, left + wide * 1.35f, 0f, 0xB0090610.toInt(), 0x00090610, Shader.TileMode.CLAMP)
        c.drawRect(0f, 0f, left + wide * 1.35f, H, shade)
        if (art.title(c, left - 6, 6f, minOf(216f, w * .6f)) == 0f && !art.logo(c, left, 10f, 1.4f)) {
            c.save()
            c.translate(left, 14f)
            c.scale(2f, 2f)
            art.text(c, PanelView.TITLE, 0f, 0f, Art.Ink.GOLD)
            c.restore()
        }
        most = 8
        val first = (page.index - most / 2).coerceIn(0, maxOf(0, listed.size - most))
        val y0 = Math.round(80 + (164 - minOf(listed.size, most) * ROW) / 2)
        for (n in 0 until minOf(listed.size, most)) {
            val i = first + n
            val y = y0 + n * ROW
            val on = i == page.index
            if (on) art.gem(c, left, y + 4)
            art.text(c, rows[i].label, left + 18, y + 1, if (on) Art.Ink.GOLD else Art.Ink.CREAM)
            places += RectF(left - 6, y, left + wide, y + ROW) to i
        }
        val y = H - 20
        var x = left
        fun small(text: String, ink: Art.Ink) {
            c.save()
            c.translate(x, y)
            c.scale(SMALL, SMALL)
            art.text(c, text, 0f, 0f, ink)
            c.restore()
            x += art.width(text) * SMALL
        }
        if (version.isNotEmpty()) small(version, Art.Ink.FAINT)
        rows.forEachIndexed { i, row ->
            if (!row.foot) return@forEachIndexed
            x += 16
            val from = x
            if (i == page.index) art.gem(c, x - 12, y + 1)
            small(row.label, if (i == page.index) Art.Ink.GOLD else Art.Ink.CREAM)
            places += RectF(from - 14, y - 6, x + 8, H) to i
        }
        val end = x
        // At the other side, who made the game; over that row, where there is no room for both.
        val mark = art.studio
        val said = Texts(if (mark == null) Say.MADE_BY else Say.GAME_BY)
        val right = w - maxOf(aside() / scale + 14, w * .04f)
        x = right - maxOf(art.width(said) * SMALL, if (mark == null) 0f else MARK)
        var line = if (end + 12 > x) y - 18 else y
        if (mark != null) {
            val tall = MARK * mark.height / mark.width
            art.whole(c, mark, x, line + 14 - tall, x + MARK, line + 14)
            line -= tall + 2
        }
        c.save()
        c.translate(x, line)
        c.scale(SMALL, SMALL)
        art.text(c, said, 0f, 0f, Art.Ink.CREAM)
        c.restore()
    }

    private fun list(c: Canvas, art: Art, page: Page, w: Float) {
        step = if (page.pad) TALL else ROW  // a finger has to find them
        val pictured = rows.any { it.picture != null }
        val title = start && pages.size == 1
        val wide = if (pictured) 430f else 300f
        val told = page.tell?.let { say -> art.lines(say(page.index), wide - 60).take(5).let { it + List(5 - it.size) { "" } } }
        val note = told ?: if (page.note.isEmpty()) emptyList() else art.lines(page.note, wide - 72)
        val named = if (page.title.isEmpty()) 0f else 18f
        val room = if (title) 188f else if (page.pad) 290f else 232f  // the one of the buttons is drawn smaller
        // The rows have their place always; a note that is too long for the rest is moved with the finger.
        val lines = minOf(note.size, ((room - 26 - named - 4 - 28 - minOf(rows.size, 3) * step) / LINE).toInt())
        val head = 26f + named + lines * LINE + if (note.isEmpty()) 0 else 4
        most = ((room - head - 26) / step).toInt()
        val shown = minOf(rows.size, most)
        val tall = maxOf(head + shown * step + 28, if (pictured) maxOf(160f, head + 84 + 30) else 0f)
        val x0 = Math.round((w - wide) / 2).toFloat()
        val y0 = Math.round(if (title) 66 + (188 - tall) / 2 else (H - tall) / 2).toFloat()
        if (title && art.title(c, Math.round(w / 2 - 84).toFloat(), 5f, 168f) == 0f) {
            c.save()
            c.translate(Math.round(w / 2 - art.width(PanelView.TITLE)).toFloat(), 16f)
            c.scale(2f, 2f)
            art.text(c, PanelView.TITLE, 0f, 0f, Art.Ink.GOLD)
            c.restore()
        }
        art.parchment(c, x0, y0, x0 + wide, y0 + tall)
        if (page.pad) onPlace(RectF(x0, y0, x0 + wide, y0 + tall).apply {
            offset(-w / 2, -H / 2)
            val k = zoom * scale
            set((left * k + width / 2f), top * k + height / 2f, right * k + width / 2f, bottom * k + height / 2f)
        })
        val listed = if (pictured) wide - 128 else wide
        // In the middle, or beside the arrow when it is long.
        val from = x0 + if (title) 24 else 60
        val long = art.width(page.title)
        val fit = minOf(1f, (x0 + wide - 24 - from) / maxOf(1f, long))
        c.save()
        c.translate(Math.round(maxOf(from, x0 + wide / 2 - long * fit / 2)).toFloat(), 0f)
        c.scale(fit, 1f)
        art.text(c, page.title, 0f, y0 + 25, Art.Ink.RED)
        c.restore()
        // Whoever has only the finger also has to see how to leave.
        if (!title) {
            val x = x0 + 30
            art.wood(c, x, y0 + 24, x + 24, y0 + 41)
            for (i in 0 until 5) art.fill(c, Art.Ink.GOLD.light, x + 6 + i, y0 + 32 - i, x + 7 + i, y0 + 33 + i)
            art.fill(c, Art.Ink.GOLD.light, x + 11, y0 + 31, x + 18, y0 + 34)
            leaves.set(x0 + 8, y0 + 8, x + 40, y0 + 26 + maxOf(named, 18f))
        }
        val y1 = y0 + 26 + named
        if (lines == note.size) {
            note.forEachIndexed { i, line -> art.centred(c, line, x0 + wide / 2, y1 + LINE * i, Art.Ink.BROWN) }
        } else {
            deepest = (note.size - lines) * LINE
            page.down = page.down.coerceIn(0f, deepest)
            noted.set(x0, y1, x0 + wide, y1 + lines * LINE)
            c.save()
            c.clipRect(noted)
            note.forEachIndexed { i, line ->
                val y = y1 + LINE * i - page.down
                if (y > noted.top - LINE && y < noted.bottom) art.centred(c, line, x0 + wide / 2, y, Art.Ink.BROWN)
            }
            c.restore()
            if (page.down > 0) arrow(c, art, x0 + wide - 24, noted.top + 2, up = true)
            if (page.down < deepest) arrow(c, art, x0 + wide - 24, noted.bottom - 8, up = false)
        }
        val first = (page.index - most / 2).coerceIn(0, maxOf(0, rows.size - most))
        for (n in 0 until shown) {
            val i = first + n
            val row = rows[i]
            val y = y0 + head + n * step
            val left = x0 + 30
            val right = x0 + listed - 30
            val on = i == page.index
            val down = Math.round((step - ROW) / 2).toFloat()
            if (row.button) {
                val half = art.width(row.label) / 2 + 22
                art.wood(c, x0 + wide / 2 - half, y + 1, x0 + wide / 2 + half, y + step - 1, chosen = on)
                art.centred(c, row.label, x0 + wide / 2, y + 1 + down, if (on) Art.Ink.GOLD else Art.Ink.CREAM)
                places += RectF(left, y, right, y + step) to i
                continue
            }
            if (on) art.wood(c, left, y, right, y + step - 1, chosen = true)
            val ink = if (on) Art.Ink.CREAM else Art.Ink.BROWN
            art.text(c, row.label, left + 8, y + 1 + down, ink)
            row.slide?.let { slide ->
                val bar = RectF(right - 54 - BAR, y + 1, right - 54, y + step - 2)
                bars[i] = bar
                val at = bar.left + bar.width() * slide.at / maxOf(1, slide.all.size - 1)
                val middle = Math.round(bar.centerY()).toFloat()
                art.fill(c, Art.rgb(40, 20, 16), bar.left - 2, middle - 4, bar.right + 2, middle + 4)
                art.fill(c, Art.rgb(104, 70, 40), bar.left - 1, middle - 3, bar.right + 1, middle + 3)
                art.fill(c, Art.rgb(224, 168, 72), bar.left - 1, middle - 3, at, middle + 3)
                c.save()
                c.translate(at, middle)
                c.scale(1.6f, 1.6f)
                art.gem(c, -4.5f, -5.5f)
                c.restore()
            }
            if (row.value != null) {
                val end = right - 8
                val long = art.width(row.value)
                // Never over the label.
                val fit = minOf(1f, (end - left - 16 - art.width(row.label)) / long).coerceAtLeast(.5f)
                c.save()
                c.translate(end - long * fit, 0f)
                c.scale(fit, 1f)
                art.text(c, row.value, 0f, y + 1 + down, if (on) Art.Ink.GOLD else Art.Ink.PALE)
                c.restore()
            }
            if (row.done) tick(c, art, right - 20, y + 4 + down, if (on) Art.Ink.GOLD else Art.Ink.RED)
            places += RectF(left, y, right, y + step) to i
        }
        // There are more, above or below.
        if (first > 0) arrow(c, art, x0 + listed - 22, y0 + head + 2, up = true)
        if (first + shown < rows.size) arrow(c, art, x0 + listed - 22, y0 + head + shown * step - 9, up = false)
        if (!pictured) return
        val x = x0 + wide - 30 - 112
        val y = y0 + head
        art.edge(c, Art.rgb(62, 38, 20), x - 2, y - 2, x + 114, y + 86)
        art.edge(c, Art.rgb(214, 168, 84), x - 1, y - 1, x + 113, y + 85)
        art.fill(c, Art.rgb(20, 14, 14), x, y, x + 112, y + 84)
        val row = rows.getOrNull(page.index) ?: return
        row.picture?.invoke()?.let {
            val tall = if (it.width > 256) 63f else 84f  // 16:9 or 4:3
            art.picture(c, it, null, x, y + (84 - tall) / 2, x + 112, y + (84 + tall) / 2, soft = true)
        }
    }

    /** Done, in any language: 11 dots wide and 8 high. */
    private fun tick(c: Canvas, art: Art, x: Float, y: Float, ink: Art.Ink) {
        for (i in 0 until 11) {
            val down = if (i < 4) 3 + i else 10 - i
            art.fill(c, ink.light, x + i, y + down, x + i + 1, y + down + 2)
        }
    }

    private fun arrow(c: Canvas, art: Art, x: Float, y: Float, up: Boolean) {
        for (i in 0 until 4) {
            val row = if (up) i else 3 - i
            art.fill(c, Art.rgb(62, 38, 20), x - row, y + i, x + 1 + row, y + i + 1)
        }
    }

    private var touched = -1
    private var touchedAt = 0f
    private var from = 0
    private var dragged = false
    private var reading = false
    private var leaving = false
    private var sliding = false
    private var readFrom = 0f

    // In pixels, for the tests.
    private fun seen(r: RectF) = RectF(r).apply {
        offset(-width / scale / 2, -H / 2)
        set((left * zoom + width / scale / 2) * scale, (top * zoom + H / 2) * scale, (right * zoom + width / scale / 2) * scale, (bottom * zoom + H / 2) * scale)
    }
    internal fun barOf(label: String) = bars[rows.indexOfFirst { it.label == label }]?.let(::seen)
    internal fun rowOf(label: String) = places.firstOrNull { rows[it.second].label == label }?.first?.let(::seen)
    internal fun leavesAt() = seen(leaves)

    private fun put(page: Page, i: Int) {
        if (i == page.index) return
        page.index = i
        page.onRow?.invoke(i)
        invalidate()
    }

    /** A finger that moves goes along the list and chooses nothing. One that only touches chooses; where each row shows something, the first time it is just shown. */
    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        val page = pages.lastOrNull() ?: return false
        val x = (event.x / scale - width / scale / 2) / zoom + width / scale / 2
        val y = (event.y / scale - H / 2) / zoom + H / 2
        val i = places.firstOrNull { it.first.contains(x, y) }?.second ?: -1
        fun slide() {
            val bar = bars[page.index] ?: return
            val slide = rows.getOrNull(page.index)?.slide ?: return
            val to = Math.round((x - bar.left) / bar.width() * (slide.all.size - 1)).coerceIn(0, slide.all.size - 1)
            if (slide.all[to] == slide.now) return
            slide.put(to)
            update()
        }
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                leaving = leaves.contains(x, y)
                sliding = bars[i]?.let { x > it.left - 10 && x < it.right + 10 } == true
                if (sliding) {
                    put(page, i)
                    slide()
                }
                touched = i
                touchedAt = y
                from = page.index
                dragged = false
                reading = deepest > 0 && noted.contains(x, y)
                readFrom = page.down
            }
            MotionEvent.ACTION_MOVE -> if (sliding) slide() else if (reading) {
                read(page, readFrom + touchedAt - y)
            } else {
                if (Math.abs(y - touchedAt) > step * .6f) dragged = true
                if (dragged && rows.isNotEmpty()) {
                    if (rows.size > most) put(page, (from + Math.round((touchedAt - y) / step)).coerceIn(0, rows.size - 1)) else if (i >= 0) put(page, i)
                }
            }
            MotionEvent.ACTION_UP -> if (leaving) {
                if (leaves.contains(x, y)) back()
            } else if (!sliding && !reading && !dragged && touched in rows.indices && touched == i) {
                val shown = page.onRow == null || page.index == i
                put(page, i)
                if (shown && rows.getOrNull(i)?.slide == null) activate()  // a bar is moved on the bar
            }
        }
        return true
    }

    companion object {
        const val H = 270f
        private const val ROW = 19f
        private const val LINE = 16f
        private const val SMALL = .75f
        private const val TALL = 24f
        private const val BAR = 88f
        /** How wide the mark of the studio is. */
        private const val MARK = 92f
    }
}

