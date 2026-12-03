# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Tragaluz del puente sobre la cupula de la nave inicial: el mismo que se ve desde dentro (assets/modelos/puente,
# SKY_XS y SKY_YS de construir_puente.py). Va de x = -17,4 a 17,4 y de z = -519 a -501 del glTF, pegado a la cara de
# puente_cupula: un cristal oscuro (puente_ventanal_techo) y su marco de vigas (puente_ventanal_techo_marco).
# Los nombres empiezan por «puente_», asi que el juego los cuenta en la zona del puente.
#
# Uso: blender --background nave_epsilon.blend --python ventanal_techo.py -- [<destino.gltf>]
# Rehace las dos piezas si ya estaban, guarda el .blend y, con destino, exporta la coleccion Nave_Epsilon.
import sys

import bpy
import bmesh
from mathutils import Vector
from mathutils.bvhtree import BVHTree

SKY_XS = [-17.4, -11.9, -6.4, 0.0, 6.4, 11.9, 17.4]
SKY_ZS = [-519.0, -516.0, -513.0, -510.0, -507.0, -504.0, -501.0]  # z del glTF; en Blender Y = -z
LIFT = 0.08  # m sobre la cara de la cupula

for name in ("puente_ventanal_techo", "puente_ventanal_techo_marco"):
    if name in bpy.data.objects:
        bpy.data.objects.remove(bpy.data.objects[name])

dg = bpy.context.evaluated_depsgraph_get()
dome = bpy.data.objects["puente_cupula"]
ev = dome.evaluated_get(dg)
me = ev.to_mesh()
tree = BVHTree.FromPolygons([dome.matrix_world @ v.co for v in me.vertices], [tuple(p.vertices) for p in me.polygons])
ev.to_mesh_clear()


def surface(x, z):
    """Punto y normal de la cara de fuera de la cupula sobre (x, z del glTF), en ejes de Blender."""
    hit, n, _, _ = tree.ray_cast(Vector((x, -z, 300.0)), Vector((0, 0, -1)))
    if n.z < 0:
        n = -n
    return hit, n


def material(name, base, rough, metal, emit=None, strength=0.0):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*base, 1.0)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emit:
        b.inputs["Emission Color"].default_value = (*emit, 1.0)
        b.inputs["Emission Strength"].default_value = strength
    return m


parent = bpy.data.objects["puente_ventanal"].parent
coll = bpy.data.objects["puente_ventanal"].users_collection[0]


def place(name, bm, mat):
    mesh = bpy.data.meshes.new(name)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    ob = bpy.data.objects.new(name, mesh)
    mesh.materials.append(mat)
    coll.objects.link(ob)
    if parent:
        ob.parent = parent
        ob.matrix_parent_inverse = parent.matrix_world.inverted()
    return ob


# --- Cristal: una rejilla fina pegada a la cupula, con 5 cm de grosor (malla cerrada).
bm = bmesh.new()
NX, NZ = 70, 36
top, bot = {}, {}
for i in range(NX + 1):
    for j in range(NZ + 1):
        x = SKY_XS[0] + (SKY_XS[-1] - SKY_XS[0]) * i / NX
        z = SKY_ZS[0] + (SKY_ZS[-1] - SKY_ZS[0]) * j / NZ
        p, n = surface(x, z)
        top[i, j] = bm.verts.new(p + n * LIFT)
        bot[i, j] = bm.verts.new(p + n * (LIFT - 0.05))
for i in range(NX):
    for j in range(NZ):
        bm.faces.new((top[i, j], top[i + 1, j], top[i + 1, j + 1], top[i, j + 1]))
        bm.faces.new((bot[i, j], bot[i, j + 1], bot[i + 1, j + 1], bot[i + 1, j]))
edge = [(i, 0) for i in range(NX)] + [(NX, j) for j in range(NZ)] + [(i, NZ) for i in range(NX, 0, -1)] + [(0, j) for j in range(NZ, 0, -1)]
for k in range(len(edge)):
    a, b = edge[k], edge[(k + 1) % len(edge)]
    bm.faces.new((top[a], bot[a], bot[b], top[b]))
glass = place("puente_ventanal_techo", bm, material("cristal_techo", (0.02, 0.035, 0.06), 0.05, 0.6, (0.35, 0.55, 0.9), 0.6))
for f in glass.data.polygons:
    f.use_smooth = True

# --- Marco: vigas de 0,5 m de ancho y 0,45 m de alto sobre el cristal; el contorno, de 0,9 m.
bm = bmesh.new()


def beam(pts, w, h):
    rings = []
    for k, (x, z) in enumerate(pts):
        p, n = surface(x, z)
        a = Vector((pts[min(k + 1, len(pts) - 1)][0] - pts[max(k - 1, 0)][0], -(pts[min(k + 1, len(pts) - 1)][1] - pts[max(k - 1, 0)][1]), 0))
        side = n.cross(a).normalized()
        base = p + n * (LIFT - 0.1)
        rings.append([bm.verts.new(base + side * s * w * 0.5 + n * hh) for s, hh in ((-1, 0), (1, 0), (0.7, 0.1 + h), (-0.7, 0.1 + h))])
    for k in range(len(rings) - 1):
        for j in range(4):
            jj = (j + 1) % 4
            bm.faces.new((rings[k][j], rings[k][jj], rings[k + 1][jj], rings[k + 1][j]))
    bm.faces.new(rings[0])
    bm.faces.new(list(reversed(rings[-1])))


for x in SKY_XS:
    w = 0.9 if x in (SKY_XS[0], SKY_XS[-1]) else 0.5
    beam([(x, SKY_ZS[0] - (0.45 if w > 0.5 else 0) + (SKY_ZS[-1] - SKY_ZS[0] + (0.9 if w > 0.5 else 0)) * t / 24) for t in range(25)], w, 0.45)
for z in SKY_ZS:
    w = 0.9 if z in (SKY_ZS[0], SKY_ZS[-1]) else 0.5
    beam([(SKY_XS[0] + (SKY_XS[-1] - SKY_XS[0]) * t / 48, z) for t in range(49)], w, 0.45)
frame = place("puente_ventanal_techo_marco", bm, bpy.data.materials.get("metal_gris") or material("metal_gris", (0.5, 0.52, 0.55), 0.35, 0.9))

bpy.ops.wm.save_mainfile()
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if argv:
    bpy.ops.object.select_all(action="DESELECT")
    for ob in bpy.data.collections["Nave_Epsilon"].all_objects:
        ob.select_set(True)
    bpy.ops.export_scene.gltf(filepath=argv[0], export_format="GLTF_SEPARATE", export_texture_dir="texturas",
                              use_selection=True, export_apply=True, export_yup=True, export_tangents=True)
print("tragaluz listo")
