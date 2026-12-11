# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# transferir_pesos.py - Pasa los pesos de piel de los humanos rigados en Tripo3D (preset UE5 Mannequin,
# referencias/rig_tripo/) al cuerpo del avatar. NO toca avatar.blend: abre una copia en memoria y guarda
# referencias/rig_tripo/avatar_pesos.blend con el cuerpo, la ropa interior y el esqueleto ya en la pose de
# reposo del avatar, con grupos de vertices por hueso.
#
#   blender --background --python transferir_pesos.py
#
# Como funciona:
#  1. Cada humano de Tripo se escala a la altura del avatar y se lleva a su pose: brazos y piernas se giran
#     hasta los ejes de los del avatar (el avatar lleva los brazos ~50 grados hacia delante).
#  2. Cada vertice del cuerpo toma los pesos de la piel de Tripo mas cercana (media ponderada por la
#     distancia de los vertices de esa cara).
#  3. Se promedian el hombre y la mujer, se suaviza un poco, se dejan 4 huesos por vertice y se normaliza.
#  4. La ropa interior copia los pesos del vertice del cuerpo mas cercano.
# Los huesos de giro (twist) de Tripo salen sin pesos y se descartan.

import math
import os
import sys

import bpy
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from suavizar_pesos import suavizar  # noqa: E402
from pulir_pesos import pulir  # noqa: E402
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

AQUI = os.path.dirname(os.path.abspath(bpy.data.filepath or __file__))
RIG = os.path.join(AQUI, "referencias", "rig_tripo")
ORIGEN = {"hombre": os.path.join(RIG, "humano_hombre_rig.glb"), "mujer": os.path.join(RIG, "humano_mujer_rig.glb")}
SALIDA = os.path.join(RIG, "avatar_pesos.blend")
ALTURA = (0.029, 1.792)   # suelas y coronilla del cuerpo del avatar
SUAVIZADO = (0.5, 0.5)    # vueltas de suavizado de pesos
MAX_HUESOS = 4
# m: fondo (Y) de los ejes de la pierna. El esqueleto de Tripo los trae 5-8 cm demasiado adelante (la rodilla pegada a la piel y el
# tobillo fuera de ella): al doblar, toda la rodilla quedaba detras del eje, se plegaba sobre si misma y dejaba la rotula colgando.
# La cadera (thigh) no se mueve: llevarla atras ahonda el pliegue de la ingle. Si algun dia se usa SolveTwoBoneIK con este rig, el polo de la
# rodilla tiene que ir delante (en reposo la rodilla queda 3 cm detras de la linea cadera-tobillo).
PIERNA_Y = {"calf": 0.0, "foot": -0.010}
RADIO_BRAZO = (0.06, 0.15)   # m: el brazo conserva su peso hasta 7,5 cm de su eje (el del avatar) y lo pierde del todo a 11 cm


def log(*a):
    print("T", *a, flush=True)


def verts(o):
    c = np.empty(len(o.data.vertices) * 3)
    o.data.vertices.foreach_get("co", c)
    m = np.array(o.matrix_world)
    return c.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3]


def eje(P, vueltas=4):
    """Direccion principal (hacia abajo) de una nube de puntos alargada, quitando los puntos lejanos del eje."""
    Q = P
    for _ in range(vueltas):
        m = Q.mean(0)
        _, v = np.linalg.eigh(np.cov((Q - m).T))
        d = v[:, -1]
        if d[2] > 0:
            d = -d
        rel = P - m
        Q = P[np.linalg.norm(rel - np.outer(rel @ d, d), axis=1) < 0.075]
    return d


# ---------- el cuerpo del avatar ----------
bpy.ops.wm.open_mainfile(filepath=os.path.join(AQUI, "avatar.blend"))
cuerpo = bpy.data.objects["cuerpo"]
conservar = {"cuerpo", "ropa_interior"}
for o in list(bpy.data.objects):
    if o.name not in conservar:
        bpy.data.objects.remove(o)
if cuerpo.data.shape_keys:
    for k in cuerpo.data.shape_keys.key_blocks:
        k.value = 0
BV = verts(cuerpo)
log("cuerpo", len(BV), "vertices", BV.min(0).round(3), BV.max(0).round(3))
def seg_dir(P, lo, hi, t, d0, m0):
    """Direccion (hacia abajo) de los puntos de la nube cuya coordenada t cae en [lo, hi]."""
    Q = P[(t >= lo) & (t <= hi)]
    return eje(Q, 3), Q


# brazo del avatar (lado +X), cortado por distancia a la punta de los dedos
brazo = BV[(BV[:, 0] > 0.25) & (BV[:, 2] > 0.85) & (BV[:, 2] < 1.45)]
d_brazo = eje(brazo)
m0 = brazo.mean(0)
t_br = (brazo - m0) @ d_brazo
punta = t_br.max()
cerca = np.linalg.norm((brazo - m0) - np.outer(t_br, d_brazo), axis=1) < 0.1
seg = {}
for nombre, (a1, a2) in {"mano": (0.0, 0.19), "ante": (0.19, 0.45), "alto": (0.45, 0.80)}.items():
    Q = brazo[cerca & (t_br >= punta - a2) & (t_br <= punta - a1)]
    seg[nombre] = (eje(Q, 3), Q)
d_alto, d_ante = seg["alto"][0], seg["ante"][0]
d_mano = d_ante   # la mano sigue al antebrazo; su giro sobre el eje se busca despues
MANO_AV = seg["mano"][1]
pierna = BV[(BV[:, 0] > 0.02) & (BV[:, 2] > 0.15) & (BV[:, 2] < 0.80)]
d_muslo = d_pant = eje(pierna)   # las piernas del avatar van casi rectas
log("brazo: alto", d_alto.round(2), "ante", d_ante.round(2), "mano", d_mano.round(2), "| pierna", d_muslo.round(2))
M = np.array([-1, 1, 1])
EJES = {"l": {"upperarm": d_alto, "lowerarm": d_ante, "hand": d_mano, "thigh": d_muslo, "calf": d_pant},
        "r": {k: v * M for k, v in {"upperarm": d_alto, "lowerarm": d_ante, "hand": d_mano, "thigh": d_muslo, "calf": d_pant}.items()}}


# ---------- un humano de Tripo, a escala y en la pose del avatar ----------
def preparar(ruta):
    antes = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=ruta)
    nuevos = set(bpy.data.objects) - antes
    arm = next(o for o in nuevos if o.type == "ARMATURE")
    mesh = next(o for o in nuevos if o.type == "MESH" and o.name.startswith("tripo"))
    for o in nuevos:
        if o not in (arm, mesh):
            bpy.data.objects.remove(o)
    for o in (mesh, arm):
        m = o.matrix_world.copy()
        o.parent = None
        o.matrix_world = m
    P = verts(mesh)
    k = (ALTURA[1] - ALTURA[0]) / (P[:, 2].max() - P[:, 2].min())
    torso_t = P[(P[:, 2] > 0.5 * P[:, 2].max()) & (P[:, 2] < 0.75 * P[:, 2].max()) & (abs(P[:, 0]) < 0.1)]
    torso_a = BV[(BV[:, 2] > 1.1) & (BV[:, 2] < 1.4) & (abs(BV[:, 0]) < 0.18)]
    cy_t = (torso_t[:, 1].min() + torso_t[:, 1].max()) / 2 * k
    cy_a = (torso_a[:, 1].min() + torso_a[:, 1].max()) / 2
    t = Vector((-(P[:, 0].min() + P[:, 0].max()) / 2 * k, cy_a - cy_t, ALTURA[0] - P[:, 2].min() * k))
    M = Matrix.Translation(t) @ Matrix.Scale(k, 4)
    for o in (mesh, arm):
        o.matrix_world = M @ o.matrix_world
    bpy.ops.object.select_all(action="DESELECT")
    for o in (mesh, arm):
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    mesh.parent = arm
    mesh.matrix_parent_inverse = Matrix()
    bpy.context.view_layer.update()
    return arm, mesh, k


def alinear(arm, hueso, objetivo):
    """Gira el hueso (y lo que cuelga de el) sobre su cabeza hasta que apunte a `objetivo`."""
    pb = arm.pose.bones[hueso]
    cab = pb.head.copy()
    actual = (pb.tail - pb.head).normalized()
    R = actual.rotation_difference(Vector(objetivo).normalized()).to_matrix().to_4x4()
    pb.matrix = Matrix.Translation(cab) @ R @ Matrix.Translation(-cab) @ pb.matrix
    bpy.context.view_layer.update()


def poner_pose(arm, mesh, W, nombres):
    for lado in ("l", "r"):
        for h in ("upperarm", "lowerarm", "hand", "thigh", "calf"):
            alinear(arm, f"{h}_{lado}", EJES[lado][h])
    # la mano: se prueba cada giro sobre su eje y se queda el que mas se parece a la del avatar
    dg = bpy.context.evaluated_depsgraph_get()
    for lado in ("l", "r"):
        pb = arm.pose.bones[f"hand_{lado}"]
        base = pb.matrix.copy()
        eje_h = (pb.tail - pb.head).normalized()
        cab = pb.head.copy()
        # vertices de la mano de Tripo: los que pesan sobre la mano o los dedos
        cols = [i for i, n in enumerate(nombres) if n.endswith("_" + lado) and (n.startswith("hand") or n.split("_")[0] in ("index", "middle", "ring", "pinky", "thumb"))]
        mano_t = np.where(W[:, cols].sum(1) > 0.5)[0]
        objetivo = MANO_AV * np.array([1 if lado == "l" else -1, 1, 1])
        mejor = (1e9, 0)
        for ang in range(0, 360, 15):
            R = Matrix.Rotation(math.radians(ang), 4, eje_h)
            pb.matrix = Matrix.Translation(cab) @ R @ Matrix.Translation(-cab) @ base
            bpy.context.view_layer.update()
            me = mesh.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
            pos = np.empty(len(me.vertices) * 3)
            me.vertices.foreach_get("co", pos)
            pos = pos.reshape(-1, 3)[mano_t]
            mesh.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh_clear()
            sub = objetivo[::2] - objetivo.mean(0)
            pos = pos - pos.mean(0)
            dd = np.linalg.norm(sub[:, None, :] - pos[None, ::3, :], axis=2)
            costo = dd.min(1).mean() + dd.min(0).mean()
            if costo < mejor[0]:
                mejor = (costo, ang)
        R = Matrix.Rotation(math.radians(mejor[1]), 4, eje_h)
        pb.matrix = Matrix.Translation(cab) @ R @ Matrix.Translation(-cab) @ base
        bpy.context.view_layer.update()
        log("mano", lado, "giro", mejor[1], "distancia media", round(float(mejor[0]), 4))


def pesos_tripo(mesh, arm):
    nombres = [b.name for b in arm.data.bones]
    ind = {n: i for i, n in enumerate(nombres)}
    W = np.zeros((len(mesh.data.vertices), len(nombres)))
    for v in mesh.data.vertices:
        for g in v.groups:
            W[v.index, ind[mesh.vertex_groups[g.group].name]] = g.weight
    return nombres, W


def transferir(nombre):
    arm, mesh, k = preparar(ORIGEN[nombre])
    nombres, W = pesos_tripo(mesh, arm)
    poner_pose(arm, mesh, W, nombres)
    dg = bpy.context.evaluated_depsgraph_get()
    ev = mesh.evaluated_get(dg)
    me = ev.to_mesh()
    pos = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", pos)
    pos = pos.reshape(-1, 3)
    arbol = BVHTree.FromObject(mesh, dg)
    polys = [np.array(p.vertices) for p in me.polygons]
    out = np.zeros((len(BV), len(nombres)))
    lejos = 0
    dmax = 0.0
    for i, co in enumerate(BV):
        loc, nor, idx, dist = arbol.find_nearest(Vector(co))
        vs = polys[idx]
        w = 1.0 / (np.linalg.norm(pos[vs] - np.array(loc), axis=1) + 1e-5) ** 2
        out[i] = (W[vs] * w[:, None]).sum(0) / w.sum()
        dmax = max(dmax, dist)
        lejos += dist > 0.03
    ev.to_mesh_clear()
    log(nombre, "escala", round(k, 3), "vertices a mas de 3 cm de la piel de Tripo:", lejos, "distancia maxima", round(dmax, 3))
    return arm, mesh, nombres, out


res = {}
armaduras = {}
for n in ("hombre", "mujer"):
    arm, mesh, nombres, W = transferir(n)
    res[n] = dict(zip(nombres, W.T))
    armaduras[n] = (arm, mesh)
huesos = [b.name for b in armaduras["hombre"][0].data.bones]
Wm = np.stack([res["hombre"][h] for h in huesos], axis=1)
Wf = np.stack([res["mujer"].get(h, np.zeros(len(BV))) for h in huesos], axis=1)
log("diferencia media hombre-mujer en los pesos:", round(float(np.abs(Wm - Wf).sum(1).mean() / 2), 4))
W = (Wm + Wf) / 2

# ---------- suavizar, limitar a 4 huesos y normalizar ----------
ar = np.array([[e.vertices[0], e.vertices[1]] for e in cuerpo.data.edges])
for a in SUAVIZADO:
    suma = np.zeros_like(W)
    cuenta = np.zeros(len(W))
    np.add.at(suma, ar[:, 0], W[ar[:, 1]]); np.add.at(suma, ar[:, 1], W[ar[:, 0]])
    np.add.at(cuenta, ar[:, 0], 1); np.add.at(cuenta, ar[:, 1], 1)
    W = (1 - a) * W + a * suma / np.maximum(cuenta, 1)[:, None]
orden = np.argsort(-W, axis=1)[:, MAX_HUESOS:]
np.put_along_axis(W, orden, 0, axis=1)
W[W < 0.02] = 0
W /= np.maximum(W.sum(1), 1e-9)[:, None]
usados = np.where(W.sum(0) > 0)[0]
log("huesos con pesos:", len(usados), "de", len(huesos), "| sin peso:", [huesos[i] for i in range(len(huesos)) if i not in set(usados)])
log("vertices sin peso:", int((W.sum(1) < 0.99).sum()), "| influencias medias:", round(float((W > 0).sum(1).mean()), 2))

# ---------- el esqueleto del hombre pasa a ser el reposo del avatar ----------
arm, tmesh = armaduras["hombre"]
bpy.ops.object.select_all(action="DESELECT")
arm.select_set(True)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode="POSE")
bpy.ops.pose.select_all(action="SELECT")
bpy.ops.pose.armature_apply(selected=False)
bpy.ops.object.mode_set(mode="OBJECT")
arm.name = "esqueleto"
bpy.data.objects.remove(tmesh)
bpy.data.objects.remove(armaduras["mujer"][1])
bpy.data.objects.remove(armaduras["mujer"][0])
for o in [o for o in bpy.data.objects if o.type == "EMPTY"]:
    bpy.data.objects.remove(o)


# ---------- huesos auxiliares de rotula (el motor los mueve: engine Skeleton.cpp, kDrivenBones) ----------
# patella_<lado>: hijo del muslo, con la cabeza en la rodilla; gira la mitad que la pierna y reparte el doblez de la rodilla.
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode="EDIT")
# Los ejes de la pierna se llevan atras, dentro de la carne (PIERNA_Y). Se mueve cada hueso entero, sin girarlo, para no cambiar su
# orientacion de reposo (de ella dependen las poses del motor). La punta del pie (ball) va con el pie.
for lado in ("l", "r"):
    for nombre, y in PIERNA_Y.items():
        b = arm.data.edit_bones[f"{nombre}_{lado}"]
        atras = Vector((0, y - b.head.y, 0))
        movidos = [b] + ([arm.data.edit_bones[f"ball_{lado}"]] if nombre == "foot" else [])
        for m in movidos:
            m.use_connect = False
            for h in m.children:
                h.use_connect = False
        for m in movidos:
            m.head, m.tail = m.head + atras, m.tail + atras
for lado in ("l", "r"):
    muslo, pierna = arm.data.edit_bones[f"thigh_{lado}"], arm.data.edit_bones[f"calf_{lado}"]
    rot = arm.data.edit_bones.new(f"patella_{lado}")
    rot.head = pierna.head.copy()     # mismo eje que la rodilla: medio doblez
    rot.tail = rot.head + Vector((0, -0.05, 0))
    rot.parent = muslo
    rot.use_connect = False
bpy.ops.object.mode_set(mode="OBJECT")
huesos += ["patella_l", "patella_r"]
W = np.hstack([W, np.zeros((len(W), 2))])


def limpiar_axila(W):
    """El brazo del avatar va pegado al torso: los vertices del costado del pecho cogen peso del brazo al
    transferirlo por cercania. Se quita el peso del brazo a lo que queda lejos de su eje y pasa al pecho."""
    ind = {n: i for i, n in enumerate(huesos)}
    mov = 0
    Q = seg["alto"][1]                      # el brazo del avatar (lado +X), entre hombro y codo
    m, d = Q.mean(0), d_alto
    tq = (Q - m) @ d
    for lado in ("l", "r"):
        sg = 1 if lado == "l" else -1
        mm, dd_ = m * [sg, 1, 1], d * [sg, 1, 1]
        rel = BV - mm
        t = np.clip(rel @ dd_, tq.min() - 0.10, tq.max())
        dist = np.linalg.norm(rel - np.outer(t, dd_), axis=1)
        k = np.clip((RADIO_BRAZO[1] - dist) / (RADIO_BRAZO[1] - RADIO_BRAZO[0]), 0, 1)
        i = ind[f"upperarm_{lado}"]
        perdido = W[:, i] * (1 - k)
        W[:, i] -= perdido
        W[:, ind["spine_03"]] += perdido
        mov += int((perdido > 0.05).sum())
    log("axilas: vertices que dejan el brazo para el pecho:", mov)
    return W


W = limpiar_axila(W)
W = suavizar(W, BV, ar, huesos, arm)
W = pulir(W, BV, ar, huesos, arm, log)   # brazos con pesos limpios y rampas suaves en codo, muneca, rodilla y tobillo
usados = np.where(W.sum(0) > 0)[0]


def dar_pesos(obj, M):
    for g in list(obj.vertex_groups):
        obj.vertex_groups.remove(g)
    grupos = {i: obj.vertex_groups.new(name=huesos[i]) for i in usados}
    for v in range(M.shape[0]):
        for i in np.nonzero(M[v])[0]:
            grupos[i].add([v], float(M[v, i]), "REPLACE")
    for m in [m for m in obj.modifiers if m.type == "ARMATURE"]:
        obj.modifiers.remove(m)
    mod = obj.modifiers.new("Esqueleto", "ARMATURE")
    mod.object = arm
    obj.parent = arm


dar_pesos(cuerpo, W)
# la ropa interior copia el vertice del cuerpo mas cercano
ropa = bpy.data.objects["ropa_interior"]
kd = KDTree(len(BV))
for i, c in enumerate(BV):
    kd.insert(c, i)
kd.balance()
RV = verts(ropa)
Wr = np.stack([W[kd.find(c)[1]] for c in RV])
dar_pesos(ropa, Wr)
log("ropa interior:", len(RV), "vertices")
bpy.ops.wm.save_as_mainfile(filepath=SALIDA)
log("guardado", SALIDA)
