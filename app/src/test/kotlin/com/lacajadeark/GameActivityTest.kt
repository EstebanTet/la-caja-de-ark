package com.lacajadeark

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
        control = Robolectric.buildActivity(GameActivity::class.java).setup()
        settle()
    }

    @After
    fun close() {
        if (::control.isInitialized && !game.isDestroyed) control.pause().stop().destroy()
    }

    private fun settle() = repeat(12) {
        Thread.sleep(8)
        shadowOf(Looper.getMainLooper()).idle()
    }

    private fun said() = log!!.readLines().also { log.writeText("") }

    private fun key(code: Int, vararg actions: Int = intArrayOf(KeyEvent.ACTION_DOWN, KeyEvent.ACTION_UP)) {
        ShadowSystemClock.advanceBy(Duration.ofMillis(300))
        for (a in actions) game.dispatchKeyEvent(KeyEvent(0, 0, a, code, 0, 0, 0, 0, 0, InputDevice.SOURCE_GAMEPAD))
        settle()
    }

    private fun down(times: Int) = repeat(times) { key(KeyEvent.KEYCODE_DPAD_DOWN) }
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
    fun playPauseSaveAndGoOn() {
        withGame()
        key(a)
        assertTrue(said().let { it.contains("start terranigma-es.sfc") && it.contains("go") })
        // The console's buttons: A is bit 8, up is bit 4.
        key(a, KeyEvent.ACTION_DOWN)
        key(KeyEvent.KEYCODE_DPAD_UP, KeyEvent.ACTION_DOWN)
        key(a, KeyEvent.ACTION_UP)
        key(KeyEvent.KEYCODE_DPAD_UP, KeyEvent.ACTION_UP)
        assertEquals(listOf("buttons 256", "buttons 272", "buttons 16", "buttons 0"), said())
        key(KeyEvent.KEYCODE_BUTTON_THUMBL)
        assertEquals(listOf("rewind", "forward"), said())
        key(KeyEvent.KEYCODE_BUTTON_R2)
        assertEquals(listOf("speed 2", "speed 1"), said())
        // Pause, Save, slot 1.
        key(l2)
        assertTrue("pause" in said())
        down(1)
        key(a)
        down(1)
        key(a)
        assertTrue(said().let { it.contains("save es.s1") && it.last() == "go" })
        // Save and exit; then the first thing is to go on.
        key(l2)
        down(6)
        key(a)
        assertTrue(said().let { it.contains("save es.last") && it.contains("stop") })
        key(a)
        assertTrue(said().let { it.contains("start terranigma-es.sfc") && it.contains("load es.last") && it.last() == "go" })
    }

    @Test
    fun theSamePressToldTwice() {
        withGame()
        key(a)
        said()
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
        down(1)
        key(a)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals("en", Texts.language)
        key(b)
        key(a)
        assertTrue("start terranigma-en.sfc" in said())
    }

    @Test
    fun anotherButton() {
        withGame()
        key(a)
        key(l2)
        down(4)
        key(a)
        down(2)
        key(a)
        // A, that was the pad's A, now is its Y; and Y takes what A had.
        key(a)
        key(KeyEvent.KEYCODE_BUTTON_Y)
        key(b)
        key(b)
        key(b)
        said()
        key(KeyEvent.KEYCODE_BUTTON_Y)
        assertEquals(listOf("buttons 256", "buttons 0"), said())
        key(a)
        assertEquals(listOf("buttons 2", "buttons 0"), said())
    }

    @Test
    fun leavingTheAppKeepsTheMoment() {
        withGame()
        key(a)
        said()
        control.pause().stop()
        settle()
        assertEquals(listOf("pause", "save es.last"), said().filter { it.startsWith("pause") || it.startsWith("save") })
        control.restart().start().resume()
        settle()
        assertTrue("go" in said())
    }

    @Test
    fun panelOnTheOtherScreen() {
        val shown = org.robolectric.shadows.ShadowDialog.getLatestDialog()
        assertTrue(shown is android.app.Presentation && shown.isShowing)
        assertTrue(shown.window!!.attributes.flags and android.view.WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE != 0)
    }
}
