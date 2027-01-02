package com.lacajadeark

import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import java.io.ByteArrayOutputStream
import java.io.File
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
class PackTest {
    private val assets = RuntimeEnvironment.getApplication().assets
    private val root = File.createTempFile("pack", "").apply { delete(); mkdirs() }
    private val home = File(root, "pack").also { Pack.home = it }

    @After
    fun leave() {
        Pack.home = null
        root.deleteRecursively()
    }

    private fun zip(vararg files: Pair<String, String>) = ByteArrayOutputStream().also { out ->
        ZipOutputStream(out).use { z -> for ((name, what) in files) z.run { putNextEntry(ZipEntry(name)); write(what.toByteArray()); closeEntry() } }
    }.toByteArray().inputStream()

    private val mark = "la-caja-de-ark.txt" to "1\n"

    @Test
    fun whatIsNotThePackIsLeft() {
        assertFalse(Pack.take("nothing".byteInputStream()))
        assertFalse(Pack.take(zip("heroe/ark.bin" to "x")))
        assertFalse(Pack.take(zip(mark)))
        assertFalse(Pack.take(zip("la-caja-de-ark.txt" to "2", "heroe/ark.bin" to "x")))  // for another version
        assertFalse(Pack.here())
        assertEquals(0, root.list()!!.size)
    }

    @Test
    fun takenAndKept() {
        assertTrue(Pack.take(zip(mark, "heroe/ark.bin" to "one", "drawn/zz-9.webp" to "two", "../out.webp" to "no", "heroe/../../out.bin" to "no", "other/a.webp" to "no")))
        assertTrue(Pack.here())
        assertEquals(listOf("pack"), root.list()!!.toList())
        assertEquals(setOf("heroe", "drawn", "la-caja-de-ark.txt"), home.list()!!.toSet())
        assertEquals("two", Pack.open(assets, "drawn/zz-9.webp").use { it.readBytes() }.decodeToString())
        assertFalse(Pack.take("nothing".byteInputStream()))  // the one that there was stays
        assertTrue(Pack.has(assets, "drawn/zz-9.webp"))
    }

    /** The app that has them inside leaves them for the clean one that comes after it: all that a pack has, and once for each version. */
    @Test
    fun theyStayWhenTheCleanOneComes() {
        org.junit.Assume.assumeTrue(!Pack.apart(assets))
        assertTrue(Pack.keep(assets, "1"))
        assertTrue(Pack.here())
        assertFalse(Pack.keep(assets, "1"))
        assertTrue(Pack.keep(assets, "2"))
        fun same(name: String) = assertTrue(name, File(home, name).readBytes().contentEquals(assets.open(name).use { it.readBytes() }))
        for (one in listOf("heroe/ark.bin", "gente/gente.bin", "mundo/lugares.bin", "intro/intro.bin", "video/video.bin", "icons/1.webp", "ark/titulo.webp", "letras/krista.ttf")) same(one)
        System.getenv("ARK_PACK")?.let { java.util.zip.ZipFile(it) }?.use { z ->
            for (e in z.entries()) if (!e.name.endsWith(".txt")) assertTrue(e.name, File(home, e.name).readBytes().contentEquals(z.getInputStream(e).readBytes()))
        }
    }
}
