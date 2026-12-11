# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# transferir_pesos_razas.py - Pesos de piel para el cuerpo entero de las razas (cuerpo_<raza>, construir_cuerpo_raza.py),
# a partir de los del cuerpo humano que dejo transferir_pesos.py. Todos los cuerpos de raza comparten altura, sitio y A-pose
# con el humano, asi que cada vertice toma los pesos de la piel humana que tiene mas cerca (varios vecinos, ponderados por
# distancia), se alisan por las aristas y se quedan en 4 huesos. No toca avatar.blend: abre
# referencias/rig_tripo/avatar_pesos.blend, trae los cuerpos de avatar.blend y guarda
# referencias/rig_tripo/razas_pesos.blend.
#
#   blender --background referencias/rig_tripo/avatar_pesos.blend --python transferir_pesos_razas.py -- [raza ...]
#
# Sin argumentos hace todas las razas (cuerpo_felino, cuerpo_felino_h, cuerpo_canido...).
# Limites: la cola, las orejas y el hocico no tienen huesos propios en el esqueleto humano y toman los del cuerpo que
# tienen debajo (columna, cabeza); sus huesos llegaran con el esqueleto de cada raza.

import os
import sys

import bpy
import bmesh
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from suavizar_pesos import suavizar  # noqa: E402
from pulir_pesos import pulir  # noqa: E402
from mathutils.kdtree import KDTree

AQUI = os.path.dirname(os.path.abspath(__file__))
AVATAR = os.path.join(AQUI, "avatar.blend")
SALIDA = os.path.join(AQUI, "referencias", "rig_tripo", "razas_pesos.blend")
VECINOS = 8
SUAVIZADO = 2        # vueltas de alisado por las aristas
MAX_HUESOS = 4
MINIMO = 0.02


def log(*a):
    print("T", *a, flush=True)


def verts(o):
    P = np.empty(len(o.data.vertices) * 3)
    o.data.vertices.foreach_get("co", P)
    return P.reshape(-1, 3)


arm = bpy.data.objects["esqueleto"]
humano = bpy.data.objects["cuerpo"]
huesos = [b.name for b in arm.data.bones]
indice = {n: i for i, n in enumerate(huesos)}
grupos = {g.index: g.name for g in humano.vertex_groups}
HV = verts(humano)
WH = np.zeros((len(HV), len(huesos)))
for v in humano.data.vertices:
    for g in v.groups:
        WH[v.index, indice[grupos[g.group]]] = g.weight
kd = KDTree(len(HV))
for i, c in enumerate(HV):
    kd.insert(c, i)
kd.balance()

# --- traer los cuerpos de raza de avatar.blend ---------------------------------------------------------------------------
pedidas = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
with bpy.data.libraries.load(AVATAR, link=False) as (src, dst):
    nombres = [n for n in src.objects if n.startswith("cuerpo_") and (not pedidas or n[7:] in pedidas or n in pedidas)]
    dst.objects = nombres
razas = [o for o in dst.objects if o is not None]
for o in razas:
    bpy.context.scene.collection.objects.link(o)
log("razas:", [o.name for o in razas])


def alisar(W, me, vueltas):
    n = len(me.vertices)
    vecinos = [[] for _ in range(n)]
    for e in me.edges:
        a, b = e.vertices
        vecinos[a].append(b)
        vecinos[b].append(a)
    for _ in range(vueltas):
        N = W.copy()
        for i in range(n):
            if vecinos[i]:
                N[i] = 0.5 * W[i] + 0.5 * W[vecinos[i]].mean(0)
        W = N
    return W


def limitar(W):
    for i in range(len(W)):
        fila = W[i]
        if np.count_nonzero(fila) > MAX_HUESOS:
            corte = np.sort(fila)[-MAX_HUESOS]
            fila[fila < corte] = 0
        fila[fila < MINIMO] = 0
        W[i] = fila / fila.sum() if fila.sum() > 0 else fila
    return W


def girar_a(a, b):
    """Rotacion (3x3) que lleva la direccion unitaria a a la b."""
    v = np.cross(a, b)
    c = float(a @ b)
    if np.linalg.norm(v) < 1e-9:
        return np.eye(3)
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K / (1 + c)


def eje_pca(Q):
    m = Q.mean(0)
    d = np.linalg.svd(Q - m, full_matrices=False)[2][0]
    return d if d[2] < 0 else -d  # hacia abajo


def alinear_brazos(P):
    """Las razas cuelgan los brazos en otro angulo que el humano: se giran, solo para buscar los pesos, hasta el eje del
    brazo humano (con un fundido cerca del hombro para no abrir el torso)."""
    Q = P.copy()
    for lado in (1, -1):
        sg = "l" if lado == 1 else "r"
        pivote = np.array(arm.data.bones[f"upperarm_{sg}"].head_local)
        mano = np.array(arm.data.bones[f"hand_{sg}"].tail_local)
        objetivo = (mano - pivote) / np.linalg.norm(mano - pivote)
        esta = (P[:, 0] * lado > 0.22) & (P[:, 2] > 0.70)
        if esta.sum() < 50:
            continue
        propio = eje_pca(P[esta] - pivote)
        R = girar_a(propio, objetivo)
        d = np.linalg.norm(P - pivote, axis=1)
        k = np.clip(d / 0.15, 0, 1)
        k = k * k * (3 - 2 * k)
        # el giro entra poco a poco hacia fuera del torso y hacia abajo del hombro (sin borde duro que parta los pesos)
        mx = np.clip((P[:, 0] * lado - 0.14) / 0.12, 0, 1)
        mz = np.clip((P[:, 2] - 0.62) / 0.12, 0, 1)
        m = (mx * mx * (3 - 2 * mx)) * (mz * mz * (3 - 2 * mz)) * k
        giro = (R @ (P - pivote).T).T + pivote
        Q = Q + (giro - P) * m[:, None]
    return Q


for o in razas:
    P0 = verts(o)
    P = alinear_brazos(P0)
    W = np.zeros((len(P), len(huesos)))
    lejos = 0
    for i, c in enumerate(P):
        cerca = kd.find_n(c, VECINOS)
        d = np.array([x[2] for x in cerca])
        idx = [x[1] for x in cerca]
        if d[0] > 0.05:
            lejos += 1
        w = 1.0 / (d + 0.01) ** 2
        W[i] = (WH[idx] * w[:, None]).sum(0) / w.sum()
    W = limitar(alisar(W, o.data, SUAVIZADO))
    aristas = np.array([[e.vertices[0], e.vertices[1]] for e in o.data.edges])
    W = suavizar(W, P0, aristas, huesos, arm)
    W = pulir(W, P, aristas, huesos, arm, log)   # P: el cuerpo con el brazo alineado al esqueleto humano
    for g in list(o.vertex_groups):
        o.vertex_groups.remove(g)
    gr = {i: o.vertex_groups.new(name=huesos[i]) for i in np.nonzero(W.sum(0) > 0)[0]}
    for v in range(len(P)):
        for i in np.nonzero(W[v])[0]:
            gr[i].add([v], float(W[v, i]), "REPLACE")
    for m in [m for m in o.modifiers if m.type == "ARMATURE"]:
        o.modifiers.remove(m)
    o.modifiers.new("Esqueleto", "ARMATURE").object = arm
    o.parent = arm
    log(f"{o.name}: {len(P)} vertices, {lejos} a mas de 5 cm de la piel humana, influencias medias {np.count_nonzero(W, axis=1).mean():.2f}")

bpy.ops.wm.save_as_mainfile(filepath=SALIDA)
log("guardado", SALIDA)
