<p align="center"><img src="docs/capturas/portada.webp" alt="Portada, con Ark andando sobre el mundo" width="820"></p>

<h1 align="center">La caja de Ark</h1>

<p align="center"><b>Terranigma en tu consola Android, con luces, pantalla ancha y la Caja de Ark siempre a mano.</b><br>
En español y en inglés · Para AYN Thor, Odin, móviles y otras consolas Android</p>

<p align="center"><a href="https://github.com/EstebanTet/la-caja-de-ark/releases/latest"><b>⬇ Descargar la última versión</b></a> · <a href="#in-english">In English</a></p>

> **No lleva el juego dentro.** Necesitas tu propia copia, la europea en español o en inglés (`.sfc`, `.smc` o `.zip`).
> No es oficial ni tiene relación con Quintet, Enix o Nintendo.

## El mismo juego, con otra luz

<img src="docs/capturas/antes-y-ahora.webp" alt="A la izquierda, los píxeles del juego. A la derecha, aumentado y con luces">

A la izquierda, como era. A la derecha, como se ve aquí.

- **Luces de verdad.** Antorchas, faroles, neones y ventanas brillan, alumbran el suelo y echan sombras.
- **Dibujos aumentados**, con el trazo fino y los bordes nítidos.
- **Pantalla ancha** en 16:9 donde la zona da para más, con más terreno a los lados.
- **Movimiento fluido** a 60, 90 o 120 imágenes por segundo, sin que el juego vaya más rápido.
- ¿Prefieres los píxeles de siempre? También están, con sus filtros clásicos y 23 marcos para el 4:3.

## La Caja, en la otra pantalla

<p align="center"><img src="docs/capturas/dos-pantallas.webp" alt="El juego arriba y el mapa de Krista abajo" width="560"></p>

En las consolas de dos pantallas, el menú está siempre abajo. En las de una, y en el móvil, se abre sobre el juego.

- **Mapas útiles.** Los pueblos, con el nombre de cada casa. Las torres y cuevas, con las salas donde has estado, los cofres y lo que falta por ver.
- **Guía.** Qué toca hacer ahora, con más detalle solo si lo pides, y avisos de lo que se puede perder.
- **Tres objetos a mano.** El del botón X y otros dos que eliges tú, con cuántos te quedan. Pasan a X con un toque o con un botón.
- **Enemigo a la vista.** Junto al mapa sale quién tienes delante, con su nombre, su nivel y la vida que le queda.
- **Diálogos.** Las últimas doscientas frases, con quién las dijo, por si se te escapa algo.
- **La ficha de Ark.** Su dibujo, en tres poses, con el nivel, la vida, lo que lleva puesto y sus números.
- **De un vistazo.** Vida, gemas, Rocas Mágicas y lo que falta para subir de nivel.
- **Todo a un toque.** Usar objetos, equiparse y lanzar magia, con el mando o con el dedo.

<img src="docs/capturas/caja.webp" alt="Objetos, ficha de Ark y magia">

## Un museo que se llena jugando

<table><tr>
<td width="50%"><img src="docs/capturas/museo.webp" alt="Ficha del yeti en el museo"></td>
<td width="50%"><img src="docs/capturas/musica.webp" alt="La caja de música"></td>
</tr></table>

- **Cinco salas:** personajes, bestiario, lugares, el mundo real y cómo se hizo el juego.
- **Caja de música** con las 57 canciones y sintonías, tocadas por el propio chip de sonido del juego. Siguen sonando mientras miras el resto del museo o el menú.

## Y además

- **Guardar y cargar en cualquier momento**, con guardado rápido, automático y «Continuar».
- **Retroceder** cuando algo sale mal, y **acelerar** cuando hay prisa.
- **Dificultad** original o equilibrada.
- **Botones a tu gusto**, y mando en la pantalla con joystick flotante.
- **Avisa de las versiones nuevas** y las instala. Las partidas se conservan.
- Trae y saca la partida del cartucho (`.srm`).

## Cómo se instala

1. Descarga el `.apk` de la [última versión](https://github.com/EstebanTet/la-caja-de-ark/releases/latest) y ábrelo en la consola. Hace falta Android 11 o posterior, de 64 bits.
2. Abre la aplicación, **La caja de Ark**, y elige tu copia del juego.
3. A jugar. **Select** abre la Caja, **L3** retrocede y **R2** acelera. Todo se puede cambiar en «Opciones».

## In English

**Terranigma on Android, with real lights, widescreen and Ark's Box always at hand.** Made for dual-screen handhelds
such as the AYN Thor, and just as playable on single-screen ones and phones.

- Upscaled art with lights and shadows, 16:9 view, and smooth motion up to 120 frames per second.
- Three items at hand, magirock and gem counters, and a level bar.
- Useful maps, items, gear, magic and a guide on the second screen, or over the game.
- Save anywhere, rewind, fast forward, button remapping, and original or balanced difficulty.
- The enemy in front of you, with its level and life; the last two hundred lines of dialogue; and Ark's own sheet.
- A museum that fills up as you play, and a music player with the whole soundtrack.

**The game is not included.** You need your own copy of the European version, in English or Spanish. The menus follow its language.
This is an unofficial project, not related to Quintet, Enix or Nintendo.

## Para quien programa

El código no incluye gráficos ni música del juego: la aplicación los saca de tu copia, en la consola. Las capturas de esta página y los dibujos hechos para la aplicación ([créditos](docs/CREDITOS.md)) son lo único que se ve de él aquí.

Con el SDK de Android (plataforma 36, NDK 30.0.16248370, CMake 3.31.5), y Rust para los filtros:

    git clone --recursive https://github.com/EstebanTet/la-caja-de-ark
    tools/build_librashader.sh arm64-v8a      # sin esto funciona, pero sin filtros
    CLAVE=<firma.jks> tools/apk.sh salida.apk

- Cómo está hecho y cómo se prueba: [docs/NOTAS.md](docs/NOTAS.md).
- De quién es cada parte: [docs/CREDITOS.md](docs/CREDITOS.md). El emulador es [bsnes-hd](https://github.com/DerKoun/bsnes-hd).
- Falta por hacer: el modo «Arranged».

[Quintet-Recomp](https://github.com/ucraneo83/Quintet-Recomp) y [Terranigma-Recomp](https://github.com/Benexdrake/Terranigma-Recomp)
van por otro camino, convertir el juego en programa nativo. Este no lleva código suyo.

Licencia: [GPLv3](LICENSE).
