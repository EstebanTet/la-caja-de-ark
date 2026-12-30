package com.lacajadeark

/** What [Game.text] says, ready to draw. */
class State(
    val language: String = "es",
    val playing: Boolean = false,
    val world: Boolean = false,
    val free: Boolean = false,
    val box: Boolean = false,
    val level: Int = 0,
    val life: Int = 0,
    val maxLife: Int = 0,
    val toNext: Int = 0,
    val gems: Int = 0,
    val map: Int = 0,
    /** Null halfway from one place to another. */
    val area: Area? = null,
    val place: String = "",
    /** What the button X uses. */
    val item: Int = 0,
    val weapon: Int = 0,
    val armour: Int = 0,
    /** Attack, defence of the armour, strength, defence and luck. */
    val values: List<Int> = List(5) { 0 },
    val things: List<Thing> = emptyList(),
    /** The maps where one has been, see [Travels]. */
    val seen: String = "",
    /** The flags of the story, a digit for each four, the first in its lowest bit. */
    val flags: String = "",
    /** In the world below. */
    val under: Boolean = false,
    /** How much of this level is done, in hundredths. */
    val done: Int = 0,
    /** Magic rocks to make spells with, and how many of the [ROCKS] that lie about have been taken. */
    val rocks: Int = 0,
    val rocksFound: Int = 0,
    /** The name given to the hero. */
    val hero: String = "",
    val foes: List<Foe> = emptyList(),
) {
    /** In pixels of the game, but the size: blocks of 16. The room is what the camera may show. */
    data class Area(val print: Long, val width: Int, val height: Int, val x: Int, val y: Int, val left: Int, val right: Int, val top: Int, val bottom: Int)

    /** [page]: 0 things, 1 weapons, 2 armour, 3 spells. */
    data class Thing(val page: Int, val place: Int, val id: Int, val count: Int, val name: String)

    fun flag(n: Int) = Character.digit(flags.getOrElse(n / 4) { '0' }, 16) shr (n % 4) and 1 == 1

    fun page(n: Int) = things.filter { it.page == n }
    fun name(id: Int) = things.firstOrNull { it.id == id }?.name

    companion object {
        const val ROCKS = 73

        fun of(text: String): State {
            var language = "es"
            var s = List(15) { 0 }
            var area: Area? = null
            var place = ""
            var worn = List(3) { 0 }
            var values = List(5) { 0 }
            var seen = ""
            var flags = ""
            var hero = ""
            val things = ArrayList<Thing>()
            val foes = ArrayList<Foe>()
            for (line in text.lineSequence()) {
                val f = line.split('\t')
                fun number(i: Int) = f.getOrNull(i)?.toIntOrNull() ?: 0
                when (f[0]) {
                    "l" -> language = f.getOrElse(1) { "es" }
                    "s" -> s = List(15) { number(it + 1) }
                    "m" -> area = Area(f.getOrNull(1)?.toLongOrNull() ?: 0, number(2), number(3), number(4), number(5), number(6), number(7), number(8), number(9))
                    "n" -> place = f.getOrElse(1) { "" }
                    "k" -> seen = f.getOrElse(1) { "" }
                    "f" -> flags = f.getOrElse(1) { "" }
                    "h" -> hero = f.getOrElse(1) { "" }
                    "e" -> foes += Foe(number(1), number(2), number(3), number(4), number(5), number(6))
                    "a" -> worn = List(3) { number(it + 1) }
                    "v" -> values = List(5) { number(it + 1) }
                    "i" -> things += Thing(number(1), number(2), number(3), number(4), f.getOrElse(5) { "" })
                }
            }
            // The worlds go round: past one side is the other.
            if (s[1] == 1) area = area?.let { a -> if (a.width > 0 && a.height > 0) a.copy(x = a.x.mod(a.width * 16), y = a.y.mod(a.height * 16)) else null }
            return State(
                language, s[0] == 1, s[1] == 1, s[2] == 1, s[3] == 1, s[4], s[5], s[6], s[8], s[9], s[10],
                area?.takeIf { it.width in 1..512 && it.height in 1..512 }, place, worn[0], worn[1], worn[2], values, things, seen, flags, s[11] == 1, s[12], s[13], s[14], hero, foes,
            )
        }
    }
}

/** How hard it is, in the order of cpp/ark_balance.h. */
enum class Climb(val title: Say) { AS_MADE(Say.CLIMB_AS_MADE), EVEN(Say.CLIMB_EVEN), GENTLE(Say.CLIMB_GENTLE) }

/** The windows where somebody speaks: how big, in hundredths of what they were. */
enum class Letters(val title: Say, val size: Int) { AS_MADE(Say.LETTERS_AS_MADE, 100), SMALL(Say.LETTERS_SMALL, 74), TINY(Say.LETTERS_TINY, 60) }

/** What can be done with a thing, in the order of cpp/ark_hands.h. */
enum class Deed(val label: Say) { USE(Say.USE), WEAR(Say.WEAR), THROW(Say.THROW), CAST(Say.CAST) }

enum class Answer(val words: Say?) {
    DONE(null), NOT_NOW(Say.NOT_NOW), USELESS(Say.USELESS), NOT_HERE(Say.NOT_HERE), LAST(Say.LAST_ONE), IMPORTANT(Say.IMPORTANT)
}

/** What the game says of a thing, and what it gives to who wears it. */
class Tale(val important: Boolean, val value: Int, val text: String) {
    companion object {
        fun of(line: String): Tale {
            val f = line.split('\t')
            return Tale(f[0] == "1", f.getOrNull(1)?.toIntOrNull() ?: 0, f.getOrElse(6) { "" })
        }
    }
}
