package com.lacajadeark

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.ByteArrayOutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

class DataTest {
    @get:Rule val folder = TemporaryFolder()
    private val files by lazy { Files(folder.newFolder("files"), folder.newFolder("private")) }
    private val rom = ByteArray(Files.SIZE) { (it * 7).toByte() }

    @Test
    fun state() {
        val s = State.of("l\ten\ns\t1\t0\t1\t1\t5\t30\t44\t900\t120\t1250\t10\nm\t77\t64\t60\t264\t316\t0\t1024\t0\t960\nn\tCrysta\na\t16\t128\t160\ni\t0\t0\t16\t3\tS.Bulb\n")
        assertEquals("en", s.language)
        assertTrue(s.playing && s.box && s.free && !s.world)
        assertEquals(listOf(5, 30, 44, 120, 1250, 10), listOf(s.level, s.life, s.maxLife, s.toNext, s.gems, s.map))
        assertEquals(State.Area(77, 64, 60, 264, 316, 0, 1024, 0, 960), s.area)
        assertEquals("Crysta" to "S.Bulb", s.place to s.name(16))
        assertEquals(128 to 160, s.weapon to s.armour)
        assertFalse(State.of("").playing)
    }

    @Test
    fun romAsItComes() {
        assertArrayEquals(rom, Files.romIn(rom.inputStream()))
        assertArrayEquals(rom, Files.romIn((ByteArray(512) + rom).inputStream()))
        val zip = ByteArrayOutputStream().also { out ->
            ZipOutputStream(out).use {
                it.putNextEntry(ZipEntry("read me.txt")); it.write(1)
                it.putNextEntry(ZipEntry("x/game.sfc")); it.write(rom)
            }
        }.toByteArray()
        assertArrayEquals(rom, Files.romIn(zip.inputStream()))
        assertNull(Files.romIn(ByteArray(1000).inputStream()))
        assertNull(Files.romIn(ByteArray(0).inputStream()))
    }

    @Test
    fun eachLanguageApart() {
        assertNull(files.take(rom.inputStream()) { "" })
        assertEquals(emptyList<String>(), files.languages())
        assertEquals("en" to false, files.take(rom.inputStream()) { "en" })
        assertEquals("es" to false, files.take(rom.inputStream()) { "es" })
        assertEquals(listOf("es", "en"), files.languages())
        assertTrue(files.save("es") != files.save("en") && files.state("es", Slot.QUICK) != files.state("en", Slot.QUICK))
        // The emulator writes "<prefix>0" to "<prefix>2".
        assertEquals(files.autosavePrefix("es") + "0", files.state("es", Slot.AUTO_1).path)
    }

    @Test
    fun goingOnNeverUndoesASave() {
        assertFalse(files.canContinue("es"))
        val last = files.state("es", Slot.LAST)
        last.writeBytes(byteArrayOf(1))
        assertFalse(files.canContinue("es"))
        java.io.File("${last.path}.sram").writeBytes(byteArrayOf(5))
        assertTrue(files.canContinue("es"))
        files.save("es").writeBytes(byteArrayOf(5))
        assertTrue(files.canContinue("es"))
        files.save("es").writeBytes(byteArrayOf(6))
        assertFalse(files.canContinue("es"))
    }

    @Test
    fun savesOfOthers() {
        val save = ByteArray(Files.SAVE_SIZE) { (it % 251).toByte() }
        assertArrayEquals(save, Files.saveIn(save))
        assertArrayEquals(save, Files.saveIn(save + ByteArray(24576)))
        assertArrayEquals(save, Files.saveIn(save + save))
        assertArrayEquals(save, Files.saveIn(ByteArray(512) + save))
        assertNull(Files.saveIn(ByteArray(Files.SAVE_SIZE)))
        assertNull(Files.saveIn(save + ByteArray(8192) { it.toByte() }))
        files.save("es").writeBytes(byteArrayOf(9))
        files.replaceSave("es", save)
        assertArrayEquals(save, files.save("es").readBytes())
        assertArrayEquals(byteArrayOf(9), java.io.File("${files.save("es").path}.before").readBytes())
    }
}
