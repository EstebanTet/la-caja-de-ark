package com.lacajadeark

import android.content.res.AssetManager
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.BitmapRegionDecoder
import android.graphics.Rect
import android.util.LruCache

/** Characters and monsters drawn by hand, in assets/drawn, by the number of their movements in the game. */
object Drawn {
    /** Those that look the same in the game share a drawing. Ark has his own. */
    private val OTHERS = mapOf(-1 to "ark/ark-de-pie.webp")
    @Volatile private var names = emptySet<String>()

    /** Off: everything as in the game, only enlarged. */
    @Volatile var on = true

    private fun file(assets: AssetManager, set: Int): String? {
        if (!on) return null
        OTHERS[set]?.let { return it }
        if (names.isEmpty()) names = runCatching { assets.list("drawn")!!.toSet() }.getOrDefault(emptySet())
        return "$set.webp".takeIf { it in names }?.let { "drawn/$it" }
    }

    fun has(assets: AssetManager, set: Int) = file(assets, set) != null
    fun has(assets: AssetManager, piece: Piece) = piece.sets.any { has(assets, it) }

    /** Things with the same drawing as another. */
    private val SAME = mapOf(0x58 to 0x31, 0x59 to 0x41, 0x8A to 0x8B, 0x87 to 0x88, 0xA7 to 0xA8, 0xAD to 0xAE)

    /** A thing of the Box, in assets/icons, by its number in the game. */
    fun thing(assets: AssetManager, id: Int): Bitmap? = if (!on) null else runCatching {
        assets.open("icons/${SAME[id] ?: id}.webp").use(BitmapFactory::decodeStream)?.also { it.setHasMipMap(true) }
    }.getOrNull()

    private val kept = object : LruCache<String, Bitmap>(16 shl 20) {
        override fun sizeOf(key: String, value: Bitmap) = value.byteCount
    }

    /** Null if there is none. [part]: 2 for half as large, 4 for a quarter. Not from the main thread. */
    fun of(assets: AssetManager, sets: IntArray, part: Int = 1): Bitmap? {
        val file = sets.asSequence().mapNotNull { file(assets, it) }.firstOrNull() ?: return null
        return kept["$part$file"] ?: runCatching {
            assets.open(file).use { BitmapFactory.decodeStream(it, null, BitmapFactory.Options().apply { inSampleSize = part }) }
        }.getOrNull()?.also { kept.put("$part$file", it) }
    }

    /** Ark standing, as he goes about: a piece of the sheet of his movements. */
    fun standing(assets: AssetManager): Bitmap? = kept["standing"] ?: runCatching {
        val (sheet, at) = "heroe/ark-1.webp" to Rect(1832, 127, 1832 + 65, 127 + 123)
        @Suppress("DEPRECATION")
        runCatching { assets.open(sheet).use { BitmapRegionDecoder.newInstance(it, false) }!!.run { decodeRegion(at, null).also { recycle() } } }.getOrNull()
            // The whole sheet, where a piece of it cannot be read alone.
            ?: assets.open(sheet).use(BitmapFactory::decodeStream)!!.let { all -> Bitmap.createBitmap(all, at.left, at.top, at.width(), at.height()).also { all.recycle() } }
    }.getOrNull()?.also { it.setHasMipMap(true); kept.put("standing", it) }

    /** How much of the drawing is seen, 0 to 1, [ms] after it came: a while itself, and a while the game's own. */
    fun seen(ms: Long): Float {
        val t = Math.floorMod(ms, 2 * STAY)
        return when {
            t < STAY - FADE -> 1f
            t < STAY -> (STAY - t) / FADE.toFloat()
            t < 2 * STAY - FADE -> 0f
            else -> 1 - (2 * STAY - t) / FADE.toFloat()
        }
    }

    const val STAY = 6000L
    const val FADE = 700L
}
