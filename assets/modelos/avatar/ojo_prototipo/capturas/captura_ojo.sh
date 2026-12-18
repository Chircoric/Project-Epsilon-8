#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# captura_ojo.sh <nombre> <grados figura> [ordenes extra...]: una captura del editor de aspecto, de cerca a los ojos.
# Se lanza desde EpsilonEngine; deja <nombre>.png en $CAPTURAS (por defecto, la carpeta del juego). FR cambia los fotogramas.
RAIZ="$(pwd)"
cd "$RAIZ/out/build/x64-sdl-release"
export PATH="$PATH:$RAIZ/out/vcpkg_installed/x64-windows/bin"
S="${CAPTURAS:-$(pwd)}"
n=$1; g=$2; shift 2
extra=()
for c in "$@"; do extra+=(--cmd "$c"); done
timeout 120 ./epsilon_game.exe --frames ${FR:-200} --size 1600 900 --page 7 --interfaz experta --look 02b4050300c83c32c8c8cdff5a --cmd "tripulante 1 1" --cmd "parpadeo 0" --cmd "sinropa no $g" --cmd "enfoque 15 1.678" "${extra[@]}" --screenshot "$S/$n.png" >/dev/null 2>&1
echo "$n: $?"
