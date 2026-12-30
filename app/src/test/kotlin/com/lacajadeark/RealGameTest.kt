package com.lacajadeark

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.SurfaceTexture
import android.os.Looper
import android.view.Surface
import android.view.View
import org.junit.Assert.assertEquals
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
        Thread.sleep(500)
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
            override fun act(deed: Deed, thing: Int, then: (Answer) -> Unit) = Unit
            override fun openSave() = Unit
            override fun openLoad() = Unit
            override fun openOptions() = Unit
            override fun openOldBox() = Unit
            override fun restart() = Unit
            override fun exit(save: Boolean) = Unit
            override fun closeMenu() = Unit
        })
        panel.art = Art(Core, null, true)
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
}
