# De las láminas repintadas a app/src/main/assets/mundo: $TALLER es la carpeta de trabajo (con real/es.sfc y una copia de estos
# guiones en lugares/) y $ARK la del repositorio. Antes, una vez: prepara.py, limpia.py, mueve.py, largo.py, otra.py, dosvistas, decide.py y giros.py.
set -e
: "${TALLER:?carpeta de trabajo, fuera del repositorio}"; cd "$TALLER/lugares"
python3 estados.py
for k in 0 1 2 3; do ./hornea ../real/es.sfc trozos.lst utiles.txt estados.bin $k 4 h/$k > h/$k.txt 2>&1 & done; wait; cat h/*.txt
OMP_NUM_THREADS=1 python3 remata.py todo h/0.bloques h/1.bloques h/2.bloques h/3.bloques
python3 fondo.py todo fondo
python3 cose.py fondo cosido
python3 negro.py cosido final
python3 peces.py final fin peceras.bin
./cofres ../real/es.sfc > cofres.txt
python3 cofre_abierto.py fin todos
python3 empaca.py todos paq 82
python3 crudo.py paq
# Después, sobre lo cosido (cada uno: <horno de entrada> <de salida>): finales.py (balanzas y pez), vivos.py (lo animado, con su fondo
# siempre igual), barandas.py (lo de delante de las torres), fachada.py (las torres por fuera) y puntadas.py + puntadas2.py. Y se vuelve a empaquetar.
# Y por último: arboles.py (los árboles de Krysta, enteros desde su lámina), detras_ve.py + detras.py (donde el juego pone un color liso
# detrás de una cosa, el suelo pintado), tiendas.py (los emblemas de las dos tiendas) y hojas.py (la vegetación de los demás, sin escalones).
