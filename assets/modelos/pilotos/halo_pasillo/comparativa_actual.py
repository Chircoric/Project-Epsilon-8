# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Renderiza el pasillo ACTUAL (pasillo_prototipo.blend) con una camara parecida, para compararlo con el piloto.
# Abre el .blend en memoria y NO lo guarda: el original no se toca.
#   blender.exe -b ..\..\pasillo\pasillo_prototipo.blend --python comparativa_actual.py
import os

import bpy

AQUI = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else os.getcwd()
SALIDA = r"C:\Users\Admin\Desktop\PROYECTO EPLSILON-0\EpsilonEngine\assets\modelos\pilotos\halo_pasillo"
sc = bpy.context.scene
sc.render.engine = "CYCLES"
try:
    p = bpy.context.preferences.addons["cycles"].preferences
    p.compute_device_type = "HIP"
    p.get_devices()
    for d in p.devices:
        d.use = d.type == "HIP"
    sc.cycles.device = "GPU"
except Exception:
    pass
sc.cycles.samples = 128
sc.cycles.use_denoising = True
sc.render.resolution_x, sc.render.resolution_y = 1600, 900
cam = bpy.data.objects.get("Camara") or next(o for o in bpy.data.objects if o.type == "CAMERA")
sc.camera = cam
cam.data.lens = 18
sc.render.filepath = os.path.join(SALIDA, "render_actual_1.png")
print("CAMARA", cam.name, tuple(cam.location))
bpy.ops.render.render(write_still=True)
