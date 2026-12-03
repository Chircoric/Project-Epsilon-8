# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Hospital modular de la nave (estilo acolchado v2): cuatro modulos que se enganchan a los pasillos.

Se ejecuta dentro de Blender con pasillo_prototipo.blend abierto. Reutiliza enfermeria.py (camillas, armarios,
escaner, escritorio, lavabo) y sala_lib.py. Crea una coleccion por modulo, en fila a partir de x = 150:

| Coleccion          | Prefijo | Que hay |
|--------------------|---------|---------|
| hosp_camillas      | hcam_   | tres camillas completas, armarios de suministros, lavabo clinico |
| hosp_diagnostico   | hdia_   | tomografo (TAC) detallado con camilla movil, puesto de control |
| hosp_espera        | hesp_   | recepcion, filas de asientos acolchados, jardineras con plantas, pantalla |
| hosp_farmacia      | hfar_   | estanterias con cajas, neveras de farmacos, mostrador con ventanilla |

Carcasa comun: sala de 8 x 7 m (x de -4 a 4, y de 0 a 7), techo a 3,6 m. La entrada es una boca con la seccion del
pasillo en el muro de y = 0 (centrada en x = 0), con su aro acolchado; por fuera empieza un tramo de pasillo (copia
del modulo 0, girado), con su cuaderna en la cara de fuera del muro: el modulo se engancha al final de cualquier
pasillo o en una boca de las plazas. Volver a ejecutarlo rehace los cuatro modulos y sus cajas.
"""
import bpy, bmesh, math, random
from mathutils import Vector, Matrix

SOLO_HERRAMIENTAS = True
_E = bpy.path.abspath("//enfermeria.py")
exec(compile(open(_E, encoding="utf-8").read(), _E, "exec"))
_D = bpy.path.abspath("//hospital_detalle.py")
exec(compile(open(_D, encoding="utf-8").read(), _D, "exec"))
_M = bpy.path.abspath("//maquinas_hospital.py")       # TAC y rayos X con detalle: sustituyen a los de hospital_detalle
exec(compile(open(_M, encoding="utf-8").read(), _M, "exec"))

ALTO = 3.6
Z_CORNISA = 3.30
Z_COJIN = (0.14, 3.10)
FILAS = ((0.14, 1.30), (1.30, 2.20), (2.20, 3.10))
X0, X1, Y0, Y1 = -4.0, 4.0, 0.0, 7.0
G = 0.2
random.seed(11)


# ============================================================================================ carcasa
def seccion_hueco():
    pts = [(1.95, 0.0), (1.8965, 0.191), (1.843, 0.382)]
    for k in range(1, 40):
        p, _ = elipse(-35.0 + 125.0 * k / 40)
        pts.append((p.x, p.y))
    pts.append((0.0, 3.45))
    return pts + [(-u, z) for (u, z) in reversed(pts[:-1])]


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


def camino_aro():
    """Eje del tubo acolchado que rodea la boca (0,08 m de radio), en coordenadas de la sala."""
    hueco = seccion_hueco()
    return [Vector((u, 0.08, max(0.09, z))) for (u, z) in
            [(2.03, 0.0)] + [(2.03, 0.40)] + [(u + (0.08 if u > 0 else -0.08), z + 0.08 * (z / 3.45)) for (u, z) in hueco[1:-1] if z > 0.75] + [(-2.03, 0.40)] + [(-2.03, 0.0)]]


def semiancho_aro(holgura=0.03):
    """Funcion z -> semiancho exterior del aro a esa altura, mas una holgura: el canto de los cojines vecinos."""
    cam = camino_aro()
    pts = []
    for p, q in zip(cam, cam[1:]):
        for k in range(12):
            r = p.lerp(q, k / 12)
            pts.append((abs(r.x), r.z))
    R = 0.08

    def fz(z):
        m = 2.14 if z < 0.15 else 0.0                     # zapatas del pie
        for u, zc in pts:
            dz = abs(zc - z)
            if dz < R:
                m = max(m, u + math.sqrt(R * R - dz * dz))
        return m + holgura
    return fz


def a_fondo(bm, xc):
    """Lleva una malla hecha para el muro de y = 0 al muro del fondo (y = Y1), girada 180 grados y centrada en xc."""
    for v in bm.verts:
        v.co.x, v.co.y = xc - v.co.x, Y1 - v.co.y
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces) if bm.faces else None


def muro_boca(fondo_xc=None):
    """Muro de y = 0 con la boca del pasillo: cara de dentro (y = 0), de fuera (y = -G), canto del hueco y del muro.
    Con fondo_xc, la misma boca en el muro del fondo, centrada en x = fondo_xc."""
    bm, bar, bpv = bmesh.new(), bmesh.new(), bmesh.new()
    hueco = seccion_hueco()
    hc = [(u, z if z > 0.001 else -0.03) for (u, z) in hueco] + [(-1.95, -0.03), (1.95, -0.03)]
    if fondo_xc is None:
        rect = [(X0 - G, -0.03), (X1 + G, -0.03), (X1 + G, ALTO), (X0 - G, ALTO)]
    else:
        rect = [(fondo_xc - X1 - G, -0.03), (fondo_xc - X0 + G, -0.03), (fondo_xc - X0 + G, ALTO), (fondo_xc - X1 - G, ALTO)]
    C = Vector((0.0, 1.6))
    nf = 160
    caras = []
    for y in (0.0, -G):
        fh, fr = [], []
        for j in range(nf):
            a = 2 * math.pi * j / nf
            dd = Vector((math.cos(a), math.sin(a)))
            ph, pr = C + dd * rayo2d(hc, C, dd), C + dd * rayo2d(rect, C, dd)
            fh.append(bm.verts.new((ph.x, y, ph.y)))
            fr.append(bm.verts.new((pr.x, y, pr.y)))
        caras.append((fh, fr))
    (h0, r0), (h1, r1) = caras
    for j in range(nf):
        j2 = (j + 1) % nf
        bm.faces.new((h0[j], h0[j2], r0[j2], r0[j]))
        bm.faces.new((h1[j], r1[j], r1[j2], h1[j2]))
        bm.faces.new((h0[j], h1[j], h1[j2], h0[j2]))
        bm.faces.new((r0[j], r0[j2], r1[j2], r1[j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    tubo_camino(bar, camino_aro(), 0.08, False, 16, 0, 2)
    for s in (-1, 1):
        disco(bpv, (s * 2.03, 0.08), 0.11, 0.0, 0.025, 32)
        disco(bpv, (s * 2.03, 0.08), 0.088, 0.025, 0.09, 32)
    if fondo_xc is not None:
        for b in (bm, bar, bpv):
            a_fondo(b, fondo_xc)
        pieza("muro_fondo", bm, M_("estructura_calida"), bisel=0.0)
        pieza("fondo_boca_aro", bar, M_("vivo_cuero"))
        pieza("fondo_boca_zapatas", bpv, M_("metal_calido"), bisel=0.01, seg=2)
        x0b, x1b = fondo_xc - 1.95, fondo_xc + 1.95
        choque("fondo_jamba_b", (X0 - G, Y1, 0), (x0b, Y1 + G, ALTO))
        choque("fondo_jamba_e", (x1b, Y1, 0), (X1 + G, Y1 + G, ALTO))
        choque("fondo_dintel", (x0b, Y1, 3.45), (x1b, Y1 + G, ALTO))
        return
    pieza("muro_boca", bm, M_("estructura_calida"), bisel=0.0)
    pieza("boca_aro", bar, M_("vivo_cuero"))
    pieza("boca_zapatas", bpv, M_("metal_calido"), bisel=0.01, seg=2)
    for s in (-1, 1):
        choque("boca_jamba_%s" % ("b" if s < 0 else "e"), (min(s * 1.95, s * (X1 + G)), -G, 0), (max(s * 1.95, s * (X1 + G)), 0, ALTO))
    choque("boca_dintel", (-1.95, -G, 3.45), (1.95, 0, ALTO))


def pasillo_fuera(fondo_xc=None):
    """Un tramo de pasillo por fuera de la boca, que acaba con su cuaderna contra la cara de fuera del muro.
    Con fondo_xc, el tramo sale por la boca del fondo."""
    mods = [o for o in bpy.data.objects if (o.name.endswith("_0") or o.name.endswith("_0_b")) and o.type == "MESH"
            and o.users_collection and o.users_collection[0].name == "pasillo_prototipo"]
    base = T(ORIGEN) @ T((0, -G, 0)) @ Matrix.Rotation(math.pi, 4, "Z")
    pre = PREFIJO + "pasillo_"
    if fondo_xc is not None:
        base = T(ORIGEN) @ T((fondo_xc, Y1 + G, 0))
        pre = PREFIJO + "pasillo_fondo_"
    for src in mods:
        o = bpy.data.objects.new(pre + src.name, src.data)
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
    for srcn, z in (("prueba_luz_0", 3.15), ("prueba_techo_0", 2.6)):
        s = bpy.data.objects.get(srcn)
        if s:
            o = bpy.data.objects.new(pre + srcn, s.data)
            COL.objects.link(o)
            o.matrix_world = base @ T((0, 1.0, z))


def carcasa(excl_babor, excl_estribor, excl_fondo, excl_boca=(), fondo=None, estancias=None, extra_caras=(), boca_fondo=None):
    """fondo: otra definicion del muro del fondo (con vanos); estancias: rectangulos de cornisa si la sala esta
    partida por tabiques; extra_caras: caras de cojines de los tabiques."""
    MUROS = [
        fondo or ("muro_fondo", (X0 - G, Y1 + G / 2), (X1 + G, Y1 + G / 2), G, [], False),
        ("muro_babor", (X0 - G / 2, Y0), (X0 - G / 2, Y1), G, [], False),
        ("muro_estribor", (X1 + G / 2, Y0), (X1 + G / 2, Y1), G, [], False),
    ]
    if boca_fondo is not None:                    # boca de pasillo tambien en el fondo, centrada en x = boca_fondo
        MUROS = MUROS[1:]
    muros(MUROS, (X0 - G, X1 + G, Y0 - G, Y1 + G), MT["suelo"], MT["techo"])
    muro_boca()
    if boca_fondo is not None:
        muro_boca(boca_fondo)
    CARAS = [
        ((X0, Y0), X, Y, X1 - X0, list(excl_boca), (-X0, semiancho_aro())),
        ((X1, Y0), Y, -X, Y1 - Y0, list(excl_estribor)),
        ((X0, Y0), Y, X, Y1 - Y0, list(excl_babor)),
        ((X0, Y1), X, -Y, X1 - X0, list(excl_fondo)) + (() if boca_fondo is None else ((boca_fondo - X0, semiancho_aro()),)),
    ] + list(extra_caras)
    cojines(CARAS, MT["cojin"], filas=FILAS)
    cornisa(estancias or [(X0, X1, Y0, Y1)], MT["mueble"], hueco_boca=semiancho_aro(0.0)(Z_CORNISA),
            boca_fondo=None if boca_fondo is None else (boca_fondo, semiancho_aro(0.0)(Z_CORNISA)))
    luz_area("luz_sala", (0, 3.5), 6.0, 5.0, 380, (1.0, 0.86, 0.72))
    o = luz_area("luz_techo", (0, 3.5), 7.4, 6.4, 220, (1.0, 0.82, 0.62), z=Z_CORNISA + 0.1)
    o.rotation_euler = (math.pi, 0, 0)
    pasillo_fuera()
    if boca_fondo is not None:
        pasillo_fuera(boca_fondo)


def camara_sala(x, y, giro):
    c = bpy.data.objects.new(PREFIJO + "camara", bpy.data.cameras.new(PREFIJO + "camara"))
    COL.objects.link(c)
    c.data.lens = 14
    c.location = ORIGEN + Vector((x, y, 1.7))
    c.rotation_euler = (math.radians(84), 0, math.radians(giro))


def modulo(nombre, prefijo, x):
    global COL, ORIGEN, PREFIJO
    PREFIJO = prefijo
    ORIGEN = Vector((x, 0.0, 0.0))
    COL = vaciar_sala(nombre)


# ============================================================================================ diagnostico
def resonancia():
    """Resonancia magnetica: cuerpo redondeado con el tunel, aros de luz, su camilla y una jaula de proteccion."""
    cx, cy, cz = -2.0, 4.3, 1.05
    bc, bl, bt, bm_ = (bmesh.new() for _ in range(4))
    # cuerpo: losa redondeada en planta (eje del tunel en x) con un tunel de 0,36 m de radio
    prf = rect_redondo(-1.0, 1.0, 0.0, 2.15, 0.35)
    tunel = [(0.36 * math.cos(2 * math.pi * k / 48), cz + 0.36 * math.sin(2 * math.pi * k / 48)) for k in range(48)]
    # muro con agujero: aro entre el contorno y el tunel, barrido en x
    nf = 96
    C = Vector((0.0, cz))
    for (xa, xb) in ((cx - 0.55, cx + 0.55),):
        fil = []
        for x in (xa, xb):
            fh, fr = [], []
            for j in range(nf):
                a = 2 * math.pi * j / nf
                dd = Vector((math.cos(a), math.sin(a)))
                ph, pr = C + dd * 0.36, C + dd * rayo2d(prf, C, dd)
                fh.append(bc.verts.new((x, cy + ph.x, ph.y)))
                fr.append(bc.verts.new((x, cy + pr.x, pr.y)))
            fil.append((fh, fr))
        (h0, r0), (h1, r1) = fil
        for j in range(nf):
            j2 = (j + 1) % nf
            bc.faces.new((h0[j], r0[j], r0[j2], h0[j2]))
            bc.faces.new((h1[j], h1[j2], r1[j2], r1[j]))
            bc.faces.new((h0[j], h0[j2], h1[j2], h1[j]))
            bc.faces.new((r0[j], r1[j], r1[j2], r0[j2]))
    bmesh.ops.recalc_face_normals(bc, faces=bc.faces)
    for x in (cx - 0.556, cx + 0.556):
        anillo(bl, Vector((x, cy, cz)), Vector((1, 0, 0)), 0.37, 0.42, 0.008, 64)
    # mesa: tablero que entra por el tunel, sobre su base fuera de el (hacia +x)
    losa(bt, cx - 0.4, cx + 2.4, cy - 0.26, cy + 0.26, 0.78, 0.84, 0.06)
    losa(bm_, cx - 0.36, cx + 2.36, cy - 0.23, cy + 0.23, 0.84, 0.92, 0.05)
    losa(bt, cx + 1.0, cx + 2.2, cy - 0.32, cy + 0.32, 0.0, 0.78, 0.08)
    pieza("resonancia", bc, MT["blanco"], bisel=0.03, seg=4)
    pieza("resonancia_luz", bl, MT["luz_fria"], suave=False)
    pieza("resonancia_mesa", bt, MT["blanco"], bisel=0.02, seg=3)
    pieza("resonancia_colchon", bm_, MT["cojin"], bisel=0.025, seg=3)
    # franja de seguridad magnetica en el suelo alrededor
    bf = bmesh.new()
    fuera = rect_redondo(cx - 1.0, cx + 2.6, cy - 1.45, cy + 1.45, 0.3)
    dentro = rect_redondo(cx - 0.9, cx + 2.5, cy - 1.35, cy + 1.35, 0.2)
    vf = [bf.verts.new((a, b, 0.003)) for (a, b) in fuera]
    vd = [bf.verts.new((a, b, 0.003)) for (a, b) in dentro]
    for i in range(len(vf)):
        j = (i + 1) % len(vf)
        bf.faces.new((vf[i], vf[j], vd[j], vd[i]))                # solo la franja: un anillo de 10 cm
    pieza("resonancia_franja", bf, M_("aviso_calido"), suave=False)
    choque("resonancia", (cx - 0.55, cy - 1.0, 0), (cx + 0.55, cy + 1.0, 2.15))
    choque("resonancia_mesa", (cx - 0.4, cy - 0.32, 0), (cx + 2.4, cy + 0.32, 0.92))


def puesto_control():
    """Puesto de control en el fondo, tras un cristal de proteccion: mesa curva con dos pantallas."""
    bm_, bv, bp = bmesh.new(), bmesh.new(), bmesh.new()
    losa(bm_, 0.8, 3.8, 6.3, 6.95, 0.72, 0.76, 0.08)
    for x0 in (0.85, 3.15):
        losa(bm_, x0, x0 + 0.6, 6.35, 6.95, 0.0, 0.72, 0.05)
    for i, xc in enumerate((1.6, 3.0)):
        prisma(bm_, rect_redondo(xc - 0.4, xc + 0.4, 0.86, 1.36, 0.04), lambda a, b, t: (a, 6.75 + t, b), 0.0, 0.04)
        caja(bp, (xc - 0.03, 6.77, 0.76), (xc + 0.03, 6.8, 0.86))
        v = [bv.verts.new((a, 6.748, b)) for (a, b) in ((xc - 0.37, 0.89), (xc + 0.37, 0.89), (xc + 0.37, 1.33), (xc - 0.37, 1.33))]
        bv.faces.new(list(reversed(v)))
    pieza("control_mesa", bm_, MT["mueble"], bisel=0.012, seg=3)
    pieza("control_herrajes", bp, MT["metal"], bisel=0.002, seg=1)
    o = pieza("control_pantallas", bv, MT["pantalla"], suave=False)
    uv_plano(o, Vector((1, 0, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, "hospital_diagnostico")
    choque("control", (0.8, 6.3, 0), (3.8, 7.0, 0.76))


# ============================================================================================ espera
def planta_maceta(bh, bt, c, alto, n):
    for i in range(n):
        a = 2 * math.pi * i / n + random.uniform(-0.25, 0.25)
        el = random.uniform(0.3, 0.9)
        d = Vector((math.cos(a), math.sin(a), el)).normalized()
        lat = d.cross(Z).normalized()
        largo = random.uniform(0.35, 0.6) * alto
        filas = []
        for k in range(9):
            s = k / 8
            p = c + d * (largo * s) + Z * (largo * 0.3 * math.sin(math.pi * s * 0.8) - 0.15 * s * s)
            w = random.uniform(0.07, 0.1) * math.sin(math.pi * min(1.0, s * 1.1 + 0.05))
            filas.append((bh.verts.new(p - lat * w / 2), bh.verts.new(p + Z * w * 0.15), bh.verts.new(p + lat * w / 2)))
        for k in range(8):
            for j in range(2):
                f = bh.faces.new((filas[k][j], filas[k][j + 1], filas[k + 1][j + 1], filas[k + 1][j]))
                f.material_index = i % 2
                f.smooth = True


def espera():
    bs, bb, bp, bmos, bv, bmac, bh, bt, bti = (bmesh.new() for _ in range(9))
    # recepcion: mostrador curvo a estribor del fondo, con encimera y frente acolchado
    c = Vector((2.4, 5.4))
    for (r0, r1, z0, z1, b_) in ((1.0, 1.25, 0.0, 1.05, bmos), (0.95, 1.32, 1.05, 1.10, bmos), (1.25, 1.30, 0.15, 0.95, bs)):
        filas = []
        for i in range(25):
            a = math.radians(180 + 90 * i / 24)
            filas.append([b_.verts.new((c.x + r * math.cos(a), c.y + r * math.sin(a), z)) for (r, z) in ((r0, z0), (r1, z0), (r1, z1), (r0, z1))])
        for i in range(24):
            for j in range(4):
                b_.faces.new((filas[i][j], filas[i][(j + 1) % 4], filas[i + 1][(j + 1) % 4], filas[i + 1][j]))
        b_.faces.new(filas[0])
        b_.faces.new(list(reversed(filas[-1])))
    choque("recepcion", (c.x - 1.32, c.y - 1.32, 0), (c.x, c.y, 1.1))
    # filas de asientos acolchados unidos por una viga, sobre dos patas
    for (y0, ncol) in ((1.6, 5), (3.1, 5)):
        x0 = -3.4
        for k in range(ncol):
            x = x0 + k * 0.62
            losa(bs, x, x + 0.56, y0, y0 + 0.52, 0.42, 0.52, 0.1)
            prisma(bs, rect_redondo(x, x + 0.56, 0.58, 1.05, 0.1), lambda a, b, t, y0=y0: (a, y0 + 0.52 + t, b), 0.0, 0.08)
            caja(bb, (x + 0.24, y0 + 0.36, 0.35), (x + 0.32, y0 + 0.62, 0.42))
        caja(bb, (x0, y0 + 0.30, 0.30), (x0 + ncol * 0.62 - 0.06, y0 + 0.42, 0.36))
        for x in (x0 + 0.3, x0 + ncol * 0.62 - 0.36):
            caja(bb, (x - 0.04, y0 + 0.30, 0.0), (x + 0.04, y0 + 0.42, 0.30))
            caja(bb, (x - 0.12, y0 + 0.16, 0.0), (x + 0.12, y0 + 0.56, 0.02))
        choque("asientos_%d" % int(y0 * 10), (x0, y0, 0), (x0 + ncol * 0.62, y0 + 0.62, 1.05))
    # jardineras con plantas en las esquinas del fondo de babor y junto a la entrada
    for (px, py) in ((-3.45, 6.45), (-3.45, 0.55), (3.45, 0.55)):
        losa(bmac, px - 0.4, px + 0.4, py - 0.4, py + 0.4, 0.0, 0.62, 0.15)
        losa(bti, px - 0.33, px + 0.33, py - 0.33, py + 0.33, 0.62, 0.64, 0.1)
        for k in range(3):
            planta_maceta(bh, bt, Vector((px + 0.12 * math.cos(2 * k), py + 0.12 * math.sin(2 * k), 0.64)), 1.4, 12)
        choque("maceta_%d" % int(px * 10 + py), (px - 0.4, py - 0.4, 0), (px + 0.4, py + 0.4, 0.64))
    # pantalla de turnos en el muro de babor
    prisma(bp, rect_redondo(4.2, 5.8, 1.6, 2.5, 0.06), lambda a, b, t: (X0 + t, a, b), 0.0, 0.05)
    v = [bv.verts.new((X0 + 0.052, a, b)) for (a, b) in ((4.26, 1.66), (5.74, 1.66), (5.74, 2.44), (4.26, 2.44))]
    bv.faces.new(v)
    pieza("recepcion", bmos, MT["mueble"], bisel=0.015, seg=3)
    pieza("asientos", bs, MT["cojin"], bisel=0.035, seg=4)
    pieza("asientos_bastidor", bb, MT["metal"], bisel=0.006, seg=2)
    pieza("macetas", bmac, MT["mueble"], bisel=0.02, seg=3)
    pieza("macetas_tierra", bti, mat("tierra_jardin", (0.16, 0.1, 0.06), 0.95), suave=False)
    pieza("plantas", bh, [mat("hoja_verde", (0.12, 0.36, 0.12), 0.55), mat("hoja_verde_clara", (0.3, 0.52, 0.18), 0.55)])
    pieza("pantalla_marco", bp, MT["estructura"], bisel=0.01, seg=2)
    o = pieza("pantalla", bv, MT["pantalla"], suave=False)
    uv_plano(o, Vector((0, 1, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, "hospital_turnos")


# ============================================================================================ farmacia
def farmacia():
    bk, bn, bnv, bm_, bv = (bmesh.new() for _ in range(5))
    cajas_mat = [MT["blanco"], mat("caja_suministro_azul", (0.45, 0.6, 0.7), 0.5), mat("caja_suministro_ambar", (0.85, 0.6, 0.3), 0.5)]
    almacen()                                       # estanterias con sujeciones, frascos y pilas de cajas
    # neveras de farmacos a estribor: cuerpo, puerta de cristal, baldas y su luz fria
    for k in range(2):
        y0, y1 = 2.2 + k * 1.0, 3.1 + k * 1.0
        losa(bn, 3.3, 4.0, y0, y1, 0.0, 2.0, 0.05)
        caja(bnv, (3.28, y0 + 0.06, 0.15), (3.3, y1 - 0.06, 1.9))
        for z in (0.5, 0.9, 1.3, 1.7):
            caja(bk, (3.35, y0 + 0.08, z), (3.9, y1 - 0.08, z + 0.1), mi=1)
        choque("nevera_%d" % k, (3.28, y0, 0), (4.0, y1, 2.0))
    # mostrador con ventanilla junto a la entrada, a babor
    losa(bm_, -3.9, -2.2, 0.4, 1.0, 0.0, 1.05, 0.06)
    losa(bm_, -3.95, -2.15, 0.35, 1.05, 1.05, 1.10, 0.06)
    caja(bm_, (-3.9, 0.95, 1.10), (-2.2, 1.0, 2.2))
    caja(bv, (-3.85, 0.97, 1.3), (-2.25, 0.98, 2.15))
    choque("mostrador", (-3.95, 0.35, 0), (-2.15, 1.05, 2.2))
    pieza("nevera_cajas", bk, cajas_mat, bisel=0.01, seg=2)
    pieza("neveras", bn, MT["blanco"], bisel=0.02, seg=3)
    pieza("neveras_cristal", bnv, MT["cristal"], suave=False)
    pieza("mostrador", bm_, MT["mueble"], bisel=0.012, seg=3)
    pieza("ventanilla", bv, MT["cristal"], suave=False)
    for k in range(2):
        luz_area("luz_nevera_%d" % k, (3.6, 2.65 + k), 0.4, 0.6, 15, (0.85, 0.93, 1.0), z=1.95)


# ============================================================================================ pabellon
def espejar_nuevos(antes_col, antes_choques):
    """Espeja en x (respecto al eje de la sala) los objetos que se crearon despues de tomar las listas."""
    Sx = Matrix.Diagonal((-1, 1, 1, 1))
    E = T(ORIGEN) @ Sx @ T(-ORIGEN)
    for o in list(COL.objects):
        if o.name not in antes_col and o.parent is None:
            o.matrix_world = E @ o.matrix_world
    for o in list(bpy.data.collections["choques"].objects):
        if o.name not in antes_choques:
            o.matrix_world = E @ o.matrix_world


def pabellon():
    """Seis camillas completas: las tres de babor y las mismas espejadas a estribor."""
    camillas()
    a = {o.name for o in COL.objects}
    b = {o.name for o in bpy.data.collections["choques"].objects}
    camillas()
    espejar_nuevos(a, b)


# ============================================================================================ quirofano
def quirofano():
    MV = mat("quirofano_verde", (0.45, 0.62, 0.55), 0.5)
    INOX = mat("acero_inox", (0.75, 0.75, 0.74), 0.25, metal=1.0)
    bm_, bc, bl, bll, bbr, ban, bbot, bmon, bin_, blav, bv = (bmesh.new() for _ in range(11))
    cy = 4.6
    # mesa quirurgica: base, columna, tablero en tres tramos con su colchon verde y apoyabrazos
    losa(bm_, -0.45, 0.45, cy - 0.3, cy + 0.3, 0.0, 0.08, 0.1)
    disco(bm_, (0, cy), 0.14, 0.08, 0.72, 32)
    for (y0, y1) in ((cy - 1.0, cy - 0.32), (cy - 0.3, cy + 0.38), (cy + 0.40, cy + 1.0)):
        losa(bm_, -0.27, 0.27, y0, y1, 0.72, 0.78, 0.04)
        losa(bc, -0.25, 0.25, y0 + 0.01, y1 - 0.01, 0.78, 0.86, 0.04)
    for s in (-1, 1):
        # apoyabrazos: pletina atornillada al canto del tablero que sostiene el cojin por debajo
        caja(bm_, (min(s * 0.27, s * 0.62), cy - 0.16, 0.76), (max(s * 0.27, s * 0.62), cy - 0.04, 0.78))
        losa(bc, s * 0.6 - 0.07, s * 0.6 + 0.07, cy - 0.30, cy + 0.10, 0.78, 0.84, 0.04)
    choque("mesa", (-0.67, cy - 1.0, 0), (0.67, cy + 1.0, 0.86))
    # lamparas: anclaje al techo, columna, dos brazos con codo y dos cupulas con su cara de luz
    tubo(bbr, (0, cy, ALTO), (0, cy, ALTO - 0.45), 0.06, 20)
    disco(bbr, (0, cy), 0.18, ALTO - 0.04, ALTO, 32)
    for (dx, dy, z) in ((0.75, -0.35, 2.15), (-0.7, 0.45, 2.25)):
        c0 = Vector((0, cy, ALTO - 0.42))
        c1 = Vector((dx * 0.6, cy + dy * 0.6, ALTO - 0.55))
        c2 = Vector((dx, cy + dy, z + 0.28))
        for p0, p1 in ((c0, c1), (c1, c2)):
            tubo(bbr, p0, p1, 0.035, 16)
        for p in (c1,):
            bmesh.ops.create_uvsphere(bbr, u_segments=16, v_segments=8, radius=0.055, matrix=T(p))
        tubo(bbr, c2, Vector((dx, cy + dy, z + 0.12)), 0.025, 12)
        bmesh.ops.create_cone(bll, cap_ends=True, segments=48, radius1=0.36, radius2=0.12, depth=0.16, matrix=T((dx, cy + dy, z + 0.06)))
        anillo(bll, Vector((dx, cy + dy, z - 0.02)), Vector((0, 0, 1)), 0.33, 0.37, 0.03, 48)
        bmesh.ops.create_cone(bl, cap_ends=True, segments=48, radius1=0.31, radius2=0.31, depth=0.006, matrix=T((dx, cy + dy, z - 0.02)))
        luz = bpy.data.lights.new(PREFIJO + "luz_quirurgica", "SPOT")
        luz.energy = 400
        luz.color = (0.95, 0.97, 1.0)
        luz.spot_size = math.radians(45)
        lo = bpy.data.objects.new(PREFIJO + "luz_quirurgica", luz)
        COL.objects.link(lo)
        lo.location = ORIGEN + Vector((dx, cy + dy, z - 0.05))
    # maquina de anestesia a la cabecera: carro con ruedas, cuerpo, monitor, botellas y circuito
    ax, ay = -1.3, cy + 1.2
    losa(ban, ax - 0.35, ax + 0.35, ay - 0.3, ay + 0.3, 0.12, 1.25, 0.06)
    losa(ban, ax - 0.38, ax + 0.38, ay - 0.33, ay + 0.33, 0.9, 0.94, 0.06)
    for dx in (-0.28, 0.28):
        for dy in (-0.23, 0.23):
            bmesh.ops.create_uvsphere(bbot, u_segments=12, v_segments=6, radius=0.05, matrix=T((ax + dx, ay + dy, 0.05)))
            tubo(bbot, (ax + dx, ay + dy, 0.05), (ax + dx, ay + dy, 0.12), 0.012, 8)
    for k, dx in enumerate((-0.18, 0.0, 0.18)):
        tubo(bbot, (ax + dx, ay + 0.34, 0.15), (ax + dx, ay + 0.34, 0.95), 0.06, 20)
        bmesh.ops.create_uvsphere(bbot, u_segments=16, v_segments=8, radius=0.06, matrix=T((ax + dx, ay + 0.34, 0.95)))
    prisma(bmon, rect_redondo(ax - 0.25, ax + 0.25, 1.32, 1.68, 0.03), lambda a, b, t: (a, ay - 0.02 - t, b), 0.0, 0.04)
    v = [bv.verts.new((a, ay - 0.062, b)) for (a, b) in ((ax - 0.22, 1.35), (ax + 0.22, 1.35), (ax + 0.22, 1.65), (ax - 0.22, 1.65))]
    bv.faces.new(list(reversed(v)))
    tubo(bbot, (ax, ay - 0.02, 1.25), (ax, ay - 0.02, 1.32), 0.02, 10)
    # circuito: sale del carro, pasa por encima de la cabecera (lejos del apoyabrazos) y acaba en una pieza en Y
    # apoyada sobre el colchon
    pts = [Vector((ax + 0.36, ay - 0.2, 1.0)), Vector((-0.6, cy + 0.95, 1.1)), Vector((-0.15, cy + 0.75, 0.878))]
    tubo_camino(bbot, pts, 0.018, False, 10, 0, 2)
    choque("anestesia", (ax - 0.4, ay - 0.35, 0), (ax + 0.4, ay + 0.45, 1.7))
    # dos mesas de instrumental de acero con bandejas, a estribor
    for (mx, my) in ((1.6, 3.2), (1.6, 4.8)):
        losa(bin_, mx - 0.4, mx + 0.4, my - 0.3, my + 0.3, 0.88, 0.91, 0.03)
        losa(bin_, mx - 0.36, mx + 0.36, my - 0.26, my + 0.26, 0.35, 0.37, 0.03)
        for dx in (-0.36, 0.36):
            for dy in (-0.26, 0.26):
                tubo(bin_, (mx + dx, my + dy, 0.04), (mx + dx, my + dy, 0.88), 0.014, 10)
                bmesh.ops.create_uvsphere(bin_, u_segments=10, v_segments=5, radius=0.035, matrix=T((mx + dx, my + dy, 0.035)))
        for k in range(3):
            caja(bin_, (mx - 0.32 + k * 0.22, my - 0.18, 0.91), (mx - 0.14 + k * 0.22, my + 0.18, 0.935))
        choque("instrumental_%d" % int(my * 10), (mx - 0.4, my - 0.3, 0), (mx + 0.4, my + 0.3, 0.94))
    # torre de monitores en la pared de estribor, sobre brazo
    prisma(bmon, rect_redondo(3.0, 5.0, 1.5, 2.4, 0.05), lambda a, b, t: (X1 - t, a, b), 0.0, 0.05)
    v = [bv.verts.new((X1 - 0.052, a, b)) for (a, b) in ((3.06, 1.56), (4.94, 1.56), (4.94, 2.34), (3.06, 2.34))]
    bv.faces.new(list(reversed(v)))
    # lavabo quirurgico doble en el muro de la boca, a babor
    losa(blav, -3.85, -2.35, 0.0, 0.6, 0.0, 0.85, 0.04)
    losa(blav, -3.88, -2.32, 0.0, 0.64, 0.85, 0.92, 0.05)
    for x in (-3.45, -2.75):
        pts = [(x + 0.25 * math.cos(2 * math.pi * k / 32), 0.32 + 0.18 * math.sin(2 * math.pi * k / 32)) for k in range(32)]
        prisma(blav, pts, lambda a, b, t: (a, b, t), 0.92, 0.925)
        tubo(bin_, (x, 0.02, 1.25), (x, 0.25, 1.25), 0.015, 10)
        tubo(bin_, (x, 0.25, 1.25), (x, 0.25, 1.18), 0.012, 10)
        caja(bin_, (x - 0.05, 0.0, 1.2), (x + 0.05, 0.03, 1.3))
    choque("lavabo", (-3.88, 0, 0), (-2.32, 0.64, 0.92))
    pieza("mesa", bm_, INOX, bisel=0.012, seg=3)
    pieza("mesa_colchon", bc, MV, bisel=0.025, seg=3)
    pieza("lamparas_brazos", bbr, MT["blanco"], bisel=0.006, seg=2)
    pieza("lamparas", bll, MT["blanco"], bisel=0.01, seg=2)
    pieza("lamparas_luz", bl, MT["luz_fria"], suave=False)
    pieza("anestesia", ban, MT["blanco"], bisel=0.02, seg=3)
    pieza("anestesia_herrajes", bbot, mat("botella_gas", (0.3, 0.55, 0.4), 0.4, metal=0.3))
    pieza("monitores", bmon, MT["estructura"], bisel=0.008, seg=2)
    o = pieza("monitores_pantalla", bv, MT["pantalla"], suave=False)
    marcar_pantalla(o, "hospital_quirofano")
    pieza("instrumental", bin_, INOX, bisel=0.004, seg=2)
    pieza("lavabo_quirurgico", blav, MT["ceramica"], bisel=0.012, seg=3)


# ============================================================================================ montaje
def main():
    vieja = bpy.data.collections.get("enfermeria")              # la sala suelta de antes pasa a ser hosp_camillas
    if vieja:
        for o in list(vieja.objects):
            bpy.data.objects.remove(o)
        bpy.data.collections.remove(vieja)
    for o in list(bpy.data.collections["choques"].objects):
        if o.name.startswith("choque_enf_"):
            bpy.data.objects.remove(o)

    modulo("hosp_camillas", "hcam_", 150.0)
    carcasa([(y - 0.6 - 0.0, y + 0.6) for y in CAMAS_Y], [(0.25, 3.35)], [], [(5.95, 7.25)])
    camillas()
    armarios()
    lavabo()
    camara_sala(3.2, 0.8, 48)

    modulo("hosp_diagnostico", "hdia_", 162.0)
    carcasa([], [(3.3, 3.62)], [(4.75, 7.85)], [(6.1, 6.4)])
    tac()                                         # la resonancia sencilla se quito; la sala de rayos X va en hosp_rayos
    puesto_control()
    camara_sala(-3.2, 0.8, -40)

    modulo("hosp_espera", "hesp_", 174.0)
    carcasa([(0.1, 1.0), (2.5, 4.55), (4.9, 5.8)], [(0.1, 2.95), (4.25, 4.55), (6.0, 6.9)],
            [(0.85, 2.55), (3.25, 4.15), (5.5, 8.0)], [(0.0, 1.0), (7.0, 8.0)],
            boca_fondo=-1.0,
            estancias=[(X0, X1, Y0, 4.33), (X0, X1, 4.47, Y1)],
            extra_caras=[((X0, 4.33), X, -Y, X1 - X0, [(0.0, 1.0), (2.9, 3.5), (3.28, 4.8), (4.85, 5.65)]),
                         ((X0, 4.47), X, Y, X1 - X0, [(3.28, 5.0), (6.5, 7.1)])])
    espera_detalle()
    camara_sala(3.2, 0.8, 48)

    modulo("hosp_farmacia", "hfar_", 186.0)
    carcasa([], [(0.2, 1.45), (2.1, 4.2)], [(0.3, 5.7)], [(0.0, 2.0), (6.1, 8.0)])
    farmacia()
    camara_sala(3.0, 0.8, 50)

    modulo("hosp_pabellon", "hpab_", 198.0)
    camas = [(y - 0.6, y + 0.6) for y in CAMAS_Y]
    carcasa(camas, camas, [])                         # las dos paredes dejan libres las cabeceras
    pabellon()
    camara_sala(0.0, 0.5, 0)

    modulo("hosp_cirugia", "hcir_", 210.0)
    carcasa([(0.0, 0.75), (1.85, 2.15), (4.9, 6.8)], [(0.15, 1.85), (1.85, 2.15), (2.9, 5.1)], [(4.9, 6.7)],
            [(0.0, 1.95), (6.18, 7.47)], estancias=[(X0, X1, Y0, 1.93), (X0, X1, 2.07, Y1)],
            extra_caras=[((X0, 1.93), X, -Y, X1 - X0, [(3.08, 4.92), (7.3, 8.0)]),
                         ((X0, 2.07), X, Y, X1 - X0, [(3.08, 4.92)])])
    quirofano()
    quirofano_detalle()
    camara_sala(3.3, 2.4, 55)

    modulo("hosp_rayos", "hrx_", 222.0)              # control delante (y < 1,82), equipo detras del muro plomado
    carcasa([(1.75, 2.05)], [(1.75, 2.05)], [], estancias=[(X0, X1, Y0, 1.82), (X0, X1, 1.98, Y1)],
            extra_caras=[((X0, 1.82), X, -Y, X1 - X0, [(0.75, 2.85), (4.8, 7.6)]),
                         ((X0, 1.98), X, Y, X1 - X0, [(0.75, 1.85), (4.95, 6.85)])])
    sala_rayos(propia=True, centro=(0.0, 4.3))
    sala_control_rayos()
    camara_sala(3.2, 0.8, 48)


if not globals().get("SOLO_HOSPITAL"):             # cafeteria.py y mantenimiento.py lo cargan solo por sus herramientas
    main()
