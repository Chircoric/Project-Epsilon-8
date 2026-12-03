# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# construir_base.py - La base censurada del tripulante y su ropa interior.
#
#   blender --background avatar.blend --python construir_base.py
#
# Va despues de construir_craneos.py (y de construir_barras.py, cada vez que cambien las formas del
# cuerpo). Hace dos cosas:
#   1. Alisa pezones y entrepierna en el cuerpo y en todas sus formas: el modelo base no marca
#      anatomia. No anade ni borra vertices, y no toca la cabeza (lo esculpido se conserva). Se hace
#      una sola vez: el cuerpo queda marcado con la propiedad "censurado".
#   2. Rehace la pieza "ropa_interior" (top sin mangas y pantalon corto a medio muslo), sacada de la
#      superficie del cuerpo y con sus mismas formas, para que el juego las mezcle igual.

import math
import os
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from censura import coords  # noqa: E402

cuerpo = bpy.data.objects["cuerpo"]
me = cuerpo.data
claves = me.shape_keys.key_blocks
N = len(me.vertices)


assert cuerpo.get("censurado"), "ejecuta antes construir_barras.py, que censura el cuerpo"

# --- Ropa interior -----------------------------------------------------------------------------
def suave(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def entre(x, puntos):
    """Interpolacion lineal en una lista de (x, y) ordenada."""
    if x <= puntos[0][0]:
        return puntos[0][1]
    for (a, ya), (b, yb) in zip(puntos, puntos[1:]):
        if x <= b:
            return ya + (yb - ya) * (x - a) / (b - a)
    return puntos[-1][1]


def escote(p):
    """>= 0 fuera del hueco del cuello: mas bajo por delante que por detras."""
    atras = suave((p[1] + 0.06) / 0.08)
    desde = 1.40 + 0.055 * atras
    ancho = 0.074 * math.sqrt(max(0.0, min(1.0, (p[2] - desde) / 0.055)))
    return abs(p[0]) - ancho + 1e-5


# Cada prenda: campos sobre la posicion neutra; queda lo que cumple todos (>= 0).
TOP = (
    lambda p: p[2] - 1.17,                                                      # bajo, por las costillas
    lambda p: 1.56 - p[2],
    lambda p: entre(p[2], [(1.17, 0.20), (1.30, 0.19), (1.35, 0.158), (1.43, 0.122), (1.56, 0.118)]) - abs(p[0]),  # sisa
    escote,
)
PANTALON = (
    lambda p: p[2] - 0.70,          # a medio muslo
    lambda p: 1.005 - p[2],         # cintura, bajo el ombligo
    lambda p: 0.30 - abs(p[0]),
)
HOLGURA = 0.0045  # metros sobre la piel

base = coords(claves["Basis"])
me.calc_loop_triangles()
tris = [tuple(t.vertices) for t in me.loop_triangles]


def mezcla(pesos, P):
    return sum(P[i] * w for i, w in pesos)


def recortar(poli, campo):
    """Sutherland-Hodgman sobre un campo escalar. Cada vertice es una mezcla de vertices del cuerpo."""
    out = []
    valores = [campo(mezcla(v, base)) for v in poli]
    for i, a in enumerate(poli):
        b = poli[(i + 1) % len(poli)]
        fa, fb = valores[i], valores[(i + 1) % len(poli)]
        if fa >= 0:
            out.append(a)
        if (fa >= 0) != (fb >= 0):
            # Siempre en el mismo orden: los dos triangulos que comparten la arista dan el mismo punto.
            p, q, fp, fq = (a, b, fa, fb) if a <= b else (b, a, fb, fa)
            t = fp / (fp - fq)
            suma = {}
            for i2, w in p:
                suma[i2] = suma.get(i2, 0.0) + w * (1 - t)
            for i2, w in q:
                suma[i2] = suma.get(i2, 0.0) + w * t
            out.append(tuple(sorted(suma.items())))
    return out


verts, mapa, caras = [], {}, []


def indice(v):
    clave = tuple((i, round(w, 6)) for i, w in v if w > 1e-6)
    if clave not in mapa:
        mapa[clave] = len(verts)
        verts.append(v)
    return mapa[clave]


for campos in (TOP, PANTALON):
    for t in tris:
        poli = [((i, 1.0),) for i in t]
        for campo in campos:
            poli = recortar(poli, campo)
            if len(poli) < 3:
                break
        if len(poli) < 3:
            continue
        ids = [indice(v) for v in poli]
        for j in range(1, len(ids) - 1):
            if len({ids[0], ids[j], ids[j + 1]}) == 3:
                caras.append((ids[0], ids[j], ids[j + 1]))

T = np.array(tris)


def separada(P):
    """Los vertices de la prenda para esa forma del cuerpo: sobre la piel, a lo largo de la normal."""
    nf = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    nv = np.zeros_like(P)
    for c in range(3):
        np.add.at(nv, T[:, c], nf)
    nv /= np.maximum(np.linalg.norm(nv, axis=1, keepdims=True), 1e-12)
    out = np.empty((len(verts), 3))
    for j, v in enumerate(verts):
        n = mezcla(v, nv)
        out[j] = mezcla(v, P) + n / max(np.linalg.norm(n), 1e-12) * HOLGURA
    return out


viejo = bpy.data.objects.get("ropa_interior")
if viejo:
    d = viejo.data
    bpy.data.objects.remove(viejo, do_unlink=True)
    bpy.data.meshes.remove(d)

ropa_base = separada(base)
malla = bpy.data.meshes.new("ropa_interior")
malla.from_pydata([tuple(p) for p in ropa_base], [], caras)
malla.update()
ropa = bpy.data.objects.new("ropa_interior", malla)
col = bpy.data.collections.get("equipo") or bpy.context.scene.collection
col.objects.link(ropa)
for p in malla.polygons:
    p.use_smooth = True
mat = bpy.data.materials.get("equipo")
if mat:
    malla.materials.append(mat)

ropa.shape_key_add(name="Basis")
puestas = []
for k in list(claves)[1:]:
    P = separada(coords(k))
    if np.abs(P - ropa_base).max() < 2e-4:
        continue  # esa forma no mueve la prenda (cabeza, orejas)
    nueva = ropa.shape_key_add(name=k.name, from_mix=False)
    nueva.data.foreach_set("co", P.astype(np.float32).ravel())
    puestas.append(k.name)
ropa.hide_set(True)
ropa.hide_render = True

bpy.ops.wm.save_mainfile()
print("ropa_interior:", len(verts), "vertices,", len(caras), "triangulos, formas", puestas)
