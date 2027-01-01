package com.lacajadeark

import android.content.res.AssetManager
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.Shader
import android.graphics.Typeface

/** The colour of the windows: from one to another and back. In the menus of the game the words are always white: they have their own. */
enum class WindowColor(val title: Say, val from: Int, val to: Int, val menuFrom: Int = from, val menuTo: Int = to, val light: Boolean = false) {
    AS_MADE(Say.COLOR_AS_MADE, 0x000040, 0x000068),
    BLACK(Say.BOX_BLACK, 0x060606, 0x101010),
    SLATE(Say.SLATE, 0x14181C, 0x2C343C),
    WINE(Say.WINE, 0x240810, 0x481420),
    FOREST(Say.FOREST, 0x061C10, 0x103C24),
    PLUM(Say.PLUM, 0x1C0C28, 0x3C1C50),
    WOOD(Say.BOX_WOOD, 0x24140A, 0x4A2C16),
    PAPER(Say.BOX_PAPER, 0xE2CC98, 0xEEDCB0, 0x24140A, 0x4A2C16, light = true);

    /** As Core.setWindows wants it. */
    val kind get() = if (this == AS_MADE) 0 else if (light) 2 else 1
}

/** The colour of what is said; [onLight], where the window is light. */
enum class Writing(val title: Say, val color: Int, val onLight: Int) {
    AS_MADE(Say.COLOR_AS_MADE, 0xFFFFFF, 0x3A2412),
    CREAM(Say.CREAM, 0xFBF0D0, 0x5A3A1C),
    GOLD(Say.INK_GOLD, 0xFFD45A, 0x7A4A08),
    MINT(Say.MINT, 0xB4F0C0, 0x1C5430),
    SKY(Say.SKY, 0xB0DCFF, 0x1C447C),
    ROSE(Say.INK_ROSE, 0xFFC4D0, 0x842440);

    fun on(window: WindowColor) = if (window.light) onLight else color
}

/** How fast what is said is written, in the order of ark::Tell::Speed. */
enum class Telling(val title: Say) { AS_MADE(Say.TELL_AS_MADE), SLOW(Say.TELL_SLOW), FAST(Say.TELL_FAST), AT_ONCE(Say.TELL_AT_ONCE) }

/** The letters of what is said. [tall]: how much an x is, in points of the console. */
enum class Lettering(private val called: String?, private val file: String, private val tall: Float, val tight: Float = 0f) {
    AS_MADE(null, "", 0f),
    KRISTA(null, "krista", 7.6f),  // those of the game, drawn again
    GRENZE("Grenze", "grenze", 7.4f),
    ARIMO("Arimo", "arimo", 7f),
    OPEN_SANS("Open Sans", "open-sans", 7f),
    BARLOW("Barlow", "barlow", 7.4f),
    LEXEND("Lexend", "lexend", 7f),
    DYSLEXIC("OpenDyslexic", "opendyslexic", 6.2f, -.1f);

    val title get() = called ?: Texts(if (this == AS_MADE) Say.TYPE_AS_MADE else Say.TYPE_AGAIN)

    fun paint(assets: AssetManager, times: Float) = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        typeface = Pack.typeface(assets, "letras/$file.ttf")
        fontFeatureSettings = "lnum"
        textSize = 200f
        val x = Rect().also { getTextBounds("x", 0, 1, it) }
        textSize = 200f * tall * times / x.height()
    }

    /** Each letter of the game drawn in this one, and how far the next one goes: see ark::Face. */
    fun face(assets: AssetManager, spanish: Boolean): Pair<ByteArray, IntArray> {
        if (this == AS_MADE) return ByteArray(0) to IntArray(0)
        val ink = paint(assets, 4f).apply { color = Color.WHITE }
        val one = Bitmap.createBitmap(W, H, Bitmap.Config.ARGB_8888)
        val on = Canvas(one)
        val dots = IntArray(W * H)
        val much = ByteArray(128 * W * H)
        val wide = IntArray(128)
        for (n in 0 until 128) {
            val text = Art.letter(n, spanish)
            wide[n] = Math.round(ink.measureText(text.ifEmpty { " " }) * 16)
            if (text.isBlank()) continue
            one.eraseColor(0)
            on.drawText(text, LEFT, TOP + BASE, ink)
            one.getPixels(dots, 0, W, 0, 0, W, H)
            for (i in dots.indices) much[n * W * H + i] = (dots[i] ushr 24).toByte()
        }
        return much to wide
    }

    companion object {
        /** Those that there are: the game's drawn again come with the rest of the drawings. */
        fun here(assets: AssetManager) = if (Pack.has(assets, "letras/krista.ttf")) entries else entries - KRISTA

        const val W = 96
        const val H = 112
        private const val LEFT = 16f
        private const val TOP = 24f  // so that no accent nor tail is cut
        const val BASE = 50f

        /** How it will look: a window with these colours and letters. [plain] draws with those of the game. */
        fun sample(assets: AssetManager, window: WindowColor, ink: Writing, type: Lettering, plain: (Canvas, String, Float, Float, Int, Int) -> Unit): Bitmap {
            val out = Bitmap.createBitmap(448, 336, Bitmap.Config.ARGB_8888)
            val c = Canvas(out)
            c.drawColor(Color.rgb(20, 14, 14))
            val all = Paint(Paint.ANTI_ALIAS_FLAG)
            fun full(rgb: Int) = rgb or (0xFF shl 24)
            all.color = Color.WHITE
            c.drawRoundRect(8f, 60f, 440f, 276f, 8f, 8f, all)
            all.shader = LinearGradient(0f, 68f, 0f, 132f, full(window.from), full(window.to), Shader.TileMode.MIRROR)
            c.drawRoundRect(14f, 66f, 434f, 270f, 5f, 5f, all)
            val color = full(ink.on(window))
            val letters = if (type == AS_MADE) null else type.paint(assets, 4f)
            Texts(Say.SAMPLE).split('|').forEachIndexed { i, line ->
                val y = 74f + 64 * i
                if (letters == null) return@forEachIndexed plain(c, line, 28f, y, color, if (window.light) full(0xC8B488) else Color.BLACK)
                if (!window.light) c.drawText(line, 31f, y + BASE + 3, letters.apply { this.color = Color.BLACK })
                c.drawText(line, 28f, y + BASE, letters.apply { this.color = color })
            }
            return out
        }
    }
}

/** The achievements said in Spanish: what has to be done, by its name in English. */
object Prizes {
    private var all: Map<String, Pair<String, String>>? = null

    private fun plain(title: String) = title.replace('\u2019', '\'').replace('\u2018', '\'').trim()

    fun read(text: String) {
        all = text.lines().map { it.split('\t') }.filter { it.size == 3 }.associate { plain(it[0]) to (it[1] to it[2]) }
    }

    /** One that is new there is told as they tell it. */
    fun of(one: Trophies.Trophy): Trophies.Trophy {
        if (Texts.language != "es") return one
        val (title, what) = all?.get(plain(one.title)) ?: return one
        return Trophies.Trophy(one.won, one.points, title, what)
    }
}
