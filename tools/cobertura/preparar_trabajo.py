# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Saca de avatar.blend un .blend de trabajo solo con los objetos de una raza (cuerpo, cola, orejas), para
# desarrollar la herramienta de cobertura sin tocar avatar.blend ni la escena de la nave.
#
#   blender --background avatar.blend --python preparar_trabajo.py -- felino pelaje_trabajo.blend
import os
import sys

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from cobertura_comun import RAZAS, argumentos  # noqa: E402


def main():
    a = argumentos()
    if len(a) < 2:
        raise SystemExit("Uso: -- <raza> <salida.blend>")
    raza, salida = a[0], os.path.abspath(a[1])
    nombres = set(RAZAS[raza])
    for n in nombres:
        o = bpy.data.objects[n]
        mw = o.matrix_world.copy()
        o.parent = None  # la malla queda donde estaba, sin esqueleto
        o.matrix_world = mw
        o.modifiers.clear()
    for o in list(bpy.data.objects):
        if o.name not in nombres:
            bpy.data.objects.remove(o, do_unlink=True)
    bpy.data.orphans_purge(do_recursive=True)
    for o in bpy.data.objects:
        o.hide_set(False)
        o.hide_viewport = False
        o.hide_render = False
    os.makedirs(os.path.dirname(salida), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=salida, copy=False)
    print("TRABAJO", salida, [(o.name, len(o.data.polygons)) for o in bpy.data.objects])


main()
