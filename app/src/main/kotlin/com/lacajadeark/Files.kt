package com.lacajadeark

import java.io.ByteArrayOutputStream
import java.io.File
import java.io.InputStream
import java.security.MessageDigest
import java.util.zip.ZipInputStream

/** The player's copies of the game and what is saved with each. The two languages never mix. */
class Files(private val root: File, private val private: File) {
    val saves = File(root, "saves").apply { mkdirs() }
    private val states = File(root, "states").apply { mkdirs() }

    fun rom(language: String) = File(private, "terranigma-$language.sfc")
    fun languages() = LANGUAGES.filter { rom(it).length() == SIZE.toLong() }

    /** What the cartridge keeps, named after the ROM as the emulator does. */
    fun save(language: String) = File(saves, "${rom(language).nameWithoutExtension}.srm")

    fun state(language: String, slot: Slot) = File(states, "$language.${slot.file}")
    fun autosavePrefix(language: String) = File(states, "$language.auto").path

    fun picture(state: File) = File("${state.path}.pic")

    /** Where he was at that moment; empty when it is not known, as in what was kept before 0.30. */
    fun place(state: File): String {
        val name = runCatching { File("${state.path}.place").readText() }.getOrDefault("")
        return if (name == "*") Texts(Say.WORLD) else name
    }

    /** Going on from the last time would undo what has been saved in the cartridge since then, if anything has. */
    fun canContinue(language: String): Boolean {
        val last = state(language, Slot.LAST)
        val then = File("${last.path}.sram")
        if (!last.exists() || !then.exists()) return false
        val now = save(language)
        return !now.exists() || now.readBytes().contentEquals(then.readBytes())
    }

    fun used(language: String) = Slot.entries.filter { state(language, it).exists() }

    /** Puts [bytes] in the place of the save, which stays beside it as ".before". */
    fun replaceSave(language: String, bytes: ByteArray) {
        val save = save(language)
        if (save.exists()) save.copyTo(File("${save.path}.before"), overwrite = true)
        val temp = File("${save.path}.new")
        temp.writeBytes(bytes)
        check(temp.renameTo(save))
    }

    /**
     * Takes the game out of [input], a ROM or a zip with it. [look] says what a file is: "es", "en" or nothing.
     * Null when it is not the game; if not, its language and whether it is one of the two known dumps.
     */
    fun take(input: InputStream, look: (String) -> String): Pair<String, Boolean>? {
        val bytes = romIn(input.buffered()) ?: return null
        private.mkdirs()
        val temp = File(private, "new.sfc")
        temp.writeBytes(bytes)
        val language = look(temp.path)
        if (language !in LANGUAGES || !temp.renameTo(rom(language))) {
            temp.delete()
            return null
        }
        return language to (sha1(bytes) in KNOWN)
    }

    companion object {
        val LANGUAGES = listOf("es", "en")
        const val SIZE = 0x400000
        const val SAVE_SIZE = 8192
        private const val MOST = SIZE + 0x100000
        private val KNOWN = setOf("1e1a85cf28bcb69cb34fc71f48347279d7cfea7e", "911239b4b21106ae4a284454d345c55554985525")

        private fun sha1(bytes: ByteArray) =
            MessageDigest.getInstance("SHA-1").digest(bytes).joinToString("") { "%02x".format(it) }

        /** The 4 MiB of the cartridge, without the 512 bytes that some copies carry before. */
        fun romIn(input: InputStream): ByteArray? {
            input.mark(8)
            val zipped = input.read() == 'P'.code && input.read() == 'K'.code
            input.reset()
            if (!zipped) return bare(read(input))
            val zip = ZipInputStream(input)
            while (true) {
                val entry = zip.nextEntry ?: return null
                if (!entry.isDirectory) bare(read(zip))?.let { return it }
            }
        }

        private fun bare(file: ByteArray) = when (file.size) {
            SIZE -> file
            SIZE + 512 -> file.copyOfRange(512, file.size)
            else -> null
        }

        fun read(input: InputStream, most: Int = MOST): ByteArray {
            val out = ByteArrayOutputStream()
            val part = ByteArray(64 * 1024)
            while (out.size() < most) {
                val n = input.read(part)
                if (n < 0) break
                out.write(part, 0, n)
            }
            return out.toByteArray()
        }

        /**
         * The 8 KiB of the cartridge in what another emulator has written: some fill the file up to a larger size or
         * repeat them. Null when it is something else, or a cartridge where nobody has saved.
         */
        fun saveIn(file: ByteArray): ByteArray? {
            val bare = if (file.size % 1024 == 512) file.copyOfRange(512, file.size) else file
            if (bare.size !in SAVE_SIZE..256 * 1024 || bare.size % SAVE_SIZE != 0) return null
            val save = bare.copyOf(SAVE_SIZE)
            val rest = SAVE_SIZE until bare.size
            if (!rest.all { bare[it] == bare.last() } && !rest.all { bare[it] == save[it % SAVE_SIZE] }) return null
            return save.takeIf { s -> s.any { it != s[0] } }
        }
    }
}

/** Where a moment of the game can be kept. */
enum class Slot(val file: String) {
    QUICK("quick"), S1("s1"), S2("s2"), S3("s3"), S4("s4"), S5("s5"), S6("s6"),
    AUTO_1("auto0"), AUTO_2("auto1"), AUTO_3("auto2"), LAST("last");

    val automatic get() = this >= AUTO_1

    val title get() = when {
        this == QUICK -> Texts(Say.QUICK)
        this == LAST -> Texts(Say.LAST)
        automatic -> Texts(Say.AUTO)
        else -> "${Texts(Say.SLOT)} $ordinal"
    }
}
