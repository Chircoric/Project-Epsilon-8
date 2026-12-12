# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Hombros con los brazos alzados (usa probar_razas.py): RAZA=cuerpo_felino blender -b razas_pesos.blend --python zoom_brazos.py -- <salida>
import bpy, sys, math, os
from mathutils import Matrix
exec(open('probar_razas.py').read().split("reset(); foto('reposo')")[0].replace("cam.data.ortho_scale = 2.4","cam.data.ortho_scale = 1.3"))
def foto2(n, g_up, g_cod, centro=(0,0,1.35)):
    reset()
    for l, s in (('l', 1), ('r', -1)):
        rot(f'upperarm_{l}', 'Y', -s * g_up)
        rot(f'lowerarm_{l}', 'X', -g_cod)
    for v, loc, r in (('f', (centro[0], -6, centro[2]), (1.5708, 0, 0)), ('t', (6, 0, centro[2]), (1.5708, 0, 1.5708)), ('a',(0,6,centro[2]),(1.5708,0,3.14159))):
        cam.location = loc; cam.rotation_euler = r
        sc.render.filepath = f'{out}/z_{RAZA}_{n}_{v}.png'; bpy.ops.render.render(write_still=True)
foto2('0', 0, 0)
foto2('90', 90, 0)
foto2('150', 150, 0)
