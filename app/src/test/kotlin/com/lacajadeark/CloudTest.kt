package com.lacajadeark

import com.lacajadeark.CloudCopy.Next
import android.content.ContentProvider
import android.content.ContentValues
import android.net.Uri
import android.os.Looper
import android.os.ParcelFileDescriptor
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import java.io.File

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
class CloudTest {
    private fun next(mine: String, changed: Boolean, there: String?, hasGame: Boolean = true) =
        CloudCopy.next(mine.split(' ').filter { it.isNotEmpty() }, changed, hasGame, there?.split(' '))

    @Test
    fun oneDeviceAtATime() {
        assertEquals(Next.SEND, next("", true, null))
        assertEquals(Next.SAME, next("", false, null, hasGame = false))
        assertEquals(Next.SAME, next("b a", false, "b a"))
        assertEquals(Next.SEND, next("b a", true, "b a"))
        assertEquals(Next.OFFER, next("a", false, "c b a"))
    }

    @Test
    fun aNewDevice() {
        assertEquals(Next.OFFER, next("", true, "b a", hasGame = false))
        assertEquals("what it had is not lost", Next.ASK, next("", true, "b a"))
    }

    @Test
    fun bothHavePlayed() {
        assertEquals(Next.ASK, next("a", true, "b a"))
        assertEquals("from the same one, each on its own", Next.ASK, next("c a", false, "b a"))
        assertEquals(Next.ASK, next("a", false, "z"))
    }

    /** The cloud still shows what it had before the last time. */
    @Test
    fun aCloudBehind() {
        assertEquals(Next.SEND, next("c b a", false, "b a"))
        assertEquals(Next.SEND, next("c b a", true, "b a"))
    }

    /** Two devices and a cloud that may answer late: nothing that was played can go unnoticed. */
    @Test
    fun nothingIsLostWhateverTheOrder() {
        class Device(var marks: List<String> = emptyList(), var played: Set<Int> = emptySet(), var changed: Boolean = false)
        repeat(3000) { seed ->
            val r = kotlin.random.Random(seed)
            val devices = List(2) { Device() }
            val cloud = mutableListOf<Pair<List<String>, Set<Int>>>()  // all it has ever had
            val kept = mutableSetOf<Int>()  // put aside when the player chose the other
            var n = 0
            repeat(30) {
                val d = devices[r.nextInt(2)]
                if (r.nextInt(3) > 0) {
                    d.played += n++
                    d.changed = true
                }
                val seen = cloud.getOrNull(cloud.size - 1 - if (r.nextInt(4) == 0) 1 else 0) ?: cloud.lastOrNull()
                fun send(there: List<String> = emptyList()) {
                    d.marks = if (d.changed || d.marks.isEmpty() || there.isNotEmpty()) CloudCopy.after("m${n++}", d.marks, there) else d.marks
                    d.changed = false
                    cloud += d.marks to d.played
                }
                fun take(copy: Pair<List<String>, Set<Int>>) {
                    kept += d.played - copy.second
                    d.marks = copy.first
                    d.played = copy.second
                    d.changed = false
                }
                when (CloudCopy.next(d.marks, d.changed, d.played.isNotEmpty(), seen?.first)) {
                    Next.SAME -> Unit
                    Next.SEND -> send()
                    Next.OFFER -> {
                        assertTrue("an offer never leaves anything behind", seen!!.second.containsAll(d.played - kept))
                        take(seen)
                    }
                    Next.ASK -> if (r.nextBoolean()) take(seen!!) else {
                        kept += seen!!.second - d.played
                        send(seen.first)
                    }
                }
                // Whatever was played is on a device or was put aside by the player's choice.
                val somewhere = devices.flatMap { it.played } + kept
                assertTrue("seed $seed", cloud.all { (_, all) -> somewhere.containsAll(all) })
            }
        }
    }

    private val app = RuntimeEnvironment.getApplication()

    private fun played(root: File, n: Int, more: Map<String, String> = emptyMap()) {
        for ((path, text) in mapOf("saves/terranigma-es.srm" to null, "states/es.last" to "moment $n", "states/es.last.pic" to "picture", "travels-es" to "f$n") + more) File(root, path).run {
            parentFile!!.mkdirs()
            if (text == null) writeBytes(ByteArray(Files.SAVE_SIZE) { (it * n).toByte() }) else writeText(text)
        }
    }

    private fun temp() = java.nio.file.Files.createTempDirectory("ark").toFile()

    @Test
    fun whatGoesInACopy() {
        val one = temp()
        played(one, 3, mapOf("saves/terranigma-es.srm.before" to "x", "states/es.s1.tmp" to "x", "terranigma-es.sfc" to "the game", "options" to "x"))
        File(one, "states/es.last").setLastModified(1_000_000_000_000)
        val copy = CloudCopy.of(CloudCopy.of(one, listOf("b", "a"), "Thor", "es", 12, "Krista").file)
        assertEquals(setOf("saves/terranigma-es.srm", "states/es.last", "states/es.last.pic", "travels-es"), copy.entries.keys)
        assertEquals(listOf("b", "a"), copy.lineage)
        assertEquals(listOf("Thor", "es", "12", "Krista"), listOf(copy.device, copy.language, "${copy.level}", copy.place))
        assertTrue(copy.hasGame)
        // In the place of another game: nothing of that one stays, and what is not of a game is not touched.
        val two = temp()
        played(two, 5, mapOf("states/es.s2" to "old", "options" to "mine"))
        copy.put(two)
        assertEquals("moment 3", File(two, "states/es.last").readText())
        assertEquals(1_000_000_000_000, File(two, "states/es.last").lastModified())
        assertFalse(File(two, "states/es.s2").exists())
        assertEquals("mine", File(two, "options").readText())
        assertEquals(copy.digest, CloudCopy.of(two, listOf("z"), "Odin", "es", 1, "").digest)
        played(two, 4)
        assertNotEquals(copy.digest, CloudCopy.of(two, listOf("z"), "Odin", "es", 1, "").digest)
        assertFalse("nobody has played", CloudCopy.of(temp(), listOf("z"), "Odin", "", 0, "").hasGame)
    }

    @Test
    fun aStrangeFile() {
        fun zip(vararg files: Pair<String, String>) = java.io.ByteArrayOutputStream().also { out ->
            java.util.zip.ZipOutputStream(out).use { z -> for ((name, text) in files) { z.putNextEntry(java.util.zip.ZipEntry(name)); z.write(text.toByteArray()) } }
        }.toByteArray()
        fun newer(bytes: ByteArray) = try { CloudCopy.of(bytes); null } catch (e: CloudCopy.Strange) { e.newer }
        assertEquals(false, newer("anything".toByteArray()))
        assertEquals(false, newer(zip("a" to "b")))
        assertEquals(false, newer(zip("manifest.json" to "{\"app\":\"other\",\"format\":1}")))
        assertEquals(true, newer(zip("manifest.json" to "{\"app\":\"la-caja-de-ark\",\"format\":9}")))
        // Names that would get out of their folder are left out.
        val copy = CloudCopy.of(zip("../../evil" to "x", "saves/../../es.last" to "x", "manifest.json" to "{\"app\":\"la-caja-de-ark\",\"format\":1}"))
        assertTrue(copy.entries.isEmpty())
    }

    /** One file, as the picker of Android would give it. */
    class Drive : ContentProvider() {
        override fun onCreate() = true
        override fun openFile(uri: Uri, mode: String): ParcelFileDescriptor {
            if (gone) throw java.io.FileNotFoundException()
            return ParcelFileDescriptor.open(file, ParcelFileDescriptor.parseMode(mode))
        }
        override fun query(u: Uri, p: Array<String>?, s: String?, a: Array<String>?, o: String?) = null
        override fun getType(uri: Uri) = null
        override fun insert(uri: Uri, values: ContentValues?) = null
        override fun delete(uri: Uri, s: String?, a: Array<String>?) = 0
        override fun update(uri: Uri, v: ContentValues?, s: String?, a: Array<String>?) = 0
    }

    private fun ask(what: ((Cloud.Answer) -> Unit) -> Unit): Cloud.Answer {
        var answer: Cloud.Answer? = null
        what { answer = it }
        repeat(500) {
            if (answer != null) return@repeat
            Thread.sleep(10)
            shadowOf(Looper.getMainLooper()).idle()
        }
        return answer!!
    }

    @Test
    fun theWholeWay() {
        file = File.createTempFile("cloud", ".ark")
        gone = false
        Robolectric.setupContentProvider(Drive::class.java, "drive")
        val uri = Uri.parse("content://drive/x")
        played(app.filesDir, 3)
        assertTrue((ask { Cloud.use(app, uri, it) } as Cloud.Answer.Fine).sent)
        assertFalse((ask { Cloud.sync(app, it) } as Cloud.Answer.Fine).sent)
        val first = CloudCopy.of(file!!.readBytes())
        // Another device goes on from there.
        val other = temp()
        first.put(other)
        played(other, 7)
        val theirs = CloudCopy.of(other, CloudCopy.after("x", first.lineage), "Odin", "es", 9, "Loire")
        file!!.writeBytes(theirs.file)
        val offer = ask { Cloud.sync(app, it) } as Cloud.Answer.Offer
        assertEquals("Odin", offer.there.device)
        // But it has been played here too, and the player prefers this one: the other is kept.
        played(app.filesDir, 4)
        val both = ask { Cloud.sync(app, it) } as Cloud.Answer.Ask
        assertTrue((ask { Cloud.keepMine(app, both.there, it) } as Cloud.Answer.Fine).sent)
        assertEquals("moment 4", String(CloudCopy.of(file!!.readBytes()).entries.getValue("states/es.last")))
        assertEquals(theirs.digest, Cloud.previous(app).single().digest)
        // Taking one: what was here is kept, and there is nothing to say to the cloud.
        val taken = CloudCopy.of(temp().also { played(it, 8) }, CloudCopy.after("y", CloudCopy.of(file!!.readBytes()).lineage), "Odin", "es", 10, "")
        file!!.writeBytes(taken.file)
        Cloud.take(app, (ask { Cloud.sync(app, it) } as Cloud.Answer.Offer).there, fromCloud = true)
        assertEquals("moment 8", File(app.filesDir, "states/es.last").readText())
        assertEquals(2, Cloud.previous(app).size)
        assertFalse((ask { Cloud.sync(app, it) } as Cloud.Answer.Fine).sent)
        // Without an answer nothing is lost, nor with a file of something else.
        gone = true
        assertEquals(Cloud.Why.NO_ANSWER, (ask { Cloud.sync(app, it) } as Cloud.Answer.Failed).why)
        gone = false
        file!!.writeText("something else")
        assertEquals(Cloud.Why.NOT_OURS, (ask { Cloud.sync(app, it) } as Cloud.Answer.Failed).why)
        assertEquals("something else", file!!.readText())
        Cloud.stop(app)
        assertFalse(Cloud.isOn(app))
    }

    private companion object {
        var file: File? = null
        var gone = false
    }
}
