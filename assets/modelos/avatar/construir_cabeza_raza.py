# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Mete en avatar.blend la cabeza entera que Tripo3D hizo de una raza (cabeza y cuello) como la pieza
# `cabeza_<raza>`, ya a la medida del juego y con su cuello unido al del cuerpo. El juego la pone en
# lugar de la cabeza humana (la zona "cabeza" del cuerpo) en las razas hibridas.
#
#   blender --background avatar.blend --python construir_cabeza_raza.py -- <raza> <cabeza.glb> [salida.blend]
#
# Que hace (los numeros de cada raza estan en RAZAS):
#   1. Escala la cabeza con un factor unico (no se estira: un gato sigue siendo un gato), con los ojos a
#      la altura de los ojos del humano y la nuca donde esta la nuca del humano.
#   2. Ajusta su cuello al del cuerpo: misma linea central y mismo grosor entre CORTE y la barbilla,
#      y lo corta en CORTE, dentro del cuello del cuerpo.
#   3. La reduce a unos TRIS triangulos (colapso de aristas, que conserva las UV).
# Es repetible: sustituye la pieza si ya existia. No toca el cuerpo ni sus formas.
import sys

import bpy
import bmesh
import numpy as np
from mathutils.kdtree import KDTree

RAZAS = {
    "felino": dict(
        escala=0.29,       # de la cabeza de Tripo (alto 1) al juego
        ojos_z=0.600,      # altura de los ojos en el GLB
        nuca_y=0.300,      # y de la nuca a la altura de los ojos en el GLB
        barbilla_z=0.235,  # y de la barbilla en el GLB
    ),
}

OJOS_JUEGO_Z = 1.679   # altura de los ojos del humano del juego
NUCA_JUEGO_Y = 0.052   # y de su nuca
CORTE = 1.500          # el cuello se corta aqui, dentro del cuello del cuerpo
CORTE_CABEZA = 1.563    # la cabeza se corta aqui: su cuello de Tripo es una lamina hueca y se descarta; el del cuerpo sube hasta aqui
ZONA_CABEZA = 1.575    # desde aqui el cuerpo es "cabeza" (no se dibuja en las razas hibridas)
HOLGURA = 0.92         # el cuello nuevo va por dentro del del cuerpo (que se sigue viendo): no se pelean al pintar
VECINOS = 24           # vertices del cuerpo de los que cada vertice de la cabeza hereda las formas
# Formas del cuerpo que la cabeza entera no hereda: las complexiones (el juego mezcla las barras sueltas), las
# de la cara y la raza del humano (esta cabeza ya trae la suya) y las orejas humanas.
SIN_FORMA = {"esbelta", "robusta", "atletica", "corpulenta", "orejas_ocultas", "redonda", "alargada", "angulosa", "cuadrada", "corazon"}
# Lo que se esconde del cuerpo: el mentón y el cuello alto humanos se meten en un tubo de 5 cm de radio, para que
# no asomen bajo la barbilla de la cabeza nueva.
OCULTA_DESDE, OCULTA_HASTA = 1.505, 1.530
OCULTA_RADIO = 0.05
OCULTA_CENTRO_Y = -0.036
BASE_CRANEO = (0.062, 0.105, -0.026)   # semiejes x, y y centro y de la base de la cabeza (z 1.57)
TRIS = 20000
COLECCION = "rostro"


def paso(x):
    x = min(max(x, 0.0), 1.0)
    return x * x * (3 - 2 * x)


def parametros():
    a = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if len(a) < 2:
        raise SystemExit("Uso: -- <raza> <cabeza.glb> [salida.blend]")
    return a[0], a[1], (a[2] if len(a) > 2 else None)


def cortes(P, lo, hi, paso_z=0.005):
    """Centro y semianchos del cuello por alturas: lista de (z, cx, cy, ax, ay)."""
    out = []
    for z0 in np.arange(lo, hi, paso_z):
        s = P[(P[:, 2] >= z0) & (P[:, 2] < z0 + paso_z) & (np.abs(P[:, 0]) < 0.075)]
        if len(s) < 6:
            continue
        out.append((z0 + paso_z / 2, 0.0, (s[:, 1].min() + s[:, 1].max()) / 2, (s[:, 0].max() - s[:, 0].min()) / 2, (s[:, 1].max() - s[:, 1].min()) / 2))
    return np.array(out)


def main():
    raza, ruta, salida = parametros()
    ref = RAZAS[raza]
    nombre = "cabeza_" + raza
    cuerpo = bpy.data.objects["cuerpo"]
    base = np.array([v.co[:] for v in cuerpo.data.shape_keys.key_blocks["Basis"].data])

    # Importa y pasa a coordenadas del juego.
    antes = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=ruta)
    obj = [o for o in bpy.data.objects if o not in antes and o.type == "MESH"][0]
    me = obj.data
    mw = obj.matrix_world
    V = np.array([(mw @ v.co)[:] for v in me.vertices])
    s = ref["escala"]
    G = np.empty_like(V)
    G[:, 0] = V[:, 0] * s
    G[:, 1] = (V[:, 1] - ref["nuca_y"]) * s + NUCA_JUEGO_Y
    G[:, 2] = (V[:, 2] - ref["ojos_z"]) * s + OJOS_JUEGO_Z
    chin = (ref["barbilla_z"] - ref["ojos_z"]) * s + OJOS_JUEGO_Z
    print("barbilla del busto en el juego z =", round(chin, 3), " cima", round((V[:, 2].max() - ref["ojos_z"]) * s + OJOS_JUEGO_Z, 3))

    # El cuello: de la barbilla para abajo, igual que el del cuerpo.
    cuello_cuerpo = cortes(base, CORTE, chin, 0.005)
    cuello_cabeza = cortes(G, CORTE, chin - 0.005, 0.005)
    print("cortes del cuello: cuerpo", len(cuello_cuerpo), "cabeza", len(cuello_cabeza))
    zs = cuello_cabeza[:, 0]
    for i in range(len(G)):
        z = G[i, 2]
        if z >= chin - 0.002:
            continue
        w = paso((chin + 0.025 - z) / 0.025)  # la zona de la barbilla se funde con la cabeza
        zc = min(max(z, zs.min()), zs.max())
        cab = np.array([np.interp(zc, zs, cuello_cabeza[:, k]) for k in (2, 3, 4)])
        zq = min(max(z, cuello_cuerpo[:, 0].min()), cuello_cuerpo[:, 0].max())
        cue = np.array([np.interp(zq, cuello_cuerpo[:, 0], cuello_cuerpo[:, k]) for k in (2, 3, 4)])
        rx = cue[1] * HOLGURA / max(cab[1], 1e-4)
        ry = cue[2] * HOLGURA / max(cab[2], 1e-4)
        G[i, 0] *= 1 + w * (rx - 1)
        G[i, 1] = cab[0] + (G[i, 1] - cab[0]) * (1 + w * (ry - 1)) + w * (cue[0] - cab[0])

    # Se corta por abajo y se reduce.
    for i, v in enumerate(me.vertices):
        v.co = G[i]
    obj.matrix_world.identity()
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < CORTE_CABEZA], context="VERTS")
    bm.to_mesh(me)
    bm.free()
    tris = sum(len(p.vertices) - 2 for p in me.polygons)
    print("tras el corte:", tris, "triangulos")
    obj.name = nombre
    me.name = nombre
    mod = obj.modifiers.new("reducir", "DECIMATE")
    mod.decimate_type = "COLLAPSE"
    mod.ratio = min(1.0, TRIS / tris)
    mod.use_collapse_triangulate = True
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier="reducir")
    print("reducida a", sum(len(p.vertices) - 2 for p in me.polygons), "triangulos")
    for p in me.polygons:
        p.use_smooth = True

    # Las formas del cuerpo: cada vertice hereda lo que se mueven los vertices del cuerpo que tiene cerca.
    verts = np.array([v.co[:] for v in me.vertices])
    arbol = KDTree(len(base))
    for i, p in enumerate(base):
        arbol.insert(p, i)
    arbol.balance()
    cerca = [arbol.find_n(v, VECINOS) for v in verts]
    cuales = np.array([[i for _, i, _ in c] for c in cerca])
    peso = 1.0 / (np.array([[d for _, _, d in c] for c in cerca]) + 0.004) ** 4
    peso /= peso.sum(axis=1, keepdims=True)
    obj.shape_key_add(name="Basis")
    puestas = 0
    for clave in cuerpo.data.shape_keys.key_blocks[1:]:
        if clave.name in SIN_FORMA or clave.name.startswith("craneo_") or clave.name == "cabeza_oculta":
            continue
        delta = np.array([c[:] for c in (d.co for d in clave.data)]) - base
        sigue = (delta[cuales] * peso[..., None]).sum(axis=1)
        if np.linalg.norm(sigue, axis=1).max() < 0.001:
            continue  # menos de un milimetro: no se ve y ocupa
        k = obj.shape_key_add(name=clave.name, from_mix=False)
        k.data.foreach_set("co", (verts + sigue).astype(np.float32).ravel())
        k.value = 0.0
        puestas += 1
    print("formas heredadas:", puestas)

    # La forma "cabeza_oculta" del cuerpo: el menton humano y el cuello alto se meten en un tubo.
    claves = cuerpo.data.shape_keys.key_blocks
    if "cabeza_oculta" in claves:
        cuerpo.shape_key_remove(claves["cabeza_oculta"])
    oculta = cuerpo.shape_key_add(name="cabeza_oculta", from_mix=False)
    meta = base.copy()
    w = np.clip((base[:, 2] - OCULTA_DESDE) / (OCULTA_HASTA - OCULTA_DESDE), 0.0, 1.0)
    w = w * w * (3 - 2 * w)
    # El tubo se ensancha de la seccion del cuello a la de la base del craneo (elipse), y los vertices que
    # quedan fuera se recortan a ella: asi el cuello sube liso hasta la cabeza, como en un animal.
    u = np.clip((base[:, 2] - OCULTA_DESDE) / (ZONA_CABEZA - OCULTA_DESDE), 0.0, 1.0)
    u = u * u * (3 - 2 * u)
    ex = OCULTA_RADIO + u * (BASE_CRANEO[0] - OCULTA_RADIO)
    ey = OCULTA_RADIO + u * (BASE_CRANEO[1] - OCULTA_RADIO)
    cy = OCULTA_CENTRO_Y + u * (BASE_CRANEO[2] - OCULTA_CENTRO_Y)
    dx = base[:, 0]
    dy = base[:, 1] - cy
    r = np.maximum(np.hypot(dx / ex, dy / ey), 1e-6)
    k = np.minimum(1.0, 1.0 / r)
    meta[:, 0] = base[:, 0] + w * (dx * k - dx)
    meta[:, 1] = base[:, 1] + w * (cy + dy * k - base[:, 1])
    oculta.data.foreach_set("co", meta.astype(np.float32).ravel())
    oculta.value = 0.0
    print("cabeza_oculta: mueve", int((np.linalg.norm(meta - base, axis=1) > 1e-4).sum()), "vertices del cuerpo")

    # Sustituye una anterior y la pone en su coleccion.
    for o in list(bpy.data.objects):
        if o.name.startswith(nombre + ".") or (o.name == nombre and o is not obj):
            bpy.data.objects.remove(o)
    for c in list(obj.users_collection):
        c.objects.unlink(obj)
    col = bpy.data.collections.get(COLECCION) or bpy.data.collections.new(COLECCION)
    if col.name not in bpy.context.scene.collection.children:
        bpy.context.scene.collection.children.link(col)
    col.objects.link(obj)
    if salida:
        bpy.ops.wm.save_as_mainfile(filepath=salida)
        print("guardado", salida)


main()
