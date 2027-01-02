package com.lacajadeark

import android.content.res.AssetManager
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.util.LruCache

/** Characters and monsters drawn by hand, in assets/drawn, by the number of their movements in the game. */
object Drawn {
    /** Those that look the same in the game share a drawing. Ark has his own. */
    private val OTHERS = mapOf(-1 to "ark/ark-de-pie.webp")
    @Volatile private var names = emptySet<String>()

    /** Off: everything as in the game, only enlarged. */
    @Volatile var on = true

    /** The app came without them and nobody has brought them. */
    @Volatile var bare = false

    /** Whether Ark is to be seen as drawn. */
    val ark get() = on && !bare

    private fun file(assets: AssetManager, set: Int): String? {
        if (!on) return null
        OTHERS[set]?.let { own -> return own.takeIf { Pack.has(assets, it) } }
        if (names.isEmpty()) names = runCatching { Pack.list(assets, "drawn").toSet() }.getOrDefault(emptySet())
        return "$set.webp".takeIf { it in names }?.let { "drawn/$it" }
    }

    fun has(assets: AssetManager, set: Int) = file(assets, set) != null
    fun has(assets: AssetManager, piece: Piece) = piece.sets.any { has(assets, it) }

    /** Things with the same drawing as another. */
    private val SAME = mapOf(0x58 to 0x31, 0x59 to 0x41, 0x8A to 0x8B, 0x87 to 0x88, 0xA7 to 0xA8, 0xAD to 0xAE)

    /** A thing of the Box, in assets/icons, by its number in the game. */
    fun thing(assets: AssetManager, id: Int): Bitmap? = if (!on) null else runCatching {
        Pack.open(assets, "icons/${SAME[id] ?: id}.webp").use(BitmapFactory::decodeStream)?.also { it.setHasMipMap(true) }
    }.getOrNull()

    private val kept = object : LruCache<String, Bitmap>(16 shl 20) {
        override fun sizeOf(key: String, value: Bitmap) = value.byteCount
    }

    /** There are others now. */
    fun forget() {
        names = emptySet()
        kept.evictAll()
    }

    /** Null if there is none. [part]: 2 for half as large, 4 for a quarter. Not from the main thread. */
    fun of(assets: AssetManager, sets: IntArray, part: Int = 1): Bitmap? {
        val file = sets.asSequence().mapNotNull { file(assets, it) }.firstOrNull() ?: return null
        return kept["$part$file"] ?: runCatching {
            Pack.open(assets, file).use { BitmapFactory.decodeStream(it, null, BitmapFactory.Options().apply { inSampleSize = part }) }
        }.getOrNull()?.also { kept.put("$part$file", it) }
    }

    /** Ark going about, for the maps: seen from the front, from the back and from the right, each one standing and his six steps. */
    fun walking(assets: AssetManager): Bitmap? = kept["walking"] ?: runCatching {
        Pack.open(assets, "ark/pasos.webp").use(BitmapFactory::decodeStream)
    }.getOrNull()?.also { it.setHasMipMap(true); kept.put("walking", it) }
}
