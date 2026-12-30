# Notas

## Piezas

- `app/src/main/cpp/emu.cpp`: el emulador. Hilo del juego, sonido, imagen, estados, retroceso. Lo que Kotlin le pide está en `Core.kt`.
- `ark_rom.h`: lee la ROM (textos, letras, iconos, salas de la Caja, pergamino). `Tables` tiene las direcciones de cada idioma.
- `ark_game.h`: lee la memoria del juego. Es igual en los dos idiomas.
- `ark_hands.h`: lo que el menú hace en el juego. Usar un objeto es ponerlo en X y pulsar X; lanzar una magia, arrancar el mismo guion que la caja del juego.
- `ark_panel.h`: las dos cosas anteriores, en líneas de texto y dibujos con nombre.
- `Art.kt` pinta con esos dibujos; `PanelView.kt` es el menú (abajo o sobre el juego), `MenuView.kt` las listas y los marcos, `TouchPad.kt` el mando de la pantalla, `GameActivity.kt` lo demás.

Todo se mide en puntos del juego: 310 × 270 abajo (cuatro píxeles de la Thor cada uno) y 270 de alto arriba.

## El menú

Es uno solo: Select no llega al juego si ya se tiene la caja. Mientras está abierto el juego espera; al usar algo se cierra, para que se vea.
Cada magia tiene su sitio fijo en la bolsa (tabla en CD:9790) y no van en orden: siempre se busca por número.

## Mundo en HD

Solo se enciende en el mapa del mundo (Mode 7), y baja solo si la máquina no llega. En lo demás no hay más detalle que sacar: ahí ayudan los filtros.

## Pantalla ancha

`app/src/main/cpp/wide/`. Son copias de los archivos de `ppu-fast` de bsnes-hd con los cambios marcados (`//ark_wide`), y `wide.cpp`, que decide. El submódulo no se toca.

- Se ven 342 columnas en vez de 256. Los lados salen del mapa que el juego tiene en memoria, no de la VRAM, que ahí guarda restos.
- Lo decide `prepare` en cada imagen: las salas de menos de 342 puntos, el título y las magias que llenan la pantalla van en 4:3. La forma solo cambia a oscuras, salvo tras cargar un estado (`ark_wide_again`).
- Los textos y marcadores (BG3) siguen en 256 y se centran.
- Para que los personajes no desaparezcan en los lados se cambian unos números del código, en la copia de la ROM que hay en memoria. Al volver a 4:3 queda como estaba.
- El hueco de la pantalla es siempre de 16:9: las escenas de 4:3 van en medio y `BorderView` pinta encima de los lados.

## Marcos

`BorderView.kt`. Los dibujados están en `assets/borders`, los dos lados juntos en cada imagen: `-narrow` para 16:9 y `-wide` para los móviles más largos.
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

- `ARK_REAL`: una carpeta con las dos ROM y un estado. Juega de verdad con el emulador compilado para el ordenador
  (`tools/taller/ordenador`, cuya carpeta va en `ARK_FAKE`): cargar, guardar, retroceder, acelerar y dibujar el panel. Se lanza sola, con `--tests '*RealGameTest'`.

Lo que ninguna prueba cubre: el sonido, los filtros y la fluidez en la propia Thor.

Las de C++ (`app/src/main/cpp/tests`) se compilan con `g++ -std=c++17 -fsanitize=address,undefined -I.`; `ark_test` acepta ROM como argumentos.

Nada de lo que sale de la ROM entra en el repositorio.
