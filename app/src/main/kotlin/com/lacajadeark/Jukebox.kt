package com.lacajadeark

/**
 * The songs of the game, in the order of the list. Each has a name of ours, after the place or the scene where it sounds,
 * and a [place] of the game for its cover: map, column and row. [number]: the game's own.
 */
enum class Track(val number: Int, val es: String, val en: String, private val place: String) {
    OMEN(29, "Presagio", "Omen", "36:8:42"),
    PROLOGUE(53, "Prólogo", "Prologue", "36:0:0"),
    TITLE(55, "Título", "Title", "36:8:16"),
    CHOICE(27, "Elegir partida", "Choosing a game", "29:16:17"),
    CRYSTA(3, "Krysta", "Crysta", "10:18:8"),
    NIGHT_TALK(13, "Charla en la noche", "A talk at night", "10:44:3"),
    SAGE(48, "Una voz en la caja", "A voice in the box", "14:0:16"),
    CHAPTER(28, "Un nuevo capítulo", "A new chapter", "257:0:0"),
    UNDERWORLD(1, "El inframundo", "The underworld", "70:8:0"),
    TOWERS(2, "Las torres", "The towers", "257:0:8"),
    CHAMBER(16, "Lo alto de la torre", "The tower top", "262:0:1"),
    MOON(46, "Sale la luna", "Moonrise", "520:0:0"),
    MOUNTAINS(34, "Nieve en las cumbres", "Snow on the peaks", "121:8:0"),
    REBORN(11, "La tierra renace", "The land reborn", "369:0:20"),
    WORLD(6, "El mundo", "The world", "77:0:18"),
    WILDS(5, "Tierra salvaje", "The wilds", "83:8:4"),
    EVERGREEN(23, "Siemviva", "Evegreen", "71:20:24"),
    SEED(40, "La semilla", "The seed", "76:20:22"),
    CAVERNS(12, "Las cavernas", "The caverns", "300:0:0"),
    WIND(33, "El viento", "The wind", "293:0:6"),
    WIND_BACK(30, "Vuelve la brisa", "The breeze returns", "1045:0:0"),
    BIRDS(32, "Vuelo de las aves", "Flight of the birds", "77:0:0"),
    ANIMALS(45, "Los animales", "The animals", "83:8:34"),
    CLIFFS(10, "Los riscos", "The cliffs", "520:12:6"),
    BOSS(4, "Duelo", "Duel", "368:0:1"),
    ZUE(7, "Zue", "Zue", "350:4:30"),
    LHASA(39, "Lhasa", "Lhasa", "121:8:30"),
    LURAN(18, "Luran de noche", "Louran at night", "97:4:22"),
    CASTLE(15, "El castillo de Loira", "Loire castle", "156:18:0"),
    DUNGEON(9, "El calabozo", "The dungeon", "173:0:0"),
    PARK(26, "El acordeón", "The accordion", "190:24:18"),
    SHOP(36, "La tienda", "The shop", "110:0:1"),
    QUATROS(47, "Amón", "Quatro's", "140:0:2"),
    BEASTS(31, "Juego de fieras", "The beast game", "136:8:8"),
    RACE(37, "La carrera", "The race", "1019:16:16"),
    LIOTTO(42, "Liotto", "Liotto", "956:14:18"),
    FLIGHT(17, "En pleno vuelo", "In flight", "77:16:0"),
    COAST(43, "La costa", "The coast", "1004:16:8"),
    PEREL(25, "Perry", "Perel", "156:0:16"),
    LAMP(41, "La primera luz", "The first light", "1098:0:2"),
    FYDA(50, "La canción de Fidia", "Fyda's song", "968:8:14"),
    ROYD(49, "Roy", "Royd", "173:0:16"),
    LEIM(44, "Liam", "Leim", "327:44:8"),
    MERMAIDS(14, "La sirena", "The mermaid", "1052:0:16"),
    SYLVAIN(8, "El castillo encantado", "The haunted castle", "471:14:6"),
    YUNKOU(24, "Yamei", "Yunkou", "968:8:0"),
    BERUGA(35, "Berruga", "Beruga", "539:0:16"),
    LAB(21, "El laboratorio", "The laboratory", "550:0:1"),
    GROWING(38, "Crecer", "Growing up", "16:16:16"),
    LAST_DAY(54, "El último día", "The last day", "10:6:12"),
    CORRIDOR(20, "El pasillo del sol", "The sun corridor", "642:0:20"),
    LAST_BATTLE(19, "La última batalla", "The last battle", "640:0:48"),
    ENDING(57, "Final", "The end", "71:24:0"),
    SLEEP(22, "Buenas noches", "Good night", "1051:0:0"),
    FANFARE(51, "Un tesoro", "A treasure", "11:0:0"),
    SAVED(52, "Partida guardada", "Game saved", "29:0:0"),
    FALLEN(58, "Derrota", "Defeat", "517:8:20");

    val title get() = if (Texts.language == "es") es else en
    /** As much as the console shows at once. */
    val picture get() = "scene:$place:$WIDE:$TALL"

    companion object {
        const val WIDE = 16
        const val TALL = 14
    }
}

/** What plays them, see cpp/emu.cpp. */
interface Sound {
    fun play(song: Int, until: Int)
    fun hold(on: Boolean)
    fun until(ms: Int)
    fun seek(ms: Int)
    /** The song, or -3 while it is on its way; ms; ended; going to another place; eight levels, 0 to 127. */
    fun sounding(): IntArray
}

enum class Repeat { ALL, ONE, NO }

/** Which song goes on and which comes next. [lengths]: what Core.songs() says. No Android here. */
class Jukebox(private val sound: Sound, lengths: String, private val chance: kotlin.random.Random = kotlin.random.Random) {
    /** In ms: until the end of the score, and from where it repeats; -1 if it ends there. */
    private class Length(val once: Int, val again: Int)

    private val lengths = lengths.lines().filter { it.isNotEmpty() }.map { line -> line.split('\t').let { Length(it[0].toInt(), it[1].toInt()) } }

    var track = Track.entries[0]
        private set
    var playing = false
        private set
    var repeat = Repeat.ALL
        private set
    var shuffle = false
        private set
    /** Eight voices, 0 to 1. */
    val levels = FloatArray(8)
    var ms = 0
        private set
    /** On its way to another place of the song. */
    var seeking = false
        private set
    private val before = ArrayList<Track>()
    private val left = ArrayList<Track>()

    private fun length(t: Track) = lengths.getOrNull(t.number) ?: Length(0, -1)

    /** How long it plays: a song that goes round, twice, or as many as needed not to be too short, and the beginning of another in which it fades. */
    fun total(t: Track = track): Int {
        val l = length(t)
        val lap = l.once - l.again
        if (l.again < 0 || lap <= 0) return l.once
        var all = l.once
        if (all < LONG) all += lap
        while (all < SHORT) all += lap
        return all + FADE
    }

    private val round get() = repeat == Repeat.ONE && length(track).let { it.again in 0 until it.once }

    /** What the bar shows: with one that goes on for ever, its way round. */
    val shown get() = length(track).let { if (round && ms > it.once) it.again + (ms - it.again) % (it.once - it.again) else minOf(ms, end) }
    val end get() = if (round) length(track).once else total()
    /** Where it is silent for the console; 0 if it ends by itself or never. */
    private fun until() = if (length(track).again < 0 || round) 0 else total()

    private fun start(t: Track) {
        track = t
        left -= t
        ms = 0
        playing = true
        sound.play(t.number, until())
    }

    fun choose(t: Track) {
        if (t == track && ms > 0) return toggle()
        before += track
        start(t)
    }

    fun toggle() {
        if (!playing && ms == 0) return start(track)
        playing = !playing
        sound.hold(!playing)
    }

    /** With the app out of sight. */
    fun rest() {
        if (playing) toggle()
    }

    /** Back in sight: the console has been off, and has to be told again where it was. */
    fun wake() {
        if (ms == 0) return
        sound.play(track.number, until())
        sound.seek(ms)
        sound.hold(true)
    }

    private fun follows(): Track? {
        if (!shuffle) return Track.entries.getOrNull(track.ordinal + 1) ?: Track.entries[0].takeIf { repeat != Repeat.NO }
        if (left.isEmpty()) {
            if (repeat == Repeat.NO) return null
            fill()
        }
        return left[chance.nextInt(left.size)]
    }

    private fun fill() {
        left.clear()
        left += Track.entries.filter { it != track }
    }

    fun next() {
        before += track
        start(follows() ?: Track.entries[0])
    }

    /** To its beginning, or to the one before if it has just begun. */
    fun previous() {
        if (ms > 3000) return start(track)
        start(before.removeLastOrNull() ?: Track.entries[(track.ordinal + Track.entries.size - 1) % Track.entries.size])
    }

    fun seek(to: Int) {
        if (ms == 0 && !playing) return
        ms = to.coerceIn(0, maxOf(0, end - 500))
        sound.seek(ms)
    }

    fun nextRepeat() {
        repeat = Repeat.entries[(repeat.ordinal + 1) % Repeat.entries.size]
        val end = until()
        sound.until(if (end == 0) 0 else maxOf(end, ms + FADE))
    }

    fun mix() {
        shuffle = !shuffle
        if (shuffle) fill()
    }

    /** Many times a second. */
    fun tick() {
        val now = sound.sounding()
        seeking = now[0] == track.number && now[3] != 0
        if (now[0] != track.number || !playing) {
            for (i in 0 until 8) levels[i] *= .85f
            return
        }
        if (now[3] == 0 || now[1] > ms) ms = now[1]
        for (i in 0 until 8) levels[i] = maxOf(now[4 + i] / 127f, levels[i] * .85f)
        if (now[2] == 0) return
        if (repeat == Repeat.ONE) return start(track)
        val next = follows()
        if (next != null) {
            before += track
            return start(next)
        }
        playing = false
        ms = 0
    }

    private companion object {
        const val FADE = 5000
        const val SHORT = 45_000
        const val LONG = 120_000
    }
}
