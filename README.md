# La Caja de Ark

Terranigma en la **AYN Thor**, con sus dos pantallas: el juego arriba y, abajo, el interior de la Caja de Ark.
En español y en inglés. No es oficial ni tiene relación con Quintet, Enix o Nintendo.

**La aplicación no lleva el juego dentro.** Hace falta tu propia copia, la europea en español o en inglés
(`.sfc`, `.smc` o `.zip`). Los mapas, las letras, la madera y el pergamino de los menús se sacan de esa copia,
en la consola, al momento: aquí no hay ni un gráfico suyo.

## Qué hace ahora (0.1.0)

- Español e inglés, cada uno con sus partidas. Los menús y el panel van en el idioma del juego.
- Pantalla de abajo: mapa de la zona y del mundo con Ark, objetos, armas y trajes, magia, vida, experiencia que falta y gemas.
- Guardar y cargar en cualquier momento: seis huecos, uno rápido, tres automáticos y «Continuar».
- Retroceder (L3), acelerar (R2) y velocidad fija ×2 y ×3.
- Todos los botones se pueden cambiar.
- Siete formas de ver la imagen y cinco marcos.
- Traer y sacar la partida del cartucho (`.srm`).

Los botones de siempre: L2 abre el menú, R2 acelera y L3 retrocede.

## Qué falta

- Usar objetos, equipar y lanzar magia desde el panel. Ahora solo se ven.
- Modo «Arranged», museo, ilustraciones, reproductor de música y pantalla ancha.

## Compilar

Con el SDK de Android (plataforma 36, NDK 30.0.16248370, CMake 3.31.5), y Rust para los filtros:

    git clone --recursive https://github.com/EstebanTet/la-caja-de-ark
    tools/build_librashader.sh arm64-v8a      # sin esto funciona, pero sin filtros
    CLAVE=<firma.jks> tools/apk.sh salida.apk

Cómo está hecho y cómo se prueba: [docs/NOTAS.md](docs/NOTAS.md). De quién es cada parte: [docs/CREDITOS.md](docs/CREDITOS.md).

Licencia: GPLv3.
