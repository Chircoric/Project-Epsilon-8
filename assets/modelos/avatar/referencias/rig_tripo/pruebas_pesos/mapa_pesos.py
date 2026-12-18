# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Mapa de calor del peso de un hueso (azul 0, rojo 1) sobre el cuerpo en reposo, con vistas delante, arriba y detras.
#   RAZA=cuerpo_felino HUESO=upperarm_l blender -b <blend> --python mapa_pesos.py -- <carpeta salida> <prefijo>
import bpy, sys, os
import numpy as np

out, pref = sys.argv[sys.argv.index("--") + 1:][:2]
RAZA = os.environ.get("RAZA", "cuerpo")
HUESOS = os.environ.get("HUESO", "upperarm_l").split("+")
sc = bpy.context.scene
ob = bpy.data.objects[RAZA]
for o in bpy.data.objects:
    if o.type == "MESH" and o is not ob:
        o.hide_render = True
        o.hide_viewport = True
bpy.data.objects["esqueleto"].hide_render = True
for m in [m for m in ob.modifiers if m.type == "ARMATURE"]:
    m.show_render = False
gr = {g.index: g.name for g in ob.vertex_groups}
w = np.zeros(len(ob.data.vertices))
for v in ob.data.vertices:
    for g in v.groups:
        if gr[g.group] in HUESOS:
            w[v.index] += g.weight
w = np.clip(w, 0, 1)
col = ob.data.color_attributes.new("w", "FLOAT_COLOR", "POINT")


def mapa(t):  # azul -> verde -> rojo
    r = np.clip(2 * t - 1, 0, 1)
    b = np.clip(1 - 2 * t, 0, 1)
    g = 1 - np.abs(2 * t - 1)
    return np.stack([r, g, b, np.ones_like(t)], 1)


col.data.foreach_set("color", mapa(w).ravel())
ob.data.materials.clear()
sc.render.engine = "BLENDER_WORKBENCH"
sc.display.shading.light = "FLAT"
sc.display.shading.color_type = "VERTEX"
sc.render.resolution_x = sc.render.resolution_y = 900
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c"))
sc.collection.objects.link(cam)
sc.camera = cam
cam.data.type = "ORTHO"
cam.data.ortho_scale = float(os.environ.get("ESC", "1.1"))
cz = float(os.environ.get("CZ", "1.35"))
for v, loc, r in (("f", (0, -6, cz), (1.5708, 0, 0)), ("l", (6, 0, cz), (1.5708, 0, 1.5708)), ("a", (0, 6, cz), (1.5708, 0, 3.14159))):
    cam.location = loc
    cam.rotation_euler = r
    sc.render.filepath = f"{out}/{pref}_{v}.png"
    bpy.ops.render.render(write_still=True)
