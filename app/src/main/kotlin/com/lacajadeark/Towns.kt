package com.lacajadeark

/**
 * The five towns that grow, and what each still lacks. What is asked is what the game itself looks at each time that one
 * comes out on the map of the world (D4:FC73 in the European game): when all of it is done, the town has changed at the next visit.
 */
object Towns {
    private const val FREEDOM = 0x404
    private const val LIE = 0x206

    /** Something to do: done with [flag]. It cannot be done before [needs]; [first] says why. */
    class Deed(val flag: Int, private val es: String, private val en: String, val needs: Int = 0, private val firstEs: String = "", private val firstEn: String = "") {
        val text get() = if (Texts.language == "es") es else en
        val first get() = if (Texts.language == "es") firstEs else firstEn
    }

    /** [grown]: set when the town has changed. [lost]: any of these, and it never will; [why] of it. */
    class Stage(val grown: Int, val deeds: List<Deed>, val lost: List<Int> = emptyList(), private val whyEs: String = "", private val whyEn: String = "") {
        val why get() = if (Texts.language == "es") whyEs else whyEn
    }

    /** It is not spoken of before [known]. */
    class Town(private val es: String, private val en: String, val known: Int, val stages: List<Stage>) {
        val name get() = if (Texts.language == "es") es else en

        fun stage(s: State) = stages.firstOrNull { !s.flag(it.grown) }
    }

    class Line(val text: String, val kind: Kind)
    enum class Kind { TOWN, STATE, DEED, LOST }

    /** What there is to say of the towns that are known: nothing, while there are none. */
    fun lines(s: State): List<Line> = ALL.filter { s.flag(it.known) }.flatMap { town ->
        val out = mutableListOf(Line(town.name, Kind.TOWN))
        val stage = town.stage(s)
        if (stage == null) out += Line(Texts(Say.TOWN_WHOLE), Kind.STATE)
        else if (stage.lost.any(s::flag)) out += Line(stage.why, Kind.LOST)
        else {
            val missing = stage.deeds.filter { !s.flag(it.flag) }
            if (missing.isEmpty()) out += Line(Texts(Say.TOWN_READY), Kind.STATE)
            else {
                out += Line("${Texts(Say.TOWN_STEP)} ${town.stages.indexOf(stage) + 1} ${Texts(Say.OF)} ${town.stages.size}, ${Texts(Say.TOWN_DONE)} ${stage.deeds.size - missing.size} ${Texts(Say.OF)} ${stage.deeds.size}:", Kind.STATE)
                val (letters, others) = missing.partition { it.needs == LETTERS }
                if (letters.isNotEmpty()) out += Line("- " + if (s.flag(LETTERS)) letters.joinToString(", ", Texts(Say.TOWN_LETTERS) + " ", ".") { it.text } else Texts(Say.TOWN_WRITER), Kind.DEED)
                for (deed in others) out += Line("- " + if (deed.needs != 0 && !s.flag(deed.needs)) deed.first else deed.text, Kind.DEED)
            }
        }
        out
    }

    /** All that can be read here, for the tests. */
    val texts get() = ALL.flatMap { t -> listOf(t.name) + t.stages.flatMap { g -> listOf(g.why) + g.deeds.flatMap { listOf(it.text, it.first) } } }
    val all get() = ALL

    private fun light() = Deed(0x20F, "Ayuda a Eddy, en Liberita, a encender la primera luz.", "Help Eddy, in Freedom, to turn on the first light.",
        FREEDOM, "Hace falta la luz de Eddy, pero antes tiene que crecer Liberita.", "Eddy's light is needed, but Freedom has to grow first.")

    private const val LETTERS = 0x0DD
    /** Those of the ruins ask nine people for help: only whom, since they are told in one. */
    private fun letter(flag: Int, es: String, en: String) = Deed(flag, es, en, LETTERS, es, en)

    private fun advert(flag: Int, es: String, en: String, needs: Int, firstEs: String, firstEn: String) = Deed(flag,
        "Haz fotos en Costasol y llévalas, con la Cámara en la mano, a la oficina de turismo de $es.",
        "Take photos in Suncoast and show them, with the Camera in hand, at the tourist office of $en.", needs, firstEs, firstEn)

    private const val CAMERA = 0x0E3

    private val ALL = listOf(
        Town("Loira", "Loire", 0x072, listOf(
            Stage(0x078, listOf(Deed(0x081, "Vota a Jean en las elecciones de la plaza.", "Vote for Jean in the election on the square.")),
                listOf(0x082, 0x25C), "Con Louis de alcalde, Loira se queda como está.", "With Louis as mayor, Loire stays as it is."),
            Stage(0x079, listOf(
                Deed(0x0D9, "Prueba las bebidas de la bodega hasta que te den el Vino, y llévaselo a la señora del pub de Liberita.", "Try the drinks of the winery until you are given the Wine, and take it to the lady in the pub of Freedom."),
                Deed(0x0DC, "Pídele un cuadro a Matis, enséñaselo a Sir Rico en su mansión, al norte de Loira, y cuéntaselo a Matis.", "Ask Matis for a painting, show it to Rich in his mansion, north of Loire, and tell Matis."),
                Deed(CAMERA, "Posa para el invento de Pierre: a la tercera funciona, y te da la Cámara.", "Sit for Pierre's invention: the third time it works, and he gives you the Camera."),
                Deed(0x2A5, "Coge el Disfraz que cose Marilyn, en casa de Papilo, y dáselo a las tres chicas de Liberita.", "Take the Fancy Clothes that Marily sews, at Papilo's, to the three girls in Freedom.",
                    FREEDOM, "Marilyn, en casa de Papilo, tiene ropa para tres chicas de Liberita, pero antes tiene que crecer Liberita.", "Marily, at Papilo's, has clothes for three girls in Freedom, but Freedom has to grow first."),
                light(),
            )),
        )),
        Town("Litz", "Litz", 0x163, listOf(
            Stage(0x415, listOf(
                Deed(0x0B6, "Compra el Diamante en la caravana, al sur de Litz, por 1000 gemas, y dáselo al artesano para las vidrieras de la iglesia.", "Buy the Crystal at the caravan, south of Litz, for 1000 gems, and give it to the potter for the church windows."),
                Deed(0x20E, "Dale al pescador el Latón que hay en casa de Willy. Lleva sus Sardinas en lata a Stoma, en Liberita, y vuelve a verlo.", "Give the fisherman the Tin Sheet from Will's house. Take his Tinned Sardines to Stoma, in Freedom, and see him again.",
                    FREEDOM, "El pescador hará conservas con el Latón de casa de Willy, pero antes tiene que crecer Liberita, donde vive quien las probará.", "The fisherman will make cans of the Tin Sheet from Will's house, but Freedom, where the one who will taste them lives, has to grow first."),
                Deed(0x09D, "Cruza el mar hasta Liberita y recoge la carta que te guardan en el puerto.", "Cross the sea to Freedom and take the letter that is kept for you at the harbour."),
            )),
        )),
        Town("Liberita", "Freedom", 0x0AD, listOf(
            Stage(FREEDOM, listOf(
                Deed(0x09B, "Empuja la máquina de Eddy hasta que reviente.", "Push Eddy's machine until it blows up."),
                Deed(0x09C, "Ve con Perry a conocer a los niños.", "Go with Perel to meet the children."),
                Deed(0x209, "Bell te pide que veas a Amanda, en Nirlago. Cuéntale la verdad, anímalo en el pub hasta que vuelva a casa y acepta su piedra.", "Bell asks you to see Amanda, in Nirlake. Tell him the truth, visit him in the pub until he goes home, and take his stone."),
            ), listOf(LIE), "Bell creyó la mentira sobre Amanda y no inventará nada: Liberita ya no crece.", "Bell believed the lie about Amanda and will invent nothing: Freedom will not grow."),
            Stage(0x405, listOf(
                Deed(0x20F, "Ponte junto al interruptor de Eddy y enciende la primera luz.", "Stand at Eddy's switch and turn on the first light."),
                Deed(0x22A, "Habla con Bell y escucha su teléfono en el cuarto de atrás.", "Talk to Bell and listen to his telephone in the back room."),
                Deed(0x0B5, "Consigue que Willy termine su avión: sigue la historia.", "Get Will to finish his plane: follow the story."),
            )),
        )),
        Town("Nirlago", "Nirlake", 0x09C, listOf(
            Stage(0x0EB, listOf(
                Deed(0x0EA, "Mick busca un plato sencillo: dile que corte las patatas y que añada huevos.", "Mick looks for a simple dish: tell him to grind the beef and to put it in a bun."),
                Deed(0x207, "Dile a Bell, en Liberita, la verdad sobre Amanda y anímalo en el pub.", "Tell Bell, in Freedom, the truth about Amanda and visit him in the pub."),
                Deed(0x0B9, "Sigue la historia hasta pasar el laboratorio de Berruga.", "Follow the story until Beruga's laboratory is behind you."),
            ), listOf(LIE, 0x21E), "Con un inventor engañado o un cocinero rendido, Nirlago ya no crece.", "With an inventor deceived or a cook who gave up, Nirlake will not grow."),
            Stage(0x0EC, listOf(
                letter(0x210, "Sir Rico", "Rich"), letter(0x211, "Matis", "Matis"), letter(0x212, "Marilyn", "Marily"), letter(0x215, "Pierre", "Pierre"),
                letter(0x216, "la bodega de Loira", "the winery of Loire"), letter(0x217, "el pescador de Litz", "the fisherman of Litz"),
                letter(0x213, "Eddy", "Eddy"), letter(0x214, "Bell", "Bell"), letter(0x218, "Willy", "Will"), light(),
            )),
        )),
        Town("Costasol", "Suncoast", 0x0B5, listOf(
            Stage(0x40F, listOf(
                Deed(0x20D, "Oye a los de la mesa del alcalde. Willy te dará los Planos de Pistas: llévaselos.", "Listen to the men at the mayor's table. Will gives you the Airfield Plans: take them there."),
            )),
            Stage(0x416, listOf(
                Deed(0x20B, "Coge la Carne del ranchero y llévasela a Stoma, en Liberita.", "Take the rancher's Tasty Meat to Stoma, in Freedom.",
                    FREEDOM, "El ranchero tiene Carne para un entendido de Liberita, pero antes tiene que crecer Liberita.", "The rancher has Tasty Meat for a gourmet of Freedom, but Freedom has to grow first."),
                advert(0x250, "Loira", "Loire", CAMERA, "Hace falta la Cámara de Pierre, de Loira, para dar a conocer Costasol.", "Pierre's Camera, in Loire, is needed to make Suncoast known."),
                advert(0x251, "Liberita", "Freedom", FREEDOM, "La oficina de turismo de Liberita abrirá cuando crezca.", "The tourist office of Freedom opens when the town grows."),
                advert(0x252, "Nirlago", "Nirlake", 0x0EC, "La oficina de turismo de Nirlago abrirá cuando esté reconstruido.", "The tourist office of Nirlake opens when the town is rebuilt."),
                light(),
            )),
        )),
    )
}
