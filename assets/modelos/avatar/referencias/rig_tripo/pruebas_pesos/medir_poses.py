# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Mide la deformacion de la piel en poses forzadas (alargamiento de aristas y perdida de volumen local).
#   RAZA=cuerpo blender -b <blend> --python medir_poses.py -- [blend]
# Con RAZA=cuerpo mide el humano. Escribe una linea por pose: aristas que cambian de longitud mas de un 25 %
# y el peor alargamiento, con la zona (por altura) donde esta.
import bpy, sys, math, os
import numpy as np
from mathutils import Matrix

RAZA = os.environ.get("RAZA", "cuerpo")
arm = bpy.data.objects["esqueleto"]
ob = bpy.data.objects[RAZA]
me = ob.data
ar = np.array([[e.vertices[0], e.vertices[1]] for e in me.edges])


def pos():
    ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
    m = ev.to_mesh()
    p = np.empty(len(m.vertices) * 3)
    m.vertices.foreach_get("co", p)
    ev.to_mesh_clear()
    return p.reshape(-1, 3)


def reset():
    for pb in arm.pose.bones:
        pb.matrix_basis = Matrix()
    bpy.context.view_layer.update()


def rot(nombre, eje, grados):
    pb = arm.pose.bones[nombre]
    cab = pb.head.copy()
    R = Matrix.Rotation(math.radians(grados), 4, eje)
    pb.matrix = Matrix.Translation(cab) @ R @ Matrix.Translation(-cab) @ pb.matrix
    bpy.context.view_layer.update()
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import rotula_pose; rotula_pose.rotula(arm)
    bpy.context.view_layer.update()


POSES = {
    "brazos90": lambda: [rot(f"upperarm_{l}", "Y", -s * 90) for l, s in (("l", 1), ("r", -1))],
    "brazos150": lambda: [rot(f"upperarm_{l}", "Y", -s * 150) for l, s in (("l", 1), ("r", -1))],
    "brazos_delante": lambda: [rot(f"upperarm_{l}", "X", -90) for l in ("l", "r")],
    "codo100": lambda: [rot(f"lowerarm_{l}", "X", -100) for l in ("l", "r")],
    "zancada": lambda: (rot("thigh_l", "X", -60), rot("calf_l", "X", 70), rot("thigh_r", "X", 30)),
    "agachado": lambda: (rot("thigh_l", "X", -90), rot("thigh_r", "X", -90), rot("calf_l", "X", 100), rot("calf_r", "X", 100), rot("spine_01", "X", -30)),
    "torsion": lambda: (rot("spine_02", "Z", 35), rot("spine_04", "Z", 20), rot("neck_01", "Z", -30), rot("head", "Z", -30)),
}
reset()
P0 = pos()
L0 = np.linalg.norm(P0[ar[:, 0]] - P0[ar[:, 1]], axis=1)
mid = (P0[ar[:, 0]] + P0[ar[:, 1]]) / 2
print("M modelo", RAZA, len(P0), "vertices")
for n, f in POSES.items():
    reset()
    f()
    P = pos()
    L = np.linalg.norm(P[ar[:, 0]] - P[ar[:, 1]], axis=1)
    r = L / np.maximum(L0, 1e-6)
    ok = L0 > 0.004
    mal = ok & ((r < 0.75) | (r > 1.33))
    w = np.argmax(np.abs(np.log(np.where(ok, r, 1))))
    # volumen: contraccion media de las aristas cercanas a cada articulacion
    print(f"M {n:15s} aristas fuera de +-25%: {mal.sum():5d}  peor ratio {r[w]:.2f} en z={mid[w][2]:.2f} x={mid[w][0]:.2f}  media|log| {np.abs(np.log(r[ok])).mean():.4f}")
reset()
if os.environ.get("HIST"):
    for n in os.environ["HIST"].split(","):
        reset(); POSES[n]()
        P = pos(); L = np.linalg.norm(P[ar[:, 0]] - P[ar[:, 1]], axis=1); r = L / np.maximum(L0, 1e-6)
        mal = (L0 > 0.004) & ((r < 0.75) | (r > 1.33))
        z = np.round(mid[mal][:, 2] / 0.05) * 0.05; xs = np.where(np.abs(mid[mal][:, 0]) > 0.14, 1, 0)
        from collections import Counter
        c = Counter(zip(z.round(2), xs))
        print("M hist", n, sorted(c.items(), key=lambda t: -t[1])[:8])
        reset()
