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
        /** The map says where the story goes on. */
        val hints: Boolean get() = true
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

    /** At the page where [other] is. */
    fun follow(other: PanelView) = show(other.page)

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
    private class Pictures(val hero: Bitmap?, val walks: Boolean, val world: Bitmap?, val worldTimes: Int, val worldUnder: Boolean, val chart: Chart?, val names: Chart?, val foe: Bitmap? = null, val rival: Foe? = null)

    /** Somebody has been somewhere. Not on the main thread. */
    @Volatile var onTravel: (State) -> Unit = {}
    /** Where what is said in a language is kept. Not only on the main thread. */
    @Volatile var sayings: (String) -> Sayings? = { null }

    @Volatile private var pictures = Pictures(null, false, null, 1, false, null, null)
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
        private var heroDrawn = false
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
        private val fight = Fight()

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
            val now = if (a != null && !Drawn.ark && (hero == null || heroDrawn)) game.picture("hero") else null
            // On the map he stands or walks (Walk), whatever he does.
            val drawn = Drawn.ark
            if (hero == null || heroDrawn != drawn) {
                val stands = if (drawn) Drawn.walking(context.assets) else if (now != null && now.sameAs(heroAsIs)) game.large("hero") ?: now else null
                heroAsIs = now
                if (stands != null) {
                    hero = stands
                    heroDrawn = drawn
                    news = true
                }
            }
            if (s.playing) game.heard().takeIf { it.isNotEmpty() }?.let {
                sayings(s.language)?.add(it)
                if (page == Page.GUIDE) news = true
            }
            val before = fight.foe
            val rival = fight.see(s, SystemClock.uptimeMillis())
            if (rival != before) news = true
            if (!over || open) {
                rival?.look?.takeIf { page == Page.MAP && (it != foeOf || foeDrawn != Drawn.on) }?.let { look ->
                    foeOf = look
                    foeDrawn = Drawn.on
                    foe = Drawn.of(context.assets, intArrayOf(look.first), 2) ?: game.large("actor:${look.first}:${look.second}:0", 8)
                    news = true
                }
            }
            if (!news) return
            val brought = Pictures(hero, heroDrawn, world, worldTimes, worldUnder, chart, names, foe.takeIf { rival?.look == foeOf }, rival)
            val at = worldAt
            post {
                if (s.map != state.map) dragged = null
                state = s
                s.area?.let { walk.to(s.map, it.x, it.y, SystemClock.uptimeMillis()) }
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
    private var base = LEAST_H - 60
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

    /** The velvet of the box, behind each page. */
    private fun hall(c: Canvas, art: Art) = art.lining(c, -side, 0f, w + side, h)

    /** The walls of the box and its corners, over the page. */
    private fun rim(c: Canvas, art: Art) {
        art.planks(c, -side, 22f, WALL, base + 3)
        art.planks(c, w - WALL, 22f, w + side, base + 3)
        art.fill(c, 0x90200C04.toInt(), WALL - 1, 22f, WALL, base + 1)
        art.fill(c, 0x90200C04.toInt(), w - WALL, 22f, w - WALL + 1, base + 1)
        for (right in listOf(false, true)) for (down in listOf(false, true)) {
            art.corner(c, if (right) w - WALL + 1.5f else WALL - 1.5f, if (down) base + 1.5f else 22f, 24f, right, down)
        }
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
        base = h - 60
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
            canvas.drawColor(Art.rgb(0, 0, 0))  // off until one plays: whatever it showed, it would only distract
        } else {
            when (page) {
                Page.MAP -> map(canvas, art, s)
                Page.ITEMS -> items(canvas, art, s)
                Page.GEAR -> gear(canvas, art, s)
                Page.MAGIC -> magic(canvas, art, s)
                Page.GUIDE -> guide(canvas, art, s)
                Page.MORE -> more(canvas, art, s)
            }
            rim(canvas, art)
            header(canvas, art, s)
            tabs(canvas, art)
            if (stepping) firstSteps(canvas, art)
        }
        if (word.isNotEmpty()) {
            val half = art.width(word) / 2 + 12
            art.plate(canvas, w / 2 - half, 122f, w / 2 + half, 146f, chosen = true)
            art.fitted(canvas, word, w / 2, 126f, w - 24, Art.Ink.BROWN)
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

    /** Before the game: the sky of the cover goes on here, with the world below; only the name while there is no globe yet. */
    private fun header(c: Canvas, art: Art, s: State) {
        art.planks(c, -side, 0f, w + side, 21f)
        art.fill(c, 0x70180A04, -side, 0f, w + side, 21f)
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
        art.planks(c, -side, base + 1, w + side, h)
        art.fill(c, 0xA0200C04.toInt(), -side, base + 1, w + side, base + 2)
        art.fill(c, 0x60FFCF8A, -side, base + 2, w + side, base + 3)
        // Over the game there is one more, to go back to it with a finger.
        val back = if (over) 56f else 0f
        val each = (w - back - 6) / Page.entries.size
        Page.entries.forEachIndexed { i, p ->
            val x = 3 + i * each
            val on = p == page
            val middle = x + each / 2
            art.cell(c, x + 3, base + 6, x + each - 3, base + 38, on)
            art.fitting(c, SIGNS[i], middle, base + 22, 29f)
            art.plate(c, x + 2, base + 43, x + each - 2, base + 57, on)
            art.fitted(c, Texts(p.title), middle, base + 42, each - 8, Art.Ink.BROWN, .9f)
            spot(x, base + 1, x + each, h) { show(p) }
        }
        if (over) {
            art.plate(c, w - back, base + 6, w - 5, base + 57, false)
            art.fitted(c, Texts(Say.CLOSE), w - back / 2 - 2, base + 23, back - 12, Art.Ink.BROWN)
            spot(w - back - 2, base + 1, w, h) { actions.closeMenu() }
        }
    }

    /** [bright]: the first that one would touch. */
    private fun button(c: Canvas, art: Art, label: String, x0: Float, y0: Float, x1: Float, y1: Float, on: Boolean, bright: Boolean = on, act: () -> Unit) {
        art.plate(c, x0, y0, x1, y1, bright || on, chosen = on && open)
        art.fitted(c, label, (x0 + x1) / 2, (y0 + y1) / 2 - 8, x1 - x0 - 6, Art.Ink.BROWN)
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
        hall(c, art)
        art.parchment(c, WALL + 4, 27f, w - WALL - 4, base - 2)
        val a = s.area
        val world = s.world || wholeWorld
        // What goes with the map stands at its two sides, or under it on a screen that is taller than wide.
        val beside = (w * .2f).coerceIn(56f, 84f)
        val foot = if (tall) 118f else 0f
        if (wide || tall) mapSpot.set(30f, 42f, w - 30, if (wide) base - 18 else base - 16 - foot)
        else mapSpot.set(20f + beside, 42f, w - 20 - beside, base - 18)
        art.fill(c, Art.rgb(62, 38, 20), mapSpot.left - 3, mapSpot.top - 3, mapSpot.right + 3, mapSpot.bottom + 3)
        art.fill(c, Art.rgb(200, 156, 80), mapSpot.left - 2, mapSpot.top - 2, mapSpot.right + 2, mapSpot.bottom + 2)
        art.fill(c, Art.rgb(62, 38, 20), mapSpot.left - 1, mapSpot.top - 1, mapSpot.right + 1, mapSpot.bottom + 1)
        art.fill(c, if (world) Art.rgb(98, 78, 54) else Art.rgb(196, 168, 118), mapSpot.left, mapSpot.top, mapSpot.right, mapSpot.bottom)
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
        if (wholeWorld && picture == null) {
            art.lines(Texts(Say.NO_WORLD), mapSpot.width() - 20).forEachIndexed { i, line -> art.centred(c, line, mapSpot.centerX(), mapSpot.centerY() - 20 + 16 * i, Art.Ink.FAINT) }
        }
        spot(mapSpot.left, mapSpot.top, mapSpot.right, mapSpot.bottom) {
            if (dragged != null) dragged = null else wide = !wide
            invalidate()
        }
        val name = if (world) Texts(Say.WORLD) else s.place.ifEmpty { chart?.plan?.name.orEmpty() }
        if (name.isNotEmpty()) {
            val half = minOf(art.width(name) / 2 + 12, mapSpot.width() / 2 - 2)
            art.plate(c, mapSpot.centerX() - half, 33f, mapSpot.centerX() + half, 50f)
            art.fitted(c, name, mapSpot.centerX(), 33.5f, 2 * half - 8, Art.Ink.BROWN)
        }
        if (wide) return
        val left = 17f + beside / 2
        val right = w - left
        // On a tall screen the same, one beside another.
        val top = if (tall) mapSpot.bottom + 10 else 48f
        val end = if (tall) base - 18 else base - 20
        val r = minOf(beside / 2 - 4, 28f)
        val cy = if (tall) top + r * 1.3f else top + (end - top - 46) / 2 + r * .15f
        art.compass(c, left, cy, r, toward(s))
        spot(left - r, cy - r, left + r, cy + r) { show(Page.GUIDE) }
        if (!s.world) {
            val half = beside / 2 - 3
            button(c, art, Texts(Say.HERE), left - half, end - 40, left + half, end - 23, !wholeWorld) { setWorld(false) }
            button(c, art, Texts(Say.WORLD), left - half, end - 18, left + half, end - 1, wholeWorld) { setWorld(true) }
        }
        val across = if (tall) w - 48 - beside else beside
        val middle = if (tall) (17 + beside + w - 24) / 2 else right
        pictures.rival?.takeIf { !world }?.let { foe ->
            val k = minOf(1f, across / 94)
            c.save()
            c.translate(middle - 46 * k, top)
            c.scale(k, k)
            foe(c, art, foe, 0f, 0f, (end - top) / k)
            c.restore()
            return
        }
        // With all of them open there is nothing to look for.
        val chests = chart?.plan?.chests.orEmpty().takeIf { all -> !world && all.any { !it.open } }.orEmpty()
        val step = if (actions.hints) Guide.now(s) else null
        val half = beside / 2 - 2
        // On a tall screen the chests stand beside what comes next, and otherwise over it.
        val aside = tall && step != null
        var y = top
        if (chests.isNotEmpty()) {
            val x = if (aside) middle - across / 2 + half + 2 else middle
            art.plate(c, x - half, y, x + half, y + 14)
            art.fitted(c, Texts(Say.CHESTS), x, y - 1, 2 * half - 6, Art.Ink.BROWN, .85f)
            art.fitting(c, "objetos", x, y + 31, 28f)
            art.fitted(c, "${chests.count { it.open }} ${Texts(Say.OF)} ${chests.size}", x, y + 45, 2 * half, Art.Ink.BROWN, .9f)
            if (!aside) y += 66
        }
        if (step == null) return
        val from = if (aside && chests.isNotEmpty()) middle - across / 2 + 2 * half + 12 else middle - across / 2 + 2
        val to = middle + across / 2 - 2
        val at = (from + to) / 2
        val plate = minOf(half, (to - from) / 2)
        val lines = art.lines(step.hint, (to - from) / SMALL)
        val row = 11.5f
        // The scroll, if what is said leaves it room; in the middle of what is left when there is nothing over it.
        val fits = ((end - y - 18) / row).toInt()
        val scroll = lines.size * row + 18 + 28 <= end - y
        if (!tall && chests.isEmpty()) y += maxOf(0f, (end - y - 18 - (if (scroll) 28 else 0) - minOf(fits, lines.size) * row) / 2)
        art.plate(c, at - plate, y, at + plate, y + 14)
        art.fitted(c, Texts(Say.STEP_NEXT), at, y - 1, 2 * plate - 6, Art.Ink.BROWN, .85f)
        val begin = y
        y += 17
        if (scroll) {
            art.fitting(c, "guia", at, y + 13, 25f)
            y += 28
        }
        lines.take(fits).forEachIndexed { i, line ->
            val cut = i == fits - 1 && lines.size > fits
            art.fitted(c, if (cut) line.trimEnd('.', ',') + "..." else line, at, y - 2, to - from + 4, Art.Ink.BROWN, SMALL)
            y += row
        }
        spot(from, begin, to, y) { show(Page.GUIDE) }
    }

    /** Which way the story goes on: from Ark, or from the door of the place where he is. The north when it is right there. */
    internal fun toward(s: State = state): Float {
        val at = Guide.now(s)?.at?.takeIf { actions.hints && it.under == pictures.worldUnder && pictures.world != null } ?: return 0f
        val (x, y) = if (s.world && s.area != null) s.area.x to s.area.y else worldAt
        val dx = at.x * 16 + 8f - x
        val dy = at.y * 16 + 8f - y
        return if (Math.hypot(dx.toDouble(), dy.toDouble()) < 48) 0f else Math.toDegrees(Math.atan2(dx.toDouble(), -dy.toDouble())).toFloat()
    }

    /** The one being fought: how it is, its name, its level and the life it has left. */
    private fun foe(c: Canvas, art: Art, foe: Foe, x: Float, top: Float, bottom: Float) {
        val picture = pictures.foe
        val names = art.lines(foe.name, 92f).take(2)
        val text = 16f * names.size + 26
        val room = if (foe.look == null) 0f else minOf(bottom - top - text - 2, 80f)
        if (room > 0) art.cell(c, x + 1, top + 2, x + 91, top + room - 2)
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

    /** What the button X uses, and at its sides the two that can take its place; [middle]: of the three. */
    private fun shelf(c: Canvas, art: Art, s: State, middle: Float, y: Float) {
        fun one(id: Int, at: Float, half: Float, lit: Boolean, long: (() -> Unit)?, act: () -> Unit) {
            val top = y + 18 - half
            art.cell(c, at - half, top, at + half, top + 2 * half, lit)
            val count = s.page(0).firstOrNull { it.id == id }?.count ?: 0
            if (id != 0) art.icon(c, id, at - half + 2, top + 2, 2 * half - 4)
            if (id != 0 && count == 0) art.fill(c, 0xB0181010.toInt(), at - half + 1, top + 1, at + half - 1, top + 2 * half - 1)
            if (count > 1) art.text(c, "$count", at + half - 1 - art.width("$count"), top + 2 * half - 14, Art.Ink.GOLD)
            if (id == 0 && long != null) art.centred(c, "+", at, top + half - 8, Art.Ink.FAINT)
            spots += Spot(RectF(at - half - 2, top - 2, at + half + 2, top + 2 * half + 2), long = long, act = act)
        }
        for (slot in 0..1) {
            val id = actions.kept(slot)
            val pick = { pick(slot) }
            one(id, middle + if (slot == 0) -37 else 37, 13f, picking == slot, pick) { if (id == 0) pick() else actions.take(slot) }
        }
        one(s.item, middle, 17f, false, null) { if (s.item != 0) choose(Page.ITEMS, s.item) }
        // The button it is on.
        val bx = middle - 17
        art.disc(c, bx, y + 2, 6f)
        art.fitted(c, actions.keyOf(Button.X), bx, y - 6, 9f, Art.Ink.CREAM, .8f)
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

    private val walk = Walk()

    private fun hero(c: Canvas, art: Art, x: Float, y: Float, size: Float) {
        val picture = pictures.hero ?: return
        if (!pictures.walks) {
            // That of the game comes with room around him.
            val tall = 40 * size
            val half = tall * picture.width / picture.height / 2
            art.picture(c, picture, null, x - half, y + 4 * size - tall, x + half, y + 4 * size, soft = picture.width > 32)
            return
        }
        val now = SystemClock.uptimeMillis()
        val w = picture.width / 7
        val h = picture.height / 3
        val column = walk.step(now) * w
        val row = minOf(walk.way.ordinal, 2) * h
        val half = 12 * size
        c.save()
        if (walk.way == Walk.Way.LEFT) c.scale(-1f, 1f, x, y)
        art.picture(c, picture, Rect(column, row, column + w, row + h), x - half, y - 33 * size, x + half, y + 3 * size, soft = true)
        c.restore()
        if (walk.goes(now)) postInvalidateDelayed(Walk.STEP_MS / 2)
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

    /** Hollows, one each [size] points and [columns] in a row, from ([x0], [y0]). */
    private fun grid(c: Canvas, art: Art, things: List<State.Thing>, columns: Int, rows: Int, x0: Float, y0: Float, size: Float, sel: Int?, inUse: Int) {
        val gap = 2.2f
        for (i in 0 until rows * columns) {
            val x = x0 + i % columns * size + gap
            val y = y0 + i / columns * size + gap
            val end = size - 2 * gap
            val thing = things.getOrNull(i)
            art.cell(c, x, y, x + end, y + end, thing != null && thing.id == sel)
            thing ?: continue
            art.icon(c, thing.id, x + 1.5f, y + 1.5f, end - 3)
            // The one in use has a stud of brass at its corner.
            if (thing.id == inUse) art.disc(c, x + 3, y + 3, 3f, gold = true)
            if (thing.count > 1) art.text(c, "${thing.count}", x + end - 1 - art.width("${thing.count}"), y + end - 14, Art.Ink.GOLD)
            stop(thing.id, x + end / 2, y + end / 2)
            spot(x - gap, y - gap, x + end + gap, y + end + gap) { choose(page, thing.id) }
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

    /** On a parchment from [left] on: the name of the thing, its picture, what the game says of it and what can be done with it. */
    private fun describe(c: Canvas, art: Art, left: Float, thing: State.Thing, note: String?, can: List<Doing>) {
        val right = w - WALL - 3
        val above = if (tall) base - LOW else 26f
        art.sheet(c, left, above, right, base - 1)
        val middle = (left + right) / 2
        val x0 = left + 9
        val x1 = right - 9
        val across = x1 - x0
        var y = above + 9
        val names = if (art.width(thing.name) * .72f <= across - 6) listOf(thing.name) else art.lines(thing.name, (across - 6) / .85f).take(2)
        val half = if (tall) minOf(across / 2, art.width(thing.name) / 2 + 14) else across / 2
        art.plate(c, middle - half, y, middle + half, y + 3 + 13 * names.size)
        names.forEachIndexed { i, line -> art.fitted(c, line, middle, y + 13 * i, across - 6, Art.Ink.BROWN, if (names.size > 1) .85f else 1f) }
        y += 6 + 13 * names.size
        doings = can
        deedAt = deedAt.coerceAtMost(can.size - 1)
        val each = 18f
        val foot = base - 11 - each * can.size
        // What is said is written as large as it fits; the picture takes what is left.
        val told = tale(thing.id).text
        val extra = if (note == null) 0f else 13f
        var size = .95f
        var lines = art.lines(told, across / size)
        while (size > .66f && y + extra + 20 + lines.size * 13.5f * size > foot) {
            size -= .05f
            lines = art.lines(told, across / size)
        }
        val row = 13.5f * size
        val room = foot - y - extra - lines.size * row
        val icon = (room - 4).coerceIn(0f, 46f)
        val spare = maxOf(0f, room - icon - 4) / 2
        y += spare
        if (icon >= 12) art.icon(c, thing.id, middle - icon / 2, y, icon)
        y += icon + 2
        note?.let {
            art.fitted(c, it, middle, y - 2, across, Art.Ink.RED, .95f)
            y += extra
        }
        for (line in lines) {
            if (y + row > foot + 2) break
            art.fitted(c, line, middle, y - 2, across + 2, Art.Ink.BROWN, size)
            y += row
        }
        can.forEachIndexed { i, d ->
            val top = foot + each * i
            button(c, art, d.label, maxOf(x0, middle - 70), top, minOf(x1, middle + 70), top + each - 3, open && deedAt == i, bright = i == 0) { d.act() }
        }
    }

    /** Taller than wide: what goes at a side goes under. */
    private val tall get() = h > w * 1.2f

    /** Where the parchment of [describe] begins, and where what stands over or beside it ends. */
    private val sideOf get() = if (tall) WALL + 3 else w - WALL - 3 - (w * .36f).coerceIn(104f, 170f)
    private val endOf get() = if (tall) w - WALL - 2 else sideOf
    private val footOf get() = if (tall) base - LOW - 2 else base

    private fun items(c: Canvas, art: Art, s: State) {
        hall(c, art)
        val things = s.page(0)
        if (!s.box) return nothing(c, art, Say.NO_BOX)
        if (things.isEmpty()) return nothing(c, art, Say.NO_THINGS)
        val at = things.indexOfFirst { it.id == chosen[Page.ITEMS] }.coerceAtLeast(0)
        val sel = things[at]
        chosen[Page.ITEMS] = sel.id
        val left = sideOf
        val foot = footOf
        val x0 = WALL + 5
        val room = endOf - 3 - x0
        // What is at hand stands over the box, and in it as many as there are.
        val top = 74f
        inRow = maxOf(6, (room / 32).toInt())
        while (inRow < 10 && inRow * ((foot - 3 - top) / (room / inRow)).toInt() < things.size) inRow++
        val size = room / inRow
        val rows = ((foot - 3 - top) / size).toInt()
        val hand = art.width(Texts(Say.AT_HAND)) * .9f + 10
        art.plate(c, x0 + 14, 39f, x0 + 14 + hand, 54f)
        art.fitted(c, Texts(Say.AT_HAND), x0 + 14 + hand / 2, 38.5f, hand - 6, Art.Ink.BROWN, .9f)
        shelf(c, art, s, x0 + 14 + hand + (room - 14 - hand) / 2, 30f)
        // As many rows as there are, with the chosen one among them.
        val from = maxOf(0, at / inRow - rows + 1) * inRow
        grid(c, art, things.drop(from), inRow, rows, x0, top + (foot - 3 - top - rows * size) / 2, size, sel.id, s.item)
        val passive = sel.id >= PASSIVE
        picking?.let { slot ->
            fun keep(label: Say, id: Int) = Doing(Texts(label)) {
                actions.keep(slot, id)
                show(Page.ITEMS)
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
        val middle = (WALL + left) / 2
        hall(c, art)
        art.halo(c, middle, base * .5f, left * 1.25f, base * 1.05f)
        val look = Look.entries.getOrElse(actions.look) { Look.STANDING }
        val floor = base - 24
        val picture = if (Drawn.ark) art.looks.getOrNull(look.ordinal) else pictures.hero.takeIf { !pictures.walks }
        if (picture != null && Drawn.ark && look == Look.PORTRAIT) {
            // It is cut at its sides: in a frame.
            val k = minOf((left - WALL - 16) / picture.width, (floor - 34) / picture.height)
            val half = picture.width * k / 2
            val top = 26 + (floor - 26 - picture.height * k) / 2
            val end = top + picture.height * k
            art.cell(c, middle - half - 3, top - 3, middle + half + 3, end + 3)
            art.stage(c, middle - half, top, middle + half, end, middle, floorOf = end)
            art.whole(c, picture, middle - half, top, middle + half, end)
        } else if (picture != null) {
            val y = floor + 2
            val k = minOf((left - WALL - 6) / picture.width, (y - 30) / picture.height) * if (Drawn.ark) 1f else .8f
            art.shadow(c, middle, y - 6, left / 2)
            art.whole(c, picture, middle - picture.width * k / 2, y - picture.height * k, middle + picture.width * k / 2, y)
        }
        if (Drawn.ark) for (one in Look.entries) {
            val x = middle + (one.ordinal - (Look.entries.size - 1) / 2f) * 14 - 4
            if (one == look) art.gem(c, x - 1, base - 14) else art.fill(c, 0x90D0B080.toInt(), x + 2, base - 10, x + 5, base - 7)
        }
        stop(ARK, middle, base / 2)
        if (open && chosen[Page.GEAR] == ARK) art.edge(c, Art.GOLDS[2], WALL + 2, 26f, left - 3, base - 2)
        spot(0f, 24f, left, base) { nextLook() }

        art.sheet(c, left, 26f, w - WALL - 2, base - 1)
        val x0 = left + 12
        val x1 = w - 21
        fun right(text: String, y: Float, ink: Art.Ink = Art.Ink.BROWN) = art.text(c, text, x1 - art.width(text), y, ink)
        val gap = ((base - 26 - 178) / 6).coerceIn(0f, 24f)
        var y = 31f + gap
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
            art.cell(c, x0, y + 4.5f, x0 + 22, y + 26.5f)
            if (id != 0) art.icon(c, id, x0 + 1, y + 5.5f, 20f)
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
        hall(c, art)
        if (!s.box) return nothing(c, art, Say.NO_BOX)
        val weapons = s.page(1)
        val armour = s.page(2)
        val all = weapons + armour
        val sel = all.firstOrNull { it.id == chosen[Page.GEAR] } ?: all.firstOrNull { it.id == s.weapon } ?: all.firstOrNull()
            ?: return nothing(c, art, Say.NO_THINGS)
        chosen[Page.GEAR] = sel.id
        val left = sideOf
        val foot = footOf
        val x0 = WALL + 5
        val room = endOf - 3 - x0
        // As many in a row as leave room for all of them, and for what they add up to.
        val high = foot - 42 - 28
        fun rows(of: Int, columns: Int) = maxOf(1, (of + columns - 1) / columns)
        var columns = maxOf(6, (room / 34).toInt())
        while (columns < 12 && 34 + (rows(weapons.size, columns) + rows(armour.size, columns)) * room / columns > high) columns++
        val size = room / columns
        val more = if (34 + (rows(weapons.size, columns) + rows(armour.size, columns) + 2) * size <= high) 1 else 0
        fun shelf(title: Say, y: Float, all: List<State.Thing>, on: Int): Float {
            val wide = art.width(Texts(title)) * .85f + 12
            art.plate(c, x0 + 14, y, x0 + 14 + wide, y + 13)
            art.fitted(c, Texts(title), x0 + 14 + wide / 2, y - 1.5f, wide - 6, Art.Ink.BROWN, .85f)
            val many = rows(all.size, columns) + more
            grid(c, art, all, columns, many, x0, y + 15, size, sel.id, on)
            return y + 17 + many * size
        }
        shelf(Say.ARMOURS, shelf(Say.WEAPONS, 28f, weapons, s.weapon), armour, s.armour)
        art.cell(c, x0 + 14, foot - 38, x0 + room - 3, foot - 6)
        listOf(Say.ATTACK to 0, Say.STRENGTH to 2, Say.DEFENCE to 3, Say.LUCK to 4).forEachIndexed { i, (name, n) ->
            val step = (room - 21) / 2
            val x = x0 + 18 + i % 2 * step
            val y = foot - 38 + i / 2 * 14
            art.text(c, Texts(name), x, y)
            val value = "${if (n == 3) s.values[3] + s.values[1] else s.values[n]}"
            art.text(c, value, x + step - 6 - art.width(value), y, Art.Ink.GOLD)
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
        hall(c, art)
        val rows = base - 40
        val casket = art.casket.takeIf { Drawn.on }
        // The drawn one is seen whole, over the velvet; that of the game goes on under what is said below.
        val tall = casket?.let { 256f * it.height / it.width } ?: Art.VELVET
        val size = if (casket != null) minOf((base - 45 - 25) / tall, (w - 2 * WALL - 4) / 256) else art.velvetSize(w + 2 * side, rows)
        val top = if (casket != null) 25 + (base - 45 - 25 - tall * size) / 2 else 23 + (rows - Art.VELVET * size) / 2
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
        art.sheet(c, WALL + 2, base - 43, w - WALL - 2, base + 1)
        if (sel == null) {
            art.centred(c, Texts(if (s.box) Say.NO_MAGIC else Say.NO_BOX), w / 2, base - 29, Art.Ink.BROWN)
            return
        }
        chosen[Page.MAGIC] = sel.id
        val left = WALL + 20
        val x = art.text(c, sel.name, left, base - 38, Art.Ink.BROWN)
        art.text(c, "${sel.count}", x + 6, base - 38, Art.Ink.RED)
        art.text(c, art.lines(tale(sel.id).text, w - 2 * left).firstOrNull().orEmpty(), left, base - 21, Art.Ink.BROWN)
        val on = actions.spell == sel.id
        doings = listOf(doing(Say.CAST, Deed.CAST, sel.id), Doing(Texts(if (on) Say.ON_SPELL else Say.TO_SPELL)) {
            actions.spell = sel.id
            invalidate()
        })
        val end = w - left
        button(c, art, doings[0].label, end - 54, base - 38, end, base - 22, open && deedAt == 0, bright = true) { doings[0].act() }
        button(c, art, doings[1].label, end - 134, base - 38, end - 58, base - 22, open && deedAt == 1) { doings[1].act() }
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
        hall(c, art)
        art.parchment(c, WALL + 4, 27f, w - WALL - 4, base - 2)
        val step = Guide.now(s)
        val left = 30f
        val across = w - 2 * left
        val leaves = listOf(Doing(Texts(Say.NOW)) { leaf(0) }, Doing(Texts(Say.TOWNS)) { leaf(1) }, Doing(Texts(Say.SAYINGS)) { leaf(2) })
        fun leaves() {
            doings = doings + leaves
            leaves.forEachIndexed { i, d ->
                val id = doings.size - leaves.size + i
                val x = w / 2 - 132 + 88 * i
                stop(id, x + 44, 38f)
                art.plate(c, x + 2, 32f, x + 86, 48f, i == leaf, chosen = open && chosen[Page.GUIDE] == id)
                art.fitted(c, d.label, x + 44, 32f, 78f, Art.Ink.BROWN)
                spot(x, 24f, x + 88, 50f) { d.act() }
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
        var y = 54f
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
            button(c, art, d.label, x + 3, y, x + each - 3, y + 18, open && i == sel, bright = i == 0) {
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
            if (y + tall <= base - 12) {
                art.cell(c, left - 2, y, w - left + 2, y + tall)
                art.centred(c, if (telling) boss.name else Texts(Say.BOSS), w / 2, y + 3, Art.Ink.GOLD)
                lines.forEachIndexed { i, line -> art.centred(c, line, w / 2, y + 18 + 15 * i) }
                y += tall + 4
            }
        }
        // What will be lost, as many as fit: the newest first.
        for (warning in careful) {
            val lines = art.lines(warning.text, across - 14)
            val tall = 24f + 15 * lines.size
            if (y + tall > base - 12) break
            art.cell(c, left - 2, y, w - left + 2, y + tall)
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
        val from = 54f
        val to = base - 14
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
        val from = 54f
        val to = base - 14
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
        hall(c, art)
        art.parchment(c, WALL + 4, 27f, w - WALL - 4, base - 2)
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
            Doing(Texts(Say.SAVE_EXIT)) { actions.exit(save = true) },
            Doing(Texts(Say.EXIT_ONLY)) { actions.exit(save = false) },
            Doing(Texts(Say.RESTART), actions::restart),
        )
        doings = all
        val sel = chosen[Page.MORE] ?: 0
        val each = minOf(180f, (w - 70) / 2)
        val from = w / 2 - each - 1
        val tall = (((if (over) base - 16 else base - 40) - 38) / ((all.size + 1) / 2)).coerceAtMost(34f)
        all.forEachIndexed { i, d ->
            val x = from + i % 2 * (each + 2)
            val y = 38f + i / 2 * tall
            val end = if (i % 2 == 0 && i == all.lastIndex) w - from else x + each  // the last one, of both columns
            stop(i, (x + end) / 2, y + 10)
            button(c, art, d.label, x + 1, y, end - 1, y + tall - 4, open && i == sel, bright = true) {
                chosen[Page.MORE] = i
                d.act()
            }
        }
        if (over) return
        val bar = RectF(from + 1, base - 38, w - from - 1, base - 16)
        art.plate(c, bar.left, bar.top, bar.right, bar.bottom, holding, chosen = holding)
        art.fitted(c, Texts(Say.HOLD_REWIND), w / 2, bar.top + 3, bar.width() - 8, Art.Ink.BROWN)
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
            show(Page.ITEMS)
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

    /** A finger there moves the map or what is written. In pixels. Along the right side it never does: that is for the swipe. */
    fun drags(px: Float, py: Float): Boolean {
        if (width - px < SwipeTrack.EDGE * resources.displayMetrics.density) return false
        val x = (px - offsetX) / scale
        val y = (py - offsetY) / scale
        return !stepping && state.playing && (page == Page.MAP && mapSpot.contains(x, y) || page == Page.GUIDE && leaf != 0 && y > 48 && y < base)
    }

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
                onMap = page == Page.MAP && drags(event.x, event.y)
                scrolling = page == Page.GUIDE && drags(event.x, event.y)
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
        /** The walls of the box, at each side. */
        private const val WALL = 8f
        /** Of what is written beside the map. */
        private const val SMALL = .82f
        /** How tall the parchment of a thing is under its box. */
        private const val LOW = 150f
        /** The signs of the pages, in their order. */
        private val SIGNS = listOf("mapa", "objetos", "equipo", "magia", "guia", "mas")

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
