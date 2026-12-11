# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# formas_cuerpo_raza.py - Da al cuerpo entero de una raza (cuerpo_<raza>, hecho en Tripo3D) las mismas formas que
# mueven las barras del editor en el humano de MPFB: genero, musculo, grasa, pecho, hombros, cintura, cadera,
# piernas, columna... Sin ellas el cuerpo de Tripo es una pieza fija y las barras solo lo ensanchan.
#
#   blender --background avatar.blend --python formas_cuerpo_raza.py -- <raza> [salida.blend]
#   blender --background avatar.blend --python exportar_avatar.py
#
# Como: cada vertice del cuerpo de Tripo toma el desplazamiento de la piel humana que tiene mas cerca (punto mas cercano
# de la superficie y pesos baricentricos), de modo que cada forma humana ya calibrada sirve. Despues:
#   - lo que queda lejos de la piel humana (cola, orejas, pelo suelto) se mueve cada vez menos (hasta 0 a 12 cm);
#   - el campo se suaviza sobre la malla de Tripo para que no queden dientes;
#   - de la cabeza hacia arriba todo se mueve igual (la cabeza va entera: ojos y pelo siguen encajando), con transicion
#     en el cuello, como en construir_barras.py.
# Genero: el cuerpo de Tripo es macho. La base de las formas ("Basis") pasa a ser el cuerpo neutro (el macho menos lo que la
# forma «masculino» le suma al humano), de modo que «femenino» y «masculino» funcionan igual que en el humano y
# con genero 100 se ve el cuerpo de Tripo tal cual lo hizo el modelo. Las posiciones originales quedan en la propiedad
# `pos_macho` del objeto, y es repetible. Cuando haya una hembra de Tripo, sus formas sustituiran a las transferidas.
import os
import sys

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.interpolate import poly_3d_calc

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from censura import coords  # noqa: E402
from censura import poner as poner_clave  # noqa: E402


def coords_malla(me):
    P = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", P)
    return P.reshape(-1, 3).astype(np.float64)


def poner_malla(me, P):
    me.vertices.foreach_set("co", P.astype(np.float32).ravel())
    me.update()

SIN_USO = {"esbelta", "robusta", "atletica", "corpulenta"}
CERCA = 0.05           # m: hasta aqui la forma entera
LEJOS = 0.12           # m: a partir de aqui, ninguna
VUELTAS = 10           # suavizado del campo sobre la malla de Tripo
CABEZA_Z = (1.46, 1.56)  # transicion cuello -> cabeza entera


def paso(x):
    x = np.clip(x, 0.0, 1.0)
    return x * x * (3 - 2 * x)


def del_cuerpo(nombre):
    if nombre.startswith("rasgo_"):
        return False
    return nombre in ("femenino", "masculino") or nombre.endswith(("_mas", "_menos", "_mas_f", "_mas_m", "_menos_f", "_menos_m"))


def vecinos(me):
    e = np.empty(len(me.edges) * 2, dtype=np.int64)
    me.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    a = np.concatenate([e[:, 0], e[:, 1]])
    b = np.concatenate([e[:, 1], e[:, 0]])
    return a, b, np.maximum(np.bincount(a, minlength=len(me.vertices)), 1).astype(np.float64)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if not args:
        raise SystemExit("Uso: -- <raza> [salida.blend]")
    raza, salida = args[0], (args[1] if len(args) > 1 else None)
    humano = bpy.data.objects["cuerpo"]
    ob = bpy.data.objects["cuerpo_" + raza]
    me = ob.data
    n = len(me.vertices)

    # El cuerpo de Tripo tal cual lo hizo el modelo (macho), aunque ya tenga formas de una pasada anterior.
    if "pos_macho" in ob and len(ob["pos_macho"]) == n * 3:
        P = np.array(ob["pos_macho"], dtype=np.float64).reshape(-1, 3)
    else:
        P = coords_malla(me)
        ob["pos_macho"] = [float(c) for c in P.ravel()]
    if me.shape_keys:
        for k in list(me.shape_keys.key_blocks)[::-1]:
            ob.shape_key_remove(k)
    poner_malla(me, P)

    # La piel humana: Basis y desplazamientos de cada forma del cuerpo.
    claves = humano.data.shape_keys.key_blocks
    mw = humano.matrix_world
    base_h = np.array([(mw @ Vector(c)) for c in coords(claves[0])]).reshape(-1, 3)
    nombres = [k.name for k in claves[1:] if k.name not in SIN_USO and del_cuerpo(k.name)]
    delta_h = {}
    giro = np.array(mw.to_3x3())
    for nombre in nombres:
        delta_h[nombre] = (coords(claves[nombre]) - coords(claves[0])) @ giro.T

    humano.data.calc_loop_triangles()
    tris = [tuple(t.vertices) for t in humano.data.loop_triangles]
    arbol = BVHTree.FromPolygons([tuple(v) for v in base_h], tris)
    idx = np.zeros((n, 3), dtype=np.int64)
    pesos = np.zeros((n, 3))
    dist = np.zeros(n)
    for i in range(n):
        loc, _, t, d = arbol.find_nearest(Vector(P[i]))
        if loc is None:
            idx[i] = (0, 0, 0)
            dist[i] = 1e3
            continue
        v = tris[t]
        w = poly_3d_calc([Vector(base_h[j]) for j in v], loc)
        idx[i], pesos[i], dist[i] = v, w, d
    cerca = 1.0 - paso((dist - CERCA) / (LEJOS - CERCA))
    print(f"cuerpo_{raza}: {n} vertices; a menos de {CERCA * 100:.0f} cm de la piel humana: {int((dist < CERCA).sum())}, "
          f"sin forma (mas de {LEJOS * 100:.0f} cm): {int((dist > LEJOS).sum())}")

    a, b, grado = vecinos(me)
    z = P[:, 2]
    cabeza = paso((z - CABEZA_Z[0]) / (CABEZA_Z[1] - CABEZA_Z[0]))[:, None]
    alta_h = base_h[:, 2] > CABEZA_Z[1]
    deltas = {}
    for nombre in nombres:
        D = (delta_h[nombre][idx] * pesos[:, :, None]).sum(axis=1) * cerca[:, None]
        for _ in range(VUELTAS):
            s = np.zeros_like(D)
            np.add.at(s, a, D[b])
            D = D * 0.4 + (s / grado[:, None]) * 0.6
        # La cabeza va entera: la media de lo que se mueve la del humano.
        entera = delta_h[nombre][alta_h].mean(axis=0)
        deltas[nombre] = D * (1 - cabeza) + entera * cabeza
    # Neutro = macho menos lo que «masculino» le suma: con genero 100 sale el cuerpo de Tripo tal cual.
    neutro = P - deltas["masculino"]
    poner_malla(me, neutro)
    ob.shape_key_add(name="Basis", from_mix=False)
    for nombre in nombres:
        k = ob.shape_key_add(name=nombre, from_mix=False)
        poner_clave(k, neutro + deltas[nombre])
        k.value = 0.0
    for nombre in nombres:
        m = np.linalg.norm(deltas[nombre], axis=1)
        print("FORMA", nombre, "mayor mm", round(float(m.max()) * 1000, 1), "movidos", int((m > 5e-4).sum()))
    print("formas:", len(me.shape_keys.key_blocks) - 1)
    if salida:
        bpy.ops.wm.save_as_mainfile(filepath=salida)
        print("guardado", salida)
    else:
        bpy.ops.wm.save_mainfile()


main()
