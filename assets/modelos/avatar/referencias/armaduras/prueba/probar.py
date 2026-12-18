# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Prueba de ajuste de armadura. Ejecutar desde esta carpeta:
#   blender -b --python probar.py -- <carpeta de salida>
import bpy, sys, json
from mathutils import Vector, Matrix
A = 'C:/Users/Admin/Desktop/PROYECTO EPLSILON-0/EpsilonEngine/assets/modelos/avatar'
# escala (x, y, z) y centro de cada pieza sobre el cuerpo, en metros
AJUSTE = json.loads(open('ajuste.json').read())
bpy.ops.wm.open_mainfile(filepath=A + '/avatar.blend')
cuerpos = {'cuerpo': -0.5, 'cuerpo_felino': 0.5}
guardados = {n: bpy.data.objects[n] for n in cuerpos}
for o in list(bpy.data.objects):
    if o.name not in cuerpos:
        bpy.data.objects.remove(o)
sc = bpy.context.scene
sys.path.insert(0, '.')
from deformar import deformar_pecho, casco_felino
piezas = []
for pieza, (esc, cen) in AJUSTE.items():
    antes = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=f'{A}/referencias/armaduras/piezas/explorador_{pieza}.glb')
    nuevos = [o for o in set(bpy.data.objects) - antes if o.type == 'MESH']
    grande = max(nuevos, key=lambda o: len(o.data.vertices))
    for o in nuevos:
        o.data.transform(Matrix.Translation(Vector(cen)) @ Matrix.Diagonal((*esc, 1)) @ o.matrix_world)
        o.parent = None
        o.matrix_world = Matrix()
        o.color = (0.8, 0.8, 0.82, 1) if o == grande else (0.12, 0.12, 0.14, 1)
    for nombre_c, x in cuerpos.items():
        copias = []
        for o in nuevos:
            c = o.copy(); c.data = o.data.copy(); sc.collection.objects.link(c); copias.append(c)
        if pieza == 'pecho':
            deformar_pecho(copias, guardados[nombre_c])
        elif nombre_c == 'cuerpo_felino':
            casco_felino(copias)
        for c in copias: c.location.x = x
    for o in nuevos:
        bpy.data.objects.remove(o)
for n, x in cuerpos.items():
    o = guardados[n]
    o.hide_render = o.hide_viewport = False
    if o.data.shape_keys:
        for k in o.data.shape_keys.key_blocks: k.value = 0
    o.location.x += x
    o.color = (0.55, 0.32, 0.22, 1)
cam = bpy.data.objects.new('c', bpy.data.cameras.new('c'))
sc.collection.objects.link(cam); sc.camera = cam
cam.data.type = 'ORTHO'; cam.data.ortho_scale = 2.0
sc.render.engine = 'BLENDER_WORKBENCH'
sc.display.shading.color_type = 'OBJECT'; sc.display.shading.show_cavity = True
sc.render.resolution_x, sc.render.resolution_y = 1600, 900
centro = Vector((0, 0, 1.38))
for nombre, d in (('frente', (0, -1, 0)), ('lado', (1, 0, 0)), ('tres', (0.7, -1, 0.2)), ('atras', (-0.5, 1, 0.2))):
    d = Vector(d).normalized()
    if nombre == 'lado':
        for o in sc.objects:
            if o.type == 'MESH' and o.location.x > 0: o.location.y += 1.0; o.location.x -= 0.5
            elif o.type == 'MESH': o.location.x += 0.5
        cam.location = Vector((5, 0.5, 1.38))
    else:
        cam.location = centro + d * 5
    cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = f'{sys.argv[-1]}/p_{nombre}.png'
    bpy.ops.render.render(write_still=True)
    if nombre == 'lado':
        for o in sc.objects:
            if o.type == 'MESH' and o.location.y > 0.5: o.location.y -= 1.0; o.location.x += 0.5
            elif o.type == 'MESH': o.location.x -= 0.5
