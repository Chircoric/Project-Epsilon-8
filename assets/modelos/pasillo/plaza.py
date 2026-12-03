# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Plaza: nexo octogonal que reparte a 8 pasillos (estilo acolchado v2).

Se ejecuta dentro de Blender con pasillo_prototipo.blend abierto. Crea la coleccion `plaza`, en x = 104, y sus cajas
`choque_plaza_*` en `choques`. Usa sala_lib.py. Volver a ejecutarlo la rehace.

- Planta octogonal de apotema APOTEMA (6,3 m): unos 130 m2, como dos salas. Techo a ALTO = 4,4 m.
- Cada lado es una boca con la seccion del pasillo (la elipse de los modulos), con un aro acolchado alrededor; detras
  de cada boca empieza un tramo de pasillo (copias enlazadas del modulo 0), con su cuaderna en la cara de fuera del
  muro. Los pasillos salen en radial, cada 45 grados.
- En cada esquina del octogono, una pilastra acolchada tapa la junta de los dos muros.
- En el centro, dos pilares redondos (x = +-PILAR_X) con bandas acolchadas y capitel. Cada uno sale de una jardinera
  redonda con tierra y plantas, y alrededor de la jardinera hay un banco curvo con respaldo acolchado, en dos tramos.
- Techo: cornisa de luz calida por todo el perimetro, un anillo de neon con sus colgantes alrededor de los pilares
  y paneles acolchados encima de cada boca. Suelo con un anillo de goma.
"""
import bpy, bmesh, math, random
from mathutils import Vector, Matrix

LIB = bpy.path.abspath("//pasillo_lib.py")
exec(compile(open(LIB, encoding="utf-8").read(), LIB, "exec"))

# Otro script (plaza_rect.py) puede reutilizar estas herramientas: define antes NOMBRE_PLAZA, PREFIJO_PLAZA,
# ORIGEN_PLAZA y SOLO_HERRAMIENTAS = True, y este archivo no construye la plaza octogonal.
ORIGEN = Vector(globals().get("ORIGEN_PLAZA", (104.0, 0.0, 0.0)))
PREFIJO = globals().get("PREFIJO_PLAZA", "plaza_")
ALTO = 4.4
Z_COJIN = (0.14, 2.46)
Z_CORNISA = 4.1
SALA = bpy.path.abspath("//sala_lib.py")
exec(compile(open(SALA, encoding="utf-8").read(), SALA, "exec"))
COL = vaciar_sala(globals().get("NOMBRE_PLAZA", "plaza"))

APOTEMA = 6.3
GROSOR = 0.2
TAN = math.tan(math.radians(22.5))
PILAR_X = globals().get("PILAR_X_PLAZA", 2.25)
R_PILAR = 0.32
R_JARD = (0.85, 1.0)        # jardinera: radio de dentro y de fuera
R_BANCO = (1.08, 1.50)      # asiento del banco
random.seed(7)

MT = {
    "cojin": bpy.data.materials["cojin_carne"],
    "vivo": bpy.data.materials["vivo_cuero"],
    "estructura": bpy.data.materials["estructura_calida"],
    "metal": bpy.data.materials["metal_calido"],
    "goma": bpy.data.materials["goma_calida"],
    "luz": bpy.data.materials["luz_calida"],
    "mueble": mat("mueble_crema", (0.82, 0.72, 0.6), 0.45),
    "suelo": mat("suelo_plaza", (0.5, 0.4, 0.32), 0.5),
    "techo": mat("techo_plaza", (0.86, 0.8, 0.72), 0.5),
    "tierra": mat("tierra_jardin", (0.16, 0.1, 0.06), 0.95),
    "hoja": mat("hoja_verde", (0.12, 0.36, 0.12), 0.55),
    "hoja_clara": mat("hoja_verde_clara", (0.3, 0.52, 0.18), 0.55),
    "tallo": mat("tallo_planta", (0.25, 0.2, 0.1), 0.7),
}


def lado(k):
    """Lado k: direccion de su normal (hacia fuera), su tangente y el centro de su cara de dentro."""
    a = math.radians(45 * k)
    n = Vector((math.cos(a), math.sin(a), 0))
    t = Vector((-n.y, n.x, 0))
    return n, t, n * APOTEMA


def seccion_hueco():
    """La boca: la seccion del pasillo (u, z), del suelo de un lado al del otro pasando por el techo."""
    pts = [(1.95, 0.0), (1.95 - 0.107 * 0.5, 0.191), (1.843, 0.382)]
    for k in range(1, 40):
        th = -35.0 + 125.0 * k / 40
        p, _ = elipse(th)
        pts.append((p.x, p.y))
    pts.append((0.0, 3.45))
    der = pts[:]
    izq = [(-u, z) for (u, z) in reversed(der[:-1])]
    return der + izq


def rayo2d(poligono, c, d):
    mejor = 1e9
    n = len(poligono)
    for i in range(n):
        a, b = Vector(poligono[i]), Vector(poligono[(i + 1) % n])
        e = b - a
        den = d.x * (-e.y) - d.y * (-e.x)
        if abs(den) < 1e-9:
            continue
        w = a - c
        t = (w.x * (-e.y) - w.y * (-e.x)) / den
        u = (d.x * w.y - d.y * w.x) / den
        if t > 0 and -1e-6 <= u <= 1 + 1e-6:
            mejor = min(mejor, t)
    return mejor


# ============================================================================================ muros y bocas
def muros_plaza():
    bm, bar, bpil, bpan, bpv = (bmesh.new() for _ in range(5))
    hueco = seccion_hueco()
    hueco_cerrado = [(u, z if z > 0.001 else -0.03) for (u, z) in hueco] + [(-1.95, -0.03), (1.95, -0.03)]
    C = Vector((0.0, 1.6))
    nf = 160
    for k in range(8):
        n, t, P = lado(k)
        caras = []
        for d_, apo in ((0.0, APOTEMA), (GROSOR, APOTEMA + GROSOR)):
            mitad = apo * TAN
            rect = [(-mitad, -0.03), (mitad, -0.03), (mitad, ALTO), (-mitad, ALTO)]
            fila_h, fila_r = [], []
            for j in range(nf):
                a = 2 * math.pi * j / nf
                dd = Vector((math.cos(a), math.sin(a)))
                ph = C + dd * rayo2d(hueco_cerrado, C, dd)
                pr = C + dd * rayo2d(rect, C, dd)
                base = n * apo
                fila_h.append(bm.verts.new(base + t * ph.x + Z * ph.y))
                fila_r.append(bm.verts.new(base + t * pr.x + Z * pr.y))
            caras.append((fila_h, fila_r))
        (h0, r0), (h1, r1) = caras
        for j in range(nf):
            j2 = (j + 1) % nf
            bm.faces.new((h0[j], r0[j], r0[j2], h0[j2]))          # cara de dentro
            bm.faces.new((h1[j], h1[j2], r1[j2], r1[j]))          # cara de fuera
            bm.faces.new((h0[j], h0[j2], h1[j2], h1[j]))          # canto de la boca
            bm.faces.new((r0[j], r1[j], r1[j2], r0[j2]))          # canto de fuera (inglete con el vecino)
        # aro acolchado alrededor de la boca, en la cara de dentro, sobre dos zapatas
        camino = [P - n * 0.08 + t * u + Z * max(0.09, z) for (u, z) in [(1.95 + 0.08, 0.0), (2.03, 0.40)] + [(u * 1.0 + (0.08 if u > 0 else -0.08), z + 0.08 * (z / 3.45)) for (u, z) in hueco[1:-1] if z > 0.75] + [(-2.03, 0.40)] + [(-1.95 - 0.08, 0.0)]]
        tubo_camino(bar, camino, 0.08, False, 16, 0, 2)
        for s in (-1, 1):
            c = P - n * 0.08 + t * (s * 2.03)
            disco(bpv, (c.x, c.y), 0.11, 0.0, 0.025, 32)
            disco(bpv, (c.x, c.y), 0.088, 0.025, 0.09, 32)
        # paneles acolchados encima de la boca
        mitad = APOTEMA * TAN
        for (s0, s1) in ((-mitad + 0.25, -0.05), (0.05, mitad - 0.25)):
            viv = cojin_plano(bpan, P - t * 0.0, t, -n, s0, s1, 3.72, 4.05, nu=10, nv=6)
            tubo_camino(bpan, viv, 0.008, True, 8)
        # pilastra acolchada en la esquina (entre el lado k y el k+1)
        a = math.radians(45 * k + 22.5)
        v = Vector((math.cos(a), math.sin(a), 0)) * (APOTEMA / math.cos(math.radians(22.5)))
        vin = v - v.normalized() * 0.10
        tubo(bpil, (vin.x, vin.y, 0.16), (vin.x, vin.y, ALTO - 0.35), 0.12, 20)
        for z in (0.0, ALTO - 0.35):
            disco(bpv, (vin.x, vin.y), 0.16, z, z + 0.16, 24)
        # cajas de choque: dos jambas y el dintel
        for s in (-1, 1):
            q0 = P + t * (s * 1.95)
            q1 = P + n * GROSOR + t * (s * (APOTEMA + GROSOR) * TAN)
            choque("muro_%d_%s" % (k, "a" if s < 0 else "b"), (min(q0.x, q1.x), min(q0.y, q1.y), 0), (max(q0.x, q1.x), max(q0.y, q1.y), ALTO))
        q0, q1 = P + t * (-1.95), P + n * GROSOR + t * 1.95
        choque("muro_%d_dintel" % k, (min(q0.x, q1.x), min(q0.y, q1.y), 3.45), (max(q0.x, q1.x), max(q0.y, q1.y), ALTO))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    bmesh.ops.dissolve_degenerate(bm, dist=1e-4, edges=bm.edges)
    pieza("muros", bm, MT["estructura"], bisel=0.0)
    pieza("bocas_aro", bar, MT["vivo"])
    pieza("pilastras", bpil, MT["cojin"])
    pieza("pilastras_pies", bpv, MT["metal"], bisel=0.01, seg=2)
    pieza("paneles", bpan, MT["cojin"])
    # suelo y techo octogonales, que entran bajo y sobre los muros
    oct_ = [(math.cos(math.radians(22.5 + 45 * k)) * (APOTEMA + GROSOR) / math.cos(math.radians(22.5)),
             math.sin(math.radians(22.5 + 45 * k)) * (APOTEMA + GROSOR) / math.cos(math.radians(22.5))) for k in range(8)]
    bs, bg = bmesh.new(), bmesh.new()
    prisma(bs, oct_, lambda a, b, z: (a, b, z), -0.12, 0.0)
    anillo(bg, Vector((0, 0, 0.003)), Vector((0, 0, 1)), 4.0, 4.5, 0.006, 96)
    pieza("suelo", bs, MT["suelo"], bisel=0.01, seg=2)
    pieza("suelo_anillo", bg, MT["goma"], suave=False)
    choque("suelo", (-6.8, -6.8, -0.12), (6.8, 6.8, 0.0))
    choque("techo", (-6.8, -6.8, ALTO), (6.8, 6.8, ALTO + 0.12))


def cornisa_plaza():
    """Cornisa por todo el perimetro y franja de luz encima; anillo de neon con colgantes en el centro."""
    bc, bl, bn, bh = (bmesh.new() for _ in range(4))
    for (d, r, z, b_) in ((0.14, 0.09, Z_CORNISA + 0.05, bc),):
        pts = []
        for k in range(8):
            a = math.radians(22.5 + 45 * k)
            R = (APOTEMA - d) / math.cos(math.radians(22.5))
            pts.append(Vector((math.cos(a) * R, math.sin(a) * R, z)))
        tubo_camino(b_, pts, r, True, 16, 0, 0)
    for k in range(8):
        a0, a1 = math.radians(22.5 + 45 * k), math.radians(22.5 + 45 * (k + 1))
        R = (APOTEMA - 0.14) / math.cos(math.radians(22.5))
        p0 = Vector((math.cos(a0) * R, math.sin(a0) * R, 0))
        p1 = Vector((math.cos(a1) * R, math.sin(a1) * R, 0))
        q0, q1 = p0 * 0.97, p1 * 0.97
        v = [bl.verts.new((p.x, p.y, Z_CORNISA + 0.145)) for p in (p0, p1, q1, q0)]
        bl.faces.new(list(reversed(v)))
    rn = 3.6
    pts = [Vector((rn * math.cos(2 * math.pi * k / 96), rn * math.sin(2 * math.pi * k / 96), ALTO - 0.35)) for k in range(96)]
    tubo_camino(bn, pts, 0.035, True, 14, 0, 0)
    for k in range(12):
        a = 2 * math.pi * (k + 0.5) / 12
        x, y = rn * math.cos(a), rn * math.sin(a)
        tubo(bh, (x, y, ALTO - 0.39), (x, y, ALTO), 0.01, 10)
        # base en el techo (en el hueco entre las dos coronas de cojines): roseta plana pegada al techo, collar
        # y cuatro tornillos de cabeza abombada en su cara de abajo
        bmesh.ops.create_cone(bh, cap_ends=True, segments=32, radius1=0.055, radius2=0.065, depth=0.022, matrix=T((x, y, ALTO - 0.011)))
        anillo(bh, Vector((x, y, ALTO - 0.03)), Vector((0, 0, 1)), 0.01, 0.02, 0.016, 16)
        for j in range(4):
            q = 2 * math.pi * j / 4 + math.pi / 4
            perno(bh, (x + 0.04 * math.cos(q), y + 0.04 * math.sin(q), ALTO - 0.022), Vector((0, 0, -1)), r=0.007, h=0.004)
        anillo(bh, Vector((x, y, ALTO - 0.35)), Vector((-math.sin(a), math.cos(a), 0)), 0.038, 0.048, 0.03, 16)
    pieza("cornisa", bc, MT["mueble"])
    pieza("cornisa_luz", bl, MT["luz"], suave=False)
    pieza("neon", bn, MT["luz"])
    pieza("neon_colgantes", bh, MT["metal"], bisel=0.002, seg=1)


# ============================================================================================ techo conico y cojines
R_CONO = (1.5, 0.75)        # radio del cono abajo (hueco del techo) y arriba
Z_CONO = 5.1                # altura de arriba del cono


def cojin_param(bm, bv, F, nu=12, nv=10, grosor=0.225, hueco=0.018, borde=0.06):
    """Cojin sobre una superficie F(u, v) -> (punto, normal hacia la sala), u y v en [0, 1], con su vivo."""
    def largo(fu):
        pts = [fu(k / 16) for k in range(17)]
        return sum((pts[k + 1] - pts[k]).length for k in range(16))
    lu = largo(lambda u: F(u, 0.5)[0])
    lv = largo(lambda v: F(0.5, v)[0])
    hu, hv = hueco / lu, hueco / lv
    us = [hu + (1 - 2 * hu) * i / nu for i in range(nu + 1)]
    vs = [hv + (1 - 2 * hv) * j / nv for j in range(nv + 1)]
    front, back = {}, {}
    for i, u in enumerate(us):
        du = min(i, nu - i) / nu * lu
        for j, v in enumerate(vs):
            dv = min(j, nv - j) / nv * lv
            p, n = F(u, v)
            e = math.sin(min(1.0, min(du, dv) / borde) * math.pi / 2)
            puff = 0.25 * grosor * math.sin(math.pi * i / nu) * math.sin(math.pi * j / nv)
            front[i, j] = bm.verts.new(p + n * (max(0.006, grosor * e) + puff * e))
            back[i, j] = bm.verts.new(p)
    for i in range(nu):
        for j in range(nv):
            bm.faces.new((front[i, j], front[i + 1, j], front[i + 1, j + 1], front[i, j + 1]))
            bm.faces.new((back[i, j], back[i, j + 1], back[i + 1, j + 1], back[i + 1, j]))
    bij = [(i, 0) for i in range(nu)] + [(nu, j) for j in range(nv)] + [(i, nv) for i in range(nu, 0, -1)] + [(0, j) for j in range(nv, 0, -1)]
    for k in range(len(bij)):
        a_, b_ = bij[k], bij[(k + 1) % len(bij)]
        bm.faces.new((front[a_], back[a_], back[b_], front[b_]))
    ins = 2
    vivo = [front[i, j].co.copy() for (i, j) in
            [(i, ins) for i in range(ins, nu - ins + 1)] + [(nu - ins, j) for j in range(ins + 1, nv - ins + 1)] +
            [(i, nv - ins) for i in range(nu - ins - 1, ins - 1, -1)] + [(ins, j) for j in range(nv - ins - 1, ins, -1)]]
    tubo_camino(bv, vivo, 0.008, True, 10, 0, 1)


def contorno_planta():
    """El contorno exterior de la planta (por fuera de los muros), en (x, y). La plaza rectangular lo redefine."""
    return [(math.cos(math.radians(22.5 + 45 * k)) * (APOTEMA + GROSOR) / math.cos(math.radians(22.5)),
             math.sin(math.radians(22.5 + 45 * k)) * (APOTEMA + GROSOR) / math.cos(math.radians(22.5))) for k in range(8)]


CORONA_FUERA = (3.82, 5.55)   # corona de cojines entre el neon y la cornisa


def techo_plaza():
    """Losa del techo con el hueco del cono, el cono truncado acolchado, el medallon de arriba y los cojines del techo."""
    oct_ = contorno_planta()
    bt = bmesh.new()
    nf = 128
    filas = []
    for j in range(nf):
        a = 2 * math.pi * j / nf
        d = Vector((math.cos(a), math.sin(a)))
        ro = rayo2d(oct_, Vector((0, 0)), d)
        filas.append([bt.verts.new((d.x * r, d.y * r, z)) for (r, z) in
                      ((R_CONO[0], ALTO), (ro, ALTO), (ro, ALTO + 0.12), (R_CONO[0], ALTO + 0.12))])
    for j in range(nf):
        a_, b_ = filas[j], filas[(j + 1) % nf]
        for k in range(4):
            bt.faces.new((a_[k], b_[k], b_[(k + 1) % 4], a_[(k + 1) % 4]))
    pieza("techo", bt, MT["techo"], bisel=0.0)
    # cono truncado: chapa del hueco del techo hasta arriba, con un collar redondo en el borde de abajo
    bc, bcol = bmesh.new(), bmesh.new()
    n = 96
    anillos = []
    for (r, z) in ((R_CONO[0], ALTO), (R_CONO[1], Z_CONO)):
        anillos.append([bc.verts.new((r * math.cos(2 * math.pi * k / n), r * math.sin(2 * math.pi * k / n), z)) for k in range(n)])
    for k in range(n):
        k2 = (k + 1) % n
        bc.faces.new((anillos[0][k], anillos[0][k2], anillos[1][k2], anillos[1][k]))
    tapa = [bc.verts.new((R_CONO[1] * math.cos(2 * math.pi * k / n), R_CONO[1] * math.sin(2 * math.pi * k / n), Z_CONO + 0.02)) for k in range(n)]
    for k in range(n):
        k2 = (k + 1) % n
        bc.faces.new((anillos[1][k], anillos[1][k2], tapa[k2], tapa[k]))
    bc.faces.new(list(reversed(tapa)))
    o = pieza("cono", bc, MT["estructura"])
    o.modifiers.new("grosor", "SOLIDIFY").thickness = -0.03
    pts = [Vector(((R_CONO[0] + 0.02) * math.cos(2 * math.pi * k / 96), (R_CONO[0] + 0.02) * math.sin(2 * math.pi * k / 96), ALTO - 0.03)) for k in range(96)]
    tubo_camino(bcol, pts, 0.06, True, 16, 0, 0)
    pieza("cono_collar", bcol, MT["vivo"])
    # cojines del cono: doce paneles trapeciales sobre la superficie inclinada
    bcj, bvj = bmesh.new(), bmesh.new()
    lado_v = Vector((R_CONO[1] - R_CONO[0], Z_CONO - ALTO))
    for k in range(12):
        a0, a1 = 2 * math.pi * k / 12, 2 * math.pi * (k + 1) / 12
        def F(u, v, a0=a0, a1=a1):
            a = a0 + (a1 - a0) * u
            r = R_CONO[0] + (R_CONO[1] - R_CONO[0]) * (0.08 + 0.72 * v)
            z = ALTO + (Z_CONO - ALTO) * (0.08 + 0.72 * v)
            radial = Vector((math.cos(a), math.sin(a), 0))
            tang = Vector((lado_v.x * radial.x, lado_v.x * radial.y, lado_v.y)).normalized()
            nrm = (-radial * lado_v.y + Vector((0, 0, lado_v.x))).normalized()    # hacia el eje y hacia abajo
            if nrm.z > 0:
                nrm = -nrm
            return Vector((r * math.cos(a), r * math.sin(a), z)) + nrm * 0.03, nrm
        cojin_param(bcj, bvj, F, nu=8, nv=8, grosor=0.175)
    # medallon de arriba (mira hacia abajo), difusor en medio y anillo de neon con grapas
    def Fm(u, v):
        a = 2 * math.pi * u
        r = 0.08 + (R_CONO[1] - 0.12) * v
        return Vector((r * math.cos(a), r * math.sin(a), Z_CONO - 0.01)), Vector((0, 0, -1))
    bme, bmv = bmesh.new(), bmesh.new()
    for k in range(6):
        cojin_param(bme, bmv, lambda u, v, k=k: Fm((k + u) / 6, v), nu=6, nv=6, grosor=0.15)
    bd, bn, bg = bmesh.new(), bmesh.new(), bmesh.new()
    bmesh.ops.create_cone(bd, cap_ends=True, segments=48, radius1=0.10, radius2=0.10, depth=0.02, matrix=T((0, 0, Z_CONO - 0.02)))
    for r in (0.05, 0.085):
        anillo(bd, Vector((0, 0, Z_CONO - 0.035)), Vector((0, 0, 1)), r - 0.006, r, 0.01, 48, mi=1)
    rn = R_CONO[1] + 0.07                         # entre los cojines del cono y el medallon
    zs = ALTO + (Z_CONO - ALTO) * (R_CONO[0] - rn) / (R_CONO[0] - R_CONO[1])   # el cono a ese radio
    zn = zs - 0.05
    pts = [Vector((rn * math.cos(2 * math.pi * k / 96), rn * math.sin(2 * math.pi * k / 96), zn)) for k in range(96)]
    tubo_camino(bn, pts, 0.02, True, 12, 0, 0)
    for k in range(12):
        a = 2 * math.pi * (k + 0.5) / 12
        x, y = rn * math.cos(a), rn * math.sin(a)
        tubo(bg, (x, y, zn), (x, y, zs + 0.01), 0.006, 8)
        bmesh.ops.create_cone(bg, cap_ends=True, segments=16, radius1=0.026, radius2=0.018, depth=0.015, matrix=T((x, y, zs - 0.035)))
        anillo(bg, Vector((x, y, zn)), Vector((-math.sin(a), math.cos(a), 0)), 0.022, 0.03, 0.02, 16)
    pieza("cono_cojines", bcj, MT["cojin"])
    pieza("cono_cojines_vivos", bvj, MT["vivo"])
    pieza("medallon", bme, MT["cojin"])
    pieza("medallon_vivos", bmv, MT["vivo"])
    pieza("difusor", bd, [MT["estructura"], MT["metal"]], bisel=0.003, seg=2)
    pieza("cono_neon", bn, MT["luz"])
    pieza("cono_neon_grapas", bg, MT["metal"], bisel=0.002, seg=1)
    luz_area("luz_cono", (0, 0), 1.0, 1.0, 120, (1.0, 0.82, 0.6), z=Z_CONO - 0.15)
    # cojines del techo: corona de dentro (entre el cono y el neon, sin tocar los capiteles) y corona de fuera
    btc, btv = bmesh.new(), bmesh.new()
    def sector(r0, r1, a0, a1):
        def F(u, v):
            a = a0 + (a1 - a0) * u
            r = r0 + (r1 - r0) * v
            return Vector((r * math.cos(a), r * math.sin(a), ALTO)), Vector((0, 0, -1))
        cojin_param(btc, btv, F, nu=10, nv=8, grosor=0.20)
    hueco_cap = math.radians(27)
    for base in (0.0, math.pi):
        a_ini, a_fin = base + hueco_cap, base + math.pi - hueco_cap
        n = 4
        for i in range(n):
            sector(R_CONO[0] + 0.15, 3.40, a_ini + (a_fin - a_ini) * i / n, a_ini + (a_fin - a_ini) * (i + 1) / n)
    # junto a los capiteles, dos medias coronas que pasan por fuera de ellos
    for base in (0.0, math.pi):
        sector(2.98, 3.40, base - hueco_cap, base + hueco_cap)
    for i in range(16):
        sector(CORONA_FUERA[0], CORONA_FUERA[1], 2 * math.pi * i / 16, 2 * math.pi * (i + 1) / 16)
    pieza("techo_cojines", btc, MT["cojin"])
    pieza("techo_cojines_vivos", btv, MT["vivo"])


# ============================================================================================ pilares, jardineras, bancos
def hoja_planta(bm, base, direccion, largo, ancho, caida, mi=0, n=8):
    """Una hoja: tira que sale de base hacia direccion, se arquea hacia abajo (caida) y se afina en la punta."""
    d = Vector(direccion).normalized()
    lat = d.cross(Z)
    if lat.length < 1e-6:
        lat = Vector((1, 0, 0))
    lat.normalize()
    filas = []
    for i in range(n + 1):
        s = i / n
        c = base + d * (largo * s) + Z * (largo * 0.35 * math.sin(math.pi * s * 0.8) - caida * s * s)
        w = ancho * math.sin(math.pi * min(1.0, s * 1.1 + 0.05)) * (1 - 0.3 * s)
        filas.append((bm.verts.new(c - lat * w / 2), bm.verts.new(c + Z * (w * 0.15) ), bm.verts.new(c + lat * w / 2)))
    for i in range(n):
        a, b = filas[i], filas[i + 1]
        for j in range(2):
            f = bm.faces.new((a[j], a[j + 1], b[j + 1], b[j]))
            f.material_index = mi
            f.smooth = True


def planta(bm, bt, c, alto, nhojas, mi_base=0):
    """Una planta: unos tallos que salen de la tierra y hojas en abanico."""
    for i in range(nhojas):
        a = 2 * math.pi * i / nhojas + random.uniform(-0.2, 0.2)
        el = random.uniform(0.25, 0.9)
        h0 = random.uniform(0.0, alto * 0.5)
        base = c + Z * h0
        if h0 > 0.05:
            tubo(bt, c, base, 0.008, 6)
        d = Vector((math.cos(a), math.sin(a), el))
        hoja_planta(bm, base, d, random.uniform(0.25, 0.45) * alto / 0.8, random.uniform(0.06, 0.1), random.uniform(0.05, 0.2),
                    mi=(i + mi_base) % 2)


def centro():
    bp, bband, bcap, bj, bjr, bti, bs, bsr, bpie, bh, btal, bbv, baro = (bmesh.new() for _ in range(13))
    for sx in (-1, 1):
        c = Vector((sx * PILAR_X, 0.0, 0.0))
        # pilar con bandas acolchadas, base y capitel
        tubo(bp, (c.x, 0, 0.0), (c.x, 0, ALTO), R_PILAR, 32)
        # el pilar acolchado: dos filas de ocho cojines alrededor, entre dos aros de acero
        for (z0, z1) in ((1.10, 2.48), (2.48, 3.86)):
            for i in range(8):
                def F(u, v, i=i, z0=z0, z1=z1, cx=c.x):
                    a = 2 * math.pi * (i + u) / 8
                    rad = Vector((math.cos(a), math.sin(a), 0))
                    return Vector((cx, 0, z0 + (z1 - z0) * v)) + rad * R_PILAR, rad
                cojin_param(bband, bbv, F, nu=6, nv=12, grosor=0.175)
        for z in (1.07, 3.89):
            anillo(baro, Vector((c.x, 0, z)), Vector((0, 0, 1)), R_PILAR, R_PILAR + 0.10, 0.06, 48)
        bmesh.ops.create_cone(bcap, cap_ends=True, segments=48, radius1=R_PILAR + 0.02, radius2=R_PILAR + 0.32, depth=0.45,
                              matrix=T((c.x, 0, ALTO - 0.225)))
        # jardinera redonda: muro, borde acolchado y tierra con el pilar en medio
        anillo(bj, Vector((c.x, 0, 0.45)), Vector((0, 0, 1)), R_JARD[0], R_JARD[1], 0.9, 64)
        pts = [Vector((c.x + (R_JARD[0] + R_JARD[1]) / 2 * math.cos(2 * math.pi * k / 64),
                       (R_JARD[0] + R_JARD[1]) / 2 * math.sin(2 * math.pi * k / 64), 0.92)) for k in range(64)]
        tubo_camino(bjr, pts, 0.09, True, 16, 0, 0)
        anillo(bti, Vector((c.x, 0, 0.74)), Vector((0, 0, 1)), R_PILAR, R_JARD[0], 0.04, 64)
        # banco curvo en dos tramos (con paso hacia el otro pilar y hacia fuera): asiento, respaldo y patas
        for (g0, g1) in ((25, 155), (205, 335)):
            g0r, g1r = math.radians(g0), math.radians(g1)
            n = 40
            def sector(r0, r1, z0, z1, b):
                fila = []
                for i in range(n + 1):
                    a = g0r + (g1r - g0r) * i / n
                    ca, sa = math.cos(a), math.sin(a)
                    fila.append([b.verts.new((c.x + r * ca, r * sa, z)) for (r, z) in ((r0, z0), (r1, z0), (r1, z1), (r0, z1))])
                for i in range(n):
                    a_, b_ = fila[i], fila[i + 1]
                    for j in range(4):
                        b.faces.new((a_[j], a_[(j + 1) % 4], b_[(j + 1) % 4], b_[j]))
                b.faces.new(fila[0])
                b.faces.new(list(reversed(fila[-1])))
            sector(R_BANCO[0], R_BANCO[1], 0.40, 0.48, bs)                 # asiento
            sector(R_JARD[1], R_JARD[1] + 0.08, 0.52, 0.86, bsr)            # respaldo, contra la jardinera
            sector(R_BANCO[0] + 0.02, R_BANCO[1] - 0.04, 0.36, 0.40, bpie)  # bastidor bajo el asiento
            for i in range(4):
                a = g0r + (g1r - g0r) * (i + 0.5) / 4
                p = Vector((c.x + 1.30 * math.cos(a), 1.30 * math.sin(a), 0))
                caja(bpie, (p.x - 0.05, p.y - 0.05, 0.0), (p.x + 0.05, p.y + 0.05, 0.36))
                q = Vector((c.x + 1.04 * math.cos(a), 1.04 * math.sin(a), 0))  # escuadra al muro de la jardinera
                caja(bpie, (min(p.x, q.x) - 0.02, min(p.y, q.y) - 0.02, 0.33), (max(p.x, q.x) + 0.02, max(p.y, q.y) + 0.02, 0.36))
        # plantas en la tierra, alrededor del pilar
        for i in range(12):
            a = 2 * math.pi * i / 12 + 0.3
            r = random.uniform(R_PILAR + 0.12, R_JARD[0] - 0.12)
            planta(bh, btal, Vector((c.x + r * math.cos(a), r * math.sin(a), 0.76)), random.uniform(0.9, 1.5), random.randint(14, 22), i)
        choque("pilar_%s" % ("b" if sx < 0 else "e"), (c.x - R_JARD[1], -R_JARD[1], 0), (c.x + R_JARD[1], R_JARD[1], ALTO))
        choque("banco_%s_n" % ("b" if sx < 0 else "e"), (c.x - R_BANCO[1], R_JARD[1], 0), (c.x + R_BANCO[1], R_BANCO[1], 0.48))
        choque("banco_%s_s" % ("b" if sx < 0 else "e"), (c.x - R_BANCO[1], -R_BANCO[1], 0), (c.x + R_BANCO[1], -R_JARD[1], 0.48))
    pieza("pilares", bp, MT["estructura"], bisel=0.0)
    pieza("pilares_cojines", bband, MT["cojin"])
    pieza("pilares_cojines_vivos", bbv, MT["vivo"])
    pieza("pilares_aros", baro, MT["metal"], bisel=0.006, seg=2)
    pieza("pilares_capitel", bcap, MT["mueble"])
    pieza("jardineras", bj, MT["mueble"], bisel=0.01, seg=2)
    pieza("jardineras_borde", bjr, MT["vivo"])
    pieza("jardineras_tierra", bti, MT["tierra"], suave=False)
    pieza("bancos_asiento", bs, MT["cojin"], bisel=0.03, seg=4)
    pieza("bancos_respaldo", bsr, MT["cojin"], bisel=0.03, seg=4)
    pieza("bancos_patas", bpie, MT["metal"], bisel=0.008, seg=2)
    pieza("plantas", bh, [MT["hoja"], MT["hoja_clara"]])
    pieza("plantas_tallos", btal, MT["tallo"])


# ============================================================================================ pasillos de las bocas
def pasillos():
    mods = [o for o in bpy.data.objects if (o.name.endswith("_0") or o.name.endswith("_0_b")) and o.type == "MESH"
            and o.users_collection and o.users_collection[0].name == "pasillo_prototipo"]
    for k in range(8):
        a = math.radians(45 * k)
        R = Matrix.Rotation(a - math.pi / 2, 4, "Z")
        base = T(ORIGEN) @ R @ T((0, APOTEMA + GROSOR, 0))
        for srcn, z in (("prueba_luz_0", 3.15), ("prueba_techo_0", 2.6)):             # luz del tramo, como en el pasillo
            sl = bpy.data.objects.get(srcn)
            if sl:
                ol = bpy.data.objects.new("plaza_boca%d_%s" % (k, srcn), sl.data)
                COL.objects.link(ol)
                ol.matrix_world = base @ T((0, 1.0, z))
        for src in mods:
            o = bpy.data.objects.new("plaza_boca%d_%s" % (k, src.name), src.data)
            COL.objects.link(o)
            o.matrix_world = base @ src.matrix_world
            for m in src.modifiers:
                nm = o.modifiers.new(m.name, m.type)
                for p in ("width", "segments", "limit_method", "angle_limit", "harden_normals", "keep_sharp", "profile", "levels", "render_levels"):
                    if hasattr(m, p):
                        try:
                            setattr(nm, p, getattr(m, p))
                        except Exception:
                            pass


def main():
    muros_plaza()
    cornisa_plaza()
    techo_plaza()
    centro()
    pasillos()
    luz_area("luz_centro", (0, 0), 8.0, 4.0, 900, (1.0, 0.84, 0.66))
    o = luz_area("luz_techo", (0, 0), 11.0, 11.0, 400, (1.0, 0.82, 0.62), z=Z_CORNISA + 0.1)
    o.rotation_euler = (math.pi, 0, 0)
    c = bpy.data.objects.new(PREFIJO + "camara", bpy.data.cameras.new(PREFIJO + "camara"))
    COL.objects.link(c)
    c.data.lens = 14
    c.location = ORIGEN + Vector((-0.5, -5.2, 1.7))
    c.rotation_euler = (math.radians(85), 0, math.radians(8))


if not globals().get("SOLO_HERRAMIENTAS"):
    main()
