# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# El tramo del ventanal de la cupula que es el puente de mando (assets/modelos/puente): de x = -27,1 a 27,1, lo que
# mide el puente por dentro. Ahi el cristal deja de ser el de las cuatro cubiertas (textura ventanal_puente) y ensena
# la sala de verdad, a su escala: una sola sala de 11,2 m de alto con la boveda y sus luces, las gradas con sus
# cantos azules y las pantallas, la isla del capitan y los cristales holograficos del pilotaje. Los travesanos de las
# cubiertas y el enrejado protector se quitan en ese tramo, y se ponen los dos travesanos del puente (3,4 y 7,4 m).
#
# Uso: blender --background nave_epsilon.blend --python ventanal_mando.py -- [<destino.gltf>]
# Rehace el tramo si ya estaba, guarda el .blend y, con destino, exporta la coleccion Nave_Epsilon.
import math
import os
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

HALF = 27.1          # m: media anchura del puente (BridgeDeck.h, construir_puente.py)
FLOOR, TOP = 51.06, 62.22  # y del glTF (z de Blender) del borde de abajo y de arriba del cristal
TRANSOMS = [3.4, 7.4]
MULLIONS_PUENTE = [6.4, 17.4, 27.1]  # |x| de los montantes del puente (construir_puente.py) y de su esquina
AQUI = os.path.dirname(os.path.abspath(__file__))
TEXTURAS = os.path.join(AQUI, "texturas")


def glass_y(x, up):
    """La curva del cristal (la de BridgeDeck.cpp), en z del glTF; en Blender, Y = -z."""
    t = min(max(up / 11.2, 0.0), 1.0)
    a, b = 53.0 - 4.5 * t, 95.55 - 13.78 * t
    return -443.0 - b * math.sqrt(max(1.0 - (x / a) ** 2, 0.0))


# --- La textura: el puente visto desde fuera ----------------------------------------------------------------
def textura():
    W, H = 2048, 512
    u = (np.arange(W) + 0.5) / W
    v = (np.arange(H) + 0.5) / H
    U, V = np.meshgrid(u, v)            # V = 0 abajo... se da la vuelta al guardar
    X = (U - 0.5) * 2 * HALF            # m, de babor a estribor
    Z = V * 11.2                        # m sobre el suelo del puente
    col = np.zeros((H, W, 3), np.float32)
    # cristal y fondo: penumbra azulada, mas clara arriba (la boveda iluminada)
    col += np.stack([0.025 + 0.02 * V, 0.03 + 0.025 * V, 0.045 + 0.04 * V], -1)

    def caja(x0, x1, z0, z1, c, k=1.0):
        m = (X >= x0) & (X <= x1) & (Z >= z0) & (Z <= z1)
        col[m] = col[m] * (1 - k) + np.array(c, np.float32) * k

    def linea_h(z, x0, x1, c, grueso=0.06):
        caja(x0, x1, z - grueso / 2, z + grueso / 2, c)
    # boveda: tiras de luz a lo largo y el canto del dintel
    for x in (-15, -9, -3, 3, 9, 15):
        caja(x - 0.3, x + 0.3, 10.2, 10.45, (0.9, 0.94, 1.0))
    linea_h(10.15, -HALF + 1, HALF - 1, (0.9, 0.94, 1.0), 0.1)
    # las tres pantallas de las camaras, colgadas
    for x in (-7, 0, 7):
        caja(x - 1.5, x + 1.5, 8.1, 9.9, (0.04, 0.05, 0.06))
        caja(x - 1.4, x + 1.4, 8.2, 9.8, (0.15, 0.22, 0.3))
    # gradas: de proa a popa suben; vistas de frente, cada una asoma un poco mas arriba hacia los lados
    for k in range(4):
        h = 0.7 * (k + 1)
        d = 13.0 + 4.0 * k
        xin = d / 0.866 * 0.5 * 0.6
        for s_ in (-1, 1):
            x0, x1 = sorted((s_ * xin, s_ * (HALF - 0.5)))
            linea_h(h, x0, x1, (0.25, 0.65, 1.0), 0.05)
            linea_h(h - 0.35, x0, x1, (0.25, 0.65, 1.0), 0.04)
            # puestos: pantallas naranjas y cian sobre cada grada
            n = int((x1 - x0) / 3.3)
            rng = np.random.default_rng(10 + k * 2 + (s_ > 0))
            for j in range(n):
                xc = x0 + (j + 0.5) * (x1 - x0) / n
                c = (1.0, 0.45, 0.15) if rng.random() < 0.75 else (0.35, 0.85, 1.0)
                caja(xc - 0.6, xc + 0.6, h + 0.8, h + 1.3, (c[0] * 0.9, c[1] * 0.9, c[2] * 0.9))
                caja(xc - 0.75, xc + 0.75, h, h + 0.78, (0.08, 0.085, 0.1))
    # la isla del capitan: torre hexagonal con su canto de luz y el arco de la silla
    caja(-6.7, 6.7, 0.0, 2.7, (0.11, 0.12, 0.14))
    caja(-7.0, 7.0, 2.7, 3.15, (0.16, 0.17, 0.2))
    linea_h(2.66, -7.0, 7.0, (0.25, 0.65, 1.0), 0.06)
    caja(-1.2, 1.2, 3.15, 6.0, (0.07, 0.075, 0.09), 0.9)
    caja(-0.9, 0.9, 3.5, 5.6, (0.03, 0.035, 0.04))
    for x in (-1.36, -0.93, 0.0, 0.93, 1.36):
        caja(x - 0.3, x + 0.3, 3.9, 4.4, (1.0, 0.4, 0.2), 0.7)
    # el pilotaje: los cristales holograficos, naranjas, ante el podio
    caja(-2.8, 2.8, 1.85, 3.65, (1.0, 0.42, 0.16), 0.55)
    for s_ in (-1, 1):
        caja(s_ * 3.25 - 1.5 if s_ > 0 else -6.25, s_ * 6.25 if s_ > 0 else -3.25, 1.75, 3.05, (1.0, 0.42, 0.16), 0.45)
    linea_h(1.0, -8.0, 8.0, (0.25, 0.65, 1.0), 0.05)
    # el antepecho, oscuro, con su tira de luz azul y ambar
    caja(-HALF, HALF, 0.0, 0.9, (0.06, 0.065, 0.075))
    for i in range(54):
        x = -HALF + i * 2 * HALF / 54
        c = (0.25, 0.65, 1.0) if (i // 4) % 2 == 0 else (1.0, 0.72, 0.2)
        caja(x, x + 2 * HALF / 54, 0.86, 0.9, c)
    # un poco de reflejo del cristal en diagonal
    refl = np.clip(1.0 - np.abs(((U * 3 + V * 0.6) % 1.0) - 0.5) * 8, 0, 1) * 0.04
    col += refl[..., None]
    img = bpy.data.images.get("ventanal_mando_color") or bpy.data.images.new("ventanal_mando_color", W, H, alpha=True)
    rgba = np.ones((H, W, 4), np.float32)
    rgba[..., :3] = np.clip(col, 0, 1)
    img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw = os.path.join(TEXTURAS, "ventanal_mando_color.png")
    img.file_format = "PNG"
    img.save()
    return img


def material(img):
    m = bpy.data.materials.get("ventanal_mando") or bpy.data.materials.new("ventanal_mando")
    m.use_nodes = True
    nt = m.node_tree
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    tex = next((n for n in nt.nodes if n.type == "TEX_IMAGE"), None) or nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    nt.links.new(tex.outputs["Color"], b.inputs["Base Color"])
    nt.links.new(tex.outputs["Color"], b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = 3.0
    b.inputs["Roughness"].default_value = 0.05
    b.inputs["Metallic"].default_value = 0.2
    return m


def main():
    glass = bpy.data.objects["puente_ventanal"]
    frame = bpy.data.objects["puente_ventanal_marco"]
    coll = glass.users_collection[0]
    if "puente_ventanal_mando" in bpy.data.objects:
        print("ya estaba: no se rehace (para rehacerlo, parte de una copia anterior del .blend)")
        return False
    img = textura()
    mat = material(img)
    # 1. El cristal: se corta en x = +-27,1 y el tramo de en medio pasa a su propio objeto, con la textura del puente.
    bm = bmesh.new()
    bm.from_mesh(glass.data)
    bmesh.ops.transform(bm, matrix=glass.matrix_world, verts=bm.verts)
    for xc in (-HALF, HALF):
        bmesh.ops.bisect_plane(bm, geom=list(bm.verts) + list(bm.edges) + list(bm.faces), plane_co=(xc, 0, 0), plane_no=(1, 0, 0))
    mid = [f for f in bm.faces if abs(f.calc_center_median().x) < HALF and f.calc_center_median().y > 0]
    bm_mid = bmesh.new()
    vmap = {}
    uv_layer = bm_mid.loops.layers.uv.new("UVMap")
    for f in mid:
        vs = []
        for v in f.verts:
            if v not in vmap:
                vmap[v] = bm_mid.verts.new(v.co)
            vs.append(vmap[v])
        nf = bm_mid.faces.new(vs)
        for loop in nf.loops:
            p = loop.vert.co
            loop[uv_layer].uv = ((p.x + HALF) / (2 * HALF), (p.z - FLOOR) / (TOP - FLOOR))
    bmesh.ops.delete(bm, geom=mid, context="FACES")
    inv = glass.matrix_world.inverted()
    bmesh.ops.transform(bm, matrix=inv, verts=bm.verts)
    bm.to_mesh(glass.data)
    bm.free()
    me = bpy.data.meshes.new("puente_ventanal_mando")
    bm_mid.to_mesh(me)
    bm_mid.free()
    ob = bpy.data.objects.new("puente_ventanal_mando", me)
    me.materials.append(mat)
    coll.objects.link(ob)
    if glass.parent:
        ob.parent = glass.parent
        ob.matrix_parent_inverse = glass.parent.matrix_world.inverted()
    for f in me.polygons:
        f.use_smooth = True

    # 2. El marco: en el tramo, fuera los travesanos de las cubiertas y el enrejado de delante; quedan los montantes.
    gb = bmesh.new()
    gb.from_mesh(glass.data)
    gb.transform(glass.matrix_world)
    gb2 = bmesh.new()
    gb2.from_mesh(me)
    tree = BVHTree.FromBMesh(gb2)
    bm = bmesh.new()
    bm.from_mesh(frame.data)
    bmesh.ops.transform(bm, matrix=frame.matrix_world, verts=bm.verts)
    for xc in (-HALF, HALF):
        bmesh.ops.bisect_plane(bm, geom=list(bm.verts) + list(bm.edges) + list(bm.faces), plane_co=(xc, 0, 0), plane_no=(1, 0, 0))
    bm.verts.ensure_lookup_table()
    seen, islands = set(), []
    for f in bm.faces:
        if f in seen:
            continue
        stack, isl = [f], []
        seen.add(f)
        while stack:
            g = stack.pop()
            isl.append(g)
            for e in g.edges:
                for h in e.link_faces:
                    if h not in seen:
                        seen.add(h)
                        stack.append(h)
        islands.append(isl)
    kill = []
    for isl in islands:
        pts = [v.co for g in isl for v in g.verts]
        lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
        hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
        c = (lo + hi) * 0.5
        if abs(c.x) >= HALF or c.y <= 0:
            continue
        # todo el marco de las cubiertas en el tramo (travesanos, montantes, enrejado); se rehace abajo como el de dentro
        if FLOOR - 2.0 < c.z < TOP + 2.0:
            kill += isl
    bmesh.ops.delete(bm, geom=list(set(kill)), context="FACES")
    bmesh.ops.transform(bm, matrix=frame.matrix_world.inverted(), verts=bm.verts)
    bm.to_mesh(frame.data)
    bm.free()
    gb.free()
    gb2.free()
    # El marco del puente, como el de dentro: carriles arriba y abajo, montantes en +-6,4 y +-17,4, esquinas en +-27,1 y
    # los dos travesanos. Cada barra va pegada por fuera al cristal de verdad (se mide con rayos desde dentro).
    gtree = BVHTree.FromObject(ob, bpy.context.evaluated_depsgraph_get())

    def fuera(x, up):
        """Punto de la cara de fuera del cristal en (x, altura sobre el suelo del puente), y su normal hacia fuera."""
        y0 = -glass_y(x, up)
        hit = gtree.ray_cast(Vector((x, y0 - 6.0, FLOOR + up)), Vector((0, 1, 0)), 20.0)
        if hit[0] is None:
            return Vector((x, y0, FLOOR + up)), Vector((0, 1, 0))
        n = hit[1] if hit[1].y > 0 else -hit[1]
        return hit[0], n.normalized()
    tb = bmesh.new()

    def barra(puntos, ancho, fondo):
        rings = []
        for i, (p, n) in enumerate(puntos):
            t = (puntos[min(i + 1, len(puntos) - 1)][0] - puntos[max(i - 1, 0)][0]).normalized()
            side = n.cross(t).normalized()
            ring = [tb.verts.new(p + n * (0.02 + du) + side * dv) for du, dv in ((0, -ancho / 2), (fondo, -ancho / 2 * 0.8), (fondo, ancho / 2 * 0.8), (0, ancho / 2))]
            rings.append(ring)
        for i in range(len(rings) - 1):
            for j in range(4):
                tb.faces.new((rings[i][j], rings[i][(j + 1) % 4], rings[i + 1][(j + 1) % 4], rings[i + 1][j]))
        tb.faces.new(list(reversed(rings[0])))
        tb.faces.new(rings[-1])
    for up, ancho, fondo in [(0.15, 0.5, 0.5), (11.05, 0.6, 0.6)] + [(t_, 0.36, 0.35) for t_ in TRANSOMS]:
        barra([fuera(-HALF + 2 * HALF * i / 90, up) for i in range(91)], ancho, fondo)
    for m in MULLIONS_PUENTE:
        for sx in (-1, 1):
            x = sx * (m - (0.25 if m >= HALF else 0.0))
            barra([fuera(x, 11.2 * k / 12) for k in range(13)], 0.9 if m >= HALF else 0.6, 0.55)
    bmesh.ops.recalc_face_normals(tb, faces=tb.faces)
    tme = bpy.data.meshes.new("puente_ventanal_mando_marco")
    tb.to_mesh(tme)
    tb.free()
    tob = bpy.data.objects.new("puente_ventanal_mando_marco", tme)
    tme.materials.append(frame.data.materials[0])
    coll.objects.link(tob)
    if glass.parent:
        tob.parent = glass.parent
        tob.matrix_parent_inverse = glass.parent.matrix_world.inverted()
    return True


hecho = main()
if hecho:
    bpy.ops.wm.save_mainfile()
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if argv:
    bpy.ops.object.select_all(action="DESELECT")
    for ob in bpy.data.collections["Nave_Epsilon"].all_objects:
        ob.select_set(True)
    bpy.ops.export_scene.gltf(filepath=argv[0], export_format="GLTF_SEPARATE", export_texture_dir="texturas",
                              use_selection=True, export_apply=True, export_yup=True, export_tangents=True)
print("ventanal del puente listo")
