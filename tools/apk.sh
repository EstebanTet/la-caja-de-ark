#!/bin/bash
# Compila y firma el APK.
#   ANDROID_HOME=<sdk> CLAVE=<firma.jks, con su contraseña en firma.pass> tools/apk.sh <salida.apk> [-Plimpio]
set -eu
: "${CLAVE:?}" "${ANDROID_HOME:?}"
out=$(realpath -m "$1")
cd "$(dirname "$0")/.."
./gradlew -q :app:assembleRelease "${@:2}"
B=$(ls -d "$ANDROID_HOME"/build-tools/* | sort -V | tail -1)
"$B/zipalign" -f -P 16 4 app/build/outputs/apk/release/app-release-unsigned.apk "$out"
"$B/apksigner" sign --ks "$CLAVE" --ks-pass "file:${CLAVE%.jks}.pass" "$out"
"$B/apksigner" verify --print-certs "$out" | grep -m1 SHA-256
"$B/aapt2" dump badging "$out" | sed -n 1p
