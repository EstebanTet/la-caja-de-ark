package com.lacajadeark

import android.content.Context
import android.os.Handler
import android.os.Looper
import android.util.Log
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest
import java.util.concurrent.Executors

/**
 * The achievements of RetroAchievements, for the player who has an account there. Their library decides
 * (cpp/trophies.h); here its requests go out, only to their server and only after entering. The password is not kept:
 * what they give for it is. Main thread, but for the two of its own.
 */
object Trophies {
    /** One of them; [what]: what has to be done. */
    class Trophy(val won: Boolean, val points: Int, val title: String, val what: String)

    private const val TAG = "ArkTrophies"
    private const val PREFS = "trophies"  // out of the copies of Android, see res/xml
    private const val HOST = "retroachievements.org"
    private const val TIMEOUT_MS = 20_000
    private const val MOST = 4 * 1024 * 1024
    const val JOIN = "https://retroachievements.org/createaccount.php"

    private val main by lazy { Handler(Looper.getMainLooper()) }
    private val post by lazy { Executors.newSingleThreadExecutor { Thread(it, "trophies").apply { isDaemon = true } } }
    private var agent = ""
    /** Where the requests go: url, type and body, and back a status with what came. The tests put another. */
    internal var carry: (String, String, String) -> Pair<Int, ByteArray> = ::send
    private var loop: Thread? = null

    /** Who has entered, as they write it; null, nobody. */
    var user: String? = null
        private set
    var entering = false
        private set
    /** Why it was not possible. */
    var trouble: Say? = null
        private set
    /** How many are won and how many there are, once the game is known there. */
    var count: Pair<Int, Int>? = null
        private set

    var onChange: () -> Unit = {}
    /** One has just been won; null, all of them. */
    var onWon: (Trophy?) -> Unit = {}

    private fun prefs(context: Context) = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
    fun isOn(context: Context) = prefs(context).getString("token", null) != null
    fun name(context: Context) = user ?: prefs(context).getString("name", null).orEmpty()

    fun enter(context: Context, name: String, password: String) {
        if (entering || name.isBlank() || password.isEmpty()) return
        begin(context)
        entering = true
        trouble = null
        enter(name.trim().toByteArray(), password.toByteArray(), false)
        onChange()
    }

    fun leave(context: Context) {
        prefs(context).edit().clear().apply()
        if (playing) close()
        playing = false
        leave()
        user = null
        count = null
        trouble = null
        entering = false
        onChange()
    }

    /** The game that begins. Whoever enters later, with it going on, has its achievements from then on. */
    fun play(context: Context, rom: File) = main.post {
        game = rom
        count = null
        again(context)
    }

    /** As far as it did not get before: who it is, or the game. */
    fun again(context: Context) {
        val kept = prefs(context)
        val token = kept.getString("token", null) ?: return
        begin(context)
        if (user != null) return look()
        if (entering) return
        entering = true
        trouble = null
        enter(kept.getString("user", "").orEmpty().toByteArray(), token.toByteArray(), true)
        onChange()
    }

    private fun look() {
        val rom = game ?: return
        post.execute {
            val sum = runCatching { sum(rom) }.getOrNull() ?: return@execute
            main.post {
                if (game !== rom || user == null) return@post
                open(sum.toByteArray())
                playing = true
            }
        }
    }

    fun stop() {
        game = null
        count = null
        if (playing) close()
        playing = false
    }

    private var game: File? = null
    private var playing = false

    /** Those of the game that is being played. */
    fun all(): List<Trophy> = if (playing) read(String(list())) else emptyList()

    internal fun read(lines: String) = lines.lines().mapNotNull { line ->
        val f = line.split('\t')
        if (f.size < 4) null else Trophy(f[0] == "1", f[1].toIntOrNull() ?: 0, f[2], f[3]).let(Prizes::of)
    }

    internal fun sum(file: File): String {
        val md = MessageDigest.getInstance("MD5")
        file.inputStream().use { from ->
            val part = ByteArray(64 * 1024)
            while (true) md.update(part, 0, from.read(part).takeIf { it > 0 } ?: break)
        }
        return md.digest().joinToString("") { "%02x".format(it) }
    }

    private fun begin(context: Context) {
        if (loop != null) return
        val app = context.applicationContext
        agent = "LaCajaDeArk/${Updates.installed(app)} rcheevos/12.5"
        loop = Thread({
            while (true) {
                val next = String(next(1000))
                if (next.isEmpty()) {
                    if (Core.state() == 2) idle()  // the game waits, and its frames do not call
                    continue
                }
                val f = next.split('\n', limit = 4)
                val id = f[0].toIntOrNull() ?: continue
                if (id == 0) main.post { hear(app, f.getOrElse(1) { "" }.split('\t')) } else if (f.size == 4) post.execute {
                    val (status, body) = runCatching { carry(f[1], f[2], f[3]) }.getOrElse {
                        Log.w(TAG, "send: ${it.javaClass.simpleName}")
                        0 to ByteArray(0)
                    }
                    answer(id, status, body)
                }
            }
        }, "trophies-next").apply { isDaemon = true; start() }
    }

    private fun hear(context: Context, f: List<String>) {
        when (f[0]) {
            "user" -> if (entering) {
                entering = false
                user = f[1]
                trouble = null
                prefs(context).edit().putString("name", f[1]).putString("user", f.getOrElse(2) { f[1] }).putString("token", f.getOrElse(3) { "" }).apply()
                look()
            } else leave()  // who went away while they were answering
            "nouser" -> {
                entering = false
                val refused = f.getOrNull(1) == "1"
                trouble = if (refused) Say.TROPHY_WRONG else Say.TROPHY_NO_NET
                if (refused) prefs(context).edit().clear().apply()
            }
            "nogame" -> if (trouble == null && user != null) trouble = Say.TROPHY_NO_GAME
            "game" -> {
                count = (f.getOrNull(1)?.toIntOrNull() ?: 0) to (f.getOrNull(2)?.toIntOrNull() ?: 0)
                if (trouble == Say.TROPHY_NO_GAME) trouble = null
            }
            "won" -> onWon(Trophy(true, f.getOrNull(1)?.toIntOrNull() ?: 0, f.getOrElse(2) { "" }, f.getOrElse(3) { "" }).let(Prizes::of))
            "all" -> onWon(null)
        }
        onChange()
    }

    internal fun isAllowed(url: String): Boolean {
        val at = runCatching { java.net.URI(url) }.getOrNull() ?: return false
        return at.scheme == "https" && at.userInfo == null && at.host == HOST && at.port == -1
    }

    private fun send(url: String, type: String, body: String): Pair<Int, ByteArray> {
        if (!isAllowed(url)) throw IOException("host")
        val c = URL(url).openConnection() as HttpURLConnection
        try {
            c.connectTimeout = TIMEOUT_MS
            c.readTimeout = TIMEOUT_MS
            c.instanceFollowRedirects = false
            c.setRequestProperty("User-Agent", agent)
            if (body.isNotEmpty()) {
                c.doOutput = true
                c.setRequestProperty("Content-Type", type.ifEmpty { "application/x-www-form-urlencoded" })
                c.outputStream.use { it.write(body.toByteArray()) }
            }
            val status = c.responseCode
            val out = ByteArrayOutputStream()
            (if (status < 400) c.inputStream else c.errorStream)?.use { from ->
                val part = ByteArray(16 * 1024)
                while (true) {
                    val n = from.read(part)
                    if (n < 0) break
                    out.write(part, 0, n)
                    if (out.size() > MOST) throw IOException("too big")
                }
            }
            return status to out.toByteArray()
        } finally {
            c.disconnect()
        }
    }

    // cpp/trophies.cpp. The text goes as UTF-8.
    @JvmStatic private external fun enter(user: ByteArray, secret: ByteArray, token: Boolean)
    @JvmStatic private external fun leave()
    @JvmStatic private external fun open(sum: ByteArray)
    @JvmStatic private external fun close()
    @JvmStatic private external fun idle()
    @JvmStatic private external fun next(ms: Int): ByteArray
    @JvmStatic private external fun answer(id: Int, status: Int, body: ByteArray)
    @JvmStatic private external fun list(): ByteArray
}
