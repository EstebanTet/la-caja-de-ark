package com.lacajadeark

import android.graphics.Bitmap
import android.graphics.Canvas
import android.app.Activity
import android.content.ClipData
import android.content.Intent
import android.net.Uri
import android.os.Looper
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.android.controller.ActivityController
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import org.robolectric.shadows.ShadowDisplayManager
import org.robolectric.shadows.ShadowSystemClock
import java.io.File
import java.time.Duration

/** The whole upper screen over an emulator that plays nothing (src/test/cpp/fake.cpp); without it, nothing is tried. */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [34], qualifiers = "es-w960dp-h540dp-land-xhdpi")
class GameActivityTest {
    private val log = System.getenv("ARK_FAKE_LOG")?.let(::File)
    private lateinit var control: ActivityController<GameActivity>
    private val game get() = control.get()

    @Before
    fun open() {
        assumeTrue(log != null)
        log!!.writeText("")
        ShadowDisplayManager.addDisplay("w310dp-h270dp-xxxhdpi")
        Updates.setAuto(org.robolectric.RuntimeEnvironment.getApplication(), false)  // no network here
        // Here the menu and the spell have a key, as whoever wants it may give them.
        org.robolectric.RuntimeEnvironment.getApplication().getSharedPreferences("settings", 0).edit().putInt("key_MENU", l2).putInt("key_PREVIOUS", 0)
            .putInt("key_SPELL", KeyEvent.KEYCODE_BUTTON_R2).putInt("key_NEXT", 0).commit()
        control = Robolectric.buildActivity(GameActivity::class.java).setup()
        settle()
    }

    @After
    fun close() {
        if (::control.isInitialized && !game.isDestroyed) control.pause().stop().destroy()
    }

    private val paper = android.graphics.Canvas(android.graphics.Bitmap.createBitmap(64, 64, android.graphics.Bitmap.Config.ARGB_8888))

    /** Here nothing is drawn by itself, and the menu goes by what it has drawn. */
    private fun draw() {
        val below = org.robolectric.shadows.ShadowDialog.getLatestDialog()?.window?.decorView
        for (view in listOfNotNull(game.window.decorView, below)) view.draw(paper)
    }

    private fun settle() {
        repeat(12) {
            Thread.sleep(8)
            shadowOf(Looper.getMainLooper()).idle()
        }
        draw()
    }

    private fun said() = log!!.readLines().also { log.writeText("") }

    private fun key(code: Int, vararg actions: Int = intArrayOf(KeyEvent.ACTION_DOWN, KeyEvent.ACTION_UP)) {
        ShadowSystemClock.advanceBy(Duration.ofMillis(300))
        for (a in actions) game.dispatchKeyEvent(KeyEvent(0, 0, a, code, 0, 0, 0, 0, 0, InputDevice.SOURCE_GAMEPAD))
        settle()
    }

    private fun down(times: Int) = repeat(times) { key(KeyEvent.KEYCODE_DPAD_DOWN) }

    /** Down the list to that row, wherever it is. */
    private fun reach(row: Say) {
        val menu = views().filterIsInstance<MenuView>().single()
        for (n in 0..40) if (menu.chosen == Texts(row)) return else down(1)
        throw AssertionError("$row is not there")
    }

    private val a = KeyEvent.KEYCODE_BUTTON_A
    private val b = KeyEvent.KEYCODE_BUTTON_B
    private val l2 = KeyEvent.KEYCODE_BUTTON_L2

    /** Chooses the files as the player would: [letters] is the language of each. */
    private fun bring(letters: String) {
        val uris = letters.map { letter ->
            Uri.parse("content://roms/$letter").also {
                shadowOf(RuntimeEnvironment.getApplication().contentResolver).registerInputStream(it, ByteArray(Files.SIZE) { letter.code.toByte() }.inputStream())
            }
        }
        val data = Intent().apply {
            clipData = ClipData.newRawUri("", uris[0]).also { c -> uris.drop(1).forEach { c.addItem(ClipData.Item(it)) } }
        }
        val asked = shadowOf(game).nextStartedActivityForResult
        shadowOf(game).receiveResult(asked.intent, Activity.RESULT_OK, data)
        repeat(6) { settle() }
    }

    /** A new game, with everything new; the first steps are told elsewhere. */
    private fun begin() {
        game.newcomer = false
        key(a)
        key(a)
    }

    private fun withGame(letters: String = "s") {
        key(a)
        bring(letters)
        said()
    }

    @Test
    fun aFileThatIsNotTheGame() {
        key(a)
        bring("x")
        assertFalse(said().any { it.startsWith("start") })
        key(a)
        assertEquals(Intent.ACTION_OPEN_DOCUMENT, shadowOf(game).nextStartedActivityForResult.intent.action)
    }

    @Test
    fun twoWaysToBegin() {
        withGame()
        key(a)
        said()
        down(1)
        key(a)
        panelReads()
        said().let { assertTrue("$it", "climb 0" in it && "ease 0" in it && it.any { l -> l.startsWith("start") }) }
        val panel = org.robolectric.shadows.ShadowDialog.getLatestDialog()
        assertTrue(panel != null && game.newcomer)
        // The steps are passed with the menu open.
        key(l2)
        repeat(4) { key(a) }
        assertFalse(game.newcomer)
    }

    @Test
    fun playPauseSaveAndGoOn() {
        withGame()
        begin()
        panelReads()
        assertTrue(said().let { it.contains("start terranigma-es.sfc") && it.contains("go") })
        // The console's buttons: A is bit 8, up is bit 4.
        key(a, KeyEvent.ACTION_DOWN)
        key(KeyEvent.KEYCODE_DPAD_UP, KeyEvent.ACTION_DOWN)
        key(a, KeyEvent.ACTION_UP)
        key(KeyEvent.KEYCODE_DPAD_UP, KeyEvent.ACTION_UP)
        assertEquals(listOf("buttons 256", "buttons 272", "buttons 16", "buttons 0"), said())
        key(KeyEvent.KEYCODE_BUTTON_THUMBL)
        assertEquals(listOf("rewind", "forward"), said())
        key(KeyEvent.KEYCODE_BUTTON_THUMBR)
        assertEquals(listOf("speed 2", "speed 1"), said())
        // The menu, on its last page: Save, slot 1.
        key(l2)
        assertTrue("pause" in said())
        key(a)
        down(1)
        key(a)
        assertTrue(said().let { it.contains("save es.s1") && it.last() == "go" })
        // Save and exit; then the first thing is to go on.
        key(l2)
        down(3)
        key(a)
        assertTrue(said().let { it.contains("save es.last") && it.contains("stop") })
        key(a)
        assertTrue(said().let { it.contains("start terranigma-es.sfc") && it.contains("load es.last") && it.last() == "go" })
    }

    /** One press would take away all that has been played since: it asks, and the first answer is no. */
    @Test
    fun quickLoadAsks() {
        withGame()
        begin()
        game.quickLoad()  // nothing kept yet
        settle()
        assertTrue(said().none { it.startsWith("load") || it == "pause" })
        game.quickSave()
        settle()
        assertTrue("save es.quick" in said())
        for (times in 0..1) {
            ShadowSystemClock.advanceBy(Duration.ofMillis(300))
            game.quickLoad()
            settle()
            assertEquals(listOf("pause"), said().filter { it == "pause" || it.startsWith("load") })
            key(if (times == 0) a else b)
            assertTrue(said().let { all -> all.last() == "go" && all.none { it.startsWith("load") } })
        }
        ShadowSystemClock.advanceBy(Duration.ofMillis(300))
        game.quickLoad()
        settle()
        down(1)
        key(a)
        assertTrue(said().let { it.contains("load es.quick") && it.last() == "go" })
    }

    @Test
    fun theSamePressToldTwice() {
        withGame()
        begin()
        said()
        ShadowSystemClock.advanceBy(Duration.ofMillis(300))
        // The trigger comes as a key and as an axis.
        game.dispatchKeyEvent(KeyEvent(0, 0, KeyEvent.ACTION_DOWN, l2, 0, 0, 0, 0, 0, InputDevice.SOURCE_GAMEPAD))
        ShadowSystemClock.advanceBy(Duration.ofMillis(20))
        axis(MotionEvent.AXIS_LTRIGGER, 1f)
        game.dispatchKeyEvent(KeyEvent(0, 0, KeyEvent.ACTION_UP, l2, 0, 0, 0, 0, 0, InputDevice.SOURCE_GAMEPAD))
        axis(MotionEvent.AXIS_LTRIGGER, 0f)
        settle()
        assertEquals("pause", said().last())
        key(b)
        assertEquals("go", said().last())
        axis(MotionEvent.AXIS_X, -1f)
        assertEquals("buttons 64", said().last())
        axis(MotionEvent.AXIS_X, 0f)
        assertEquals("buttons 0", said().last())
    }

    private fun axis(which: Int, value: Float) {
        val p = MotionEvent.PointerProperties().apply { id = 0 }
        val c = MotionEvent.PointerCoords().apply { setAxisValue(which, value) }
        game.dispatchGenericMotionEvent(MotionEvent.obtain(0, 0, MotionEvent.ACTION_MOVE, 1, arrayOf(p), arrayOf(c), 0, 0, 1f, 1f, 0, 0, InputDevice.SOURCE_JOYSTICK, 0))
    }

    @Test
    fun twoLanguages() {
        withGame("es")
        assertEquals("es", Texts.language)
        down(2)
        key(a)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals("en", Texts.language)
        key(b)
        begin()
        assertTrue("start terranigma-en.sfc" in said())
    }

    @Test
    fun anotherButton() {
        withGame()
        down(2)
        key(a)
        reach(Say.BUTTONS)
        key(a)
        // A, that was the pad's A, now is its Y; and Y takes what A had.
        key(a)
        key(KeyEvent.KEYCODE_BUTTON_Y)
        key(b)
        key(b)
        key(KeyEvent.KEYCODE_DPAD_UP)
        key(KeyEvent.KEYCODE_DPAD_UP)
        begin()
        said()
        key(KeyEvent.KEYCODE_BUTTON_Y)
        assertEquals(listOf("buttons 256", "buttons 0"), said())
        key(a)
        assertEquals(listOf("buttons 2", "buttons 0"), said())
    }

    private val r1 = KeyEvent.KEYCODE_BUTTON_R1
    private val select = KeyEvent.KEYCODE_BUTTON_SELECT
    private val start = KeyEvent.KEYCODE_BUTTON_START

    /** The state comes from a thread of its own. */
    private fun panelReads() = repeat(5) {
        Thread.sleep(40)
        settle()
    }

    @Test
    fun oneMenuForAll() {
        withGame()
        begin()
        panelReads()
        said()
        // Select is the game's: it opens its own box.
        key(select)
        said().let { assertTrue("$it", "buttons 4" in it && "pause" !in it) }
        key(start)
        assertEquals("pause", said().last())
        key(r1)
        key(a)
        key(a)
        // The bulb is used, and the game goes on to see it.
        assertTrue(said().let { it.first() == "act 0 16" && it.last() == "go" })
        // The next thing goes to the button X; the menu stays.
        key(start)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        key(a)
        down(1)
        key(a)
        assertEquals(listOf("act 1 48"), said().filter { it.startsWith("act") || it == "go" })
        // To throw it away it asks first.
        down(1)
        key(a)
        assertTrue(said().none { it.startsWith("act") })
        key(a)
        assertEquals(listOf("act 2 48"), said().filter { it.startsWith("act") })
        // B goes back from the thing, and then closes.
        key(a)
        key(b)
        assertFalse("go" in said())
        key(b)
        assertEquals("go", said().last())
        key(start)
        key(r1)
        key(r1)
        key(a)
        key(a)
        assertTrue(said().let { it.contains("act 3 1") && it.last() == "go" })
    }

    /** The right stick casts without any menu; the weapon has no key until it is given one, but it has a finger. */
    @Test
    fun spellAndWeaponAtOnce() {
        withGame()
        begin()
        panelReads()
        said()
        key(KeyEvent.KEYCODE_BUTTON_R2)
        assertEquals(listOf("act 3 1"), said().filter { it.startsWith("act") })
        // He has a spell, and no weapon to change to: on the screen, only the button of the first.
        val pad = game.javaClass.getDeclaredField("pad").apply { isAccessible = true }.get(game) as TouchPad
        game.runOnUiThread { pad.visibility = android.view.View.VISIBLE; pad.asleep = false }
        repeat(20) { if (pad.idle.size == 2) { Thread.sleep(60); settle() } }
        assertEquals(setOf(Button.WEAPON), pad.idle)
        // Only one weapon, and in the hand: to ask for it again would take it off.
        game.runOnUiThread { game.javaClass.getDeclaredMethod("touched", Button::class.java, Boolean::class.java).apply { isAccessible = true }.invoke(game, Button.WEAPON, true) }
        settle()
        assertTrue(said().none { it.startsWith("act") })
    }

    /** The two things at the sides of the button X: they go to it with a button, and are never taken off by it. */
    @Test
    fun twoThingsAtHand() {
        withGame()
        begin()
        panelReads()
        said()
        fun ask(button: Button): List<String> {
            game.runOnUiThread { game.javaClass.getDeclaredMethod("touched", Button::class.java, Boolean::class.java).apply { isAccessible = true }.invoke(game, button, true) }
            settle()
            return said().filter { it.startsWith("act") }
        }
        assertTrue(ask(Button.ITEM_1).isEmpty())
        game.keep(0, 48)
        game.keep(1, 50)
        assertEquals(listOf("act 1 48"), ask(Button.ITEM_1))
        assertTrue("there is none left", ask(Button.ITEM_2).isEmpty())
        assertEquals(48, game.kept(0))
    }

    @Test
    fun howHardAndHowBigTheLetters() {
        assertTrue(said().containsAll(listOf("letters 74", "telling 0", "climb 1", "mend 1", "mended")))
        withGame("es")
        begin()
        panelReads()
        key(l2)
        down(2)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        key(a)
        reach(Say.TRICKS)
        key(a)
        said()
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("climb 2"), said())
        down(1)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)  // running
        down(3)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)  // full life
        assertEquals(listOf("ease 96", "ease 97"), said())
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("ease 96"), said())
        key(b)
        reach(Say.TALKS)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf<String>(), said())
        key(a)  // what is said: the letters, how big, their colour, that of the window and the translation
        key(KeyEvent.KEYCODE_DPAD_LEFT)  // Krista is the first: before it, those of the game as they were
        assertEquals(listOf("windows 0 16777215", "face 0"), said())
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("windows 0 16777215", "face 1"), said())
        down(2)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("letters 60"), said())
        down(1)  // how fast it is written, and whether it sounds
        key(KeyEvent.KEYCODE_DPAD_LEFT)
        assertEquals(listOf("telling 3"), said())
        down(1)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("telling 3 mute"), said())
        down(1)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("windows 0 ${Writing.CREAM.color}"), said())
        down(1)
        key(KeyEvent.KEYCODE_DPAD_LEFT)  // paper: what is written on it, dark
        assertEquals(listOf("windows 2 ${Writing.CREAM.onLight}"), said())
        down(1)  // mended unless somebody wants it as it was
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("not mended"), said().filter { it.endsWith("mended") })
    }

    @Test
    fun leavingTheAppKeepsTheMoment() {
        withGame()
        begin()
        said()
        control.pause().stop()
        settle()
        assertEquals(listOf("pause", "save es.last"), said().filter { it.startsWith("pause") || it.startsWith("save") })
        control.restart().start().resume()
        settle()
        assertTrue("go" in said())
        // With the menu open it comes back open.
        key(start)
        said()
        control.pause().stop()
        control.restart().start().resume()
        settle()
        assertFalse("go" in said())
        key(b)
        assertEquals("go", said().last())
    }

    @Test
    fun panelOnTheOtherScreen() {
        val shown = org.robolectric.shadows.ShadowDialog.getLatestDialog()
        assertTrue(shown is android.app.Presentation && shown.isShowing)
        assertTrue(shown.window!!.attributes.flags and android.view.WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE != 0)
    }

    @Test
    fun theBorders() {
        withGame()
        val border = views().filterIsInstance<BorderView>().single()
        val menu = views().filterIsInstance<MenuView>().single()
        assertEquals(Border.CHEST, border.border)
        // Options, and in them the borders.
        begin()
        panelReads()
        key(l2)
        down(2)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        key(a)
        reach(Say.BORDER)
        key(a)
        // Each one is seen while going down; B leaves the one there was.
        down(2)
        assertEquals(Border.UNDERWORLD, border.border)
        key(b)
        assertEquals(Border.CHEST, border.border)
        assertTrue(menu.isOpen)
        key(a)
        down(6)
        key(a)
        assertEquals(Border.MOUNTAIN, border.border)
        // Leaving all at once in the middle keeps the one chosen.
        key(a)
        down(1)
        assertEquals(Border.FORTRESS, border.border)
        key(l2)
        assertFalse(menu.isOpen)
        assertEquals(Border.MOUNTAIN, border.border)
    }

    @Test
    fun thePicture() {
        withGame()
        begin()
        panelReads()
        key(l2)
        down(2)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        key(a)
        reach(Say.FILTER)
        said()
        // The app's own drawing, with light and without; the moments in between only with it.
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("shader @big"), said().filter { it.startsWith("shader") })
        down(1)  // the drawings: as in the game, and drawn again
        assertTrue(Drawn.on)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertFalse(Drawn.on)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertTrue(Drawn.on)
        down(1)  // the places
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("not painted"), said().filter { it.endsWith("painted") })
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("painted"), said().filter { it.endsWith("painted") })
        down(1)  // Ark
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("undressed"), said().filter { it.endsWith("dressed") })
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("dressed"), said().filter { it.endsWith("dressed") })
        down(1)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("not smooth"), said().filter { it.endsWith("smooth") })
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("smooth"), said().filter { it.endsWith("smooth") })
    }

    @Test
    fun theShape() {
        assertEquals(listOf("wide"), said().filter { it == "wide" || it == "narrow" }.distinct())
        withGame()
        val surface = views().filterIsInstance<android.view.ViewGroup>().map { it.getChildAt(0) }.filterIsInstance<android.view.SurfaceView>().single()
        assertEquals(1920 to 1080, surface.width to surface.height)
        begin()
        panelReads()
        key(l2)
        down(2)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        key(a)
        reach(Say.SHAPE)
        said()
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("narrow"), said())
        game.window.decorView.run {
            measure(android.view.View.MeasureSpec.makeMeasureSpec(1920, android.view.View.MeasureSpec.EXACTLY), android.view.View.MeasureSpec.makeMeasureSpec(1080, android.view.View.MeasureSpec.EXACTLY))
            layout(0, 0, 1920, 1080)
        }
        assertEquals(1440 to 1080, surface.width to surface.height)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals(listOf("wide"), said())
    }

    /** All as the console showed it, and back to what had been chosen. */
    @Test
    fun theTwoVersions() {
        withGame("es")
        begin()
        panelReads()
        said()
        val border = views().filterIsInstance<BorderView>().single()
        val chosen = border.border
        key(l2)
        // The ball at the corner of the lower screen.
        fun ball() {
            val view = lower()
            val k = view.height / 270f
            for (act in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP)) view.dispatchTouchEvent(MotionEvent.obtain(0, 0, act, view.width - 10 * k, 10 * k, 0))
            settle()
        }
        ball()
        assertTrue(game.asMade)
        val old = said()
        assertTrue(old.toString(), old.containsAll(listOf("not smooth", "not painted", "undressed", "letters 100", "not mended", "face 0", "narrow")))
        assertTrue(old.any { it.startsWith("shader ") && "@" !in it } || "shader" in old.map { it.trim() })
        assertEquals(Border.BLACK, border.border)
        assertFalse(Drawn.on)
        ball()
        assertFalse(game.asMade)
        val new = said()
        assertTrue(new.toString(), new.containsAll(listOf("shader @light", "smooth", "painted", "dressed", "letters 74", "mended", "face 1", "wide")))
        assertEquals(chosen, border.border)
        assertTrue(Drawn.on)
    }

    // ---- with only one screen ----

    private fun alone() {
        close()
        ShadowDisplayManager.removeDisplay(game.getSystemService(android.hardware.display.DisplayManager::class.java).displays.last().displayId)
        control = Robolectric.buildActivity(GameActivity::class.java).setup()
        settle()
        withGame()
        begin()
        panelReads()
        repeat(5) { panelReads() }
        said()
    }

    private fun views() = (game.findViewById<android.view.ViewGroup>(android.R.id.content).getChildAt(0) as android.view.ViewGroup).let { all -> List(all.childCount) { all.getChildAt(it) } }

    @Test
    fun theMenuComesOverTheGame() {
        alone()
        val over = views().filterIsInstance<PanelView>().single()
        val pad = views().filterIsInstance<TouchPad>().single()
        assertEquals(android.view.View.GONE, over.visibility)
        key(start)
        assertEquals(android.view.View.VISIBLE, over.visibility)
        assertEquals(android.view.View.GONE, pad.visibility)
        key(r1)
        key(a)
        key(a)
        assertTrue(said().let { it.contains("act 0 16") && it.last() == "go" })
        assertEquals(android.view.View.GONE, over.visibility)
    }

    private fun lower(): PanelView {
        fun find(v: android.view.View): PanelView? = v as? PanelView ?: (v as? android.view.ViewGroup)?.let { g -> (0 until g.childCount).firstNotNullOfOrNull { find(g.getChildAt(it)) } }
        return find(org.robolectric.shadows.ShadowDialog.getLatestDialog().window!!.decorView)!!
    }

    /** Start brings what the lower screen has to the main one, with the same page, and gives it back. */
    @Test
    fun startBringsThePanelUp() {
        withGame()
        begin()
        panelReads()
        val over = views().filterIsInstance<PanelView>().single()
        val below = lower()
        said()
        key(start)
        said().let { assertTrue("$it", it.last() == "pause" && it.none { l -> l.startsWith("buttons") && l != "buttons 0" }) }
        assertTrue(over.open && over.visibility == android.view.View.VISIBLE && !below.open && below.visibility == android.view.View.INVISIBLE)
        // Below, the game, as it stopped; and what comes black, from a window just made, does not count.
        val still = (below.parent as android.view.ViewGroup).getChildAt(1) as StillView
        assertEquals(android.view.View.VISIBLE, still.visibility)
        val from = (views().first() as android.view.ViewGroup).getChildAt(0) as android.view.SurfaceView
        fun one(color: Int) = android.graphics.Bitmap.createBitmap(96, 54, android.graphics.Bitmap.Config.ARGB_8888).apply { eraseColor(color) }
        val scene = one(0xFF406080.toInt())
        still.took(from, scene, android.view.PixelCopy.SUCCESS)
        still.took(from, one(0xFF000000.toInt()), android.view.PixelCopy.SUCCESS)
        still.took(from, one(-1), android.view.PixelCopy.ERROR_TIMEOUT)
        assertTrue(still.picture === scene)
        System.getenv("ARK_SHOTS")?.let { dir ->
            val seen = android.graphics.Bitmap.createBitmap(still.width, still.height, android.graphics.Bitmap.Config.ARGB_8888)
            still.draw(android.graphics.Canvas(seen))
            File(dir, "abajo.png").outputStream().use { seen.compress(android.graphics.Bitmap.CompressFormat.PNG, 100, it) }
        }
        key(r1)
        key(a)
        key(a)
        assertTrue(said().let { it.contains("act 0 16") && it.last() == "go" })
        assertTrue(!over.open && over.visibility == android.view.View.GONE && below.visibility == android.view.View.VISIBLE)
        assertTrue(still.visibility == android.view.View.GONE && still.picture == null)
        // The same button closes it; that of the menu opens it below.
        key(start)
        key(start)
        assertEquals("go", said().last())
        key(l2)
        assertTrue(below.open && !over.open)
        key(b)
        // It was up when the app was left: it comes back open, and nothing stays over the game.
        key(start)
        control.pause().stop()
        control.restart().start().resume()
        settle()
        assertTrue(!over.open && over.visibility == android.view.View.GONE && lower().open)
        key(b)
    }

    @Test
    fun startWithOneScreen() {
        alone()
        val over = views().filterIsInstance<PanelView>().single()
        key(KeyEvent.KEYCODE_BUTTON_START)
        assertTrue(over.open && over.visibility == android.view.View.VISIBLE)
        control.pause().stop()
        control.restart().start().resume()
        settle()
        assertTrue(over.open && over.visibility == android.view.View.VISIBLE)
        key(KeyEvent.KEYCODE_BUTTON_START)
        assertEquals(android.view.View.GONE, over.visibility)
    }

    private fun finger(pad: TouchPad, action: Int, vararg at: Pair<Float, Float>) {
        val p = Array(at.size) { i -> MotionEvent.PointerProperties().apply { id = i } }
        val c = Array(at.size) { i -> MotionEvent.PointerCoords().apply { x = at[i].first; y = at[i].second } }
        pad.dispatchTouchEvent(MotionEvent.obtain(0, 0, action, at.size, p, c, 0, 0, 1f, 1f, 0, 0, InputDevice.SOURCE_TOUCHSCREEN, 0))
        settle()
    }

    /** Before the game: a finger goes along the borders without choosing, the buttons go about the lists, and there is music. */
    @Test
    fun theMenuBeforeTheGame() {
        withGame()
        val menu = views().filterIsInstance<MenuView>().single()
        val pad = views().filterIsInstance<TouchPad>().single()
        val border = views().filterIsInstance<BorderView>().single()
        assertTrue(pad.asleep)
        // Options, that begin with the buttons on the screen: always.
        down(2)
        key(a)
        down(1)
        key(a)
        assertTrue(pad.onTrial && !pad.asleep)
        key(a)
        // It lights up but does nothing, and it is seen as it is chosen.
        finger(pad, MotionEvent.ACTION_DOWN, pad.layout.restX to pad.layout.restY + pad.layout.reach * .7f)
        finger(pad, MotionEvent.ACTION_UP, pad.layout.restX to pad.layout.restY + pad.layout.reach * .7f)
        val first = pad.layout.reach
        down(1)
        key(a)
        assertTrue(pad.layout.reach > first)
        // With the finger: along the bar, from the least to the most, and "Accept" keeps it and goes back.
        menu.draw(Canvas(Bitmap.createBitmap(menu.width, menu.height, Bitmap.Config.ARGB_8888)))
        fun finger(act: Int, at: Pair<Float, Float>) { menu.dispatchTouchEvent(MotionEvent.obtain(0, 0, act, at.first, at.second, 0)); settle(); menu.draw(Canvas(Bitmap.createBitmap(menu.width, menu.height, Bitmap.Config.ARGB_8888))) }
        fun kept() = game.getSharedPreferences("settings", 0).getInt("pad_cross", 100)
        val bar = menu.barOf(Texts(Say.TOUCH_CROSS))!!
        finger(MotionEvent.ACTION_DOWN, bar.left to bar.centerY())
        assertEquals(70, kept())
        finger(MotionEvent.ACTION_MOVE, bar.centerX() to bar.centerY() + bar.height() * 3)
        assertEquals(105, kept())
        finger(MotionEvent.ACTION_MOVE, bar.right + 400 to bar.centerY())
        finger(MotionEvent.ACTION_UP, bar.right + 400 to bar.centerY())
        assertEquals(140, kept())
        for (i in 0..1) finger(i, bar.left - bar.width() to bar.centerY())  // on its name nothing changes
        assertEquals(140, kept())
        key(KeyEvent.KEYCODE_DPAD_RIGHT)  // the most is the most
        assertEquals(140, kept())
        for (i in 0..1) finger(i, menu.rowOf(Texts(Say.ACCEPT))!!.let { it.centerX() to it.centerY() })
        assertFalse(pad.onTrial)
        assertEquals(Texts(Say.TOUCH), menu.chosen)
        assertEquals(140, kept())
        // And the arrow, in any list.
        for (i in 0..1) finger(i, menu.leavesAt().let { it.centerX() to it.centerY() })
        assertEquals(Texts(Say.OPTIONS), menu.chosen)
        key(a)
        down(1)
        assertFalse(pad.onTrial || pad.asleep)
        assertEquals(android.view.View.VISIBLE, pad.visibility)
        // The list is the finger's, through the buttons, and the strips at its sides theirs.
        val w = pad.width.toFloat()
        val h = pad.height.toFloat()
        assertFalse(pad.dispatchTouchEvent(MotionEvent.obtain(0, 0, MotionEvent.ACTION_DOWN, w / 2, h / 2, 0)))
        fun push(x: Float, y: Float) {
            finger(pad, MotionEvent.ACTION_DOWN, x to y)
            finger(pad, MotionEvent.ACTION_UP, x to y)
        }
        fun pull() = push(pad.layout.restX, pad.layout.restY + pad.layout.reach * .7f)
        fun at(b: Button) = pad.layout.keys.first { it.button == b }.let { it.x to it.y }
        // Down to the borders, and in.
        repeat(13) { pull() }
        at(Button.A).let { push(it.first, it.second) }
        assertEquals(Border.CHEST, border.border)
        // Along the list and no more; the first touch shows, the second keeps.
        fun on(action: Int, y: Float) {
            menu.dispatchTouchEvent(MotionEvent.obtain(0, 0, action, w / 2, y, 0))
            settle()
        }
        on(MotionEvent.ACTION_DOWN, h * .6f)
        on(MotionEvent.ACTION_MOVE, h * .6f - h / 270 * 19 * 7)
        on(MotionEvent.ACTION_UP, h * .6f - h / 270 * 19 * 7)
        val seen = border.border
        assertTrue(seen.ordinal in 5..8)
        // Two below the one that is on.
        on(MotionEvent.ACTION_DOWN, h * .6f + h / 270 * 38)
        on(MotionEvent.ACTION_UP, h * .6f + h / 270 * 38)
        val next = border.border
        assertFalse(next == seen)
        // It is on, and B still leaves the one there was.
        at(Button.B).let { push(it.first, it.second) }
        assertEquals(Border.CHEST, border.border)
        assertTrue(menu.isOpen)
        // The music is of the version that is played, and gives way to it.
        key(b)
        key(KeyEvent.KEYCODE_DPAD_UP)
        key(KeyEvent.KEYCODE_DPAD_UP)
        said()
        begin()
        panelReads()
        assertEquals(listOf("stop", "start terranigma-es.sfc"), said().filter { it.startsWith("st") })
    }

    @Test
    fun theMusicOfTheMenu() {
        key(a)
        bring("s")
        assertEquals(listOf("theme terranigma-es.sfc"), said().filter { it.startsWith("theme") || it == "stop" })
        // It stops with the app out of sight, and with the option.
        control.pause().stop()
        settle()
        assertTrue("stop" in said())
        control.start().resume()
        settle()
        assertTrue("theme terranigma-es.sfc" in said())
        down(2)
        key(a)
        reach(Say.MUSIC)
        key(a)
        assertEquals(listOf("stop"), said())
        key(a)
        assertEquals(listOf("theme terranigma-es.sfc"), said())
    }

    /** The player: its songs go about with the pad and the finger, and the menu's comes back, or silence. */
    @Test
    fun theMusicBox() {
        withGame()
        said()
        down(1)
        key(a)
        key(KeyEvent.KEYCODE_DPAD_LEFT)  // the last door of the museum
        key(a)
        val box = views().filterIsInstance<PlayerView>().single()
        assertEquals(listOf("play 29 0"), said().map { if (it.startsWith("play 29")) "play 29 0" else it })
        assertEquals(android.view.View.GONE, views().filterIsInstance<MenuView>().single().visibility)
        down(4)
        key(a)
        assertEquals(Track.CRYSTA, box.box.track)
        key(r1)
        key(KeyEvent.KEYCODE_BUTTON_L1)
        assertEquals(listOf("play 3", "play 13", "play 3"), said().filter { it.startsWith("play") }.map { it.substringBeforeLast(' ') })
        // Out of sight it is silent, and stays so until asked.
        control.pause().stop()
        settle()
        // (The panel lets go of its rewind key meanwhile, sooner or later than that.)
        said().filter { it != "forward" }.let { assertTrue("$it", "hold" in it && it.last() == "stop") }
        control.start().resume()
        settle()
        assertTrue("theme terranigma-es.sfc" in said())
        assertFalse(box.box.playing)
        key(b)
        assertEquals("play -1 0", said().last())
        assertTrue(views().none { it is PlayerView })
        assertEquals(android.view.View.VISIBLE, views().filterIsInstance<MuseumView>().single().visibility)
        key(b)
        // Whoever wants no music in the menu has it here all the same, and only here.
        down(1)
        key(a)
        reach(Say.MUSIC)
        key(a)
        key(b)
        said()
        key(KeyEvent.KEYCODE_DPAD_UP)
        key(a)
        key(KeyEvent.KEYCODE_DPAD_LEFT)
        key(a)
        assertTrue(said().let { it.first() == "theme terranigma-es.sfc" && it.last().startsWith("play 29") })
        // It goes on in the museum and in the menu, in a thin bar that covers nothing.
        fun strip() = views().filterIsInstance<MusicBar>().singleOrNull()
        key(b)
        assertEquals(emptyList<String>(), said())
        assertTrue(strip()!!.box.playing)
        for (kind in listOf(MuseumView::class.java, MenuView::class.java)) {
            settle()
            val view = views().first(kind::isInstance)
            assertEquals(strip()!!.layoutParams.height, (view.layoutParams as android.view.ViewGroup.MarginLayoutParams).bottomMargin)
            if (kind == MuseumView::class.java) key(b)
        }
        assertEquals(null, views().filterIsInstance<MuseumView>().singleOrNull())
        key(KeyEvent.KEYCODE_BUTTON_X)
        assertFalse(strip()!!.box.playing)
        key(KeyEvent.KEYCODE_BUTTON_Y)
        assertTrue(strip()!!.box.playing)
        said()
        fun press(part: MusicBar.Part) {
            val view = strip()!!
            view.draw(android.graphics.Canvas(android.graphics.Bitmap.createBitmap(maxOf(1, view.width), maxOf(1, view.height), android.graphics.Bitmap.Config.ARGB_8888)))
            val at = view.parts.getValue(part)
            for (what in listOf(android.view.MotionEvent.ACTION_DOWN, android.view.MotionEvent.ACTION_UP)) {
                view.dispatchTouchEvent(android.view.MotionEvent.obtain(0, 0, what, at.centerX() * view.scale, at.centerY() * view.scale, 0))
            }
            settle()
        }
        // Its title is the way back to the player, which goes on with the same song.
        val song = strip()!!.box.track
        press(MusicBar.Part.TITLE)
        assertEquals(null, strip())
        assertEquals(song, views().filterIsInstance<PlayerView>().single().box.track)
        assertEquals(emptyList<String>(), said())
        key(b)
        press(MusicBar.Part.CLOSE)
        assertEquals("stop", said().last())
        assertEquals(null, strip())
        assertEquals(0, (views().filterIsInstance<MenuView>().single().layoutParams as android.view.ViewGroup.MarginLayoutParams).bottomMargin)
    }

    /** The museum: in and out of its halls with the pad, the system's gesture and the finger; and what one has seen is kept. */
    @Test
    fun theMuseum() {
        withGame()
        fun museum() = views().filterIsInstance<MuseumView>().singleOrNull()
        down(1)
        key(a)
        assertEquals(android.view.View.GONE, views().filterIsInstance<MenuView>().single().visibility)
        key(a)
        assertEquals(Hall.PEOPLE, museum()!!.hall)
        key(r1)
        assertEquals(Hall.MONSTERS, museum()!!.hall)
        key(a)
        assertEquals(null, museum()!!.piece)  // nothing has been found yet
        key(KeyEvent.KEYCODE_BUTTON_L1)
        key(a)
        assertEquals("Ark", museum()!!.piece!!.name)
        key(KeyEvent.KEYCODE_DPAD_DOWN)
        assertEquals("Ark", museum()!!.piece!!.name)
        repeat(3) { key(b) }
        assertEquals(null, museum())
        assertEquals(android.view.View.VISIBLE, views().filterIsInstance<MenuView>().single().visibility)

        control.get().travelled(State(language = "es", map = 0x0F, seen = "2"))
        key(a)
        key(a)
        key(a)
        key(KeyEvent.KEYCODE_DPAD_DOWN)
        assertEquals("Yomi", museum()!!.piece!!.name)
        key(KeyEvent.KEYCODE_DPAD_DOWN)
        assertEquals("Naomi", museum()!!.piece!!.name)
        control.pause().stop()
        control.start().resume()
        settle()
        assertEquals("Naomi", museum()!!.piece!!.name)
        val kept = Travels(java.io.File(control.get().filesDir, "travels-es"))
        assertTrue(0x0F in kept && 0x101 in kept && 0x100 !in kept && 0x13 in kept)
    }

    @Test
    fun theFingers() {
        alone()
        val pad = views().filterIsInstance<TouchPad>().single()
        // The keys of a pad have hidden it: a touch brings it back, and does nothing else.
        assertTrue(pad.asleep)
        finger(pad, MotionEvent.ACTION_DOWN, 300f to 700f)
        assertFalse(pad.asleep)
        assertEquals(emptyList<String>(), said())
        finger(pad, MotionEvent.ACTION_UP, 300f to 700f)
        // The cross stays where it is, and the way is the place that is touched.
        val x = pad.layout.restX
        val y = pad.layout.restY
        val r = pad.layout.reach * .7f
        for ((dx, dy, way) in listOf(Triple(r, 0f, 128), Triple(0f, r, 32), Triple(-r, 0f, 64), Triple(0f, -r, 16), Triple(r, r, 160), Triple(-r, -r, 80))) {
            finger(pad, MotionEvent.ACTION_DOWN, x + dx to y + dy)
            finger(pad, MotionEvent.ACTION_UP, x + dx to y + dy)
            assertEquals(listOf("buttons $way", "buttons 0"), said())
        }
        // From one to another without lifting it, also past the edge; in the middle there is none.
        finger(pad, MotionEvent.ACTION_DOWN, x to y)
        assertEquals(emptyList<String>(), said())
        finger(pad, MotionEvent.ACTION_MOVE, x + r to y)
        finger(pad, MotionEvent.ACTION_MOVE, x + r to y + r)
        finger(pad, MotionEvent.ACTION_MOVE, x to y + 3 * r)
        finger(pad, MotionEvent.ACTION_UP, x to y + 3 * r)
        assertEquals(listOf("buttons 128", "buttons 160", "buttons 32", "buttons 0"), said())
        // Away from it there is nothing.
        finger(pad, MotionEvent.ACTION_DOWN, x + 3 * r to y - r)
        finger(pad, MotionEvent.ACTION_UP, x + 3 * r to y - r)
        assertEquals(emptyList<String>(), said())
        // Walking with one and A with the other.
        val key = pad.layout.keys.first { it.button == Button.A }.let { it.x to it.y }
        finger(pad, MotionEvent.ACTION_DOWN, x + r to y)
        finger(pad, MotionEvent.ACTION_POINTER_DOWN or (1 shl MotionEvent.ACTION_POINTER_INDEX_SHIFT), x + r to y, key)
        assertEquals("buttons 384", said().last())
        val select = pad.layout.keys.first { it.button == Button.SELECT }.let { it.x to it.y }
        val start = pad.layout.keys.first { it.button == Button.START }.let { it.x to it.y }
        finger(pad, MotionEvent.ACTION_CANCEL, x + r to y, key)
        assertEquals("buttons 0", said().last())
        // Select is the game's, that opens its Box with it; Start opens the menu.
        finger(pad, MotionEvent.ACTION_DOWN, select)
        finger(pad, MotionEvent.ACTION_UP, select)
        assertEquals("buttons 4", said().first())
        ShadowSystemClock.advanceBy(Duration.ofMillis(300))
        settle()
        finger(pad, MotionEvent.ACTION_DOWN, start)
        assertTrue("pause" in said())
        assertEquals(android.view.View.GONE, pad.visibility)
    }

    /** A finger over [on] from [from], [by] pixels down, in [ms]. */
    private fun swipe(on: android.view.View, from: Pair<Float, Float>, by: Float, ms: Long = 200, side: Float = 0f) {
        ShadowSystemClock.advanceBy(Duration.ofMillis(400))
        for (i in 0..10) {
            val act = if (i == 0) MotionEvent.ACTION_DOWN else if (i == 10) MotionEvent.ACTION_UP else MotionEvent.ACTION_MOVE
            on.dispatchTouchEvent(MotionEvent.obtain(0, ms * i / 10, act, from.first + side * i / 10, from.second + by * i / 10, 0))
        }
        ShadowSystemClock.advanceBy(Duration.ofMillis(400))
        settle()
        settle()
    }

    private fun whole(view: android.view.View) = generateSequence(view) { it.parent as? android.view.View }.first { it is SwipeFrame }

    @Test
    fun aFingerBringsTheMenu() {
        alone()
        val over = views().filterIsInstance<PanelView>().single()
        val pad = views().filterIsInstance<TouchPad>().single()
        val all = whole(pad)
        finger(pad, MotionEvent.ACTION_DOWN, 300f to 700f)
        finger(pad, MotionEvent.ACTION_UP, 300f to 700f)
        assertFalse(pad.asleep)
        val dp = all.resources.displayMetrics.density
        val far = 70 * dp
        val middle = all.width / 2f to all.height * .6f
        // Too short, too slow, to a side, down, or from a button or the cross: nothing.
        swipe(all, middle, -30 * dp)
        swipe(all, middle, -far, ms = 2000)
        swipe(all, middle, -far, side = far * 1.5f)
        swipe(all, middle, far)
        swipe(all, pad.layout.restX to pad.layout.restY, -far)
        pad.layout.keys.first { it.button == Button.B }.let { swipe(all, it.x to it.y, -far) }
        assertFalse(over.open)
        said()
        swipe(all, middle, -far)
        assertTrue(over.open)
        assertEquals(android.view.View.VISIBLE, over.visibility)
        assertEquals(0f, over.translationY)
        assertTrue("pause" in said())
        over.show(PanelView.Page.MORE)
        settle()
        swipe(all, middle, -far)
        assertTrue(over.open)
        swipe(all, middle, far)
        assertFalse(over.open)
        assertEquals(android.view.View.GONE, over.visibility)
        assertEquals(0f, over.translationY)
        assertEquals(android.view.View.VISIBLE, pad.visibility)
        // The map goes with the finger, but along the right side.
        swipe(all, middle, -far)
        over.show(PanelView.Page.MAP)
        settle()
        swipe(all, all.width * .4f to all.height * .5f, far)
        assertTrue(over.open)
        swipe(all, all.width - 20 * dp to all.height * .5f, far)
        assertFalse(over.open)
        swipe(all, middle, -far)
        key(b)
        assertFalse(over.open)
    }

    @Test
    fun aFingerChangesTheScreens() {
        withGame()
        begin()
        repeat(5) { panelReads() }
        val over = views().filterIsInstance<PanelView>().single()
        val below = org.robolectric.shadows.ShadowDialog.getLatestDialog()!!.window!!.decorView
        fun find(v: android.view.View): SwipeFrame? = v as? SwipeFrame ?: (v as? android.view.ViewGroup)?.let { g -> (0 until g.childCount).firstNotNullOfOrNull { find(g.getChildAt(it)) } }
        val low = find(below)!!
        val all = whole(over)
        for (one in listOf(low, all)) for (other in listOf(low, all)) {
            val far = 70 * one.resources.displayMetrics.density
            swipe(one, one.width * .5f to one.height * .97f, -far)
            assertTrue(over.open)
            val back = 70 * other.resources.displayMetrics.density
            (low.getChildAt(0) as PanelView).let { assertEquals(android.view.View.INVISIBLE, it.visibility) }
            over.show(PanelView.Page.MORE)
            settle()
            swipe(other, other.width * .5f to other.height * .3f, back)
            assertFalse(over.open)
            assertEquals(android.view.View.VISIBLE, low.getChildAt(0).visibility)
        }
    }

    @Test
    fun startAndSelectAreFarFromTheThumbs() {
        for ((w, h) in listOf(1920f to 1080f, 2400f to 1080f, 1240f to 1080f, 2800f to 1260f)) for (size in listOf(PadLook(), PadLook(70, 80), PadLook(140, 120), PadLook(140, 120, high = 100, inside = 100), PadLook(100, 80, high = 100, inside = 50))) {
            val pad = PadLayout(w, h, size)
            assertTrue("$w $size", pad.restX - pad.reach >= 0 && pad.restY + pad.reach <= h)
            for (k in pad.keys) assertTrue("cross ${k.button} $w $size", Math.abs(k.x - pad.restX) >= k.halfW + pad.reach || Math.abs(k.y - pad.restY) >= k.halfH + pad.reach)
            val alone = pad.keys.filter { it.button == Button.SELECT || it.button == Button.START }
            assertTrue(alone[1].x - alone[0].x > 4 * pad.unit)
            for (k in pad.keys) {
                assertTrue("${k.button} $w $size", k.x - k.halfW >= 0 && k.x + k.halfW <= w && k.y - k.halfH >= 0 && k.y + k.halfH <= h)
                for (o in pad.keys) if (o !== k) {
                    assertTrue("${k.button} ${o.button} $w $size", Math.abs(o.x - k.x) >= o.halfW + k.halfW || Math.abs(o.y - k.y) >= o.halfH + k.halfH || Math.hypot((o.x - k.x).toDouble(), (o.y - k.y).toDouble()) >= o.halfW + k.halfW)
                }
            }
            for (k in alone) assertTrue(k.y < h * .15f)
        }
    }

    @Test
    fun theStick() {
        fun at(degrees: Int, before: Int = 0) = Math.toRadians(degrees.toDouble()).let { Stick.ways(Math.cos(it).toFloat(), Math.sin(it).toFloat(), .3f, before) }
        assertEquals(listOf(128, 160, 32, 96, 64, 80, 16, 144), (0 until 360 step 45).map { at(it) })
        assertEquals(128, at(20))
        assertEquals(160, at(25))
        // What it was saying stays a little longer.
        assertEquals(128, at(25, before = 128))
        assertEquals(160, at(29, before = 128))
        assertEquals(0, Stick.ways(.2f, .1f, .3f))
    }

    /** L2 and R2 are of the things at hand, also for who had chosen his keys before; what he put there himself stays. */
    @Test
    fun theKeysOfTheThings() {
        val prefs = org.robolectric.RuntimeEnvironment.getApplication().getSharedPreferences("keys", 0)
        fun of(vararg own: Pair<Button, Int>): Keys {
            val before = Button.entries.filter { it != Button.PREVIOUS && it != Button.NEXT }.associateWith { it.key } +
                mapOf(Button.MENU to l2, Button.FAST to KeyEvent.KEYCODE_BUTTON_R2, Button.SPELL to KeyEvent.KEYCODE_BUTTON_THUMBR) + own
            prefs.edit().clear().apply { if (own.isNotEmpty()) before.forEach { (b, k) -> putInt("key_${b.name}", k) } }.commit()
            return Keys(prefs)
        }
        for (keys in listOf(of(), of(Button.A to KeyEvent.KEYCODE_BUTTON_B, Button.B to a))) {
            assertEquals(Button.PREVIOUS, keys.of(l2))
            assertEquals(Button.NEXT, keys.of(KeyEvent.KEYCODE_BUTTON_R2))
            assertEquals(Button.FAST, keys.of(KeyEvent.KEYCODE_BUTTON_THUMBR))
            assertEquals(0, keys.key(Button.MENU))
        }
        val own = of(Button.Y to KeyEvent.KEYCODE_BUTTON_R2, Button.FAST to KeyEvent.KEYCODE_BUTTON_Y)
        assertEquals(Button.Y, own.of(KeyEvent.KEYCODE_BUTTON_R2))
        assertEquals(0, own.key(Button.NEXT))
        assertEquals(Button.PREVIOUS, own.of(l2))
    }
}
