package com.lacajadeark

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Rect
import android.graphics.RectF
import android.os.Handler
import android.os.HandlerThread
import android.os.SystemClock
import android.view.MotionEvent
import android.view.View
import java.io.File

/**
 * The only menu of the game: the inside of Ark's Box, 310 by 270 points of the game, four pixels each on the Thor.
 * It is always on the lower screen, or it comes over the game where there is only one ([over]). It goes with a finger
 * and, when it is [open], with the pad. A thread of its own asks the game what there is ten times a second.
 */
@SuppressLint("ViewConstructor")
class PanelView(context: Context, private val game: Game, private val worldFile: (String) -> File, private val actions: Actions) : View(context) {
    /** What the "More" page asks of the game's screen. */
    interface Actions {
        fun quickSave()
        fun quickLoad()
        fun nextSpeed()
        fun rewind(on: Boolean)
        val speed: Int

        /** Tells the answer, in the main thread. */
        fun act(deed: Deed, thing: Int, then: (Answer) -> Unit)
        fun openSave()
        fun openLoad()
        fun openOptions()
        fun openOldBox()
        fun restart()
        fun exit(save: Boolean)
        fun closeMenu()
    }

    enum class Page(val title: Say) { MAP(Say.MAP), ITEMS(Say.ITEMS), GEAR(Say.GEAR), MAGIC(Say.MAGIC), MORE(Say.MORE) }

    /** Over the game, and not on a screen of its own. */
    var over = false

    /** The game waits and the pad moves this. */
    var open = false
        set(value) {
            field = value
            deedAt = -1
            sure = null
            dragged = null
            invalidate()
        }

    /** What is touched, and what it does; [hold] is told of both the touch and its end. */
    private class Spot(val where: RectF, val hold: ((Boolean) -> Unit)? = null, val act: () -> Unit = {})

    var art: Art? = null
        set(value) {
            field = value
            invalidate()
        }

    private var state = State()
    @Volatile private var page = Page.MAP
    private var chosen = HashMap<Page, Int>()

    fun show(what: Page) {
        page = what
        // What the last page had is not touched any more, nor waited for: the next drawing says what there is.
        doings = emptyList()
        stops.clear()
        deedAt = -1
        sure = null
        invalidate()
    }

    private val spots = ArrayList<Spot>()

    // ---- what the thread brings ----

    private class Pictures(val area: Bitmap?, val hero: Bitmap?, val world: Bitmap?)

    @Volatile private var pictures = Pictures(null, null, null)
    private var worldAt = 0 to 0
    private var thread: HandlerThread? = null
    private var asker: Handler? = null

    fun start() {
        if (thread != null) return
        val t = HandlerThread("panel").also { it.start() }
        thread = t
        asker = Handler(t.looper).also { it.post(Ask(it)) }
    }

    fun stop() {
        thread?.quitSafely()
        thread = null
        asker = null
    }

    override fun onDetachedFromWindow() {
        stop()
        super.onDetachedFromWindow()
    }

    private inner class Ask(private val on: Handler) : Runnable {
        private var last = ""
        private var print = -1L
        private var map = -1
        private var drawnAt = 0L
        private var area: Bitmap? = null
        private var world: Bitmap? = null
        private var worldAt = 0 to 0
        private var worldOf = ""

        override fun run() {
            on.postDelayed(this, if (over && !open) SELDOM_MS else EVERY_MS)
            val text = game.text()
            val s = State.of(text)
            var news = text != last
            last = text
            if (s.playing && worldOf != s.language) {
                worldOf = s.language
                world = null
                read(worldFile(s.language))
            }
            val a = s.area
            if (a != null && a.print != print && (s.map != map || SystemClock.uptimeMillis() - drawnAt > REDRAW_MS)) {
                val picture = game.picture(if (s.world) "world" else "area")
                // The game went on meanwhile: what came may be of the next place. It is asked again if so.
                print = a.print
                map = s.map
                drawnAt = SystemClock.uptimeMillis()
                area = picture
                if (s.world && picture != null) {
                    world = picture
                    worldAt = a.x to a.y
                    write(worldFile(s.language), picture)
                }
                news = true
            }
            if (a != null && s.world) worldAt = a.x to a.y
            val hero = if (a != null && page == Page.MAP) game.picture("hero") else null
            if (hero != null && !hero.sameAs(pictures.hero)) news = true
            if (!news) return
            val brought = Pictures(area, hero ?: pictures.hero, world)
            val at = worldAt
            post {
                if (s.map != state.map) dragged = null
                state = s
                pictures = brought
                this@PanelView.worldAt = at
                invalidate()
            }
        }

        /** The last world that was seen, for the next time that one is inside. */
        private fun read(file: File) {
            world = BitmapFactory.decodeFile(file.path) ?: return
            val at = File("${file.path}.at").takeIf { it.exists() }?.readText()?.split(' ')?.mapNotNull { it.toIntOrNull() } ?: return
            if (at.size == 2) worldAt = at[0] to at[1]
        }

        private fun write(file: File, picture: Bitmap) {
            file.outputStream().use { picture.compress(Bitmap.CompressFormat.PNG, 100, it) }
            File("${file.path}.at").writeText("${worldAt.first} ${worldAt.second}")
        }
    }

    // ---- drawing ----

    private var scale = 1f
    private var offsetX = 0f
    private var offsetY = 0f

    override fun onDraw(canvas: Canvas) {
        spots.clear()
        stops.clear()
        doings = emptyList()
        val art = art ?: return
        scale = minOf(width / W, height / H)
        if (scale >= 1) scale = (scale * 4).toInt() / 4f
        offsetX = Math.round((width - W * scale) / 2).toFloat()
        offsetY = Math.round((height - H * scale) / 2).toFloat()
        canvas.drawColor(if (over) 0xB0000000.toInt() else Art.rgb(16, 16, 22))
        canvas.save()
        canvas.translate(offsetX, offsetY)
        canvas.scale(scale, scale)
        canvas.clipRect(0f, 0f, W, H)
        val s = state
        if (!s.playing) {
            waiting(canvas, art)
        } else {
            when (page) {
                Page.MAP -> map(canvas, art, s)
                Page.ITEMS -> items(canvas, art, s)
                Page.GEAR -> gear(canvas, art, s)
                Page.MAGIC -> magic(canvas, art, s)
                Page.MORE -> more(canvas, art, s)
            }
            header(canvas, art, s)
            tabs(canvas, art)
        }
        if (word.isNotEmpty()) {
            val half = art.width(word) / 2 + 12
            art.wood(canvas, W / 2 - half, 122f, W / 2 + half, 146f, chosen = true)
            art.centred(canvas, word, W / 2, 126f)
        }
        canvas.restore()
    }

    private var word = ""
    private val forget = Runnable {
        word = ""
        invalidate()
    }

    /** A word that goes away by itself. */
    fun say(text: String) {
        word = text
        removeCallbacks(forget)
        postDelayed(forget, 1600)
        invalidate()
    }

    private fun spot(x0: Float, y0: Float, x1: Float, y1: Float, act: () -> Unit) {
        spots += Spot(RectF(x0, y0, x1, y1), act = act)
    }

    private fun waiting(c: Canvas, art: Art) {
        art.hall(c, W, 0f, true, H)
        art.fill(c, Art.rgb(16, 16, 22), 0f, 216f, W, H)
        art.parchment(c, 25f, 60f, 285f, 190f)
        art.centred(c, TITLE, W / 2, 88f, Art.Ink.BROWN)
        art.lines(Texts(Say.WAITING), 200f).forEachIndexed { i, line -> art.centred(c, line, W / 2, 112f + 18 * i, Art.Ink.BROWN) }
    }

    private fun header(c: Canvas, art: Art, s: State) {
        art.fill(c, Art.rgb(20, 14, 14), 0f, 0f, W, 21f)
        art.fill(c, Art.rgb(150, 96, 48), 0f, 21f, W, 22f)
        art.fill(c, Art.rgb(60, 32, 20), 0f, 22f, W, 23f)
        var x = art.text(c, Texts(Say.LEVEL), 6f, 3f)
        x = art.text(c, "${s.level}", x + 2, 3f, Art.Ink.GOLD)
        x = art.text(c, Texts(Say.LIFE), x + 10, 3f)
        x = art.text(c, "${s.life}/${s.maxLife}", x + 3, 3f, Art.Ink.GOLD)
        if (s.toNext > 0) {
            x = art.text(c, Texts(Say.NEXT), x + 10, 3f)
            art.text(c, "${s.toNext}", x + 3, 3f, Art.Ink.GOLD)
        }
        val gems = "${s.gems}"
        val at = W - 6 - art.width(gems)
        art.text(c, gems, at, 3f, Art.Ink.GOLD)
        art.gem(c, at - 12, 6f)
    }

    private fun tabs(c: Canvas, art: Art) {
        art.fill(c, Art.rgb(16, 16, 22), 0f, 217f, W, H)
        Page.entries.forEachIndexed { i, p ->
            val x = i * 62f + 1
            val on = p == page
            art.wood(c, x, 219f, x + 60, 268f, chosen = on, dark = !on)
            val middle = x + 30
            when (p) {
                Page.MAP -> art.thing(c, Art.EASEL, middle, 236f)
                Page.ITEMS -> art.thing(c, Art.CHEST, middle, 236f)
                Page.GEAR -> art.icon(c, WEAPON_SIGN, middle - 8, 228f, 16f)
                Page.MAGIC -> art.icon(c, SPELL_SIGN, middle - 8, 228f, 16f)
                Page.MORE -> art.thing(c, Art.BOOK, middle, 236f)
            }
            if (!on) art.fill(c, 0x60000000, middle - 9, 222f, middle + 9, 250f)
            art.centred(c, Texts(p.title), middle, 250f, if (on) Art.Ink.CREAM else Art.Ink.FAINT)
            spot(x, 217f, x + 60, H) { show(p) }
        }
    }

    private fun button(c: Canvas, art: Art, label: String, x0: Float, y0: Float, x1: Float, y1: Float, on: Boolean, act: () -> Unit) {
        art.wood(c, x0, y0, x1, y1, chosen = on)
        art.centred(c, label, (x0 + x1) / 2, (y0 + y1) / 2 - 8)
        spot(x0, y0 - 2, x1, y1 + 2, act)
    }

    // ---- map ----

    private var wholeWorld = false
    private var wide = false
    /** Where the finger has taken the map, in pixels of the game; null to go with Ark. */
    private var dragged: Pair<Float, Float>? = null
    private val mapSpot = RectF()
    private var mapScale = 1f
    private var mapCentre = 0f to 0f

    private fun map(c: Canvas, art: Art, s: State) {
        art.hall(c, W, 23f, false, 194f)
        art.parchment(c, 2f, 24f, 308f, 216f)
        val a = s.area
        val world = s.world || wholeWorld
        mapSpot.set(35f, 50f, if (wide) 275f else 175f, 190f)
        art.edge(c, Art.rgb(62, 38, 20), mapSpot.left - 2, mapSpot.top - 2, mapSpot.right + 2, mapSpot.bottom + 2)
        art.edge(c, Art.rgb(214, 168, 84), mapSpot.left - 1, mapSpot.top - 1, mapSpot.right + 1, mapSpot.bottom + 1)
        art.fill(c, Art.rgb(20, 14, 14), mapSpot.left, mapSpot.top, mapSpot.right, mapSpot.bottom)
        val picture = if (s.world) pictures.area else if (world) pictures.world else pictures.area
        if (picture != null && (a != null || !s.world && world)) {
            if (world) {
                val points = 4f  // of the game for each one of the picture
                drawMap(c, art, picture, points, RectF(0f, 0f, picture.width * points, picture.height * points), if (s.world && a != null) a.x to a.y else worldAt, if (wide) .03f else .05f)
            } else if (a != null) {
                val points = a.width * 16f / picture.width
                val all = RectF(0f, 0f, a.width * 16f, a.height * 16f)
                val room = RectF(a.left.toFloat(), a.top.toFloat(), a.right.toFloat(), a.bottom.toFloat())
                val inside = room.width() >= 64 && room.height() >= 64 && all.contains(room) && room.contains(a.x.toFloat(), a.y - 8f)
                drawMap(c, art, picture, points, if (inside) room else all, a.x to a.y, .13f)
            }
        }
        spot(mapSpot.left, mapSpot.top, mapSpot.right, mapSpot.bottom) {
            if (dragged != null) dragged = null else wide = !wide
            invalidate()
        }
        if (wide) return
        val x = 184f
        val name = if (s.world || wholeWorld) Texts(Say.WORLD) else s.place
        var y = 50f
        if (name.isNotEmpty()) {
            for (line in art.lines(name, 92f).take(2)) {
                art.text(c, line, x, y, Art.Ink.BROWN)
                y += 16
            }
            art.fill(c, Art.rgb(104, 72, 36), x, y + 1, 278f, y + 2)
            y += 5
        }
        if (s.box) for ((title, id) in listOf(Say.WEAPON to s.weapon, Say.ARMOUR to s.armour)) {
            if (y > 128) break
            art.slot(c, x, y + 2, 18f)
            if (id != 0) art.icon(c, id, x + 1, y + 3, 16f)
            val of = if (id == 0) Texts(Say.NOTHING) else s.name(id).orEmpty()
            val lines = art.lines(of, 74f).take(2)
            if (lines.size == 1 && y < 90) {
                art.text(c, Texts(title), x + 22, y - 2, Art.Ink.PALE)
                art.text(c, lines[0], x + 22, y + 12, Art.Ink.BROWN)
            } else {
                lines.forEachIndexed { i, line -> art.text(c, line, x + 22, y - 2 + 14 * i, Art.Ink.BROWN) }
            }
            y += 32
        }
        if (s.world) return
        button(c, art, Texts(Say.HERE), x, 170f, x + 45, 190f, !wholeWorld) { setWorld(false) }
        button(c, art, Texts(Say.WORLD), x + 48, 170f, x + 95, 190f, wholeWorld) { setWorld(true) }
        if (wholeWorld && pictures.world == null) {
            art.lines(Texts(Say.NO_WORLD), 120f).forEachIndexed { i, line -> art.centred(c, line, 105f, 100f + 16 * i, Art.Ink.FAINT) }
        }
    }

    private fun setWorld(on: Boolean) {
        wholeWorld = on
        dragged = null
        invalidate()
    }

    /** [points]: pixels of the game in each one of the picture. [room]: what is shown of it. [least]: points of the panel for each pixel of the game. */
    private fun drawMap(c: Canvas, art: Art, picture: Bitmap, points: Float, room: RectF, ark: Pair<Int, Int>, least: Float) {
        val fit = minOf(mapSpot.width() / room.width(), mapSpot.height() / room.height())
        val k = fit.coerceIn(least, 1f)
        fun centre(want: Float, from: Float, to: Float, seen: Float) =
            if (to - from <= seen) (from + to) / 2 else want.coerceIn(from + seen / 2, to - seen / 2)
        val want = dragged ?: (ark.first.toFloat() to ark.second - 12f)
        val cx = centre(want.first, room.left, room.right, mapSpot.width() / k)
        val cy = centre(want.second, room.top, room.bottom, mapSpot.height() / k)
        mapScale = k
        mapCentre = cx to cy
        c.save()
        c.clipRect(mapSpot)
        val x = mapSpot.centerX() - cx * k
        val y = mapSpot.centerY() - cy * k
        val part = Rect((room.left / points).toInt(), (room.top / points).toInt(), Math.ceil(room.right / points.toDouble()).toInt(), Math.ceil(room.bottom / points.toDouble()).toInt())
        art.picture(c, picture, part, x + part.left * points * k, y + part.top * points * k, x + part.right * points * k, y + part.bottom * points * k, soft = k * points * scale < 1.5f)
        pictures.hero?.let {
            val size = maxOf(k, .75f)
            val hx = x + ark.first * k
            val hy = y + ark.second * k
            art.picture(c, it, null, hx - 16 * size, hy - 36 * size, hx + 16 * size, hy + 4 * size, soft = false)
        }
        c.restore()
    }

    // ---- things ----

    private fun nothing(c: Canvas, art: Art, what: Say) {
        art.parchment(c, 25f, 70f, 285f, 170f)
        art.lines(Texts(what), 200f).let { lines ->
            lines.forEachIndexed { i, line -> art.centred(c, line, W / 2, 112f - 8 * (lines.size - 1) + 16 * i, Art.Ink.BROWN) }
        }
    }

    /** Squares of [size] points, [columns] in a row. */
    private fun grid(c: Canvas, art: Art, things: List<State.Thing>, columns: Int, rows: Int, y0: Float, size: Float, sel: Int?, inUse: Int) {
        for (i in 0 until rows * columns) {
            val x = 5 + i % columns * size
            val y = y0 + i / columns * size
            art.slot(c, x, y, size)
            val thing = things.getOrNull(i) ?: continue
            art.icon(c, thing.id, x + 1, y + 1, size - 2)
            if (thing.id == inUse) art.edge(c, Art.GOLDS[2], x + 1, y + 1, x + size - 1, y + size - 1)
            if (thing.count > 1) art.text(c, "${thing.count}", x + size - 2 - art.width("${thing.count}"), y + size - 16, Art.Ink.GOLD)
            stop(thing.id, x + size / 2, y + size / 2)
            spot(x, y, x + size, y + size) { choose(page, thing.id) }
        }
        things.indexOfFirst { it.id == sel }.takeIf { it in 0 until rows * columns }?.let {
            art.chosen(c, 5 + it % columns * size, y0 + it / columns * size, size)
        }
    }

    private val tales = HashMap<String, Tale>()
    private fun tale(id: Int) = tales.getOrPut("${Texts.language}$id") { Tale.of(game.describe(id)) }

    // ---- what can be done with the thing chosen ----

    private class Doing(val label: String, val act: () -> Unit)

    private var doings = emptyList<Doing>()
    /** Which of [doings] the pad is on; -1 while it is still choosing the thing. */
    private var deedAt = -1
    /** The thing that has been asked once to be thrown away. */
    private var sure: Int? = null

    private fun doing(label: Say, deed: Deed, id: Int) = Doing(Texts(label)) {
        if (deed == Deed.THROW && sure != id) {
            sure = id
            return@Doing invalidate()
        }
        sure = null
        actions.act(deed, id) { answer ->
            answer.words?.let { say(Texts(it)) }
            if (answer == Answer.DONE && deed == Deed.THROW) deedAt = -1
            invalidate()
        }
    }

    private fun throwing(id: Int) = if (tale(id).important) null else doing(if (sure == id) Say.SURE else Say.THROW, Deed.THROW, id)

    /** The picture of the thing, its name, what it is worth and what can be done with it; below, what the game says of it. */
    private fun describe(c: Canvas, art: Art, thing: State.Thing, note: String?, can: List<Doing>) {
        art.wood(c, 190f, 24f, 308f, 180f)
        art.icon(c, thing.id, 233f, 28f, 32f)
        var y = 61f
        for (line in art.lines(thing.name, 108f).take(2)) {
            art.centred(c, line, 249f, y)
            y += 15
        }
        note?.let { art.centred(c, it, 249f, y, Art.Ink.GOLD) }
        doings = can
        deedAt = deedAt.coerceAtMost(can.size - 1)
        can.forEachIndexed { i, d ->
            val top = 178f - 24 * (can.size - i)
            button(c, art, d.label, 196f, top, 302f, top + 21, open && deedAt == i) { d.act() }
        }
        art.wood(c, 2f, 182f, 308f, 216f)
        art.lines(tale(thing.id).text, 292f).take(2).let { lines ->
            lines.forEachIndexed { i, line -> art.text(c, line, 9f, (if (lines.size == 1) 191f else 183f) + 15 * i) }
        }
    }

    private fun items(c: Canvas, art: Art, s: State) {
        art.hall(c, W, 23f, false, 194f)
        val things = s.page(0)
        if (!s.box) return nothing(c, art, Say.NO_BOX)
        if (things.isEmpty()) return nothing(c, art, Say.NO_THINGS)
        val at = things.indexOfFirst { it.id == chosen[Page.ITEMS] }.coerceAtLeast(0)
        val sel = things[at]
        chosen[Page.ITEMS] = sel.id
        art.wood(c, 2f, 24f, 188f, 180f)
        // Five rows at a time, with the chosen one among them.
        val from = maxOf(0, at / 6 - 4) * 6
        grid(c, art, things.drop(from), 6, 5, 27f, 30f, sel.id, s.item)
        val passive = sel.id >= 0x7C
        describe(c, art, sel, if (sel.id == s.item) Texts(Say.WORN) else null, listOfNotNull(
            doing(Say.USE, Deed.USE, sel.id).takeIf { !passive },
            doing(if (sel.id == s.item) Say.TAKE_OFF else Say.TO_BUTTON, Deed.WEAR, sel.id).takeIf { !passive },
            throwing(sel.id),
        ))
    }

    private fun gear(c: Canvas, art: Art, s: State) {
        art.hall(c, W, 23f, false, 194f)
        if (!s.box) return nothing(c, art, Say.NO_BOX)
        val weapons = s.page(1)
        val armour = s.page(2)
        val all = weapons + armour
        val sel = all.firstOrNull { it.id == chosen[Page.GEAR] } ?: all.firstOrNull { it.id == s.weapon } ?: all.firstOrNull()
            ?: return nothing(c, art, Say.NO_THINGS)
        chosen[Page.GEAR] = sel.id
        art.wood(c, 2f, 24f, 188f, 180f)
        art.text(c, Texts(Say.WEAPONS), 8f, 25f)
        grid(c, art, weapons, 8, 2, 41f, 22f, sel.id, s.weapon)
        art.text(c, Texts(Say.ARMOURS), 8f, 86f)
        grid(c, art, armour, 8, 2, 102f, 22f, sel.id, s.armour)
        listOf(Say.ATTACK to 0, Say.STRENGTH to 2, Say.DEFENCE to 3, Say.LUCK to 4).forEachIndexed { i, (name, n) ->
            val x = 8f + i % 2 * 92
            val y = 148f + i / 2 * 15
            art.text(c, Texts(name), x, y)
            val value = "${if (n == 3) s.values[3] + s.values[1] else s.values[n]}"
            art.text(c, value, x + 82 - art.width(value), y, Art.Ink.GOLD)
        }
        val weapon = sel.page == 1
        val worn = sel.id == if (weapon) s.weapon else s.armour
        val now = s.values[if (weapon) 0 else 1]
        val value = tale(sel.id).value
        val name = Texts(if (weapon) Say.ATTACK else Say.DEFENCE)
        describe(c, art, sel, if (worn || value == now) "$name $value" else "$name $value (${if (value > now) "+" else ""}${value - now})", listOfNotNull(
            doing(if (worn) Say.TAKE_OFF else Say.WEAR, Deed.WEAR, sel.id), throwing(sel.id),
        ))
    }

    private fun magic(c: Canvas, art: Art, s: State) {
        art.velvet(c, W, 23f)
        val things = s.page(3)
        val sel = things.firstOrNull { it.id == chosen[Page.MAGIC] } ?: things.firstOrNull()
        for (thing in things) {
            val (x, y) = SPELLS.getOrNull(thing.id - 1) ?: continue
            art.icon(c, thing.id, x + 27f - 8, y + 23f - 8, 16f)
            if (thing.id == sel?.id) art.chosen(c, x + 27f - 9, y + 23f - 9, 18f)
            stop(thing.id, x + 27f, y + 23f)
            spot(x + 27f - 15, y + 23f - 15, x + 27f + 15, y + 23f + 15) { choose(Page.MAGIC, thing.id) }
        }
        art.wood(c, 2f, 176f, 308f, 216f)
        if (sel == null) {
            art.centred(c, Texts(if (s.box) Say.NO_MAGIC else Say.NO_BOX), W / 2, 188f)
            return
        }
        chosen[Page.MAGIC] = sel.id
        val x = art.text(c, sel.name, 9f, 179f)
        art.text(c, "${sel.count}", x + 8, 179f, Art.Ink.GOLD)
        art.text(c, art.lines(tale(sel.id).text, 292f).firstOrNull().orEmpty(), 9f, 197f)
        doings = listOf(doing(Say.CAST, Deed.CAST, sel.id))
        button(c, art, doings[0].label, 226f, 179f, 303f, 197f, open && deedAt == 0) { doings[0].act() }
    }

    private fun choose(on: Page, id: Int) {
        if (chosen[on] != id) sure = null
        chosen[on] = id
        deedAt = -1
        invalidate()
    }

    // ---- more ----

    private fun more(c: Canvas, art: Art, s: State) {
        art.hall(c, W, 23f, true, 194f)
        art.parchment(c, 2f, 24f, 308f, 216f)
        val all = listOf(
            Doing(Texts(Say.SAVE), actions::openSave),
            Doing(Texts(Say.LOAD_NOW), actions::openLoad),
            Doing(Texts(Say.QUICK_SAVE), actions::quickSave),
            Doing(Texts(Say.QUICK_LOAD), actions::quickLoad),
            Doing("${Texts(Say.SPEED)} x${actions.speed}") {
                actions.nextSpeed()
                invalidate()
            },
            Doing(Texts(Say.OPTIONS), actions::openOptions),
            Doing(Texts(Say.RESTART), actions::restart),
            Doing(Texts(Say.OLD_BOX)) { if (s.box) actions.openOldBox() else say(Texts(Say.NO_BOX)) },
            Doing(Texts(Say.SAVE_EXIT)) { actions.exit(save = true) },
            Doing(Texts(Say.EXIT_ONLY)) { actions.exit(save = false) },
        )
        doings = all
        val sel = chosen[Page.MORE] ?: 0
        val tall = if (over) 28f else 23f
        all.forEachIndexed { i, d ->
            val x = 32f + i % 2 * 124
            val y = 49f + i / 2 * tall
            stop(i, x + 61, y + 10)
            button(c, art, d.label, x, y, x + 122, y + tall - 3, open && i == sel) {
                chosen[Page.MORE] = i
                d.act()
            }
        }
        if (over) return
        art.wood(c, 32f, 166f, 278f, 191f, chosen = holding)
        art.centred(c, Texts(Say.HOLD_REWIND), W / 2, 170f)
        spots += Spot(RectF(32f, 166f, 278f, 191f), hold = {
            holding = it
            actions.rewind(it)
            invalidate()
        })
    }

    // ---- the pad ----

    /** Where the pad can go: each thing or button of the page, by its middle. */
    private class Stop(val id: Int, val x: Float, val y: Float)

    private val stops = ArrayList<Stop>()
    private fun stop(id: Int, x: Float, y: Float) {
        stops += Stop(id, x, y)
    }

    /** The next page, or the one before. */
    fun turn(by: Int) = show(Page.entries[(page.ordinal + by + Page.entries.size) % Page.entries.size])

    fun move(dx: Int, dy: Int) {
        if (!state.playing) return
        if (page == Page.MAP) {
            val from = dragged ?: mapCentre
            dragged = from.first + dx * 24 / mapScale to from.second + dy * 24 / mapScale
            // It stops where the map does: what is drawn says how far.
            return invalidate()
        }
        if (deedAt >= 0) {
            sure = null
            if (page == Page.MAGIC || dx < 0) deedAt = -1 else deedAt = (deedAt + dy + doings.size) % doings.size
            return invalidate()
        }
        if (page == Page.ITEMS) {
            val things = state.page(0)
            val to = things.indexOfFirst { it.id == chosen[page] } + dx + 6 * dy
            things.getOrNull(if (dy > 0) minOf(to, things.size - 1) else to)?.let { choose(page, it.id) }
            return
        }
        val now = stops.firstOrNull { it.id == (chosen[page] ?: stops.firstOrNull()?.id) } ?: return
        // The nearest that way, and rather straight ahead than aside.
        stops.filter { it !== now && (it.x - now.x) * dx + (it.y - now.y) * dy > 2 }
            .minByOrNull { (it.x - now.x) * dx + (it.y - now.y) * dy + 2.5f * Math.abs((it.x - now.x) * dy + (it.y - now.y) * dx) }
            ?.let { choose(page, it.id) }
    }

    fun activate() {
        when {
            !state.playing -> Unit
            page == Page.MAP -> if (!state.world) setWorld(!wholeWorld)
            page == Page.MORE -> doings.getOrNull(chosen[page] ?: 0)?.act?.invoke()
            deedAt >= 0 -> doings.getOrNull(deedAt)?.act?.invoke()
            doings.isNotEmpty() -> {
                deedAt = 0
                invalidate()
            }
        }
    }

    /** False when there is nothing left to go back from. */
    fun back(): Boolean {
        if (deedAt < 0) return false
        deedAt = -1
        sure = null
        invalidate()
        return true
    }

    private var holding = false

    // ---- the finger ----

    private var pressed: Spot? = null
    private var onMap = false
    private var moved = false
    private var downX = 0f
    private var downY = 0f
    private var from = 0f to 0f

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        val x = (event.x - offsetX) / scale
        val y = (event.y - offsetY) / scale
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                pressed = spots.lastOrNull { it.where.contains(x, y) }
                if (over && (x < 0 || x > W)) actions.closeMenu()
                pressed?.hold?.invoke(true)
                onMap = state.playing && page == Page.MAP && mapSpot.contains(x, y)
                moved = false
                downX = x
                downY = y
                from = mapCentre
            }
            MotionEvent.ACTION_MOVE -> {
                if (!moved && Math.hypot((x - downX).toDouble(), (y - downY).toDouble()) > SLOP) moved = true
                if (moved && onMap) {
                    dragged = from.first - (x - downX) / mapScale to from.second - (y - downY) / mapScale
                    invalidate()
                }
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                val spot = pressed ?: return true
                pressed = null
                val hold = spot.hold
                if (hold != null) {
                    hold(false)
                } else if (event.actionMasked == MotionEvent.ACTION_UP && spot.where.contains(x, y) && !(onMap && moved)) {
                    spot.act()
                }
            }
        }
        return true
    }

    companion object {
        const val W = 310f
        const val H = 270f
        const val TITLE = "La Caja de Ark"
        private const val EVERY_MS = 100L
        private const val SELDOM_MS = 500L
        private const val REDRAW_MS = 700L
        private const val SLOP = 6
        private const val WEAPON_SIGN = 0x80
        private const val SPELL_SIGN = 2

        /** Where the Box keeps each spell, in points of its velvet: ten rings and five pins. */
        private val SPELLS = listOf(
            68 to 38, 36 to 71, 100 to 71, 36 to 38, 100 to 38, 68 to 138, 36 to 105, 100 to 105, 36 to 138, 100 to 138,
            180 to 69, 164 to 36, 196 to 36, 148 to 69, 212 to 69,
        )
    }
}
