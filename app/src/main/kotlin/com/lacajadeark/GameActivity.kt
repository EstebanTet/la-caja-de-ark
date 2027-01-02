package com.lacajadeark

import android.app.Activity
import android.app.Presentation
import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Typeface
import android.hardware.display.DisplayManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.SystemClock
import android.provider.Settings
import android.view.Display
import android.view.InputDevice
import android.view.Gravity
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.View
import android.view.ViewGroup
import android.view.Window
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.widget.FrameLayout
import java.nio.ByteBuffer
import java.text.DateFormat
import java.util.Date
import java.util.concurrent.Executors
import kotlin.concurrent.thread

/** The upper screen: the game, its menus and its buttons. It also puts the panel on the lower one. */
class GameActivity : Activity(), PanelView.Actions {
    private val prefs by lazy { getSharedPreferences("settings", Context.MODE_PRIVATE) }
    private val files by lazy { Files(filesDir, noBackupFilesDir.resolve("roms")) }
    private val keys by lazy { Keys(prefs) }

    /** What waits for the game or for the disk, one thing after another. */
    private val work = Executors.newSingleThreadExecutor()
    private var busy = false

    private lateinit var root: FrameLayout
    private lateinit var hand: Hand
    private lateinit var surface: SurfaceView
    private lateinit var room: Picture
    private lateinit var border: BorderView
    private lateinit var menu: MenuView
    private lateinit var pad: TouchPad
    /** The menu of the game: on the lower screen, or over the game when there is no other. */
    private lateinit var over: PanelView
    private var panel: Panel? = null
    private val board get() = panel?.view?.takeUnless { raised } ?: over

    /** What the lower screen has is over the game now, and the lower one has the game, stopped. */
    private var raised = false

    /** "es" or "en"; null while there is no game. */
    private var language: String? = null
    private var art: Art? = null

    /** The emulator is on. */
    private var playing = false
    private var visible = false

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        Pack.home = noBackupFilesDir.resolve("pack")
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        surface = SurfaceView(this)
        border = BorderView(this)
        // The lists come over the menu of the game, and go back to it.
        menu = MenuView(this).apply { version = "v${Updates.installed(this@GameActivity)}"; onClose = { if (board.open) closeAll() else closeMenu() } }
        over = PanelView(this, Core, ::worldFile, this).apply {
            onTravel = ::travelled
            sayings = ::sayingsOf
            over = true
            visibility = View.GONE
        }
        pad = TouchPad(this, ::touched) {
            ways = it
            if (playing) push() else steerMenu(it)
        }.apply {
            look = padLook
            // What is under it: the rings of the things at hand.
            onElse = { x, y ->
                val (mine, its) = IntArray(2).also(::getLocationInWindow) to IntArray(2).also(hand::getLocationInWindow)
                if (handy) hand.at(x + mine[0] - its[0], y + mine[1] - its[1])?.let { if (it != 0) turnHand(it) }
            }
            onWake = { if (padWhen == PadWhen.AUTOMATIC && panel == null) wakePad(true) }
        }
        surface.holder.addCallback(object : SurfaceHolder.Callback {
            override fun surfaceCreated(holder: SurfaceHolder) {
                paceScreen(holder.surface)
                Core.setSurface(holder.surface)
            }

            override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) = Core.setSurface(holder.surface)
            override fun surfaceDestroyed(holder: SurfaceHolder) = Core.setSurface(null)
        })
        hand = Hand(this).apply {
            alpha = 0f
            onTurn = ::turnHand
        }
        room = Picture(this, surface, hand) { applyWide() }
        root = SwipeFrame(this, ::isFree, ::swiped).apply {
            setBackgroundColor(Art.rgb(0, 0, 0))
            addView(room)
            addView(border)  // over the picture: its sides are empty in the scenes of 4:3
            addView(over, MATCH_PARENT, MATCH_PARENT)
            addView(menu)
            addView(pad, MATCH_PARENT, MATCH_PARENT)
        }
        setContentView(root)
        root.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> if (strip != null) root.post(::fitStrip) }
        menu.onPlace = { pad.covered = it }
        menu.onUpdate = { if (menu.onPad != pad.onTrial) showPad() }
        menu.aside = { if (pad.inMenu && !pad.onTrial && pad.visibility == View.VISIBLE && !pad.asleep) pad.layout.side else 0f }
        padAwake = !hasPad()
        if (Build.VERSION.SDK_INT >= 33) {
            onBackInvokedDispatcher.registerOnBackInvokedCallback(android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT) { goBack() }
        }
        Core.setFastForwardVolume(if (fastSound) 100 else 0)
        Core.setShader(filter.path(this))
        Core.setSmooth(smooth)
        Core.setPainted(painted)
        Core.setDressed(peopleNew)
        thread {
            loadDrawings()
            Pack.keep(assets, packageManager.getPackageInfo(packageName, 0).let { "${it.versionName} ${it.lastUpdateTime}" })
        }
        Core.setLetters(letters.size)
        tell()
        Core.mend(assets.open("ark/texto-es.bin").use { it.readBytes() })
        Core.setMended(mended)
        Prizes.read(assets.open("ark/logros-es.txt").use { it.readBytes() }.decodeToString())
        Drawn.on = prefs.getBoolean("remastered", true) && !untouched
        Drawn.bare = Pack.apart(assets) && !Pack.here()
        Trophies.onChange = { menu.update() }
        Trophies.onWon = { one -> menu.say(if (one == null) Texts(Say.TROPHY_ALL) else "${Texts(Say.TROPHY_WON)}: ${art?.plain(one.title) ?: one.title}") }
        Core.setClimb(climb.ordinal)
        // It used to be put by itself: he walks unless somebody asks for it.
        if (!prefs.getBoolean("walks", false)) {
            Ease.set(prefs, Ease.RUN, false)
            prefs.edit().putBoolean("walks", true).apply()
        }
        Core.setEase(Ease.bits(Ease.of(prefs)))
        Core.setFine(fine)
        val ready = files.languages()
        val before = prefs.getString("language", null)
        take(before?.takeIf { it in ready } ?: ready.firstOrNull())
        showStart()
        tellNews()
        lookAtCloud()
    }

    /** What is painted over the game, if there is any. Not from the main thread. */
    private fun loadDrawings() {
        fun some(folder: String, list: String, give: (ByteArray, Array<ByteArray>) -> Unit) {
            val sheets = Pack.list(assets, folder).filter { it.endsWith(".webp") }
            fun read(name: String) = Pack.open(assets, "$folder/$name").use { it.readBytes() }
            if (sheets.isNotEmpty()) give(read(list), Array(sheets.size) { read(sheets[it]) })
        }
        some("intro", "intro.bin", Core::setReel)
        some("video", "video.bin", Core::setVideo)
        some("mundo", "lugares.bin", Core::setSheets)
        some("heroe", "ark.bin", Core::setHero)
        some("gente", "gente.bin", Core::setCrowd)
    }

    private fun bringPack(from: Uri) {
        menu.say(Texts(Say.LOOKING))
        inBackground({
            (runCatching { contentResolver.openInputStream(from)?.use(Pack::take) }.getOrNull() == true).also { if (it) loadDrawings() }
        }) { ok ->
            if (ok) {
                Drawn.forget()
                Drawn.bare = false
                drawings.clear()
                // It was made to be seen with the lights and the smooth motion: one may change it afterwards.
                if (untouched) swapVersion()
                smooth = true
                painted = true
                peopleNew = true
                prefs.edit().putBoolean("remastered", true).apply()
                Drawn.on = true
                Core.setSmooth(true)
                Core.setPainted(true)
                Core.setDressed(true)
                applyFilter(Filter.LIGHT)
                applyWide()
                take(language)
                if (!playing && !prefs.getBoolean(PACK_ASKED, false)) {
                    prefs.edit().putBoolean(PACK_ASKED, true).apply()
                    showStart()
                }
                menu.update()
            }
            menu.say(Texts(if (ok) Say.PACK_DONE else Say.PACK_BAD))
        }
    }

    /** The place of the picture, as big as the screen allows: 16:9 or 4:3. */
    private class Picture(context: Context, inside: View, over: View, val onSize: () -> Unit) : ViewGroup(context) {
        var wide = false
            set(value) {
                if (field == value) return
                field = value
                requestLayout()
            }

        init {
            addView(inside)
            addView(over)
        }

        override fun onSizeChanged(w: Int, h: Int, oldW: Int, oldH: Int) = onSize()

        override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {
            val across = if (wide) 16 else 4
            val down = if (wide) 9 else 3
            val w = minOf(r - l, (b - t) * across / down)
            val h = w * down / across
            val x = (r - l - w) / 2
            val y = (b - t - h) / 2
            for (i in 0 until childCount) getChildAt(i).run {
                measure(MeasureSpec.makeMeasureSpec(w, MeasureSpec.EXACTLY), MeasureSpec.makeMeasureSpec(h, MeasureSpec.EXACTLY))
                layout(x, y, x + w, y + h)
            }
        }
    }

    /** Wide if it is wanted and the screen is: on one almost square the scenes of 4:3 would be left small. */
    private fun applyWide() {
        val on = wide && room.width >= room.height * 1.5f
        Core.setWide(on)
        Core.setHandy(!untouched)
        room.post { room.wide = on }  // it may be in the middle of being measured
        border.roomy = on
        seeShape()
    }

    /** The border goes away with the scenes that fill the screen. */
    private fun seeShape() {
        border.wide = playing && !choosing && Core.wide()
        border.off = playing && !choosing && Core.signs() and BEGUN == 0
    }

    /** The border is being chosen: it is to be seen. */
    private var choosing = false

    /** Twice in each picture of the game. */
    private val watchShape = object : Runnable {
        override fun run() {
            seeShape()
            seeHand()
            seeShortcuts()
            room.postDelayed(this, 8)
        }
    }

    // ---- which game ----

    /** The version of the game to play and to take the pictures and the language of the menus from. */
    private fun take(which: String?) {
        val ok = which != null && Core.look(files.rom(which).path) == which
        if (language != which) stopMusic()  // it was of the other copy
        language = which.takeIf { ok }
        val spoken = language ?: if (resources.configuration.locales[0].language == "es") "es" else "en"
        Texts.language = spoken
        language?.let { prefs.edit().putString("language", it).apply() }
        dress()
        val letters = Typeface.createFromAsset(assets, "PixelifySans.ttf")
        art = Art(Core.takeIf { ok }, letters, spoken == "es").also {
            it.title = drawing("titulo.webp")
            it.studio = drawing("quintet.webp")
            it.backdrop = drawing("fondo.webp")
            it.timber = drawing("madera.webp")
            it.vellum = drawing("pergamino.webp")
            it.board()?.let(Core::setBoard)
            it.casket = drawing("cofre.webp")
            it.fittings = { name -> drawing("caja/$name.webp") }
            it.things = { id -> Drawn.thing(assets, id) }
            it.runner = drawing("anda.webp")
            it.looks = Look.entries.map { look -> drawing(look.file) }
            it.dress(ownLettering, assets)
            menu.art = it
            border.art = it
            pad.art = it
            over.art = it
            panel?.view?.art = it
            panel?.still?.art = it
            thread(name = "fine art") {
                it.refine()
                runOnUiThread { for (v in listOf(menu, border, pad, over, panel?.view, player, museum, strip)) v?.invalidate() }
            }
        }
        border.border = side
    }

    private val drawings = HashMap<String, Bitmap?>()
    private fun drawing(name: String) = drawings.getOrPut(name) { runCatching { Pack.open(assets, "ark/$name").use(BitmapFactory::decodeStream) }.getOrNull() }

    private fun pickGame() = ask(Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*").putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true), PICK_GAME)

    private fun bring(uris: List<Uri>) {
        if (uris.isEmpty()) return
        menu.say(Texts(Say.LOOKING))
        inBackground({
            uris.map { uri -> runCatching { contentResolver.openInputStream(uri)?.use { files.take(it, Core::look) } }.getOrNull() }
        }) { found ->
            val games = found.filterNotNull()
            if (games.isEmpty()) {
                language?.let { Core.look(files.rom(it).path) }
                return@inBackground menu.say(Texts(Say.NOT_IT))
            }
            // The Spanish one if it comes with the other; if there was one already, it goes on.
            take(language ?: games.map { it.first }.let { if ("es" in it) "es" else it[0] })
            showStart()
            menu.say(Texts(if (games.any { !it.second }) Say.CHANGED else Say.ADDED))
        }
    }

    // ---- before playing ----

    private fun showStart() {
        shutBoard()
        showPad()
        menu.start = true
        hum()
        menu.visibility = View.VISIBLE
        if (language != null && Pack.apart(assets) && !Pack.here() && !prefs.getBoolean(PACK_ASKED, false)) return askPack()
        menu.only(MenuView.Page("", language.let { if (it == null) "${Texts(Say.WELCOME)} ${Texts(Say.WELCOME_2)}" else "" }, leave = ::finish) {
            val now = language
            buildList {
                if (now == null) {
                    add(MenuView.Row(Texts(Say.PICK)) { pickGame() })
                } else {
                    if (files.canContinue(now)) add(MenuView.Row(Texts(Say.CONTINUE)) { goOn(now) })
                    add(MenuView.Row(Texts(Say.START)) { openBegin() })
                    if (files.used(now).isNotEmpty()) add(MenuView.Row(Texts(Say.LOAD)) { listLoad() })
                    add(MenuView.Row(Texts(Say.MUSEUM)) { openMuseum() })
                    add(MenuView.Row(Texts(Say.OPTIONS)) { openOptions() })
                }
                add(MenuView.Row(Texts(Say.EXIT)) { finish() })
                Updates.release?.let { add(MenuView.Row("${Texts(Say.NEW_VERSION)}: ${it.version}", foot = true) { openUpdates() }) }
            }
        })
    }

    /** Once, with the game already here and an app that came without the drawings: whoever has them brings them now. */
    private fun askPack() {
        fun on() {
            prefs.edit().putBoolean(PACK_ASKED, true).apply()
            showStart()
        }
        menu.only(MenuView.Page(Texts(Say.PACK), Texts(Say.PACK_ASK), leave = ::on) {
            listOf(MenuView.Row(Texts(Say.PACK_PICK)) { pickPack() }, MenuView.Row(Texts(Say.PACK_NOT)) { on() })
        })
    }

    private fun pickPack() = ask(Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*"), PACK)

    /** Before a new game: all that makes it kinder at once, or nothing of it. What is a trick is of whoever asks for it. */
    private fun openBegin(): Unit = menu.open(MenuView.Page(Texts(Say.BEGIN), Texts(Say.BEGIN_WHAT)) {
        fun row(title: Say, new: Boolean) = MenuView.Row(Texts(title)) {
            climb = if (new) Climb.EVEN else Climb.AS_MADE
            Core.setClimb(climb.ordinal)
            for (one in Ease.entries) Ease.set(prefs, one, new && one in Ease.NEW)
            Core.setEase(Ease.bits(Ease.of(prefs)))
            play(null)
        }
        listOf(row(Say.BEGIN_NEW, true), row(Say.BEGIN_OLD, false))
    })

    override var newcomer: Boolean
        get() = prefs.getBoolean("newcomer", true)
        set(value) = prefs.edit().putBoolean("newcomer", value).apply()

    override val runs get() = Ease.RUN in Ease.of(prefs)
    override fun keyOf(button: Button) = Keys.name(keys.key(button))

    // ---- new versions ----

    private fun openUpdates(): Unit = menu.open(MenuView.Page(Texts(Say.UPDATES), "${Texts(Say.INSTALLED)} ${Updates.installed(this)}" + (Updates.release?.let { new -> Updates.brief(new.notes, Texts.language)?.let { ". ${new.version}: $it" } } ?: "")) {
        listOf(
            MenuView.Row(when (Updates.state) {
                Updates.State.NOTHING -> Texts(Say.LOOK_NOW)
                Updates.State.LOOKING -> Texts(Say.LOOKING)
                Updates.State.LATEST -> Texts(Say.IS_LATEST)
                Updates.State.FOUND -> "${Texts(Say.GET_IT)} ${Updates.release?.version.orEmpty()}"
                Updates.State.DOWNLOADING -> "${Texts(Say.GETTING)}: ${Updates.percent} / 100"
                Updates.State.INSTALLING -> Texts(Say.PUTTING)
                Updates.State.FAILED -> Texts(Say.TRY_AGAIN)
            }) {
                when {
                    Updates.release == null -> Updates.look(this)
                    packageManager.canRequestPackageInstalls() -> Updates.install(this)
                    else -> ask(Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:$packageName")), ALLOW)
                }
            },
            MenuView.Row(Texts(Say.NEWS)) { openNews() },
            MenuView.Row(Texts(Say.TELL_NEW), onOff(Updates.auto(this)), change = { Updates.setAuto(this, !Updates.auto(this)) }),
        )
    })

    /** The version whose music sounds in the menu; only for [work]. */
    private var humming: String? = null
    /** On the way to the game. */
    private var starting = false

    /** The music of the game in the menu before it: on or off, as it should be now. */
    private fun hum() {
        if (work.isShutdown) return
        val now = language.takeIf { (music || box != null) && visible && menu.start && !starting }
        val rom = now?.let { files.rom(it).path }
        work.execute {
            if (humming == now) return@execute
            hush()
            if (now == null || rom == null) return@execute
            val place = java.io.File(cacheDir, "theme").apply { mkdirs() }
            if (Core.theme(rom, place.path, filesDir.path, java.io.File(place, now).path)) humming = now
        }
    }

    // ---- the music box ----

    private var player: PlayerView? = null
    /** While something of the music box sounds, or may go on. */
    private var box: Jukebox? = null
    private var strip: MusicBar? = null

    /** The song goes on, small, while one is somewhere else before the game. */
    private fun showStrip() {
        val now = box ?: return
        val pictures = art ?: return
        val view = MusicBar(this, now, pictures, ::openPlayer, ::stopMusic)
        view.aside = menu.aside
        strip = view
        root.addView(view, root.indexOfChild(pad), FrameLayout.LayoutParams(MATCH_PARENT, 0, Gravity.BOTTOM))
        fitStrip()
    }

    private fun hideStrip() {
        root.removeView(strip ?: return)
        strip = null
        fitStrip()
    }

    /** Nothing goes under it: the others are as much shorter. */
    private fun fitStrip() {
        val tall = if (strip == null) 0 else Math.round(MusicBar.TALL * minOf(root.height / 270f, root.width / 330f))
        fun fit(view: View?, change: (FrameLayout.LayoutParams) -> Boolean) {
            val now = view?.layoutParams as? FrameLayout.LayoutParams ?: return
            if (change(now)) view.layoutParams = now
        }
        fit(strip) { p -> (p.height != tall).also { p.height = tall } }
        for (view in listOf(menu, museum)) fit(view) { p -> (p.bottomMargin != tall).also { p.bottomMargin = tall } }
    }

    /** Back to the music of the menu, or to silence. */
    private fun stopMusic() {
        if (box == null) return
        box = null
        hideStrip()
        if (music) Core.play(-1, 0)
        hum()
    }

    private fun openPlayer() {
        val pictures = art ?: return
        if (player != null || busy) return
        val covers = HashMap<Track, Bitmap?>()
        val old = box
        val now = old ?: Jukebox(Core, Core.songs())
        box = now
        hideStrip()
        val view = PlayerView(this, now, pictures, { track, then ->
            if (track in covers) then(covers[track]) else work.execute {
                val made = Core.large(track.picture, 2) ?: Core.picture(track.picture)
                runOnUiThread {
                    covers[track] = made
                    then(made)
                }
            }
        }, ::closePlayer)
        view.aside = menu.aside
        player = view
        museum?.visibility = View.GONE
        hum()  // the chip has to be on, also for whoever wants no music in the menu
        root.addView(view, root.indexOfChild(pad), FrameLayout.LayoutParams(MATCH_PARENT, MATCH_PARENT))
        menu.visibility = View.GONE
        if (old == null) work.execute { runOnUiThread { if (player === view) now.toggle() } }
    }

    private fun closePlayer() {
        val view = player ?: return
        player = null
        root.removeView(view)
        museum.let { if (it != null) it.visibility = View.VISIBLE else menu.visibility = View.VISIBLE }
        if (view.box.playing) showStrip() else stopMusic()
    }

    // ---- the museum ----

    private var museum: MuseumView? = null
    private var curator: java.util.concurrent.ExecutorService? = null
    private val travels = java.util.concurrent.ConcurrentHashMap<String, Travels>()

    private fun travelsOf(language: String) = travels.getOrPut(language) { Travels(java.io.File(filesDir, "travels-$language")) }
    private val said = java.util.concurrent.ConcurrentHashMap<String, Sayings>()
    fun sayingsOf(language: String): Sayings = said.getOrPut(language) { Sayings(java.io.File(filesDir, "sayings-$language")) }
    fun travelled(where: State) {
        travelsOf(where.language).note(where.map, where.seen)
        Cloud.playing(this, where)
        Recap.note(prefs, where)
    }

    private fun openMuseum() {
        val pictures = art ?: return
        val now = language ?: return
        if (museum != null || busy) return
        // What is asked after leaving is no longer wanted.
        val maker = java.util.concurrent.ThreadPoolExecutor(1, 1, 0, java.util.concurrent.TimeUnit.SECONDS, java.util.concurrent.LinkedBlockingQueue(), java.util.concurrent.ThreadPoolExecutor.DiscardPolicy())
        val view = MuseumView(this, pictures, Core, travelsOf(now), maker, ::openPlayer, ::closeMuseum)
        view.aside = menu.aside
        museum = view
        curator = maker
        root.addView(view, root.indexOfChild(pad), FrameLayout.LayoutParams(MATCH_PARENT, MATCH_PARENT))
        fitStrip()
        menu.visibility = View.GONE
    }

    private fun closeMuseum() {
        val view = museum ?: return
        museum = null
        curator?.shutdownNow()
        curator = null
        root.removeView(view)
        menu.visibility = View.VISIBLE
    }

    /** Only from [work]. */
    private fun hush() {
        if (humming != null) Core.stop()
        humming = null
    }

    /** Turns the game on, at its beginning or at a moment kept in [from]. */
    private fun play(from: Slot?) {
        val now = language ?: return
        if (busy) return
        if (looking) {
            // There may be something newer to go on with. The wait has an end, see [lookAtCloud].
            afterLooking = { play(from) }
            return menu.say(Texts(Say.CLOUD_LOOKING))
        }
        starting = true
        box = null
        hideStrip()
        Core.setAutosavePrefix(files.autosavePrefix(now))
        Core.setAutosave(autosave)
        inBackground({
            hush()
            Core.start(files.rom(now).path, files.saves.path, filesDir.path)
            val end = SystemClock.uptimeMillis() + 8000
            while (Core.state() == 0 && Core.stats()[0] >= 0 && SystemClock.uptimeMillis() < end) Thread.sleep(10)
            val on = Core.state() != 0
            if (on) Trophies.play(this, files.rom(now)) else Core.stop()
            on to (from == null || on && Core.loadState(files.state(now, from).path))
        }) { (on, loaded) ->
            starting = false
            if (!on) {
                hum()
                return@inBackground menu.say(Texts(Say.FAILED))
            }
            playing = true
            menu.start = false
            closeMenu()
            if (!loaded) menu.say(Texts(Say.FAILED))
            if (!visible) Core.pause(true)
        }
    }

    /** Off, keeping the moment or not. */
    private fun leave(keep: Boolean, then: () -> Unit) {
        val now = language ?: return
        inBackground({
            val ok = !keep || Core.saveState(files.state(now, Slot.LAST).path)
            if (ok) Core.stop()
            ok
        }) { ok ->
            if (!ok) return@inBackground menu.say(Texts(Say.FAILED))
            playing = false
            Trophies.stop()
            Cloud.leave(this)
            then()
        }
    }

    // ---- the menu of the game ----

    /** Something is open, and the game waits. */
    private val stopped get() = menu.isOpen || board.open
    private var menuAt = 0L
    /** The menu was open on the lower screen when the app was left. */
    private var openBelow = false

    private fun openMenu(page: PanelView.Page? = null, above: Boolean = false) {
        if (!playing || busy) return
        val now = SystemClock.uptimeMillis()
        if (now - menuAt < 250) return  // the same press, told twice
        menuAt = now
        if (stopped) return closeMenu()
        stopKeys()
        Core.pause(true)
        if (above) raise(true)
        page?.let { board.show(it) }
        board.open = true
        if (board === over) over.visibility = View.VISIBLE else menu.waits = true
        showPad()
    }

    private fun raise(up: Boolean) {
        val below = panel?.view
        if (raised == up || below == null) return
        raised = up
        val (from, to) = if (up) below to over else over to below
        from.stop()
        to.follow(from)
        to.start()
        below.visibility = if (up) View.INVISIBLE else View.VISIBLE
        panel?.still?.run { if (up) show(surface) else hide() }
    }

    // ---- the finger that brings the lower screen ----

    /** Nothing else waits for a finger there, in pixels of the screen. */
    private fun isFree(x: Float, y: Float, begins: Boolean): Boolean {
        if (board.open) return !begins || board !== over || !over.drags(x, y)
        if (pad.takes(x, y)) return false
        val (mine, its) = IntArray(2).also(root::getLocationInWindow) to IntArray(2).also(hand::getLocationInWindow)
        return !begins || !handy || hand.at(x + mine[0] - its[0], y + mine[1] - its[1]) == null
    }

    /** Up, the lower screen comes over the game, that waits; down, it goes back. */
    private fun swiped(up: Boolean): Boolean {
        if (!playing || busy || menu.isOpen || player != null || museum != null) return false
        if (!up) {
            if (!board.open) return false
            if (board !== over) closeMenu()
            else over.animate().translationY(over.height.toFloat()).setDuration(SLIDE_MS).withEndAction(::closeMenu).start()
            return true
        }
        if (board.open || Core.signs() and IN_OLD_BOX != 0) return false
        openMenu(above = true)
        if (board !== over || !over.open) return over.open
        over.translationY = over.height.toFloat()
        over.animate().translationY(0f).setDuration(SLIDE_MS).withEndAction(null).start()
        return true
    }

    private fun shutBoard() {
        over.animate().cancel()
        over.translationY = 0f
        choosing = false
        border.border = side
        over.open = false
        over.visibility = View.GONE
        raise(false)
        panel?.view?.open = false
        menu.waits = false
    }

    override fun closeMenu() {
        if (!playing || busy) return
        menuAt = SystemClock.uptimeMillis()
        menu.closeAll()
        shutBoard()
        stopKeys()
        Core.setSpeed(speed)
        showPad()
        if (visible) Core.pause(false)
    }

    /** Stops the game for a list asked for from the lower screen while it was being played. */
    private fun halt() {
        if (!stopped) openMenu()
    }

    override fun openSave() {
        halt()
        openSlots(save = true)
    }

    override fun openLoad() {
        halt()
        openSlots(save = false)
    }

    override fun restart() {
        halt()
        askSure(Say.SURE_RESTART) { inBackground({ Core.reset() }) { closeMenu() } }
    }

    override fun exit(save: Boolean) {
        halt()
        if (save) leave(true, ::showStart) else askSure(Say.SURE_EXIT) { leave(false, ::showStart) }
    }

    override fun openOptions() {
        if (playing) halt()
        listOptions()
    }

    override fun act(deed: Deed, thing: Int, then: (Answer) -> Unit) {
        if (!playing) return
        inBackground({ Core.act(deed.ordinal, thing) }) {
            val answer = Answer.entries.getOrElse(it) { Answer.NOT_NOW }
            then(answer)
            if (answer == Answer.DONE && deed == Deed.CAST) spell = thing
            // To see it happen the game must go on.
            if (answer == Answer.DONE && (deed == Deed.USE || deed == Deed.CAST) && stopped) closeMenu()
            if (answer == Answer.DONE && deed == Deed.USE) menu.postDelayed({
                if (Core.signs() and IN_VAIN != 0) menu.say(Texts(Say.USELESS))
            }, 600)
        }
    }

    /** The spell of the button: the last one, or the one put there. */
    override var spell: Int
        get() = prefs.getInt("spell_$language", 0)
        set(value) = prefs.edit().putInt("spell_$language", value).apply()

    /** The drawing of Ark in his sheet. */
    override var look: Int
        get() = prefs.getInt("look", 0)
        set(value) = prefs.edit().putInt("look", value).apply()

    // ---- the things at hand, over the picture ----

    private val turning = Executors.newSingleThreadExecutor()
    private var handAsked = 0L
    private var turned = 0L

    /** They come and go with the rest of what the game writes there, and with its light. */
    private val handy get() = playing && !stopped && !choosing && Core.signs() and AT_HAND != 0

    private fun seeHand() {
        val signs = if (handy) Core.signs() else 0
        val light = (signs shr 8 and 15) / 15f
        if (hand.alpha != light) hand.alpha = light
        val now = android.os.SystemClock.uptimeMillis()
        if (signs == 0 || now - handAsked < 300) return
        handAsked = now
        hand.names = listOf(Button.PREVIOUS, Button.X, Button.NEXT).map { b -> keys.key(b).let { if (it == 0) "" else Keys.name(it) } }
        hand.low = pad.visibility == View.VISIBLE && !pad.asleep
        if (hand.art !== art) hand.art = art
        turning.execute {
            val s = State.of(Core.text())
            // What has just been chosen may not have reached the game.
            runOnUiThread { if (android.os.SystemClock.uptimeMillis() - turned > 400) hand.show(s.page(0), s.item) }
        }
    }

    private var shortcutsAsked = 0L

    /** On the screen, the button of the spells and that of the weapons are there once he has something for them to do. */
    private fun seeShortcuts() {
        val now = android.os.SystemClock.uptimeMillis()
        if (!playing || stopped || pad.visibility != View.VISIBLE || pad.asleep || now - shortcutsAsked < 500) return
        shortcutsAsked = now
        turning.execute {
            val s = State.of(Core.text())
            val idle = buildSet {
                if (s.page(3).isEmpty()) add(Button.SPELL)
                if (s.page(1).none { it.id != s.weapon }) add(Button.WEAPON)
            }
            runOnUiThread { pad.idle = idle }
        }
    }

    private fun turnHand(by: Int) {
        if (!handy) return
        hand.turn(by)
        turned = android.os.SystemClock.uptimeMillis()
        turning.execute {
            val now = State.of(Core.text())
            val id = hand.chosen
            // To put on what is on is to take it off: that is how nothing is left.
            if (id != now.item) Core.act(Deed.WEAR.ordinal, if (id != 0) id else now.item)
        }
    }

    /** As the game was made there are no rings: L2 is then a way to the menu, since Start is the game's. */
    private fun toNext(by: Int) = if (untouched) { if (by < 0) openMenu(PanelView.Page.MORE) else Unit } else turnHand(by)

    private fun castNow() {
        if (busy) return
        val have = State.of(Core.text()).page(3)
        val one = have.firstOrNull { it.id == spell } ?: have.firstOrNull() ?: return menu.say(Texts(Say.NO_MAGIC))
        act(Deed.CAST, one.id) { it.words?.let { why -> menu.say(Texts(why)) } }
    }

    private fun nextWeapon() {
        if (busy) return
        val now = State.of(Core.text())
        val have = now.page(1)
        if (have.isEmpty()) return menu.say(Texts(Say.NO_THINGS))
        val one = have[(have.indexOfFirst { it.id == now.weapon } + 1) % have.size]
        if (one.id == now.weapon) return menu.say(one.name)  // to put it on again would be to take it off
        act(Deed.WEAR, one.id) { menu.say(it.words?.let { why -> Texts(why) } ?: one.name) }
    }

    /** The two things that go to the button X at once: which ones, 0 for none. */
    override fun kept(slot: Int) = prefs.getInt("item${slot}_$language", 0)
    override fun keep(slot: Int, thing: Int) = prefs.edit().putInt("item${slot}_$language", thing).apply()

    override fun take(slot: Int) {
        if (busy || !playing) return
        val now = State.of(Core.text())
        val id = kept(slot)
        val one = now.page(0).firstOrNull { it.id == id }
        when {
            id == 0 -> menu.say(Texts(Say.HOLD_SLOT))
            one == null -> menu.say(Texts(Say.NONE_LEFT))
            one.id == now.item -> menu.say(one.name)  // to put it on again would be to take it off
            else -> act(Deed.WEAR, id) { menu.say(it.words?.let { why -> Texts(why) } ?: one.name) }
        }
    }

    private fun askSure(what: Say, yes: () -> Unit): Unit = menu.open(MenuView.Page(Texts(what)) {
        listOf(MenuView.Row(Texts(Say.NO)) { if (menu.isOpen) menu.back() }, MenuView.Row(Texts(Say.YES)) { yes() })
    })

    private fun goBack() {
        when {
            busy -> Unit
            player != null -> closePlayer()
            museum != null -> if (museum?.back() == false) closeMuseum()
            waitingKey != null -> endWait()
            menu.isOpen -> menu.back()
            board.open -> if (!board.back()) closeMenu()
            else -> openMenu()
        }
    }

    // ---- moments of the game ----

    private fun slotRow(slot: Slot, act: () -> Unit): MenuView.Row {
        val file = files.state(language ?: "es", slot)
        val day = if (file.exists()) DATE.format(Date(file.lastModified())) else Texts(Say.EMPTY)
        return MenuView.Row(slot.title, day, picture = pictureOf(slot), act = act)
    }

    /** What was seen at that moment. It is read once, and made finer a little later. */
    private fun pictureOf(slot: Slot): () -> Bitmap? {
        val file = files.state(language ?: "es", slot)
        var read = false
        var picture: Bitmap? = null
        return {
            if (!read) {
                val from = files.picture(file)
                picture = pictureOf(from)
                if (picture != null) work.execute {
                    Core.large("shot:${from.path}", 2)?.let { fine -> runOnUiThread { picture = fine; menu.invalidate() } }
                }
            }
            read = true
            picture
        }
    }

    private fun pictureOf(file: java.io.File): Bitmap? {
        val across = when (file.length()) {
            256 * 224 * 2L -> 256
            WIDE * 224 * 2L -> WIDE
            else -> return null
        }
        return Bitmap.createBitmap(across, 224, Bitmap.Config.RGB_565).apply { copyPixelsFromBuffer(ByteBuffer.wrap(file.readBytes())) }
    }

    private fun openSlots(save: Boolean) {
        val now = language ?: return
        val used = files.used(now)
        val slots = if (save) Slot.entries.filter { !it.automatic } else used
        if (slots.isEmpty()) return menu.say(Texts(Say.NONE_SAVED))
        val page = slots.map { slot ->
            slotRow(slot) {
                when {
                    !save -> keep(false, slot)
                    slot in used && slot != Slot.QUICK -> askSure(Say.SURE_REPLACE) { keep(true, slot) }
                    else -> keep(true, slot)
                }
            }
        }
        menu.open(MenuView.Page(Texts(if (save) Say.SAVE else Say.LOAD_NOW)) { page })
    }

    private fun listLoad() {
        val rows = files.used(language ?: return).map { slot -> slotRow(slot) { play(slot) } }
        menu.open(MenuView.Page(Texts(Say.LOAD)) { rows + MenuView.Row(Texts(Say.CLOUD)) { openCloud() } })
    }

    private fun keep(save: Boolean, slot: Slot) {
        if (!playing) return
        val path = files.state(language ?: return, slot).path
        if (!save && !java.io.File(path).exists()) return menu.say(Texts(Say.NONE_SAVED))
        inBackground({ if (save) Core.saveState(path) else Core.loadState(path) }) { ok ->
            if (ok && stopped) closeMenu()
            menu.say(if (ok) "${Texts(if (save) Say.SAVED else Say.LOADED)}: ${slot.title}" else Texts(Say.FAILED))
        }
    }

    override fun quickSave() = keep(true, Slot.QUICK)

    /** What one has now would be gone: first it says where, when and how it was. */
    override fun quickLoad() {
        if (!playing || busy) return
        val file = files.state(language ?: return, Slot.QUICK)
        if (!file.exists()) return menu.say(Texts(Say.NONE_SAVED))
        val going = !stopped
        if (going) openMenu()
        if (!stopped) return
        val picture = pictureOf(Slot.QUICK)
        val no = { if (going) closeMenu() else menu.back() }
        val note = listOf(files.place(file), DATE.format(Date(file.lastModified()))).filter { it.isNotEmpty() }.joinToString(" · ") + "\n" + Texts(Say.SURE_LOAD_NOTE)
        menu.open(MenuView.Page(Texts(Say.SURE_LOAD), note, leave = if (going) ({ closeMenu() }) else null) {
            listOf(MenuView.Row(Texts(Say.NO), picture = picture, act = no), MenuView.Row(Texts(Say.YES_LOAD), picture = picture) { keep(false, Slot.QUICK) })
        })
    }

    // ---- options ----

    /** Everything as the console showed it, in 4:3 and with no border. What had been chosen is kept for when one comes back. */
    private var untouched: Boolean
        get() = prefs.getBoolean("untouched", false)
        set(value) = prefs.edit().putBoolean("untouched", value).apply()
    override val asMade get() = untouched

    /** From one to the other at once, also in the middle of the game. */
    override fun swapVersion() {
        untouched = !untouched
        applyFilter(filter)
        Core.setSmooth(smooth)
        Core.setPainted(painted)
        Core.setDressed(peopleNew)
        Core.setLetters(letters.size)
        Core.setFine(fine)
        Core.setMended(mended)
        if (language == "es") Core.look(files.rom("es").path)
        tell()
        dress()
        Drawn.on = prefs.getBoolean("remastered", true) && !untouched
        art?.restyle()
        writeAs()
        border.border = side
        applyWide()
        menu.update()
        menu.say(Texts(if (untouched) Say.VERSION_OLD else Say.VERSION_NEW))
    }

    private var filter: Filter
        get() = if (untouched) (if (Core.shadersAvailable()) Filter.PIXEL else Filter.PLAIN) else Filter.entries.firstOrNull { it.name == prefs.getString("filter", null) } ?: Filter.LIGHT
        set(value) = prefs.edit().putString("filter", value.name).apply()
    /** The ones of RetroArch need their library. */
    private val filters get() = Filter.entries.filter { Core.shadersAvailable() || it.preset == null || it.own }
    private var side: Border
        get() = if (untouched) Border.BLACK else Border.entries.firstOrNull { it.name == prefs.getString("border", null) } ?: Border.CHEST
        set(value) = prefs.edit().putString("border", value.name).apply()
    private var wide: Boolean
        get() = if (untouched) false else prefs.getBoolean("wide", true)
        set(value) = prefs.edit().putBoolean("wide", value).apply()
    private var autosave: Boolean
        get() = prefs.getBoolean("autosave", true)
        set(value) = prefs.edit().putBoolean("autosave", value).apply()
    private var painted: Boolean
        get() = if (untouched) false else prefs.getBoolean("painted", true)
        set(value) = prefs.edit().putBoolean("painted", value).apply()
    private var peopleNew: Boolean
        get() = if (untouched) false else prefs.getBoolean("dressed", true)
        set(value) = prefs.edit().putBoolean("dressed", value).apply()
    private var smooth: Boolean
        get() = if (untouched) false else prefs.getBoolean("smooth", true)
        set(value) = prefs.edit().putBoolean("smooth", value).apply()
    private var letters: Letters
        get() = if (untouched) Letters.AS_MADE else Letters.entries.firstOrNull { it.name == prefs.getString("letters", null) } ?: Letters.SMALL
        set(value) = prefs.edit().putString("letters", value.name).apply()
    private var climb: Climb
        get() = Climb.entries.firstOrNull { it.name == prefs.getString("climb", null) } ?: Climb.EVEN
        set(value) = prefs.edit().putString("climb", value.name).apply()
    private var music: Boolean
        get() = prefs.getBoolean("music", true)
        set(value) = prefs.edit().putBoolean("music", value).apply()
    private var fastSound: Boolean
        get() = prefs.getBoolean("fast_sound", true)
        set(value) = prefs.edit().putBoolean("fast_sound", value).apply()

    private fun kept(key: String): Lettering {
        val there = Lettering.here(assets)
        return there.firstOrNull { it.name == prefs.getString(key, Lettering.KRISTA.name) } ?: Lettering.GRENZE
    }
    private var lettering: Lettering
        get() = if (untouched) Lettering.AS_MADE else kept("lettering")
        set(value) = prefs.edit().putString("lettering", value.name).apply()
    private var ownLettering: Lettering
        get() = if (untouched) Lettering.AS_MADE else kept("ownLettering")
        set(value) = prefs.edit().putString("ownLettering", value.name).apply()
    private var windowColor: WindowColor
        get() = if (untouched) WindowColor.AS_MADE else WindowColor.entries.firstOrNull { it.name == prefs.getString("window", null) } ?: WindowColor.AS_MADE
        set(value) = prefs.edit().putString("window", value.name).apply()
    private var writing: Writing
        get() = if (untouched) Writing.AS_MADE else Writing.entries.firstOrNull { it.name == prefs.getString("writing", null) } ?: Writing.AS_MADE
        set(value) = prefs.edit().putString("writing", value.name).apply()
    private var mended: Boolean
        get() = if (untouched) false else prefs.getBoolean("mended", true)
        set(v) = prefs.edit().putBoolean("mended", v).apply()

    private var fine: Int
        get() = if (untouched) 1 else prefs.getInt("fine", 2)
        set(value) = prefs.edit().putInt("fine", value).apply()
    private var padWhen: PadWhen
        get() = PadWhen.entries.firstOrNull { it.name == prefs.getString("pad", null) } ?: PadWhen.AUTOMATIC
        set(value) = prefs.edit().putString("pad", value.name).apply()
    private var padLook: PadLook
        get() {
            val first = PadLook()
            val before = when (prefs.getString("pad_size", null)) { "SMALL" -> 80; "BIG" -> 120; else -> first.keys }  // up to 1.0
            return PadLook(
                prefs.getInt("pad_cross", first.cross), prefs.getInt("pad_keys", before), prefs.getInt("pad_solid", first.solid),
                prefs.getInt("pad_high", first.high), prefs.getInt("pad_inside", first.inside), prefs.getBoolean("pad_buzz", first.buzz),
            )
        }
        set(value) {
            prefs.edit().putInt("pad_cross", value.cross).putInt("pad_keys", value.keys).putInt("pad_solid", value.solid)
                .putInt("pad_high", value.high).putInt("pad_inside", value.inside).putBoolean("pad_buzz", value.buzz).apply()
            pad.look = value
        }
    /** The menu over the game also where there is a lower screen. */
    private var alwaysOver: Boolean
        get() = prefs.getBoolean("always_over", false)
        set(value) = prefs.edit().putBoolean("always_over", value).apply()

    private fun onOff(on: Boolean) = Texts(if (on) Say.ON else Say.OFF)

    private fun <T> next(all: List<T>, now: T, by: Int) = all[(all.indexOf(now) + by + all.size) % all.size]

    private fun listOptions(): Unit = menu.open(MenuView.Page(Texts(Say.OPTIONS)) {
        buildList {
            if (!playing) {
                val ready = files.languages()
                if (ready.size > 1) {
                    add(MenuView.Row(Texts(Say.LANGUAGE), NAMES[language], change = {
                        take(next(ready, language ?: ready[0], it))
                        showStart()
                        listOptions()
                    }))
                } else {
                    add(MenuView.Row(Texts(Say.ADD_VERSION)) { pickGame() })
                }
            }
            if (!playing && Pack.apart(assets)) add(MenuView.Row(Texts(Say.PACK), Texts(if (Pack.here()) Say.PACK_ON else Say.PACK_LOAD)) {
                pickPack()  // also over another, older
            })
            add(MenuView.Row(Texts(Say.TOUCH), Texts(padWhen.title)) { openPad() })
            add(MenuView.Row(Texts(Say.TRICKS)) { openTricks() })
            add(MenuView.Row(Texts(Say.TROPHIES), Trophies.count?.let { "${it.first}/${it.second}" } ?: onOff(Trophies.isOn(this@GameActivity))) { openTrophies() })
            if (!playing) add(MenuView.Row(Texts(Say.MUSIC), onOff(music), change = {
                music = !music
                hum()
            }))
            add(MenuView.Row(Texts(Say.VERSION), Texts(if (untouched) Say.VERSION_OLD else Say.VERSION_NEW), change = { swapVersion() }))
            if (!untouched) add(MenuView.Row(Texts(Say.FILTER), when {
                !Core.shaderTooMuch() -> Texts(filter.title)
                filter == Filter.LIGHT -> Texts(Say.PIC_DARK)
                else -> "${Texts(filter.title)} (${Texts(Say.SIMPLER)})"
            }, change = { applyFilter(next(filters, filter, it)) }))
            val again = !Pack.apart(assets) || Pack.here()
            if (!untouched && again) add(MenuView.Row(Texts(Say.STYLE), Texts(if (Drawn.on) Say.STYLE_NEW else Say.STYLE_OLD), change = {
                Drawn.on = !Drawn.on
                prefs.edit().putBoolean("remastered", Drawn.on).apply()
                art?.restyle()
                for (v in listOf(pad, border, over, panel?.view)) v?.invalidate()
            }))
            if (filter.own && again) add(MenuView.Row(Texts(Say.GROUNDS), Texts(if (painted) Say.GROUNDS_NEW else Say.GROUNDS_OLD), change = {
                painted = !painted
                Core.setPainted(painted)
            }))
            if (filter.own && again) add(MenuView.Row(Texts(Say.FIGURES), Texts(if (peopleNew) Say.FIGURES_NEW else Say.FIGURES_OLD), change = {
                peopleNew = !peopleNew
                Core.setDressed(peopleNew)
            }))
            if (filter.own) add(MenuView.Row(Texts(Say.SMOOTH), onOff(smooth), change = {
                smooth = !smooth
                Core.setSmooth(smooth)
                surface.holder.surface?.takeIf { s -> s.isValid }?.let(::paceScreen)
            }))
            if (!untouched) add(MenuView.Row(Texts(Say.TALKS)) { openTalks() })
            if (!untouched) add(MenuView.Row(Texts(Say.FINE), if (fine > 1) "x$fine" else Texts(Say.OFF), change = {
                fine = next(listOf(1, 2, 3, 4), fine, it)
                Core.setFine(fine)
            }))
            if (!untouched) add(MenuView.Row(Texts(Say.SHAPE), Texts(if (wide) Say.WIDE else Say.NARROW), change = {
                wide = !wide
                applyWide()
            }))
            if (!untouched) add(MenuView.Row(Texts(Say.BORDER), Texts(side.title)) { openBorders() })
            add(MenuView.Row(Texts(Say.BUTTONS)) { openButtons() })
            if (!playing && otherScreen() != null) add(MenuView.Row(Texts(Say.PANEL_AT), Texts(if (alwaysOver) Say.ABOVE else Say.BELOW), change = {
                alwaysOver = !alwaysOver
                if (alwaysOver) hidePanel() else showPanel()
            }))
            add(MenuView.Row(Texts(Say.AUTOSAVE), onOff(autosave), change = {
                autosave = !autosave
                Core.setAutosave(autosave)
            }))
            add(MenuView.Row(Texts(Say.FAST_SOUND), onOff(fastSound), change = {
                fastSound = !fastSound
                Core.setFastForwardVolume(if (fastSound) 100 else 0)
            }))
            if (!playing) add(MenuView.Row(Texts(Say.CLOUD), onOff(Cloud.isOn(this@GameActivity))) { openCloud() })
            if (!playing) add(MenuView.Row(Texts(Say.SAVE_FILE)) { openSaveFile() })
            if (!playing) add(MenuView.Row(Texts(Say.UPDATES), Updates.installed(this@GameActivity)) { openUpdates() })
            add(MenuView.Row(Texts(Say.ABOUT)) { openCredits() })
        }
    })

    /** The buttons of the screen, that are seen meanwhile as they will be. */
    private fun openPad(): Unit = menu.open(MenuView.Page(Texts(Say.TOUCH), pad = true) {
        fun row(what: Say, all: List<Int>, now: Int, with: PadLook.(Int) -> PadLook) =
            MenuView.Row(Texts(what), "$now %", slide = MenuView.Slide(all, now) { padLook = padLook.with(it) })
        val look = padLook
        listOf(
            MenuView.Row(Texts(Say.TOUCH_WHEN), Texts(padWhen.title), change = {
                padWhen = next(PadWhen.entries, padWhen, it)
                padAwake = !hasPad()
                showPad()
            }),
            row(Say.TOUCH_CROSS, PadLook.CROSS, look.cross) { copy(cross = it) },
            row(Say.TOUCH_SIZE, PadLook.KEYS, look.keys) { copy(keys = it) },
            row(Say.TOUCH_SOLID, PadLook.SOLID, look.solid) { copy(solid = it) },
            row(Say.TOUCH_HIGH, PadLook.PLACE, look.high) { copy(high = it) },
            row(Say.TOUCH_INSIDE, PadLook.PLACE, look.inside) { copy(inside = it) },
            MenuView.Row(Texts(Say.TOUCH_BUZZ), onOff(look.buzz), change = { padLook = padLook.copy(buzz = !padLook.buzz) }),
            MenuView.Row(Texts(Say.TOUCH_FIRST)) {
                padLook = PadLook()
                menu.update()
            },
            MenuView.Row(Texts(Say.ACCEPT), button = true) { menu.back() },
        )
    })

    private fun openTrophies(): Unit = menu.open(MenuView.Page(Texts(Say.TROPHIES), Texts(Say.TROPHIES_WHAT)) {
        val state = Trophies.trouble?.let { Texts(it) }
        if (Trophies.entering) listOf(MenuView.Row(Texts(Say.TROPHY_ENTERING)))
        else if (Trophies.isOn(this)) listOfNotNull(
            MenuView.Row(Texts(Say.TROPHY_LIST), Trophies.count?.let { "${it.first}/${it.second}" }) { listTrophies() },
            state?.let { MenuView.Row(it, Texts(Say.TROPHY_AGAIN)) { Trophies.again(this) } },
            MenuView.Row(Texts(Say.TROPHY_LEAVE), art?.plain(Trophies.name(this))) { Trophies.leave(this) },
        ) else listOfNotNull(
            state?.let { MenuView.Row(it) },
            MenuView.Row(Texts(Say.TROPHY_ENTER)) { askAccount() },
            MenuView.Row(Texts(Say.TROPHY_JOIN)) {
                runCatching { startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(Trophies.JOIN))) }.onFailure { menu.say(Texts(Say.FAILED)) }
            },
        )
    })

    private fun listTrophies() {
        val all = Trophies.all()
        if (all.isEmpty()) return menu.say(Texts(Say.TROPHY_PLAY_FIRST))
        fun plain(text: String) = art?.plain(text) ?: text
        menu.open(MenuView.Page("${Texts(Say.TROPHIES)} ${all.count { it.won }}/${all.size}", tell = { i ->
            all.getOrNull(i)?.let { "${plain(it.what)} (${it.points} ${Texts(Say.TROPHY_POINTS)})" }.orEmpty()
        }) {
            all.map { one ->
                // The longest do not fit with their mark.
                val room = if (one.won) 200f else 220f
                var title = plain(one.title)
                if ((art?.width(title) ?: 0f) > room) {
                    while (title.isNotEmpty() && (art?.width("$title...") ?: 0f) > room) title = title.dropLast(1)
                    title = title.trimEnd() + "..."
                }
                MenuView.Row(title, done = one.won)
            }
        })
    }

    /** Written with the keyboard of Android. */
    private fun askAccount() {
        fun field(hint: Say, kind: Int) = android.widget.EditText(this).apply {
            this.hint = Texts(hint)
            inputType = android.text.InputType.TYPE_CLASS_TEXT or kind
            imeOptions = android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI
            isSaveEnabled = false
        }
        val name = field(Say.TROPHY_USER, android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS)
        val password = field(Say.TROPHY_PASSWORD, android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD)
        val space = (20 * resources.displayMetrics.density).toInt()
        val both = android.widget.LinearLayout(this).apply {
            orientation = android.widget.LinearLayout.VERTICAL
            setPadding(space, space / 2, space, 0)
            addView(name)
            addView(password)
        }
        android.app.AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
            .setTitle("RetroAchievements")
            .setMessage(Texts(Say.TROPHY_KEEP))
            .setView(android.widget.ScrollView(this).apply { addView(both) })
            .setPositiveButton(Texts(Say.TROPHY_ENTER)) { _, _ -> Trophies.enter(this, name.text.toString(), password.text.toString()) }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
    }

    /** How what is said looks, with a window of it at the side. */
    private fun openTalks() {
        var shown: Pair<Any, android.graphics.Bitmap>? = null
        fun sample(): android.graphics.Bitmap {
            val key = Triple(windowColor, writing, if (filter.own) lettering else Lettering.AS_MADE)
            shown?.let { if (it.first == key) return it.second }
            return Lettering.sample(assets, key.first, key.second, key.third) { c, text, x, y, ink, shade -> art?.sample(c, text, x, y, ink, shade) }.also { shown = key to it }
        }
        fun row(title: Say, value: String, change: (Int) -> Unit) = MenuView.Row(Texts(title), value, picture = ::sample, change = change)
        menu.open(MenuView.Page(Texts(Say.TALKS)) {
            listOfNotNull(
                if (filter.own) row(Say.TYPE, lettering.title) {
                    lettering = next(Lettering.here(assets), lettering, it)
                    dress()
                } else null,
                MenuView.Row(Texts(Say.TYPE_HERE), ownLettering.title, picture = ::sample, change = {
                    ownLettering = next(Lettering.here(assets), ownLettering, it)
                    writeAs()
                }),
                if (filter.own) row(Say.LETTERS, Texts(letters.title)) {
                    letters = next(Letters.entries, letters, it)
                    Core.setLetters(letters.size)
                } else null,
                row(Say.TELL, Texts(telling.title)) {
                    telling = next(Telling.entries, telling, it)
                    tell()
                },
                row(Say.TELL_SOUND, onOff(!mute)) {
                    mute = !mute
                    tell()
                },
                row(Say.INK, Texts(writing.title)) {
                    writing = next(Writing.entries, writing, it)
                    dress()
                },
                row(Say.WINDOW, Texts(windowColor.title)) {
                    windowColor = next(WindowColor.entries, windowColor, it)
                    dress()
                },
                if (language == "es") row(Say.MENDED, onOff(mended)) {
                    mended = !mended
                    Core.setMended(mended)
                    Core.look(files.rom("es").path)
                } else null,
            )
        })
    }

    /** The letters of the Box and the menus, which are not those of what is said. */
    private fun writeAs() {
        art?.dress(ownLettering, assets)
        for (v in listOf(menu, pad, border, over, panel?.view)) v?.invalidate()
    }

    /** The windows and the letters of what is said, as they have been chosen. */
    private var telling: Telling
        get() = if (untouched) Telling.AS_MADE else Telling.entries.find { it.name == prefs.getString("telling", null) } ?: Telling.AS_MADE
        set(value) = prefs.edit().putString("telling", value.name).apply()
    private var mute: Boolean
        get() = if (untouched) false else prefs.getBoolean("mute_text", false)
        set(value) = prefs.edit().putBoolean("mute_text", value).apply()
    private fun tell() = Core.setTelling(telling.ordinal, mute)

    private fun dress() {
        Core.setWindows(windowColor.kind, windowColor.from, windowColor.to, windowColor.menuFrom, windowColor.menuTo, writing.on(windowColor))
        val now = lettering to (language != "en")
        if (now == dressed) return
        dressed = now
        now.first.face(assets, now.second).let { (much, wide) -> Core.setFace(much, wide) }
    }
    private var dressed: Pair<Lettering, Boolean>? = Lettering.AS_MADE to true

    /** The comforts first, and then what the game never meant. */
    private fun openTricks(): Unit = menu.open(MenuView.Page(Texts(Say.TRICKS), Texts(Say.TRICKS_WHAT)) {
        val now = Ease.of(prefs)
        fun row(which: Ease) = MenuView.Row(Texts(which.title), onOff(which in now), change = {
            Ease.set(prefs, which, which !in now)
            Core.setEase(Ease.bits(Ease.of(prefs)))
        })
        listOf(
            MenuView.Row(Texts(Say.CLIMB), Texts(climb.title), change = {
                climb = next(Climb.entries, climb, it)
                Core.setClimb(climb.ordinal)
            }),
            row(Ease.RUN),
            MenuView.Row(Texts(Say.RECAP), onOff(recalls), change = { recalls = !recalls }),
            MenuView.Row(Texts(Say.HINTS), onOff(hints), change = { hints = !hints }),
        ) + Ease.TRICKS.map(::row)
    })

    /** Where the story goes on, beside the map. */
    override var hints: Boolean
        get() = prefs.getBoolean("hints", true)
        private set(value) = prefs.edit().putBoolean("hints", value).apply()

    private var recalls: Boolean
        get() = prefs.getBoolean("recap", true)
        set(value) = prefs.edit().putBoolean("recap", value).apply()

    /** After a day without playing, first where one was. */
    private fun goOn(now: String) {
        val last = Recap.of(prefs, now)?.takeIf { recalls && System.currentTimeMillis() - it.at >= Recap.REST } ?: return play(Slot.LAST)
        menu.open(MenuView.Page(Texts(Say.RECAP_TITLE), last.text(sayingsOf(now).lines())) { listOf(MenuView.Row(Texts(Say.GO_ON)) { play(Slot.LAST) }) })
    }

    /** Each one is seen in its place while going down the list; A keeps it and B leaves the one there was. */
    private fun openBorders() {
        val behind = over.visibility
        over.visibility = View.GONE
        choosing = true
        seeShape()
        val leave = {
            choosing = false
            seeShape()
            border.border = side
            over.visibility = behind
            menu.drop()
        }
        menu.open(MenuView.Page(Texts(Say.BORDER), leave = leave, clear = true, onRow = { border.border = Border.entries[it] }) {
            Border.entries.map { b ->
                MenuView.Row(Texts(b.title), if (b == side) Texts(Say.WORN) else if (b.drawn == null) Texts(Say.SIMPLE) else null) {
                    side = b
                    leave()
                }
            }
        }.apply { index = side.ordinal })
    }

    /** 50 a second: the screen may go at a rate that divides well, if it changes without a blink. With the moments in between, as fast as it can. */
    private fun paceScreen(on: Surface) {
        val most = if (smooth && filter.own) display?.supportedModes?.maxOfOrNull { it.refreshRate } else null
        if (most != null) on.setFrameRate(most, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT)
        else on.setFrameRate(50.007f, Surface.FRAME_RATE_COMPATIBILITY_FIXED_SOURCE)
    }

    private fun applyFilter(new: Filter) {
        if (!untouched) filter = new
        Core.setShader(new.path(this))
        // Another one draws the window: it needs a new surface.
        surface.visibility = View.GONE
        surface.post { surface.visibility = View.VISIBLE }
    }

    private fun openCredits() = menu.open(MenuView.Page(Texts(Say.ABOUT), "${Texts(Say.INSTALLED)} ${Updates.installed(this)}" + (Core.lostPictures().takeIf { it >= 0 && playing }?.let { ". ${Texts(Say.LOST)} $it %" } ?: "")) {
        CREDITS.map { MenuView.Row(it) }
    })

    // ---- buttons ----

    private var waitingKey: Button? = null

    private fun openButtons(): Unit = menu.open(MenuView.Page(Texts(Say.BUTTONS)) {
        Button.entries.map { b ->
            MenuView.Row(b.title, if (b == waitingKey) "..." else Keys.name(keys.key(b))) {
                waitingKey = b
                menu.say(Texts(Say.PRESS))
                menu.update()
            }
        } + MenuView.Row(Texts(Say.DEFAULTS)) {
            keys.reset()
            menu.update()
        }
    })

    private fun endWait() {
        waitingKey = null
        menu.update()
    }

    // ---- the game in the player's cloud ----

    /** The copy the player has said no to for now: it is not offered again by itself. */
    private var declined: String? = null
    /** While the cover looks at the cloud, playing waits for it. */
    private var looking = false
    private var afterLooking: (() -> Unit)? = null

    private fun day(time: Long) = DateFormat.getDateTimeInstance(DateFormat.SHORT, DateFormat.SHORT).format(Date(time))

    private fun openCloud(): Unit = menu.open(MenuView.Page(Texts(Say.CLOUD), Cloud.last(this)?.let { (device, time) -> "${Texts(Say.CLOUD_LAST)}: $device, ${day(time)}" } ?: Texts(Say.CLOUD_WHAT)) {
        buildList {
            if (Cloud.isOn(this@GameActivity)) {
                add(MenuView.Row(Texts(Say.CLOUD_NOW), Cloud.service(this@GameActivity)) { syncNow { done -> Cloud.sync(this@GameActivity, done) } })
                add(MenuView.Row(Texts(Say.CLOUD_AUTO), onOff(Cloud.auto(this@GameActivity)), change = { Cloud.setAuto(this@GameActivity, !Cloud.auto(this@GameActivity)) }))
            } else {
                add(MenuView.Row(Texts(Say.CLOUD_NEW)) { ask(Intent(Intent.ACTION_CREATE_DOCUMENT).setType("application/octet-stream").putExtra(Intent.EXTRA_TITLE, "La caja de Ark${Cloud.hero(this@GameActivity).let { if (it.isEmpty()) "" else " - $it" }}.ark"), CLOUD_FILE) })
                add(MenuView.Row(Texts(Say.CLOUD_OLD)) { ask(Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*"), CLOUD_FILE) })
            }
            add(MenuView.Row(Texts(Say.CLOUD_BEFORE)) { openEarlier() })
            if (Cloud.isOn(this@GameActivity)) add(MenuView.Row(Texts(Say.CLOUD_STOP)) {
                Cloud.stop(this@GameActivity)
                menu.drop()
                openCloud()
            })
        }
    })

    /** Asked for by the player, who waits for the answer. */
    private fun syncNow(how: ((Cloud.Answer) -> Unit) -> Unit) {
        if (Cloud.busy) return menu.say(Texts(Say.CLOUD_LOOKING))
        menu.say(Texts(Say.CLOUD_LOOKING))
        how { answer -> if (!isDestroyed && !playing) showCloud(answer, asked = true) }
    }

    private fun lookAtCloud() {
        if (looking || playing || !Cloud.isOn(this) || !Cloud.auto(this)) return
        looking = true
        fun go(answer: Cloud.Answer?) {
            if (!looking) return  // it took too long, and the player went on
            looking = false
            val then = afterLooking
            afterLooking = null
            if (isDestroyed || playing) return
            if (answer is Cloud.Answer.Offer || answer is Cloud.Answer.Ask) showCloud(answer, asked = then != null) else then?.invoke()
        }
        Cloud.sync(this, ::go)
        menu.postDelayed({ go(null) }, 8000)
    }

    /** By what the player knows a game. */
    private fun card(copy: CloudCopy) =
        listOf(copy.device, day(copy.time), if (copy.level > 0) "${Texts(Say.LEVEL)} ${copy.level}" else "", copy.place).filter { it.isNotEmpty() }.joinToString(", ")

    private fun showCloud(answer: Cloud.Answer, asked: Boolean) {
        menu.update()
        when (answer) {
            is Cloud.Answer.Fine -> if (asked) menu.say(Texts(if (answer.sent) Say.CLOUD_SENT else Say.CLOUD_SAME))
            is Cloud.Answer.Failed -> if (asked) menu.say(Texts(when (answer.why) {
                Cloud.Why.NO_ANSWER -> Say.CLOUD_NO_ANSWER
                Cloud.Why.NO_PERMISSION -> Say.CLOUD_NO_PERMISSION
                Cloud.Why.NOT_OURS -> Say.CLOUD_NOT_OURS
                Cloud.Why.NEWER -> Say.CLOUD_NEWER
            }))
            is Cloud.Answer.Offer -> if (asked || declined != answer.there.lineage[0]) {
                declined = answer.there.lineage[0]
                reveal()
                menu.open(MenuView.Page(Texts(Say.CLOUD_OFFER), "${Texts(Say.CLOUD_OFFER_WHAT)} ${card(answer.there)}") {
                    listOf(MenuView.Row(Texts(Say.CLOUD_TAKE)) { takeGame(answer.there, fromCloud = true) }, MenuView.Row(Texts(Say.CLOUD_LATER)) { menu.back() })
                })
            }
            is Cloud.Answer.Ask -> if (asked || declined != answer.there.lineage[0]) {
                declined = answer.there.lineage[0]
                reveal()
                menu.open(MenuView.Page(Texts(Say.CLOUD_BOTH), "${Texts(Say.CLOUD_BOTH_WHAT)} ${Texts(Say.CLOUD_THERE)}: ${card(answer.there)}. ${Texts(Say.CLOUD_HERE)}: ${card(answer.here)}.") {
                    listOf(
                        MenuView.Row(Texts(Say.CLOUD_THERE)) { takeGame(answer.there, fromCloud = true) },
                        MenuView.Row(Texts(Say.CLOUD_HERE)) {
                            menu.back()
                            syncNow { done -> Cloud.keepMine(this, answer.there, done) }
                        },
                        MenuView.Row(Texts(Say.CLOUD_LATER)) { menu.back() },
                    )
                })
            }
        }
    }

    /** The lists are under the museum and the player. */
    private fun reveal() {
        if (player != null) closePlayer()
        if (museum != null) closeMuseum()
    }

    private fun openEarlier() = inBackground({ Cloud.previous(this) }) { all ->
        if (all.isEmpty()) return@inBackground menu.say(Texts(Say.CLOUD_NONE))
        menu.open(MenuView.Page(Texts(Say.CLOUD_BEFORE)) {
            all.map { copy ->
                MenuView.Row(day(copy.time), if (copy.level > 0) "${Texts(Say.LEVEL)} ${copy.level}" else copy.device) {
                    menu.open(MenuView.Page(Texts(Say.CLOUD_BACK), card(copy)) {
                        listOf(MenuView.Row(Texts(Say.NO)) { menu.back() }, MenuView.Row(Texts(Say.YES)) { takeGame(copy, fromCloud = false) })
                    })
                }
            }
        })
    }

    private fun takeGame(copy: CloudCopy, fromCloud: Boolean) {
        if (playing) return
        if (Cloud.busy) return menu.say(Texts(Say.CLOUD_LOOKING))
        inBackground({ runCatching { Cloud.take(this, copy, fromCloud) }.isSuccess }) { ok ->
            travels.clear()
            said.clear()
            take(copy.language.takeIf { it in files.languages() } ?: language)
            showStart()
            menu.say(Texts(if (ok) Say.CLOUD_TAKEN else Say.FAILED))
        }
    }

    // ---- what a version brings ----

    /** Once, the first time that a new version is opened. Whoever begins with it has nothing to compare it with. */
    private fun tellNews() {
        val now = Updates.installed(this)
        if (prefs.getString("version", null) == now) return
        prefs.edit().putString("version", now).apply()
        if (language != null) openNews()
    }

    private fun openNews() = menu.open(MenuView.Page("${Texts(Say.NEWS)} ${Updates.installed(this)}", Texts(Say.NEWS_NOW)) { listOf(MenuView.Row(Texts(Say.GOT_IT)) { menu.back() }) })

    // ---- the cartridge's save, in and out ----

    private fun openSaveFile(): Unit = menu.open(MenuView.Page(Texts(Say.SAVE_FILE), Texts(Say.SAVE_FILE_WHAT)) {
        listOf(
            MenuView.Row(Texts(Say.EXPORT_ALL)) {
                if (files.used(language ?: return@Row).isEmpty() && !files.save(language!!).exists()) menu.say(Texts(Say.NONE_SAVED))
                else ask(Intent(Intent.ACTION_CREATE_DOCUMENT).setType("application/octet-stream").putExtra(Intent.EXTRA_TITLE, copyName("ark")), EXPORT_ALL)
            },
            MenuView.Row(Texts(Say.EXPORT)) {
                val save = files.save(language ?: return@Row)
                if (!save.exists()) menu.say(Texts(Say.NO_SAVE))
                else ask(Intent(Intent.ACTION_CREATE_DOCUMENT).setType("application/octet-stream").putExtra(Intent.EXTRA_TITLE, copyName("srm")), EXPORT)
            },
            MenuView.Row(Texts(Say.IMPORT)) { ask(Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*"), IMPORT) },
        )
    })

    private fun export(to: Uri) = inBackground({
        runCatching { contentResolver.openOutputStream(to, "wt")!!.use { it.write(files.save(language!!).readBytes()) } }.isSuccess
    }) { menu.say(Texts(if (it) Say.SAVED else Say.FAILED)) }

    /** Whose game it is, where he is and when he was last there: "Ark - Torre 1 - 2027-01-31 21.05.ark". */
    private fun copyName(kind: String): String {
        val now = language ?: "es"
        val about = Cloud.whole(this)
        val save = files.save(now)
        val hero = Cloud.hero(this)
        val time = (if (kind == "srm") save.lastModified() else about.time).takeIf { it > 0 } ?: System.currentTimeMillis()
        val day = java.text.SimpleDateFormat("yyyy-MM-dd HH.mm", java.util.Locale.ROOT).format(Date(time))
        return listOf(hero.ifEmpty { "Ark" }, if (kind == "srm") "" else about.place, day).filter { it.isNotEmpty() }.joinToString(" - ").replace(Regex("""[\\/:*?"<>|]"""), "") + ".$kind"
    }

    private fun exportAll(to: Uri) = inBackground({
        runCatching { contentResolver.openOutputStream(to, "wt")!!.use { it.write(Cloud.whole(this).file) } }.isSuccess
    }) { menu.say(Texts(if (it) Say.SAVED else Say.FAILED)) }

    private fun import(from: Uri) = inBackground({
        val bytes = runCatching { contentResolver.openInputStream(from)?.use { Files.read(it, 64 shl 20) } }.getOrNull() ?: ByteArray(0)
        runCatching { CloudCopy.of(bytes) }.getOrNull() to Files.saveIn(bytes)
    }) { (whole, save) ->
        if (whole != null && whole.hasGame) return@inBackground menu.open(MenuView.Page(Texts(Say.IMPORT_SURE), card(whole)) {
            listOf(MenuView.Row(Texts(Say.NO)) { menu.back() }, MenuView.Row(Texts(Say.YES)) { takeGame(whole, fromCloud = false) })
        })
        if (save == null) return@inBackground menu.say(Texts(Say.NOT_A_SAVE))
        askSure(Say.IMPORT_SURE) {
            val ok = runCatching { files.replaceSave(language!!, save) }.isSuccess
            showStart()
            menu.say(Texts(if (ok) Say.LOADED else Say.FAILED))
        }
    }

    private fun ask(intent: Intent, request: Int) {
        if (intent.action != Intent.ACTION_OPEN_DOCUMENT_TREE) intent.addCategory(Intent.CATEGORY_OPENABLE)
        runCatching { startActivityForResult(intent, request) }.onFailure { menu.say(Texts(Say.FAILED)) }
    }

    @Deprecated("Deprecated in Java")
    override fun onActivityResult(request: Int, result: Int, data: Intent?) {
        super.onActivityResult(request, result, data)
        if (request == ALLOW && packageManager.canRequestPackageInstalls()) return Updates.install(this)
        if (result != RESULT_OK || data == null) return
        when (request) {
            PICK_GAME -> bring(data.clipData?.let { clip -> List(clip.itemCount) { clip.getItemAt(it).uri } } ?: listOfNotNull(data.data))
            EXPORT -> data.data?.let(::export)
            EXPORT_ALL -> data.data?.let(::exportAll)
            IMPORT -> data.data?.let(::import)
            PACK -> data.data?.let(::bringPack)
            CLOUD_FILE -> data.data?.let { file ->
                syncNow { done ->
                    Cloud.use(this, file) { answer ->
                        // Another page: what it says and has is not the same.
                        menu.drop()
                        openCloud()
                        done(answer)
                    }
                }
            }
        }
    }

    // ---- speed ----

    override var speed = 1
        private set
    private var fast = false

    private fun setSpeed(new: Int) {
        speed = new
        applySpeed()
        board.invalidate()
    }

    private fun applySpeed() = Core.setSpeed(if (fast) minOf(speed + 1, MOST_SPEED) else speed)
    override fun nextSpeed() = setSpeed(speed % MOST_SPEED + 1)

    override fun rewind(on: Boolean) = Core.setRewind(on && playing && !stopped)

    // ---- keys and sticks ----

    private val held = HashSet<Int>()
    private var stick = emptySet<Int>()

    /** What the screen has pressed: buttons, the ways of its stick, and the one that the menu presses by itself. */
    private val fingers = HashSet<Button>()
    private var ways = 0
    /** Where the pad's stick points. */
    private var lean = 0

    // ---- the buttons on the screen ----

    private var padAwake = false

    /** Whether there is a pad with a cross or a stick. Some phones say that their fingerprint reader is one: that is not enough. */
    private fun hasPad() = InputDevice.getDeviceIds().any { id ->
        val device = InputDevice.getDevice(id) ?: return@any false
        !device.isVirtual && device.supportsSource(InputDevice.SOURCE_GAMEPAD) &&
            (device.getMotionRange(MotionEvent.AXIS_X) != null || device.hasKeys(KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_DPAD_UP).all { it })
    }

    private fun wakePad(on: Boolean) {
        if (padAwake == on) return
        padAwake = on
        showPad()
    }

    private fun showPad() {
        pad.inMenu = !playing
        val wanted = padWhen == PadWhen.ALWAYS || padWhen == PadWhen.AUTOMATIC && padAwake && panel == null
        pad.onTrial = menu.onPad
        pad.asleep = !wanted && !menu.onPad
        pad.visibility = if (padWhen != PadWhen.NEVER && (!playing || !stopped || menu.onPad)) View.VISIBLE else View.GONE
        if (pad.visibility == View.GONE) pad.release()
        menu.invalidate()
    }

    /** The list goes on while the stick is held, of the screen or of the pad. */
    private var rolling = 0
    private var steered = emptySet<Int>()
    private val roll = object : Runnable {
        override fun run() {
            if (!menu.isOpen || busy || rolling !in stick && rolling !in steered) return
            menuKey(rolling, null, true)
            menu.postDelayed(this, 110)
        }
    }

    private fun startRoll(key: Int) {
        if (key != KeyEvent.KEYCODE_DPAD_UP && key != KeyEvent.KEYCODE_DPAD_DOWN) return
        rolling = key
        menu.removeCallbacks(roll)
        menu.postDelayed(roll, 380)
    }

    private fun steerMenu(ways: Int) {
        // Only the four of the cross: a thumb at a slant goes on with what it was doing.
        val now = listOf(Button.UP, Button.DOWN, Button.LEFT, Button.RIGHT).filter { ways == 1 shl it.bit }.map { it.key }.toSet()
        if (now.isEmpty() && ways != 0) return
        val new = now - steered
        steered = now
        new.forEach {
            menuKey(it, null, false)
            startRoll(it)
        }
    }

    private fun touched(button: Button, down: Boolean) {
        if (down) fingers += button else fingers -= button
        if (!playing) {
            if (down && waitingKey != null) endWait() else if (down) menuKey(button.key, null, false)
            return
        }
        if (stopped && down) return
        when (button) {
            Button.REWIND -> rewind(down)
            Button.FAST -> {
                fast = down
                applySpeed()
            }
            Button.SPELL -> if (down) castNow()
            Button.WEAPON -> if (down) nextWeapon()
            Button.ITEM_1 -> if (down) take(0)
            Button.ITEM_2 -> if (down) take(1)
            Button.START -> if (down && startOpens()) openMenu(above = true) else push()
            else -> push()
        }
    }

    /** Start brings the panel to the main screen. It is the console's before the game has begun, in its own box, and when all is as it was made. */
    private fun startOpens() = !untouched && Core.signs() and (BEGUN or IN_OLD_BOX) == BEGUN

    private fun stopKeys() {
        held.clear()
        fingers.clear()
        ways = 0
        if (pad.visibility == View.VISIBLE) pad.release()
        fast = false
        rewind(false)
        Core.setButtons(0)
    }

    @android.annotation.SuppressLint("GestureBackNavigation")  // the pad may have that key too
    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        val key = event.keyCode
        if (key == KeyEvent.KEYCODE_BACK) {
            if (event.action == KeyEvent.ACTION_UP && !event.isCanceled) goBack()
            return true
        }
        val ours = keys.of(key) != null || waitingKey != null || key in MENU_KEYS || event.isFromSource(InputDevice.SOURCE_GAMEPAD)
        if (!ours || !Keys.canBe(key)) return super.dispatchKeyEvent(event)
        if (event.action == KeyEvent.ACTION_DOWN) pressed(key, event.repeatCount > 0) else if (event.action == KeyEvent.ACTION_UP) released(key)
        return true
    }

    /** The cross told as axes, the left stick and the triggers, as if they were keys. */
    override fun onGenericMotionEvent(event: MotionEvent): Boolean {
        if (!event.isFromSource(InputDevice.SOURCE_JOYSTICK) || event.action != MotionEvent.ACTION_MOVE) return super.onGenericMotionEvent(event)
        fun axis(vararg which: Int) = which.map { event.getAxisValue(it) }.maxByOrNull { Math.abs(it) } ?: 0f
        val x = event.getAxisValue(MotionEvent.AXIS_HAT_X)
        val y = event.getAxisValue(MotionEvent.AXIS_HAT_Y)
        lean = Stick.ways(event.getAxisValue(MotionEvent.AXIS_X), event.getAxisValue(MotionEvent.AXIS_Y), .35f, lean)
        fun leans(b: Button) = lean and (1 shl b.bit) != 0
        val now = buildSet {
            if (x < -.5f || leans(Button.LEFT)) add(KeyEvent.KEYCODE_DPAD_LEFT)
            if (x > .5f || leans(Button.RIGHT)) add(KeyEvent.KEYCODE_DPAD_RIGHT)
            if (y < -.5f || leans(Button.UP)) add(KeyEvent.KEYCODE_DPAD_UP)
            if (y > .5f || leans(Button.DOWN)) add(KeyEvent.KEYCODE_DPAD_DOWN)
            if (axis(MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_BRAKE) > .5f) add(KeyEvent.KEYCODE_BUTTON_L2)
            if (axis(MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_GAS) > .5f) add(KeyEvent.KEYCODE_BUTTON_R2)
        }
        val before = stick
        stick = now
        (before - now).forEach(::released)
        (now - before).forEach {
            pressed(it, false)
            startRoll(it)
        }
        return true
    }

    /** For the lists. */
    private fun menuKey(key: Int, button: Button?, again: Boolean) {
        if (busy) return
        player?.let { p ->
            when (key) {
                KeyEvent.KEYCODE_DPAD_UP -> p.move(-1)
                KeyEvent.KEYCODE_DPAD_DOWN -> p.move(1)
                KeyEvent.KEYCODE_DPAD_LEFT -> p.skip(-1)
                KeyEvent.KEYCODE_DPAD_RIGHT -> p.skip(1)
                else -> if (!again) when (key) {
                    KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_DPAD_CENTER -> p.activate()
                    KeyEvent.KEYCODE_BUTTON_START -> p.box.toggle()
                    KeyEvent.KEYCODE_BUTTON_L1 -> p.previous()
                    KeyEvent.KEYCODE_BUTTON_R1 -> p.next()
                    KeyEvent.KEYCODE_BUTTON_X -> p.box.mix()
                    KeyEvent.KEYCODE_BUTTON_Y -> p.box.nextRepeat()
                    KeyEvent.KEYCODE_BUTTON_B -> closePlayer()
                }
            }
            return
        }
        // The song that goes on has two buttons of its own.
        if (!again && (key == KeyEvent.KEYCODE_BUTTON_X || key == KeyEvent.KEYCODE_BUTTON_Y)) strip?.let {
            if (key == KeyEvent.KEYCODE_BUTTON_X) it.box.toggle() else it.box.next()
            return
        }
        museum?.let { m ->
            when (key) {
                KeyEvent.KEYCODE_DPAD_UP -> m.move(0, -1)
                KeyEvent.KEYCODE_DPAD_DOWN -> m.move(0, 1)
                KeyEvent.KEYCODE_DPAD_LEFT -> m.move(-1, 0)
                KeyEvent.KEYCODE_DPAD_RIGHT -> m.move(1, 0)
                KeyEvent.KEYCODE_BUTTON_L1 -> m.turn(-1)
                KeyEvent.KEYCODE_BUTTON_R1 -> m.turn(1)
                else -> if (!again) when (key) {
                    KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_DPAD_CENTER -> m.activate()
                    KeyEvent.KEYCODE_BUTTON_B -> if (!m.back()) closeMuseum()
                }
            }
            return
        }
        when (key) {
            KeyEvent.KEYCODE_DPAD_UP -> menu.move(-1)
            KeyEvent.KEYCODE_DPAD_DOWN -> menu.move(1)
            KeyEvent.KEYCODE_DPAD_LEFT -> menu.change(-1)
            KeyEvent.KEYCODE_DPAD_RIGHT -> menu.change(1)
            KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_DPAD_CENTER -> if (!again) menu.activate()
            KeyEvent.KEYCODE_BUTTON_B -> if (!again) menu.back()
            else -> if (!again && button == Button.MENU && playing) closeMenu()
        }
    }

    private fun pressed(key: Int, again: Boolean) {
        waitingKey?.let {
            if (again) return
            keys.set(it, key)
            return endWait()
        }
        val button = keys.of(key)
        if (padWhen == PadWhen.AUTOMATIC) wakePad(false)
        if (!menu.isOpen && board.open) {
            if (busy) return
            when (key) {
                KeyEvent.KEYCODE_DPAD_UP -> board.move(0, -1)
                KeyEvent.KEYCODE_DPAD_DOWN -> board.move(0, 1)
                KeyEvent.KEYCODE_DPAD_LEFT -> board.move(-1, 0)
                KeyEvent.KEYCODE_DPAD_RIGHT -> board.move(1, 0)
                KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_DPAD_CENTER -> if (!again) board.activate()
                KeyEvent.KEYCODE_BUTTON_B -> if (!again && !board.back()) closeMenu()
                KeyEvent.KEYCODE_BUTTON_L1 -> board.turn(-1)
                KeyEvent.KEYCODE_BUTTON_R1 -> board.turn(1)
                else -> if (!again && (button == Button.MENU || button == Button.SELECT || button == Button.START)) openMenu()
                else if (!again && (button == Button.ITEM_1 || button == Button.ITEM_2)) board.keepChosen(button.ordinal - Button.ITEM_1.ordinal)
            }
            return
        }
        if (menu.isOpen) return menuKey(key, button, again)
        if (again || button == null || !playing) return
        held += key
        when (button) {
            Button.REWIND -> rewind(true)
            Button.FAST -> {
                fast = true
                applySpeed()
            }
            Button.MENU -> openMenu(PanelView.Page.MORE)
            Button.START -> if (startOpens()) openMenu(above = true) else push()
            Button.SPELL -> castNow()
            Button.WEAPON -> nextWeapon()
            Button.ITEM_1 -> take(0)
            Button.ITEM_2 -> take(1)
            Button.QUICK_SAVE -> quickSave()
            Button.QUICK_LOAD -> quickLoad()
            Button.VERSION -> swapVersion()
            Button.PREVIOUS -> toNext(-1)
            Button.NEXT -> toNext(1)
            else -> push()
        }
    }

    private fun released(key: Int) {
        // The same thing may come from the key and from the axis, or from the cross and the stick.
        if (key !in held || key in stick) return
        held -= key
        when (keys.of(key)) {
            Button.REWIND -> rewind(false)
            Button.FAST -> {
                fast = false
                applySpeed()
            }
            else -> push()
        }
    }

    private fun push() =
        Core.setButtons((held.mapNotNull { keys.of(it) } + fingers).filter { it.bit >= 0 }.fold(ways) { all, b -> all or (1 shl b.bit) })

    private fun worldFile(language: String) = filesDir.resolve("world-$language.png")

    // ---- the lower screen ----

    private class Panel(private val host: GameActivity, display: Display) : Presentation(host, display) {
        val view = PanelView(context, Core, host::worldFile, host).apply {
            onTravel = host::travelled
            sayings = host::sayingsOf
        }
        val still = StillView(context)

        init {
            requestWindowFeature(Window.FEATURE_NO_TITLE)
            // The buttons go on being the game's.
            window?.addFlags(
                WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE or WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL or
                    WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON or WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS,
            )
            setCancelable(false)
        }

        override fun onCreate(state: Bundle?) {
            super.onCreate(state)
            setContentView(SwipeFrame(context, { x, y, begins -> !begins || view.visibility != View.VISIBLE || !view.drags(x, y) }, host::swiped).apply {
                addView(view, MATCH_PARENT, MATCH_PARENT)
                addView(still, MATCH_PARENT, MATCH_PARENT)
            })
            window?.setLayout(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)
            window?.let(::hideBars)
        }

        override fun onStart() {
            super.onStart()
            view.start()
        }

        override fun onStop() {
            view.stop()
            still.hide()
            super.onStop()
        }
    }

    private val displays by lazy { getSystemService(DisplayManager::class.java) }
    private val displayNews = object : DisplayManager.DisplayListener {
        override fun onDisplayAdded(id: Int) = showPanel()
        override fun onDisplayChanged(id: Int) = Unit
        override fun onDisplayRemoved(id: Int) {
            if (panel?.display?.displayId == id) hidePanel()
        }
    }

    private fun showPanel() {
        if (panel != null || !visible || alwaysOver) return
        val other = otherScreen() ?: return
        if (over.open) closeMenu()
        panel = runCatching { Panel(this, other).also { it.view.art = art; it.still.art = art; it.show() } }.getOrNull()
        if (panel != null) over.stop()
        showPad()
    }

    private fun otherScreen(): Display? {
        @Suppress("DEPRECATION") val here = windowManager.defaultDisplay.displayId
        return displays.displays.firstOrNull { it.displayId != here && it.flags and Display.FLAG_PRIVATE == 0 }
    }

    private fun hidePanel() {
        rewind(false)
        val had = board.open
        panel?.dismiss()
        panel = null
        val up = raised
        raised = false
        menu.waits = false
        if (up && !visible) {  // it is the lower one that comes back open
            over.open = false
            over.visibility = View.GONE
        }
        if (!visible) return
        over.start()
        // The menu was there: it goes on here.
        if (had && playing) {
            over.open = true
            over.visibility = View.VISIBLE
        }
        showPad()
    }

    // ---- Android ----

    override fun onStart() {
        super.onStart()
        visible = true
        hum()
        Updates.onChange = { if (menu.start) menu.update() }
        // The menu before the game says it by itself.
        if (!playing) Updates.lookByItself(this) { true }
        box?.let { b -> work.execute { runOnUiThread { if (box === b) b.wake() } } }
        displays.registerDisplayListener(displayNews, null)
        showPanel()
        if (panel == null) over.start()
        if (openBelow && playing) {
            openBelow = false
            board.open = true
            if (board === over) over.visibility = View.VISIBLE else menu.waits = true
        }
    }

    override fun onResume() {
        super.onResume()
        hideBars(window)
        if (playing && !stopped) Core.pause(false)
        watchShape.run()
    }

    override fun onPause() {
        room.removeCallbacks(watchShape)
        stopKeys()
        stick = emptySet()
        if (playing) Core.pause(true)
        super.onPause()
    }

    override fun onStop() {
        visible = false
        Updates.onChange = null
        box?.rest()
        hum()
        displays.unregisterDisplayListener(displayNews)
        openBelow = panel != null && board.open
        hidePanel()
        over.stop()
        // Android may close the app from here on: this very moment stays for "Continue".
        val now = language
        if (playing && now != null) work.execute {
            Core.saveState(files.state(now, Slot.LAST).path)
            Cloud.leave(this)
        }
        super.onStop()
    }

    override fun onDestroy() {
        val on = playing
        playing = false
        Trophies.stop()
        curator?.shutdownNow()
        work.execute { if (on) Core.stop() else hush() }
        work.shutdown()
        turning.shutdown()
        super.onDestroy()
        runCatching { work.awaitTermination(3, java.util.concurrent.TimeUnit.SECONDS) }
    }

    private fun <T> inBackground(what: () -> T, then: (T) -> Unit) {
        if (busy) return
        busy = true
        work.execute {
            val made = runCatching(what)
            runOnUiThread {
                busy = false
                if (isDestroyed) return@runOnUiThread
                made.onSuccess(then).onFailure { menu.say(Texts(Say.FAILED)) }
            }
        }
    }

    private companion object {
        /** Columns of a wide picture: kView of cpp/wide/wide.h. */
        const val WIDE = 342
        const val PICK_GAME = 1
        const val EXPORT = 2
        const val IMPORT = 3
        const val ALLOW = 4
        const val CLOUD_FILE = 5
        const val EXPORT_ALL = 7
        const val PACK = 12
        const val PACK_ASKED = "packAsked"
        const val MOST_SPEED = 3
        const val IN_OLD_BOX = 4
        const val IN_VAIN = 8
        const val BEGUN = 16
        const val AT_HAND = 32
        val DATE: DateFormat = DateFormat.getDateTimeInstance(DateFormat.SHORT, DateFormat.SHORT)
        val NAMES = mapOf("es" to "Español", "en" to "English")
        val CREDITS = listOf("Terranigma: Quintet, Enix", "bsnes-hd: DerKoun, Near", "DSnes: sebappz", "librashader: chyyran", "rcheevos: RetroAchievements", "OpenDyslexic: Abbie Gonzalez", "Grenze, Arimo, Open Sans, Barlow, Lexend (OFL)", "terranigma-disasm", "GPLv3")
        private const val SLIDE_MS = 160L
        val MENU_KEYS = setOf(
            KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT,
            KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_DPAD_CENTER,
        )

        fun hideBars(window: Window) {
            window.insetsController?.run {
                hide(WindowInsets.Type.systemBars())
                systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            }
        }
    }
}
