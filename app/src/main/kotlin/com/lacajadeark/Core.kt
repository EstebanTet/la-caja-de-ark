package com.lacajadeark

import android.graphics.Bitmap
import android.view.Surface
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** The game as the screens see it: its data and its pictures. */
interface Game {
    /** Lines of fields split by tabs, see cpp/ark_panel.h; empty with nothing being played. */
    fun text(): String

    /** By its name in cpp/ark_panel.h. Not from the main thread while playing: it may take some milliseconds. */
    fun picture(name: String): Bitmap?

    /** The same drawn again [times] as big, 2, 4, 8 or 16; null when it cannot be. It takes a while. */
    fun large(name: String, times: Int = 4): Bitmap? = picture("x$times:$name")

    /** What it is, by its number: see [Tale]. */
    fun describe(thing: Int): String

    /** The plan of the place, see [Plan] and cpp/ark_plan.h. Not from the main thread. */
    fun plan(): String = ""

    /** What has been said since the last time, see [Sayings]. */
    fun heard(): String = ""

    /** For the museum: the movements of "actor:<set>", see [Movement], or what "monster:<number>" is worth: level, life, experience and gems. */
    fun about(name: String): String = ""
}

/** The emulator, cpp/emu.cpp. */
object Core : Game, Sound {
    init {
        System.loadLibrary("ark")
    }

    @JvmStatic external fun start(rom: String, saveDir: String, systemDir: String): Boolean
    /** Only the music of the game's first menu, until [stop]. [kept]: a file for the moment it begins. For all the rest there is no game. */
    @JvmStatic external fun theme(rom: String, saveDir: String, systemDir: String, kept: String): Boolean
    // While theme() goes on: the player of the songs. -1 is the one of the menu.
    external override fun play(song: Int, until: Int)
    external override fun hold(on: Boolean)
    external override fun until(ms: Int)
    external override fun seek(ms: Int)
    external override fun sounding(): IntArray
    /** For [Jukebox]: how long each song lasts. Of the game [look] has read. */
    @JvmStatic external fun songs(): String
    @JvmStatic external fun stop()
    @JvmStatic external fun pause(paused: Boolean)
    @JvmStatic external fun setSurface(surface: Surface?)
    /** Bits of [Button]. */
    @JvmStatic external fun setButtons(mask: Int)
    @JvmStatic external fun setSpeed(speed: Int)
    @JvmStatic external fun setRewind(on: Boolean)
    @JvmStatic external fun setFastForwardVolume(percent: Int)
    /** Before [start]: three states that the game leaves by itself, "<prefix>0" to "<prefix>2". */
    @JvmStatic external fun setAutosavePrefix(prefix: String)
    @JvmStatic external fun setAutosave(on: Boolean)

    // These wait for the game: not from the main thread.
    @JvmStatic external fun saveState(path: String): Boolean
    @JvmStatic external fun loadState(path: String): Boolean
    @JvmStatic external fun reset(): Boolean

    /** [what] is the place of a [Deed]; the answer, that of an [Answer]. Not from the main thread: it waits for the frame. */
    @JvmStatic external fun act(what: Int, thing: Int): Int
    /** 1 playing, 2 the box is there, 4 inside the game's own box, 8 the last thing used did nothing. */
    @JvmStatic external fun signs(): Int
    /** The place of a [Climb]. */
    @JvmStatic external fun setClimb(how: Int)
    /** Bits of [Ease]. */
    @JvmStatic external fun setEase(which: Int)

    /** The slips of the Spanish translation (assets/ark/texto-es.bin), mended in memory. Before the first [look]. */
    @JvmStatic external fun mend(list: ByteArray)
    /** Whether they are; for the pictures and the words out of the game, from the next [look] on. */
    @JvmStatic external fun setMended(on: Boolean)

    /** How big are the windows where somebody speaks, in hundredths of what they were. */
    /** How what is said is written, by the order of [Telling]; [mute]: the letters make no sound. */
    @JvmStatic external fun setTelling(speed: Int, mute: Boolean)
    @JvmStatic external fun setLetters(size: Int)
    /** The places painted again: a number for each of their blocks, and their pictures. */
    @JvmStatic external fun setSheets(keys: ByteArray, files: Array<ByteArray>)
    /** Whether they are seen. */
    @JvmStatic external fun setPainted(on: Boolean)
    /** Ark painted again: which of his drawings is each one, and their sheets. */
    @JvmStatic external fun setHero(list: ByteArray, files: Array<ByteArray>)
    @JvmStatic external fun setCrowd(list: ByteArray, files: Array<ByteArray>)
    /** The introduction painted again: how bright its scenes are, and its pictures. */
    @JvmStatic external fun setReel(list: ByteArray, files: Array<ByteArray>)

    /** The world and the films painted again. */
    @JvmStatic external fun setVideo(list: ByteArray, files: Array<ByteArray>)
    @JvmStatic external fun setDressed(on: Boolean)
    /** The colours of the windows and of what is said, see [WindowColor] and [Writing]. */
    @JvmStatic external fun setWindows(kind: Int, from: Int, to: Int, menuFrom: Int, menuTo: Int, ink: Int)
    /** Other letters for what is said, see [Lettering.face]; empty, those of the game. */
    @JvmStatic external fun setFace(much: ByteArray, wide: IntArray)
    /** What is behind the list of what is saved: [Art.board]. */
    @JvmStatic external fun setBoard(points: IntArray)
    /** Points of the world, 1 to 4, for each one that the console draws. */
    @JvmStatic external fun setFine(times: Int)

    /** Whether the scenes that have more ground at their sides show it, in 16:9: the picture is then always sent in 16:9, those of 4:3 between black. */
    @JvmStatic external fun setWide(on: Boolean)

    /** The things at hand are shown by [Hand], and not by the game. */
    @JvmStatic external fun setHandy(on: Boolean)
    /** The last picture fills the 16:9. */
    @JvmStatic external fun wide(): Boolean

    /** 0 nothing, 1 playing, 2 paused. */
    @JvmStatic external fun state(): Int
    /** State (-1: the game did not start), frames a second, milliseconds each, width, height, sound, gaps in it. */
    @JvmStatic external fun stats(): FloatArray

    /** Takes the pictures from this ROM. "es" or "en"; empty when it is not the game. */
    @JvmStatic external fun look(path: String): String
    @JvmStatic private external fun game(): String
    @JvmStatic private external fun tell(thing: Int): String
    @JvmStatic private external fun paths(): String
    external override fun heard(): String
    external override fun about(name: String): String
    @JvmStatic private external fun pixels(name: String): ByteArray?

    @JvmStatic external fun shadersAvailable(): Boolean
    /** A preset of assets/shaders, or "" for none; from the next surface on. */
    @JvmStatic external fun setShader(path: String)
    /** Also the moments between two pictures of the console, as many as the screen can show. */
    @JvmStatic external fun setSmooth(on: Boolean)
    /** This machine cannot keep up with it, and it is being drawn more simply. */
    @JvmStatic external fun shaderTooMuch(): Boolean
    /** Of the last pictures, how many in a hundred were never drawn; -1: not known yet. */
    @JvmStatic external fun lostPictures(): Int

    override fun text() = game()
    override fun describe(thing: Int) = tell(thing)
    override fun plan() = paths()
    override fun picture(name: String) = pixels(name)?.let(::bitmapOf)
}

/** Width and height, four bytes each, and RGBA. */
fun bitmapOf(raw: ByteArray): Bitmap? {
    val data = ByteBuffer.wrap(raw).order(ByteOrder.LITTLE_ENDIAN)
    val w = data.int
    val h = data.int
    if (w <= 0 || h <= 0 || data.remaining() < w * h * 4) return null
    val dots = IntArray(w * h)
    data.asIntBuffer().get(dots)
    for (i in dots.indices) dots[i] = dots[i].let { it and 0xFF00FF00.toInt() or (it shr 16 and 0xFF) or (it and 0xFF shl 16) }
    return Bitmap.createBitmap(dots, w, h, Bitmap.Config.ARGB_8888)
}
