# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Endereza el pecho y el casco (Tripo los entrego girados) y copia la mitad +X sobre la -X.
#   blender -b --python enderezar.py
import bpy, bmesh, math
from mathutils import Matrix
A = 'C:/Users/Admin/Desktop/PROYECTO EPLSILON-0/EpsilonEngine/assets/modelos/avatar/referencias/armaduras/piezas'
# (giro en Z, inclinacion en Y, desplazamiento en X), medidos buscando la mejor simetria
for n, (rz, ry, dx) in {'pecho': (9.2, 1.8, 0.0003), 'casco': (-20.8, -3.2, -0.0023)}.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=f'{A}/explorador_{n}.glb')
    m = Matrix.Translation((dx, 0, 0)) @ Matrix.Rotation(math.radians(ry), 4, 'Y') @ Matrix.Rotation(math.radians(rz), 4, 'Z')
    for o in [o for o in bpy.context.scene.objects if o.type == 'MESH']:
        o.data.transform(m @ o.matrix_world)
        o.matrix_world = Matrix()
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:],
                               plane_co=(0, 0, 0), plane_no=(1, 0, 0), clear_inner=True)
        if not bm.faces:
            bm.free()
            bpy.data.objects.remove(o)
            continue
        copia = bmesh.ops.duplicate(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:])['geom']
        for v in [e for e in copia if isinstance(e, bmesh.types.BMVert)]:
            v.co.x = -v.co.x
        bmesh.ops.reverse_faces(bm, faces=[e for e in copia if isinstance(e, bmesh.types.BMFace)])
        bmesh.ops.remove_doubles(bm, verts=[v for v in bm.verts if abs(v.co.x) < 1e-4], dist=2e-4)
        bm.to_mesh(o.data)
        bm.free()
    bpy.ops.export_scene.gltf(filepath=f'{A}/explorador_{n}.glb')
    print('OK', n)
