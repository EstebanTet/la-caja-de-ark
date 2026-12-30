package com.lacajadeark

import java.io.File

/**
 * A piece of the museum. It is shown to whoever has been in any of [maps]; none: to all.
 * [sets]: whose movements they are, see cpp/ark_museum.h. [monster]: its number, for what it is worth.
 * [pose]: which of the movements shows it best, to begin with.
 * [scene]: a view of the game (map, column, row, columns, rows): the piece itself, or what is behind it.
 * [plate]: a picture of the real world, in assets/museum.
 */
class Piece(
    private val es: String, private val en: String, private val textEs: String, private val textEn: String,
    val maps: IntArray, val scene: String, val sets: IntArray = IntArray(0), val monster: Int = 0, val pose: Int = 0, val plate: String? = null,
) {
    val name get() = if (Texts.language == "es") es else en
    val text get() = if (Texts.language == "es") textEs else textEn
    val picture get() = "scene:$scene"
}

/** The names are those of the game in each language where it gives one, and otherwise ours. */
enum class Hall(val title: Say, val pieces: List<Piece>) {
    PEOPLE(Say.PEOPLE, PEOPLE_PIECES),
    MONSTERS(Say.MONSTERS, MONSTER_PIECES),
    PLACES(Say.PLACES, PLACE_PIECES),
    REAL(Say.REAL_WORLD, REAL_PIECES),
    STORY(Say.BACKSTAGE, STORY_PIECES),
}

/** Where somebody has been with a language, in any of the games: a digit for each four maps, as cpp/ark_panel.h says it. */
class Travels(private val file: File) {
    private val been = java.util.BitSet(MAPS)

    init {
        runCatching { if (file.exists()) add(0, file.readText().trim()) }
    }

    @Synchronized operator fun contains(map: Int) = been[map]
    fun knows(piece: Piece) = piece.maps.isEmpty() || piece.maps.any { it in this }

    /** What a game says: the map where it is, and those from $100 on where it has been. */
    @Synchronized fun note(map: Int, seen: String) {
        val before = been.cardinality()
        if (map in 0 until MAPS) been.set(map)
        add(0x100, seen)
        // The village is far behind once one has been in the towers.
        if ((0x100 until MAPS).any { been[it] }) for (m in VILLAGE) been.set(m)
        if (been.cardinality() == before) return
        val text = (0 until MAPS step 4).joinToString("") { four -> (0 until 4).sumOf { if (been[four + it]) 1 shl it else 0 }.toString(16) }
        runCatching { file.writeText(text) }
    }

    private fun add(from: Int, digits: String) = digits.forEachIndexed { i, c ->
        val four = Character.digit(c, 16)
        for (bit in 0 until 4) if (four > 0 && four shr bit and 1 == 1 && from + i * 4 + bit < MAPS) been.set(from + i * 4 + bit)
    }

    private companion object {
        const val MAPS = 0x480
        val VILLAGE = intArrayOf(0x0A, 0x0B, 0x0F, 0x13, 0x21, 0x41)
    }
}

/** How somebody moves: the pictures of one movement, and how long each stays, in fiftieths of a second. */
class Movement(val set: Int, val number: Int, val width: Int, val height: Int, val times: List<Int>) {
    fun picture(frame: Int) = "actor:$set:$number:$frame"

    companion object {
        /** Of what [Core.about] says. Sparks, blows and loose parts are left out: they are of another size than who makes them. */
        fun of(set: Int, text: String, pose: Int = 0): List<Movement> {
            val all = text.lines().mapIndexedNotNull { i, line ->
                val f = line.split('\t')
                if (f.size < 3) return@mapIndexedNotNull null
                Movement(set, i, f[0].toIntOrNull() ?: 0, f[1].toIntOrNull() ?: 0, f[2].split(',').map { it.toIntOrNull() ?: 1 })
            }
            val first = all.firstOrNull { it.number == pose } ?: all.firstOrNull() ?: return all
            return listOf(first) + all.filter { it !== first }.filter { it.height * 10 in first.height * 7..first.height * 17 && it.width * 10 in first.width * 6..first.width * 30 }
        }
    }
}

private fun maps(vararg m: Int) = m
private fun sets(vararg s: Int) = s

private const val VILLAGE = "10:16:4:24:20"
private const val TOWER = "257:0:4:16:13"
private const val RUINS = "433:0:0:16:13"
private const val SNOW = "370:8:4:24:20"
private const val JUNGLE = "350:4:30:24:20"
private const val CLIFFS = "327:64:0:24:20"
private const val HAUNTED = "471:16:24:32:27"
private const val LAB = "600:0:0:32:27"
private const val LAKE = "588:0:0:16:13"

private val PEOPLE_PIECES = listOf(
    Piece("Ark", "Ark", "El más travieso de Krista. Abrió la puerta azul que nadie debía abrir, y con ella empezó todo.",
        "The rascal of Crysta. He opened the blue door that nobody should open, and so it all began.", maps(), VILLAGE, sets(-1, -2, -5)),
    Piece("Yomi", "Yomi", "Salió de la caja. Guía a Ark, guarda sus cosas y tiene una opinión sobre todo.",
        "It came out of the box. It guides Ark, keeps his things and has an opinion on everything.", maps(0x21, 0x41, 0x42), "65:0:0:16:13", sets(508)),
    Piece("Naomi", "Elle", "Teje en el telar de Krista. Ark y ella se quieren, aunque a los dos les cuesta decirlo.",
        "She weaves in Crysta. She and Ark love each other, though neither finds it easy to say.", maps(0x0F, 0x13, 0x14), VILLAGE, sets(503)),
    Piece("El Sabio", "The Elder", "Guarda la puerta azul y sabe del mundo mucho más de lo que cuenta.",
        "He keeps the blue door and knows much more of the world than he tells.", maps(0x0B), VILLAGE, sets(277)),
    Piece("Lord Kumari", "Kumari", "El dios vivo de Lhasa. Sabe de Berruga y de las estrellas, y guía a Ark cuando duda.",
        "The living god of Lhasa. He knows of Beruga and of the stars, and guides Ark when in doubt.", maps(0x84), "121:4:16:24:20", sets(480)),
    Piece("Ma-Yo", "Meihou", "Viajero y sabio de Lhasa. Cuida de Ark cuando despierta entre los hombres.",
        "A traveller and wise man of Lhasa. He looks after Ark when he wakes among people.", maps(0x79, 0x7E, 0x1A8), "121:4:16:24:20", sets(221)),
    Piece("Mei-Lin", "Meilin", "Nieta de Ma-Yo. Crea espejismos: con ellos dio vida a todo un pueblo.",
        "Meihou's granddaughter. She makes mirages, and once brought a whole town to life with them.", maps(0x6D, 0x19B, 0x1D0), "97:4:22:24:20", sets(223)),
    Piece("Turbo", "Turbo", "El perro de Mei-Lin. No se separa de ella, ni siquiera cuando los demás la dejan sola.",
        "Meilin's dog. It stays by her side, even when all the others leave her alone.", maps(0x6D, 0x7D, 0x1A8), "97:4:22:24:20", sets(384)),
    Piece("La Princesa", "The Princess", "Tiene la cara de la Naomi de Krista. No habla desde que perdió su hogar en Storkolm.",
        "She has the face of the Elle of Crysta. She has not spoken since she lost her home in Storkolm.", maps(0xA8, 0xB1, 0x3A9), "190:16:4:24:20", sets(510)),
    Piece("Rey Henry", "King Henry", "Señor de Loira. Quiere devolverle la voz a la Princesa, y ofrece por ello una recompensa.",
        "Lord of Loire. He wants the Princess to speak again, and offers a reward for it.", maps(0xA8), "156:18:0:24:20", sets(448)),
    Piece("Fidia", "Fyda", "La mejor espada de Loira. Cuida de la Princesa y carga con un recuerdo terrible.",
        "The best sword of Loire. She guards the Princess and bears a terrible memory.", maps(0xA8, 0xC3, 0x391), "156:18:0:24:20", sets(230)),
    Piece("Roy", "Royd", "Antiguo mercenario. Compite con Ark, pelea por dinero y al final pelea por sus amigos.",
        "A former mercenary. Ark's rival, he fights for money, and in the end for his friends.", maps(0xA9, 0x1A2, 0x392), "156:18:0:24:20", sets(227)),
    Piece("Perry", "Perel", "Cuida de los niños sin familia de Liberita. Nadie corre más que él en patín.",
        "He looks after the children without a family in Freedom. Nobody is faster on a skateboard.", maps(0x34B, 0x34E, 0x3C8, 0x41E), "843:4:16:24:20", sets(226)),
    Piece("Matis", "Matis", "Pinta en Loira sin que nadie le compre un cuadro, hasta que alguien lo entiende.",
        "He paints in Loire and nobody buys, until somebody understands him.", maps(0xCC, 0xD5), "190:16:4:24:20", sets(435)),
    Piece("Jean", "Jean", "Un muchacho de Loira con ideas. Se presenta a las elecciones del pueblo contra Louis.",
        "A lad from Loire with ideas. He stands against Louis in the election of the town.", maps(0xCA, 0xBE), "190:16:4:24:20", sets(366)),
    Piece("Louis", "Louis", "Quiere gobernar Loira. Esconde lo que hizo la noche en que cayó Storkolm.",
        "He wants to rule Loire. He hides what he did on the night when Storkolm fell.", maps(0xCD, 0xBE), "190:16:4:24:20", sets(374)),
    Piece("Mme. Papilo", "Papilo", "Su tienda de Loira viste solo a los nobles, y ella es más altiva que sus clientes.",
        "Her shop in Loire dresses only the nobles, and she is prouder than her customers.", maps(0xC1, 0xE4), "190:16:4:24:20", sets(362)),
    Piece("Marilyn", "Marily", "Borda para Mme. Papilo y sueña con tener su propia tienda.",
        "She embroiders for Papilo and dreams of a shop of her own.", maps(0xC2, 0xE5, 0xEC), "190:16:4:24:20", sets(268)),
    Piece("Colón", "Columbus", "Cree que hay tierra al otro lado del mar. Su sueño lo ha dejado agotado.",
        "He believes that there is land beyond the sea. His dream has worn him out.", maps(0x396, 0x1EC), "910:8:0:24:20", sets(214)),
    Piece("Eddy", "Eddy", "Estudia la electricidad en Liberita. Le falta muy poco para dar con la luz.",
        "He studies electricity in Freedom. He is very close to finding light.", maps(0x34C, 0x357), "843:4:16:24:20", sets(366)),
    Piece("Bell", "Bell", "Trabaja en Liberita en un aparato para hablar de lejos con Amanda.",
        "In Freedom, he works on a machine to talk to Amanda from afar.", maps(0x34D, 0x359), "843:4:16:24:20", sets(402)),
    Piece("Amanda", "Amanda", "Espera en Nirlago las noticias de Bell.",
        "In Nirlake, she waits for news of Bell.", maps(0x3B7, 0x447), "942:12:12:24:20", sets(387)),
    Piece("Willy", "Will", "Construye en Nirlago una máquina para volar. Le faltan el metal y quien crea en él.",
        "In Nirlake he builds a machine that flies. He lacks the metal and somebody to believe in him.", maps(0x3B9), "942:12:12:24:20", sets(433)),
    Piece("Long", "Lon", "Vende medicinas en Yamei. Se lleva muy mal con su hermano gemelo.",
        "He sells medicines in Yunkou. He and his twin brother do not get on.", maps(0x3CC), "968:4:0:24:20", sets(469)),
    Piece("Wong", "Wong", "Gemelo de Long y dueño del Castillo del Dragón. Compra todo el metal que encuentra.",
        "Lon's twin and master of Dragoon Castle. He buys all the metal that he can find.", maps(0x427, 0x42F), "1054:16:12:32:27", sets(468)),
    Piece("Liam", "Leim", "El cachorro que quiso ser rey. Ark lo ayudó a superar su prueba.",
        "The cub who would be king. Ark helped him through his trial.", maps(0x213, 0x214, 0x215), "83:4:32:24:20", sets(334)),
    Piece("El rey del nido", "The king of Kingnest", "Manda sobre las aves desde lo alto del nido, y apenas se levanta de él.",
        "He rules the birds from the top of the nest, and hardly ever leaves it.", maps(0x4D), "77:16:16:24:20", sets(316)),
    Piece("Pingüino", "Penguin", "En Penginea todos hablan, pescan y se enamoran como cualquiera.",
        "In Penginea they all talk, fish and fall in love like anybody else.", maps(0x95, 0x97), "149:4:0:24:20", sets(437)),
    Piece("El Guardián", "The Guardian", "Vela en lo alto de la quinta torre, y pone a prueba a quien quiere despertar el mundo.",
        "He watches at the top of the fifth tower and tries whoever wants to wake the world.", maps(0x122), TOWER, sets(149)),
    Piece("Berruga", "Beruga", "Un genio que durmió siglos en su laboratorio. Sueña con un mundo sin muerte y sin gente.",
        "A genius who slept for centuries in his laboratory. He dreams of a world without death or people.", maps(0x22F, 0x230, 0x28C), LAB, sets(212)),
)

private val MONSTER_PIECES = listOf(
    Piece("Huball", "Huball", "Una bola que va dando botes sin mirar a nadie. Las rojas sí ruedan contra ti.",
        "A ball that hops about and minds nobody. The red ones do roll at you.", maps(0x101, 0x102, 0x103), TOWER, sets(6), 1),
    Piece("Llamarada", "Flare", "Una estrella de fuego que no se ve hasta tenerla cerca. Dispara en cuatro direcciones.",
        "A star of fire, unseen until it is near. It shoots in four directions.", maps(0x102, 0x108, 0x109), TOWER, sets(13), 2),
    Piece("Armadura andante", "Walking armour", "Marcha en línea recta y ataca con su lanza.",
        "It marches in a straight line and thrusts its lance.", maps(0x103, 0x104, 0x12B), TOWER, sets(110), 14),
    Piece("Cadete", "Cadet", "Un mago de sombrero puntiagudo. Pasea por la torre y lanza hechizos.",
        "A mage with a pointed hat. He walks the tower and casts at you.", maps(0x109, 0x10A, 0x112, 0x118), TOWER, sets(17), 3),
    Piece("Guardner", "Guardner", "Un rostro fantasmal pegado a la pared. Su aliento da sueño.",
        "A ghostly face on the wall. Its breath sends you to sleep.", maps(0x110, 0x111, 0x116, 0x117), TOWER, sets(21), 4),
    Piece("Guardián de las sombras", "Shadowkeeper", "Jefe. El cuerpo solo se puede herir cuando pierde las dos pinzas.",
        "Boss. The body can only be hurt when both claws are gone.", maps(0x123), TOWER, sets(151), 60),
    Piece("Pez saltarín", "Leaping fish", "Nada bajo el agua oscura y salta hacia ti.",
        "It swims under dark water and leaps at you.", maps(0x12E, 0x131, 0x133), "300:0:0:16:13", sets(24), 19, 13),
    Piece("Dignal", "Dignal", "Dos simios que se entienden bien: uno lanza al otro.",
        "Two apes who work well together: one throws the other.", maps(0x12D, 0x12E, 0x133), "300:0:0:16:13", sets(33), 18, 3),
    Piece("Flor roja", "Red bud", "Cerrada no hace nada ni se la puede herir. Abierta dispara semillas.",
        "Closed, it does nothing and cannot be hurt. Open, it shoots seeds.", maps(0x12D, 0x12E, 0x23A, 0x243), "300:0:0:16:13", sets(29), 40),
    Piece("Parásito", "Parasite", "Jefe. Llena la sala de gas venenoso: hay que ir protegido.",
        "Boss. It fills the room with poison gas: come protected.", maps(0x140), "300:0:0:16:13", sets(152), 61),
    Piece("Montículo", "Sand mound", "Sale de la arena, escupe piedras y a veces te arrastra a su remolino.",
        "It rises from the sand, throws lumps and may pull you into its whirl.", maps(0x147, 0x148, 0x149), CLIFFS, sets(35), 16),
    Piece("Ave crestada", "Crested bird", "Revolotea cerca de ti. Si la golpeas, lanza plumas.",
        "It hops about near you. Hit it and it throws feathers.", maps(0x145, 0x149, 0x14E), CLIFFS, sets(34), 15),
    Piece("Gólem", "Golem", "Parece una roca hasta que te acercas. Después embiste.",
        "It looks like a boulder until you are near. Then it charges.", maps(0x14E, 0x14F, 0x150, 0x158), CLIFFS, sets(45), 17),
    Piece("Quaker", "Quaker", "Una cara de piedra que salta. Cuando cae, tiembla el suelo.",
        "A face of stone that jumps. The ground shakes when it falls.", maps(0x150, 0x152, 0x153, 0x156), CLIFFS, sets(39), 11),
    Piece("Gemelos oscuros", "Dark Twins", "Jefes. Dos aves que lanzan plumas y se dejan caer en picado.",
        "Bosses. Two birds that throw feathers and swoop down.", maps(0x14D), CLIFFS, sets(155), 62),
    Piece("Lagarto espadachín", "Blade lizard", "Salta, corta y lanza su propia hoja.",
        "It jumps, cuts and throws its own blade.", maps(0x15F, 0x164, 0x166), JUNGLE, sets(55), 9),
    Piece("Dungun", "Dungun", "Una tortuga que rueda de pared a pared y estalla al morir.",
        "A turtle that rolls from wall to wall and blows up when it dies.", maps(0x15E, 0x160, 0x161), JUNGLE, sets(56), 10),
    Piece("Lagarto verde", "Green lizard", "Pariente del basilisco, pero solo muerde.",
        "Kin of the Basilisk, but it only bites.", maps(0x15E, 0x161, 0x163), JUNGLE, sets(63), 45),
    Piece("Douma", "Douma", "Una rana enorme. Escupe en línea recta y suelta su aliento si la golpeas.",
        "A huge frog. It spits in a straight line and breathes out when it is hit.", maps(0x162, 0x167, 0x16A), JUNGLE, sets(59), 20),
    Piece("Señor de la tormenta", "Storm Master", "Jefe. Tras un golpe se cierra hasta que te alejas. Tiene una segunda forma.",
        "Boss. After a hit it closes up until you move away. It has a second form.", maps(0x16F, 0x170), JUNGLE, sets(156), 63),
    Piece("Sabredog", "Sabredog", "Un lobo que muerde y aúlla para llamar a los demás.",
        "A wolf that bites, and howls to call the others.", maps(0x172, 0x174, 0x190, 0x191), SNOW, sets(50), 24),
    Piece("Cristal de hielo", "Ice crystal", "Gira alrededor de un punto que siempre te sigue.",
        "It circles round a point that always follows you.", maps(0x172, 0x175, 0x176), SNOW, sets(64), 23),
    Piece("Rakshaki", "Rakshaki", "Lleva un tridente y se fija en hacia dónde miras para atacar o esquivar.",
        "It has a trident, and watches where you look to strike or step back.", maps(0x175, 0x176, 0x179), SNOW, sets(69), 27),
    Piece("Yeti", "Yeti", "Tranquilo hasta que lo golpeas. Entonces te persigue, te agarra y te lanza.",
        "Calm until it is hit. Then it hunts you, grabs you and throws you.", maps(0x189), SNOW, sets(67), 26),
    Piece("Forma oscura", "Dark Morph", "Jefe. Se disfraza de yeti, de mago y de nube de murciélagos.",
        "Boss. It takes the shape of a yeti, a mage and a cloud of bats.", maps(0x18B), SNOW, sets(158), 73, 1),
    Piece("Zombi", "Zombie", "Lanza su propia cabeza, y a veces sigue andando sin ella.",
        "It throws its own head, and may go on without it.", maps(0x1A4, 0x1A5, 0x1A6), RUINS, sets(74), 30, 1),
    Piece("Chonchon", "Chonchon", "Una cabeza que vuela y esparce polvo de cristal.",
        "A flying head that scatters crystal dust.", maps(0x1A5, 0x1A7, 0x1A8), RUINS, sets(84), 28),
    Piece("Borfes", "Borfes", "Un hombrecillo que se hace una bola y gira.",
        "A small man who curls up and spins.", maps(0x1B9, 0x1BC, 0x1BE), RUINS, sets(87), 31, 1),
    Piece("Cabeza de púas", "Spike head", "Quieta es invulnerable. Después muerde o salta fuera.",
        "At rest nothing hurts it. Then it bites or jumps out.", maps(0x1A4, 0x1A5, 0x1A7), RUINS, sets(90), 32),
    Piece("Maduu", "Maduu", "Una armadura con un fantasma dentro. Cura a otros enemigos.",
        "A suit of armour with a ghost in it. It heals other enemies.", maps(0x1B8, 0x1C1, 0x1C4), RUINS, sets(71), 29),
    Piece("Murciélago", "Bat", "Aletea sin rumbo hasta que decide cazar.",
        "It flutters about until it decides to hunt.", maps(0x191, 0x193, 0x194), "400:0:0:24:20", sets(104), 37),
    Piece("Mago de fuego", "Flame mage", "Lanza llamas, y se tumba cuando lo golpean.",
        "He throws flames, and lies down when he is hit.", maps(0x196, 0x199, 0x19A), "400:0:0:24:20", sets(146), 81),
    Piece("Esqueleto", "Skeleton", "Lanza huesos. Hay alguno que parece solo un montón de ellos.",
        "It throws bones. Now and then one seems no more than a heap of them.", maps(0x1D9, 0x1DA, 0x1DC), HAUNTED, sets(95), 33),
    Piece("Esqueleto de sangre", "Blood skeleton", "Si sobrevive a un golpe se deshace, y luego vuelve a montarse.",
        "It falls apart at a hit that it survives, then comes together again.", maps(0x1DC, 0x1DE), HAUNTED, sets(97), 34),
    Piece("Chakra", "Chakra", "Una araña que se lanza sobre ti. Algunas cuelgan del techo.",
        "A spider that lunges at you. Some hang from the ceiling.", maps(0x1D9, 0x1DA, 0x1DC), HAUNTED, sets(99), 35),
    Piece("Caballero de la maza", "Flail knight", "Lanza su bola con cadena a quien tiene en línea.",
        "He throws his ball and chain at whoever is in line.", maps(0x1D8, 0x1E3, 0x1F0), HAUNTED, sets(107), 38),
    Piece("Caballero del escudo", "Shield knight", "Tras un golpe da un paso atrás y se cubre.",
        "After a hit he steps back and hides behind his shield.", maps(0x1DD, 0x1EF, 0x1F2), HAUNTED, sets(108), 39),
    Piece("El Vigilante", "The Watcher", "Una dama que se esconde entre muchas. Hay que dar con la verdadera tres veces.",
        "A lady hidden among many. The real one must be found three times.", maps(0x1EC, 0x276), HAUNTED, sets(129), 56),
    Piece("Bloody Mary", "Bloody Mary", "Jefa. Lanza su cetro, aparece en cinco sitios y se oculta tras un triángulo mágico.",
        "Boss. She throws her sceptre, appears in five places and hides behind a magic triangle.", maps(0x277), HAUNTED, sets(159), 67),
    Piece("Basilisco", "Basilisk", "Un lagarto grande que muerde y aprieta a su presa.",
        "A large lizard that bites and squeezes its prey.", maps(0x1A7, 0x20C), "521:0:16:24:20", sets(61), 13),
    Piece("Pez de los lagos", "Lake fish", "Se lanza como una flecha o escupe una burbuja.",
        "It darts at you or spits a bubble.", maps(0x21E, 0x21F), "540:8:4:24:20", sets(131), 57),
    Piece("Pupila", "Pupila", "Un ojo con tentáculos. Se abre cuando dejas de mirarlo.",
        "An eye on tentacles. It opens when you look away.", maps(0x23D, 0x23F, 0x240), LAKE, sets(111), 46),
    Piece("Serpiente de agua", "Water serpent", "Nada sin ser vista y salta con todo su cuerpo.",
        "It swims unseen and leaps with its whole body.", maps(0x23A, 0x23D, 0x247), LAKE, sets(113), 48),
    Piece("Babosa", "Slime", "Si la golpeas se parte en cuatro.", "Hit it and it splits into four.", maps(0x23C, 0x23E, 0x243), LAKE, sets(115), 49),
    Piece("Hitoderon", "Hitoderon", "Jefe. Estrellas de mar que atacan mientras tú vas sobre un monstruo.",
        "Boss. Starfish that attack while you stand on a monster.", maps(0x24C), LAKE, sets(161), 68),
    Piece("Soldado artillero", "Gun soldier", "Vuela con su mochila, apunta y dispara en línea.",
        "He flies with his pack, aims and shoots along the line.", maps(0x22C, 0x22D), LAB, sets(120), 54),
    Piece("Máquina de guerra", "War machine", "Jefe. Un trípode armado. Solo los pies se pueden golpear.",
        "Boss. An armed tripod. Only its feet can be hit.", maps(0x231), LAB, sets(162), 69, 9),
    Piece("Lobber", "Lobber", "Un ladrón: su salto te quita gemas.", "A thief: its jump takes your gems.", maps(0x24F), LAB, sets(118), 53),
    Piece("Soldado de fuego", "Flame soldier", "Lanza ocho llamas a la vez.", "He throws eight flames at once.", maps(0x250), LAB, sets(117), 52),
    Piece("Bola de seguridad", "Security ball", "Despierta cuando te acercas y da la alarma.",
        "It wakes up when you come near and raises the alarm.", maps(0x253, 0x254, 0x28D), LAB, sets(133), 58),
    Piece("Robot", "Robot", "Se abalanza de frente y deja su imagen por el camino.",
        "It rushes forward and leaves its image on the way.", maps(0x228, 0x22E, 0x262), LAB, sets(139), 75),
    Piece("Soldado bombardero", "Bomb soldier", "Sus bombas caen en arco.", "His bombs fall in an arc.", maps(0x25D, 0x260, 0x268), LAB, sets(126), 79),
    Piece("Gigante acorazado", "Armoured giant", "Suelta una onda si te tiene en línea, y responde al instante a cada golpe.",
        "A shock wave if you are in line, and an answer to every hit.", maps(0x255, 0x264, 0x267), LAB, sets(142), 80),
    Piece("Gumin", "Gumin", "El espíritu del bosque. Cuando muere se parte en cuatro.",
        "The spirit of the forest. It splits into four when it dies.", maps(0x2D2), JUNGLE, sets(130), 86),
    Piece("Gaia Oscura", "Dark Gaia", "La sombra del mundo. Es quien puso a Ark en su camino.",
        "The shadow of the world. It is who set Ark on his way.", maps(0x280, 0x281), "640:0:0:16:13", sets(163), 64),
)

private val PLACE_PIECES = listOf(
    Piece("Krista", "Crysta", "El pueblo de Ark, en el interior de la Tierra. Nadie sabe que hay algo más fuera.",
        "Ark's village, inside the Earth. Nobody there knows that there is anything outside.", maps(0x0A), "10:4:0:48:40"),
    Piece("El inframundo", "The underworld", "Cristal y lava alrededor de Krista, y cinco torres que guardan los continentes.",
        "Crystal and lava around Crysta, and five towers that keep the continents.", maps(0x100, 0x101), "70:0:0:32:27"),
    Piece("Las torres", "The towers", "En cada una hay una prueba. Al superarla, un continente vuelve a la superficie.",
        "There is a trial in each. Pass it and a continent returns to the surface.", maps(0x101), "257:0:0:16:13"),
    Piece("Siemviva", "Evegreen", "El primer bosque. Aquí hablan las plantas.", "The first forest. Here the plants talk.", maps(0x47, 0x48), "71:14:4:48:40"),
    Piece("Cueva del árbol de Ra", "Cave of the Ra tree", "Las raíces del gran árbol. Unos parásitos lo están matando.",
        "The roots of the great tree. Parasites are killing it.", maps(0x12C), "300:0:0:16:13"),
    Piece("Grecliff", "Grecliff", "Riscos y cuevas donde ya no sopla el viento.", "Cliffs and caves where the wind no longer blows.", maps(0x147, 0x145), "327:58:0:38:32"),
    Piece("Santuario", "Sanctuar", "Donde los pájaros aprenden a volar.", "Where the birds learn to fly.", maps(0x4C), "76:8:14:40:33"),
    Piece("El nido del rey", "Kingnest", "Las aves más orgullosas viven en lo más alto.", "The proudest birds live at the very top.", maps(0x4D), "77:8:8:40:33"),
    Piece("Safarium", "Safarium", "La sabana, con monos, rinocerontes y una leonera.", "The savanna, with monkeys, rhinos and a den of lions.", maps(0x53), "83:0:4:32:27"),
    Piece("Zue", "Zue", "Selva cerrada y calurosa. Hay altares escondidos.", "Thick, hot jungle, with altars hidden in it.", maps(0x15E), "350:8:8:48:40"),
    Piece("Eklemata", "Eklemata", "Nieve, lobos y un yeti. Al otro lado esperan los hombres.",
        "Snow, wolves and a yeti. Beyond it, people wait.", maps(0x172), "370:18:0:38:32"),
    Piece("Lhasa", "Lhasa", "Un templo en la montaña nevada. Aquí despierta Ark entre los hombres.",
        "A temple on the snowy mountain. Here Ark wakes among people.", maps(0x79), "121:0:2:32:27"),
    Piece("Campamento nómada", "Nomads' camp", "Tiendas al borde del desierto de Gobi.", "Tents at the edge of the Gobi desert.", maps(0x88), "136:0:2:32:27"),
    Piece("Luran", "Louran", "Un pueblo alegre de día. Conviene no fiarse.", "A cheerful town by day. Do not trust it.", maps(0x61), "97:0:10:32:27"),
    Piece("Ruinas de Luran", "Ruins of Louran", "Lo que queda de Luran cuando se deshace el espejismo.",
        "What is left of Louran when the mirage is gone.", maps(0x1A4, 0x1A5, 0x1A6), "420:0:0:16:13"),
    Piece("La caravana", "The caravan", "Mercaderes y camellos junto a un oasis.", "Merchants and camels beside an oasis.", maps(0x90), "144:0:2:32:27"),
    Piece("Loira", "Loire", "Un pueblo que crece y elige a quien lo gobierna.", "A town that grows and chooses who rules it.", maps(0xBE, 0xD3, 0xF0), "190:0:0:48:40"),
    Piece("Castillo de Loira", "Loire castle", "Guardias, pasillos y un rey con un secreto.", "Guards, halls and a king with a secret.", maps(0x9C), "156:16:0:19:16"),
    Piece("Norfesta", "Norfest", "Un bosque oscuro que protege el camino a Storkolm.", "A dark forest that guards the way to Storkolm.", maps(0x190, 0x1A2), "400:0:4:32:27"),
    Piece("Castillo de Sylvain", "Sylvain Castle", "Los vivos lo dejaron hace mucho. Los demás, no.", "The living left long ago. The others did not.", maps(0x1D6, 0x1D7), "471:8:20:48:40"),
    Piece("Litz", "Litz", "Puerto de marineros. De aquí sale el barco hacia el nuevo mundo.", "A port of sailors. The ship to the new world sails from here.", maps(0x38E), "910:4:0:32:27"),
    Piece("Liberita", "Freedom", "La ciudad del nuevo mundo, llena de inventores.", "The city of the new world, full of inventors.", maps(0x34B), "843:0:14:32:27"),
    Piece("Nirlago", "Nirlake", "Campos de maíz, un lago y un hombre que quiere volar.", "Corn fields, a lake and a man who wants to fly.", maps(0x3AE), "942:4:2:44:37"),
    Piece("Liotto", "Liotto", "Fiesta, fútbol y fuentes al sol.", "Parties, football and fountains in the sun.", maps(0x3BC), "956:2:8:44:37"),
    Piece("Penginea", "Penginea", "Un pueblo de iglús en el hielo del sur.", "A village of igloos on the southern ice.", maps(0x95), "149:0:4:32:27"),
    Piece("El Cañón", "The Canyon", "Una pared altísima. Un cachorro la sube solo.", "A very high wall. A cub climbs it alone.", maps(0x212, 0x213), "530:0:28:16:13"),
    Piece("Airsrock", "Airsrock", "Una gran roca roja en medio de la nada.", "A great red rock in the middle of nowhere.", maps(0x209), "521:0:16:32:27"),
    Piece("Dryvale", "Dryvale", "Calaveras en la arena, cinco altares y una tumba que espera.", "Skulls in the sand, five altars and a grave that waits.", maps(0x205), "517:0:12:32:27"),
    Piece("Torre de la Sirena", "Mermaid Tower", "Se alza en los Grandes Lagos, y alguien canta dentro.", "It stands in the Great Lakes, and somebody sings inside.", maps(0x21C), "540:0:4:48:40"),
    Piece("Yamei", "Yunkou", "Farolillos rojos, medicinas y un castillo en la bruma.", "Red lanterns, medicines and a castle in the mist.", maps(0x3C8), "968:0:0:32:27"),
    Piece("Castillo del Dragón", "Dragoon Castle", "La fortaleza de Wong: guardias, trampas y un foso.", "Wong's fortress: guards, traps and a pit.", maps(0x41E, 0x41F), "1054:8:8:48:40"),
    Piece("Neotokio", "Neotokio", "La ciudad más moderna del mundo, a punto de cambiar para siempre.", "The most modern city in the world, about to change for ever.", maps(0x3D8), "984:8:6:48:40"),
    Piece("Costasol", "Suncoast", "Palmeras, un zoo y mucha gente de vacaciones.", "Palm trees, a zoo and many people on holiday.", maps(0x3EC, 0x3FA), "1004:10:2:48:40"),
    Piece("Mu", "Mu", "Un pedazo de playa del continente perdido.", "A stretch of beach of the lost continent.", maps(0x2BC), "700:0:2:32:27"),
    Piece("Astárica", "Astarica", "Aquí se guarda lo que recuerdan las estrellas.", "Here is kept what the stars remember.", maps(0x125, 0x27D), "293:0:2:16:13"),
    Piece("Devota", "Mosque", "Una ciudad blanca que espera a su profeta.", "A white city that waits for its prophet.", maps(0x40C), "1036:14:0:38:32"),
    Piece("Laboratorio de Berruga", "Beruga's lab", "Bajo el hielo, máquinas que llevan siglos encendidas.", "Under the ice, machines that have run for centuries.", maps(0x226, 0x227), "550:0:2:16:13"),
    Piece("Torre laboratorio", "Lab Tower", "Robots, rayos y cámaras en cada pasillo.", "Robots, lasers and cameras in every corridor.", maps(0x258, 0x253), "600:8:8:48:40"),
    Piece("La nave de Berruga", "Beruga's airship", "Una fortaleza que vuela con la muerte a bordo.", "A fortress that flies with death on board.", maps(0x28C, 0x292), "652:26:0:38:32"),
    Piece("El pasillo del sol", "The sun corridor", "El último camino.", "The last road.", maps(0x282), "642:0:20:16:13"),
)

private val REAL_PIECES = listOf(
    Piece("Lhasa", "Lhasa", "Existe de verdad: es la capital del Tíbet, a unos 3650 metros de altura. Su palacio, el Potala, se levantó en el siglo 17 sobre una colina.",
        "It is real: the capital of Tibet, some 3650 metres high. Its palace, the Potala, was built on a hill in the 17th century.", maps(0x79), "121:0:2:32:27", plate = "lhasa"),
    Piece("Los castillos del Loira", "The castles of the Loire", "El valle del Loira, en Francia, está lleno de castillos. El de Chambord se empezó en 1519.",
        "The valley of the Loire, in France, is full of castles. Chambord was begun in 1519.", maps(0x9C, 0xBE), "156:16:0:19:16", plate = "loire"),
    Piece("El yeti", "The yeti", "Una leyenda del Himalaya: un ser enorme y peludo que vive en la nieve. Nadie ha podido probar que exista.",
        "A legend of the Himalayas: a huge hairy being that lives in the snow. Nobody has ever proved it real.", maps(0x189), "370:18:0:38:32", plate = "yeti"),
    Piece("El Gobi y la seda", "The Gobi and silk", "Por el Gobi y el Taklamakán pasaba la Ruta de la Seda. Durante siglos unió China con el Mediterráneo a paso de camello.",
        "The Silk Road went by the Gobi and the Taklamakan. For centuries it joined China to the Mediterranean at the pace of a camel.", maps(0x88, 0x90, 0x206, 0x207), "144:0:2:32:27", plate = "silk"),
    Piece("Henri Matisse", "Henri Matisse", "El Matis de Loira recuerda a este pintor francés (1869 - 1954), famoso por sus colores puros y sus recortes de papel.",
        "Matis of Loire calls to mind this French painter (1869 - 1954), known for his pure colours and his paper cut-outs.", maps(0xCC, 0xD5), "190:0:0:48:40", plate = "matisse"),
    Piece("Los vaqueros", "Blue jeans", "En 1873 Jacob Davis y Levi Strauss patentaron en Estados Unidos el pantalón con remaches. En inglés se llaman jeans, como el Jean de Loira.",
        "In 1873 Jacob Davis and Levi Strauss patented trousers with rivets in the United States. We call them jeans, like Jean of Loire.", maps(0xDF, 0x323), "190:0:0:48:40", plate = "jeans"),
    Piece("Cristóbal Colón", "Christopher Columbus", "Salió de Palos en agosto de 1492 con tres barcos. El 12 de octubre llegó a una isla de las Bahamas creyendo que era Asia.",
        "He left Palos in August 1492 with three ships. On 12 October he reached an island of the Bahamas and took it for Asia.", maps(0x396), "910:4:0:32:27", plate = "columbus"),
    Piece("La lata de conservas", "Tinned food", "En 1810 Nicolas Appert publicó cómo conservar comida cerrada y hervida. Ese mismo año Peter Durand patentó la lata.",
        "In 1810 Nicolas Appert published how to keep food by sealing and boiling it. That same year Peter Durand patented the tin.", maps(0x3A2, 0x354), "910:4:0:32:27", plate = "tin"),
    Piece("Thomas Edison", "Thomas Edison", "El Eddy de Liberita es él. En 1879 consiguió una bombilla que duraba muchas horas encendida.",
        "He is the Eddy of Freedom. In 1879 he made a light bulb that stayed lit for many hours.", maps(0x34C, 0x357), "843:0:14:32:27", plate = "edison"),
    Piece("Alexander Graham Bell", "Alexander Graham Bell", "Patentó el teléfono en 1876. Las primeras palabras fueron para su ayudante: \"Señor Watson, venga\".",
        "He patented the telephone in 1876. The first words were for his assistant: \"Mr. Watson, come here\".", maps(0x34D, 0x359), "843:0:14:32:27", plate = "bell"),
    Piece("Los hermanos Wright", "The Wright brothers", "Volaron por primera vez el 17 de diciembre de 1903. El primer vuelo duró 12 segundos y 36 metros.",
        "They first flew on 17 December 1903. The first flight lasted 12 seconds and 36 metres.", maps(0x3B9, 0x3AE), "942:4:2:44:37", plate = "wright"),
    Piece("Los pingüinos", "Penguins", "Son aves que nadan en vez de volar. El pingüino emperador cría en pleno invierno de la Antártida.",
        "They are birds that swim instead of flying. The emperor penguin breeds in the depth of the Antarctic winter.", maps(0x95), "149:0:4:32:27", plate = "penguins"),
    Piece("El Gran Cañón", "The Grand Canyon", "El río Colorado lo ha excavado durante millones de años. Tiene más de 1800 metros de hondo en algunos puntos.",
        "The Colorado river has cut it over millions of years. In places it is more than 1800 metres deep.", maps(0x212), "530:0:28:16:13", plate = "canyon"),
    Piece("Uluru", "Uluru", "Airsrock es Ayers Rock, en Australia. Su nombre es Uluru, mide 348 metros de alto y es sagrada para los anangu.",
        "Airsrock is Ayers Rock, in Australia. Its name is Uluru, it is 348 metres high and sacred to the Anangu.", maps(0x209), "521:0:16:32:27", plate = "uluru"),
    Piece("El Sahara", "The Sahara", "El mayor desierto cálido del mundo, casi tan grande como China. Hace unos miles de años fue verde.",
        "The largest hot desert in the world, nearly as big as China. A few thousand years ago it was green.", maps(0x27A), "517:0:12:32:27", plate = "sahara"),
    Piece("El continente de Mu", "The continent of Mu", "Un continente hundido que nunca existió. La idea nació en el siglo 19 de una mala lectura de textos mayas.",
        "A sunken continent that never was. The idea was born in the 19th century from Maya texts read wrongly.", maps(0x2BC), "700:0:2:32:27", plate = "mu"),
    Piece("Bloody Mary", "Bloody Mary", "Se dice que aparece en el espejo si se la llama tres veces. El apodo fue de María I de Inglaterra, reina de 1553 a 1558.",
        "They say that she appears in the mirror if she is called three times. The nickname was that of Mary I, queen from 1553 to 1558.", maps(0x277), "471:8:20:48:40", plate = "mary"),
    Piece("Tokio", "Tokyo", "Hasta 1868 se llamó Edo. Es hoy la capital de Japón y una de las ciudades más pobladas del mundo.",
        "It was called Edo until 1868. Today it is the capital of Japan and one of the most populous cities in the world.", maps(0x3D8), "984:8:6:48:40", plate = "tokyo"),
)

/** About the game itself. Where each thing comes from: docs/ASI-SE-HIZO.md. */
private val STORY_PIECES = listOf(
    Piece("Cielo y tierra", "Heaven and earth", "En Japón salió el 20 de octubre de 1995 y se llama Tenchi Sozo: la creación del cielo y la tierra. Terranigma junta \"terra\" y \"enigma\".",
        "In Japan it came out on 20 October 1995 as Tenchi Sozo: the creation of heaven and earth. Terranigma joins \"terra\" and \"enigma\".", maps(), "71:14:4:48:40"),
    Piece("Quintet", "Quintet", "Un estudio pequeño con una obsesión: devolver la vida al mundo. Ya lo hizo en Soul Blazer e Illusion of Time. Este es el tercero, y muchos los ven como una trilogía.",
        "A small studio with one obsession: to bring the world back to life. It had done so in Soul Blazer and Illusion of Time. This is the third, and many see a trilogy.", maps(), "984:0:47:17:14"),
    Piece("El dibujante", "The artist", "Los personajes son de Kamui Fujiwara, autor de manga. El director, Tomoyoshi Miyazaki, no es familia del de las películas de Totoro.",
        "The characters are by Kamui Fujiwara, a manga artist. The director is Tomoyoshi Miyazaki: not the one of the Totoro films.", maps(), "10:4:0:48:40"),
    Piece("La música", "The music", "Es de Miyoko Takaoka y Masanori Hikichi. El disco salió en Japón cinco días después que el juego. Lo tienes entero en el reproductor.",
        "It is by Miyoko Takaoka and Masanori Hikichi. The record came out in Japan five days after the game. You have it all in the music player.", maps(), "956:2:8:44:37"),
    Piece("El que no llegó a América", "The one America missed", "Nintendo lo trajo a Europa en diciembre de 1996, y también en español. En América no salió: la oficina de Enix allí ya había cerrado.",
        "Nintendo brought it to Europe in December 1996, in several languages. America never got it: the office of Enix there had already closed.", maps(), "843:0:14:32:27"),
    Piece("Un mundo en 4 megas", "A world in 4 megabytes", "El cartucho español ocupa 4 MB: mapas, monstruos, música y toda la historia. Una sola foto del móvil suele ocupar más o menos lo mismo.",
        "The whole cartridge is 4 MB: maps, monsters, music and all the story. One photo of a telephone often takes about as much.", maps(), "70:0:0:32:27"),
    Piece("El mapa es el nuestro", "The map is ours", "Mira bien el mundo de arriba: son los continentes de verdad. Por eso el Sahara o Australia están donde te los esperas.",
        "Look well at the world above: the continents are the real ones. That is why the Sahara or Australia are where you expect them.", maps(0x47, 0x48), "76:8:14:40:33"),
    Piece("Naomi o Elle", "Elle or Naomi", "La amiga de Ark se llama Naomi en español y Elle en inglés. También cambian los pueblos: Liberita es Freedom, y Costasol, Suncoast.",
        "Ark's friend is Elle in English and Naomi in Spanish. Towns change too: Freedom is Liberita, and Suncoast, Costasol.", maps(0x0F, 0x100), "10:4:0:48:40"),
    Piece("Un voto decide", "One vote decides", "En las elecciones de Loira gana siempre quien tú votas, y siempre por 25 a 24. Nunca un voto valió tanto.",
        "In the election of Loire whoever you vote for always wins, and always by 25 to 24. Never was a vote worth so much.", maps(0xD3, 0xF0), "190:0:0:48:40"),
    Piece("Los autores, en casa", "The makers at home", "En Neotokio hay una oficina de Quintet, y dentro están los autores. Se ríen de sí mismos: hay quien dice que no salen ni para ducharse.",
        "There is an office of Quintet in Neotokio, with the makers in it. They laugh at themselves: some say they never leave, not even for a shower.", maps(0x3D8), "984:0:47:17:14"),
    Piece("El neón de Enix", "The neon of Enix", "De noche, en Yamei, brilla un letrero morado: ENIX. Era la editora del juego, y se puso su propio anuncio.",
        "At night, in Yunkou, there shines a purple sign: ENIX. It was the publisher, with an advert of its own.", maps(0x3C8), "968:0:16:32:27"),
    Piece("El dado trucado", "The loaded die", "Cada golpe debía variar un poco. Por una sola orden equivocada en el programa, varía el doble. Y así se quedó.",
        "Every blow was meant to vary a little. One wrong instruction in the program makes it vary twice as much. And so it stayed.", maps(0x101), "257:0:0:16:13"),
    Piece("El mando secreto", "The secret pad", "En el programa queda una ayuda de los autores: con un segundo mando, vida llena y a través de las paredes. En el juego no se puede encender.",
        "A help for the makers is still in the program: with a second pad, full life and through the walls. In the game it is off.", maps(0x101), "600:8:8:48:40"),
    Piece("Escenas perdidas", "Lost scenes", "En el cartucho duermen unas treinta escenas que nadie ve: un guardia de más, otro encuentro con Meilin, un muro de hielo en Grecliff.",
        "Some thirty scenes sleep in the cartridge and nobody sees them: one more guard, another meeting with Meilin, a wall of ice in Grecliff.", maps(0x88), "471:8:20:48:40"),
    Piece("Nadie lo olvida", "Nobody forgets", "En 2021 hubo una petición para que volviera, y la apoyaron el dibujante y la compositora. Veinticinco años después seguían queriéndolo.",
        "In 2021 there was a petition to bring it back, and the artist and the composer stood by it. Twenty-five years on, they loved it still.", maps(), "144:0:2:32:27"),
    Piece("La vuelta", "The return", "Su regreso oficial se anunció para enero de 2027, y con él su estreno en América. Treinta y un años tarde, pero llega.",
        "Its official return was announced for January 2027, and with it, its first time in America. Thirty-one years late, but it comes.", maps(), "942:4:2:44:37"),
)
