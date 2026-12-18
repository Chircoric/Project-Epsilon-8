# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Renders de poses forzadas con zoom, para ver las deformaciones de la piel por huesos.
#   RAZA=cuerpo blender -b <blend> --python fotos_poses.py -- <carpeta salida> <prefijo>
# Hace tres vistas (delante, lado, detras) de cada pose, centradas en la zona de la pose.
import bpy, sys, math, os
from mathutils import Matrix

out, pref = sys.argv[sys.argv.index("--") + 1:][:2]
RAZA = os.environ.get("RAZA", "cuerpo")
sc = bpy.context.scene
arm = bpy.data.objects["esqueleto"]
cuerpo = bpy.data.objects[RAZA]
for o in bpy.data.objects:
    if o.type == "MESH" and o is not cuerpo:
        o.hide_render = True
        o.hide_viewport = True
arm.hide_render = True
sk = bpy.data.materials.new("p")
sk.use_nodes = True
next(n for n in sk.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Base Color"].default_value = (0.75, 0.5, 0.38, 1)
cuerpo.data.materials.clear()
cuerpo.data.materials.append(sk)
sc.render.engine = "BLENDER_WORKBENCH"
sc.display.shading.light = "STUDIO"
sc.display.shading.color_type = "MATERIAL"
sc.render.resolution_x, sc.render.resolution_y = 900, 900
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c"))
sc.collection.objects.link(cam)
sc.camera = cam
cam.data.type = "ORTHO"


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


def arriba(g):
    for l, s in (("l", 1), ("r", -1)):
        rot(f"upperarm_{l}", "Y", -s * g)


# nombre: (preparacion, centro z, escala ortografica)
POSES = {
    "reposo": (lambda: None, 1.30, 1.5),
    "rodilla90": (lambda: (rot("calf_l", "X", 90), rot("calf_r", "X", 90)), 0.5, 1.0),
    "brazos90": (lambda: arriba(90), 1.30, 1.5),
    "brazos150": (lambda: arriba(150), 1.45, 1.5),
    "delante": (lambda: [rot(f"upperarm_{l}", "X", -90) for l in ("l", "r")], 1.30, 1.5),
    "codo100": (lambda: [rot(f"lowerarm_{l}", "X", -100) for l in ("l", "r")], 1.20, 1.5),
    "zancada": (lambda: (rot("thigh_l", "X", -60), rot("calf_l", "X", 70), rot("thigh_r", "X", 30)), 0.65, 1.6),
    "agachado": (lambda: (rot("thigh_l", "X", -90), rot("thigh_r", "X", -90), rot("calf_l", "X", 100), rot("calf_r", "X", 100), rot("spine_01", "X", -30)), 0.8, 1.8),
    "torsion": (lambda: (rot("spine_02", "Z", 35), rot("spine_04", "Z", 20), rot("neck_01", "Z", -30), rot("head", "Z", -30)), 1.4, 1.2),
}
solo = os.environ.get("POSES")
for n, (f, cz, esc) in POSES.items():
    if solo and n not in solo.split(","):
        continue
    reset()
    f()
    cam.data.ortho_scale = float(os.environ.get("ESC", esc))
    cx = float(os.environ.get("CX", "0"))
    cz = float(os.environ.get("CZ", cz))
    for v, loc, r in (("f", (cx, -6, cz), (1.5708, 0, 0)), ("l", (6, float(os.environ.get("CY", "0")), cz), (1.5708, 0, 1.5708)), ("a", (0, 6, cz), (1.5708, 0, 3.14159))):
        cam.location = loc
        cam.rotation_euler = r
        sc.render.filepath = f"{out}/{pref}_{n}_{v}.png"
        bpy.ops.render.render(write_still=True)
