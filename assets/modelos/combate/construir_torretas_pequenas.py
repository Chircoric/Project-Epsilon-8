# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Torretas pequeñas del dron y la corveta (docs/naves/01-corveta.md, apartado 6), sin abrir Blender:
#     blender --background --factory-startup --python construir_torretas_pequenas.py
# Escribe game/assets/modelos/torretas_pequenas.gltf (o en EPSILON_DESTINO). Es construir_combate.py
# pidiéndole solo la familia pequeña.
import os
EXPORTAR = True
SOLO_PEQUENAS = True
DESTINO = os.environ.get("EPSILON_DESTINO", r"C:\Users\Admin\Desktop\PROYECTO EPLSILON-0\EpsilonEngine\game\assets\modelos")
import bpy
bpy.ops.wm.read_factory_settings(use_empty=True)
exec(open(r"C:\Users\Admin\Desktop\PROYECTO EPLSILON-0\EpsilonEngine\assets\modelos\combate\construir_combate.py", encoding="utf-8").read())
