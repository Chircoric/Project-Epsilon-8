# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Lleva la UV unica ("atlas") de pelaje_trabajo.blend a avatar.blend y la deja activa en las piezas de la raza, para que
# exportar_avatar.py la saque en avatar.bin (el juego lee los mapas de cobertura con ella). Solo copia coordenadas: si la
# malla de avatar.blend ya no tiene la misma topologia que la del .blend de trabajo, se para sin guardar.
#
#   blender --background assets\modelos\avatar\avatar.blend --python tools\cobertura\aplicar_atlas.py -- felino <pelaje_trabajo.blend>
import os
import sys

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from cobertura_comun import CAPA, RAZAS, argumentos, escribir_uv, leer_uv  # noqa: E402


def aplicar(raza, trabajo):
    nombres = RAZAS[raza]
    with bpy.data.libraries.load(trabajo, link=False) as (origen, destino):
        pedidos = [n for n in nombres if n in origen.objects]
        destino.objects = list(pedidos)
    copias = {n: o for n, o in zip(pedidos, destino.objects) if o is not None}
    try:
        for n in nombres:
            ob, copia = bpy.data.objects.get(n), copias.get(n)
            if ob is None or copia is None:
                raise SystemExit("Falta " + n + (" en avatar.blend" if ob is None else " en el .blend de trabajo"))
            a, b = ob.data, copia.data
            if len(a.loops) != len(b.loops) or len(a.vertices) != len(b.vertices) or CAPA not in b.uv_layers:
                raise SystemExit("La malla de " + n + " ha cambiado: repite preparar_trabajo.py y uv_unico.py")
            uv = leer_uv(b)
            capa = a.uv_layers.get(CAPA) or a.uv_layers.new(name=CAPA)
            escribir_uv(a, uv)
            a.uv_layers.active = capa
            capa.active_render = True
            print("ATLAS", n, len(a.loops), "lazos; capas:", [l.name for l in a.uv_layers])
    finally:
        for o in copias.values():
            me = o.data
            bpy.data.objects.remove(o)
            if me.users == 0:
                bpy.data.meshes.remove(me)
    bpy.ops.wm.save_mainfile()
    print("Guardado", bpy.data.filepath)


if __name__ == "__main__":
    a = argumentos()
    if len(a) < 2:
        raise SystemExit("Uso: -- <raza> <pelaje_trabajo.blend>")
    aplicar(a[0], os.path.abspath(a[1]))
