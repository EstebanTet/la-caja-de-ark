package com.lacajadeark

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Rect
import android.graphics.Paint
import android.graphics.RectF
import android.os.Build
import android.os.Handler
import android.os.HandlerThread
import android.os.SystemClock
import android.view.MotionEvent
import android.view.RoundedCorner
import android.view.View
import java.io.File

/**
 * The only menu of the game: the inside of Ark's Box. It is at least [LEAST_W] by [LEAST_H] points of the game, what the
 * Thor has with four pixels each; a screen of any other shape has more of them ([w], [h]), and it is all filled.
 * It is always on the lower screen, or it comes over the game where there is only one ([over]). It goes with a finger
 * and, when it is [open], with the pad. A thread of its own asks the game what there is ten times a second.
 */
@SuppressLint("ViewConstructor")
class PanelView(context: Context, private val game: Game, private val worldFile: (String) -> File, private val actions: Actions) : View(context) {
    /** What the "More" page asks of the game's screen. */
    interface Actions {
        fun quickSave()
        fun quickLoad()
        /** Everything is as the console showed it; [swapVersion] goes from one to the other. */
        val asMade: Boolean get() = false
        fun swapVersion() = Unit
        fun nextSpeed()
        fun rewind(on: Boolean)
        val speed: Int

        /** The one that has a button of its own. */
        var spell: Int
        /** The first steps have not been told yet. */
        var newcomer: Boolean
            get() = false
            set(_) = Unit
        /** Ark runs on his own. */
        val runs: Boolean get() = false
        /** The name of the key that does what [button] does. */
        fun keyOf(button: Button): String = button.title

        /** The place of a [Look]. */
        var look: Int

        /** Tells the answer, in the main thread. */
        fun act(deed: Deed, thing: Int, then: (Answer) -> Unit)

        /** The thing in each of the two slots at the sides of the button X; 0 for none. */
        fun kept(slot: Int): Int
        fun keep(slot: Int, thing: Int)

        /** That one goes to the button X. */
        fun take(slot: Int)
        fun openSave()
        fun openLoad()
        fun openOptions()
        fun openOldBox()
        fun restart()
        fun exit(save: Boolean)
        fun closeMenu()
    }

    enum class Page(val title: Say) { MAP(Say.MAP), ITEMS(Say.ITEMS), GEAR(Say.GEAR), MAGIC(Say.MAGIC), GUIDE(Say.GUIDE), MORE(Say.MORE) }

    /** Over the game, and not on a screen of its own. */
    var over = false

    /** The game waits and the pad moves this. */
    var open = false
        set(value) {
            field = value
            picking = null
            deedAt = -1
            sure = null
            dragged = null
            invalidate()
        }

    /** What is touched, and what it does; [hold] is told of both the touch and its end, [long] of one that stays. */
    private class Spot(val where: RectF, val hold: ((Boolean) -> Unit)? = null, val long: (() -> Unit)? = null, val act: () -> Unit = {})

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
        picking = null
        wardrobe = false
        if (what == Page.GEAR) chosen[what] = WEAPON
        // What the last page had is not touched any more, nor waited for: the next drawing says what there is.
        doings = emptyList()
        stops.clear()
        deedAt = -1
        sure = null
        invalidate()
    }

    private val spots = ArrayList<Spot>()

    // ---- what the thread brings ----

    /** [chart]: the place where one is. [names]: those of the last world that was seen. */
    private class Pictures(val hero: Bitmap?, val world: Bitmap?, val worldTimes: Int, val worldUnder: Boolean, val chart: Chart?, val names: Chart?, val foe: Bitmap? = null)

    /** Somebody has been somewhere. Not on the main thread. */
    @Volatile var onTravel: (State) -> Unit = {}
    /** Where what is said in a language is kept. Not only on the main thread. */
    @Volatile var sayings: (String) -> Sayings? = { null }

    @Volatile private var pictures = Pictures(null, null, 1, false, null, null)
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
        private var world: Bitmap? = null
        private var worldAsIs: Bitmap? = null
        private var worldTimes = 1
        private var worldUnder = false
        private var hero: Bitmap? = null
        private var heroAsIs: Bitmap? = null
        private var worldAt = 0 to 0
        private var worldOf = ""
        private var chart: Chart? = null
        private var names: Chart? = null
        private var said = ""
        private var saidAt = 0L
        private var saidOf = -1
        private var foe: Bitmap? = null
        private var foeOf: Pair<Int, Int>? = null
        private var foeDrawn = false

        override fun run() {
            on.postDelayed(this, if (over && !open) SELDOM_MS else EVERY_MS)
            val text = game.text()
            val s = State.of(text)
            var news = text != last
            last = text
            if (news && s.playing && s.area != null) onTravel(s)
            if (s.playing && worldOf != s.language) {
                worldOf = s.language
                world = null
                names = null
                chart = null
                said = ""
                saidOf = -1
                read(worldFile(s.language))
            }
            val a = s.area
            if (a != null && s.world && a.print != print && (s.map != map || SystemClock.uptimeMillis() - drawnAt > REDRAW_MS)) {
                val picture = game.picture("world")
                // The game went on meanwhile: what came may be of the next place. It is asked again if so.
                print = a.print
                map = s.map
                drawnAt = SystemClock.uptimeMillis()
                if (picture != null && !picture.sameAs(worldAsIs)) {
                    worldAsIs = picture
                    val large = game.large("world", 2)
                    worldTimes = if (large != null) 2 else 1
                    world = large ?: picture
                    worldAt = a.x to a.y
                    worldUnder = s.under
                    write(worldFile(s.language), world ?: picture)
                }
                news = true
            }
            if (a != null && s.world) worldAt = a.x to a.y
            if (a != null && page == Page.MAP && (!over || open) && (s.map != saidOf || SystemClock.uptimeMillis() - saidAt > PLAN_MS) && plan(s)) news = true
            val now = if (a != null && page == Page.MAP) game.picture("hero") else null
            if (now != null && !now.sameAs(heroAsIs)) {
                heroAsIs = now
                hero = game.large("hero") ?: now
                news = true
            }
            if (s.playing) game.heard().takeIf { it.isNotEmpty() }?.let {
                sayings(s.language)?.add(it)
                if (page == Page.GUIDE) news = true
            }
            if (!over || open) {
                Foe.of(s.foes)?.look?.takeIf { page == Page.MAP && (it != foeOf || foeDrawn != Drawn.on) }?.let { look ->
                    foeOf = look
                    foeDrawn = Drawn.on
                    foe = Drawn.of(context.assets, intArrayOf(look.first), 2) ?: game.large("actor:${look.first}:${look.second}:0", 8)
                    news = true
                }
            }
            if (!news) return
            val brought = Pictures(hero, world, worldTimes, worldUnder, chart, names, foe.takeIf { Foe.of(s.foes)?.look == foeOf })
            val at = worldAt
            post {
                if (s.map != state.map) dragged = null
                state = s
                pictures = brought
                this@PanelView.worldAt = at
                invalidate()
            }
        }

        /** True when there is another plan. */
        private fun plan(s: State): Boolean {
            val text = game.plan()
            val new = Plan.of(text) ?: return false
            if (new.world != s.world) return false  // on the way from one place to another
            saidOf = s.map
            saidAt = SystemClock.uptimeMillis()
            if (text == said) return false
            said = text
            if (new.world) {
                names = Chart(new, game, null)
                File("${worldFile(s.language).path}.names").writeText(text)
            } else {
                chart = Chart(new, game, chart)
            }
            return true
        }

        /** The last world that was seen, for the next time that one is inside. */
        private fun read(file: File) {
            world = BitmapFactory.decodeFile(file.path) ?: return
            File("${file.path}.names").takeIf { it.exists() }?.let { names = Plan.of(it.readText())?.let { plan -> Chart(plan, game, null) } }
            val at = File("${file.path}.at").takeIf { it.exists() }?.readText()?.split(' ')?.mapNotNull { it.toIntOrNull() } ?: return
            if (at.size >= 2) worldAt = at[0] to at[1]
            worldTimes = at.getOrNull(2) ?: 1
            worldUnder = at.getOrNull(3) == 1
        }

        private fun write(file: File, picture: Bitmap) {
            file.outputStream().use { picture.compress(Bitmap.CompressFormat.PNG, 100, it) }
            File("${file.path}.at").writeText("${worldAt.first} ${worldAt.second} $worldTimes ${if (worldUnder) 1 else 0}")
        }
    }

    // ---- drawing ----

    private var scale = 1f
    private var offsetX = 0f
    private var offsetY = 0f

    /** What there is to draw in, in points; [base]: where the pages end and the tabs begin; [side]: the walls beyond, at each side. */
    private var w = LEAST_W
    private var h = LEAST_H
    private var base = LEAST_H - 54
    private var side = 0f

    /** Pixels at each side that a camera or the round corners take. */
    private fun asideOf(): Int {
        val all = rootWindowInsets ?: return 0
        val hole = all.displayCutout?.let { maxOf(it.safeInsetLeft, it.safeInsetRight) } ?: 0
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) return hole
        val round = listOf(RoundedCorner.POSITION_TOP_LEFT, RoundedCorner.POSITION_TOP_RIGHT, RoundedCorner.POSITION_BOTTOM_LEFT, RoundedCorner.POSITION_BOTTOM_RIGHT)
            .maxOf { all.getRoundedCorner(it)?.radius ?: 0 }
        return maxOf(hole, round / 2).coerceAtMost(width / 8)
    }

    private fun hall(c: Canvas, art: Art, main: Boolean) {
        if (!art.behind(c, -side, 23f, w + side, base + 1)) art.hall(c, -side, w + side, 23f, main, base - 22)
    }

    override fun onDraw(canvas: Canvas) {
        spots.clear()
        stops.clear()
        doings = emptyList()
        val art = art ?: return
        if (width == 0 || height == 0) return
        // Nothing to read nor to touch under a camera or a round corner, but the walls go on there.
        val aside = asideOf()
        scale = minOf((width - 2 * aside) / LEAST_W, height / LEAST_H)
        if (scale >= 1) scale = (scale * 4).toInt() / 4f
        w = (width - 2 * aside) / scale
        h = height / scale
        base = h - 54
        side = aside / scale
        offsetX = aside.toFloat()
        offsetY = 0f
        canvas.drawColor(Art.rgb(16, 16, 22))
        canvas.save()
        canvas.translate(offsetX, offsetY)
        canvas.scale(scale, scale)
        canvas.clipRect(-side, 0f, w + side, h)
        val s = state
        if (!s.playing) {
            waiting(canvas, art)
        } else {
            when (page) {
                Page.MAP -> map(canvas, art, s)
                Page.ITEMS -> items(canvas, art, s)
                Page.GEAR -> gear(canvas, art, s)
                Page.MAGIC -> magic(canvas, art, s)
                Page.GUIDE -> guide(canvas, art, s)
                Page.MORE -> more(canvas, art, s)
            }
            header(canvas, art, s)
            tabs(canvas, art)
            if (stepping) firstSteps(canvas, art)
        }
        if (word.isNotEmpty()) {
            val half = art.width(word) / 2 + 12
            art.wood(canvas, w / 2 - half, 122f, w / 2 + half, 146f, chosen = true)
            art.centred(canvas, word, w / 2, 126f)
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
        if (!art.behind(c, -side, 0f, w + side, h)) art.hall(c, -side, w + side, 0f, true, h)
        val top = Math.round(h / 2 - 65).toFloat()
        art.parchment(c, w / 2 - 130, top, w / 2 + 130, top + 130)
        art.centred(c, TITLE, w / 2, top + 28, Art.Ink.BROWN)
        art.lines(Texts(Say.WAITING), 200f).forEachIndexed { i, line -> art.centred(c, line, w / 2, top + 52 + 18 * i, Art.Ink.BROWN) }
    }

    private fun header(c: Canvas, art: Art, s: State) {
        art.fill(c, Art.rgb(20, 14, 14), -side, 0f, w + side, 21f)
        // The line below fills up as the level does.
        art.fill(c, Art.rgb(92, 52, 28), -side, 20f, w + side, 22f)
        if (s.toNext > 0) art.fill(c, Art.GOLDS[2], -side, 20f, -side + (w + 2 * side) * s.done / 100, 22f)
        art.fill(c, Art.rgb(60, 32, 20), -side, 22f, w + side, 23f)
        var x = art.text(c, Texts(Say.LEVEL), 6f, 3f)
        x = art.text(c, "${s.level}", x + 2, 3f, Art.Ink.GOLD)
        x = art.text(c, Texts(Say.LIFE), x + 10, 3f)
        x = art.text(c, "${s.life}/${s.maxLife}", x + 3, 3f, Art.Ink.GOLD)
        val gems = "${s.gems}"
        val at = w - 32 - art.width(gems)
        if (s.toNext > 0 && x + 13 + art.width(Texts(Say.NEXT)) + art.width("${s.toNext}") < at - 14) {
            x = art.text(c, Texts(Say.NEXT), x + 10, 3f)
            x = art.text(c, "${s.toNext}", x + 3, 3f, Art.Ink.GOLD)
        }
        swap(c, art, w - 14, 10f)
        art.text(c, gems, at, 3f, Art.Ink.GOLD)
        art.gem(c, at - 12, 6f)
        if (s.rocks == 0 && s.rocksFound == 0) return
        val rocks = "${s.rocks}"
        val left = at - 26 - art.width(rocks)
        if (left - 17 < x + 4 || !art.rock(c, left - 17, 3f, 16f)) return
        art.text(c, rocks, left, 3f, Art.Ink.GOLD)
        spot(left - 20, 0f, at - 14, 24f) {
            say("${Texts(Say.ROCKS)}: ${s.rocks}. ${Texts(Say.FOUND)}: ${s.rocksFound} ${Texts(Say.OF)} ${State.ROCKS}")
        }
    }

    /** From the game as it was to the one painted again: a ball, half of each. The half that is on shines. */
    private fun swap(c: Canvas, art: Art, x: Float, y: Float) {
        val old = actions.asMade
        art.fill(c, Art.GOLDS[2], x - 12, y - 9, x + 12, y + 9)
        art.fill(c, Art.rgb(44, 26, 18), x - 11, y - 8, x + 11, y + 8)
        fun colour(on: Boolean, light: Boolean) = if (on) (if (light) Art.rgb(255, 226, 140) else Art.rgb(232, 140, 40)) else if (light) Art.rgb(150, 122, 84) else Art.rgb(112, 76, 44)
        // The half of the console, with steps.
        listOf(2f, 4f, 6f, 6f, 4f, 2f).forEachIndexed { i, long -> art.fill(c, colour(old, i < 3), x - 1 - long, y - 6 + 2 * i, x - 1, y - 4 + 2 * i) }
        c.save()
        c.clipRect(x + 1, y - 8, x + 9, y + 8)
        ball.color = colour(!old, false)
        c.drawCircle(x + 1, y, 6.5f, ball)
        ball.color = colour(!old, true)
        c.drawCircle(x + 2.5f, y - 2.5f, 2.4f, ball)
        c.restore()
        spot(x - 16, 0f, w + side, 25f) {
            actions.swapVersion()
            say(Texts(if (actions.asMade) Say.VERSION_OLD else Say.VERSION_NEW))
        }
    }

    private val ball = Paint(Paint.ANTI_ALIAS_FLAG)

    private fun tabs(c: Canvas, art: Art) {
        art.fill(c, Art.rgb(16, 16, 22), -side, base + 1, w + side, h)
        // Over the game there is one more, to go back to it with a finger.
        val back = if (over) 60f else 0f
        // The longer its name, the wider each one.
        val names = Page.entries.map { art.width(Texts(it.title)) }
        val room = (w - back - names.sum()) / names.size
        var next = 1f
        Page.entries.forEachIndexed { i, p ->
            val x = next
            val each = names[i] + room
            next += each
            val on = p == page
            art.wood(c, x, base + 3, x + each - 2, base + 52, chosen = on, dark = !on)
            val middle = x + each / 2 - 1
            when (p) {
                Page.MAP -> art.thing(c, Art.EASEL, middle, base + 20)
                Page.ITEMS -> art.thing(c, Art.CHEST, middle, base + 20)
                Page.GEAR -> art.icon(c, WEAPON_SIGN, middle - 8, base + 12, 16f)
                Page.MAGIC -> art.icon(c, SPELL_SIGN, middle - 8, base + 12, 16f)
                Page.GUIDE -> star(c, art, middle, base + 20, 9f)
                Page.MORE -> art.thing(c, Art.BOOK, middle, base + 20)
            }
            if (!on) art.fill(c, 0x60000000, middle - 9, base + 6, middle + 9, base + 34)
            art.centred(c, Texts(p.title), middle, base + 34, if (on) Art.Ink.CREAM else Art.Ink.FAINT)
            spot(x, base + 1, x + each - 2, h) { show(p) }
        }
        if (over) {
            art.wood(c, w - back + 1, base + 3, w - 1, base + 52)
            art.centred(c, Texts(Say.CLOSE), w - back / 2, base + 20)
            spot(w - back, base + 1, w, h) { actions.closeMenu() }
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
        hall(c, art, false)
        art.parchment(c, 2f, 24f, w - 2, base)
        val a = s.area
        val world = s.world || wholeWorld
        // What is told of the place goes beside the map, or under it on a screen that is taller than wide.
        val tall = h > w * 1.2f
        mapSpot.set(35f, 50f, if (wide || tall) w - 35 else w - 135, if (tall && !wide) base - 130 else base - 26)
        art.edge(c, Art.rgb(62, 38, 20), mapSpot.left - 2, mapSpot.top - 2, mapSpot.right + 2, mapSpot.bottom + 2)
        art.edge(c, Art.rgb(214, 168, 84), mapSpot.left - 1, mapSpot.top - 1, mapSpot.right + 1, mapSpot.bottom + 1)
        art.fill(c, Art.rgb(196, 168, 118), mapSpot.left, mapSpot.top, mapSpot.right, mapSpot.bottom)
        if (world) art.fill(c, Art.rgb(98, 78, 54), mapSpot.left, mapSpot.top, mapSpot.right, mapSpot.bottom)
        val picture = pictures.world
        val chart = pictures.chart
        if (world) {
            if (picture != null && (a != null || !s.world)) {
                val points = 4f / pictures.worldTimes  // of the game for each one of the picture
                drawMap(c, art, picture, points, RectF(0f, 0f, picture.width * points, picture.height * points), if (s.world && a != null) a.x to a.y else worldAt, if (wide) .034f else .05f)
            }
        } else if (chart != null) {
            drawPlan(c, art, chart, s)
        }
        spot(mapSpot.left, mapSpot.top, mapSpot.right, mapSpot.bottom) {
            if (dragged != null) dragged = null else wide = !wide
            invalidate()
        }
        if (wide) return
        val x = if (tall) 35f else w - 126
        Foe.of(s.foes)?.takeIf { !s.world && !wholeWorld }?.let { foe ->
            if (s.box) shelf(c, art, s, w - 128, base - 80)
            whose(c, art, s)
            return foe(c, art, foe, x, if (tall) mapSpot.bottom + 4 else 48f, if (tall) base - 26 else base - 82)
        }
        val name = if (s.world || wholeWorld) Texts(Say.WORLD) else s.place.ifEmpty { chart?.plan?.name.orEmpty() }
        var y = if (tall) mapSpot.bottom + 6 else 50f
        if (name.isNotEmpty()) {
            for (line in art.lines(name, 92f).take(2)) {
                art.text(c, line, x, y, Art.Ink.BROWN)
                y += 16
            }
            art.fill(c, Art.rgb(104, 72, 36), x, y + 1, w - 32, y + 2)
            y += 5
        }
        val chests = chart?.plan?.chests.orEmpty()
        if (!s.world && !wholeWorld && chests.isNotEmpty()) {
            art.text(c, "${Texts(Say.CHESTS)} ${chests.count { it.open }}/${chests.size}", x, y, Art.Ink.BROWN)
            y += 17
        }
        // The things of the button X stand at the bottom; what is worn, over them: with its name if there is room.
        val shelf = base - if (s.world) 58 else 80
        val worn = listOf(Say.WEAPON to s.weapon, Say.ARMOUR to s.armour)
        if (s.box) shelf(c, art, s, w - 128, shelf)
        val room = if (tall) base - 26 else shelf - 2
        if (s.box && y + 62 > room) {
            if (y + 20 <= room) worn.forEachIndexed { i, (_, id) ->
                val at = x + 26 * i
                art.slot(c, at, y + 1, 18f)
                if (id != 0) art.icon(c, id, at + 1, y + 2, 16f)
                spot(at, y, at + 22, y + 20) { openWardrobe(id) }
            }
        } else if (s.box) for ((title, id) in worn) {
            art.slot(c, x, y + 2, 18f)
            if (id != 0) art.icon(c, id, x + 1, y + 3, 16f)
            spot(x, y, w - 32, y + 30) { openWardrobe(id) }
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
        whose(c, art, s)
        if (wholeWorld && pictures.world == null) {
            art.lines(Texts(Say.NO_WORLD), 120f).forEachIndexed { i, line -> art.centred(c, line, mapSpot.centerX(), mapSpot.centerY() - 20 + 16 * i, Art.Ink.FAINT) }
        }
    }

    /** The one being fought: how it is, its name, its level and the life it has left. */
    private fun foe(c: Canvas, art: Art, foe: Foe, x: Float, top: Float, bottom: Float) {
        val picture = pictures.foe
        val names = art.lines(foe.name, 92f).take(2)
        val text = 16f * names.size + 26
        val room = if (foe.look == null) 0f else minOf(bottom - top - text - 2, 80f)
        if (room > 0) art.wood(c, x - 1, top, x + 93, top + room, dark = true)
        if (picture != null && room > 12) {
            val hand = foe.look?.let { Drawn.has(context.assets, it.first) } == true
            val k = minOf(88f / picture.width, (room - 4) / picture.height, if (hand) 9f else 2.2f / 8)
            val wide = picture.width * k
            val tall = picture.height * k
            art.whole(c, picture, x + 46 - wide / 2, top + (room - tall) / 2, x + 46 + wide / 2, top + (room + tall) / 2)
        }
        var y = top + room
        for (line in names) {
            art.text(c, line, x, y, Art.Ink.BROWN)
            y += 15
        }
        art.text(c, "${Texts(Say.LEVEL)} ${foe.level}", x, y, Art.Ink.PALE)
        val life = "${foe.life}/${foe.most}"
        art.text(c, life, x + 92 - art.width(life), y, Art.Ink.BROWN)
        art.bar(c, x, y + 17, x + 92, foe.life / foe.most.toFloat(), Art.rgb(232, 80, 40), Art.rgb(160, 28, 20))
    }

    private fun whose(c: Canvas, art: Art, s: State) {
        val at = w - 126
        button(c, art, Texts(Say.HERE), at, base - 46, at + 45, base - 26, !wholeWorld) { setWorld(false) }
        button(c, art, Texts(Say.WORLD), at + 48, base - 46, at + 95, base - 26, wholeWorld) { setWorld(true) }
    }

    /** What the button X uses, and at its sides the two that can take its place. */
    private fun shelf(c: Canvas, art: Art, s: State, x: Float, y: Float) {
        fun one(id: Int, left: Float, top: Float, size: Float, long: (() -> Unit)?, act: () -> Unit) {
            art.slot(c, left, top, size)
            val count = s.page(0).firstOrNull { it.id == id }?.count ?: 0
            if (id != 0) art.icon(c, id, left + 1, top + 1, size - 2)
            if (id != 0 && count == 0) art.fill(c, 0xB0181010.toInt(), left + 1, top + 1, left + size - 1, top + size - 1)
            if (count > 1) art.text(c, "$count", left + size - 1 - art.width("$count"), top + size - 14, Art.Ink.GOLD)
            if (id == 0) art.centred(c, if (long == null) "X" else "+", left + size / 2, top + size / 2 - 8, Art.Ink.FAINT)
            spots += Spot(RectF(left - 1, top - 2, left + size + 1, top + size + 2), long = long, act = act)
        }
        for (slot in 0..1) {
            val id = actions.kept(slot)
            val pick = { pick(slot) }
            one(id, x + 1 + slot * 64, y + 3, 26f, pick) { if (id == 0) pick() else actions.take(slot) }
        }
        one(s.item, x + 30, y, 32f, null) {
            if (s.item != 0) chosen[Page.ITEMS] = s.item
            show(Page.ITEMS)
        }
        art.edge(c, Art.GOLDS[2], x + 30, y, x + 62, y + 32)
    }

    /** The slot that a thing is being chosen for. */
    private var picking: Int? = null

    private fun pick(slot: Int) {
        show(Page.ITEMS)
        picking = slot
        actions.kept(slot).takeIf { it != 0 }?.let { chosen[Page.ITEMS] = it }
    }

    /** The button of a slot, with a thing chosen in its page: it stays there. */
    fun keepChosen(slot: Int) {
        val one = state.page(0).firstOrNull { it.id == chosen[Page.ITEMS] }?.takeIf { page == Page.ITEMS && it.id < PASSIVE } ?: return
        actions.keep(slot, one.id)
        say("${Texts(if (slot == 0) Say.ITEM_1 else Say.ITEM_2)}: ${one.name}")
    }

    private fun setWorld(on: Boolean) {
        wholeWorld = on
        dragged = null
        invalidate()
    }

    /** The plan of the place: all of it if it can be read so, and otherwise what is around Ark. */
    private fun drawPlan(c: Canvas, art: Art, chart: Chart, s: State) {
        val plan = chart.plan
        art.paper(c, mapSpot.left, mapSpot.top, mapSpot.right, mapSpot.bottom)
        art.fill(c, 0xB0D8BC86.toInt(), mapSpot.left, mapSpot.top, mapSpot.right, mapSpot.bottom)
        if (plan.rooms.isEmpty()) return
        val ark = s.area?.let { plan.spot(s.map, it.x, it.y) } ?: plan.inside
        // The sheet of a town fills the frame; the rooms of other places are drawn on the parchment, that already does.
        val all = if (plan.town) plan.sheet(ark) else RectF(plan.all).apply { inset(-3f, -3f) }
        val fit = minOf(mapSpot.width() / all.width(), mapSpot.height() / all.height())
        val full = maxOf(mapSpot.width() / all.width(), mapSpot.height() / all.height())
        val k = if (plan.town) maxOf(full, if (wide) 0f else 2.2f) else fit.coerceIn(if (wide) .9f else 2.2f, 5f)
        fun centre(want: Float, from: Float, to: Float, seen: Float) =
            if (to - from <= seen) (from + to) / 2 else want.coerceIn(from + seen / 2, to - seen / 2)
        val want = dragged?.let { it.first / 16 to it.second / 16 } ?: ark ?: (all.centerX() to all.centerY())
        val cx = centre(want.first, all.left, all.right, mapSpot.width() / k)
        val cy = centre(want.second, all.top, all.bottom, mapSpot.height() / k)
        mapScale = k / 16
        mapCentre = cx * 16 to cy * 16
        c.save()
        c.clipRect(mapSpot)
        val x = mapSpot.centerX() - cx * k
        val y = mapSpot.centerY() - cy * k
        chart.draw(c, art, x, y, k, scale, mapSpot)
        if (ark != null) hero(c, art, x + ark.first * k, y + ark.second * k, .62f)
        c.restore()
    }

    private fun hero(c: Canvas, art: Art, x: Float, y: Float, size: Float) {
        val picture = pictures.hero ?: return
        art.picture(c, picture, null, x - 16 * size, y - 36 * size, x + 16 * size, y + 4 * size, soft = picture.width > 32)
    }

    /** [points]: pixels of the game in each one of the picture. [room]: what is shown of it. [least]: points of the panel for each pixel of the game. */
    private fun drawMap(c: Canvas, art: Art, picture: Bitmap, points: Float, room: RectF, ark: Pair<Int, Int>, least: Float) {
        // Where it ends in open sea, the sea goes on to the frame; otherwise it is as large as the frame.
        val sea = seaOf(picture)
        val fit = minOf(mapSpot.width() / room.width(), mapSpot.height() / room.height())
        val full = maxOf(mapSpot.width() / room.width(), mapSpot.height() / room.height())
        val k = if (sea != null) fit.coerceIn(least, 1f) else maxOf(full, least)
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
        sea?.let { art.tiles(c, it, mapSpot, x, y, k * points, soft = k * points * scale < 1.5f, tint = Chart.OLD) }
        val part = Rect((room.left / points).toInt(), (room.top / points).toInt(), Math.ceil(room.right / points.toDouble()).toInt(), Math.ceil(room.bottom / points.toDouble()).toInt())
        art.picture(c, picture, part, x + part.left * points * k, y + part.top * points * k, x + part.right * points * k, y + part.bottom * points * k, soft = k * points * scale < 1.5f, tint = Chart.OLD)
        pictures.names?.draw(c, art, x, y, k * 16, scale, mapSpot)
        hero(c, art, x + ark.first * k, y + ark.second * k, .5f)
        Guide.now(state)?.at?.takeIf { it.under == pictures.worldUnder }?.let {
            // What is past the edge says at least which way.
            val sx = (x + (it.x * 16 + 8) * k).coerceIn(mapSpot.left + 8, mapSpot.right - 8)
            val sy = (y + (it.y * 16 + 8) * k).coerceIn(mapSpot.top + 8, mapSpot.bottom - 8)
            star(c, art, sx, sy, 7f)
        }
        c.restore()
    }

    /** Eight points, as in the lid of the Box: where the story goes on. */
    private fun star(c: Canvas, art: Art, x: Float, y: Float, size: Float) {
        for ((grown, color) in listOf(1.6f to Art.rgb(60, 28, 12), 0f to Art.GOLDS[2], -1.4f to Art.GOLDS[0])) {
            starPath.rewind()
            for (i in 0 until 16) {
                val far = (if (i % 4 == 0) size else if (i % 2 == 0) size * .62f else size * .3f) + grown * (if (i % 2 == 0) 1f else .7f)
                val a = i * Math.PI / 8
                val px = x + Math.sin(a).toFloat() * maxOf(far, 0f)
                val py = y - Math.cos(a).toFloat() * maxOf(far, 0f)
                if (i == 0) starPath.moveTo(px, py) else starPath.lineTo(px, py)
            }
            starPath.close()
            starPaint.color = color
            c.drawPath(starPath, starPaint)
        }
    }

    private val starPath = android.graphics.Path()
    private val starPaint = android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG)

    private var sea: Bitmap? = null
    private var seaFrom: Bitmap? = null

    /** The block that all the edge of a world is made of, if it is nearly only one. */
    private fun seaOf(world: Bitmap): Bitmap? {
        if (world === seaFrom) return sea
        seaFrom = world
        val size = 4 * pictures.worldTimes
        val w = world.width / size
        val h = world.height / size
        fun block(x: Int, y: Int) = IntArray(size * size).also { world.getPixels(it, 0, size, x * size, y * size, size, size) }
        // Not the first of all: the network that made it larger did not know what was beyond the edge.
        val first = block(1, 1)
        fun near(a: Int, b: Int) = (0..16 step 8).all { Math.abs((a shr it and 255) - (b shr it and 255)) < 24 }
        val edge = (0 until w).flatMap { listOf(it to 0, it to h - 1) } + (0 until h).flatMap { listOf(0 to it, w - 1 to it) }
        val same = edge.count { (x, y) -> block(x, y).let { b -> b.indices.all { i -> near(b[i], first[i]) } } }
        sea = if (same * 10 >= edge.size * 9) Bitmap.createBitmap(first, size, size, Bitmap.Config.ARGB_8888) else null
        return sea
    }

    // ---- things ----

    private fun nothing(c: Canvas, art: Art, what: Say) {
        val y = 24 + Math.round((base - 24) / 2).toFloat()
        art.parchment(c, w / 2 - 130, y - 50, w / 2 + 130, y + 50)
        art.lines(Texts(what), 200f).let { lines ->
            lines.forEachIndexed { i, line -> art.centred(c, line, w / 2, y - 8 - 8 * (lines.size - 1) + 16 * i, Art.Ink.BROWN) }
        }
    }

    /** Things in each row of their page. */
    private var inRow = 6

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

    /** From [left] on: the picture of the thing, its name, what it is worth and what can be done with it; below, what the game says of it. */
    private fun describe(c: Canvas, art: Art, left: Float, thing: State.Thing, note: String?, can: List<Doing>) {
        art.wood(c, left, 24f, w - 2, base - 36)
        val middle = Math.round((left + w - 2) / 2).toFloat()
        art.icon(c, thing.id, middle - 16, 28f, 32f)
        var y = 61f
        for (line in art.lines(thing.name, w - 12 - left).take(2)) {
            art.centred(c, line, middle, y)
            y += 15
        }
        note?.let { art.centred(c, it, middle, y, Art.Ink.GOLD) }
        doings = can
        deedAt = deedAt.coerceAtMost(can.size - 1)
        can.forEachIndexed { i, d ->
            val top = base - 38 - 24 * (can.size - i)
            button(c, art, d.label, maxOf(left + 6, middle - 80), top, minOf(w - 8, middle + 80), top + 21, open && deedAt == i) { d.act() }
        }
        art.wood(c, 2f, base - 34, w - 2, base)
        art.lines(tale(thing.id).text, w - 18).take(2).let { lines ->
            lines.forEachIndexed { i, line -> art.text(c, line, 9f, base + (if (lines.size == 1) -25 else -33) + 15 * i) }
        }
    }

    private fun items(c: Canvas, art: Art, s: State) {
        hall(c, art, false)
        val things = s.page(0)
        if (!s.box) return nothing(c, art, Say.NO_BOX)
        if (things.isEmpty()) return nothing(c, art, Say.NO_THINGS)
        val at = things.indexOfFirst { it.id == chosen[Page.ITEMS] }.coerceAtLeast(0)
        val sel = things[at]
        chosen[Page.ITEMS] = sel.id
        inRow = maxOf(6, ((w - 130) * .8f / 30).toInt())
        val rows = ((base - 66) / 30).toInt()
        val left = 10f + inRow * 30
        art.wood(c, 2f, 24f, left - 2, base - 36)
        // As many rows as there are, with the chosen one among them.
        val from = maxOf(0, at / inRow - rows + 1) * inRow
        grid(c, art, things.drop(from), inRow, rows, 27f, 30f, sel.id, s.item)
        val passive = sel.id >= PASSIVE
        picking?.let { slot ->
            fun keep(label: Say, id: Int) = Doing(Texts(label)) {
                actions.keep(slot, id)
                show(Page.MAP)
            }
            return describe(c, art, left, sel, Texts(if (slot == 0) Say.ITEM_1 else Say.ITEM_2), listOfNotNull(
                keep(Say.PUT_HERE, sel.id).takeIf { !passive }, keep(Say.LEAVE_EMPTY, 0),
            ))
        }
        describe(c, art, left, sel, if (sel.id == s.item) Texts(Say.WORN) else null, listOfNotNull(
            doing(Say.USE, Deed.USE, sel.id).takeIf { !passive },
            doing(if (sel.id == s.item) Say.TAKE_OFF else Say.TO_BUTTON, Deed.WEAR, sel.id).takeIf { !passive },
            throwing(sel.id),
        ))
    }

    /** What there is to wear, and not the sheet of Ark. */
    private var wardrobe = false

    /** To the wardrobe, at that thing. */
    private fun openWardrobe(id: Int) {
        show(Page.GEAR)
        wardrobe = true
        if (id != 0) chosen[Page.GEAR] = id
    }

    private fun nextLook(by: Int = 1) {
        actions.look = (actions.look + by).mod(Look.entries.size)
        invalidate()
    }

    /** Ark: how he looks, how he is and what he wears. */
    private fun sheet(c: Canvas, art: Art, s: State) {
        val left = Math.round(minOf(w * .45f, w - 184)).toFloat()
        val middle = left / 2
        art.stage(c, -side, 23f, w + side, base, middle, floorOf = base - 58)
        val look = Look.entries.getOrElse(actions.look) { Look.STANDING }
        val floor = base - 24
        val picture = if (Drawn.on) art.looks.getOrNull(look.ordinal) else pictures.hero
        if (picture != null && Drawn.on && look == Look.PORTRAIT) {
            // It is cut at its sides: in a frame.
            val k = minOf((left - 14) / picture.width, (floor - 34) / picture.height)
            val half = picture.width * k / 2
            val top = 26 + (floor - 26 - picture.height * k) / 2
            val end = top + picture.height * k
            art.wood(c, middle - half - 5, top - 5, middle + half + 5, end + 5)
            art.stage(c, middle - half, top, middle + half, end, middle, floorOf = end)
            art.whole(c, picture, middle - half, top, middle + half, end)
            art.edge(c, Art.GOLDS[2], middle - half - 1, top - 1, middle + half + 1, end + 1)
        } else if (picture != null) {
            val y = floor + 2
            val k = minOf((left - 8) / picture.width, (y - 30) / picture.height) * if (Drawn.on) 1f else .8f
            art.shadow(c, middle, y - 6, left / 2)
            art.whole(c, picture, middle - picture.width * k / 2, y - picture.height * k, middle + picture.width * k / 2, y)
        }
        if (Drawn.on) for (one in Look.entries) {
            val x = middle + (one.ordinal - (Look.entries.size - 1) / 2f) * 14 - 4
            if (one == look) art.gem(c, x - 1, base - 14) else art.fill(c, 0x90D0B080.toInt(), x + 2, base - 10, x + 5, base - 7)
        }
        stop(ARK, middle, base / 2)
        if (open && chosen[Page.GEAR] == ARK) art.edge(c, Art.GOLDS[2], 3f, 26f, left - 3, base - 2)
        spot(0f, 24f, left, base) { nextLook() }

        art.sheet(c, left, 24f, w - 1, base)
        val x0 = left + 12
        val x1 = w - 13
        fun right(text: String, y: Float, ink: Art.Ink = Art.Ink.BROWN) = art.text(c, text, x1 - art.width(text), y, ink)
        val gap = ((base - 24 - 178) / 6).coerceIn(0f, 24f)
        var y = 29f + gap
        art.text(c, s.hero.ifEmpty { "Ark" }, x0, y, Art.Ink.RED)
        right("${Texts(Say.FULL_LEVEL)} ${s.level}", y)
        y += 18 + gap
        art.text(c, Texts(Say.LIFE), x0, y, Art.Ink.BROWN)
        right("${s.life}/${s.maxLife}", y)
        art.bar(c, x0, y + 16, x1, s.life / maxOf(1, s.maxLife).toFloat(), Art.rgb(232, 80, 40), Art.rgb(160, 28, 20))
        y += 25 + gap
        art.text(c, Texts(Say.NEXT_LEVEL), x0, y, Art.Ink.BROWN)
        right(if (s.toNext > 0) "${s.toNext}" else "${s.done}%", y)
        art.bar(c, x0, y + 16, x1, s.done / 100f, Art.GOLDS[1], Art.GOLDS[3])
        y += 26 + gap
        val half = (x1 - x0) / 2
        listOf(Say.ATTACK to s.values[0], Say.STRENGTH to s.values[2], Say.DEFENCE to s.values[3] + s.values[1], Say.LUCK to s.values[4]).forEachIndexed { i, (name, value) ->
            val x = x0 + i % 2 * (half + 4)
            art.text(c, Texts(name), x, y + i / 2 * 15, Art.Ink.BROWN)
            art.text(c, "$value", x + half - 4 - art.width("$value"), y + i / 2 * 15, Art.Ink.RED)
        }
        y += 34 + gap
        for ((place, id) in listOf(WEAPON to s.weapon, ARMOUR to s.armour)) {
            art.fill(c, 0x70603818, x0 - 2, y, x1 + 2, y + 1)
            if (open && (chosen[Page.GEAR] ?: WEAPON) == place) art.fill(c, 0x50A05820, x0 - 2, y + 1, x1 + 2, y + 31)
            art.slot(c, x0 - 1, y + 4, 23f)
            if (id != 0) art.icon(c, id, x0, y + 5, 21f)
            val lines = art.lines(if (id == 0) Texts(Say.NOTHING) else s.name(id).orEmpty(), x1 - x0 - 26).take(2)
            lines.forEachIndexed { i, line -> art.text(c, line, x0 + 28, y + (if (lines.size == 1) 8 else 1) + 14 * i, Art.Ink.BROWN) }
            stop(place, x1 - 20, y + 15)
            val to = if (id != 0) id else s.page(if (place == WEAPON) 1 else 2).firstOrNull()?.id ?: 0
            spot(x0 - 5, y, x1 + 5, y + 31) { openWardrobe(to) }
            y += 31
        }
    }

    private fun gear(c: Canvas, art: Art, s: State) {
        if (!wardrobe) return sheet(c, art, s)
        hall(c, art, false)
        if (!s.box) return nothing(c, art, Say.NO_BOX)
        val weapons = s.page(1)
        val armour = s.page(2)
        val all = weapons + armour
        val sel = all.firstOrNull { it.id == chosen[Page.GEAR] } ?: all.firstOrNull { it.id == s.weapon } ?: all.firstOrNull()
            ?: return nothing(c, art, Say.NO_THINGS)
        chosen[Page.GEAR] = sel.id
        val size = minOf(22 + (h - LEAST_H) / 4, (w - 134) / 8)
        val columns = maxOf(8, ((w - 130) * .75f / size).toInt())
        val left = 14 + columns * size
        val second = 42 + 2 * size
        art.wood(c, 2f, 24f, left - 2, base - 36)
        art.text(c, Texts(Say.WEAPONS), 8f, 25f)
        grid(c, art, weapons, columns, 2, 41f, size, sel.id, s.weapon)
        art.text(c, Texts(Say.ARMOURS), 8f, second)
        grid(c, art, armour, columns, 2, second + 16, size, sel.id, s.armour)
        listOf(Say.ATTACK to 0, Say.STRENGTH to 2, Say.DEFENCE to 3, Say.LUCK to 4).forEachIndexed { i, (name, n) ->
            val step = (left - 6) / 2
            val x = 8f + i % 2 * step
            val y = base - 68 + i / 2 * 15
            art.text(c, Texts(name), x, y)
            val value = "${if (n == 3) s.values[3] + s.values[1] else s.values[n]}"
            art.text(c, value, x + step - 10 - art.width(value), y, Art.Ink.GOLD)
        }
        val weapon = sel.page == 1
        val worn = sel.id == if (weapon) s.weapon else s.armour
        val now = s.values[if (weapon) 0 else 1]
        val value = tale(sel.id).value
        val name = Texts(if (weapon) Say.ATTACK else Say.DEFENCE)
        describe(c, art, left, sel, if (worn || value == now) "$name $value" else "$name $value (${if (value > now) "+" else ""}${value - now})", listOfNotNull(
            doing(if (worn) Say.TAKE_OFF else Say.WEAR, Deed.WEAR, sel.id), best(s), throwing(sel.id),
        ))
    }

    /** The strongest weapon and the strongest armour at once, if they are not on already. */
    private fun best(s: State): Doing? {
        val better = listOf(s.page(1) to s.weapon, s.page(2) to s.armour).mapNotNull { (all, now) ->
            all.maxByOrNull { tale(it.id).value }?.takeIf { now == 0 || tale(it.id).value > tale(now).value }?.id
        }
        if (better.isEmpty()) return null
        fun wear(at: Int) {
            val id = better.getOrNull(at) ?: return say(Texts(Say.BEST_DONE))
            actions.act(Deed.WEAR, id) { answer ->
                answer.words?.let { say(Texts(it)) } ?: wear(at + 1)
                invalidate()
            }
        }
        return Doing(Texts(Say.BEST)) { wear(0) }
    }

    // ---- the first steps ----

    /** Which of them is being told. */
    private var step = 0

    private fun steps() = listOf(Say.STEP_1, if (actions.runs) Say.STEP_2_RUN else Say.STEP_2, Say.STEP_3, Say.STEP_4).map { say ->
        listOf(Button.A, Button.B, Button.X, Button.Y).fold(Texts(say)) { text, b -> text.replace("%${b.name}", actions.keyOf(b)) }
    }

    /** Over the page, that goes on below. Only the finger or the open menu can pass them. */
    private fun firstSteps(c: Canvas, art: Art) {
        val all = steps()
        spots.clear()
        stops.clear()
        art.fill(c, 0xA0100804.toInt(), -side, 0f, w + side, h)
        val half = minOf(w / 2 - 8, 170f)
        val lines = art.lines(all[step], 2 * half - 44)
        val tall = 78f + 15 * lines.size
        val top = (h - tall) / 2
        art.parchment(c, w / 2 - half, top, w / 2 + half, top + tall)
        art.centred(c, "${Texts(Say.STEPS)} ${step + 1}/${all.size}", w / 2, top + 12, Art.Ink.RED)
        lines.forEachIndexed { i, line -> art.centred(c, line, w / 2, top + 32 + 15 * i, Art.Ink.BROWN) }
        doings = listOfNotNull(
            Doing(Texts(if (step + 1 < all.size) Say.STEP_NEXT else Say.GOT_IT)) { if (++step >= all.size) endSteps() else invalidate() },
            if (step + 1 < all.size) Doing(Texts(Say.STEP_OFF), ::endSteps) else null,
        )
        stepAt = stepAt.coerceAtMost(doings.size - 1)
        doings.forEachIndexed { i, d ->
            val x = w / 2 - 98 * doings.size / 2 + 98 * i
            button(c, art, d.label, x + 2, top + tall - 34, x + 96, top + tall - 13, open && stepAt == i) { d.act() }
        }
    }

    private var stepAt = 0
    private val stepping get() = state.playing && actions.newcomer

    private fun endSteps() {
        actions.newcomer = false
        step = 0
        stepAt = 0
        invalidate()
    }

    private fun magic(c: Canvas, art: Art, s: State) {
        hall(c, art, false)
        val rows = base - 38
        val casket = art.casket.takeIf { Drawn.on }
        // The drawn one is seen whole, over the wood of the walls; that of the game goes on under what is said below.
        val tall = casket?.let { 256f * it.height / it.width } ?: Art.VELVET
        val size = if (casket != null) minOf((base - 43 - 25) / tall, (w - 4) / 256) else art.velvetSize(w + 2 * side, rows)
        val top = if (casket != null) 25 + (base - 43 - 25 - tall * size) / 2 else 23 + (rows - Art.VELVET * size) / 2
        if (casket != null) art.whole(c, casket, w / 2 - 128 * size, top, w / 2 + 128 * size, top + tall * size) else art.velvet(c, -side, w + side, 23f, rows)
        val things = s.page(3)
        val sel = things.firstOrNull { it.id == chosen[Page.MAGIC] } ?: things.firstOrNull()
        for (thing in things) {
            val (sx, sy) = (if (casket != null) HOLES else SPELLS).getOrNull(thing.id - 1) ?: continue
            val x = Math.round(w / 2 + (sx - 128) * size).toFloat()
            val y = Math.round(top + sy * size).toFloat()
            val half = if (casket == null) 8f else (if (thing.id > 10) 9f else 13f) * size
            art.icon(c, thing.id, x - half, y - half, 2 * half)
            if (thing.id == sel?.id) art.chosen(c, x - half - 1, y - half - 1, 2 * half + 2)
            stop(thing.id, x, y)
            spot(x - 15, y - 15, x + 15, y + 15) { choose(Page.MAGIC, thing.id) }
        }
        art.wood(c, 2f, base - 40, w - 2, base)
        if (sel == null) {
            art.centred(c, Texts(if (s.box) Say.NO_MAGIC else Say.NO_BOX), w / 2, base - 28)
            return
        }
        chosen[Page.MAGIC] = sel.id
        val x = art.text(c, sel.name, 9f, base - 37)
        art.text(c, "${sel.count}", x + 8, base - 37, Art.Ink.GOLD)
        art.text(c, art.lines(tale(sel.id).text, w - 18).firstOrNull().orEmpty(), 9f, base - 19)
        val on = actions.spell == sel.id
        doings = listOf(doing(Say.CAST, Deed.CAST, sel.id), Doing(Texts(if (on) Say.ON_SPELL else Say.TO_SPELL)) {
            actions.spell = sel.id
            invalidate()
        })
        button(c, art, doings[0].label, w - 74, base - 37, w - 7, base - 19, open && deedAt == 0) { doings[0].act() }
        button(c, art, doings[1].label, w - 164, base - 37, w - 77, base - 19, open && deedAt == 1) { doings[1].act() }
    }

    private fun choose(on: Page, id: Int) {
        if (chosen[on] != id) sure = null
        chosen[on] = id
        deedAt = -1
        invalidate()
    }

    // ---- what to do now ----

    /** The step that has been asked about. */
    private var asked: Guide.Step? = null
    /** Of the bosses. */
    private val levels = HashMap<Int, Int?>()

    private fun guide(c: Canvas, art: Art, s: State) {
        hall(c, art, true)
        art.parchment(c, 2f, 24f, w - 2, base)
        val step = Guide.now(s)
        val left = 30f
        val across = w - 2 * left
        val leaves = listOf(Doing(Texts(Say.NOW)) { leaf(0) }, Doing(Texts(Say.TOWNS)) { leaf(1) }, Doing(Texts(Say.SAYINGS)) { leaf(2) })
        fun leaves() {
            doings = doings + leaves
            leaves.forEachIndexed { i, d ->
                val id = doings.size - leaves.size + i
                val x = w / 2 - 137 + 92 * i
                stop(id, x + 45, 36f)
                art.wood(c, x, 26f, x + 90, 46f, chosen = i == leaf, dark = i != leaf)
                art.centred(c, d.label, x + 45, 28f, if (open && chosen[Page.GUIDE] == id) Art.Ink.GOLD else Art.Ink.CREAM)
                spot(x, 24f, x + 90, 48f) { d.act() }
            }
        }
        if (leaf != 0) {
            doings = emptyList()
            leaves()
            return if (leaf == 1) towns(c, art, s) else talks(c, art, s)
        }
        val telling = step != null && asked === step
        val text = art.lines(if (step == null) Texts(Say.NO_GUIDE) else if (telling) step.more else step.hint, across)
        val careful = if (telling) emptyList() else Guide.warnings(s).asReversed()
        var y = 50f
        if (careful.isEmpty() && Guide.boss(s) == null) y += Math.round((base - 26 - y - 15 * text.size - 25) * .4f)
        for (line in text) {
            art.centred(c, line, w / 2, y, Art.Ink.BROWN)
            y += 15
        }
        y += 4
        doings = if (step == null) emptyList() else listOfNotNull(
            Doing(Texts(if (telling) Say.TELL_LESS else Say.TELL_MORE)) {
                asked = if (telling) null else step
                invalidate()
            },
            if (step.at != null && pictures.world != null && step.at.under == pictures.worldUnder) Doing(Texts(Say.ON_MAP)) {
                show(Page.MAP)
                wholeWorld = true
                dragged = step.at.x * 16 + 8f to step.at.y * 16 + 8f
            } else null,
        )
        val sel = chosen[Page.GUIDE] ?: 0
        val each = minOf(130f, across / 2)
        doings.forEachIndexed { i, d ->
            val x = w / 2 - each * doings.size / 2 + i * each
            stop(i, x + each / 2, y + 10)
            button(c, art, d.label, x + 1, y, x + each - 1, y + 21, open && i == sel) {
                chosen[Page.GUIDE] = i
                d.act()
            }
        }
        leaves()
        y += 30
        // Who comes next, and whether one is up to it: the numbers are of the game.
        val boss = Guide.boss(s)
        val level = boss?.let { levels.getOrPut(it.monster) { game.about("monster:${it.monster}").substringBefore('\t').toIntOrNull() } }
        if (boss != null && level != null) {
            val need = level - Guide.UNDER
            val lines = if (telling) art.lines(boss.text.substringAfter(". "), across - 14) else art.lines("${boss.name}, ${Texts(Say.FULL_LEVEL).lowercase()} $level (${Texts(Say.BOSS_YOU)}, ${s.level}). " +
                if (s.level >= need) Texts(Say.BOSS_FINE) else Texts(Say.BOSS_LOW).replace("@n", "$need"), across - 14)
            val tall = 24f + 15 * lines.size
            if (y + tall <= base - 16) {
                art.wood(c, left - 4, y, w - left + 4, y + tall, dark = true)
                art.centred(c, if (telling) boss.name else Texts(Say.BOSS), w / 2, y + 3, Art.Ink.GOLD)
                lines.forEachIndexed { i, line -> art.centred(c, line, w / 2, y + 18 + 15 * i) }
                y += tall + 4
            }
        }
        // What will be lost, as many as fit: the newest first.
        for (warning in careful) {
            val lines = art.lines(warning.text, across - 14)
            val tall = 24f + 15 * lines.size
            if (y + tall > base - 16) break
            art.wood(c, left - 4, y, w - left + 4, y + tall, dark = true)
            art.centred(c, Texts(Say.CAREFUL), w / 2, y + 3, Art.Ink.GOLD)
            lines.forEachIndexed { i, line -> art.centred(c, line, w / 2, y + 18 + 15 * i) }
            y += tall + 4
        }
    }

    // ---- what has been said ----

    /** What to do, the towns, or what has been said. */
    private var leaf = 0
    /** Points gone up from the last thing said. */
    private var up = 0f
    private var upMost = 0f

    private fun leaf(which: Int) {
        leaf = which
        // The towns are read from the top, and what has been said from the end.
        up = if (which == 1) Float.MAX_VALUE else 0f
        // In each leaf the pad stands on the button of that leaf, or on the first thing to do.
        chosen[Page.GUIDE] = which
        invalidate()
    }

    private class Row(val text: String, val ink: Art.Ink, val x: Float, val middle: Boolean = false, val beside: Boolean = false)

    private var rows = emptyList<Row>()
    private var rowsOf: Triple<Any, Float, Art>? = null

    private fun towns(c: Canvas, art: Art, s: State) {
        val left = 26f
        val lines = Towns.lines(s)
        rowsOf = null
        rows = if (lines.isEmpty()) art.lines(Texts(Say.NO_TOWNS), w - 2 * left - 6).map { Row(it, Art.Ink.BROWN, left) } else buildList {
            for (line in lines) when (line.kind) {
                Towns.Kind.TOWN -> {
                    if (isNotEmpty()) add(Row("", Art.Ink.PALE, 0f))
                    add(Row(line.text, Art.Ink.RED, 0f, middle = true))
                }
                Towns.Kind.DEED -> art.lines(line.text.drop(2), w - 2 * left - 24).forEachIndexed { i, part ->
                    if (i == 0) add(Row("-", Art.Ink.RED, left))
                    add(Row(part, Art.Ink.BROWN, left + 14, beside = i == 0))
                }
                else -> for (part in art.lines(line.text, w - 2 * left - 10)) add(Row(part, if (line.kind == Towns.Kind.LOST) Art.Ink.RED else Art.Ink.BROWN, left))
            }
        }
        roll(c, art, left)
    }

    /** The last at the bottom; with a line for the place each time that it is another. */
    private fun talks(c: Canvas, art: Art, s: State) {
        val said = sayings(s.language)?.lines().orEmpty()
        val from = 50f
        val to = base - 24
        val left = 30f
        if (said.isEmpty()) return art.centred(c, Texts(Say.NO_SAYINGS), w / 2, (from + to) / 2 - 8, Art.Ink.BROWN).let { }
        val key = Triple(said, w, art)
        if (rowsOf?.let { it.first == said && it.second == w && it.third === art } != true) {
            rowsOf = key
            var place = ""
            rows = buildList {
                for (line in said) {
                    if (line.place != place && line.place.isNotEmpty()) {
                        if (isNotEmpty()) add(Row("", Art.Ink.PALE, 0f))
                        add(Row(line.place, Art.Ink.PALE, 0f, middle = true))
                        place = line.place
                    }
                    if (line.who.isNotEmpty()) add(Row(line.who, Art.Ink.RED, left))
                    val x = if (line.who.isEmpty()) left else left + 10
                    for (part in art.lines(line.text, w - left - 6 - x)) add(Row(part, Art.Ink.BROWN, x))
                    add(Row("", Art.Ink.PALE, 0f))
                }
                removeAt(lastIndex)
            }
        }
        roll(c, art, left)
    }

    /** [rows], as far as they go up and down. */
    private fun roll(c: Canvas, art: Art, left: Float) {
        val from = 50f
        val to = base - 24
        fun tall(r: Row) = if (r.text.isEmpty()) 6f else 15f
        val all = rows.sumOf { if (it.beside) 0.0 else tall(it).toDouble() }.toFloat() + 4
        upMost = maxOf(0f, all - (to - from))
        up = up.coerceIn(0f, upMost)
        // Little of it begins at the top.
        var y = if (upMost == 0f) from else to - all + up
        c.save()
        c.clipRect(0f, from, w, to)
        for (row in rows) {
            if (row.beside) y -= 15
            if (y > from - 16 && y < to) if (row.middle) {
                art.centred(c, row.text, w / 2, y, row.ink)
                val half = art.width(row.text) / 2 + 8
                art.fill(c, 0x80685030.toInt(), left, y + 8, w / 2 - half, y + 9)
                art.fill(c, 0x80685030.toInt(), w / 2 + half, y + 8, w - left, y + 9)
            } else art.text(c, row.text, row.x, y, row.ink)
            y += tall(row)
        }
        c.restore()
        if (upMost > 0) {
            val size = maxOf(14f, (to - from) * (to - from) / all)
            val at = from + (to - from - size) * (1 - up / upMost)
            art.fill(c, 0x50685030, w - 25, from, w - 23, to)
            art.fill(c, Art.rgb(130, 60, 24), w - 26, at, w - 22, at + size)
        }
    }

    // ---- more ----

    private fun more(c: Canvas, art: Art, s: State) {
        hall(c, art, true)
        art.parchment(c, 2f, 24f, w - 2, base)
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
            Doing(Texts(if (actions.asMade) Say.VERSION_SEE_NEW else Say.VERSION_SEE_OLD)) {
                actions.swapVersion()
                invalidate()
            },
        )
        doings = all
        val sel = chosen[Page.MORE] ?: 0
        val each = minOf(180f, (w - 66) / 2)
        val from = w / 2 - each - 1
        val tall = (((if (over) base - 24 else base - 52) - 49) / 6).coerceAtMost(34f)
        all.forEachIndexed { i, d ->
            val x = from + i % 2 * (each + 2)
            val y = 49f + i / 2 * tall
            val end = if (i % 2 == 0 && i == all.lastIndex) w - from else x + each  // the last one, of both columns
            stop(i, (x + end) / 2, y + 10)
            button(c, art, d.label, x, y, end, y + tall - 3, open && i == sel) {
                chosen[Page.MORE] = i
                d.act()
            }
        }
        if (over) return
        val bar = RectF(from, base - 50, w - from, base - 25)
        art.wood(c, bar.left, bar.top, bar.right, bar.bottom, chosen = holding)
        art.centred(c, Texts(Say.HOLD_REWIND), w / 2, bar.top + 4)
        spots += Spot(bar, hold = {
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
        if (stepping) {
            stepAt = (stepAt + dx).coerceIn(0, maxOf(0, doings.size - 1))
            return invalidate()
        }
        if (page == Page.MAP) {
            val from = dragged ?: mapCentre
            dragged = from.first + dx * 24 / mapScale to from.second + dy * 24 / mapScale
            // It stops where the map does: what is drawn says how far.
            return invalidate()
        }
        if (page == Page.GUIDE && leaf != 0 && dy != 0) {
            up -= dy * 45f
            return invalidate()
        }
        if (deedAt >= 0) {
            sure = null
            if (page == Page.MAGIC && dx != 0) deedAt = 1 - deedAt else if (page == Page.MAGIC || dx < 0) deedAt = -1 else deedAt = (deedAt + dy + doings.size) % doings.size
            return invalidate()
        }
        if (page == Page.ITEMS) {
            val things = state.page(0)
            val to = things.indexOfFirst { it.id == chosen[page] } + dx + inRow * dy
            things.getOrNull(if (dy > 0) minOf(to, things.size - 1) else to)?.let { choose(page, it.id) }
            return
        }
        val now = stops.firstOrNull { it.id == (chosen[page] ?: stops.firstOrNull()?.id) } ?: return
        // The nearest that way, and rather straight ahead than aside.
        stops.filter { it !== now && (it.x - now.x) * dx + (it.y - now.y) * dy > 2 }
            .minByOrNull { (it.x - now.x) * dx + (it.y - now.y) * dy + 2.5f * Math.abs((it.x - now.x) * dy + (it.y - now.y) * dx) }
            ?.let { choose(page, it.id) }
    }

    /** What the pad is on, in the guide. */
    internal val standing get() = doings.getOrNull(chosen[page] ?: 0)?.label

    fun activate() {
        when {
            !state.playing -> Unit
            stepping -> doings.getOrNull(stepAt)?.act?.invoke()
            page == Page.MAP -> if (!state.world) setWorld(!wholeWorld)
            page == Page.MORE || page == Page.GUIDE -> doings.getOrNull(chosen[page] ?: 0)?.act?.invoke()
            page == Page.GEAR && !wardrobe -> when (chosen[page] ?: WEAPON) {
                ARK -> nextLook()
                ARMOUR -> openWardrobe(state.armour)
                else -> openWardrobe(state.weapon)
            }
            deedAt >= 0 -> doings.getOrNull(deedAt)?.act?.invoke()
            doings.isNotEmpty() -> {
                deedAt = 0
                invalidate()
            }
        }
    }

    /** False when there is nothing left to go back from. */
    fun back(): Boolean {
        if (stepping) {
            endSteps()
            return true
        }
        if (deedAt < 0 && picking != null) {
            show(Page.MAP)
            return true
        }
        if (deedAt < 0 && page == Page.GEAR && wardrobe) {
            show(Page.GEAR)
            return true
        }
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
    private var scrolling = false
    private var fromUp = 0f
    private val stay = Runnable {
        val long = pressed?.long ?: return@Runnable
        pressed = null
        long()
    }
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
                pressed?.hold?.invoke(true)
                removeCallbacks(stay)
                if (pressed?.long != null) postDelayed(stay, LONG_MS)
                onMap = !stepping && state.playing && page == Page.MAP && mapSpot.contains(x, y)
                scrolling = !stepping && state.playing && page == Page.GUIDE && leaf != 0 && y > 48 && y < base
                fromUp = up
                moved = false
                downX = x
                downY = y
                from = mapCentre
            }
            MotionEvent.ACTION_MOVE -> {
                if (!moved && Math.hypot((x - downX).toDouble(), (y - downY).toDouble()) > SLOP) {
                    moved = true
                    removeCallbacks(stay)
                }
                if (moved && scrolling) {
                    up = fromUp + (y - downY)
                    invalidate()
                }
                if (moved && onMap) {
                    dragged = from.first - (x - downX) / mapScale to from.second - (y - downY) / mapScale
                    invalidate()
                }
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                removeCallbacks(stay)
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
        const val LEAST_W = 310f

        /** Pixels of a block in the picture of the world. */
        const val LEAST_H = 270f
        const val TITLE = "Terranigma"
        private const val EVERY_MS = 100L
        private const val SELDOM_MS = 500L
        private const val REDRAW_MS = 700L
        const val PLAN_MS = 1500L
        private const val SLOP = 6
        private const val LONG_MS = 450L
        /** From this thing on they are not used: it is enough to carry them. */
        private const val PASSIVE = 0x7C
        const val WEAPON_SIGN = 0x80
        const val SPELL_SIGN = 2

        // Where the pad can stand in the sheet of Ark.
        private const val WEAPON = -1
        private const val ARMOUR = -2
        private const val ARK = -3

        /** Where the Box keeps each spell, in points of its velvet: ten rings and five pins. */
        private val SPELLS = listOf(
            68f to 38f, 36f to 71f, 100f to 71f, 36f to 38f, 100f to 38f, 68f to 138f, 36f to 105f, 100f to 105f, 36f to 138f, 100f to 138f,
            180f to 69f, 164f to 36f, 196f to 36f, 148f to 69f, 212f to 69f,
        )

        /** And where our drawing of it has them. */
        private val HOLES = listOf(
            68f to 47.4f, 36.3f to 78.5f, 100.2f to 78.5f, 36.5f to 47.4f, 99.6f to 47.4f, 68f to 141f, 36.3f to 110.3f, 100.2f to 110.3f, 36.5f to 141f, 99.6f to 141f,
            180.2f to 73.2f, 164.2f to 41.9f, 196.1f to 41.9f, 148f to 73.2f, 212.2f to 73.2f,
        )
    }
}
