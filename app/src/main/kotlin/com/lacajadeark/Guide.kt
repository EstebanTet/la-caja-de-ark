package com.lacajadeark

/** What to do now, by what the story has already told: a hint, and more for whoever asks for it. */
object Guide {
    /** A place of a world, in its blocks. */
    class Spot(val under: Boolean, val x: Int, val y: Int)

    /**
     * It is over when all of [done] are set. [free]: it can be done before or after its neighbours, or not at all, so that
     * it says nothing of whether the ones before it are over.
     */
    class Step(val done: List<Int>, val at: Spot?, private val es: String, private val en: String, private val moreEs: String, private val moreEn: String, val free: Boolean) {
        val hint get() = if (Texts.language == "es") es else en
        val more get() = if (Texts.language == "es") moreEs else moreEn
    }

    /** What is lost for ever: from [from] on, until any of [until]. */
    class Warning(val from: Int, val until: List<Int>, private val es: String, private val en: String) {
        val text get() = if (Texts.language == "es") es else en
    }

    fun now(s: State): Step? {
        val last = STEPS.indexOfLast { !it.free && it.done.all(s::flag) }
        return STEPS.drop(last + 1).firstOrNull { step -> !step.done.all(s::flag) }
    }

    fun warnings(s: State) = WARNINGS.filter { (it.from == 0 || s.flag(it.from)) && it.until.none(s::flag) }

    /** Who waits at the end of a step: the flag that tells that it is beaten, and its number in the game. */
    private val BOSSES = listOf(0x109 to 60, 0x15E to 61, 0x15F to 62, 0x160 to 63, 0x161 to 73, 0x163 to 67, 0x0B3 to 68, 0x164 to 69)
    /** Levels under that of a boss that are still enough. */
    const val UNDER = 2

    /** The piece of the museum of the boss that comes next, if it is of what has to be done now or of the step after. */
    fun boss(s: State): Piece? {
        val now = now(s) ?: return null
        val near = STEPS.drop(STEPS.indexOf(now)).take(2).flatMap { it.done }
        val number = BOSSES.firstOrNull { (flag, _) -> flag in near && !s.flag(flag) }?.second ?: return null
        return Hall.MONSTERS.pieces.firstOrNull { it.monster == number }
    }

    /** All that can be read here, for the tests. */
    val all get() = STEPS.flatMap { listOf(it.hint, it.more) } + WARNINGS.map { it.text }
    val steps get() = STEPS
    val allWarnings get() = WARNINGS

    private fun below(x: Int, y: Int) = Spot(true, x, y)
    private fun above(x: Int, y: Int) = Spot(false, x, y)
    private fun step(done: Int, at: Spot?, es: String, en: String, moreEs: String, moreEn: String) = Step(listOf(done), at, es, en, moreEs, moreEn, false)
    private fun free(done: Int, at: Spot?, es: String, en: String, moreEs: String, moreEn: String) = Step(listOf(done), at, es, en, moreEs, moreEn, true)

    private val KRISTA = below(32, 31)
    private val LHASA = above(87, 97)
    private val LURAN = above(104, 84)
    private val LOIRA = above(39, 90)
    private val NORFESTA = above(41, 72)
    private val SYLVAIN = above(33, 96)
    private val LITZ = above(29, 98)
    private val LIBERITA = above(203, 101)
    private val NIRLAGO = above(198, 91)
    private val LAKES = above(202, 87)
    private val YAMEI = above(104, 112)
    private val DRAGON = above(100, 112)
    private val LAB = above(67, 89)
    private val NEOTOKIO = above(119, 103)
    private val PENGINEA = above(224, 54)

    private val STEPS = listOf(
        // ---- 1: the world below ----
        step(0x026, KRISTA, "Date una vuelta por Krysta y habla con todos.", "Take a walk around Crysta and talk to everybody.",
            "Entra en las casas, enreda un poco y habla con el Sabio, que vive en la casa más grande.", "Go into the houses, make some mischief and talk to the Elder, in the biggest house."),
        step(0x028, KRISTA, "El Sabio está enfadado. Toca pedir perdón.", "The Elder is cross with you. Time to say sorry.",
            "Ve al Telar, donde tejen las chicas, y discúlpate con la encargada.", "Go to the weavers' house and apologise to the woman in charge."),
        step(0x292, KRISTA, "En casa del Sabio hay una puerta azul que nadie abre...", "There is a blue door in the Elder's house that nobody opens...",
            "Coge una vasija y lánzala contra la puerta azul. Hacen falta dos golpes.", "Pick up a pot and throw it at the blue door. It takes two hits."),
        step(0x022, KRISTA, "Mira qué hay detrás de la puerta azul.", "See what is behind the blue door.",
            "Baja al sótano y acércate a la Caja. Ahí conocerás a Yomi, que vivirá contigo desde ahora.", "Go down to the cellar and up to the Box. There you will meet Yomi, who stays with you from now on."),
        step(0x021, KRISTA, "Todo el pueblo se ha helado. Busca a quien aún pueda hablar.", "The whole village has frozen. Look for somebody who can still speak.",
            "El Sabio no se ha helado. Habla con él: te mandará a las cinco torres.", "The Elder has not frozen. Talk to him: he will send you to the five towers."),
        free(0x101, below(13, 49), "Ve a la primera torre.", "Go to the first tower.",
            "Vence a todos los monstruos de cada piso para que se abra el paso. Arriba esperan cuatro enemigos.", "Beat every monster on each floor to open the way. Four foes wait at the top."),
        free(0x103, below(5, 36), "Ve a la segunda torre.", "Go to the second tower.",
            "Empuja las estatuas sobre los botones del suelo para abrir las puertas.", "Push the statues onto the switches on the floor to open the doors."),
        free(0x105, below(30, 8), "Ve a la tercera torre.", "Go to the third tower.",
            "Aquí mandan las palancas: pruébalas todas y fíjate en qué cambia. Al final hay ocho enemigos.", "Levers rule here: try them all and watch what changes. Eight foes wait at the end."),
        free(0x107, below(46, 11), "Ve a la cuarta torre.", "Go to the fourth tower.",
            "Arriba te esperan tres guerreros. Ve de uno en uno y no te dejes rodear.", "Three warriors wait at the top. Take them one at a time and do not get surrounded."),
        step(0x029, KRISTA, "Vuelve a Krysta: Naomi puede hacer algo con lo que has encontrado.", "Back to Crysta: Elle can make something out of what you found.",
            "Dale a Naomi el Hilo de Diamante.", "Give Elle the Crystal Thread."),
        step(0x02D, KRISTA, "Naomi está tejiendo. Dale tiempo.", "Elle is weaving. Give her time.",
            "Duerme en tu cama, habla con ella y vuelve a dormir. Al despertar tendrás la Capa.", "Sleep in your bed, talk to her and sleep again. When you wake up you will have the Cape."),
        step(0x109, below(55, 41), "Ya puedes con el frío de la quinta torre.", "You can now stand the fifth tower.",
            "Equipa la Capa de Naomi en el menú antes de entrar. Sin ella no se pasa.", "Put on Elle's Cape in the menu before going in. There is no way through without it."),
        step(0x074, KRISTA, "Los continentes han vuelto. Cuéntaselo al Sabio.", "The continents are back. Tell the Elder.",
            "Habla con el Sabio en su casa.", "Talk to the Elder in his house."),
        step(0x15D, below(41, 36), "Sal al mundo de arriba.", "Go to the world above.",
            "Despídete de Naomi y ve al gran agujero del mapa. Salta: no hay vuelta atrás.", "Say goodbye to Elle and go to the great hole on the map. Jump: there is no coming back."),
        // ---- 2: life comes back ----
        step(0x03A, above(207, 177), "Busca el gran árbol, lo único vivo que queda.", "Look for the great tree, the only living thing left.",
            "Atraviesa la cueva y habla con el árbol Ra. Te dará el Amuleto Floral.", "Go through the cave and talk to the Ra tree. It will give you the GrassPin."),
        step(0x15E, above(212, 148), "Algo se come al árbol por dentro.", "Something is eating the tree from inside.",
            "Entra bajo sus raíces. Las Hojas Gigantes sirven para nadar. Al fondo está el Parásito: vencerlo devuelve las plantas.", "Go in under its roots. The Giant Leaves let you swim. At the bottom waits the Parasite: beating it brings the plants back."),
        step(0x15F, above(185, 93), "Las plantas han vuelto. Ahora faltan los pájaros.", "The plants are back. Now the birds.",
            "En Grecliff los Garfios sirven para trepar y la Lanza de Piedra rompe las rocas. Arriba está el guardián.", "In Grecliff the Claws let you climb and the Rock Spear breaks boulders. The guardian is at the top."),
        free(0x043, above(180, 100), "Los pájaros pueden llevarte lejos. Visita a su rey.", "Birds can take you far. Visit their king.",
            "El rey está en lo más alto del nido. En Windvale, golpea tres veces la piedra del viento y vuelve con él.", "The king is at the very top of the nest. In Windvale, hit the stone of the wind three times and go back to him."),
        step(0x160, above(41, 130), "Los pájaros han vuelto. El viento lleva hacia Zue.", "The birds are back. The wind leads to Zue.",
            "En Zue hay que reunir doce almas y llevarlas a los tres altares. Luego se abre el paso al guardián.", "In Zue gather twelve souls and take them to the three altars. Then the way to the guardian opens."),
        step(0x0A9, above(40, 121), "Los animales han vuelto. Pasa por el Safarium.", "The animals are back. Go by the Safarium.",
            "Habla con los animales y busca a la leona en su guarida.", "Talk to the animals and look for the lioness in her den."),
        step(0x162, above(48, 146), "Un león pequeño necesita que lo acompañen.", "A little lion needs company.",
            "Cruza el cañón con Liam y deja que aprenda por sí mismo. Al otro lado sigue el camino.", "Cross the canyon with Leim and let him learn on his own. The way goes on at the other side."),
        free(0x233, above(78, 107), "Un río corta el paso cerca del Indus.", "A river cuts the way near the Indus.",
            "Habla con los rinocerontes: ellos pueden hacer de puente.", "Talk to the rhinos: they can be a bridge."),
        step(0x161, above(87, 104), "Sube a Eklemata, la montaña de hielo.", "Climb Eklemata, the ice mountain.",
            "Dale la Hoja Helada al Yeti y baja deslizándote por las rampas. La cueva de las cabras lleva al final.", "Give the Yeti the Ice Leaf and slide down the ramps. The goats' cave leads to the end."),
        // ---- 3: people come back ----
        step(0x045, LHASA, "Los seres humanos han vuelto. Ve a Lhasa.", "Mankind is back. Go to Lhasa.",
            "Entra en el templo y habla con los monjes.", "Go into the temple and talk to the monks."),
        step(0x049, LHASA, "El pequeño Kumari sabe quién eres.", "Little Kumari knows who you are.",
            "Habla con Kumari en lo alto del templo.", "Talk to Kumari at the top of the temple."),
        step(0x04B, LHASA, "Ma-Yo está preocupada por alguien.", "Meihou is worried about somebody.",
            "Habla con Ma-Yo en Lhasa. Mei-Lin se ha ido al desierto.", "Talk to Meihou in Lhasa. Meilin has gone to the desert."),
        free(0x055, above(89, 82), "Cruza el desierto de Taklama.", "Cross the Taklama desert.",
            "Sigue hacia el norte hasta dar con una ciudad en ruinas: Luran.", "Keep going north until you find a city in ruins: Louran."),
        step(0x051, LURAN, "En Luran todo parece ir bien. Demasiado bien.", "All seems well in Louran. Too well.",
            "Pregunta por Mei-Lin y habla con su madre.", "Ask for Meilin and talk to her mother."),
        step(0x132, LURAN, "Mei-Lin está en su cuarto, pero la puerta no se abre.", "Meilin is in her room, but the door will not open.",
            "Baja por la chimenea al cuarto de Mei-Lin. Cuando te eche, duerme en la posada.", "Go down the chimney to Meilin's room. When she sends you away, sleep at the inn."),
        step(0x147, LURAN, "Turbo, el perro, puede ayudarte.", "Turbo, the dog, can help you.",
            "Usa el Manto Rojo junto a él: seguirá el rastro de Mei-Lin por las ruinas.", "Use the Red Scarf next to him: he will follow Meilin's trail through the ruins."),
        step(0x152, LURAN, "Mei-Lin está en lo más hondo de las ruinas.", "Meilin is in the depths of the ruins.",
            "Vence a quien guarda Luran. Los hechizos de fuego hacen mucho daño aquí.", "Beat whoever guards Louran. Fire spells hurt a lot here."),
        step(0x059, LOIRA, "El jefe de los nómadas conoce el camino al oeste, a Loira.", "The leader of the nomads knows the way west, to Loire.",
            "Habla con él, cruza el desierto y entra en el castillo. En el comedor se cuenta algo del rey.", "Talk to him, cross the desert and go into the castle. They tell something about the king in the dining hall."),
        step(0x060, LOIRA, "El rey busca a alguien que haga hablar a la princesa.", "The king wants somebody who can make the princess speak.",
            "Dile al guardia que quieres casarte con ella y espera con los otros. Uno se llama Roy: habla con él.", "Tell the guard that you want to marry her and wait with the others. One is called Royd: talk to him."),
        step(0x0E8, LOIRA, "Es hora de ver al rey.", "Time to see the king.",
            "Sube al salón del trono y habla con el rey.", "Go up to the throne room and talk to the king."),
        free(0x063, LOIRA, "La princesa no habla. Se parece a alguien...", "The princess does not speak. She looks like somebody...",
            "Habla con la princesa en su cuarto.", "Talk to the princess in her room."),
        step(0x064, LOIRA, "Hace falta algo para dormir a los guardias.", "Something is needed to send the guards to sleep.",
            "Llévale una seta al boticario de la ciudad y te hará el Somnífero.", "Take a mushroom to the chemist in town and he will make the sleeping potion."),
        step(0x065, LOIRA, "Ya tienes el Somnífero. ¿Dónde comen todos?", "You have the sleeping potion. Where does everybody eat?",
            "Échalo en la olla de la cocina del castillo.", "Pour it in the pot of the castle kitchen."),
        step(0x069, LOIRA, "Los guardias duermen. Busca al ladrón.", "The guards are asleep. Look for the thief.",
            "Uno de los guardias dormidos tiene la llave de las celdas.", "One of the sleeping guards has the key to the cells."),
        step(0x137, LOIRA, "Lo que ha olvidado la princesa está más allá de Norfesta.", "What the princess has forgotten lies beyond Norfest.",
            "Coge la Campana Protectora de un cofre del castillo y enséñasela a Roy en la entrada del bosque.", "Take the Protect Bell from a chest in the castle and show it to Royd at the edge of the forest."),
        step(0x141, NORFESTA, "En el bosque de Norfesta es fácil perderse.", "It is easy to get lost in Norfest forest.",
            "Pon la Campana en el botón X: suena cuando vas por buen camino.", "Put the bell on the X button: it rings when you go the right way."),
        step(0x140, above(41, 72), "Sigue hasta Storkolm.", "Go on to Storkolm.",
            "En el pueblo hay lobos: no pises el centro del prado y se irán.", "There are wolves in the village: keep off the middle of the green and they will leave."),
        step(0x148, NORFESTA, "Storkolm se parece mucho a Krysta.", "Storkolm looks a lot like Crysta.",
            "Entra en las casas con Mei-Lin hasta dar con un retrato de familia.", "Go into the houses with Meilin until you find a family portrait."),
        step(0x06E, LOIRA, "Ya tienes el retrato. Vuelve con el rey.", "You have the portrait. Back to the king.",
            "Habla con Mei-Lin y ve al salón del trono.", "Talk to Meilin and go to the throne room."),
        step(0x072, LOIRA, "Ha sido un día largo. Descansa en el castillo.", "It has been a long day. Rest in the castle.",
            "Duerme en la habitación que te dan. Por la mañana la puerta de la ciudad estará abierta.", "Sleep in the room you are given. In the morning the city gate will be open."),
        step(0x163, SYLVAIN, "Colón no ha vuelto del castillo de Sylvain.", "Columbus has not come back from Sylvain castle.",
            "Busca cuatro piedras: el Zafiro en la fuente, el Ópalo en la chimenea de la cocina, el Rubí con los tres tornos y el Topacio en la torre. Luego baja a por la dueña.", "Find four stones: the Sapphire in the fountain, the Opal in the kitchen fireplace, the Ruby with the three winches and the Topaz in the tower. Then go down for the lady."),
        step(0x094, LITZ, "Colón ha vuelto a casa. Ve a Litz.", "Columbus is back home. Go to Litz.",
            "Habla con él en el hospital. Luego paga una cama en la posada y duerme.", "Talk to him in the hospital. Then pay for a bed at the inn and sleep."),
        step(0x096, LITZ, "Fidia necesita que le hagas un favor.", "Fyda needs you to do her a favour.",
            "Dile que sí y ve al puerto.", "Say yes and go to the harbour."),
        step(0x0AD, above(28, 100), "Sube al barco y cruza el mar.", "Get on the ship and cross the sea.",
            "Habla con la tripulación y duerme en el camarote. Si oyes un grito de noche, sube a cubierta.", "Talk to the crew and sleep in the cabin. If you hear a scream at night, go up on deck."),
        step(0x09D, LIBERITA, "Un mundo nuevo: Liberita.", "A new world: Freedom.",
            "Un marinero del puerto tiene una carta para ti.", "A sailor at the harbour has a letter for you."),
        step(0x09C, LIBERITA, "Alguien hace piruetas en la plaza.", "Somebody is doing tricks on the square.",
            "Perry está en la plaza con su monopatín. Ve con él a conocer a los niños.", "Perel is on the square with his skateboard. Go with him to meet the children."),
        step(0x09E, NIRLAGO, "Willy, el inventor, no ha vuelto a casa.", "Will, the inventor, has not come home.",
            "Habla con Anita en Nirlago.", "Talk to Anita in Nirlake."),
        step(0x0B3, LAKES, "Willy está preso en los Grandes Lagos.", "Will is held in the Great Lakes.",
            "Busca en la cueva el Ancla Mágica, que deja andar bajo el agua. Sácalo de allí y visítalo en Nirlago.", "Look for the Magic Anchor in the cave, which lets you walk under water. Get him out and visit him in Nirlake."),
        step(0x0D3, YAMEI, "En Yamei hay alguien enfermo.", "Somebody is ill in Yunkou.",
            "Es Fidia. Habla con ella y con el médico.", "It is Fyda. Talk to her and to the doctor."),
        step(0x0D5, YAMEI, "El médico necesita una raíz para curarla.", "The doctor needs a root to cure her.",
            "Long tiene ginseng. Prométele que cuidarás de su hermano y vuelve con el médico.", "Lon has ginseng. Promise him you will look after his brother and go back to the doctor."),
        step(0x0D4, YAMEI, "Fidia sufre una pesadilla. No la dejes sola.", "Fyda is having a nightmare. Do not leave her alone.",
            "Dale el Ginseng y entrarás en su sueño. Allí, consuélala.", "Give her the Ginseng and you will enter her dream. Comfort her there."),
        step(0x0B4, DRAGON, "El Castillo del Dragón guarda la salida.", "The Dragoon castle holds the way out.",
            "Enciende las seis velas. En la sala de las estatuas, el botón está frente a la que no tiene pareja.", "Light the six candles. In the room of the statues, the switch is opposite the one without a partner."),
        step(0x0B5, NIRLAGO, "Willy tiene algo que enseñarte.", "Will has something to show you.",
            "Vuelve a Nirlago: su avión ya vuela y es tuyo.", "Go back to Nirlake: his plane flies, and it is yours."),
        free(0x169, above(253, 158), "Con el avión puedes ir a cualquier parte.", "With the plane you can go anywhere.",
            "Pasa por Liotto y por la Torre de la Sirena, en el mar del sureste. Es opcional, pero merece la pena.", "Go by Liotto and the Mermaid tower, in the south-east sea. It is optional, but worth it."),
        step(0x164, LAB, "Berruga trabaja en su laboratorio de Siberia.", "Beruga works in his laboratory in Siberia.",
            "Da la luz y la corriente. El ascensor tiene el botón entre dos estatuas. Yomi sabe la contraseña.", "Turn on the light and the power. The lift's switch is between two statues. Yomi knows the password."),
        step(0x0B9, LAB, "Mira bien lo que hay en el tanque.", "Look closely at what is in the tank.",
            "Examina al zombi del tanque y sigue a Berruga.", "Examine the zombie in the tank and follow Beruga."),
        // ---- 4: the hero ----
        step(0x0B8, LHASA, "Ma-Yo y Kumari saben qué hacer.", "Meihou and Kumari know what to do.",
            "Habla con Ma-Yo en Lhasa, que nombra cinco sitios, y luego con Kumari.", "Talk to Meihou in Lhasa, who names five places, and then to Kumari."),
        free(0x180, above(41, 108), "Hay cinco Piedras Lunares. Una, en el Sáhara.", "There are five Starstones. One is in the Sahara.",
            "Busca un esqueleto en la arena y examínalo.", "Look for a skeleton in the sand and examine it."),
        free(0x178, null, "Otra Piedra Lunar, en la gran roca de Airsrock.", "Another Starstone, on the great rock of Ayers.",
            "Habla allí con el científico y dale la razón.", "Talk to the scientist there and agree with him."),
        free(0x172, NEOTOKIO, "Otra Piedra Lunar, bajo Neotokio.", "Another Starstone, under Neotokio.",
            "En la comisaría, registra los cajones: el Receptor abre camino. Con la llave del desagüe baja a las cloacas y busca a la niña.", "Search the drawers at the police station: the receiver shows the way. With the sewer key go down and look for the girl."),
        free(0x0E0, PENGINEA, "Otra Piedra Lunar, entre pingüinos.", "Another Starstone, among penguins.",
            "Un pingüino está solo. Llévale una flor de las que venden en la plaza de Loira por cinco gemas.", "One penguin is lonely. Take it a flower: they sell them on the square of Loire for five gems."),
        free(0x5FE, above(200, 141), "Otra Piedra Lunar, en Astárica.", "Another Starstone, in Astarica.",
            "Bebe de la copa para entrar en el sueño, ordena las estatuas y abre el cofre.", "Drink from the goblet to enter the dream, set the statues right and open the chest."),
        step(0x186, null, "Lleva las cinco piedras a Dryvale.", "Take the five stones to Dryvale.",
            "Pon una en cada altar y no te separes de allí.", "Put one on each altar and stay there."),
        step(0x185, NORFESTA, "Has vuelto a nacer. Mira dónde estás.", "You have been born again. See where you are.",
            "Habla en Storkolm con quien te cuida. Las armas del Héroe son para ti.", "Talk to whoever looks after you in Storkolm. The Hero's weapons are for you."),
        step(0x1B0, null, "Un pájaro trae una carta.", "A bird brings a letter.",
            "Sal del pueblo y léela.", "Leave the village and read it."),
        step(0x2A8, above(138, 65), "Vuelve a por Berruga, a su torre.", "Go after Beruga, to his tower.",
            "Sube por el laboratorio de la torre. Lee las notas que encuentres: dan las claves.", "Climb the laboratory in the tower. Read the notes you find: they give the codes."),
        step(0x196, null, "La nave de Berruga está llena de bombas.", "Beruga's airship is full of bombs.",
            "Son siete. Desactívalas todas antes de ir a por él.", "There are seven. Disarm them all before going after him."),
        step(0x2AF, null, "El científico de Airsrock tiene algo que decirte.", "The scientist at Ayers rock has something to tell you.",
            "Habla con él: el camino hacia abajo está abierto otra vez.", "Talk to him: the way down is open again."),
        step(0x198, above(207, 177), "Vuelve por donde llegaste al mundo.", "Go back where you came into the world.",
            "Habla con el Sabio en el portal y salta por el agujero.", "Talk to the Elder at the portal and jump into the hole."),
        step(0x19A, KRISTA, "Krysta otra vez. Alguien te espera.", "Crysta again. Somebody is waiting for you.",
            "Habla con la gente y sube a ver al Sabio. Luego búscalo fuera, en el pueblo.", "Talk to people and go up to see the Elder. Then look for him outside, in the village."),
        step(0x1B1, null, "Solo queda uno: Gaia Oscura.", "Only one is left: Dark Gaia.",
            "Guarda antes de entrar. Lleva las armas del Héroe y todas las curas que puedas.", "Save before going in. Take the Hero's weapons and all the cures you can."),
        step(0x1B4, KRISTA, "El último día. Disfrútalo.", "The last day. Enjoy it.",
            "Pasea y habla con todos. Cuando quieras que acabe, acuéstate en tu cama.", "Walk about and talk to everybody. When you want it to end, go to bed."),
    )

    private val WARNINGS = listOf(
        Warning(0x074, listOf(0x15D), "Cuando saltes por el agujero no podrás volver a las torres: abre antes todos sus cofres y los de Krysta.",
            "Once you jump into the hole you cannot return to the towers: open all their chests, and those of Crysta, first."),
        Warning(0x15E, listOf(0x161), "Plantas, pájaros y animales te hablan ahora. Cuando vuelvan los humanos dejarán de hacerlo: escúchalos antes de Eklemata.",
            "Plants, birds and animals speak to you now. They will stop when mankind returns: listen to them before Eklemata."),
        Warning(0x161, listOf(0x132), "En Luran, Temjin guarda un dinero. Dile que se lo lleve a la tumba y no se lo pidas: más tarde te lo devolverá.",
            "In Louran, Temjin has some money put by. Tell him to take it to the grave and do not ask for it: he will give it back later."),
        Warning(0x072, listOf(0x07E), "En Loira habrá elecciones. Si gana Jean, la ciudad crece. Con Louis, no.",
            "There will be an election in Loire. If Jean wins, the city grows. With Louis, it does not."),
        Warning(0x202, listOf(0x204, 0x206), "Si te preguntan por el invento de Bell, di la verdad: la mentira impide que Liberita y Nirlago crezcan.",
            "If you are asked about Bell's invention, tell the truth: the lie keeps Freedom and Nirlake from growing."),
        Warning(0x09D, listOf(0x0EA, 0x21E), "En Nirlago, anima a Mick, el cocinero, y no le digas que lo deje: de él depende que la ciudad crezca.",
            "In Nirlake, cheer Mick the cook on and do not tell him to give up: the growth of the town depends on him."),
        Warning(0x0C8, listOf(0x0B4), "El Castillo del Dragón se vendrá abajo: abre sus cofres antes de ir a por el final.",
            "The Dragoon castle will fall down: open its chests before going for the end."),
        Warning(0x0B5, listOf(0x164), "Visita Neotokio antes de entrar en el laboratorio: después no volverá a ser la misma.",
            "Visit Neotokio before going into the laboratory: it will never be the same afterwards."),
        Warning(0x17F, listOf(0x186), "En el sueño de Astárica hay un cofre con una Túnica. Solo se puede abrir mientras sueñas.",
            "In the dream of Astarica there is a chest with a robe. It can only be opened while you dream."),
    )
}
