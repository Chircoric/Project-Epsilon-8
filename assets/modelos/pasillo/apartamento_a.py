# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Maqueta (volumetria) del apartamento A: duplex de 10 x 30 m en una cubierta de 6 m del anillo, con el ventanal
# de popa de 8,4 x 3,9 m a doble altura (de 0,1 a 4,0 m sobre el suelo; suelos de las cubiertas en r = 322,05, 328,05 y 334,05 m). Ejes locales: X a lo ancho del frente (0..10),
# Y en profundidad desde el ventanal (0) hasta la galeria (30), Z arriba (suelo en 0, techo en 5,5).
#   Planta baja: sala a doble altura (Y 0-8), cocina-comedor (8-16), aseo/despensa/lavanderia (16-22), multiuso (22-30).
#   Entreplanta (Z 3): estudio (8-13), dormitorio 2 (13-19), dormitorio principal con bano (19-26), recibidor (26-30),
#   pasillo lateral de 1,2 m junto a X = 10 y escalera abierta que baja a la sala.
# Uso: blender --background --factory-startup --python apartamento_a.py -- <carpeta_salida>
import sys
import os
import math
import random
import bpy
import bmesh
from mathutils import Matrix, Euler, Vector

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
SALIDA = ARGS[0] if ARGS else os.path.dirname(os.path.abspath(__file__))
AQUI = os.path.dirname(os.path.abspath(__file__))

bpy.ops.wm.read_factory_settings(use_empty=True)
esc = bpy.context.scene
col = bpy.data.collections.new("Apartamento_A")
esc.collection.children.link(col)
techo_col = bpy.data.collections.new("Apartamento_A_techo")
esc.collection.children.link(techo_col)

MATS = {}


def mat(nombre, color, rough=0.6, emision=0.0, alfa=1.0):
    if nombre in MATS:
        return MATS[nombre]
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1.0)
    b.inputs["Roughness"].default_value = rough
    if emision:
        b.inputs["Emission Color"].default_value = (*color, 1.0)
        b.inputs["Emission Strength"].default_value = emision
    if alfa < 1.0:
        b.inputs["Alpha"].default_value = alfa
    MATS[nombre] = m
    return m


SUELO = mat("apto_suelo", (0.55, 0.42, 0.30))
PARED = mat("apto_pared", (0.82, 0.82, 0.80))
FACHADA = mat("apto_fachada", (0.35, 0.37, 0.40), 0.4)
FORJADO = mat("apto_forjado", (0.70, 0.70, 0.68))
CRISTAL = mat("apto_ventanal", (0.05, 0.08, 0.16), 0.05, 0.6)
BARANDA = mat("apto_baranda", (0.6, 0.8, 0.9), 0.1, 0.0, 0.35)
MUEBLE = mat("apto_mueble", (0.25, 0.35, 0.45))
CAMA = mat("apto_cama", (0.85, 0.80, 0.70))
COCINA = mat("apto_cocina", (0.92, 0.92, 0.92), 0.3)
ESCALON = mat("apto_escalon", (0.45, 0.33, 0.22))
PUERTA = mat("apto_puerta", (0.9, 0.55, 0.2), 0.5, 0.3)
# estilo: fusion de acolchado y confort. Madera barnizada (oscura, brillante) enmarcando zonas de cojines color carne claro
MADERA = mat("apto_madera_barnizada", (0.40, 0.22, 0.10), 0.18)
COJIN = mat("apto_cojin", (0.93, 0.78, 0.67), 0.75)
BAMBU = mat("apto_bambu", (0.70, 0.66, 0.36), 0.4)
HOJA = mat("apto_enredadera", (0.16, 0.40, 0.14), 0.6)
SUELO = MADERA
ESCALON = MADERA
MUEBLE = COJIN


def caja(nombre, x0, x1, y0, y1, z0, z1, m, c=None):
    bpy.ops.mesh.primitive_cube_add(size=1, location=((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    o = bpy.context.active_object
    o.name = nombre
    o.scale = (x1 - x0, y1 - y0, z1 - z0)
    bpy.ops.object.transform_apply(scale=True)
    o.data.materials.append(m)
    for cc in o.users_collection:
        cc.objects.unlink(o)
    (c or col).objects.link(o)
    return o


def malla(nombre, bm, m, c=None):
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(nombre, me)
    me.materials.append(m)
    (c or col).objects.link(o)
    return o


def cojines(nombre, eje, fijo, lado, a0, a1, z0, z1, ncol, nfil, c=None):
    """Panel acolchado sobre una pared: eje 'x' (pared de X = fijo) o 'y'; lado = hacia donde sobresale (+1/-1).
    Debajo, un zocalo de madera barnizada y, encima, un remate de madera."""
    bm = bmesh.new()
    hueco, fondo = 0.025, 0.09
    da, dz = (a1 - a0) / ncol, (z1 - z0) / nfil
    for i in range(ncol):
        for j in range(nfil):
            ca, cz = a0 + (i + 0.5) * da, z0 + (j + 0.5) * dz
            g = bmesh.ops.create_cube(bm, size=1.0)["verts"]
            sa, sz = da - hueco, dz - hueco
            for v in g:
                v.co.x, v.co.y, v.co.z = v.co.x * (fondo if eje == "x" else sa), v.co.y * (sa if eje == "x" else fondo), v.co.z * sz
                if eje == "x":
                    v.co.x += fijo + lado * fondo / 2
                    v.co.y += ca
                else:
                    v.co.x += ca
                    v.co.y += fijo + lado * fondo / 2
                v.co.z += cz
    bmesh.ops.bevel(bm, geom=list(bm.verts) + list(bm.edges), offset=0.035, segments=3, affect="EDGES")
    o = malla(nombre, bm, COJIN, c)
    for p in o.data.polygons:
        p.use_smooth = True
    e0, e1 = (fijo, fijo + lado * 0.04) if lado > 0 else (fijo + lado * 0.04, fijo)
    for nz, za, zb in (("zocalo", 0.0 if z0 < 0.5 else z0 - 0.15, z0), ("remate", z1, z1 + 0.12)):
        if eje == "x":
            caja(nombre + "_" + nz, min(e0, e1), max(e0, e1) + (0.02 if lado > 0 else 0), a0, a1, za, zb, MADERA, c)
        else:
            caja(nombre + "_" + nz, a0, a1, min(e0, e1), max(e0, e1), za, zb, MADERA, c)


def bambu(x0, x1, y0, y1):
    """Jardinera de madera junto a la escalera con un macizo de bambu organico (posiciones, alturas, grosores e
    inclinaciones al azar), enredaderas en algunas canas y, delante, un rio serpenteado hundido en el suelo bajo cristal."""
    rnd = random.Random(11)
    JH = 0.55                                                  # alto de la jardinera
    Y_LOSA = 8.0                                               # borde de la entreplanta
    caja("jardinera_frente", x0 - 0.06, x0, y0, y1, 0.0, JH, MADERA)
    caja("jardinera_fondo", x1, x1 + 0.04, y0, y1, 0.0, JH, MADERA)
    caja("jardinera_testero_a", x0 - 0.06, x1 + 0.04, y0 - 0.06, y0, 0.0, JH, MADERA)
    caja("jardinera_testero_b", x0 - 0.06, x1 + 0.04, y1, y1 + 0.06, 0.0, JH, MADERA)
    caja("jardinera_tierra", x0, x1, y0, y1, 0.0, JH - 0.06, mat("apto_tierra", (0.16, 0.11, 0.07), 0.95))
    # Rio serpenteado hundido en el suelo y encapsulado en cristal (seguridad a bordo: con aceleraciones o sin
    # gravedad el agua no se escapa). La tapa de vidrio queda a ras del suelo y se puede pisar; debajo, el agua
    # (de -0,42 a -0,08 m), cantos en el lecho, nenufares flotando y koi (piezas sueltas: el juego los hace nadar).
    # El eje del cauce es el mismo que usa el juego (ApartmentView.cpp, RiverCentre): x = 7 + 0,45 sen(2 pi (y - 2) / 3,7).
    rr = random.Random(23)
    RY0, RY1, RW = 2.0, 9.4, 0.27                              # tramo en Y y medio ancho del agua
    MURO, AGUA_Z, LECHO_Z, VG = 0.04, -0.08, -0.42, 0.012

    def eje(y):
        k = 2 * math.pi / 3.7
        x = 7.0 + 0.45 * math.sin(k * (y - RY0))
        dx = 0.45 * k * math.cos(k * (y - RY0))
        n = Vector((1.0, -dx, 0.0)).normalized()               # normal horizontal al cauce
        return Vector((x, y, 0.0)), n

    def punto(y, d, z):
        c, n = eje(y)
        return Vector((c.x + n.x * d, c.y + n.y * d, z))

    def prisma(bm, ya, yb, da, db, z0, z1, pasos):
        """Solido entre los desplazamientos da..db del eje, de ya a yb, de z0 a z1."""
        anillos = []
        for i in range(pasos + 1):
            y = ya + (yb - ya) * i / pasos
            anillos.append([bm.verts.new(punto(y, d, z)) for d, z in ((da, z0), (db, z0), (db, z1), (da, z1))])
        for a, b in zip(anillos, anillos[1:]):
            for j in range(4):
                bm.faces.new((a[j], a[(j + 1) % 4], b[(j + 1) % 4], b[j]))
        bm.faces.new(anillos[0])
        bm.faces.new(list(reversed(anillos[-1])))

    def solido(nombre, m, piezas):
        bm = bmesh.new()
        for p in piezas:
            prisma(bm, *p)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        return malla(nombre, bm, m)

    PASOS = 90
    RE = RW + MURO                                             # borde exterior del muro
    # hueco en el suelo de madera
    corte = solido("rio_corte", SUELO, [(RY0 - MURO - 0.002, RY1 + MURO + 0.002, -RE - 0.002, RE + 0.002, -0.6, 0.1, PASOS)])
    suelo_o = bpy.data.objects["suelo"]
    mod = suelo_o.modifiers.new("rio", "BOOLEAN")
    mod.operation, mod.object = "DIFFERENCE", corte
    bpy.context.view_layer.objects.active = suelo_o
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.data.objects.remove(corte, do_unlink=True)
    # cauce de piedra: lecho, muros a los lados y testeros
    PIEDRA = mat("apto_piedra", (0.46, 0.43, 0.38), 0.6)
    solido("rio_cauce", PIEDRA, [
        (RY0 - MURO, RY1 + MURO, -RE, RE, LECHO_Z - 0.06, LECHO_Z, PASOS),
        (RY0, RY1, RW, RE, LECHO_Z, -VG - 0.003, PASOS),
        (RY0, RY1, -RE, -RW, LECHO_Z, -VG - 0.003, PASOS),
        (RY0 - MURO, RY0, -RE, RE, LECHO_Z, -VG - 0.003, 1),
        (RY1, RY1 + MURO, -RE, RE, LECHO_Z, -VG - 0.003, 1)])
    AGUA = mat("apto_agua", (0.35, 0.62, 0.75), 0.02, 0.25)
    if hasattr(AGUA, "blend_method"):
        AGUA.blend_method = "BLEND"
    next(nd for nd in AGUA.node_tree.nodes if nd.type == "BSDF_PRINCIPLED").inputs["Alpha"].default_value = 0.35
    # un pelo mas pequena que el cauce: sin caras compartidas con la piedra (parpadean)
    solido("rio_agua", AGUA, [(RY0 + 0.006, RY1 - 0.006, -RW + 0.006, RW - 0.006, LECHO_Z + 0.006, AGUA_Z, PASOS)])
    # tapa de vidrio a ras del suelo, sobre el muro, y marco de acero en el borde del hueco
    VR = mat("apto_vidrio_rio", (0.85, 0.95, 1.0), 0.02, 0.0)
    next(nd for nd in VR.node_tree.nodes if nd.type == "BSDF_PRINCIPLED").inputs["Alpha"].default_value = 0.12
    if hasattr(VR, "blend_method"):
        VR.blend_method = "BLEND"
    solido("rio_vidrio_tapa", VR, [(RY0 - MURO, RY1 + MURO, -RE, RE, -VG, 0.0, PASOS)])
    ACERO = mat("apto_metal_oscuro", (0.18, 0.18, 0.2), 0.4)
    MC = 0.025
    solido("rio_perfil", ACERO, [
        (RY0 - MURO - MC, RY1 + MURO + MC, RE, RE + MC, 0.0, 0.004, PASOS),
        (RY0 - MURO - MC, RY1 + MURO + MC, -RE - MC, -RE, 0.0, 0.004, PASOS),
        (RY0 - MURO - MC, RY0 - MURO, -RE, RE, 0.0, 0.004, 1),
        (RY1 + MURO, RY1 + MURO + MC, -RE, RE, 0.0, 0.004, 1)])
    # cantos en el lecho, sin tocar los muros
    bs = bmesh.new()
    for k in range(80):
        s = rr.uniform(0.025, 0.07)
        ancho = s * 1.6
        y = rr.uniform(RY0 + ancho, RY1 - ancho)
        d = rr.uniform(-RW + ancho + 0.01, RW - ancho - 0.01)
        M = Matrix.Translation(punto(y, d, LECHO_Z)) @ Matrix.Rotation(rr.uniform(0, 6.3), 4, "Z") @ \
            Matrix.Diagonal((s * rr.uniform(1, 1.6), s, s * 0.55, 1))
        bmesh.ops.create_icosphere(bs, subdivisions=3, radius=1.0, matrix=M)
    o = malla("rio_cantos", bs, mat("apto_canto", (0.62, 0.60, 0.56), 0.5))
    for p in o.data.polygons:
        p.use_smooth = True
    # nenufares flotando en la lamina (por debajo de la tapa) con alguna flor de loto
    HOJA_N = mat("apto_nenufar", (0.10, 0.36, 0.12), 0.5)
    FLOR = mat("apto_flor_loto", (0.95, 0.62, 0.78), 0.4)
    bn, bf = bmesh.new(), bmesh.new()
    zh = AGUA_Z + 0.003
    for k in range(18):
        r = rr.uniform(0.05, 0.085)
        y = rr.uniform(RY0 + r + 0.02, RY1 - r - 0.02)
        d = rr.uniform(-RW + r + 0.015, RW - r - 0.015)
        c = punto(y, d, zh)
        giro = rr.uniform(0, 2 * math.pi)
        centro = bn.verts.new(c)
        borde, uvs = [], []
        LADOS = 36
        for i in range(LADOS + 1):
            a = giro + 0.35 + (2 * math.pi - 0.7) * i / LADOS  # la muesca: falta una cuna de 40 grados
            ondula = 1.0 + 0.025 * math.sin(i * 2.3 + k)       # borde algo ondulado, no un circulo perfecto
            borde.append(bn.verts.new((c.x + r * ondula * math.cos(a), c.y + r * ondula * math.sin(a), zh)))
            uvs.append((0.5 + 0.5 * ondula * math.cos(a - giro) * 0.97, 0.5 + 0.5 * ondula * math.sin(a - giro) * 0.97))
        uvl = bn.loops.layers.uv.verify()
        for i in range(LADOS):
            f = bn.faces.new((centro, borde[i], borde[i + 1]))
            for lp, t in zip(f.loops, ((0.5, 0.5), uvs[i], uvs[i + 1])):
                lp[uvl].uv = t
        if k % 4 == 0:                                         # flor: petalos en dos coronas (no llega a la tapa)
            for corona, (rp, hp) in enumerate(((0.025, 0.02), (0.015, 0.035))):
                for i in range(8):
                    a = i * math.pi / 4 + corona * 0.4
                    M = Matrix.Translation((c.x + rp * math.cos(a), c.y + rp * math.sin(a), AGUA_Z + hp)) @ \
                        Matrix.Rotation(a, 4, "Z") @ Matrix.Rotation(-0.5, 4, "Y") @ Matrix.Diagonal((0.022, 0.009, 0.004, 1))
                    bmesh.ops.create_icosphere(bf, subdivisions=1, radius=1.0, matrix=M)
    malla("rio_nenufares", bn, HOJA_N)
    o = malla("rio_flores", bf, FLOR)
    for p in o.data.polygons:
        p.use_smooth = True
    # koi: cada pez es una pieza suelta, quieto en su sitio de reposo, mirando a +Y (aguas abajo); el juego lo mueve
    for color, nombre in (((0.95, 0.42, 0.08), "naranja"), ((0.92, 0.9, 0.86), "blanco"), ((0.85, 0.25, 0.12), "rojo")):
        PEZ = mat("apto_pez_" + nombre, color, 0.35)
        for k in range(4):
            bp = bmesh.new()
            L = rr.uniform(0.09, 0.14)
            y = rr.uniform(RY0 + 0.3, RY1 - 0.3)
            base = Matrix.Translation(punto(y, rr.uniform(-0.1, 0.1), rr.uniform(-0.32, -0.18))) @ Matrix.Rotation(math.pi / 2, 4, "Z")
            bmesh.ops.create_icosphere(bp, subdivisions=2, radius=1.0, matrix=base @ Matrix.Diagonal((L * 0.5, L * 0.13, L * 0.16, 1)))
            cola = base @ Matrix.Translation((-L * 0.55, 0, 0)) @ Matrix.Diagonal((L * 0.14, L * 0.02, L * 0.13, 1))
            bmesh.ops.create_icosphere(bp, subdivisions=1, radius=1.0, matrix=cola)
            for lado in (-1, 1):                                # aletas pectorales
                aleta = base @ Matrix.Translation((L * 0.12, lado * L * 0.13, -L * 0.05)) @ Matrix.Diagonal((L * 0.07, L * 0.06, L * 0.01, 1))
                bmesh.ops.create_icosphere(bp, subdivisions=1, radius=1.0, matrix=aleta)
            o = malla("rio_pez_%s_%d" % (nombre, k), bp, PEZ)
            for p in o.data.polygons:
                p.use_smooth = True
    # bambu: macizo denso con posiciones al azar dentro de la jardinera
    bc, bh = bmesh.new(), bmesh.new()
    canas = []
    for k in range(95):
        px, py = rnd.uniform(x0 + 0.05, x1 - 0.05), rnd.uniform(y0 + 0.05, y1 - 0.05)
        # limites: techo de la doble altura, losa de la entreplanta (Y > 8) y vidrio de la escalera (X = 8,84)
        z0c = JH - 0.06
        bajo_losa = py > Y_LOSA - 0.35
        techo = (ALTA - LOSA - 0.3) if bajo_losa else (H - 0.35)
        alto = max(0.8, min(rnd.choice((rnd.uniform(1.2, 2.5), rnd.uniform(2.5, 4.2), rnd.uniform(4.0, H))), techo - z0c))
        for _ in range(40):
            incl = Euler((rnd.uniform(-0.09, 0.09), rnd.uniform(-0.09, 0.09), 0.0)).to_matrix().to_4x4()
            base = Matrix.Translation((px, py, z0c)) @ incl
            punta = base @ Vector((0, 0, alto))
            if not (x0 - 0.35 < punta.x < x1 - 0.08 and y0 < punta.y < y1):
                continue
            if punta.z > ALTA - LOSA - 0.3 and punta.y > Y_LOSA - 0.35:
                continue
            break
        else:
            base = Matrix.Translation((px, py, z0c))
        r = rnd.uniform(0.012, 0.022) + alto * 0.0045
        tramos = max(3, int(alto / rnd.uniform(0.3, 0.45)))
        lt = alto / tramos
        for t in range(tramos):                                # canuto a canuto, afinando hacia arriba
            ra = r * (1 - 0.45 * t / tramos)
            rb = r * (1 - 0.45 * (t + 1) / tramos)
            bmesh.ops.create_cone(bc, cap_ends=False, segments=8, radius1=ra, radius2=rb, depth=lt * 0.97,
                                  matrix=base @ Matrix.Translation((0, 0, t * lt + lt / 2)))
            bmesh.ops.create_cone(bc, cap_ends=True, segments=8, radius1=ra * 1.15, radius2=ra * 1.15, depth=0.018,
                                  matrix=base @ Matrix.Translation((0, 0, t * lt)))
        canas.append((base, alto, r))
        # hojas: ramilletes en el tercio superior
        for f in range(int(alto * 5)):
            z = rnd.uniform(alto * 0.55, alto)
            ang = rnd.uniform(0, 6.3)
            L = rnd.uniform(0.12, 0.22)
            M = base @ Matrix.Translation((0, 0, z)) @ Matrix.Rotation(ang, 4, "Z") @ Matrix.Rotation(rnd.uniform(0.6, 1.3), 4, "Y") \
                @ Matrix.Translation((0, 0, L * 0.9)) @ Matrix.Diagonal((0.018, 0.006, L, 1))
            e = M @ Vector((0, 0, 1))                     # punta de la hoja: que no cruce vidrio, losa ni techo
            if e.x > x1 - 0.03 or e.z > H - 0.08 or (e.z > ALTA - LOSA - 0.05 and e.y > Y_LOSA - 0.05):
                continue
            bmesh.ops.create_icosphere(bh, subdivisions=1, radius=1.0, matrix=M)
    for base, alto, r in canas:                                # enredaderas en espiral en algunas canas
        if rnd.random() < 0.6:
            continue
        top = rnd.uniform(0.6, alto * 0.8)
        fase, z = rnd.uniform(0, 6.3), 0.05
        while z < top:
            ang = fase + z * 3.2
            s = rnd.uniform(0.035, 0.06)
            M = base @ Matrix.Translation((math.cos(ang) * (r + 0.025), math.sin(ang) * (r + 0.025), z)) \
                @ Euler((rnd.uniform(0, 3), rnd.uniform(0, 3), ang), "XYZ").to_matrix().to_4x4() @ Matrix.Diagonal((s, s * 0.6, s * 0.15, 1))
            bmesh.ops.create_icosphere(bh, subdivisions=1, radius=1.0, matrix=M)
            z += rnd.uniform(0.05, 0.1)
    o = malla("escalera_bambu", bc, BAMBU)
    for p in o.data.polygons:
        p.use_smooth = True
    malla("escalera_enredaderas", bh, HOJA)


def pared_y(nombre, y, x0, x1, z0, z1, huecos=(), e=0.12):
    """Tabique perpendicular a Y con huecos de puerta (x_a, x_b) de 2,1 m de alto."""
    xs = [x0]
    for a, b in huecos:
        xs += [a, b]
    xs.append(x1)
    for i in range(0, len(xs), 2):
        if xs[i + 1] - xs[i] > 0.01:
            caja("%s_%d" % (nombre, i), xs[i], xs[i + 1], y - e / 2, y + e / 2, z0, z1, PARED)
    for a, b in huecos:
        if z1 - z0 > 2.1:
            caja(nombre + "_dintel", a, b, y - e / 2, y + e / 2, z0 + 2.1, z1, PARED)


def pared_x(nombre, x, y0, y1, z0, z1, huecos=(), e=0.12):
    ys = [y0]
    for a, b in huecos:
        ys += [a, b]
    ys.append(y1)
    for i in range(0, len(ys), 2):
        if ys[i + 1] - ys[i] > 0.01:
            caja("%s_%d" % (nombre, i), x - e / 2, x + e / 2, ys[i], ys[i + 1], z0, z1, PARED)
    for a, b in huecos:
        caja(nombre + "_dintel_%.1f" % a, x - e / 2, x + e / 2, a, b, z0 + 2.1, z1, PARED)


H, ALTA, LOSA = 5.5, 3.0, 0.25          # altura libre, cota de la entreplanta y canto de su losa
# --- envolvente: suelo, medianeras, techo y fachada con el ventanal ---
caja("suelo", 0, 10, 0, 30, -0.3, 0, SUELO)
caja("medianera_x10", 10, 10.2, 0, 30, 0, H, PARED)
caja("medianera_x0", -0.2, 0, 0, 30, 0, H, PARED, techo_col)        # oculta en las vistas de corte
caja("techo", -0.2, 10.2, 0, 30, H, H + 0.3, FORJADO, techo_col)
caja("fachada_baja", -0.2, 10.2, -0.4, 0, 0, 0.1, FACHADA)
caja("fachada_alta", -0.2, 10.2, -0.4, 0, 4.0, H, FACHADA)
caja("fachada_izq", -0.2, 0.8, -0.4, 0, 0.1, 4.0, FACHADA)
caja("fachada_der", 9.2, 10.2, -0.4, 0, 0.1, 4.0, FACHADA)
caja("ventanal", 0.8, 9.2, -0.25, -0.2, 0.1, 4.0, CRISTAL)
pared_y("fondo_galeria", 30, 0, 10, 0, H, huecos=[(8.85, 9.85)])   # puerta de entrada, en la planta alta
caja("puerta_entrada", 8.85, 9.85, 29.9, 30.1, ALTA, ALTA + 2.1, PUERTA)
# la puerta de la galeria esta en la planta alta: tapiamos su parte baja
caja("fondo_tapia_baja", 8.85, 9.85, 29.94, 30.06, 0, ALTA, PARED)
# y el dintel va sobre la puerta de arriba, no desde 2,1 m (taparia el vano: da al vestibulo del anillo)
bpy.data.objects.remove(bpy.data.objects["fondo_galeria_dintel"])
caja("fondo_galeria_dintel", 8.85, 9.85, 29.94, 30.06, ALTA + 2.1, H, PARED)

# --- entreplanta (Y 8-30) con baranda de vidrio sobre la sala ---
caja("entreplanta", 0, 8.8, 8, 30, ALTA - LOSA, ALTA, FORJADO)
caja("entreplanta_pasillo", 8.8, 10, 9.5, 30, ALTA - LOSA, ALTA, FORJADO)
caja("baranda_sala", 0, 8.8, 7.97, 8.03, ALTA, ALTA + 1.0, BARANDA)
bambu(8.1, 8.8, 3.0, 9.5)
# zonas acolchadas enmarcadas en madera barnizada
cojines("cojines_sala_x10", "x", 10.0, -1, 0.3, 2.9, 0.4, 3.6, 3, 4)
cojines("cojines_sala_x0", "x", 0.0, 1, 0.3, 7.7, 0.4, 2.6, 8, 3, techo_col)
cojines("cojines_antepecho", "y", 8.0, -1, 0.2, 8.6, 3.95, 5.3, 9, 2)
cojines("cojines_cocina", "y", 15.94, -1, 0.8, 4.3, 0.95, 2.5, 4, 2)
cojines("cabecero_dorm2", "x", 0.0, 1, 14.2, 16.9, ALTA + 0.4, ALTA + 1.6, 3, 2, techo_col)
cojines("cabecero_principal", "y", 18.94 + 0.12, 1, 4.2, 6.9, ALTA + 0.4, ALTA + 1.6, 3, 2)

# --- escalera abierta junto a la medianera: baja del pasillo (Y 9,5) a la sala (Y 4) ---

# --- planta baja ---
pared_y("pb_cocina_servicios", 16, 0, 10, 0, ALTA - LOSA, huecos=[(4.5, 5.5)])
pared_x("pb_aseo_despensa", 4.0, 16, 22, 0, ALTA - LOSA, huecos=[(17.0, 17.9)])
pared_y("pb_servicios_multiuso", 22, 0, 10, 0, ALTA - LOSA, huecos=[(7.0, 8.0)])
# muebles: sofa en L, mesa baja, mesa de comedor, cocina en linea e isla

# --- planta alta: habitaciones a un lado del pasillo lateral (X 8,8-10) ---
Z1 = ALTA
pared_x("pa_pasillo", 8.8, 9.5, 30, Z1, H, huecos=[(10.5, 11.4), (15.0, 15.9), (20.0, 20.9), (27.0, 28.0)])
pared_y("pa_estudio_dorm2", 13, 0, 8.8, Z1, H)
pared_y("pa_dorm2_principal", 19, 0, 8.8, Z1, H)
pared_y("pa_principal_recibidor", 26, 0, 8.8, Z1, H, huecos=[(6.0, 7.0)])
pared_x("pa_bano", 3.2, 19, 26, Z1, H, huecos=[(22.0, 22.8)])
pared_y("pa_estudio_baranda", 8.06, 0, 8.8, Z1 + 1.0, H)           # el estudio se asoma a la sala por la baranda

exec(compile(open(os.path.join(AQUI, "apartamento_a_detalle.py"), encoding="utf-8").read(), "apartamento_a_detalle.py", "exec"))

# --- luz y camaras ---
mundo = bpy.data.worlds.new("mundo")
esc.world = mundo
mundo.use_nodes = True
fondo = next(n for n in mundo.node_tree.nodes if n.type == "BACKGROUND")
fondo.inputs["Color"].default_value = (0.9, 0.92, 0.95, 1)
fondo.inputs["Strength"].default_value = 1.0
sol = bpy.data.objects.new("sol", bpy.data.lights.new("sol", "SUN"))
sol.data.energy = 3.0
sol.rotation_euler = (math.radians(40), math.radians(-20), math.radians(30))
esc.collection.objects.link(sol)

for e in [i.identifier for i in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items]:
    if "EEVEE" in e:
        esc.render.engine = e
        break
esc.render.resolution_x, esc.render.resolution_y = 1600, 1000
esc.render.film_transparent = False
try:
    esc.view_settings.view_transform = "Standard"
except TypeError:
    pass

exec(compile(open(os.path.join(AQUI, "apartamento_a_texturas.py"), encoding="utf-8").read(), "apartamento_a_texturas.py", "exec"))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(AQUI, "apartamento_a.blend"))

techo_col.hide_render = True


def vista(nombre, loc, rot, orto=None, mira=None, techo=False):
    techo_col.hide_render = not techo
    cd = bpy.data.cameras.new(nombre)
    if orto:
        cd.type = "ORTHO"
        cd.ortho_scale = orto
    else:
        cd.lens = 24
    cam = bpy.data.objects.new(nombre, cd)
    cam.location = loc
    cam.rotation_euler = [math.radians(a) for a in rot]
    esc.collection.objects.link(cam)
    if mira:
        bpy.context.view_layer.update()
        d = __import__("mathutils").Vector(mira) - cam.location
        cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    esc.camera = cam
    esc.render.filepath = os.path.join(SALIDA, nombre + ".png")
    bpy.ops.render.render(write_still=True)


vista("apto_a_corte", (-13, -8, 17), (0, 0, 0), mira=(5, 13, 0))              # perspectiva de corte, sin techo ni medianera
vista("apto_a_sala", (7.6, 7.6, 1.7), (0, 0, 0), mira=(3.5, 0, 2.2), techo=True)
vista("apto_a_escalera", (3.0, 1.5, 1.6), (0, 0, 0), mira=(9, 7, 2.2), techo=True)             # desde la cocina, mirando al ventanal
vista("apto_a_ventanal", (7.2, 2.6, 1.5), (0, 0, 0), mira=(9.3, 0.0, 1.4), techo=True)
vista("apto_a_cocina", (7.5, 9.0, 1.6), (0, 0, 0), mira=(1.5, 14.5, 1.0), techo=True)
vista("apto_a_dormitorio", (5.6, 25.3, ALTA + 1.6), (0, 0, 0), mira=(5.5, 19.5, ALTA + 0.6), techo=True)
vista("apto_a_bano", (2.9, 25.6, ALTA + 1.6), (0, 0, 0), mira=(0.5, 20.5, ALTA + 1.0), techo=True)
vista("apto_a_recibidor", (8.4, 26.4, ALTA + 1.6), (0, 0, 0), mira=(1.0, 29.0, ALTA + 1.0), techo=True)
esc.render.resolution_x, esc.render.resolution_y = 1000, 1400
vista("apto_a_planta", (5, 15, 40), (0, 0, 0), orto=32)          # planta desde arriba
print("apartamento A listo")
exec(compile(open(os.path.join(AQUI, "apartamento_a_exportar.py"), encoding="utf-8").read(), "apartamento_a_exportar.py", "exec"))
