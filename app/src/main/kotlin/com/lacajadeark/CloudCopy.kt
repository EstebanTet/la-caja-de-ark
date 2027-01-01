package com.lacajadeark

import org.json.JSONArray
import org.json.JSONObject
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.security.MessageDigest
import java.util.zip.ZipEntry
import java.util.zip.ZipInputStream
import java.util.zip.ZipOutputStream

/**
 * A `.ark` file, a ZIP with all that has been played, and nothing of the game itself nor of the options: two devices are not set up
 * alike. [lineage] says where it comes from: a mark for each time it was sent, the last one first. No Android here.
 */
class CloudCopy private constructor(val file: ByteArray, val entries: Map<String, ByteArray>, manifest: JSONObject) {
    val digest = digest(entries)
    val lineage: List<String> = manifest.optJSONArray("lineage")?.let { a -> List(a.length()) { a.optString(it) } }?.ifEmpty { null } ?: listOf("copy:$digest")
    val device: String = manifest.optString("device")
    /** When it was last played. */
    val time = manifest.optLong("played")
    val language: String = manifest.optString("language")
    val level = manifest.optInt("level")
    val place: String = manifest.optString("place")
    private val times = manifest.optJSONObject("times") ?: JSONObject()
    val hasGame get() = entries.any { (path, bytes) -> isPlayed(path, bytes) }

    enum class Next {
        /** Both are the same. */
        SAME,

        /** This device has gone on from what is there. */
        SEND,

        /** The other device has gone on from what is here. */
        OFFER,

        /** Both have gone on, or they have nothing to do with each other: only the player knows. */
        ASK,
    }

    /** Not one of ours, or [newer] than what this version knows. */
    class Strange(val newer: Boolean) : IOException()

    /** In the place of what there is in [root]. Everything is written before anything is changed. */
    fun put(root: File) {
        val new = entries.map { (path, bytes) ->
            val to = File(root, path)
            to.parentFile?.mkdirs()
            val temp = File("${to.path}.new")
            temp.writeBytes(bytes)
            times.optLong(path).takeIf { it > 0 }?.let(temp::setLastModified)
            temp to to
        }
        for (file in here(root)) if (file.relativeTo(root).path !in entries) file.delete()
        for ((temp, to) in new) if (!temp.renameTo(to)) throw IOException("put")
    }

    companion object {
        private const val FORMAT = 1
        private const val MOST_MARKS = 200
        private const val MOST = 64 shl 20
        private val OURS = Regex("""saves/terranigma-(es|en)\.srm|states/(es|en)\.(quick|s[1-6]|auto[0-2]|last)(\.pic|\.place|\.sram)?|(travels|sayings)-(es|en)""")

        /** What goes in a copy, of all there is in [root]. */
        fun here(root: File): List<File> = (listOf("saves", "states").flatMap { File(root, it).listFiles().orEmpty().toList() } + root.listFiles().orEmpty())
            .filter { it.isFile && OURS.matches(it.relativeTo(root).path) }.sortedBy { it.path }

        fun of(root: File, lineage: List<String>, device: String, language: String, level: Int, place: String): CloudCopy {
            val out = ByteArrayOutputStream()
            val times = JSONObject()
            var played = 0L
            ZipOutputStream(out).use { zip ->
                fun put(path: String, bytes: ByteArray) {
                    zip.putNextEntry(ZipEntry(path))
                    zip.write(bytes)
                    zip.closeEntry()
                }
                for (file in here(root)) {
                    val path = file.relativeTo(root).path
                    times.put(path, file.lastModified())
                    if ('/' in path) played = maxOf(played, file.lastModified())
                    put(path, file.readBytes())
                }
                put(
                    "manifest.json",
                    JSONObject().put("format", FORMAT).put("app", "la-caja-de-ark").put("lineage", JSONArray(lineage)).put("device", device)
                        .put("played", played).put("language", language).put("level", level).put("place", place).put("times", times).toString().toByteArray(),
                )
            }
            return of(out.toByteArray())
        }

        fun of(file: ByteArray): CloudCopy {
            val entries = HashMap<String, ByteArray>()
            var manifest: JSONObject? = null
            try {
                val zip = ZipInputStream(ByteArrayInputStream(file))
                var left = MOST
                while (true) {
                    val entry = zip.nextEntry ?: break
                    if (entry.name != "manifest.json" && !OURS.matches(entry.name)) continue
                    val bytes = Files.read(zip, left)
                    left -= bytes.size
                    if (left <= 0) throw Strange(false)
                    if (entry.name == "manifest.json") manifest = JSONObject(String(bytes)) else entries[entry.name] = bytes
                }
            } catch (e: Strange) {
                throw e
            } catch (e: Exception) {
                throw Strange(false)
            }
            val about = manifest ?: throw Strange(false)
            if (about.optString("app") != "la-caja-de-ark") throw Strange(false)
            if (about.optInt("format") > FORMAT) throw Strange(true)
            return CloudCopy(file, entries, about)
        }

        /**
         * What there is to do. Clocks have no say: one may be wrong. [mine]: the marks of what was last sent or taken here;
         * [changed]: it has been played since; [there]: the marks of the cloud, null when there is nothing yet.
         *
         * A cloud can show for a while what it had before. Then the other device sends over something it has not seen, and its
         * marks lack ours: that is ASK, on this one.
         */
        fun next(mine: List<String>, changed: Boolean, hasGame: Boolean, there: List<String>?): Next = when {
            there.isNullOrEmpty() -> if (hasGame) Next.SEND else Next.SAME
            !hasGame -> Next.OFFER
            mine.isEmpty() -> Next.ASK
            there[0] == mine[0] -> if (changed) Next.SEND else Next.SAME
            mine[0] in there -> if (changed) Next.ASK else Next.OFFER
            there[0] in mine -> Next.SEND
            else -> Next.ASK
        }

        /** Marks for what goes on from both. */
        fun after(mark: String, mine: List<String>, there: List<String> = emptyList()) = (listOf(mark) + mine + there).distinct().take(MOST_MARKS)

        private fun isPlayed(path: String, bytes: ByteArray) = when {
            path.startsWith("saves/") -> Files.saveIn(bytes) != null
            path.startsWith("states/") -> !path.endsWith(".pic") && !path.endsWith(".place") && !path.endsWith(".sram")
            else -> false
        }

        /** The same for the same saves and states, whatever goes with them. */
        private fun digest(entries: Map<String, ByteArray>): String {
            val sum = MessageDigest.getInstance("SHA-256")
            entries.filter { (path, bytes) -> isPlayed(path, bytes) }.toSortedMap().forEach { (path, bytes) ->
                sum.update("$path\u0000${bytes.size}\u0000".toByteArray())
                sum.update(bytes)
            }
            return sum.digest().joinToString("") { "%02x".format(it) }
        }
    }
}
