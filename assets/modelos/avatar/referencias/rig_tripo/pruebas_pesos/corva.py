# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# La corva (detras de la rodilla) con la pierna doblada: medidas y renders de lado, por detras y en oblicuo desde abajo.
#   RAZA=cuerpo_felino_h blender -b razas_pesos.blend --python corva.py -- <carpeta salida absoluta> <prefijo>
# Medidas en la zona de la rodilla izquierda: caras del reves (la normal doblada mira al contrario de lo que pide su giro),
# aristas con mas de 100 grados de doblez (pliegue) y la cara que mas area pierde.
import bpy, sys, math, os
import numpy as np
from mathutils import Matrix, Vector
sys.path.insert(0, os.path.join(os.environ.get("AV", ""), "referencias/rig_tripo/pruebas_pesos"))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rotula_pose

out, pref = sys.argv[sys.argv.index("--") + 1:][:2]
sc = bpy.context.scene
arm = bpy.data.objects["esqueleto"]
ob = bpy.data.objects[os.environ.get("RAZA", "cuerpo")]
for o in bpy.data.objects:
    if o.type == "MESH" and o is not ob:
        o.hide_render = o.hide_viewport = True
arm.hide_render = True
sc.render.engine = "BLENDER_WORKBENCH"
sc.display.shading.light = "STUDIO"
sc.display.shading.color_type = "SINGLE"
sc.display.shading.single_color = (0.6, 0.6, 0.6)
sc.render.resolution_x = sc.render.resolution_y = 700
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c"))
sc.collection.objects.link(cam)
sc.camera = cam
cam.data.type = "ORTHO"
cam.data.ortho_scale = 0.42


def rot(nombre, grados):
    pb = arm.pose.bones[nombre]
    cab = pb.head.copy()
    pb.matrix = Matrix.Translation(cab) @ Matrix.Rotation(math.radians(grados), 4, "X") @ Matrix.Translation(-cab) @ pb.matrix
    bpy.context.view_layer.update()


def normales(P):
    n = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    a = np.linalg.norm(n, axis=1)
    return n / np.maximum(a, 1e-12)[:, None], a


me = ob.data
me.calc_loop_triangles()
T = np.array([t.vertices for t in me.loop_triangles])
P0 = np.array([v.co for v in me.vertices])
H = np.array(arm.data.bones["calf_l"].head_local)
zona = (np.abs(P0[:, 2] - H[2]) < 0.22) & (P0[:, 0] > 0.01) & (P0[:, 0] < 0.25)
Tz = zona[T].all(1)
T = T[Tz]
n0, a0 = normales(P0)
gn = {g.index: g.name for g in ob.vertex_groups}
W = {b.name: np.zeros(len(P0)) for b in arm.data.bones}
for v in me.vertices:
    for g in v.groups:
        W[gn[g.group]][v.index] = g.weight
ar = {}
for i, t in enumerate(T):
    for a, b in ((0, 1), (1, 2), (2, 0)):
        ar.setdefault((min(t[a], t[b]), max(t[a], t[b])), []).append(i)
ar = np.array([v for v in ar.values() if len(v) == 2])
for ang in (45, 90, 120):
    for pb in arm.pose.bones:
        pb.matrix_basis = Matrix()
    bpy.context.view_layer.update()
    rot("thigh_l", -90); rot("thigh_r", 0); rot("calf_l", ang)
    rotula_pose.rotula(arm)
    bpy.context.view_layer.update()
    P = np.zeros_like(P0)
    R = np.zeros((len(P0), 3, 3))
    for b in arm.data.bones:
        w = W[b.name]
        if w.max() <= 0:
            continue
        M = np.array(arm.pose.bones[b.name].matrix @ b.matrix_local.inverted())
        P += w[:, None] * (P0 @ M[:3, :3].T + M[:3, 3])
        R += w[:, None, None] * M[:3, :3]
    if os.environ.get("EVAL"):
        dg = bpy.context.evaluated_depsgraph_get()
        P = np.array([v.co for v in ob.evaluated_get(dg).data.vertices])
    n, a = normales(P)
    quiere = np.einsum("nij,nj->ni", R[T].mean(1), n0)
    reves = ((n * quiere).sum(1) < 0).sum()
    pliegue = ((n[ar[:, 0]] * n[ar[:, 1]]).sum(1) < math.cos(math.radians(100))).sum()
    area = a / np.maximum(a0, 1e-12)
    malas = np.nonzero((n * quiere).sum(1) < 0)[0]
    if len(malas) and os.environ.get("DONDE"):
        print("DONDE", ang, np.round(P0[T[malas]].mean(1) - H, 3).tolist())
    print(f"MEDIDA {pref} {ang}: del reves {reves}, aristas plegadas {pliegue}, caras con <15% de su area {(area < .15).sum()} de {len(T)}", flush=True)
    if ang == 45 or os.environ.get("SIN_FOTOS"):
        continue
    k = arm.pose.bones["calf_l"].head
    for v, d in (("lado", Vector((1, 0, 0))), ("dentro", Vector((-1, 0, 0))), ("detras", Vector((0.0, 1, -0.55))), ("oblicua", Vector((0.8, 0.8, -0.5)))):
        d.normalize()
        ob2 = bpy.data.objects[ob.name]
        c = k + Vector((0, 0.03, -0.03))
        cam.data.clip_start = 5.0 - 0.16 if v == "dentro" else 0.1
        cam.location = c + d * 5
        cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = f"{out}/{pref}_{ang}_{v}.png"
        bpy.ops.render.render(write_still=True)
