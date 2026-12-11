# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# exportar_rig.py - De referencias/rig_tripo/avatar_pesos.blend (lo que deja transferir_pesos.py) a
# game/assets/modelos/rig.bin, el formato «EPRG» v1 que lee el motor (engine/Skeleton.cpp, ParseRigFile):
#
#   blender --background referencias/rig_tripo/razas_pesos.blend --python exportar_rig.py
#
# (razas_pesos.blend lo hace transferir_pesos_razas.py a partir de avatar_pesos.blend; sirve tambien avatar_pesos.blend
# solo, y entonces el rig.bin trae nada mas el humano.) Cada objeto cuerpo_<raza> con pesos sale como las piezas
# cuerpo_<zona>_<raza> y cabeza_<raza>, partido por la zona de cada cara igual que en exportar_avatar.py.
#
# Escribe el esqueleto (reposo local de cada hueso, en los ejes del juego), los pesos de las piezas del humano
# (cuerpo partido en zonas, y la ropa interior) en el MISMO orden de vertices que avatar.bin, y ningun clip.
# Las piezas se parten aqui igual que en exportar_avatar.py (mismas zonas, un vertice por cada UV distinta);
# si el numero de vertices no coincide con el de avatar.bin (aviso al final), hay que volver a exportar uno u otro.
#
# Ejes: Blender Z arriba y -Y delante; el juego, -Y arriba y +Z delante: (x, y, z) -> (-x, -z, -y).

import math
import os
import struct

import bpy
import numpy as np
from mathutils import Matrix

AQUI = os.path.dirname(os.path.abspath(__file__))
DESTINO = os.path.normpath(os.path.join(AQUI, "..", "..", "..", "game", "assets", "modelos", "rig.bin"))
NOMBRES_ZONA = ("cabeza", "cuello", "manos", "botas", "cinturon", "piernas", "torso", "brazos")

# Blender -> juego. Es un giro (det = +1), asi que conserva los triangulos y los cuaterniones.
C = Matrix(((-1, 0, 0, 0), (0, 0, -1, 0), (0, -1, 0, 0), (0, 0, 0, 1)))


def zona_cuerpo(c, ob):
    x, z = abs(c.x), c.z
    if "zona_cabeza" not in ob:  # el maniqui viejo: cifras fijas (como exportar_avatar.py)
        if x > 0.36 and z < 0.99:
            return "manos"
        if z < 0.16:
            return "botas"
        if z >= 1.47:
            return "cuello"
        if x < 0.215 and 0.80 <= z < 0.89:
            return "cinturon"
        if z < 0.86 and x < 0.215:
            return "piernas"
        return "torso" if x < 0.215 else "brazos"
    bx = ob["zona_brazo_x"]
    if z >= ob["zona_cabeza"]:
        return "cabeza"
    if z >= ob["zona_cuello"]:
        return "cuello"
    if x > bx and ob.get("zona_manos_min_z", -1.0) <= z < ob["zona_munecas_z"]:
        return "manos"
    if z < ob["zona_botas"]:
        return "botas"
    c0, c1 = ob["zona_cinturon"]
    if x < bx and c0 <= z < c1:
        return "cinturon"
    if z < ob["zona_piernas"] and x < bx:
        return "piernas"
    return "torso" if x < bx else "brazos"


arm = bpy.data.objects["esqueleto"]
cuerpo = bpy.data.objects["cuerpo"]
ropa = bpy.data.objects["ropa_interior"]

# --- Esqueleto: padres antes que hijos --------------------------------------------------------------------------------
orden = []


def recorrer(b):
    orden.append(b)
    for h in sorted(b.children, key=lambda x: x.name):
        recorrer(h)


for raiz in sorted((b for b in arm.data.bones if b.parent is None), key=lambda x: x.name):
    recorrer(raiz)
indice = {b.name: i for i, b in enumerate(orden)}
mundo = {b.name: C @ arm.matrix_world @ b.matrix_local @ C.inverted() for b in orden}

# --- Pesos por vertice de Blender -------------------------------------------------------------------------------------


def pesos_vertice(ob):
    grupos = {g.index: g.name for g in ob.vertex_groups}
    res = []
    for v in ob.data.vertices:
        infl = [(indice[grupos[g.group]], g.weight) for g in v.groups if g.weight > 0 and grupos[g.group] in indice]
        infl.sort(key=lambda t: -t[1])
        infl = infl[:4]
        total = sum(w for _, w in infl)
        if total <= 0:
            res.append(((0, 0, 0, 0), (0, 0, 0, 0)))
            continue
        w = [int(round(x / total * 255)) for _, x in infl]
        w[0] += 255 - sum(w)  # que sumen justo 255
        huesos = [i for i, _ in infl]
        while len(w) < 4:
            w.append(0)
            huesos.append(0)
        res.append((tuple(huesos), tuple(w)))
    return res


def piezas_con_uv(ob, tris, nombre, pv):
    """Un vertice por cada pareja (vertice, UV), en el orden en que los toma exportar_avatar.pieza()."""
    me = ob.data
    capa = me.uv_layers.active.data
    mapa, usados = {}, []
    for t in tris:
        for vi, lazo in zip(t.vertices, t.loops):
            uv = (round(capa[lazo].uv[0], 6), round(1.0 - capa[lazo].uv[1], 6))
            if (vi, uv) not in mapa:
                mapa[(vi, uv)] = len(usados)
                usados.append(vi)
    return nombre, [pv[i] for i in usados]


skins = []
pv = pesos_vertice(cuerpo)
me = cuerpo.data
me.calc_loop_triangles()
zonas = {}
for t in me.loop_triangles:
    zonas.setdefault(zona_cuerpo(t.center, cuerpo), []).append(t)
for z, tris in sorted(zonas.items()):
    skins.append(piezas_con_uv(cuerpo, tris, "cabeza" if z == "cabeza" else "cuerpo_" + z, pv))
# Los cuerpos de raza con pesos (transferir_pesos_razas.py)
for ob in sorted(bpy.data.objects, key=lambda o: o.name):
    if ob.type != "MESH" or not ob.name.startswith("cuerpo_") or not ob.vertex_groups:
        continue
    raza = ob.name.split("_", 1)[1]
    m2 = ob.data
    m2.calc_loop_triangles()
    marcadas = m2.attributes.get("zona")
    zonas = {}
    for t in m2.loop_triangles:
        zonas.setdefault(NOMBRES_ZONA[marcadas.data[t.polygon_index].value] if marcadas else zona_cuerpo(t.center, ob), []).append(t)
    pvr = pesos_vertice(ob)
    for z, tris in sorted(zonas.items()):
        skins.append(piezas_con_uv(ob, tris, "cabeza_" + raza if z == "cabeza" else "cuerpo_" + z + "_" + raza, pvr))
# La ropa interior, sin UV: un vertice por vertice, en el orden en que los toman sus triangulos.
rm = ropa.data
rm.calc_loop_triangles()
prv = pesos_vertice(ropa)
usados = list(dict.fromkeys(vi for t in rm.loop_triangles for vi in t.vertices))
skins.append(("ropa_interior", [prv[i] for i in usados]))

# --- Escribir ---------------------------------------------------------------------------------------------------------


def texto(s):
    b = s.encode("utf-8")
    return struct.pack("<B", len(b)) + b


out = bytearray(b"EPRG" + struct.pack("<I", 1) + struct.pack("<H", len(orden)))
for b in orden:
    local = mundo[b.name] if b.parent is None else mundo[b.parent.name].inverted() @ mundo[b.name]
    pos, rot, _ = local.decompose()
    out += texto(b.name) + struct.pack("<h", indice[b.parent.name] if b.parent else -1)
    out += struct.pack("<3f", *pos) + struct.pack("<4f", rot.x, rot.y, rot.z, rot.w) + struct.pack("<3f", 1, 1, 1)
out += struct.pack("<H", len(skins))
for nombre, verts in skins:
    out += texto(nombre) + struct.pack("<I", len(verts))
    for huesos, pesos in verts:
        out += bytes(huesos) + bytes(pesos)
out += struct.pack("<H", 0)  # sin clips
os.makedirs(os.path.dirname(DESTINO), exist_ok=True)
with open(DESTINO, "wb") as f:
    f.write(out)
print(f"Escrito {DESTINO}: {len(orden)} huesos, {len(skins)} piezas, {len(out) / 1024:.0f} KiB")
for nombre, verts in skins:
    print(f"  {nombre:20s} {len(verts)} vertices")
