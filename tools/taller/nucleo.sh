#!/bin/bash
# Compila bsnes-hd para el ordenador, con acceso a la RAM, y lo deja en $TALLER/core.so (para emu.py).
# Uso: TALLER=<carpeta fuera del repositorio> tools/taller/nucleo.sh [más .cpp propios]
set -eu
: "${TALLER:?pon en TALLER una carpeta de fuera del repositorio}"
RAIZ=$(cd "$(dirname "$0")/../.." && pwd); CPP=$RAIZ/app/src/main/cpp; B=$RAIZ/third_party/bsnes-hd
F="-D__LIBRETRO__ -DGB_INTERNAL -DDISABLE_DEBUGGER -DDSNES_BSNES_HD -I$B -I$B/bsnes -I$CPP -fPIC -O2 -fomit-frame-pointer -w"
O=$TALLER/obj; mkdir -p "$O"; export F O B
uno() {
  o=$O/$(echo "${1#"$B/"}" | tr '/' '_').o
  # ppu.cpp de wide/ incluye a sus vecinos
  [ "$o" -nt "$1" ] && [ -z "$(find "$(dirname "$1")" -maxdepth 1 -path "*/wide/*" -newer "$o")" ] && return 0
  case $1 in *.c) gcc $F -c "$1" -o "$o" ;; *) g++ -std=c++17 $F -c "$1" -o "$o" ;; esac
}
export -f uno
L=$(sed -n '/^set(BSNES_SOURCES/,/^)/{s/ *#.*//;s/^ *${BSNES}/@/p;s/^ *${CMAKE_CURRENT_LIST_DIR}/%/p}' "$CPP/bsnes.cmake" | sed "s|^@|$B|;s|^%|$CPP|")
L="$L $CPP/memory.cpp $*"
printf '%s\n' $L | xargs -P "$(nproc)" -I{} bash -c 'uno {}'
g++ -shared -o "$TALLER/core.so" $(for f in $L; do echo "$O/$(echo "${f#"$B/"}" | tr '/' '_').o"; done) -ldl -lpthread
echo "$TALLER/core.so"
