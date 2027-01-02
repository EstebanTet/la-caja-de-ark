# Notas

## Piezas

- `app/src/main/cpp/emu.cpp`: el emulador. Hilo del juego, sonido, imagen, estados, retroceso. Lo que Kotlin le pide está en `Core.kt`.
- `ark_rom.h`: lee la ROM (textos, letras, iconos, salas de la Caja, pergamino). `Tables` tiene las direcciones de cada idioma.
- `ark_game.h`: lee la memoria del juego. Es igual en los dos idiomas.
- `ark_hands.h`: lo que el menú hace en el juego. Usar un objeto es ponerlo en X y pulsar X; lanzar una magia, arrancar el mismo guion que la caja del juego.
- `ark_panel.h`: las dos cosas anteriores, en líneas de texto y dibujos con nombre.
- `Art.kt` pinta con esos dibujos; `PanelView.kt` es el menú (abajo o sobre el juego), `MenuView.kt` las listas y los marcos, `TouchPad.kt` el mando de la pantalla (`PadLook`: lo que se elige de él; la cruceta es un círculo fijo, con 54° para cada flecha y 36° para cada diagonal), `GameActivity.kt` lo demás.

Todo se mide en puntos del juego: 310 × 270 abajo (cuatro píxeles de la Thor cada uno) y 270 de alto arriba.

## El menú

Es la Caja por dentro: `Art.lining` (terciopelo), `cell` (huecos), `plate` (latón), `corner`, `compass` y `fitting`, con las piezas de `assets/ark/caja`. El arte de los iconos de las pestañas sale de los objetos redibujados; el mapa y el cofre son propios, con la misma técnica.
Al lado del mapa solo va lo que es del mapa: brújula, Zona y Mundo, cofres y el siguiente paso (se apaga en Trucos: «Pistas en el mapa»). En una pantalla alta todo eso, y el pergamino de cada objeto, va debajo.
La brújula señala el sitio del paso de la Guía desde Ark, o desde la entrada del lugar donde está; si es ahí mismo, o no hay pistas, el norte.
Select es siempre el del juego: abre su propia Caja, como enseña Yomi. El nuestro es con Start, que lo lleva a la pantalla principal (`raise`), con el juego parado en la de abajo (`StillView`, una copia de la ventana con `PixelCopy`); solo es el del juego, la pausa, antes de empezar, dentro de su propia caja y en la versión original, donde L2 abre el nuestro. Las cosas a mano (`Hand`) van con L2 y R2, `Button.PREVIOUS` y `NEXT`: R1 es cubrirse. Mientras está abierto el juego espera; al usar algo se cierra, para que se vea.
Rocas Mágicas: las que quedan, en `$07ED` (BCD, hasta 999). Las 73 que hay por los mapas son del guion `$84DD63` (`$84DD38` en inglés), y cada una enciende su bandera desde la `$900`.
Cómo se mezclan las capas de cada mapa: el segundo byte de la lista de quién hay (6 bits) lleva a `$99:C2D4` (`$99:C2AE`), con los registros `$212C`, `$212D`, `$2130` y `$2131`. En vivo, en `$0468`.
Cada magia tiene su sitio fijo en la bolsa (tabla en CD:9790) y no van en orden: siempre se busca por número.

## Mundo en HD

Solo se enciende en el mapa del mundo (Mode 7) y en las escenas con pintura, y baja solo si la máquina no llega. En lo demás ayuda el aumento.

## La luz y el aumento

`app/src/main/cpp/light/`, en GLES 3.0. Son dos formas de la opción «Imagen»: `@light` (HD-2D) y `@big` (solo aumento).

- Las copias de `wide/` ponen en el byte alto de cada punto qué se ve ahí: fondo, personaje, telón o texto (`wide.h`). De eso salen las sombras y que los textos no se iluminen.
- `net.h` es una red pequeña (cuatro capas de 3×3): mira cada punto y sus vecinos y decide sus 16 puntos. Solo lleva números. La hacen `tools/taller/red/maestro.py` y `entrena.py`, con recortes de la ROM que no van en el repositorio.
- Orden: red, luz (`scene.h` dice dónde hay sombra, si es de día y si es al aire libre), brillo, y los textos encima. Hubo un desenfoque de lejanía, como de maqueta; se quitó porque emborronaba.
- Si la consola tarda más de 17 ms seis veces seguidas, primero se quita la luz y luego el aumento (`tooMuch`).
- `enlarge.h` es la misma red en el procesador, para los dibujos del menú: basta pedir `x4:<nombre>` o `x2:<nombre>`. Con `x8:` y `x16:` sigue `crisp`: cada punto toma el color en que más coinciden los de alrededor, sin mezclarlos. Es para lo que se ve muy grande: Android, al estirar, difumina.
- `kChoice` (en `enlarge.h`, y el mismo número en `shaders.h`) dice cuánto gana el mejor de los puntos que la red propone. Con 1 los bordes salen blandos.
- Las letras y los números del panel y los menús tampoco pasan por la red: `Pen.kt` sigue el contorno de cada uno y lo traza con rectas y curvas.
- `Art.dress` escribe el panel y los menús con otra letra; de serie, Krista. Se mide contra la del juego y nunca ocupa más ancho, porque cada sitio está hecho para ella.
- El logotipo (`Rom::logo`) no pasa por la red, que ahí no distingue letras: `ark_logo.h` separa cada punto en nada, gris, azul y blanco, y redondea cada parte.
- El globo de la portada usa los 4096×4096 puntos de cada mundo, en tiras y con 16 bits por punto (los colores del juego caben justos). El puntillado del mar abierto se alisa, porque al girar hacía aguas.
- Qué es una luz lo dice la forma del dibujo, no el color: `ark_lamps.inc` guarda la huella de los bloques de 16×16 que son llamas, lámparas, cosas que brillan solas y ventanas. Lo hace `tools/taller/lamparas.cpp` con la lista `lamparas.txt`, y vale igual para las dos ROM. En cada imagen `Lamps::near` busca los que se ven, y solo ellos tienen halo.
- La luz de cada lámpara en el suelo y las sombras que echa se calculan en pequeño (`kPools`); las ventanas se proyectan en el suelo de día.
- `tools/taller/luz.cpp` lo dibuja todo en el ordenador, sin consola.
- `Pace` (`light/pace.h`) quita cosas (los pasos intermedios, luego la luz) solo si se pierde más de una imagen de cada cinco durante diez segundos. Medir lo que tarda una no vale: una GPU que va sobrada baja su reloj y tarda más. Los pasos intermedios vuelven tras quince segundos sin pérdidas (y si se repite, cada vez más tarde): lo que se pierde al arrancar, leyendo láminas, no dice nada del resto.
- **Las salas de la Caja** (`0x97C & 0x8000`; el mapa de `0x47E` sigue siendo el de fuera): `mundo/caja.webp`, las cuatro en 2048 x 2048, es un lugar más, `Redrawn::kBox`. Las cosas son fondo, cuatro cuadros seguidos: `shelves()` las quita si `light/things.h` las conoce, por el dibujo y sus colores (el mercader oscurece lo que no se puede pagar), y se ponen con las de `gente/objetos.webp`, la última lámina.
- **Carga rápida**: pregunta antes de volver, con la imagen, el lugar y la fecha. El nombre del lugar se guarda al lado de la partida (`.place`; `*` es el mundo).
- **Rebobinar**: `light/tape.h` pinta la cinta encima de todo mientras `g_rewind`; se ve en el ordenador con `tools/taller/cinta.cpp`. La banda negra que cruzaba era de bsnes: al cambiar de tamaño borraba los bordes con el ancho sin los lados (`wide/ppu.cpp`, `refresh`).
- **El mostrador del mercader**: lo que vende va en el mismo cuadro (`0x6A`) que lo que Ark levanta; `sell()` da el por, el igual y la moneda, y `ark_price.h` los dibuja. Lo levantado del suelo se recorta del propio lugar repintado (`light/carried.h`). A la izquierda el juego le da la vuelta a lo que lleva: `Carried::flip`.

## Ark redibujado

`assets/heroe/` lleva sus 641 dibujos (cuatro puntos por cada uno del juego) y `ark.bin`, que dice a qué paso del cartucho
corresponde cada uno. `light/figures.h` reconoce el paso por los sprites de la imagen: tamaños, sitios y dibujo de cada pieza.
`wide/` no lo pinta entonces, y apunta punto por punto qué tiene delante, qué luz le cae y qué habría pintado la consola, por si
hay que devolverlo. `light/guise.h` lo junta y el programa `kGuise` lo pinta con los colores del momento: golpes, noche, fundidos.
Si sus colores son otros del todo, o el filtro no es HD-2D, se ve el del juego. Uno mismo se compara: quitarlo y devolverlo tiene
que dar la imagen de la consola, punto por punto.

Los números y rótulos de encima de la escena (vida, nivel) se quitan igual y los escribe `ark_count.h` con la letra elegida. También los de los golpes, que son sprites (casillas 0x40-0x49): su color es el 14 de su paleta.

El nombre del sitio al llegar son también sprites, uno por letra (casillas 0xB0-0xBE, paleta 2, prioridad 3; el juego no pasa de ocho letras). `ark_caption.h` los dibuja por el mismo camino que los golpes: cada letra cae como en el juego, pero acaba donde la pide su palabra, y para eso mira el nombre entero en $10806.

### Los demás

`assets/gente/` lleva a la gente y los animales: 1304 dibujos en láminas de 2048 y `gente.bin`, que dice a qué paso de qué actor
corresponde cada uno. Del cartucho no hay nada: piezas, dibujos y colores se leen de él al abrirlo (`light/crowd.h`, 8 actores por cuadro).
Los enemigos grandes van en `monstruos-N.webp` (397 dibujos, de 12 láminas: `tools/taller/monstruos.py`). Cada hoja se abre la primera vez que sale alguien de ella (`Village::openFor`); hasta entonces, unas centésimas, se ve como en la consola.
Reconoce a cada uno por el dibujo de sus sprites, aunque una parte quede fuera de la imagen. Si dos solo se distinguen por la ropa
(55 parejas de actores), decide por los colores que hay puestos; si el dibujo se pintó con otros, `kGuise` lo cambia de color.
`ark_wide::heroes[0]` es Ark y el resto van detrás en `heroes[1..]`. `crowding()` en `ark_test.cpp` prueba los pasos en los dos idiomas.

## Escenarios redibujados

`light/redrawn.h` cambia el fondo del juego por lo pintado a mano: 26.000 bloques de 16x16 puntos (64x64 ya pintados), todos
los de todos los lugares, en `assets/mundo/NNN.webp` (16x16 bloques cada uno). Del cartucho solo se guarda en `lugares.bin` un
número por bloque y, de cada lugar, con qué miradas lo enseña el juego (una capa o las dos), qué colores giran y qué bloques
más necesita para lo que se mueve. Al entrar, `light/painter.h` lee en otro hilo los archivos que hagan falta (cuatro de media)
y junta los bloques del lugar en una sola textura de 2048. En cada imagen se compara lo que se ve con el mapa del cartucho y solo
se cambia lo que es igual; lo que el juego suma (rayos, noche, fundidos) se suma también. Lo que está detrás de todo es
transparente: ahí se ve el cielo o la lluvia que el juego mueve aparte. Al moverse la cámara, la imagen es la de un momento
antes: se compara con las dos posiciones y vale la que casa. Con una tormenta de arena por encima ningún punto es igual: entonces
se mira si los dos dibujos suben y bajan a la vez (`misty`), y bloque a bloque si la media es la misma.

El juego dibuja con las paletas de los hechizos a mucha gente. `wide/line.cpp` solo marca como hechizo (y por tanto brilla) lo que se mezcla de
verdad con lo de detrás; y a quien se ve a través de la arena, como gente.

Qué bloque hay en cada sitio lo dice la memoria del juego (`$A000` y `$E000`, nueve bits de cada palabra): `light/living.h` lo sigue, y así un cofre
que se abre (el bloque F0 pasa a F1, o a F9 si era otra cosa) cambia también. El abierto lo hace `cofre_abierto.py` con las piezas del cerrado.

Los bloques se hacen en `tools/taller/lugares/` a partir de las láminas pintadas: cada lugar se cubre por baldosas de 8x8 con los
trozos pintados más grandes que casen, girados o en otros colores (`mosaic.h`, `tint.h`, `hornea.cpp`); lo que nadie pintó se hace
con pinceladas de lo que se le parece (`pinta.py`, `remata.py`); detrás de cada objeto va el mismo suelo que al lado
(`fondo.py`); los cantos se cosen con los de sus vecinos (`cose.py`), la oscuridad queda limpia (`negro.py`), y
`empaca.py` lo deja en archivos. `todo.sh` es el orden. `luz.cpp` lo enseña en el ordenador con `ARK_LAMINAS`.

Ark se cambiará cuando estén todos sus dibujos: mezclar dos estilos en sus pasos se nota.

## Movimiento fluido

`ark_wide::follow` apunta en cada imagen cuánto se han movido los fondos y cada personaje: casando sus piezas con las de antes o, si ha cambiado de postura, por la posición que guarda el juego (`$1000`, 64 bytes cada uno). Entre dos imágenes,
la pantalla dibuja el momento que toca. Llega como mucho una imagen más tarde (20 ms). No se usa en el mapa del mundo ni al retroceder.
Los pasos de cada personaje siguen siendo los del juego: lo que gana suavidad es el desplazamiento.
El juego corre a 1, 2, 1, 2 puntos por imagen, y cuando es todo el lugar lo que se mueve, tiembla. Por eso cada cosa se dibuja en la media de sus dos últimas posiciones (`Light::back`, con lo que anduvo en la imagen anterior: `groundWas`, `wx`, `wy`): sale 1,5 constante a cambio de 10 ms.
Qué fondo es el suelo lo dice el bit 7 de `$086A` (`Motion::floor`): al aire libre suele ser el segundo, y el primero, nubes o burbujas que van a su aire.

## Dibujos aparte

Los dibujos de `heroe/`, `gente/`, `mundo/`, `intro/`, `video/`, `drawn/` e `icons/` no están en este repositorio: sin ellos la aplicación enseña los del juego, aumentados. Quien tenga un pack gráfico puede cargarlo (`Pack.kt`): se pregunta una vez, con el juego ya elegido, y después está en «Opciones». Al cargarlo se ponen HD-2D con luz, el movimiento fluido y los dibujos nuevos, tuviera lo que tuviera puesto; después se cambian como siempre. Una aplicación que los lleve dentro deja una copia en el mismo sitio (`Pack.keep`): así siguen ahí cuando se le instala encima la de GitHub.

## Los vídeos y los mundos pintados

Las escenas tras cada torre, los viajes, el planetario, los créditos y los dos mundos no son láminas encima de la imagen: delante
pasan nubes, pájaros y la cámara gira. `wide/fresco.h` da al propio dibujante de la consola los puntos de una pintura, cuatro por cada
uno, en vez de los de sus cuadros; fundidos, transparencias y quién va delante siguen siendo los suyos. Los colores que el juego
cambia (el mar, el atardecer) cambian también en la pintura.

- Las pinturas están en `video/`: `NN-nombre.webp` y `video.bin` (`FRE1`), que dice qué trozo va en cada cuadro de 8x8. Se leen al entrar en la escena. Sin ellas, todo como en la consola.
- El mundo tiene además una tela por cada clase de terreno (agua, hierba, arena...), que sigue por debajo de todo y no se repite por cuadros. La del agua se mueve.
- En esas escenas (`Game::film`) y en el mundo no hay motas de luz. En ningún sitio hay sombras de nubes ni rayos que pasen: una sombra que se mueve sola por el suelo parece un fallo.
- `Figures` afina el borde de los sprites de una imagen entera (pájaros, avión, Ark sobre el mundo). Solo vale para esa imagen: se apaga antes de cada una (`line.cpp`, `flush`). Si se queda puesta al pasar a un sitio normal, allí no sale ningún personaje (`RealGameTest.nobodyIsMissing`).
- Las letras de los créditos (mapa `0x26`) las reconoce `ark_wide::names` y las escribe `Count::staff` con la letra elegida y su degradado.
- `tools/taller/ordenador` con `-DPINTOR=ON` compila también el pintor de `light/` (GLES con Mesa, sin pantalla): `ARK_WINDOW` recibe lo que se vería en la consola. Lo usa `RealGameTest.films`; `ARK_FILMS` elige estados `film-*.st`, de tres en tres. Con `ARK_CLOCK=10` el tiempo de las luces va diez veces más rápido: así se ve lo que se mueve despacio.

## Pantalla ancha

`app/src/main/cpp/wide/`. Son copias de los archivos de `ppu-fast` de bsnes-hd con los cambios marcados (`//ark_wide`), y `wide.cpp`, que decide. El submódulo no se toca.

- Se ven 342 columnas en vez de 256. Los lados salen del mapa que el juego tiene en memoria, no de la VRAM, que ahí guarda restos.
- Lo decide `prepare` en cada imagen: las salas de menos de 342 puntos, el título y las magias que llenan la pantalla van en 4:3. La forma solo cambia a oscuras, salvo tras cargar un estado (`ark_wide_again`).
- Los textos y marcadores (BG3) siguen en 256 y se centran.
- Para que los personajes no desaparezcan en los lados se cambian unos números del código, en la copia de la ROM que hay en memoria. Al volver a 4:3 queda como estaba.
- Dónde se para la cámara: `kRooms` dice dónde acaba lo dibujado y `stopAt` pone ese número en las instrucciones que la paran. La memoria del juego no se toca, porque otras cosas leen ahí los límites. Más, en «La cámara y las llamas».
- El hueco de la pantalla es siempre de 16:9: las escenas de 4:3 van en medio y `BorderView` pinta encima de los lados.

## Marcos

`BorderView.kt`. Los dibujados están en `assets/borders`, los dos lados juntos en cada imagen: `-narrow` para 16:9 y `-wide` para los móviles más largos. Los de más de 400 puntos de alto se pintan suavizados.
Los demás son los sencillos. Los lugares se piden como `scene:<mapa>:<columna>:<fila>:15:34` y salen de `Rom::scenery`, que carga el mapa de la ROM sin la partida.
Para añadir otro basta una línea en `Border`; el mapa debe tener al menos 34 bloques de alto. Los números valen para las dos ROM.

## Idiomas

El idioma se reconoce por el título de la ROM: `TERRANIGMA S` o `TERRANIGMA P`. Cada una se copia a la carpeta privada
(`roms/terranigma-es.sfc`, `-en.sfc`), y con ese nombre van sus partidas. Los estados de una no valen en la otra.

Las dos son PAL y van a 50 imágenes por segundo.

## «Continuar»

Solo sale si la partida del cartucho es la misma que cuando se guardó ese momento: cargarlo no deshace nunca lo guardado después.

## Colores de los iconos

La fila 5 de la paleta cambia según la página de la Caja. En la de objetos es `itemPalettes + 0x80` (amarillos), no `+ 0x40`.

## Pruebas

    ./gradlew :app:testDebugUnitTest

Con variables de entorno prueba más; sin ellas esas pruebas se saltan:

- `ARK_FAKE` y `ARK_FAKE_LOG`: la carpeta del emulador simulado (`app/src/test/cpp/fake.cpp`) y su registro. Prueba menús, botones, guardado e idiomas.
- `ARK_PICTURES` y `ARK_SHOTS`: lo que saca `tools/taller/pictures.cpp` de una partida real, y dónde dejar las pantallas dibujadas.

- `ARK_BARE`: las pantallas como son sin dibujos aparte (con `-Plimpio`). Así se hacen las capturas del README.
- `ARK_REAL`: una carpeta con las dos ROM y un estado. Juega de verdad con el emulador compilado para el ordenador
  (`tools/taller/ordenador`, cuya carpeta va en `ARK_FAKE`): cargar, guardar, retroceder, acelerar y dibujar el panel. Se lanza sola, con `--tests '*RealGameTest'`.

Lo que ninguna prueba cubre: el sonido, los filtros y la fluidez en la propia Thor.

Las de C++ (`app/src/main/cpp/tests`) se compilan con `g++ -std=c++17 -fsanitize=address,undefined -I.`; `ark_test` acepta ROM como argumentos. `light_test` prueba la luz y el aumento.

Nada de lo que sale de la ROM entra en el repositorio.

## Los mapas

`ark_plan.h` dibuja el plano con los datos de la ROM: las salidas de cada mapa (`C1:8000`), los cofres (`D9:D87F` en español, `D9:D859` en inglés),
quién hay en él (si hay peleas es mazmorra) y qué es cada bloque para quien camina. `planText` lo dice en líneas, con lo que la partida ha cambiado.

- Mazmorra: cada trozo de suelo unido es una sala, y las salas se colocan siguiendo sus puertas. Solo salen las visitadas (el juego lo apunta en `$7F:80E0`, del mapa `$100` en adelante); lo demás es un «?».
- Pueblo: la lámina de la calle con el nombre de cada casa. Dentro de una casa, Ark sale en su puerta.
- Mundo: los sitios con su nombre, menos los que siguen bajo el mar.

`Plan.kt` lo pinta a la resolución de la pantalla. Un pueblo o un mundo llena siempre su marco; si el mundo acaba en mar abierto, el mar sigue.

## Formas de pantalla

`PanelView` no tiene forma fija: usa al menos 310×270 puntos y reparte lo que sobra (más casillas, mapa más grande). No deja bandas: detrás de la muesca
y de las esquinas redondas siguen las paredes. `ScreensTest.everyShape` lo prueba en 5:4,5, 1:1, 4:3, 16:9, 20:9 y vertical, abajo y encima del juego.

## La música del menú

`Core.theme` arranca el juego sin imagen (`playTheme` en `emu.cpp`): pulsa Start hasta la pantalla de partidas, que tiene su propio tema en bucle, y desde ahí solo se oye. El momento en que empieza se guarda en la caché, y las veces siguientes suena enseguida. Mientras tanto `Core.state()` es 0: para lo demás no hay juego. Usa otra carpeta de guardado, así que no toca la partida. `GameActivity.hum()` decide cuándo suena.

## La caja de música

Con el juego ya en su pantalla de partidas (`playTheme`), `SongPlayer` duerme la CPU de la consola y habla con el chip de sonido por sus puertos, como hace el juego: `$F0` (silencio y eco), datos de la canción en su memoria (`ark_song.h`) y `$F4` (empezar). Antes de cada canción se vuelve al estado de partida, porque cuatro de ellas pisan los efectos.

- La duración se lee de la partitura (`Songs::length`) y coincide con la del juego. Lo que da vueltas suena dos, o las que hagan falta para no quedarse corto, y se apaga en los 5 s finales.
- Para ir hacia atrás se guarda un estado cada 5 s; hacia delante se emula sin sonido, unas quince veces más rápido que lo normal en el ordenador.
- Los títulos son nuestros, por el sitio o la escena donde suena cada una (`Jukebox.kt`); las carátulas se dibujan de la ROM. Fuera quedan la 0 (silencio) y la 56 (medio segundo).
- `Jukebox` decide el orden y no sabe nada de Android; `PlayerView` lo pinta. Fuera de la vista se para.
- Al salir con una canción sonando, `Jukebox` sigue vivo en `GameActivity.box` y `MusicBar` lo enseña en una tira al pie del menú y del museo, que se acortan lo mismo (`fitStrip`). X pausa y Y pasa a la siguiente. Empezar el juego o cambiar de copia la quita.

## El museo

- `ark_museum.h` lee de la ROM a todos los que se mueven: 521 registros en tres bloques, cada uno con sus movimientos, dibujos y colores. Algunos comparten lo del vecino y solos no se pueden pintar; en `Museum.kt` van los que sí.
- La fila de datos de un monstruo (nivel, vida, experiencia, gemas) sale de la tabla del juego. Los textos y los nombres que el juego no da son nuestros.
- «Descubierto» es haber estado en uno de los mapas de la ficha. El juego apunta los que ha pisado desde el $100 (línea `k` del panel); de los de antes, que son los pueblos, lo apunta la aplicación mientras se juega (`Travels`, un archivo por idioma). Con una partida empezada en otra versión, los pueblos ya visitados se llenan al volver a pasar.
- «Así se hizo» cuenta la historia del juego; las fuentes de cada dato, en [ASI-SE-HIZO.md](ASI-SE-HIZO.md).
- Nada se guarda dibujado: cada imagen se hace al mirarla, primero como es y luego aumentada.

## Diálogos, enemigo y ficha

- `ark_talk.h` sigue, imagen a imagen, por dónde va leyendo el juego el texto, y lee lo mismo: solo sale lo que ya se ha visto en pantalla, con el sitio y quién habla. `Core.heard()` da las nuevas; `Sayings.kt` guarda las doscientas últimas, un archivo por idioma.
- `foes()` en `ark_game.h` recorre los que se mueven en la sala y se queda con los que tienen fila de monstruo y vida. Van en las líneas `e` del panel (número, vida, máximo, nivel, x, y); `Foe.kt` elige el herido más cercano, o si no el que esté muy cerca, y le pone nombre y dibujo.
- La ficha sale de `PanelView.sheet`. Lo de `assets/ark` no es del juego: `recorta.py` quita el fondo verde de los dibujos, `pergamino.py` rompe los bordes del pergamino y `madera.py` pinta la madera con ruido, sin nada que se repita. Cada tablón enseña el trozo de madera que le toca por su sitio en la pantalla (`Art.cut`). Sin esos archivos se usan la madera y el pergamino del juego.

## Las ciudades

`Towns.kt` copia lo que mira el juego (`D4:FC73`, en la ROM inglesa) cada vez que se sale al mapa del mundo: cuando están todas las marcas de una lista, y no se viene
de esa ciudad ni se está encima, la ciudad pasa a su mapa siguiente. Quién las pone y dónde está se ha leído de las listas de actores, tiendas y cofres de la ROM.

- `$206` (mentir a Bell) cierra casi todo: sin la segunda Liberita no hay Stoma, ni las tres chicas, ni la primera luz (`$20F`), que piden Loira, Litz, Nirlago y Costasol.
- El plato de Mick cambia con el idioma: hamburguesa en inglés, tortilla de patatas en español.

## Los logros

`trophies.h` envuelve rcheevos y no sabe de red: `next()` da lo que hay que pedir y `answer()` recibe lo que vino. `Trophies.kt` lo lleva, solo a `retroachievements.org`.
Siempre en modo casual. Al cargar un momento o retroceder se avisa con `jump()`, para que ese salto no gane nada. De la cuenta se guarda la ficha que dan, nunca la contraseña, y queda fuera de las copias de Android.
Los textos en español están en `assets/ark/logros-es.txt`, por el título en inglés; uno que no esté sale como lo den.
Se prueba con un servidor inventado (`tests/trophies_test.cpp` y `RealGameTest.trophies`).

## La traducción corregida

`tools/texto/correcciones.txt` dice qué se cambia y por qué; `texto.py`, con tu ROM española, hace `assets/ark/texto-es.bin`, que solo lleva los trozos cambiados.
El juego escribe una letra por byte y sus palabras frecuentes en dos: escribiendo más o menos palabras en corto, cada frase ocupa justo lo mismo que antes y nada se mueve de sitio. Diez palabras del diccionario que ningún texto usaba dejan el suyo a otras más útiles.
`ark_words.h` lo pone en la copia que está en memoria, y lo quita. Lo pone todo o nada: si algún trozo no es el esperado, no toca el juego. Un momento guardado a media frase sigue en la letra siguiente.
`texto.py` avisa de lo que no cabe (`LONG`, `WIDE`, `TALL`) y de las reglas que no encuentran nada (`UNUSED`).

## Los diálogos a tu gusto

`ark_type.h` hace las tres cosas, y el juego no se entera.
El color de los cuadros está en seis tablas de la ROM (`$C581E4`), que valen también para tiendas y menús: `Boxes` las cambia en memoria y las devuelve. El pergamino es claro y la letra de los menús siempre blanca, así que allí queda madera y solo se pinta de claro la capa de los diálogos.
El tipo de letra solo va con el filtro propio: `Type` reconoce en esa capa cada letra por su dibujo, la borra y da las nuevas aparte, cuatro puntos por cada uno, que `light_gl.h` pone encima. Lo que no conoce, como la mano o la marca de página, se queda como está.
`ark_tell.h` cambia en memoria la orden que espera entre letra y letra y la que las hace sonar. Casi todas las frases dicen su propia velocidad, así que el ajuste del juego apenas se nota; el nuestro sí. La rápida escribe dos letras por imagen, y la orden de pausa (`$C5`) daba por hecho que la letra de antes ya estaba en pantalla: llegaba a medias y los números de subir de nivel salían rotos («Fuerza !»). Ahora esa orden dice siempre cuánto queda por llevar, como hace cuando todo va de golpe.
`Lettering.face` dibuja las letras, con sitio de sobra alrededor para que no se corte ninguna tilde.
«Original remasterizada» (por dentro, Krista) es la letra del juego redibujada en una lámina; «Original» son sus puntos, sin tocar. `tools/taller/letras.py` sigue sus contornos y hace la tipografía; lo que el juego no tenía, como «Á» o «;», sale de sus propios trozos.

Las líneas corren seguidas (`Type::flow`): el juego corta donde le cabía su letra, y aquí solo se corta donde empieza un párrafo, detrás de un nombre o en una respuesta. `ark_talk.h` (`coming`) dice qué queda de la palabra que se está escribiendo, para que no salte de línea a medias.

## Original y remasterizada

`GameActivity.untouched` devuelve todo a como lo daba la consola sin olvidar lo elegido: cada ajuste se lee por un getter que mira primero si está puesto. Se cambia en Opciones, en la bola de arriba a la derecha del panel o con un botón del mando (`Button.VERSION`, de serie sin ninguno). Las comodidades (correr, velocidad, guardar rápido) no son dibujo y no cambian.

La luz de las ventanas es lo que la imagen tiene de más sobre el suelo redibujado; `Redrawn::soften` la difumina, y las sombras las deja.

## Los trucos

`ark_balance.h` los aplica entre imagen e imagen, sin cambiar la ROM. La magia más fuerte repite el golpe mientras el juego marca que hay un hechizo (`$97C`, `$10`).

## Lo que se corrigió en la 0.20.1
- Con Ark reconocido (`Found.standsX/Y`), cuánto se mueve es exacto también al cambiar de postura; antes, al despegar, se perdían 5 puntos. Vale aunque se vea el Ark original (`Found.stays`).
- El óvalo negro de quien está en el aire (sprites 0x71 y 0x72, paleta 2, en dos mitades) no se dibuja: va en `Moment.falls` y lo pinta la luz, suave. La sombra larga sale de ahí y no de los pies.
- Pantalla de guardar y de empezar: se reconoce por los dos rollos de pergamino (`saving()` en `wide.cpp`) y no por el mapa: al guardar en plena partida `0x47E` sigue siendo el del lugar. Detrás va `Art.board()` (`Core.setBoard`), solo si no queda nada escrito por el juego (`heading.alone`). Para verla en el taller sin llegar a un punto de guardado: en una copia de la ROM, `02 00 90 85 87 80 fe` en 0x78005 y viajar al mapa 4. El título y la pluma son sprites y van en `ark_wide::heading`; las líneas, en `letters` con `menu`. `Type::title` cambia «Records» por «Partidas guardadas» y lo centra; `Type::complete` acaba «Sin dat»; la pluma la dibuja `ark_quill.h`.
- `Redrawn::dress`: los dos aspectos de un lugar suelen empatar; el que está sin pintar solo gana si es claramente mejor (.04).

## Nombres enteros y láminas repetidas (0.22.3)
- El juego guarda los nombres de los sitios en ocho letras, y corta algunos. `Rom::whole` los da enteros (`wholeNames`, con el texto corregido); `cutPlace()` es el del juego, que es el que se busca en los sprites. En el rótulo cada letra sigue el camino de la primera con cuatro imágenes de retraso, así que las que el juego no tiene se colocan con su rastro (`Caption::ago`).
- Las quince figuras repetidas vienen a once puntos por cada uno del juego y con solo dos de separación: el margen al recortar es de uno.

## Lo que se mueve en el suelo, y a qué ritmo (0.22.4)
- `light/living.h` sigue la memoria de vídeo de la consola: cuando el juego cambia las baldosas de un sitio (la veleta, el molino, la bola de cristal) busca el bloque redibujado que toca; si lo que hay no está dibujado espera cuatro imágenes, porque puede estar a medio copiar. Los colores que giran (el agua) los aprende solo y los recuerda por mapa: el agua redibujada corre, no parpadea.
- El fondo que se ve a través del suelo (burbujas, sombra de las casas) va a su paso. `ark_wide::Veil` da aparte el suelo sin él y lo que añade, y `kBetween` los mueve por separado. Antes iban pegados y temblaban.
- Cerca de los bordes la cámara ancha se para antes que la del juego: lo que se mueve el suelo se cuenta con ese margen (`pan` en `wide.cpp`).
- `light/pace.h`: `Clock` reparte las imágenes a la misma distancia, lleguen cuando lleguen; `Beats` dice en qué latidos de la pantalla se dibuja (todos, o uno de cada dos si no da tiempo). `shader_output.cpp` los pide a `AChoreographer` y guarda hasta tres imágenes en fila.
- Hay quien lleva las manos con otra paleta que el cuerpo (255, 256, 302, 303, 323, 324, 428, 429): en `crowd.h` se compara la paleta de cada pieza con la de las demás, no que sean todas iguales; `Found.palette` es la del cuerpo.

## Los objetos sueltos

`gente.bin` lleva al final, tras `SUE1`, los que no son de ningún personaje: monedas, cristales, explosiones, el libro de la mesa de Ark. La consola los tiene siempre cargados, así que no se sacan del cartucho: cada pieza va con la huella de su dibujo (`Crowd::mix`), y la paleta, con su sitio en cada cartucho. Cuentan como el actor `Actors::kSets`.

El sedal del pescador (255) es un trazo aparte sobre el mismo cuerpo en todas las posturas.

## La pecera

Lo que hay en las mesas de muchas casas no es una bola de cristal: es una pecera con dos peces, y el juego tiene once dibujos con ellos dando vueltas. `tools/taller/lugares/peces.py` pinta en cada uno el agua y los dos peces, donde y como los tiene el juego. Los cambia `light/living.h`.

## La introducción (0.23.0)

No es un vídeo: la consola dibuja cada escena, y la aplicación pone encima la misma vuelta a dibujar (`assets/intro/`), así que los fundidos, el paso del tiempo y las letras son los del juego y se puede pasar con Start como siempre.

- `ark_wide::Film` (`wide.cpp`, `reel`) dice qué escena es por la huella de los primeros 8 KB de la memoria de vídeo, igual en los dos cartuchos, y aparta los sprites de las letras, el reloj, las agujas y el logo. Cada aguja son trocitos de 8x8: `kHandTiles` dice, de cada uno, de cuál es, cuánto está girada y dónde queda su eje.
- `ark_reel.h` coloca las láminas (`Plate`) y suaviza lo que va de punto en punto: el planeta, el reloj y el logo. Las escenas del planeta y de la tierra roja llevan brillos y nubes que cambian por zonas: se compara la imagen de la consola con lo que tenía al pintarla (`intro.bin`) y la lámina se ilumina igual.
- Las agujas son tres piezas sueltas dibujadas por programa a juego con el reloj, sobre los dos relojes ya sin ellas. La Tierra es la foto del Apolo 17, la misma que usó el juego.
- La portada va sin título, porque el logo sube solo hasta su sitio: lo que había debajo sale del fondo de la consola.
- Las láminas se abren en otro hilo, las de la escena y las de la siguiente; si una no ha llegado, se ve la del juego.

## Transiciones, animaciones y fachadas (0.27.0)

- `0x97C & 0x8000` no quiere decir solo «dentro de la Caja»: el juego lo pone también en las puertas, los escalones y los fundidos. Para saberlo está `ark_wide::boxed`, que mira además dónde tiene los fondos y que el menú esté abierto (`0x49A`) o el plano de la Caja puesto (`0x832` = 0xD000). Sin eso último, al colgarse de una cadena se tomaba por la Caja durante 16 cuadros: media imagen en negro y otra luz. Tomarlo por lo mismo quitaba los dibujos en cada transición y la luz y el movimiento fluido en las escaleras.
- `Scene::look` recibe cuánto brilla la pantalla (`letters.bright`): un sitio que sale del negro tiene desde el primer cuadro la luz que va a tener.
- Lo animado del suelo (peces, llamas, balanzas) se pinta con un solo fondo para todos sus dibujos (`tools/taller/lugares/vivos.py`), y encima solo lo que se mueve.
- Las fachadas de las torres (0x100, 0x107, 0x10E, 0x115) piden su segunda capa antes que la primera: `Rom` sigue leyendo en vez de pararse.
- `gente.bin`: el juego de colores 522 es «pintado como se ve» (`wears` no lo toca). Lo usa lo que no es nadie: puertas, cadenas, pilares (`tools/taller/cosas.py`).
- La lanza lleva los colores de cada arma, leídos de la consola (`Guise::arm`).
- En el mapa del panel Ark anda o está de pie según dónde esté (`Walk`), con `assets/ark/pasos.webp`; lo que haga en el juego no cuenta.
- La moneda son las gemas: la bolsa de `ark_bag.h` lleva una G.

En el museo, lo primero de cada personaje es su dibujo nuevo; sus movimientos son los puntos del juego tal cual, sin suavizar, cada uno con el mismo número entero de puntos de la pantalla.

## La cámara y las llamas (0.29.0)

- `kRooms` (`wide.cpp`) dice dónde acaba de verdad cada sala, en los cuatro lados: 138 sitios. Alrededor puede haber negro o la misma piedra repetida; lo mide `tools/taller/borde4.py` (pinta las salas) y `borde5.py` (quita lo repetido que toca el borde). La memoria del juego no cambia, solo lo que lee su cámara.
- Las llamas que ocupan dos bloques se pintan enteras (`tools/taller/lugares/llamas.py`). `reloj.py` recoge del propio juego todos los dibujos de lo que se mueve; la lista de antes se dejaba uno de cada llama.

## Lo que se lleva a mano y otras correcciones (0.30.1)

- `Hand.kt` enseña los objetos del acceso rápido en tres círculos fijos; el juego deja de dibujar el suyo (`wide::hands`, `Slot`), y con él se va su sombra. Van a la izquierda. L2 pasa al anterior y R2 al siguiente, y también sirve tocarlos.
- La ficha del enemigo (`Fight`, en `Foe.kt`) se queda un rato tras el último golpe y se va al vencerlo.
- Exportar guarda la partida entera: la del cartucho, el guardado rápido y los automáticos.
- Los nombres de los guardados llevan el sitio, la fecha y la hora.
- Cuando la consola resta un color fijo a toda la sala (la habitación azul, 0x20), `dress()` lo reconoce y se lo resta también a lo pintado (`less`), en vez de multiplicar.
- `tools/taller/lugares/torre.py` pinta eslabón a eslabón las cadenas de las fachadas, y la sala de la adivina (0x1F y 0x1A) con sus soles, lunas y estrellas y el hexagrama del juego.
- `tools/taller/fino.py` adelgaza el contorno de los enemigos grandes; `tienda.py` monta al tendero y su balanza con el peso en todas las posturas.

## Los vídeos y el mundo

Son la sala 7, y el número de RAM 0x4CC dice cuál: 0 a 4 los continentes (Eurasia, Sudamérica, África, Norteamérica y Australia), 5 la planta, 6 las aves, 7 los animales. Antes de los de las torres va el planetario (sala 0x106). Los créditos vuelan en la 0x26.

El mundo de arriba (salas 2 y 5) y el de abajo (3 y 0x23) se componen de 256 bloques de 16x16 cada uno: 170 y 141 en uso.

## Si una lámina no cabe en la gráfica (1.1)

A quien tiene dibujo nuevo la consola ya no lo pinta, así que sin su lámina no se vería a nadie. `ark_light::missing` guarda las que la gráfica no ha podido coger (`light_gl.h`, `guise`): mientras tanto vuelve el dibujo del juego, y se prueba otra vez al segundo y medio. La prueba `drawingsWhilePlaying` carga los dibujos con la partida en marcha.

## Torres 2, 3 y 4, abetos y selva

- Una lámina para pintar se da **lisa** (pasada por la red y `kuwa.py`), nunca con los puntos del juego ampliados a cuadros: quien la pinta copia la cuadrícula.
- `tools/taller/lugares/torres_*.py`: `salva` se queda con las partes bien pintadas de una lámina con cuadrícula; `zona` las reparte por los bloques que usan el mismo dibujo y hace lo demás desde el original, sin tocar lo animado, los cofres ni lo que ya estaba mejor; `horno16` lo mete todo en el horno; `agua16` iguala el color de base del agua al del cartucho, porque la app la oscurece a partir de él.
- Solo cuentan las capas que la app enseña de cada lugar: las demás se ven a cuadros en un volcado, pero no salen nunca.

## El dedo que trae la pantalla inferior (1.2)

`SwipeFrame` (`Swipe.kt`) envuelve las dos pantallas. Con 48 dp en vertical en menos de 0,7 s, hacia arriba abre el menú sobre el juego, que espera, y hacia abajo lo devuelve. Con dos pantallas vale en cualquiera de ellas y hace lo mismo que Start. Se empieza donde no haya nada para el dedo: ni botones ni cruceta (`TouchPad.takes`), ni objetos a mano, ni el mapa o un texto de la guía, que también se arrastran (`PanelView.drags`); por el borde derecho del menú vale siempre.

Arriba, el mando de la pantalla tiene Select y Start y no «Menú», que hacía lo mismo que Start. Antes de empezar la partida y en la Caja original Start es del juego: ahí el menú se abre con el gesto (menos dentro de la Caja, de la que se sale con Select) o con atrás.

## Para la próxima versión

Se va juntando aquí lo que entra en la 1.2, que no sale hasta que haya bastante. Hecho:

- El dedo que trae y devuelve la pantalla inferior.
- Select y Start en el mando de la pantalla, sin «Menú».
- Los números rotos al subir de nivel, y de cualquier letra antes de una pausa, con el texto rápido.

Al publicarla hay que contar el gesto en «Cómo se instala» del README, que ahora habla de la 1.1.
