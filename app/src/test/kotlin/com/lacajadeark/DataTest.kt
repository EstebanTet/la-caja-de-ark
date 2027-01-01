package com.lacajadeark

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.ByteArrayOutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

class DataTest {
    /** On the map he walks while he changes of place, and otherwise stands, looking where he went. */
    @Test
    fun walk() {
        val walk = Walk()
        walk.to(1, 100, 100, 0)
        assertEquals(0, walk.step(0))
        walk.to(1, 104, 100, 100)
        assertEquals(Walk.Way.RIGHT, walk.way)
        assertEquals(1, walk.step(100))
        walk.to(1, 108, 103, 200)  // aslant: he goes on looking to the right
        walk.to(1, 111, 107, 300)
        assertEquals(Walk.Way.RIGHT, walk.way)
        assertEquals(2, walk.step(100 + Walk.STEP_MS))
        assertEquals(1, walk.step(100 + 6 * Walk.STEP_MS - Walk.STEP_MS * 6))
        walk.to(1, 111, 101, 400)
        assertEquals(Walk.Way.UP, walk.way)
        // He strikes: he does not move.
        walk.to(1, 111, 101, 500)
        assertEquals(0, walk.step(400 + Walk.REST_MS + 1))
        // A door is not a step.
        walk.to(2, 300, 101, 1000)
        assertFalse(walk.goes(1000))
        walk.to(2, 300, 300, 1100)
        assertFalse(walk.goes(1100))
        assertEquals(Walk.Way.UP, walk.way)
    }

    /** The towns are not spoken of before they are known; then, what they lack, and at the end that it is all done. */
    @Test
    fun towns() {
        Texts.language = "es"
        fun after(flags: Collection<Int>): State {
            val digits = IntArray(384)
            for (n in flags) digits[n / 4] = digits[n / 4] or (1 shl n % 4)
            return State(flags = digits.joinToString("") { it.toString(16) })
        }
        assertEquals(emptyList<Towns.Line>(), Towns.lines(after(emptyList())))
        assertEquals(listOf(Towns.Kind.TOWN, Towns.Kind.STATE, Towns.Kind.DEED), Towns.lines(after(listOf(0x72))).map { it.kind })
        assertEquals(Towns.Kind.LOST, Towns.lines(after(listOf(0x72, 0x82))).last().kind)
        assertEquals(Texts(Say.TOWN_READY), Towns.lines(after(listOf(0x72, 0x81))).last().text)
        // What waits for another town says so.
        assertTrue(Towns.lines(after(listOf(0x72, 0x78))).last().text.contains("antes tiene que crecer"))
        assertFalse(Towns.lines(after(listOf(0x72, 0x78, 0x404))).any { "antes tiene que" in it.text })
        // The nine letters, in a line; before they are given, who gives them.
        val burnt = listOf(0x9C, 0xEB, 0x20F, 0x210)
        assertEquals(Texts(Say.TOWN_WRITER), Towns.lines(after(burnt)).last().text.drop(2))
        Towns.lines(after(burnt + 0xDD)).last().text.let { assertTrue(it, "Matis" in it && "Rico" !in it) }
        val done = Towns.all.flatMap { t -> listOf(t.known) + t.stages.flatMap { g -> g.deeds.map { it.flag } + g.grown } }
        assertEquals(5, Towns.lines(after(done)).count { it.text == Texts(Say.TOWN_WHOLE) })
        // Without the lie, nothing of what is asked rules out the rest.
        for (town in Towns.all) for (stage in town.stages) assertTrue(stage.lost.none { it in done })
    }

    /** Those of the game in Spanish; one that is not known, as it comes. */
    @Test
    fun prizes() {
        Texts.language = "es"
        val text = java.io.File("src/main/assets/ark/logros-es.txt").readText()
        assertEquals(98, text.trim().lines().size)
        assertTrue(text.trim().lines().all { it.split('\t').let { f -> f.size == 3 && f.all(String::isNotBlank) } })
        Prizes.read(text)
        val all = Trophies.read("1\t1\tFlowers for M\u2019Lady\tBuy a Pretty Flower in Loire\n0\t3\tSomething new\tDo it\n")
        assertEquals(listOf("Flores para mi dama", "Something new"), all.map { it.title })
        assertEquals("Compra una Orquídea en Loira.", all[0].what)
        Texts.language = "en"
        assertEquals("Flowers for M\u2019Lady", Prizes.of(Trophies.Trophy(true, 1, "Flowers for M\u2019Lady", "")).title)
        Texts.language = "es"
    }

    @Test
    fun trophies() {
        val all = Trophies.read("1\t10\tA title\tWhat to do\n0\tx\tOther\t\nbroken\n")
        assertEquals(listOf(true to 10, false to 0), all.map { it.won to it.points })
        assertEquals("What to do", all[0].what)
        assertTrue(Trophies.isAllowed("https://retroachievements.org/dorequest.php"))
        for (no in listOf("http://retroachievements.org/", "https://retroachievements.org.x.com/", "https://a@retroachievements.org/", "https://x.com/", "https://retroachievements.org:81/", "")) assertFalse(no, Trophies.isAllowed(no))
        val file = java.io.File.createTempFile("sum", null).apply { writeText("abc"); deleteOnExit() }
        assertEquals("900150983cd24fb0d6963f7d28e17f72", Trophies.sum(file))
    }

    @Test
    fun whereWasI() {
        Texts.language = "es"
        val last = Recap("Loira", 18, "Habla con el rey.", 0)
        assertEquals("Loira, nivel 18. Lo último que te dijeron: Rey: \"Hola.\" Ahora toca: Habla con el rey.", last.text(listOf(Sayings.Line("", "Rey", "Hola."))))
        assertEquals("Loira, nivel 18. Ahora toca: Habla con el rey.", last.text(emptyList()))
        assertTrue(Recap.short("palabra ".repeat(40)).let { it.length <= 113 && it.endsWith("palabra...") })
    }

    @get:Rule val folder = TemporaryFolder()
    private val files by lazy { Files(folder.newFolder("files"), folder.newFolder("private")) }
    private val rom = ByteArray(Files.SIZE) { (it * 7).toByte() }

    @Test
    fun state() {
        val s = State.of("l\ten\ns\t1\t0\t1\t1\t5\t30\t44\t900\t120\t1250\t10\nm\t77\t64\t60\t264\t316\t0\t1024\t0\t960\nn\tCrysta\na\t16\t128\t160\ni\t0\t0\t16\t3\tS.Bulb\n")
        assertEquals("en", s.language)
        assertTrue(s.playing && s.box && s.free && !s.world)
        assertEquals(listOf(5, 30, 44, 120, 1250, 10), listOf(s.level, s.life, s.maxLife, s.toNext, s.gems, s.map))
        assertEquals(State.Area(77, 64, 60, 264, 316, 0, 1024, 0, 960), s.area)
        assertEquals("Crysta" to "S.Bulb", s.place to s.name(16))
        assertEquals(128 to 160, s.weapon to s.armour)
        assertFalse(State.of("").playing)
    }

    /** The story as it goes: what is next, what can wait, and what will be lost. */
    @Test
    fun whatNow() {
        fun after(vararg flags: Int): State {
            val digits = IntArray(384)
            for (n in flags) digits[n / 4] = digits[n / 4] or (1 shl n % 4)
            return State(flags = digits.joinToString("") { it.toString(16) })
        }
        fun next(vararg flags: Int) = Guide.now(after(*flags))!!.done.single()
        assertEquals(0x26, next())
        // The towers in any order; a later step that is over takes with it the ones before.
        assertEquals(0x101, next(0x21))
        assertEquals(0x101, next(0x21, 0x103))
        assertEquals(0x105, next(0x21, 0x103, 0x101))
        assertEquals(0x2D, next(0x29))
        // The five stones: what is left of them.
        assertEquals(0x5FE, next(0xB8, 0x180, 0x178, 0x172, 0xE0))
        assertEquals(0x186, next(0xB8, 0x180, 0x178, 0x172, 0xE0, 0x5FE))
        assertNull(Guide.now(after(0x1B4)))
        // The bosses, just before each of them, and nobody after the last step.
        assertEquals(60, Guide.boss(after(0x02D))?.monster)
        assertEquals(67, Guide.boss(after(0x072))?.monster)
        assertNull(Guide.boss(after()))
        assertNull(Guide.boss(after(0x1B4)))
        assertEquals(1, Guide.warnings(after(0x74)).size)
        assertTrue(Guide.warnings(after(0x74, 0x15D)).isEmpty() && Guide.warnings(after()).isEmpty())
        assertEquals(Guide.steps.size, Guide.steps.map { it.done }.distinct().size)
        for (step in Guide.steps) step.at?.let { assertTrue(it.x in 0..255 && it.y in 0..255) }
    }

    @Test
    fun romAsItComes() {
        assertArrayEquals(rom, Files.romIn(rom.inputStream()))
        assertArrayEquals(rom, Files.romIn((ByteArray(512) + rom).inputStream()))
        val zip = ByteArrayOutputStream().also { out ->
            ZipOutputStream(out).use {
                it.putNextEntry(ZipEntry("read me.txt")); it.write(1)
                it.putNextEntry(ZipEntry("x/game.sfc")); it.write(rom)
            }
        }.toByteArray()
        assertArrayEquals(rom, Files.romIn(zip.inputStream()))
        assertNull(Files.romIn(ByteArray(1000).inputStream()))
        assertNull(Files.romIn(ByteArray(0).inputStream()))
    }

    @Test
    fun eachLanguageApart() {
        assertNull(files.take(rom.inputStream()) { "" })
        assertEquals(emptyList<String>(), files.languages())
        assertEquals("en" to false, files.take(rom.inputStream()) { "en" })
        assertEquals("es" to false, files.take(rom.inputStream()) { "es" })
        assertEquals(listOf("es", "en"), files.languages())
        assertTrue(files.save("es") != files.save("en") && files.state("es", Slot.QUICK) != files.state("en", Slot.QUICK))
        // The emulator writes "<prefix>0" to "<prefix>2".
        assertEquals(files.autosavePrefix("es") + "0", files.state("es", Slot.AUTO_1).path)
    }

    @Test
    fun goingOnNeverUndoesASave() {
        assertFalse(files.canContinue("es"))
        val last = files.state("es", Slot.LAST)
        last.writeBytes(byteArrayOf(1))
        assertFalse(files.canContinue("es"))
        java.io.File("${last.path}.sram").writeBytes(byteArrayOf(5))
        assertTrue(files.canContinue("es"))
        files.save("es").writeBytes(byteArrayOf(5))
        assertTrue(files.canContinue("es"))
        files.save("es").writeBytes(byteArrayOf(6))
        assertFalse(files.canContinue("es"))
    }

    @Test
    fun savesOfOthers() {
        val save = ByteArray(Files.SAVE_SIZE) { (it % 251).toByte() }
        assertArrayEquals(save, Files.saveIn(save))
        assertArrayEquals(save, Files.saveIn(save + ByteArray(24576)))
        assertArrayEquals(save, Files.saveIn(save + save))
        assertArrayEquals(save, Files.saveIn(ByteArray(512) + save))
        assertNull(Files.saveIn(ByteArray(Files.SAVE_SIZE)))
        assertNull(Files.saveIn(save + ByteArray(8192) { it.toByte() }))
        files.save("es").writeBytes(byteArrayOf(9))
        files.replaceSave("es", save)
        assertArrayEquals(save, files.save("es").readBytes())
        assertArrayEquals(byteArrayOf(9), java.io.File("${files.save("es").path}.before").readBytes())
    }

    /** The player without a console: what goes after what, and how long. */
    @Test
    fun theJukebox() {
        val said = ArrayList<String>()
        var now = IntArray(20)
        val sound = object : Sound {
            override fun play(song: Int, until: Int) { said += "play $song $until"; now = IntArray(20).also { it[0] = song } }
            override fun hold(on: Boolean) { said += "hold $on" }
            override fun until(ms: Int) { said += "until $ms" }
            override fun seek(ms: Int) { said += "seek $ms" }
            override fun sounding() = now
        }
        val songs = Track.entries
        assertEquals((1..58).toList() - 56, songs.map { it.number }.sorted())
        // The first ends; the second goes round in 20 s, the third in 90.
        val lengths = List(59) { "30000\t-1" }.toMutableList()
        lengths[songs[1].number] = "20000\t0"
        lengths[songs[2].number] = "100000\t10000"
        val box = Jukebox(sound, lengths.joinToString("\n") + "\n", kotlin.random.Random(1))
        assertEquals(listOf(30_000, 65_000, 195_000), songs.take(3).map { box.total(it) })

        box.toggle()
        fun told(vararg what: String) = assertEquals(what.toList(), said.toList().also { said.clear() })
        told("play ${songs[0].number} 0")
        now[1] = 30_000
        now[2] = 1
        box.tick()
        told("play ${songs[1].number} 65000")
        now[1] = 25_000
        now[4] = 127
        box.tick()
        assertEquals(25_000, box.shown)
        assertEquals(1f, box.levels[0])
        box.nextRepeat()  // the same one for ever
        told("until 0")
        assertEquals(5_000 to 20_000, box.shown to box.end)
        box.nextRepeat()
        told("until 65000")
        assertEquals(Repeat.NO, box.repeat)
        box.previous()  // from the beginning, and then the one before
        box.previous()
        told("play ${songs[1].number} 65000", "play ${songs[0].number} 0")
        now[1] = 9_000
        box.tick()
        box.rest()
        box.wake()
        told("hold true", "play ${songs[0].number} 0", "seek 9000", "hold true")
        box.toggle()
        told("hold false")

        box.mix()  // each one once, and with no repeating it stops there
        val heard = mutableListOf(box.track)
        while (true) {
            now[2] = 1
            box.tick()
            if (!box.playing) break
            heard += box.track
        }
        assertEquals(songs.toSet() to songs.size, heard.toSet() to heard.size)
        said.clear()
        box.choose(songs[7])
        told("play ${songs[7].number} ${box.total().takeIf { songs[7].number in listOf(songs[1].number, songs[2].number) } ?: 0}")
    }

    @Test
    fun sayings() {
        val file = java.io.File.createTempFile("said", null).also { it.delete() }
        val log = Sayings(file)
        log.add("10\tKrista\tNaomi\tHola\n10\tKrista\t\tNada\nroto\n")
        log.add("10\tKrista\tNaomi\tHola\n")
        assertEquals(listOf("Nada", "Hola"), log.lines().map { it.text })
        assertEquals("Naomi", Sayings(file).lines().last().who)
        log.add((1..300).joinToString("") { "1\tA\t\t$it\n" })
        assertEquals(Sayings.MOST, Sayings(file).lines().size)
        assertEquals("300", Sayings(file).lines().last().text)
    }

    @Test
    fun foes() {
        fun foe(n: Int, life: Int, x: Int, most: Int = 10) = Foe(n, life, most, 1, x, 0)
        assertEquals(2, Foe.of(listOf(foe(1, 10, 5), foe(2, 3, 100)))?.number)
        assertEquals(1, Foe.of(listOf(foe(1, 10, 50), foe(2, 10, 100)))?.number)
        assertEquals(null, Foe.of(listOf(foe(1, 10, 160), foe(74, 5, 1), foe(5, 0, 1, 0))))
        val s = State.of("s\t1\nh\tArk\ne\t30\t40\t88\t7\t-12\t4\n")
        assertEquals("Ark", s.hero)
        assertEquals(Foe(30, 40, 88, 7, -12, 4), s.foes.single())
        for (language in listOf("es", "en")) {
            Texts.language = language
            for (n in 1..98) assertTrue(Foe(n, 1, 1, 1, 0, 0).name.isNotEmpty())
        }
    }

    @Test
    fun fight() {
        val fight = Fight()
        fun see(now: Long, vararg foes: Foe) = fight.see(State(playing = true, map = 9, foes = foes.toList()), now)
        val hurt = Foe(5, 9, 23, 4, 30, 0)
        val other = Foe(6, 10, 10, 1, 40, 0)
        assertEquals(hurt, see(0, hurt, other))
        assertEquals(hurt, see(300, other))  // it flickers
        assertEquals(7, see(600, hurt.copy(life = 7))?.life)
        assertEquals(7, see(700)?.life)
        assertEquals(0, see(800, hurt.copy(life = 0))?.life)  // it falls
        assertEquals(0, see(1000, other)?.life)
        assertEquals(other, see(2000, other))
        assertEquals(other, see(6000, other.copy(x = 160)))  // far, but it has not been long
        assertEquals(null, see(11000, other.copy(x = 160)))
        see(12000, hurt)
        assertEquals(null, see(14000))  // between two looks
        see(15000, hurt)
        assertEquals(null, fight.see(State(playing = true, map = 10), 15100))
    }
}
