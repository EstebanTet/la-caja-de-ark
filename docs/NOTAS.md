# Notas

## Piezas

- `app/src/main/cpp/emu.cpp`: el emulador. Hilo del juego, sonido, imagen, estados, retroceso. Lo que Kotlin le pide está en `Core.kt`.
- `ark_rom.h`: lee la ROM (textos, letras, iconos, salas de la Caja, pergamino). `Tables` tiene las direcciones de cada idioma.
- `ark_game.h`: lee la memoria del juego. Es igual en los dos idiomas.
- `ark_panel.h`: las dos cosas anteriores, en líneas de texto y dibujos con nombre.
- `Art.kt` pinta con esos dibujos; `PanelView.kt` es la pantalla de abajo, `MenuView.kt` los menús y los marcos, `GameActivity.kt` lo demás.

Todo se mide en puntos del juego: 310 × 270 abajo (cuatro píxeles de la Thor cada uno) y 270 de alto arriba.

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
