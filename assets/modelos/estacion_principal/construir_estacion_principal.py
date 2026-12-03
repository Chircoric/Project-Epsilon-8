# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Estación principal (nivel 2) para Nebulosa: modular, con 8 huecos de módulo.
#
# Se ejecuta dentro de Blender:  exec(open(r"...\construir_estacion_principal.py", encoding="utf-8").read())
# Borra la colección Estacion_Principal y la rehace. Con la variable DESTINO (ruta de .gltf) definida
# antes, además la exporta seleccionando solo esa colección.
#
# Ejes de Blender: el eje de la estación es Z. Proa (esclusa de atraque) a +Z; el mástil de antenas, a -Z.
# Huecos de módulo: ocho nodos vacíos hueco_1..hueco_8, en el centro de cada marco, con +Z local hacia fuera.
# Metros reales.

import bpy, bmesh, math
from mathutils import Vector

SHIP_BLEND = r"C:\Users\Admin\Desktop\PROYECTO EPLSILON-0\EpsilonEngine\assets\modelos\nave_epsilon\nave_epsilon.blend"
MATS = ["casco_blanco", "anillo_blanco", "metal_gris", "franja_aviso", "compuerta_carga", "ventana_luz",
        "luz_blanca", "luz_roja", "luz_verde", "lamina_dorada", "franja_negra"]

R_ESPINA = 26.0      # radio del casco central
L_ESPINA = 190.0     # media longitud de la espina
R_ANILLO = 105.0     # anillo habitable
R_BRAZO = 150.0      # distancia del eje al marco de cada hueco
Z_HUECOS = (-115.0, 115.0)
MARCO = 22.0         # radio del marco octogonal de un hueco

def materiales():
    falta = [m for m in MATS if m not in bpy.data.materials]
    if falta:
        with bpy.data.libraries.load(SHIP_BLEND, link=False) as (src, dst):
            dst.materials = [m for m in src.materials if m in falta]

def bm_new():
    bm = bmesh.new(); return bm, bm.loops.layers.uv.new("UVMap")

def loft(bm, uvl, rings, caps=True, tile=20.0, smooth=True):
    n = len(rings[0])
    vr = [[bm.verts.new(p) for p in ring] for ring in rings]
    per = [0.0]
    for j in range(1, n + 1): per.append(per[-1] + (rings[0][j % n] - rings[0][j - 1]).length)
    along = [0.0]
    for i in range(1, len(rings)):
        c0 = sum(rings[i-1], Vector()) / n; c1 = sum(rings[i], Vector()) / n
        along.append(along[-1] + max((c1 - c0).length, 1e-3))
    for i in range(len(rings) - 1):
        for j in range(n):
            j2 = (j + 1) % n
            f = bm.faces.new([vr[i][j], vr[i][j2], vr[i+1][j2], vr[i+1][j]]); f.smooth = smooth
            for l, uv in zip(f.loops, [(per[j], along[i]), (per[j+1], along[i]), (per[j+1], along[i+1]), (per[j], along[i+1])]):
                l[uvl].uv = (uv[0] / tile, uv[1] / tile)
    if caps:
        for vs in (vr[0], vr[-1]):
            c = bm.verts.new(sum((v.co for v in vs), Vector()) / n)
            for j in range(n):
                f = bm.faces.new([c, vs[j], vs[(j+1) % n]]); f.smooth = False
                for l in f.loops: l[uvl].uv = (l.vert.co.x / tile, l.vert.co.y / tile)

def base_of(d):
    d = Vector(d).normalized()
    up = Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0))
    u = d.cross(up).normalized(); return u, d.cross(u)

def circle(c, d, r, segs, rot=0.0):
    u, v = base_of(d); c = Vector(c)
    return [c + (u * math.cos(rot + 2*math.pi*k/segs) + v * math.sin(rot + 2*math.pi*k/segs)) * r for k in range(segs)]

def cyl(bm, uvl, a, b, r, segs=16, r1=None, tile=10.0, caps=True):
    a, b = Vector(a), Vector(b)
    loft(bm, uvl, [circle(a, b - a, r, segs), circle(b, b - a, r if r1 is None else r1, segs)], caps=caps, tile=tile, smooth=segs > 6)

def box(bm, uvl, c, hx, hy, hz, tile=6.0):
    c = Vector(c)
    r0 = [c + Vector((-hx, sy*hy, sz*hz)) for sy, sz in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
    loft(bm, uvl, [r0, [p + Vector((2*hx, 0, 0)) for p in r0]], tile=tile, smooth=False)

def lathe(bm, uvl, prof, segs=48, tile=40.0):
    loft(bm, uvl, [[Vector((r*math.cos(2*math.pi*k/segs), r*math.sin(2*math.pi*k/segs), z)) for k in range(segs)] for r, z in prof], tile=tile)

def torus(bm, uvl, R, r, segs=64, tube=14, tile=40.0):
    rings = []
    for k in range(segs):
        a = 2*math.pi*k/segs
        rings.append([Vector(((R + r*math.cos(t))*math.cos(a), (R + r*math.cos(t))*math.sin(a), r*math.sin(t))) for t in [2*math.pi*j/tube for j in range(tube)]])
    rings.append(rings[0])
    loft(bm, uvl, rings, caps=False, tile=tile)

def finish(name, bm, mat):
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    for e in bm.edges:
        if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(35): e.smooth = False
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    me.materials.append(bpy.data.materials[mat])
    o = bpy.data.objects.new(name, me); COL.objects.link(o); o.parent = ROOT
    return o

def frame_octagon(bm, uvl, c, d, r, grosor):
    """Marco octogonal hueco: ocho barras alrededor de c, con su normal d."""
    u, v = base_of(d); c = Vector(c); d = Vector(d).normalized()
    pts = [c + (u * math.cos(math.pi/8 + k*math.pi/4) + v * math.sin(math.pi/8 + k*math.pi/4)) * r for k in range(8)]
    for k in range(8):
        a, b = pts[k], pts[(k+1) % 8]
        m = (a + b) / 2; t = (b - a).normalized(); n = d.cross(t)
        h = (b - a).length / 2 + grosor * 0.4
        ring = [m + t*s*h + n*sn*grosor + d*sd*grosor for s in (-1, 1) for sn, sd in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
        loft(bm, uvl, [ring[:4], ring[4:]], tile=6.0, smooth=False)

def construir():
    global COL, ROOT
    materiales()
    old = bpy.data.collections.get("Estacion_Principal")
    if old:
        for o in list(old.all_objects): bpy.data.objects.remove(o, do_unlink=True)
        bpy.data.collections.remove(old)
    COL = bpy.data.collections.new("Estacion_Principal"); bpy.context.scene.collection.children.link(COL)
    ROOT = bpy.data.objects.new("Estacion_Principal", None); COL.objects.link(ROOT); ROOT.empty_display_size = 60

    # Espina: casco central con las puntas cónicas y cuadernas.
    bm, uvl = bm_new()
    prof = [(8, -L_ESPINA), (R_ESPINA*0.7, -L_ESPINA + 14), (R_ESPINA, -L_ESPINA + 30), (R_ESPINA, L_ESPINA - 40), (R_ESPINA*0.8, L_ESPINA - 22), (R_ESPINA*0.55, L_ESPINA)]
    lathe(bm, uvl, prof, segs=32)
    finish("espina_casco", bm, "casco_blanco")
    bm, uvl = bm_new()
    for z in range(-150, 151, 25):
        if abs(z) < 30: continue
        lathe(bm, uvl, [(R_ESPINA + 1.6, z - 1.6), (R_ESPINA + 1.6, z + 1.6)], segs=32)
    finish("espina_cuadernas", bm, "metal_gris")

    # Núcleo central: de él cuelgan el anillo y los radios.
    bm, uvl = bm_new()
    lathe(bm, uvl, [(R_ESPINA, -34), (46, -26), (56, -12), (58, 0), (56, 12), (46, 26), (R_ESPINA, 34)], segs=40)
    finish("nucleo", bm, "anillo_blanco")
    bm, uvl = bm_new()
    lathe(bm, uvl, [(58.8, -3), (58.8, 3)], segs=40)
    finish("nucleo_franja", bm, "franja_aviso")

    # Anillo habitable, con cuatro radios y ventanas.
    bm, uvl = bm_new(); torus(bm, uvl, R_ANILLO, 13.0); finish("anillo", bm, "anillo_blanco")
    bm, uvl = bm_new()
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4
        cyl(bm, uvl, (math.cos(a)*50, math.sin(a)*50, 0), (math.cos(a)*(R_ANILLO - 10), math.sin(a)*(R_ANILLO - 10), 0), 5.5, segs=10)
    finish("anillo_radios", bm, "metal_gris")
    bm, uvl = bm_new()
    for k in range(48):
        a = 2*math.pi*(k + 0.5)/48
        c = Vector((math.cos(a)*(R_ANILLO + 13.2), math.sin(a)*(R_ANILLO + 13.2), 0))
        t = Vector((-math.sin(a), math.cos(a), 0))
        rad = Vector((math.cos(a), math.sin(a), 0))
        def anillo(s):
            return [c + t*s*2.6 + rad*r + Vector((0, 0, z)) for r, z in ((0.3, 1.6), (-0.3, 1.6), (-0.3, -1.6), (0.3, -1.6))]
        loft(bm, uvl, [anillo(-1), anillo(1)], tile=4.0, smooth=False)
    finish("anillo_ventanas", bm, "ventana_luz")

    # Ocho huecos de módulo: cuatro radios a cada lado del núcleo, con su marco y su base.
    brazos, marcos, bases, luces_v, luces_r, fondo = [bm_new() for _ in range(6)]
    for gi, z in enumerate(Z_HUECOS):
        for k in range(4):
            a = k * math.pi / 2 + math.pi / 4 + (math.pi / 4 if gi else 0)
            d = Vector((math.cos(a), math.sin(a), 0))
            n = gi * 4 + k + 1
            ini = Vector((0, 0, z)) + d * (R_ESPINA - 2)
            fin = Vector((0, 0, z)) + d * (R_BRAZO - 6)
            cyl(brazos[0], brazos[1], ini, fin, 6.5, segs=10)
            centro = Vector((0, 0, z)) + d * R_BRAZO
            frame_octagon(marcos[0], marcos[1], centro, d, MARCO, 2.4)
            cyl(bases[0], bases[1], centro - d*8, centro - d*2, MARCO*0.55, segs=8)
            cyl(fondo[0], fondo[1], centro - d*1.8, centro - d*1.6, MARCO*0.8, segs=8)
            u = Vector((-d.y, d.x, 0))
            lv = luces_v if n % 2 else luces_r
            for s in (-1, 1):
                box(lv[0], lv[1], centro + u*s*(MARCO + 5) + d*1.0, 1.2, 1.2, 1.2, tile=1.0)
            e = bpy.data.objects.new(f"hueco_{n}", None); COL.objects.link(e); e.parent = ROOT
            e.empty_display_type = "ARROWS"; e.empty_display_size = 12
            e.location = centro
            e.rotation_mode = "QUATERNION"; e.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d)
    finish("huecos_brazos", brazos[0], "metal_gris")
    finish("huecos_marcos", marcos[0], "franja_aviso")
    finish("huecos_bases", bases[0], "anillo_blanco")
    finish("huecos_fondo", fondo[0], "franja_negra")
    finish("huecos_luz_verde", luces_v[0], "luz_verde")
    finish("huecos_luz_roja", luces_r[0], "luz_roja")

    # Esclusa de atraque a proa (+Z): collarín, puerta octogonal, marco y luces.
    bm, uvl = bm_new()
    cyl(bm, uvl, (0, 0, L_ESPINA - 6), (0, 0, L_ESPINA + 22), R_ESPINA*0.52, segs=8)
    cyl(bm, uvl, (0, 0, L_ESPINA + 22), (0, 0, L_ESPINA + 30), R_ESPINA*0.62, segs=8)
    finish("esclusa_cuello", bm, "metal_gris")
    bm, uvl = bm_new()
    loft(bm, uvl, [circle((0, 0, L_ESPINA + 30.2), (0, 0, 1), 12.0, 8, math.pi/8), circle((0, 0, L_ESPINA + 30.8), (0, 0, 1), 12.0, 8, math.pi/8)], tile=24.0, smooth=False)
    finish("esclusa_puerta", bm, "compuerta_carga")
    bm, uvl = bm_new()
    frame_octagon(bm, uvl, (0, 0, L_ESPINA + 30.4), (0, 0, 1), 14.0, 1.8)
    finish("esclusa_marco", bm, "franja_aviso")
    bm, uvl = bm_new()
    for sx in (-1, 1): box(bm, uvl, (sx*20.0, 0, L_ESPINA + 30.5), 1.0, 1.0, 1.0, tile=1.0)
    finish("esclusa_luz", bm, "luz_verde")
    at = bpy.data.objects.new("atraque", None); COL.objects.link(at); at.parent = ROOT
    at.empty_display_type = "ARROWS"; at.empty_display_size = 20; at.location = (0, 0, L_ESPINA + 31)

    # Mástil de antenas a popa, con plato dorado y baliza.
    bm, uvl = bm_new()
    cyl(bm, uvl, (0, 0, -L_ESPINA + 4), (0, 0, -L_ESPINA - 70), 2.4, segs=8)
    for z in (-L_ESPINA - 25, -L_ESPINA - 45): cyl(bm, uvl, (-14, 0, z), (14, 0, z), 0.8, segs=6)
    finish("mastil", bm, "metal_gris")
    bm, uvl = bm_new()
    lathe(bm, uvl, [(0.5, -L_ESPINA - 74), (10, -L_ESPINA - 68), (22, -L_ESPINA - 58), (23, -L_ESPINA - 56)], segs=32)
    finish("mastil_plato", bm, "lamina_dorada")
    bm, uvl = bm_new(); box(bm, uvl, (0, 0, -L_ESPINA - 71), 1.2, 1.2, 1.2, tile=1.0)
    finish("mastil_baliza", bm, "luz_roja")

    # Balizas de posición en el anillo.
    bm, uvl = bm_new()
    for k in range(4):
        a = k*math.pi/2
        box(bm, uvl, (math.cos(a)*(R_ANILLO + 14), math.sin(a)*(R_ANILLO + 14), 0), 1.5, 1.5, 1.5, tile=1.0)
    finish("anillo_balizas", bm, "luz_blanca")

construir()

try:
    DESTINO
except NameError:
    DESTINO = None
if DESTINO:
    for o in bpy.context.scene.objects: o.select_set(False)
    for o in COL.all_objects: o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=DESTINO, export_format="GLTF_SEPARATE", use_selection=True, export_texture_dir="texturas",
                              export_tangents=True, export_apply=True, export_yup=True, export_cameras=False, export_lights=False)
