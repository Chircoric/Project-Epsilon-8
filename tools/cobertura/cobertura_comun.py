# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Piezas comunes de la herramienta de cobertura (pelaje, plumaje y escamas de los hibridos): ver
# docs/diseno-herramienta-pelaje.md. Se ejecuta dentro de Blender (`blender --background ... --python`).
import os
import sys

import bpy
import numpy as np

# Objetos de cada raza que llevan cobertura. La UV unica ("atlas") es la misma para todos: un solo juego
# de mapas cubre la criatura entera.
RAZAS = {"felino": ("cuerpo_felino", "cuerpo_felino_h", "cola_felina", "orejas_felina")}  # los dos cuerpos (macho y hembra) en el mismo atlas
CAPA = "atlas"
RES = 1024  # lado de los mapas (px)


def argumentos():
    return sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def objetos(raza):
    if raza not in RAZAS:
        raise SystemExit("Raza desconocida: " + raza + " (hay: " + ", ".join(RAZAS) + ")")
    return [bpy.data.objects[n] for n in RAZAS[raza]]


def leer_uv(me, nombre=CAPA):
    """Las coordenadas de una capa UV, una fila por lazo (loop)."""
    buf = np.empty(len(me.loops) * 2, dtype=np.float32)
    capa = me.uv_layers[nombre]
    try:
        capa.uv.foreach_get("vector", buf)
    except Exception:
        for i, d in enumerate(capa.data):
            buf[2 * i], buf[2 * i + 1] = d.uv
    return buf.reshape(-1, 2).astype(np.float64)


def escribir_uv(me, uv, nombre=CAPA):
    buf = np.ascontiguousarray(uv, dtype=np.float32).ravel()
    capa = me.uv_layers[nombre]
    try:
        capa.uv.foreach_set("vector", buf)
    except Exception:
        for i, d in enumerate(capa.data):
            d.uv = (float(buf[2 * i]), float(buf[2 * i + 1]))
    me.update()


def vertices_mundo(ob):
    """Posicion en el mundo de cada vertice (N, 3)."""
    me = ob.data
    P = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", P)
    P = P.reshape(-1, 3).astype(np.float64)
    m = np.array(ob.matrix_world)
    return P @ m[:3, :3].T + m[:3, 3]


def triangulos(ob):
    """(vertices (T,3), lazos (T,3)) de los triangulos de la malla."""
    me = ob.data
    me.calc_loop_triangles()
    n = len(me.loop_triangles)
    v = np.empty(n * 3, dtype=np.int64)
    l = np.empty(n * 3, dtype=np.int64)
    me.loop_triangles.foreach_get("vertices", v)
    me.loop_triangles.foreach_get("loops", l)
    return v.reshape(-1, 3), l.reshape(-1, 3)


def guardar_png(ruta, rgba):
    """rgba: (alto, ancho, 4) en 0..1, fila 0 abajo (como la V de la UV). Datos, no color: sin conversion."""
    img = bpy.data.images.new(os.path.basename(ruta), rgba.shape[1], rgba.shape[0], alpha=True)
    img.colorspace_settings.name = "Non-Color"
    img.alpha_mode = "STRAIGHT"
    img.pixels.foreach_set(np.ascontiguousarray(rgba, dtype=np.float32).ravel())
    img.filepath_raw = ruta
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)
