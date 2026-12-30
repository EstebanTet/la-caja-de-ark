package com.lacajadeark

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.Canvas
import android.os.Looper
import android.view.MotionEvent
import android.view.View
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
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
        override fun picture(name: String) = File(dir, name).takeIf { it.exists() }?.let { bitmapOf(it.readBytes()) }
        override fun describe(thing: Int) = File(dir, "tales").takeIf { it.exists() }?.readLines()?.getOrNull(thing).orEmpty()
    }

    private object Quiet : PanelView.Actions {
        override fun quickSave() = Unit
        override fun quickLoad() = Unit
        override fun nextSpeed() = Unit
        override fun rewind(on: Boolean) = Unit
        override val speed = 1
        override fun act(deed: Deed, thing: Int, then: (Answer) -> Unit) = then(Answer.DONE)
        override fun openSave() = Unit
        override fun openLoad() = Unit
        override fun openOptions() = Unit
        override fun openOldBox() = Unit
        override fun restart() = Unit
        override fun exit(save: Boolean) = Unit
        override fun closeMenu() = Unit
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

    private fun touch(view: View, x: Float, y: Float) {
        for (action in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP)) {
            view.dispatchTouchEvent(MotionEvent.obtain(0, 0, action, x * 4, y * 4, 0))
        }
    }

    @Test
    fun panel() {
        assumeTrue(moments.isNotEmpty())
        for (moment in moments) {
            val game = Saved(moment)
            Texts.language = State.of(game.text()).language
            val view = PanelView(activity, game, { File(activity.cacheDir, "$it.png") }, Quiet)
            view.art = Art(game, null, Texts.language == "es")
            activity.setContentView(view)
            view.start()
            Thread.sleep(150)
            shadowOf(Looper.getMainLooper()).idle()
            val pages = if (moment.name.startsWith("full")) listOf("mapa", "objetos", "equipo", "magia", "mas") else listOf("mapa")
            pages.forEachIndexed { i, page ->
                shoot(view, 1240, 1080, "${moment.name}-$page")
                touch(view, 62f * (i + 1) + 31, 240f)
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

    @Test
    fun touchPad() {
        assumeTrue(moments.isNotEmpty())
        val pad = TouchPad(activity, { _, _ -> }, {}).apply { art = Art(Saved(moments[0]), null, true) }
        shoot(pad, 1920, 1080, "mando")
        pad.dispatchTouchEvent(MotionEvent.obtain(0, 0, MotionEvent.ACTION_DOWN, 500f, 700f, 0))
        pad.dispatchTouchEvent(MotionEvent.obtain(0, 9, MotionEvent.ACTION_MOVE, 580f, 640f, 0))
        shoot(pad, 1920, 1080, "mando-tocado")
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

    @Test
    fun menus() {
        assumeTrue(moments.isNotEmpty())
        val game = Saved(moments[0])
        for (language in listOf("es", "en")) {
            Texts.language = language
            val art = Art(game, null, language == "es")
            val menu = MenuView(activity).apply { this.art = art; start = true }
            menu.open(MenuView.Page("") { listOf(Say.CONTINUE, Say.START, Say.LOAD, Say.OPTIONS, Say.EXIT).map { MenuView.Row(Texts(it)) } })
            shoot(menu, 1920, 1080, "menu-inicio-$language")
            menu.start = false
            menu.only(MenuView.Page(Texts(Say.OPTIONS)) {
                listOf(
                    MenuView.Row(Texts(Say.LANGUAGE), "Español"), MenuView.Row(Texts(Say.FILTER), Texts(Say.PIXEL)), MenuView.Row(Texts(Say.BORDER), Texts(Say.HALL)),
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
            menu.only(MenuView.Page(Texts(Say.LOAD)) {
                Slot.entries.map { MenuView.Row(it.title, "30/12/26 18:42", picture = { game.picture("box") }) }
            })
            menu.say("${Texts(Say.SAVED)}: ${Slot.QUICK.title}")
            shoot(menu, 1920, 1080, "menu-cargar-$language")
        }
        val art = Art(game, null, true)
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
