package com.lacajadeark

/** An enemy in sight. [x], [y]: how far it is from the hero, in pixels of the game. */
data class Foe(val number: Int, val life: Int, val most: Int, val level: Int, val x: Int, val y: Int) {
    /** What it looks like, if it is known: the set of its movements and the one that shows it best. */
    val look: Pair<Int, Int>? get() = LOOKS[number]

    /** The name of the museum, that of its kind, or just an enemy. */
    val name: String get() {
        val pieces = Hall.MONSTERS.pieces
        val piece = pieces.firstOrNull { it.monster == number } ?: look?.let { (set, _) -> pieces.firstOrNull { set in it.sets } }
        return piece?.name ?: NAMES[number]?.let { if (Texts.language == "es") it.first else it.second } ?: Texts(Say.ENEMY)
    }

    companion object {
        /** The one being fought: the nearest of those with a wound, or else one that is near. */
        fun of(all: List<Foe>): Foe? {
            fun far(f: Foe) = f.x * f.x + f.y * f.y
            val real = all.filter { it.number != DUMMY && it.most > 0 }
            return real.filter { it.life < it.most }.minByOrNull(::far) ?: real.minByOrNull(::far)?.takeIf { far(it) < NEAR * NEAR }
        }

        /** Not an enemy: things of the scenery that can be hit. */
        private const val DUMMY = 74
        private const val NEAR = 120

        /** Those that have no piece in the museum: seen in the game, each with the actor that carries its number. */
        private val OTHERS = mapOf(
            8 to (17 to 3), 12 to (61 to 3), 22 to (3 to 3), 25 to (51 to 3), 36 to (103 to 0), 43 to (60 to 3), 44 to (63 to 0),
            47 to (112 to 0), 55 to (125 to 1), 66 to (69 to 0), 76 to (101 to 3), 77 to (91 to 0), 78 to (69 to 0), 82 to (148 to 0),
            83 to (25 to 8), 94 to (136 to 0), 98 to (144 to 0),
        )
        private val LOOKS: Map<Int, Pair<Int, Int>> by lazy {
            OTHERS + Hall.MONSTERS.pieces.filter { it.monster != 0 && it.sets.isNotEmpty() }.associate { it.monster to (it.sets[0] to it.pose) }
        }
        private val NAMES = mapOf(
            12 to ("Lagarto" to "Lizard"), 25 to ("Lobo" to "Wolf"), 43 to ("Sapo" to "Toad"), 47 to ("Ojo flotante" to "Floating eye"),
            55 to ("Soldado" to "Soldier"), 66 to ("Diablillo" to "Imp"), 78 to ("Diablillo" to "Imp"), 76 to ("Araña" to "Spider"),
            82 to ("Hechicero" to "Sorcerer"), 83 to ("Pez de hielo" to "Ice fish"), 98 to ("Robot" to "Robot"),
        )
    }
}

/** The drawings of Ark that his sheet can show, in assets/ark. */
enum class Look(val file: String) { STANDING("ark-de-pie.webp"), READY("ark-en-guardia.webp"), PORTRAIT("ark-retrato.webp") }
