package com.lacajadeark

import android.content.res.AssetManager
import android.graphics.Typeface
import java.io.File
import java.io.IOException
import java.io.InputStream
import java.util.zip.ZipInputStream

/**
 * The drawings made again. They come inside of the app or, in the clean one, in a zip apart that the player brings
 * (see MARK and NAME), which stays in [home]. Without them everything is as in the game.
 */
object Pack {
    private const val MARK = "la-caja-de-ark.txt"
    private const val FORMAT = "1"
    private const val MOST = 300L shl 20
    private const val FROM = "version.txt"
    private val FOLDERS = listOf("heroe", "gente", "mundo", "intro", "video", "drawn", "icons", "ark", "letras")
    private val NAME = Regex("""(${FOLDERS.joinToString("|")})/[a-z0-9-]+\.(webp|bin|ttf)""")

    @Volatile var home: File? = null

    /** Whether the app came without them. */
    fun apart(assets: AssetManager) = assets.list("heroe").isNullOrEmpty()
    fun here() = home?.let { File(it, MARK).exists() } == true

    private fun file(name: String) = home?.let { File(it, name) }?.takeIf { it.isFile && here() }

    fun open(assets: AssetManager, name: String): InputStream =
        try { assets.open(name) } catch (e: IOException) { file(name)?.inputStream() ?: throw e }

    fun list(assets: AssetManager, folder: String): List<String> =
        (assets.list(folder)?.takeIf { it.isNotEmpty() } ?: home?.takeIf { here() }?.let { File(it, folder).list() }).orEmpty().sorted()

    fun has(assets: AssetManager, name: String) = runCatching { open(assets, name).close() }.isSuccess

    fun typeface(assets: AssetManager, name: String): Typeface = file(name)?.takeIf { apart(assets) }?.let(Typeface::createFromFile) ?: Typeface.createFromAsset(assets, name)

    /**
     * The app that has them inside leaves a copy in the same place, so that they are still there when the clean one, that
     * is the one with the new versions, is installed over it. [version]: once for each time it is installed. Not from the main thread.
     */
    fun keep(assets: AssetManager, version: String): Boolean {
        val to = home ?: return false
        if (apart(assets) || here() && File(to, FROM).let { it.exists() && it.readText() == version }) return false
        val new = File(to.path + ".new").apply { deleteRecursively() }
        val fine = runCatching {
            for (folder in FOLDERS) for (one in assets.list(folder).orEmpty()) if (NAME.matches("$folder/$one")) {
                val out = File(new, "$folder/$one").apply { parentFile!!.mkdirs() }
                assets.open("$folder/$one").use { from -> out.outputStream().use(from::copyTo) }
            }
            File(new, FROM).writeText(version)
            File(new, MARK).writeText(FORMAT)
            to.deleteRecursively()
            check(new.renameTo(to))
        }.isSuccess
        new.deleteRecursively()
        return fine
    }

    /** Takes the pack out of [from] and puts it in its place, whole or not at all. */
    fun take(from: InputStream): Boolean {
        val to = home ?: return false
        val new = File(to.path + ".new").apply { deleteRecursively() }
        val fine = runCatching {
            var known = false
            var all = 0L
            ZipInputStream(from.buffered()).use { zip ->
                while (true) {
                    val one = zip.nextEntry ?: break
                    if (one.name == MARK) {
                        check(zip.readBytes().decodeToString().trim() == FORMAT)
                        known = true
                        continue
                    }
                    check(known)  // it goes first: what is not ours is not even looked at
                    if (!NAME.matches(one.name)) continue
                    val out = File(new, one.name).apply { parentFile!!.mkdirs() }
                    out.outputStream().use { stream ->
                        val some = ByteArray(1 shl 16)
                        while (true) {
                            val n = zip.read(some)
                            if (n < 0) break
                            all += n
                            check(all < MOST)
                            stream.write(some, 0, n)
                        }
                    }
                }
            }
            check(known && File(new, "heroe").isDirectory)
            File(new, MARK).writeText(FORMAT)
            to.deleteRecursively()
            check(new.renameTo(to))
        }.isSuccess
        new.deleteRecursively()
        return fine
    }
}
