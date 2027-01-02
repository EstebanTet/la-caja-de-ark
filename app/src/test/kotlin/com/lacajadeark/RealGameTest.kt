package com.lacajadeark

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.SurfaceTexture
import android.os.Looper
import android.view.Surface
import android.view.View
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import java.io.File

/**
 * The real emulator (tools/taller/ordenador) with a real copy of the game: ARK_REAL is a folder with es.sfc, en.sfc and
 * village.st, a state of the Spanish one in Ark's house. To be run alone: --tests '*RealGameTest'.
 */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [34], qualifiers = "w310dp-h270dp-xxxhdpi")
class RealGameTest {
    private val real = System.getenv("ARK_REAL")?.let(::File)

    private fun until(what: String, done: () -> Boolean) {
        val end = System.currentTimeMillis() + 15000
        while (!done()) {
            assertTrue(what, System.currentTimeMillis() < end)
            Thread.sleep(10)
        }
    }

    private fun save(picture: Bitmap?, name: String) = System.getenv("ARK_SHOTS")?.let { dir ->
        File(dir, name).outputStream().use { picture!!.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }

    /** Every piece of the museum has its picture and its movements, and what is told of it fits, in both languages and all shapes. */
    private fun Art.dress() {
        fun drawing(name: String) = listOfNotNull("src/main", "../privado".takeIf { System.getenv("ARK_BARE") == null }).firstNotNullOfOrNull { android.graphics.BitmapFactory.decodeFile("$it/assets/ark/$name") }
        dress(if (System.getenv("ARK_BARE") == null) Lettering.KRISTA else Lettering.GRENZE, org.robolectric.RuntimeEnvironment.getApplication().assets)
        title = drawing("titulo.webp")
        studio = drawing("quintet.webp")
        vellum = drawing("pergamino.webp")
        casket = drawing("cofre.webp")
        fittings = { drawing("caja/$it.webp") }
        timber = drawing("madera.webp")
    }

    @Test
    fun museum() {
        assumeTrue(real != null)
        val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
        val all = Travels(File(activity.cacheDir, "all").apply { writeText("f".repeat(288)) })
        val some = Travels(File(activity.cacheDir, "some")).apply { note(0x115, "2".repeat(8) + "f".repeat(30)) }
        var fine = false
        var music = 0
        val game = object : Game by Core {
            override fun large(name: String, times: Int) = if (fine) Core.large(name, times) else null
        }
        for (language in listOf("en", "es")) {
            assertEquals(language, Core.look(File(real, "$language.sfc").path))
            Texts.language = language
            val art = Art(Core, null, language == "es").apply { dress() }
            val began = System.nanoTime()
            val took = HashMap<String, Long>()
            for (text in Guide.all + Towns.texts + Say.entries.filter { it.name.startsWith("LETTERS") || it.name.startsWith("CLIMB") }.map { Texts(it) }) for (c in text) assertTrue("$c in $text", c == ' ' || art.has(c))
            for (step in Guide.steps) assertTrue(step.more, art.lines(step.hint, 250f).size <= 3 && art.lines(step.more, 250f).size <= 8)
            for (warning in Guide.allWarnings) assertTrue(warning.text, art.lines(warning.text, 236f).size <= 5)
            for (hall in Hall.entries) for (p in hall.pieces) {
                for (c in p.name + p.text) assertTrue("$c in ${p.name}", c == ' ' || art.has(c))
                assertNotNull(p.name, Core.picture(p.picture))
                for (set in p.sets) Movement.of(set, Core.about("actor:$set")).let { list ->
                    assertTrue("${p.name} $set", list.isNotEmpty())
                    for (m in list) for (i in m.times.indices) assertNotNull("${p.name} ${m.picture(i)}", Core.picture(m.picture(i)))
                }
                if (p.sets.isNotEmpty()) took["movements"] = System.nanoTime() - began
                if (p.monster > 0) assertEquals(p.name, 4, Core.about("monster:${p.monster}").split('\t').size)
            }
            println("museum $language $took ${System.nanoTime() - began}")
            for ((name, w, h) in listOf(Triple("thor", 1920, 1080), Triple("largo", 2400, 1080), Triple("4x3", 1440, 1080), Triple("cuadrado", 1240, 1080), Triple("mando", 2400, 1080))) {
                fun shot(view: View, what: String) {
                    // Only the shape counts for what is not looked at.
                    val part = if (what == "x") 4 else 1
                    fun draw(): Bitmap {
                        view.measure(View.MeasureSpec.makeMeasureSpec(w / part, View.MeasureSpec.EXACTLY), View.MeasureSpec.makeMeasureSpec(h / part, View.MeasureSpec.EXACTLY))
                        view.layout(0, 0, w / part, h / part)
                        return Bitmap.createBitmap(w / part, h / part, Bitmap.Config.ARGB_8888).also { view.draw(Canvas(it)) }
                    }
                    draw()
                    repeat(4) { shadowOf(Looper.getMainLooper()).idle() }
                    val picture = draw()
                    if (what != "x") save(picture, "museo-$language-$name-$what.png")
                }
                for (seen in listOf(all, some)) {
                    if (name == "mando" || name == "4x3" || seen === some) if (language == "en") continue
                    val view = MuseumView(activity, art, game, seen, { it.run() }, { music++ }, {})
                    if (name == "mando") view.aside = { 500f * view.width / w }
                    activity.setContentView(view)
                    val how = if (seen === all) "todo" else "algo"
                    shot(view, "$how")
                    for (hall in Hall.entries) {
                        view.activate()
                        assertEquals(hall, view.hall)
                        view.move(1, 1)
                        shot(view, "$how-${hall.ordinal}")
                        view.back()
                        view.move(1, 0)
                    }
                    view.move(1, 0)  // by the door of the music
                    if (seen !== all) continue
                    for (hall in Hall.entries) {
                        view.activate()
                        view.activate()
                        for (p in hall.pieces) {
                            assertEquals(p, view.piece)
                            val shown = language == "es" && name == "thor" && p.name in listOf("Ark", "Caballero del escudo", "Perry", "Lhasa", "Henri Matisse", "El yeti", "Tokio", "El continente de Mu", "El Gobi y la seda")
                            fine = shown
                            if (shown) {
                                view.turn(1)
                                view.turn(-1)
                            }
                            shot(view, if (shown) "ficha-${hall.ordinal}-${p.name}" else "x")
                            if (shown && p.sets.isNotEmpty()) {
                                view.activate()
                                shot(view, "ficha-${hall.ordinal}-${p.name}-movimiento")
                            }
                            assertTrue("${p.name} $language $name", view.fits)
                            if (p.sets.isNotEmpty()) assertTrue(p.name, view.movements.isNotEmpty())
                            view.turn(1)
                        }
                        assertTrue(view.back())
                        assertTrue(view.back())
                        view.move(1, 0)
                    }
                    // The last door is that of the music, and after it the first one again.
                    assertEquals(0, music)
                    view.activate()
                    assertEquals(1, music)
                    music = 0
                    assertTrue(!view.back())
                }
            }
        }
    }

    /** The cover, with the globe of each version of the game, in all shapes. */
    @Test
    fun cover() {
        assumeTrue(real != null)
        val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
        for (language in listOf("en", "es")) {
            assertEquals(language, Core.look(File(real, "$language.sfc").path))
            Texts.language = language
            val art = Art(Core, null, language == "es").apply { runner = activity.assets.open("ark/anda.webp").use(android.graphics.BitmapFactory::decodeStream); refine(); dress() }
            assertNotNull(art.cover)
            for ((name, w, h) in listOf(Triple("thor", 1240, 1080), Triple("ancha", 1920, 1080), Triple("alta", 1080, 1920))) {
                val panel = PanelView(activity, object : Game {
                    override fun text() = ""
                    override fun picture(name: String): Bitmap? = null
                    override fun describe(thing: Int) = ""
                }, { activity.filesDir.resolve(it) }, ScreensTest.Quiet).apply { this.art = art }
                panel.measure(View.MeasureSpec.makeMeasureSpec(w, View.MeasureSpec.EXACTLY), View.MeasureSpec.makeMeasureSpec(h, View.MeasureSpec.EXACTLY))
                panel.layout(0, 0, w, h)
                save(Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888).also { panel.draw(Canvas(it)) }, "abajo-$language-$name.png")
            }
            for ((name, w, h) in listOf(Triple("thor", 1920, 1080), Triple("movil", 2400, 1080), Triple("4x3", 1440, 1080), Triple("cuadrado", 1240, 1080))) {
                val pad = TouchPad(activity, { _, _ -> }, {}).apply { this.art = art; inMenu = true }
                val view = MenuView(activity).apply { this.art = art; start = true; version = "v0.11.0"; if (name == "movil") aside = { pad.layout.side } }
                view.open(MenuView.Page("") { listOf(Say.CONTINUE, Say.START, Say.LOAD, Say.MUSEUM, Say.OPTIONS, Say.EXIT).map { MenuView.Row(Texts(it)) } + MenuView.Row("${Texts(Say.NEW_VERSION)}: 0.12.0", foot = true) })
                view.move(1)
                val all = android.widget.FrameLayout(activity).apply { addView(view); if (name == "movil") addView(pad) }
                fun draw() = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888).also {
                    all.measure(View.MeasureSpec.makeMeasureSpec(w, View.MeasureSpec.EXACTLY), View.MeasureSpec.makeMeasureSpec(h, View.MeasureSpec.EXACTLY))
                    all.layout(0, 0, w, h)
                    all.draw(Canvas(it))
                }
                draw()
                save(draw(), "portada-$language-$name.png")
                view.open(MenuView.Page(Texts(Say.UPDATES), "${Texts(Say.INSTALLED)}: 0.11.0") { listOf(MenuView.Row(Texts(Say.LOOK_NOW)), MenuView.Row(Texts(Say.TELL_NEW), Texts(Say.ON))) })
                save(draw(), "portada-$language-$name-versiones.png")
            }
        }
    }

    /** Entering, the list, winning one while playing, coming back with what was given, and leaving: against a server made up here. */
    @Test
    fun trophies() {
        assumeTrue(real != null)
        val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
        val files = Files(activity.filesDir, activity.noBackupFilesDir.resolve("roms"))
        File(real, "es.sfc").inputStream().use { files.take(it, Core::look) }
        assertTrue(Core.start(files.rom("es").path, files.saves.path, activity.filesDir.path))
        until("the game") { Core.state() != 0 }
        val asked = java.util.Collections.synchronizedList(ArrayList<String>())
        Trophies.carry = { url, _, body ->
            assertTrue(url, Trophies.isAllowed(url))
            asked += body
            val one = { id: Int, title: String, how: String -> """{"ID":$id,"Title":"$title","Description":"Do it","Flags":3,"Points":10,"MemAddr":"$how","Author":"a","BadgeName":"1","Created":1,"Modified":1,"Type":null,"Rarity":1,"RarityHardcore":1,"BadgeURL":"","BadgeLockedURL":""}""" }
            when {
                "p=wrong" in body -> 401 to """{"Success":false,"Code":"invalid_credentials","Error":"No","Status":401}"""
                "r=login" in body -> 200 to """{"Success":true,"User":"somebody","Token":"TOKEN","Score":1,"SoftcoreScore":2,"Messages":0,"Permissions":1,"AccountType":"Registered"}"""
                "r=achievementsets" in body -> 200 to """{"Success":true,"GameId":242,"Title":"T","ConsoleId":3,"ImageIconUrl":"http://x/1.png","RichPresenceGameId":242,"RichPresencePatch":"","Sets":[{"AchievementSetId":1,"GameId":242,"Title":null,"Type":"core","ImageIconUrl":"http://x/1.png","Leaderboards":[],"Achievements":[${one(5, "First", "0xH000656=1.30.")},${one(6, "Never", "0xH000656=200")}]}]}"""
                "r=startsession" in body -> 200 to """{"Success":true,"Unlocks":[],"HardcoreUnlocks":[],"ServerNow":1}"""
                "r=awardachievement" in body -> 200 to """{"Success":true,"Score":1,"SoftcoreScore":12,"AchievementID":5,"AchievementsRemaining":1}"""
                else -> 200 to """{"Success":true}"""
            }.let { it.first to it.second.toByteArray() }
        }
        fun wait(what: String, done: () -> Boolean) = until(what) {
            org.robolectric.Shadows.shadowOf(android.os.Looper.getMainLooper()).idle()
            done()
        }
        val won = ArrayList<String?>()
        Trophies.onWon = { won += it?.title }
        Trophies.enter(activity, "somebody", "wrong")
        wait("the refusal") { Trophies.trouble == Say.TROPHY_WRONG }
        assertFalse(Trophies.isOn(activity))
        // Whoever enters with the game going on has its achievements too.
        assertTrue(Core.loadState(File(real, "village.st").path))
        Trophies.play(activity, files.rom("es"))
        Trophies.enter(activity, "somebody", "right")
        wait("who it is") { Trophies.user == "somebody" }
        assertTrue(Trophies.isOn(activity) && Trophies.trouble == null)
        // Only what they gave is kept.
        assertEquals(setOf("name", "user", "token"), activity.getSharedPreferences("trophies", 0).all.keys)
        assertFalse(activity.getSharedPreferences("trophies", 0).all.values.contains("right"))
        wait("the list") { Trophies.count != null }
        assertTrue(asked.any { "m=5223853d5edc9856f2bf8a9f04d01d3a" in it })
        wait("the prize") { won.isNotEmpty() }
        assertEquals(listOf<String?>("First"), won)
        wait("the count") { Trophies.count == 1 to 2 }
        assertEquals(listOf("Never", "First"), Trophies.all().map { it.title })
        Trophies.stop()
        assertTrue(Trophies.all().isEmpty())
        // The next game, with what was kept.
        Trophies.play(activity, files.rom("es"))
        wait("the list again") { Trophies.count != null }
        Trophies.stop()
        Trophies.leave(activity)
        assertFalse(Trophies.isOn(activity))
        Core.stop()
    }

    @Test
    fun plays() {
        assumeTrue(real != null)
        val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
        val files = Files(activity.filesDir, activity.noBackupFilesDir.resolve("roms"))
        for (language in listOf("es", "en")) assertEquals(language to true, File(real, "$language.sfc").inputStream().use { files.take(it, Core::look) })
        assertEquals("", Core.look(File(real, "village.st").path))

        // The music of the menu: it gets to where it sounds, keeps the place, and stops at once. There is no game meanwhile.
        for (language in listOf("es", "en")) {
            val kept = File(activity.cacheDir, "theme-$language")
            fun theme() = assertTrue(Core.theme(files.rom(language).path, activity.cacheDir.path, activity.filesDir.path, kept.path))
            theme()
            until("music") { kept.exists() }
            assertEquals(0 to "", Core.state() to Core.text())
            Core.stop()
            theme()
            Thread.sleep(400)
            val asked = System.nanoTime()
            Core.stop()
            assertTrue(System.nanoTime() - asked < 500_000_000L)
            theme()
            Core.stop()
        }

        // The player: every song sounds and says how it is, ends where the score says, stands still, and goes on and back.
        for (language in listOf("en", "es")) {
            Core.look(files.rom(language).path)
            val lengths = Core.songs().lines().filter { it.isNotEmpty() }
            assertEquals(59, lengths.size)
            assertTrue(Core.theme(files.rom(language).path, activity.cacheDir.path, activity.filesDir.path, File(activity.cacheDir, "theme-$language").path))
            fun begin(song: Int, until: Int = 0) {
                Core.play(song, until)
                until("song $song") { Core.sounding().let { it[0] == song && it[1] > 100 } }
            }
            val songs = if (language == "es") Track.entries.map { it.number } else listOf(3, 58)
            for (song in songs) {
                begin(song)
                until("voices of $song") { Core.sounding().let { s -> (4..11).any { s[it] > 8 } } }
            }
            begin(58)
            val whole = lengths[58].split('\t')[0].toInt()
            Core.seek(whole - 600)
            until("the end") { Core.sounding()[2] == 1 }
            assertTrue("${Core.sounding()[1]} of $whole", Core.sounding()[1] in whole - 200..whole + 200)
            begin(3)
            val asked = System.nanoTime()
            Core.seek(30_000)
            until("forward") { Core.sounding().let { it[1] >= 30_000 && it[3] == 0 } }
            println("thirty seconds in ${(System.nanoTime() - asked) / 1_000_000} ms")
            Core.hold(true)
            Core.seek(12_000)
            until("back") { Core.sounding().let { it[1] in 12_000..12_100 && it[3] == 0 } }
            Thread.sleep(200)
            assertTrue(Core.sounding()[1] <= 12_100)
            Core.hold(false)
            until("on again") { Core.sounding()[1] > 12_300 }
            begin(3, 1500)
            until("faded") { Core.sounding()[2] == 1 }
            Core.play(-1, 0)
            until("the menu's") { Core.sounding()[0] == -1 }
            Core.stop()
        }

        // The translation, mended or as it was, out of the game and in it.
        Core.mend(File("src/main/assets/ark/texto-es.bin").readBytes())
        for ((mended, said) in listOf(false to "Hechizo protege", true to "Te protege")) {
            Core.setMended(mended)
            Core.look(files.rom("es").path)
            assertTrue(said, said in Core.describe(0x0E).replace("\n", " "))
        }

        // Spanish, in the house where the game begins.
        assertEquals("es", Core.look(files.rom("es").path))
        Core.setSurface(Surface(SurfaceTexture(0)))
        assertTrue(Core.start(files.rom("es").path, files.saves.path, activity.filesDir.path))
        until("on") { Core.state() == 1 }
        assertTrue(Core.loadState(File(real, "village.st").path))
        until("in the house") { State.of(Core.text()).let { it.playing && it.area != null && it.map == 0x10 } }
        val before = State.of(Core.text())
        assertEquals("es" to 28, before.language to before.life)

        Thread.sleep(2200)
        val fps = Core.stats()[1]
        assertTrue("$fps a second", fps in 47f..53f)

        // Ark walks; the state kept before brings him back, and so does going back in time.
        val kept = files.state("es", Slot.S1)
        assertTrue(Core.saveState(kept.path))
        assertTrue(files.picture(kept).length() == 256 * 224 * 2L && files.canContinue("es").not())
        fun x() = State.of(Core.text()).area?.x ?: -1
        val from = x()
        fun walk() {
            Core.setButtons(1 shl Button.RIGHT.bit)
            Thread.sleep(500)
            Core.setButtons(0)
            until("walked") { x() > from + 4 }
        }
        walk()
        assertTrue(Core.loadState(kept.path))
        until("back") { x() == from }
        walk()
        Core.setRewind(true)
        until("rewound") { x() == from }
        Core.setRewind(false)

        Core.setSpeed(3)
        Thread.sleep(2200)
        assertTrue("${Core.stats()[1]} at three times", Core.stats()[1] > 120)
        Core.setSpeed(1)

        // Outside there is ground at the sides: 16:9, also just after loading and going back in time. In the house not.
        Core.setWide(true)
        val outside = files.state("es", Slot.S2)
        File(real, "outside.st").copyTo(File(outside.path), overwrite = true)
        assertTrue(Core.loadState(outside.path))
        until("wide") { Core.wide() }
        Thread.sleep(1500)  // enough to go back in, on a busy computer too
        assertTrue(Core.saveState(outside.path))
        assertEquals(342 * 224 * 2L, files.picture(outside).length())
        System.getenv("ARK_WINDOW")?.let { save(bitmapOf(File(it).readBytes()), "real-ancho.png") }
        Core.setRewind(true)
        Thread.sleep(200)
        assertTrue(Core.wide())
        Core.setRewind(false)
        assertTrue(Core.loadState(kept.path))
        until("not wide") { !Core.wide() && State.of(Core.text()).map == 0x10 }
        Thread.sleep(300)
        System.getenv("ARK_WINDOW")?.let { save(bitmapOf(File(it).readBytes()), "real-casa.png") }

        // What is said is kept as it is read, and who is in front in a fight is told with the life it has.
        File(real, "talk.st").takeIf { it.exists() }?.let { talk ->
            Core.setWide(false)
            Core.heard()
            assertTrue(Core.loadState(talk.path))
            val said = Sayings(File(activity.cacheDir, "said").also { it.delete() })
            Core.setSpeed(3)
            repeat(30) {
                Core.setMended(it % 3 != 0)  // in the middle of what is being said, too
                Core.setButtons(if (it % 2 == 0) 1 shl Button.A.bit else 0)
                Thread.sleep(120)
                said.add(Core.heard())
            }
            Core.setButtons(0)
            Core.setSpeed(1)
            Core.setMended(true)
            for (l in said.lines()) println("${l.place} | ${l.who} | ${l.text}")
            assertTrue(said.lines().isNotEmpty())
            // The windows of another colour, dark and light, and as they were.
            for ((color, name) in listOf(WindowColor.WINE to "burdeos", WindowColor.PAPER to "pergamino", WindowColor.AS_MADE to "suyo")) {
                Core.setWindows(color.kind, color.from, color.to, color.menuFrom, color.menuTo, Writing.AS_MADE.on(color))
                assertTrue(Core.loadState(talk.path))
                Thread.sleep(700)
                System.getenv("ARK_WINDOW")?.let { save(bitmapOf(File(it).readBytes()), "real-$name.png") }
            }
            assertTrue(Core.loadState(File(real, "foe.st").path))
            until("somebody to fight") { State.of(Core.text()).foes.isNotEmpty() }
            State.of(Core.text()).let { println("${it.hero}: ${it.foes} ${Foe.of(it.foes)?.name}") }
            // The things at hand, in their rings over the picture.
            System.getenv("ARK_WINDOW")?.let { dump ->
                val under = File(real, "marcador.png").takeIf { it.exists() }?.let { android.graphics.BitmapFactory.decodeFile(it.path) } ?: bitmapOf(File(dump).readBytes())!!
                val hand = Hand(activity).apply { art = Art(Core, null, true).apply { refine(); dress(); things = { id -> Drawn.thing(activity.assets, id) } } }
                fun of(id: Int, count: Int) = State.Thing(0, 0, id, count, "")
                for ((n, now) in listOf(0x7A, 0x10, 0).withIndex()) {
                    hand.show(listOf(of(0x10, 3), of(0x13, 1), of(0x31, 1), of(0x7A, 1), of(0x7C, 1)), now)
                    assertEquals(now, hand.chosen)
                    hand.measure(View.MeasureSpec.makeMeasureSpec(under.width, View.MeasureSpec.EXACTLY), View.MeasureSpec.makeMeasureSpec(under.height, View.MeasureSpec.EXACTLY))
                    hand.layout(0, 0, under.width, under.height)
                    val both = under.copy(Bitmap.Config.ARGB_8888, true)
                    hand.draw(android.graphics.Canvas(both))
                    save(both, "mano-$n.png")
                }
                // A finger on those of the sides.
                val one = hand.height / 224f
                assertEquals(listOf<Int?>(-1, 0, 1, null), listOf(13f to 50f, 36f to 50f, 59f to 50f, 112f to 50f).map { (x, y) -> hand.at(x * one, y * one) })
                hand.show(listOf(of(0x10, 3), of(0x7A, 1)), 0x7A)
                assertEquals(listOf(0x10, 0x7A, 0x10), listOf(1, 1, -1).map(hand::turn))
            }
            // With the life always full nobody can beat him, though he walks into them; and without it that costs him.
            fun least(ease: Int): Int {
                Core.setEase(ease)
                assertTrue(Core.loadState(File(real, "foe.st").path))
                until("the fight") { State.of(Core.text()).foes.isNotEmpty() }
                Core.setSpeed(3)
                val seen = List(40) {
                    Thread.sleep(60)
                    val s = State.of(Core.text())
                    val near = s.foes.minByOrNull { Math.abs(it.x) + Math.abs(it.y) }
                    if (near != null) {
                        val dx = near.x
                        val dy = near.y
                        Core.setButtons(1 shl (if (Math.abs(dx) > Math.abs(dy)) (if (dx > 0) Button.RIGHT else Button.LEFT) else if (dy > 0) Button.DOWN else Button.UP).bit)
                    }
                    s.life
                }
                Core.setButtons(0)
                Core.setSpeed(1)
                return seen.min()
            }
            assertEquals(28, least(Ease.bits(setOf(Ease.FULL))))
            assertTrue(least(0) < 28)
            assertTrue(Core.loadState(kept.path))
            until("in the house again") { State.of(Core.text()).map == 0x10 }
        }

        // The plan is the town's, with the house where he is.
        val plan = Plan.of(Core.plan())!!
        assertTrue(plan.town && plan.inside != null && plan.rooms.isNotEmpty() && plan.doors.count { it.name.isNotEmpty() } > 5)

        // What the lower screen makes of it.
        val panel = PanelView(activity, Core, { activity.filesDir.resolve(it) }, object : PanelView.Actions {
            override fun quickSave() = Unit
            override fun quickLoad() = Unit
            override fun nextSpeed() = Unit
            override fun rewind(on: Boolean) = Unit
            override val speed = 1
            override var spell = 0
            override var look = 0
            override fun act(deed: Deed, thing: Int, then: (Answer) -> Unit) = Unit
            override fun kept(slot: Int) = if (slot == 0) 16 else 19
            override fun keep(slot: Int, thing: Int) = Unit
            override fun take(slot: Int) = Unit
            override fun openSave() = Unit
            override fun openLoad() = Unit
            override fun openOptions() = Unit
            override fun restart() = Unit
            override fun exit(save: Boolean) = Unit
            override fun closeMenu() = Unit
        })
        panel.art = Art(Core, null, true).apply { dress() }
        activity.setContentView(panel)
        panel.start()
        repeat(10) {
            Thread.sleep(50)
            shadowOf(Looper.getMainLooper()).idle()
        }
        panel.measure(View.MeasureSpec.makeMeasureSpec(1240, View.MeasureSpec.EXACTLY), View.MeasureSpec.makeMeasureSpec(1080, View.MeasureSpec.EXACTLY))
        panel.layout(0, 0, 1240, 1080)
        save(Bitmap.createBitmap(1240, 1080, Bitmap.Config.ARGB_8888).also { panel.draw(Canvas(it)) }, "real-panel.png")
        panel.stop()
        System.getenv("ARK_WINDOW")?.let { save(bitmapOf(File(it).readBytes()), "real-juego.png") }

        // Paused it still keeps moments, and nothing moves.
        Core.pause(true)
        assertEquals(2, Core.state())
        assertTrue(Core.saveState(files.state("es", Slot.LAST).path))
        Core.stop()
        assertEquals(0, Core.state())
        assertTrue(files.canContinue("es"))

        // And then the English one, from the start.
        assertEquals("en", Core.look(files.rom("en").path))
        assertTrue(Core.start(files.rom("en").path, files.saves.path, activity.filesDir.path))
        until("on") { Core.state() == 1 }
        until("in English") { State.of(Core.text()).let { Core.text().isNotEmpty() && it.language == "en" } }
        assertTrue(Core.reset())
        Core.stop()
    }

    /** The worlds and the films, painted again: from the states film-*.st of ARK_REAL. */
    @Test
    fun films() {
        val states = real?.listFiles { f -> f.name.matches(Regex("film-(${System.getenv("ARK_FILMS") ?: ".*"})\\.st")) }.orEmpty().sorted()
        val bare = System.getenv("ARK_BARE") != null  // as the app without the drawings
        val art = listOf("src/main", "../privado").map { File(it, "assets/video") }.firstOrNull { it.isDirectory && !bare }
        assumeTrue(states.isNotEmpty() && (art != null || bare))
        val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
        val files = Files(activity.filesDir, activity.noBackupFilesDir.resolve("roms"))
        assertNotNull(File(real, "es.sfc").inputStream().use { files.take(it, Core::look) })
        fun some(folder: String, list: String, give: (ByteArray, Array<ByteArray>) -> Unit) = art?.let { File(it.parentFile, folder) }?.let { from ->
            give(File(from, list).readBytes(), from.listFiles()!!.filter { it.extension == "webp" }.sorted().map { it.readBytes() }.toTypedArray())
        }
        Core.setShader("@light")
        some("video", "video.bin", Core::setVideo)
        some("intro", "intro.bin", Core::setReel)
        some("mundo", "lugares.bin", Core::setSheets)
        some("heroe", "ark.bin", Core::setHero)
        some("gente", "gente.bin", Core::setCrowd)
        Core.setDressed(true)
        Core.setLetters(2)
        Core.mend(File("src/main/assets/ark/texto-es.bin").readBytes())
        Core.setMended(true)
        (if (bare) Lettering.GRENZE else Lettering.KRISTA).face(activity.assets, true).let { (much, wide) -> Core.setFace(much, wide) }
        Core.setPainted(true)
        Core.setFine(2)
        Core.setWide(true)
        Core.setSurface(Surface(SurfaceTexture(0)))
        assertTrue(Core.start(files.rom("es").path, files.saves.path, activity.filesDir.path))
        until("on") { Core.state() == 1 }
        for (state in states) {
            assertTrue(Core.loadState(state.path))
            Thread.sleep(2500)
            println("${state.name}: ${Core.stats().joinToString()}")
            val window = System.getenv("ARK_WINDOW")?.let(::File) ?: continue
            save(bitmapOf(window.readBytes()), state.name.replace(".st", ".png"))
            if (!state.name.startsWith("film-t")) continue
            if (bare) Core.setShader("") else Core.setPainted(false)
            Thread.sleep(700)
            save(bitmapOf(window.readBytes()), state.name.replace(".st", "-original.png"))
            if (bare) Core.setShader("@light") else Core.setPainted(true)
        }
        Core.stop()
    }

    /** After what is drawn big, as the world and the films, the characters of a town are there: once they were not till the app was closed. */
    @Test
    fun nobodyIsMissing() {
        val window = System.getenv("ARK_WINDOW")?.let(::File)
        val big = File(real, "film-aguila.st")
        val town = File(real, "village.st")
        val from = File("../privado/assets")
        assumeTrue(big.exists() && town.exists() && from.isDirectory && window != null)
        val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
        val files = Files(activity.filesDir, activity.noBackupFilesDir.resolve("roms"))
        assertNotNull(File(real, "es.sfc").inputStream().use { files.take(it, Core::look) })
        fun some(folder: String, list: String, give: (ByteArray, Array<ByteArray>) -> Unit) = File(from, folder).let { f ->
            give(File(f, list).readBytes(), f.listFiles()!!.filter { it.extension == "webp" }.sorted().map { it.readBytes() }.toTypedArray())
        }
        Core.setShader("@light")
        some("video", "video.bin", Core::setVideo)
        some("mundo", "lugares.bin", Core::setSheets)
        some("heroe", "ark.bin", Core::setHero)
        some("gente", "gente.bin", Core::setCrowd)
        Core.setDressed(true)
        Core.setPainted(true)
        Core.setFine(2)
        Core.setWide(true)
        Core.setSurface(Surface(SurfaceTexture(0)))
        assertTrue(Core.start(files.rom("es").path, files.saves.path, activity.filesDir.path))
        until("on") { Core.state() == 1 }
        /** How many points change where Ark is when he is drawn as the console does: none if he is in neither. */
        fun ark(): Int {
            assertTrue(Core.loadState(town.path))
            Thread.sleep(1500)
            val one = bitmapOf(window!!.readBytes())!!
            Core.setDressed(false)
            Thread.sleep(1000)
            val other = bitmapOf(window.readBytes())!!
            Core.setDressed(true)
            save(one, "nadie-falta.png")
            var many = 0
            for (y in 505 until 615) for (x in 600 until 672) if ((0..16 step 8).sumOf { Math.abs((one.getPixel(x, y) shr it and 255) - (other.getPixel(x, y) shr it and 255)) } > 60) many++
            return many
        }
        repeat(2) {
            assertTrue(Core.loadState(big.path))
            Thread.sleep(1500)
            val many = ark()
            println("nobodyIsMissing $many")
            if (many <= 800) { Core.stop(); org.junit.Assert.fail("only $many") }
        }
        Core.stop()
    }

    /** The drawings come while somebody plays: Ark and the others are never out of the picture. */
    @Test
    @Config(sdk = [34], qualifiers = "es-w960dp-h540dp-land-xhdpi")
    fun drawingsWhilePlaying() {
        val states = (System.getenv("ARK_STATES") ?: "village,talk,outside,suya").split(",").map { File(real, "$it.st") }.filter { it.exists() }
        val from = File("../privado/assets")
        val window = System.getenv("ARK_WINDOW")?.let(::File)
        assumeTrue(states.isNotEmpty() && from.isDirectory && window != null)
        val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
        val files = Files(activity.filesDir, activity.noBackupFilesDir.resolve("roms"))
        assertNotNull(File(real, "es.sfc").inputStream().use { files.take(it, Core::look) })
        fun some(folder: String, list: String, give: (ByteArray, Array<ByteArray>) -> Unit) = File(from, folder).let { f ->
            give(File(f, list).readBytes(), f.listFiles()!!.filter { it.extension == "webp" }.sorted().map { it.readBytes() }.toTypedArray())
        }
        Core.setShader(System.getenv("ARK_BEFORE") ?: "")
        Core.setWide(true)
        Core.setSurface(Surface(SurfaceTexture(0)))
        assertTrue(Core.start(files.rom("es").path, files.saves.path, activity.filesDir.path))
        until("on") { Core.state() == 1 }
        assertTrue(Core.loadState(states[0].path))
        Thread.sleep(1500)
        save(bitmapOf(window!!.readBytes()), "llega-antes.png")
        val loading = Thread {
            some("intro", "intro.bin", Core::setReel)
            some("video", "video.bin", Core::setVideo)
            some("mundo", "lugares.bin", Core::setSheets)
            some("heroe", "ark.bin", Core::setHero)
            some("gente", "gente.bin", Core::setCrowd)
        }
        loading.start()
        for (i in 0..3) { Thread.sleep(700); save(bitmapOf(window.readBytes()), "llega-$i.png") }
        loading.join()
        Core.setDressed(true)
        Core.setPainted(true)
        Core.setSmooth(true)
        Core.setShader("@light")
        Core.setSurface(null)  // as the app does, GameActivity.applyFilter
        Core.setSurface(Surface(SurfaceTexture(0)))
        for (state in states) {
            assertTrue(Core.loadState(state.path))
            Thread.sleep(2500)
            save(bitmapOf(window.readBytes()), "llega-${state.name}.png")
        }
        Core.stop()
    }

    /** The app without the drawings (-Plimpio), and once the player has brought them: ARK_PACK is the zip. */
    @Test
    @Config(sdk = [34], qualifiers = "es-w960dp-h540dp-land-xhdpi")
    fun drawingsApart() {
        val app = org.robolectric.RuntimeEnvironment.getApplication()
        val zip = System.getenv("ARK_PACK")?.let(::File)
        assumeTrue(real != null && zip != null && Pack.apart(app.assets))
        Updates.setAuto(app, false)
        Files(app.filesDir, app.noBackupFilesDir.resolve("roms")).let { f -> assertNotNull(File(real, "es.sfc").inputStream().use { f.take(it, Core::look) }) }
        val control = Robolectric.buildActivity(GameActivity::class.java).setup()
        val game = control.get()
        fun settle() = repeat(60) { Thread.sleep(20); shadowOf(Looper.getMainLooper()).idle() }
        fun shot(name: String) {
            settle()
            val root = game.window.decorView
            save(Bitmap.createBitmap(1920, 1080, Bitmap.Config.ARGB_8888).also { root.draw(Canvas(it)) }, name)
        }
        fun call(name: String, vararg with: Pair<Class<*>, Any>) =
            GameActivity::class.java.getDeclaredMethod(name, *with.map { it.first }.toTypedArray()).apply { isAccessible = true }.invoke(game, *with.map { it.second }.toTypedArray())
        assertFalse(Drawn.ark)
        assertFalse(Pack.has(app.assets, "icons/1.webp") || Pack.has(app.assets, "ark/titulo.webp"))
        assertEquals(listOf(Lettering.AS_MADE, Lettering.GRENZE), Lettering.here(app.assets).take(2))
        // the first time it asks for the pack; without it, on to the beginning, and it does not ask again
        fun key(code: Int) {
            org.robolectric.shadows.ShadowSystemClock.advanceBy(java.time.Duration.ofMillis(300))
            for (a in 0..1) game.dispatchKeyEvent(android.view.KeyEvent(0, 0, a, code, 0, 0, 0, 0, 0, android.view.InputDevice.SOURCE_GAMEPAD))
            settle()
        }
        val kept = game.getSharedPreferences("settings", 0)
        settle()
        key(android.view.KeyEvent.KEYCODE_BUTTON_B)  // the news
        shot("limpio-pack.png")
        assertFalse(kept.getBoolean("packAsked", false))
        key(android.view.KeyEvent.KEYCODE_BUTTON_B)
        assertTrue(kept.getBoolean("packAsked", false))
        shot("limpio-inicio.png")
        call("listOptions")
        shot("limpio-imagen.png")
        val uri = android.net.Uri.parse("content://pack/zip")
        shadowOf(app.contentResolver).registerInputStream(uri, zip!!.inputStream())
        // Whatever there was, it is seen with the lights and the smooth motion.
        kept.edit().putString("filter", "TV").putBoolean("smooth", false).putBoolean("painted", false).putBoolean("untouched", true).commit()
        call("bringPack", android.net.Uri::class.java to uri)
        until("the pack") { shadowOf(Looper.getMainLooper()).idle(); Pack.here() }
        shot("pack-imagen.png")
        key(android.view.KeyEvent.KEYCODE_BUTTON_B)
        shot("pack-inicio.png")
        assertNotNull(Drawn.thing(app.assets, 1))
        assertNotNull(Drawn.walking(app.assets))
        assertTrue(Drawn.ark)
        assertEquals("LIGHT", kept.getString("filter", null))
        assertTrue(kept.getBoolean("smooth", false) && kept.getBoolean("painted", false) && !kept.getBoolean("untouched", true))
        assertEquals(Lettering.KRISTA, Lettering.here(app.assets)[1])
        java.util.zip.ZipFile(zip).use { z -> for (e in z.entries()) assertTrue(e.name, e.name.endsWith(".txt") || Pack.open(app.assets, e.name).use { it.readBytes() }.contentEquals(z.getInputStream(e).readBytes())) }
        control.pause().stop().destroy()
        Core.stop()
    }
}
