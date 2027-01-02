package com.lacajadeark

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.Canvas
import android.os.Looper
import android.view.MotionEvent
import android.view.View
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Assert.assertNull
import org.junit.Assume.assumeTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import java.io.File
import java.time.Duration

/**
 * Draws the screens as on the Thor, with what tools/taller/pictures.cpp has taken from a real game: ARK_PICTURES is
 * a folder with one folder for each moment, and ARK_SHOTS where the drawings go. Without them, only that nothing breaks.
 */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [34], qualifiers = "w310dp-h270dp-xxxhdpi")
class ScreensTest {
    private class Saved(private val dir: File) : Game {
        override fun text() = File(dir, "text").readText()
        override fun plan() = File(dir, "plan").takeIf { it.exists() }?.readText().orEmpty()
        override fun picture(name: String) = File(dir, name).takeIf { it.exists() }?.let { bitmapOf(it.readBytes()) }
        override fun describe(thing: Int) = File(dir, "tales").takeIf { it.exists() }?.readLines()?.getOrNull(thing).orEmpty()
    }

    internal object Quiet : PanelView.Actions {
        override fun quickSave() = Unit
        override fun quickLoad() = Unit
        override fun nextSpeed() = Unit
        override fun rewind(on: Boolean) = Unit
        override val speed = 1
        override var newcomer = false
        override val runs = true
        override var spell = 1
        override var look = 0
        override fun act(deed: Deed, thing: Int, then: (Answer) -> Unit) = then(Answer.DONE)
        val slots = intArrayOf(16, 19)
        val taken = ArrayList<Int>()
        override fun kept(slot: Int) = slots[slot]
        override fun keep(slot: Int, thing: Int) = slots.set(slot, thing)
        override fun take(slot: Int) {
            taken += slot
        }
        override fun openSave() = Unit
        override fun openLoad() = Unit
        override fun openOptions() = Unit
        override fun restart() = Unit
        override fun exit(save: Boolean) = Unit
        override fun closeMenu() = Unit
        override var asMade = false
        override fun swapVersion() {
            asMade = !asMade
        }
    }

    private val ours = HashMap<String, Bitmap?>()

    /** What is ours, as GameActivity gives it. */
    private fun Art.dress() {
        fun drawing(name: String) = ours.getOrPut(name) { listOfNotNull("src/main", "../privado".takeIf { System.getenv("ARK_BARE") == null }).firstNotNullOfOrNull { android.graphics.BitmapFactory.decodeFile("$it/assets/ark/$name") } }
        Drawn.bare = System.getenv("ARK_BARE") != null
        title = drawing("titulo.webp")
        studio = drawing("quintet.webp")
        backdrop = drawing("fondo.webp")
        vellum = drawing("pergamino.webp")
        casket = drawing("cofre.webp")
        fittings = { drawing("caja/$it.webp") }
        timber = drawing("madera.webp")
        dress(Lettering.entries.first { it.name == (System.getenv("ARK_LETTERS") ?: if (System.getenv("ARK_BARE") == null) "KRISTA" else "GRENZE") }, org.robolectric.RuntimeEnvironment.getApplication().assets)
        things = { id -> Drawn.thing(org.robolectric.RuntimeEnvironment.getApplication().assets, id) }
        looks = Look.entries.map { drawing(it.file) }
    }

    private val shots = System.getenv("ARK_SHOTS")?.let(::File)
    private val moments = System.getenv("ARK_PICTURES")?.let { File(it).listFiles()?.filter { d -> d.isDirectory } }.orEmpty().sorted()
    private val activity = Robolectric.buildActivity(Activity::class.java).setup().get()

    private fun shoot(view: View, w: Int, h: Int, name: String): Bitmap {
        view.measure(View.MeasureSpec.makeMeasureSpec(w, View.MeasureSpec.EXACTLY), View.MeasureSpec.makeMeasureSpec(h, View.MeasureSpec.EXACTLY))
        view.layout(0, 0, w, h)
        val picture = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        view.draw(Canvas(picture))
        shots?.let { dir -> File(dir, "$name.png").outputStream().use { picture.compress(Bitmap.CompressFormat.PNG, 100, it) } }
        return picture
    }

    private fun seen(view: View, w: Int, h: Int) = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888).also { view.draw(Canvas(it)) }

    private fun touch(view: View, x: Float, y: Float) {
        for (action in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP)) {
            view.dispatchTouchEvent(MotionEvent.obtain(0, 0, action, x * 4, y * 4, 0))
        }
    }

    /** The player with the furniture of the first moment and a cover, in all shapes. */
    @Test
    fun player() {
        val dir = moments.firstOrNull()
        val art = Art(dir?.let(::Saved), null, true).apply { refine(); dress() }
        val asked = ArrayList<String>()
        val sound = object : Sound {
            var now = IntArray(20)
            override fun play(song: Int, until: Int) { asked += "play $song"; now[0] = song }
            override fun hold(on: Boolean) { asked += "hold $on" }
            override fun until(ms: Int) = Unit
            override fun seek(ms: Int) { asked += "seek" }
            override fun sounding() = now
        }
        val cover = shots?.let { File(it.parentFile, "musica/cover").takeIf { f -> f.exists() }?.let { f -> bitmapOf(f.readBytes()) } }
        if (dir != null) for (t in Track.entries) for (title in listOf(t.es, t.en)) assertTrue("$title ${art.width(title)}", art.width(title) <= 146)
        var left = false
        for ((name, w, h) in listOf(Triple("thor", 1920, 1080), Triple("largo", 2400, 1080), Triple("abajo", 1240, 1080), Triple("4x3", 1440, 1080), Triple("mando", 2400, 1080))) {
            val box = Jukebox(sound, List(59) { "95000\t7000" }.joinToString("\n"))
            val view = PlayerView(activity, box, art, { _, then -> then(cover) }, { left = true })
            if (name == "mando") view.aside = { 500f }
            view.move(12)
            view.activate()
            for (i in 0 until 8) sound.now[4 + i] = listOf(120, 90, 60, 20, 0, 75, 110, 40)[i]
            sound.now[1] = 47_000
            repeat(3) { view.tick() }
            shoot(view, w, h, "musica-$name")
            asked.clear()
            // Each button once, and a pull of the bar.
            fun press(x: Float, y: Float) = touch(view, x * view.scale / 4, y * view.scale / 4)
            fun press(part: PlayerView.Part) = view.parts.getValue(part).let { press(it.centerX(), it.centerY()) }
            press(PlayerView.Part.PLAY)
            press(PlayerView.Part.NEXT)
            press(PlayerView.Part.PREVIOUS)
            press(view.bar.centerX(), view.bar.centerY())
            assertEquals(listOf("hold true", "play ${Track.entries[13].number}", "play ${Track.entries[12].number}"), asked.take(3))
            assertEquals("seek", asked.last())
            press(PlayerView.Part.MIX)
            assertTrue(box.shuffle)
            press(PlayerView.Part.REPEAT)
            assertEquals(Repeat.ONE, box.repeat)
            press(PlayerView.Part.BACK)
            assertTrue(left)
            left = false
            // And small, under something else.
            shoot(MusicBar(activity, box, art, {}, {}).apply { aside = view.aside }, w, Math.round(MusicBar.TALL * minOf(h / 270f, w / 330f)), "barra-$name")
        }
    }

    @Test
    fun panel() {
        assumeTrue(moments.isNotEmpty())
        for (moment in moments) {
            val game = Saved(moment)
            Texts.language = State.of(game.text()).language
            val view = PanelView(activity, game, { File(activity.cacheDir, "$it.png") }, Quiet)
            view.art = Art(game, null, Texts.language == "es").apply { refine(); dress() }
            activity.setContentView(view)
            view.start()
            Thread.sleep(700)  // the plan is painted meanwhile
            // Ark is taken when he has been still for two looks.
            Thread.getAllStackTraces().keys.filterIsInstance<android.os.HandlerThread>().forEach { shadowOf(it.looper ?: return@forEach).idleFor(java.time.Duration.ofMillis(300)) }
            shadowOf(Looper.getMainLooper()).idle()
            val pages = if (moment.name.startsWith("full")) listOf("mapa", "objetos", "equipo", "magia", "guia", "mas") else listOf("mapa")
            pages.forEachIndexed { i, page ->
                shoot(view, 1240, 1080, "${moment.name}-$page")
                touch(view, 310f / 6 * (i + 1.5f), 240f)
            }
            if (pages.size == 1) {
                touch(view, 31f, 240f)
                shoot(view, 1240, 1080, "x")
                touch(view, 100f, 120f)
                shoot(view, 1240, 1080, "${moment.name}-ancho")
            }
            if (pages.size > 1) {
                // With the pad, over the game.
                view.over = true
                view.open = true
                for ((i, page) in PanelView.Page.entries.withIndex()) {
                    view.show(page)
                    shoot(view, 1920, 1080, "x")
                    repeat(i) { view.move(1, 0) }
                    if (page != PanelView.Page.MORE) view.activate() else view.move(0, 1)
                    if (page == PanelView.Page.ITEMS) view.move(0, 1)
                    shoot(view, 1920, 1080, "encima-${page.name.lowercase()}")
                    if (page == PanelView.Page.ITEMS) view.say(Texts(Say.USELESS))
                }
            }
            view.stop()
        }
    }

    /** In the world, the needle and the star say where the first tower is: to the south-west of Crysta. */
    @Test
    fun compass() {
        val moment = moments.firstOrNull { it.name == "023" }
        assumeTrue(moment != null)
        val flags = IntArray(256).also { for (n in listOf(0x26, 0x28, 0x292, 0x22, 0x21)) it[n / 4] = it[n / 4] or (1 shl n % 4) }.joinToString("") { it.toString(16) }
        val saved = Saved(moment!!)
        val told = saved.text().lines().joinToString("\n") { line ->
            if (line.startsWith("s\t")) (line.split('\t').take(12) + listOf("1", "0", "0", "0")).joinToString("\t")
            else if (line.startsWith("m\t")) line.split('\t').let { it.take(4) + listOf("${32 * 16 + 8}", "${31 * 16 + 8}") + it.drop(6) }.joinToString("\t") else line
        } + "\nf\t$flags"
        val view = PanelView(activity, object : Game by saved {
            override fun text() = told
            override fun picture(name: String) = saved.picture(name) ?: if (name == "hero") Saved(File(moment.parentFile, "full")).picture(name) else null
        }, { File(activity.cacheDir, "$it.png") }, Quiet)
        Texts.language = "es"
        view.art = Art(saved, null, true).apply { refine(); dress() }
        activity.setContentView(view)
        view.start()
        Thread.sleep(700)
        shadowOf(Looper.getMainLooper()).idle()
        shoot(view, 1240, 1080, "brujula")
        assertEquals(-133.5f, view.toward(), 1f)
        view.stop()
    }

    /** A touch takes the thing of a slot to the button X; one that stays chooses which it is. */
    @Test
    fun shelf() {
        val moment = moments.firstOrNull { it.name.startsWith("full") }
        assumeTrue(moment != null)
        val game = Saved(moment!!)
        Texts.language = "es"
        val view = PanelView(activity, game, { File(activity.cacheDir, "$it.png") }, Quiet)
        view.art = Art(game, null, true).apply { refine(); dress() }
        activity.setContentView(view)
        view.start()
        Thread.sleep(700)
        shadowOf(Looper.getMainLooper()).idle()
        view.show(PanelView.Page.ITEMS)
        shoot(view, 1240, 1080, "x")
        touch(view, 94f, 48f)
        touch(view, 168f, 48f)
        assertEquals(listOf(0, 1), Quiet.taken)
        view.dispatchTouchEvent(MotionEvent.obtain(0, 0, MotionEvent.ACTION_DOWN, 168f * 4, 48f * 4, 0))
        shadowOf(Looper.getMainLooper()).idleFor(java.time.Duration.ofMillis(600))
        view.dispatchTouchEvent(MotionEvent.obtain(0, 600, MotionEvent.ACTION_UP, 168f * 4, 48f * 4, 0))
        assertEquals(2, Quiet.taken.size)
        shoot(view, 1240, 1080, "hueco-elegir")
        touch(view, 56f, 97f)  // the second of the bag
        shoot(view, 1240, 1080, "x")
        touch(view, 250f, 171f)
        assertEquals(17, Quiet.kept(1))
        shoot(view, 1240, 1080, "x")
        // The ball at the right corner: the game as it was, and back.
        touch(view, view.width / 4f - 10, 10f)
        assertTrue(Quiet.asMade)
        shoot(view, 1240, 1080, "versiones")
        touch(view, view.width / 4f - 10, 10f)
        assertFalse(Quiet.asMade)
        touch(view, w0(view), 10f)
        shoot(view, 1240, 1080, "hueco-rocas")
        Quiet.keep(1, 0)
        shoot(view, 1240, 1080, "hueco-vacio")
        Quiet.keep(1, 19)
        view.stop()
    }

    /** The sheet of Ark with each of his drawings, what has been said, and somebody to fight; in all shapes. */
    @Test
    fun sheet() {
        val moment = moments.firstOrNull { it.name.startsWith("full") }
        assumeTrue(moment != null)
        val told = moment!!.resolve("text").readText().lines().filterNot { it.startsWith("h\t") || it.startsWith("e\t") }.joinToString("\n")
        for (language in listOf("es", "en")) {
            Texts.language = language
            var foe = 76
            var heard = "10\tKrista\tNaomi\tBuenos días, Ark. ¿Has dormido bien?\n10\tKrista\t\tLa puerta azul está cerrada.\n" +
                (1..30).joinToString("") { "11\tEl anciano\tAnciano\tEsta es la frase $it, larga para que tenga que seguir en otra línea y se vea cómo queda.\n" }
            val game = object : Game by Saved(moment) {
                override fun text() = told.replace("l\tes", "l\t$language").replace("l\ten", "l\t$language") + "\nh\tArk\ne\t$foe\t31\t88\t12\t20\t30\n"
                override fun heard() = heard.also { heard = "" }
            }
            val log = Sayings(File(activity.cacheDir, "said-$language").also { it.delete() })
            for ((name, w, h) in listOf(Triple("thor", 1240, 1080), Triple("ancho", 1920, 1080), Triple("alto", 1080, 1920))) {
                val view = PanelView(activity, game, { File(activity.cacheDir, "$it.png") }, Quiet)
                view.art = Art(game, null, language == "es").apply { refine(); dress() }
                view.sayings = { log }
                activity.setContentView(view)
                view.start()
                fun wait() {
                    // The panel's thread asks again only when this clock moves.
                    repeat(2) {
                        shadowOf(Looper.getMainLooper()).idleFor(java.time.Duration.ofMillis(120))
                        Thread.sleep(150)
                    }
                    shadowOf(Looper.getMainLooper()).idle()
                }
                for (one in if (language == "es" && name == "thor") listOf(76, 98, 1, 90, 55) else listOf(76)) {
                    foe = one
                    wait()
                    shoot(view, w, h, "ficha-$language-$name-enemigo-$one")
                }
                view.show(PanelView.Page.GEAR)
                for (look in Look.entries) {
                    Quiet.look = look.ordinal
                    wait()
                    shoot(view, w, h, "ficha-$language-$name-${look.name.lowercase()}")
                }
                Quiet.look = 0
                view.open = true
                view.move(0, 1)
                view.activate()  // from the armour to what there is to wear
                shoot(view, w, h, "ficha-$language-$name-cambiar")
                assertTrue(view.back())
                shoot(view, w, h, "x")
                view.move(-1, 0)
                view.activate()
                assertEquals(1, Quiet.look)
                Quiet.look = 0
                assertEquals(false, view.back())
                view.show(PanelView.Page.GUIDE)
                shoot(view, w, h, "x")
                view.leaf(Say.TOWNS)
                shoot(view, w, h, "ficha-$language-$name-ciudades")
                view.move(0, 1)
                shoot(view, w, h, "x")
                view.leaf(Say.SAYINGS)
                shoot(view, w, h, "ficha-$language-$name-dialogos")
                view.move(0, -1)
                shoot(view, w, h, "ficha-$language-$name-dialogos-arriba")
                view.stop()
            }
            assertEquals(32, log.lines().size)
        }
    }

    /** Where the magic rocks are told, at the left of the gems. */
    private fun w0(view: View) = view.width / 4f - 88

    /** With the pad: up to the leaves, to the first of them, and along. */
    private fun PanelView.leaf(which: Say) {
        repeat(3) { move(0, -1) }
        repeat(3) { move(-1, 0) }
        repeat(3) { if (standing != Texts(which)) move(1, 0) }
        assertEquals(Texts(which), standing)
        activate()
    }

    /** Every hint of the guide is read whole, also the longest, with what it warns of. */
    @Test
    fun guide() {
        val moment = moments.firstOrNull { it.name.startsWith("full") }
        assumeTrue(moment != null)
        val told = moment!!.resolve("text").readText().lines().filterNot { it.startsWith("f\t") }.joinToString("\n")
        for (language in listOf("es", "en")) {
            Texts.language = language
            for ((name, flags) in listOf("lana" to listOf(0x26), "agujero" to listOf(0x74), "selva" to listOf(0x15E), "norfesta" to listOf(0x72, 0x202), "mary" to listOf(0x72), "piedras" to listOf(0xB8, 0x17F),
                "ciudades" to listOf(0x72, 0x78, 0x163, 0xAD, 0x9C, 0xB5, 0x0D9, 0x9D, 0x404, 0xEB, 0x210, 0x40F))) {
                val digits = IntArray(384)
                for (n in flags) digits[n / 4] = digits[n / 4] or (1 shl n % 4)
                val game = object : Game by Saved(moment) {
                    override fun about(name: String) = if (name.startsWith("monster:")) "26\t391\t1\t1" else ""
                    override fun text() = told.replace("l\tes", "l\t$language").replace("l\ten", "l\t$language") + "\nf\t" + digits.joinToString("") { it.toString(16) } + "\n"
                }
                val view = PanelView(activity, game, { File(activity.cacheDir, "$it.png") }, Quiet)
                view.art = Art(game, null, language == "es").apply { refine(); dress() }
                activity.setContentView(view)
                view.start()
                Thread.sleep(300)
                shadowOf(Looper.getMainLooper()).idle()
                view.show(PanelView.Page.GUIDE)
                shoot(view, 1240, 1080, "guia-$language-$name")
                view.activate()
                shoot(view, 1240, 1080, "guia-$language-$name-mas")
                if (name == "ciudades") {
                    Quiet.newcomer = true
                    var card = 0
                    while (Quiet.newcomer) {
                        shoot(view, 1240, 1080, "primeros-$language-$card")
                        assertTrue(card++ < 6)
                        view.activate()
                    }
                    shoot(view, 1240, 1080, "x")
                    view.leaf(Say.TOWNS)
                    for (n in 0..5) {
                        shoot(view, 1240, 1080, "ciudades-$language-$n")
                        repeat(5) { view.move(0, 1) }
                    }
                }
                view.stop()
            }
        }
    }

    /** Other lower screens than the Thor's, and the menu over the game: every point of them is painted, to the edges. */
    @Test
    fun everyShape() {
        val moment = moments.firstOrNull { it.name.startsWith("full") }
        assumeTrue(moment != null)
        val game = Saved(moment!!)
        Texts.language = State.of(game.text()).language
        for ((w, h, over) in listOf(Triple(1240, 1080, false), Triple(1080, 1080, false), Triple(1920, 1080, false), Triple(1080, 1920, false), Triple(1280, 960, true), Triple(1920, 1080, true), Triple(2400, 1080, true))) {
            val view = PanelView(activity, game, { File(activity.cacheDir, "$it.png") }, Quiet)
            view.art = Art(game, null, Texts.language == "es").apply { refine(); dress() }
            view.over = over
            view.open = over
            activity.setContentView(view)
            view.start()
            Thread.sleep(500)
            shadowOf(Looper.getMainLooper()).idle()
            for (page in PanelView.Page.entries) {
                view.show(page)
                val shot = shoot(view, w, h, "forma-${w}x$h${if (over) "-encima" else ""}-${page.name.lowercase()}")
                // No band at any side: what is behind the page is not seen.
                for (x in listOf(0, w - 1)) assertTrue("$w x $h $page", (h / 8 until h * 3 / 4).none { shot.getPixel(x, it) == Art.rgb(16, 16, 22) })
            }
            view.stop()
        }
    }

    @Test
    fun planAsItIsSaid() {
        assertNull(Plan.of(""))
        val p = Plan.of("p\t0\t0\tTorre 1\nr\t257\t4\t6\t3\t2\t10\t20\t1\t111011\nc\t11\t20\t1\nk\t1.5\t2\t3\t4\t1\nd\t10.5\t20\t\nr\t1\t0\t0\t2\t2\t0\t0\t0\t1\n")!!
        assertEquals(1, p.rooms.size)  // the second one says less than it is
        assertEquals("Torre 1" to Plan.Chest(11, 20, true), p.name to p.chests.single())
        // Column 5, row 6 of the map 257, that starts at (4, 6) and is drawn at (10, 20).
        assertEquals(11.5f to 20.5f, p.spot(257, 88, 104))
        assertTrue(p.links.single().unknown && !p.town)
    }

    @Test
    fun touchPad() {
        assumeTrue(moments.isNotEmpty())
        val pad = TouchPad(activity, { _, _ -> }, {}).apply { art = Art(Saved(moments[0]), null, true).apply { refine(); dress() } }
        shoot(pad, 1920, 1080, "mando-sin-nada")
        // Without spells nor another weapon their buttons are not there, and a touch does not find them.
        for (b in listOf(Button.SPELL, Button.WEAPON)) pad.layout.keys.first { it.button == b }.let {
            assertEquals(b, pad.layout.at(it.x, it.y))
            org.junit.Assert.assertNull(pad.layout.at(it.x, it.y, pad.idle))
        }
        pad.idle = emptySet()
        shoot(pad, 1920, 1080, "mando")
        val (x, y) = pad.layout.restX to pad.layout.restY
        pad.dispatchTouchEvent(MotionEvent.obtain(0, 0, MotionEvent.ACTION_DOWN, x, y - 120, 0))
        shoot(pad, 1920, 1080, "mando-arriba")
        pad.dispatchTouchEvent(MotionEvent.obtain(0, 9, MotionEvent.ACTION_MOVE, x + 100, y - 100, 0))
        shoot(pad, 1920, 1080, "mando-tocado")
        pad.release()
        // While its looks are chosen, at the sides of the list.
        val drawn = pad.art!!
        for ((shape, w, h) in listOf(Triple("169", 1920, 1080), Triple("209", 2400, 1080), Triple("43", 1440, 1080))) for ((name, look) in listOf("normal" to PadLook(), "mayor" to PadLook(140, 120, 60, 100, 100))) {
            val one = TouchPad(activity, { _, _ -> }, {}).apply { art = drawn; inMenu = true; onTrial = true; this.look = look }
            val menu = MenuView(activity).apply { art = drawn; start = true; onPlace = { one.covered = it } }
            val all = android.widget.FrameLayout(activity).apply { addView(menu); addView(one) }
            menu.open(MenuView.Page("") { emptyList() })
            menu.open(MenuView.Page(Texts(Say.TOUCH), pad = true) {
                listOf(Say.TOUCH_WHEN to Say.AUTOMATIC).map { MenuView.Row(Texts(it.first), Texts(it.second)) } +
                    listOf(Say.TOUCH_CROSS, Say.TOUCH_SIZE, Say.TOUCH_SOLID, Say.TOUCH_HIGH, Say.TOUCH_INSIDE).mapIndexed { i, it -> PadLook.PLACE[i * 5].let { now -> MenuView.Row(Texts(it), "$now %", slide = MenuView.Slide(PadLook.PLACE, now) {}) } } +
                    listOf(MenuView.Row(Texts(Say.TOUCH_BUZZ), Texts(Say.ON)), MenuView.Row(Texts(Say.TOUCH_FIRST)), MenuView.Row(Texts(Say.ACCEPT), button = true))
            })
            shoot(all, w, h, "mando-opciones-$shape-$name")
        }
    }

    /** The menu before the game with the buttons on the screen: they go at the sides of the list, not over it. */
    @Test
    fun padInTheMenu() {
        assumeTrue(moments.isNotEmpty())
        val game = Saved(moments[0])
        for ((shape, w, h) in listOf(Triple("169", 1920, 1080), Triple("209", 2400, 1080), Triple("43", 1440, 1080))) for (size in listOf(80, 100, 120)) {
            val drawn = Art(game, null, true).apply { refine(); dress() }
            val pad = TouchPad(activity, { _, _ -> }, {}).apply { art = drawn; inMenu = true; look = PadLook(keys = size) }
            val menu = MenuView(activity).apply { art = drawn; start = true; aside = { pad.layout.side } }
            val border = BorderView(activity).apply { art = drawn; roomy = true; border = Border.TREE }
            val all = android.widget.FrameLayout(activity).apply { addView(border); addView(menu); addView(pad) }
            menu.open(MenuView.Page("") { listOf(Say.CONTINUE, Say.START, Say.LOAD, Say.OPTIONS, Say.EXIT).map { MenuView.Row(Texts(it)) } })
            shoot(all, w, h, "previo-$shape-$size")
            menu.only(MenuView.Page(Texts(Say.LOAD)) { Slot.entries.map { MenuView.Row(it.title, "30/12/26 18:42", picture = { game.picture("box") }) } })
            shoot(all, w, h, "previo-cargar-$shape-$size")
            menu.only(MenuView.Page(Texts(Say.BORDER), clear = true) { Border.entries.map { MenuView.Row(Texts(it.title)) } })
            shoot(all, w, h, "previo-marcos-$shape-$size")
        }
    }

    @Test
    fun withoutGame() {
        val letters = android.graphics.Typeface.createFromAsset(activity.assets, "PixelifySans.ttf")
        assertNotNull(letters)
        val menu = MenuView(activity).apply { art = Art(null, letters, true); start = true }
        menu.open(MenuView.Page("", "${Texts(Say.WELCOME)} ${Texts(Say.WELCOME_2)}") { listOf(MenuView.Row(Texts(Say.PICK)), MenuView.Row(Texts(Say.EXIT))) })
        shoot(menu, 1920, 1080, "menu-sin-juego")
        val panel = PanelView(activity, object : Game {
            override fun text() = ""
            override fun picture(name: String): Bitmap? = null
            override fun describe(thing: Int) = ""
        }, { File(activity.cacheDir, "none") }, Quiet)
        panel.art = Art(null, letters, true)
        shoot(panel, 1240, 1080, "panel-sin-juego")
    }

    /** Whatever the letters, nothing takes more than with those of the game, nor gets much smaller than them. */
    @Test
    fun everyLettering() {
        assumeTrue(moments.isNotEmpty())
        val art = Art(Saved(moments[0]), null, true)
        for (language in listOf("es", "en")) {
            Texts.language = language
            for (type in Lettering.entries.drop(1)) for (say in Say.entries) {
                val text = Texts(say)
                art.dress(Lettering.AS_MADE, activity.assets)
                val most = art.width(text)
                art.dress(type, activity.assets)
                assertTrue("$type $say", art.width(text) <= most)
                assertTrue("$type $say is squeezed", art.other!!.measureText(text) <= most * 1.45f)
            }
        }
        // A value never reaches its label, with the widest letters.
        art.dress(Lettering.AS_MADE, activity.assets)
        for (language in listOf("es", "en")) {
            Texts.language = language
            val rows = Filter.entries.map { Say.FILTER to it.title } + (Say.FILTER to Say.PIC_DARK) + PadWhen.entries.map { Say.TOUCH_WHEN to it.title } +
                Border.entries.map { Say.BORDER to it.title } +
                listOf(Say.STYLE to Say.STYLE_NEW, Say.STYLE to Say.STYLE_OLD, Say.SHAPE to Say.WIDE, Say.SHAPE to Say.NARROW, Say.CLIMB to Say.CLIMB_EVEN)
            for ((label, value) in rows) assertTrue("$label $value", art.width(Texts(label)) + 8 + art.width(Texts(value)) <= 224)
        }
        for (type in Lettering.entries.drop(1)) {
            art.dress(type, activity.assets)
            val x = android.graphics.Rect().also { art.other!!.getTextBounds("x", 0, 1, it) }
            println("$type: ${art.other!!.textSize} ${x.height()}")
            assertTrue("$type is small", art.other!!.textSize > 9)
        }
        Texts.language = "es"
    }

    @Test
    fun menus() {
        assumeTrue(moments.isNotEmpty())
        val game = Saved(moments[0])
        for (language in listOf("es", "en")) {
            Texts.language = language
            val art = Art(game, null, language == "es").apply { refine(); dress() }
            val menu = MenuView(activity).apply { this.art = art; start = true }
            menu.open(MenuView.Page("") { listOf(Say.CONTINUE, Say.START, Say.LOAD, Say.OPTIONS, Say.EXIT).map { MenuView.Row(Texts(it)) } })
            shoot(menu, 1920, 1080, "menu-inicio-$language")
            menu.start = false
            menu.only(MenuView.Page(Texts(Say.OPTIONS)) {
                listOf(
                    MenuView.Row(Texts(Say.LANGUAGE), "Español"), MenuView.Row(Texts(Say.FILTER), "${Texts(Say.PIC_LIGHT)} (${Texts(Say.SIMPLER)})"), MenuView.Row(Texts(Say.BORDER), Texts(Say.HALL)),
                    MenuView.Row(Texts(Say.BUTTONS)), MenuView.Row(Texts(Say.AUTOSAVE), Texts(Say.ON)), MenuView.Row(Texts(Say.FAST_SOUND), Texts(Say.OFF)),
                    MenuView.Row(Texts(Say.SAVE_FILE)), MenuView.Row(Texts(Say.ABOUT)),
                )
            })
            menu.move(2)
            shoot(menu, 1920, 1080, "menu-opciones-$language")
            menu.only(MenuView.Page(Texts(Say.LOAD)) {
                Slot.entries.map { MenuView.Row(it.title, "30/12/26 18:42", picture = { game.picture("box") }) }
            })
            menu.only(MenuView.Page(Texts(Say.BORDER), clear = true) { Border.entries.map { MenuView.Row(Texts(it.title), if (it == Border.CASTLE) Texts(Say.WORN) else if (it.drawn == null) Texts(Say.SIMPLE) else null) } })
            menu.move(10)
            shoot(menu, 1920, 1080, "menu-marcos-$language")
            menu.only(MenuView.Page(Texts(Say.TRICKS), Texts(Say.TRICKS_WHAT)) {
                listOf(MenuView.Row(Texts(Say.CLIMB), Texts(Say.CLIMB_EVEN)), MenuView.Row(Texts(Say.EASE_RUN), Texts(Say.ON)), MenuView.Row(Texts(Say.RECAP), Texts(Say.ON))) +
                    Ease.TRICKS.map { MenuView.Row(Texts(it.title), Texts(Say.OFF)) }
            })
            shoot(menu, 1920, 1080, "menu-trucos-$language")
            menu.back()
            menu.open(MenuView.Page(Texts(Say.entries.filter { it.name in listOf("CLOUD_OFFER", "CLOUD_BOTH", "CLOUD_BEFORE", "CLOUD_BACK", "SURE_LOAD", "IMPORT_SURE", "SAVE_FILE") }.maxBy { Texts(it).length }), "") { listOf(MenuView.Row(Texts(Say.YES)), MenuView.Row(Texts(Say.ACCEPT))) })
            shoot(menu, 1920, 1080, "menu-largo-$language")
            for ((i, look) in listOf(Triple(WindowColor.PAPER, Writing.SKY, Lettering.LEXEND), Triple(WindowColor.WINE, Writing.AS_MADE, Lettering.AS_MADE), Triple(WindowColor.BLACK, Writing.GOLD, Lettering.DYSLEXIC), Triple(WindowColor.AS_MADE, Writing.AS_MADE, Lettering.KRISTA)).withIndex()) {
                val sample = Lettering.sample(activity.assets, look.first, look.second, look.third, art::sample)
                menu.only(MenuView.Page(Texts(Say.TALKS)) {
                    listOf(
                        MenuView.Row(Texts(Say.TYPE), look.third.title, picture = { sample }), MenuView.Row(Texts(Say.LETTERS), Texts(Say.LETTERS_SMALL), picture = { sample }),
                        MenuView.Row(Texts(Say.INK), Texts(look.second.title), picture = { sample }), MenuView.Row(Texts(Say.WINDOW), Texts(look.first.title), picture = { sample }),
                    )
                })
                shoot(menu, 1920, 1080, "menu-dialogos-$i-$language")
            }
            for (type in Lettering.entries.drop(1)) {
                val (much, wide) = type.face(activity.assets, language == "es")
                assertEquals(128 * Lettering.W * Lettering.H, much.size)
                for (n in 0 until 128) {
                    val row = { y: Int -> (0 until Lettering.W).any { much[(n * Lettering.H + y) * Lettering.W + it] != 0.toByte() } }
                    val column = { x: Int -> (0 until Lettering.H).any { much[(n * Lettering.H + it) * Lettering.W + x] != 0.toByte() } }
                    val letter = Art.letter(n, language == "es")
                    assertFalse("$type $letter is cut", row(0) || row(Lettering.H - 1) || column(0) || column(Lettering.W - 1))
                    if (letter.isNotBlank()) assertTrue("$type $letter", (0 until Lettering.H).any(row) && wide[n] > 0)
                }
            }
            val trophies = Trophies.read("1\t5\tCurious Boy\tOpen the blue door in the Elder's house\n0\t10\tWithout a scratch\tBeat a boss without being hit & with the “first” spear; it's not easy at all, and this goes on for a while so that it takes three lines\n0\t25\tThe End\tFinish the game")
            menu.only(MenuView.Page("${Texts(Say.TROPHIES)} 1/3", tell = { "${menu.art?.plain(trophies[it].what)} (${trophies[it].points} ${Texts(Say.TROPHY_POINTS)})" }) {
                trophies.map { MenuView.Row(menu.art!!.plain(it.title), done = it.won) }
            })
            menu.move(1)
            shoot(menu, 1920, 1080, "menu-logros-$language")
            menu.only(MenuView.Page(Texts(Say.TROPHIES), Texts(Say.TROPHIES_WHAT)) { listOf(MenuView.Row(Texts(Say.TROPHY_ENTER)), MenuView.Row(Texts(Say.TROPHY_JOIN))) })
            shoot(menu, 1920, 1080, "menu-cuenta-$language")
            menu.only(MenuView.Page(Texts(Say.BEGIN), Texts(Say.BEGIN_WHAT)) { listOf(MenuView.Row(Texts(Say.BEGIN_NEW)), MenuView.Row(Texts(Say.BEGIN_OLD))) })
            shoot(menu, 1920, 1080, "menu-empezar-$language")
            val last = Recap("Loira", 18, Guide.steps[40].hint, 0).text(listOf(Sayings.Line("", "Rey", "Quien devuelva la voz a mi hija tendrá lo que me pida, aunque sea la mitad de este reino y las llaves del castillo.")))
            menu.only(MenuView.Page(Texts(Say.RECAP_TITLE), last) { listOf(MenuView.Row(Texts(Say.GO_ON))) })
            shoot(menu, 1920, 1080, "menu-recordar-$language")
            menu.only(MenuView.Page("${Texts(Say.NEWS)} 0.17.1", Texts(Say.NEWS_NOW)) { listOf(MenuView.Row(Texts(Say.GOT_IT))) })
            shoot(menu, 1920, 1080, "menu-novedades-$language")
            // A note longer than the parchment: with the finger, or with the pad before the rows. It never takes their place.
            var chosen = 0
            menu.only(MenuView.Page(Texts(Say.NEWS), List(6) { Texts(Say.NEWS_NOW) }.joinToString(" ")) { listOf(MenuView.Row(Texts(Say.GOT_IT)) { chosen++ }, MenuView.Row(Texts(Say.EXIT))) })
            shoot(menu, 1920, 1080, "menu-largo-0-$language")
            val still = seen(menu, 1920, 1080)
            fun drag(from: Float, to: Float) {
                for ((action, y) in listOf(MotionEvent.ACTION_DOWN to from, MotionEvent.ACTION_MOVE to (from + to) / 2, MotionEvent.ACTION_MOVE to to, MotionEvent.ACTION_UP to to)) menu.dispatchTouchEvent(MotionEvent.obtain(0, 0, action, 960f, y * 4, 0))
            }
            drag(150f, 100f)
            shoot(menu, 1920, 1080, "menu-largo-1-$language")
            assertFalse(still.sameAs(seen(menu, 1920, 1080)))
            repeat(9) { drag(170f, 60f); seen(menu, 1920, 1080) }
            val end = seen(menu, 1920, 1080)
            shoot(menu, 1920, 1080, "menu-largo-2-$language")
            drag(170f, 60f)
            assertTrue(end.sameAs(seen(menu, 1920, 1080)))
            var presses = 0
            while (!still.sameAs(seen(menu, 1920, 1080)) && presses < 60) menu.move(-1).also { presses++ }
            assertTrue("$presses", presses in 2..59)
            assertEquals(0, chosen)
            menu.activate()
            assertEquals(1, chosen)
            menu.only(MenuView.Page(Texts(Say.LOAD)) {
                Slot.entries.map { MenuView.Row(it.title, "30/12/26 18:42", picture = { game.picture("box") }) }
            })
            menu.say("${Texts(Say.SAVED)}: ${Slot.QUICK.title}")
            shoot(menu, 1920, 1080, "menu-cargar-$language")
            menu.only(MenuView.Page(Texts(Say.SURE_LOAD), "Crysta · 30/12/26 18:42\n${Texts(Say.SURE_LOAD_NOTE)}") {
                listOf(Say.NO, Say.YES_LOAD).map { MenuView.Row(Texts(it), picture = { game.picture("box") }) }
            })
            shoot(menu, 1920, 1080, "menu-volver-$language")
        }
        val art = Art(game, null, true).apply { refine(); dress() }
        for (b in Border.entries) {
            val view = BorderView(activity).apply { this.art = art; border = b }
            if (b.scene != null) assertNotNull(b.name, art.load(b.picture!!))
            repeat(10) {
                Thread.sleep(15)
                shadowOf(Looper.getMainLooper()).idle()
            }
            // Over the scenes of 16:9 there is only border where the screen is even wider.
            view.roomy = true
            view.wide = true
            fun drawn(w: Int, x: Int): Boolean {
                view.measure(View.MeasureSpec.makeMeasureSpec(w, View.MeasureSpec.EXACTLY), View.MeasureSpec.makeMeasureSpec(1080, View.MeasureSpec.EXACTLY))
                view.layout(0, 0, w, 1080)
                val dots = Bitmap.createBitmap(w, 1080, Bitmap.Config.ARGB_8888).also { view.draw(Canvas(it)) }
                return android.graphics.Color.alpha(dots.getPixel(x, 500)) != 0
            }
            assertEquals(listOf(false, true, false), listOf(drawn(1920, 2), drawn(2400, 100), drawn(2400, 300)))
            view.wide = false
            assertEquals(listOf(true, false, true), listOf(drawn(1920, 2), drawn(1920, 960), drawn(2400, 300)))
            shoot(view, 1920, 1080, "marco-${b.name.lowercase()}")
            shoot(view, 2400, 1080, "marco-ancho-${b.name.lowercase()}")
        }
        shadowOf(Looper.getMainLooper()).idleFor(Duration.ofSeconds(3))
    }
}
