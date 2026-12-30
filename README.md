# La Caja de Ark

Terranigma en Android con **un solo menú**: el interior de la Caja de Ark, con el mapa, los objetos, el equipo, la magia y las partidas.
En consolas de dos pantallas (AYN Thor) está siempre abajo; en las de una, y en el móvil, se abre sobre el juego.
Se rehace a la forma de cada pantalla: cuadrada, 4:3, 16:9 o alargada.
Dentro, la aplicación se llama Terranigma; «La Caja de Ark» es el nombre de este proyecto.
En español y en inglés. No es oficial ni tiene relación con Quintet, Enix o Nintendo.

**La aplicación no lleva el juego dentro.** Hace falta tu propia copia, la europea en español o en inglés
(`.sfc`, `.smc` o `.zip`). Los mapas, las letras, la madera y el pergamino de los menús se sacan de esa copia,
en la consola, al momento: aquí no hay ni un gráfico suyo.

## Qué hace ahora (0.11.0)

- Español e inglés, cada uno con sus partidas. Los menús van en el idioma del juego.
- El menú sustituye al del juego: usar objetos, ponerlos en X, equipar, tirar y lanzar magia, con el mando o con el dedo.
- Mapas de verdad, no una copia de la pantalla del juego. En las torres y cuevas, el plano de todas las salas donde se ha estado, unidas por sus puertas, con los cofres abiertos y cerrados y un «?» donde falta por entrar. En los pueblos, el plano entero con el nombre de cada casa. En el mundo, los nombres de los sitios.
- Vida, experiencia que falta y gemas siempre a la vista.
- Mando en la pantalla con joystick flotante: aparece donde se apoya el pulgar izquierdo. Menú y Start van arriba, separados.
- Guardar y cargar en cualquier momento: seis huecos, uno rápido, tres automáticos y «Continuar».
- Retroceder (L3), acelerar (R2) y velocidad fija ×2 y ×3.
- Todos los botones se pueden cambiar.
- HD-2D: los dibujos del juego aumentados con el trazo fino y los bordes nítidos, y encima luz y sombras. Las luces del juego se reconocen una por una: antorchas, faroles, neones y ventanas tienen su halo, alumbran el suelo y echan sombras. También se puede tener solo el aumento, o los píxeles de siempre y los filtros clásicos.
- Movimiento fluido: el juego calcula 50 imágenes por segundo y la aplicación dibuja las de en medio, hasta 60, 90 o 120 según la pantalla. El juego no va más rápido.
- Letras, iconos, mapas y dibujos del menú y de la pantalla inferior, también aumentados.
- Mundo en HD (hasta ×4).
- Pantalla ancha: donde la zona da para más, se ve en 16:9, con más terreno a los lados. Los sitios pequeños y las pantallas fijas siguen en 4:3. También se puede dejar siempre en 4:3.
- En el menú de antes de jugar suena la música del propio juego (se quita en «Opciones»), y se maneja con mando, con el dedo o con los botones en la pantalla.
- Caja de música, dentro del museo: un reproductor con las 57 canciones y sintonías del juego, tocadas por su propio chip de sonido. Carátula de cada sitio, los ocho canales en directo, barra para ir a cualquier punto, repetir y mezclar.
- Guía: qué toca hacer ahora, con más detalle si se pide, y avisos de lo que se puede perder.
- La última magia y el cambio de arma, con un botón. Dificultad equilibrada u original.
- Letra de los diálogos más pequeña, con su cuadro (se elige).
- Museo: la caja de música y cinco salas (personajes, bestiario, lugares, el mundo real y cómo se hizo el juego) que se llenan con lo que se descubre jugando. Cada personaje y cada monstruo se ve aumentado y con todos sus movimientos; los monstruos, con su nivel, vida, experiencia y gemas. En «Mundo real», cuadros y fotos libres de derechos al lado de cada sitio del juego.
- Diez marcos dibujados para las escenas de 4:3, y trece sencillos hechos con lo que hay en el juego. Se ven puestos mientras se eligen.
- Portada con el logotipo del juego y el mundo del juego girando (el inframundo y la superficie en el mismo globo), sacados de tu copia.
- Avisa cuando hay una versión nueva en GitHub, y la descarga e instala si se quiere. Las partidas se conservan.
- Traer y sacar la partida del cartucho (`.srm`).

Select abre el menú y L2 lo abre por «Más». L1 y R1 pasan de página, A elige y B vuelve.
La caja original sigue en «Más», para el plano de las torres y los libros de ataques.

## Qué falta

- Modo «Arranged».
- Cinco láminas de la sala «Mundo real». Cuáles son y cómo ponerlas, en [docs/LAMINAS.md](docs/LAMINAS.md).

## Otros proyectos

[Quintet-Recomp](https://github.com/ucraneo83/Quintet-Recomp) y [Terranigma-Recomp](https://github.com/Benexdrake/Terranigma-Recomp)
convierten el juego en programa nativo, con pantalla ancha. Este va por otro camino, un emulador con un menú propio, y no lleva código suyo.

## Compilar

Con el SDK de Android (plataforma 36, NDK 30.0.16248370, CMake 3.31.5), y Rust para los filtros:

    git clone --recursive https://github.com/EstebanTet/la-caja-de-ark
    tools/build_librashader.sh arm64-v8a      # sin esto funciona, pero sin filtros
    CLAVE=<firma.jks> tools/apk.sh salida.apk

Cómo está hecho y cómo se prueba: [docs/NOTAS.md](docs/NOTAS.md). De quién es cada parte: [docs/CREDITOS.md](docs/CREDITOS.md).

Licencia: GPLv3.
