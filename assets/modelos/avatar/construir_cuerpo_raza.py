# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Mete en avatar.blend el cuerpo entero que Tripo3D hizo de una raza, como el objeto `cuerpo_<raza>`, ya a la
# medida del humano de MPFB (misma altura, misma A-pose, mismo sitio) para que la ropa y los cinturones de
# las zonas de exportar_avatar.py le valgan. No lleva formas ni esqueleto: es una pieza fija.
#
#   blender --background avatar.blend --python construir_cuerpo_raza.py -- <raza> <cuerpo.glb> [salida.blend]
#
# Que hace:
#   1. Escala el modelo (1 de alto, orejas incluidas) a ESCALA, lo apoya en el suelo y lo pone donde esta el
#      torso del humano.
#   2. Suaviza el abdomen y el pecho (los abdominales y los pezones que trae Tripo no se pueden quitar con una
#      barra): alisado de Laplace con un peso que baja suave en los bordes de la zona.
#   3. Suelda los vertices que Tripo parte en las costuras de UV y reduce a unos TRIS triangulos, sin tocar la
#      cara ni las manos mas de lo justo (se reducen por separado).
#   4. Guarda las alturas de las zonas del cuerpo (zona_*) como propiedades, para el exportador.
# Es repetible: sustituye el objeto si ya existia. No toca el cuerpo humano.
import os
import sys

import bpy
import bmesh
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from uv_pelaje import uv_caja  # noqa: E402

ESCALA = 1.80          # de 1 de alto (Tripo) a la figura de 1,80 m del juego
SUELO = 0.029          # los pies del humano de MPFB empiezan aqui
DESPLAZA_Y = -0.07     # el torso de Tripo queda mas atras que el del humano
TRIS_RESTO = 15000     # el cuerpo sin cara ni manos
TRIS_CARA = 14000
TRIS_MANOS = 5000
SUAVE_ZONA = (0.99, 1.43)      # altura (m) del abdomen y el pecho
SUAVE_ANCHO = 0.17             # |x| hasta aqui
SUAVE_VUELTAS = 40
SUAVE_FUERZA = 0.55
# Zonas del cuerpo (las que usa exportar_avatar.zona_cuerpo)
ZONAS = dict(zona_cabeza=1.53, zona_cuello=1.45, zona_cinturon=[0.954, 1.035], zona_piernas=0.99, zona_botas=0.135,
             zona_brazo_x=0.205, zona_munecas_z=1.04, zona_manos_min_z=0.75)
COLECCION = "cuerpo_raza"


def paso(x):
    x = np.clip(x, 0.0, 1.0)
    return x * x * (3 - 2 * x)


def parametros():
    a = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if len(a) < 2:
        raise SystemExit("Uso: -- <raza> <cuerpo.glb> [salida.blend]")
    return a[0], a[1], (a[2] if len(a) > 2 else None)


def coords(me):
    P = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", P)
    return P.reshape(-1, 3).astype(np.float64)


def poner(me, P):
    me.vertices.foreach_set("co", P.astype(np.float32).ravel())
    me.update()


def suavizar(me, zona=SUAVE_ZONA, ancho_max=SUAVE_ANCHO, vueltas=SUAVE_VUELTAS, fuerza=SUAVE_FUERZA):
    P = coords(me)
    alto, ancho = P[:, 2], np.abs(P[:, 0])
    # Peso: 1 dentro de la zona, baja suave a 0 en 6 cm por cada lado
    w = paso(1.0 - np.maximum(np.maximum(zona[0] - alto, alto - zona[1]), 0.0) / 0.06)
    w *= paso(1.0 - np.maximum(ancho - ancho_max, 0.0) / 0.04)
    w *= fuerza
    e = np.empty(len(me.edges) * 2, dtype=np.int64)
    me.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    a = np.concatenate([e[:, 0], e[:, 1]])
    b = np.concatenate([e[:, 1], e[:, 0]])
    grado = np.bincount(a, minlength=len(P)).astype(np.float64)
    for _ in range(vueltas):
        s = np.zeros_like(P)
        np.add.at(s, a, P[b])
        media = s / np.maximum(grado, 1)[:, None]
        P = P + (media - P) * w[:, None]
    poner(me, P)
    return int((w > 0.01).sum())





def main():
    raza, ruta, salida = parametros()
    nombre = "cuerpo_" + raza
    for o in list(bpy.data.objects):  # sustituye uno anterior
        if o.name == nombre or o.name.startswith(nombre + "."):
            bpy.data.objects.remove(o)
    antes = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=ruta)
    obj = [o for o in bpy.data.objects if o not in antes and o.type == "MESH"][0]
    me = obj.data
    mw = obj.matrix_world
    P = np.array([(mw @ v.co)[:] for v in me.vertices])
    obj.matrix_world.identity()
    P *= ESCALA
    P[:, 1] += DESPLAZA_Y
    P[:, 2] += SUELO
    poner(me, P)
    print("cuerpo:", len(me.vertices), "vertices", sum(len(p.vertices) - 2 for p in me.polygons), "triangulos; alto", round(P[:, 2].max(), 3))

    # Soldar las costuras de UV y suavizar.
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bm.to_mesh(me)
    bm.free()
    print("tras soldar:", len(me.vertices), "vertices")
    print("suavizado en", suavizar(me), "vertices")
    # Las piernas traen un relieve granuloso (pelusa que Tripo no quita): un alisado suave.
    print("piernas:", suavizar(me, (0.25, 0.97), 0.26, 12, 0.5), "vertices")

    # Reducir en dos pasadas sobre la misma malla (sin costuras): primero el cuerpo, con la cara y las manos
    # protegidas; luego la cara y las manos hasta su parte. El grupo del modificador es lo que SE reduce.
    obj.name = nombre
    me.name = nombre
    bpy.context.view_layer.objects.active = obj

    def pasada(obj, mascara, objetivo_total):
        me = obj.data
        grupo = obj.vertex_groups.new(name="reducir")
        for i in np.nonzero(mascara)[0]:
            grupo.add([int(i)], 1.0, "REPLACE")
        tris = sum(len(p.vertices) - 2 for p in me.polygons)
        mod = obj.modifiers.new("reducir", "DECIMATE")
        mod.decimate_type = "COLLAPSE"
        mod.ratio = min(1.0, objetivo_total / tris)
        mod.vertex_group = grupo.name
        mod.use_collapse_triangulate = True
        # Se aplica sobre una copia evaluada: modifier_apply se queja del grupo en esta version de Blender.
        deps = bpy.context.evaluated_depsgraph_get()
        nueva = bpy.data.meshes.new_from_object(obj.evaluated_get(deps))
        obj.modifiers.remove(mod)
        obj.vertex_groups.remove(grupo)
        viejo = obj.data
        obj.data = nueva
        bpy.data.meshes.remove(viejo)
        nueva.name = nombre
        return nueva

    def mascaras(me):
        P = coords(me)
        cara = P[:, 2] >= ZONAS["zona_cabeza"] - 0.02
        manos = (np.abs(P[:, 0]) > 0.42) & ~cara
        return cara, manos

    cara, manos = mascaras(me)
    tris = sum(len(p.vertices) - 2 for p in me.polygons)
    fijo = int(sum(len(p.vertices) - 2 for p in me.polygons if all((cara | manos)[v] for v in p.vertices)))
    me = pasada(obj, ~(cara | manos), fijo + TRIS_RESTO)
    cara, manos = mascaras(me)
    actual = sum(len(p.vertices) - 2 for p in me.polygons)
    resto = int(sum(len(p.vertices) - 2 for p in me.polygons if not any((cara | manos)[v] for v in p.vertices)))
    me = pasada(obj, cara | manos, resto + TRIS_CARA + TRIS_MANOS)
    unido = obj
    Q = coords(me)
    caras = np.array([Q[list(p.vertices)].mean(axis=0) for p in me.polygons])
    print("  triangulos en la cara:", int((caras[:, 2] >= ZONAS["zona_cabeza"] - 0.02).sum()), "manos:", int(((np.abs(caras[:, 0]) > 0.42) & (caras[:, 2] < 1.5)).sum()), "total", len(me.polygons))
    for p in unido.data.polygons:
        p.use_smooth = True
    uv_caja(unido.data)  # para el pelaje (uv_pelaje.py)
    for capa in [c for c in unido.data.uv_layers if c.name != "pelaje"]:
        unido.data.uv_layers.remove(capa)
    for k, v in ZONAS.items():
        unido[k] = v
    print("final:", len(unido.data.vertices), "vertices", sum(len(p.vertices) - 2 for p in unido.data.polygons), "triangulos")

    for c in list(unido.users_collection):
        c.objects.unlink(unido)
    col = bpy.data.collections.get(COLECCION) or bpy.data.collections.new(COLECCION)
    if col.name not in bpy.context.scene.collection.children:
        bpy.context.scene.collection.children.link(col)
    col.objects.link(unido)
    if salida:
        bpy.ops.wm.save_as_mainfile(filepath=salida)
        print("guardado", salida)


main()
