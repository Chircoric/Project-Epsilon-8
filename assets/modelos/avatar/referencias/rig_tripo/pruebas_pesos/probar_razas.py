# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Prueba de poses sobre razas_pesos.blend: RAZA=cuerpo_felino blender -b razas_pesos.blend --python probar_razas.py -- <salida>
import bpy, sys, math
from mathutils import Matrix, Vector
out = sys.argv[sys.argv.index('--') + 1]
bpy.ops.wm.open_mainfile(filepath="C:/Users/Admin/Desktop/PROYECTO EPLSILON-0/EpsilonEngine/assets/modelos/avatar/referencias/rig_tripo/razas_pesos.blend")
sc = bpy.context.scene
import os
RAZA = os.environ.get('RAZA','cuerpo_felino')
arm = bpy.data.objects['esqueleto']; cuerpo = bpy.data.objects[RAZA]
for o in bpy.data.objects:
    if o.type=='MESH' and o is not cuerpo: o.hide_render=True; o.hide_viewport=True
class _R: pass
ropa=_R()
print('P armature escala', tuple(arm.scale), 'loc', tuple(arm.location), 'cuerpo mods', [m.type for m in cuerpo.modifiers], 'grupos', len(cuerpo.vertex_groups))
sk = bpy.data.materials.new('p'); sk.use_nodes = True
next(n for n in sk.node_tree.nodes if n.type == 'BSDF_PRINCIPLED').inputs['Base Color'].default_value = (0.75, 0.5, 0.38, 1)
cuerpo.data.materials.clear(); cuerpo.data.materials.append(sk)
for m in cuerpo.material_slots: pass
ropa.hide_render = True
arm.hide_render = True
sc.render.engine = 'BLENDER_WORKBENCH'; sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'MATERIAL'
sc.render.resolution_x, sc.render.resolution_y = 1100, 800
cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera = cam
cam.data.type = 'ORTHO'; cam.data.ortho_scale = 2.4
def reset():
    for pb in arm.pose.bones: pb.matrix_basis = Matrix()
    bpy.context.view_layer.update()
def rot(nombre, eje, grados):
    pb = arm.pose.bones[nombre]; cab = pb.head.copy()
    R = Matrix.Rotation(math.radians(grados), 4, eje)
    pb.matrix = Matrix.Translation(cab) @ R @ Matrix.Translation(-cab) @ pb.matrix
    bpy.context.view_layer.update()
def foto(n, vistas=(('f', (0, -6, 0.95), (1.5708, 0, 0)), ('l', (6, 0, 0.95), (1.5708, 0, 1.5708)))):
    for v, loc, r in vistas:
        cam.location = loc; cam.rotation_euler = r
        sc.render.filepath = f'{out}/{RAZA}_{n}_{v}.png'; bpy.ops.render.render(write_still=True)
reset(); foto('reposo')
# 1) brazos arriba y codos doblados
reset()
for l, s in (('l', 1), ('r', -1)):
    rot(f'upperarm_{l}', 'Y', -s * 70)
    rot(f'lowerarm_{l}', 'X', -70)
foto('brazos')
# 2) zancada y rodilla
reset()
rot('thigh_l', 'X', -45); rot('calf_l', 'X', 60); rot('thigh_r', 'X', 25)
rot('spine_02', 'Z', 25); rot('neck_01', 'Z', -25); rot('head', 'Z', -20)
foto('zancada')
# 3) agachado + manos
reset()
rot('thigh_l', 'X', -80); rot('thigh_r', 'X', -80); rot('calf_l', 'X', 90); rot('calf_r', 'X', 90); rot('spine_01', 'X', -30); rot('spine_03', 'X', -20)
foto('agachado')
