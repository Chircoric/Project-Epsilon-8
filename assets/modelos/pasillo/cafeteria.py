# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Cafeteria publica (coleccion `cafeteria`, x = 290): sala de 50 x 50 m con el techo a 6 m, hecha con la carcasa de
los modulos de sala (cuatro bocas de pasillo: centro de y = 0, fondo en x = -1,3 y los dos costados en y = 25), nueve pilares acolchados y una rejilla de luces.

- Cuatro quioscos contra el fondo, cada uno con: barra con frente acolchado, encimera oscura, dos expendedoras gratuitas de raciones (latas y sobres, seis menus cada una, pantalla del juego, teclado numerico y una boquilla).
- Barra trasera contra el fondo: cafetera de tres grupos con lanceta de vapor, molinillo, tazas y balda con tarros.
- Tres pantallas de menu (`cafeteria_menu`) y tres lamparas colgadas sobre la barra, con su luz.
- Mesas redondas en rejilla (cada 3,5 m, con cuatro sillas acolchadas) a los dos lados de un pasillo central
  flanqueado por jardineras.
"""
import bpy, bmesh, math, random
from mathutils import Vector, Matrix

SOLO_HOSPITAL = True
_H = bpy.path.abspath("//hospital.py")
exec(compile(open(_H, encoding="utf-8").read(), _H, "exec"))

MESAS = []                                    # se rellena en main_cafeteria
KIOSCOS = (-17.0, -6.0, 5.0, 16.0)            # x de cada quiosco del fondo
BOCA_FONDO = -1.3                             # x de la boca del fondo, entre el segundo y el tercer quiosco
PILARES = [(x, y) for x in (-12.5, 0.0, 12.5) for y in (12.5, 25.0, 37.5)]


def silla(bc, bm_, cx, cy, ang):
    """Silla acolchada de cuatro patas mirando en la direccion ang (hacia la mesa)."""
    R = Matrix.Translation((cx, cy, 0)) @ Matrix.Rotation(ang - math.pi / 2, 4, "Z")
    a, b = bmesh.new(), bmesh.new()
    # asiento sobre una placa de metal; respaldo delante de los dos tubos traseros
    losa(a, -0.22, 0.22, -0.2, 0.2, 0.45, 0.52, 0.07)
    prisma(a, rect_redondo(-0.21, 0.21, 0.58, 0.95, 0.08), lambda x, z, t: (x, t, z), -0.24, -0.18)
    losa(b, -0.2, 0.2, -0.2, 0.18, 0.42, 0.45, 0.03)
    for sx in (-0.17, 0.17):
        # pata delantera, recta hasta la placa
        tubo(b, (sx, 0.14, 0.0), (sx, 0.14, 0.425), 0.013, 12)
        # pata trasera que sube por detras del respaldo: un solo tubo con la curva suavizada
        tubo_camino(b, [Vector((sx, -0.17, 0.0)), Vector((sx, -0.18, 0.36)), Vector((sx, -0.19, 0.43)),
                        Vector((sx, -0.225, 0.5)), Vector((sx, -0.253, 0.6)), Vector((sx, -0.253, 0.92))],
                    0.013, False, 12, 0, 2)
        # orejetas que atornillan el respaldo a cada tubo
        for z in (0.66, 0.86):
            caja(b, (sx - 0.018, -0.252, z - 0.025), (sx + 0.018, -0.239, z + 0.025))
            tubo(b, (sx, -0.268, z), (sx, -0.262, z), 0.006, 8)
    for src, dst in ((a, bc), (b, bm_)):
        bmesh.ops.transform(src, matrix=R, verts=src.verts)
        me = bpy.data.meshes.new("_tmp_silla")
        src.to_mesh(me)
        dst.from_mesh(me)
        bpy.data.meshes.remove(me)
        src.free()


def mesas():
    bt, bp, bc, bm_, bv = (bmesh.new() for _ in range(5))
    for (x, y) in MESAS:
        disco(bp, (x, y), 0.26, 0.0, 0.03, 40)
        disco(bp, (x, y), 0.045, 0.03, 0.72, 20)
        disco(bp, (x, y), 0.12, 0.70, 0.735, 32)
        disco(bt, (x, y), 0.43, 0.735, 0.77, 56)
        aro_cuero(bv, (x, y), 0.43, 0.7525, 0.022)
        for k in range(4):
            a = math.pi / 4 + k * math.pi / 2
            silla(bc, bm_, x + 0.68 * math.cos(a), y + 0.68 * math.sin(a), a + math.pi)
        choque("mesa_%d_%d" % (round(x * 10), round(y * 10)), (x - 0.95, y - 0.95, 0), (x + 0.95, y + 0.95, 0.92))
    pieza("mesas", bt, MT["mueble"], bisel=0.01, seg=3)
    pieza("mesas_pie", bp, MT["metal"], bisel=0.004, seg=1)
    pieza("mesas_canto", bv, M_("vivo_cuero"))
    pieza("sillas", bc, MT["cojin"], bisel=0.03, seg=3)
    pieza("sillas_patas", bm_, MT["metal"])


def taza(bm, x, y, z, h=0.065, r=0.038):
    """Taza de porcelana con su asa hacia +x, apoyada en z."""
    e = 0.0035                                          # grueso de la porcelana
    perfil = [(0.0, 0.0), (r * 0.8, 0.0), (r, h), (r - e, h), (r * 0.8 - e, 0.008), (0.0, 0.008)]
    seg = 24
    aros = [[bm.verts.new((x + pr * math.cos(2 * math.pi * k / seg), y + pr * math.sin(2 * math.pi * k / seg), z + pz))
             for k in range(seg)] for (pr, pz) in perfil]
    for i in range(len(perfil) - 1):
        for k in range(seg):
            a, b = aros[i][k], aros[i][(k + 1) % seg]
            c, d = aros[i + 1][(k + 1) % seg], aros[i + 1][k]
            if i == 0:
                bm.faces.new((a, b, c, d))
            elif i == len(perfil) - 2:
                bm.faces.new((a, b, c, d))
            else:
                bm.faces.new((a, b, c, d))
    bmesh.ops.remove_doubles(bm, verts=aros[0] + aros[-1], dist=1e-6)
    tubo_camino(bm, [Vector((x + r * 0.85, y, z + h * 0.8)), Vector((x + r + 0.022, y, z + h * 0.72)),
                     Vector((x + r + 0.022, y, z + h * 0.3)), Vector((x + r * 0.8, y, z + h * 0.2))], 0.005, False, 8, 0, 1)


def placa_con_hueco(bm, x0, x1, y0, y1, c, r, z0, z1, n=48):
    """Placa cuadrada centrada en c con un agujero redondo de radio r (pozo del dispensador). n multiplo de 8:
    los rayos a 45 grados caen justo en las esquinas."""
    rect = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    C = Vector(c)
    capas = []
    for z in (z0, z1):
        fu, de = [], []
        for k in range(n):
            a = 2 * math.pi * k / n
            d = Vector((math.cos(a), math.sin(a)))
            p = C + d * rayo2d(rect, C, d)
            fu.append(bm.verts.new((p.x, p.y, z)))
            de.append(bm.verts.new((C.x + d.x * r, C.y + d.y * r, z)))
        capas.append((fu, de))
    (f0, d0), (f1, d1) = capas
    for k in range(n):
        j = (k + 1) % n
        bm.faces.new((f1[k], d1[k], d1[j], f1[j]))
        bm.faces.new((f0[k], f0[j], d0[j], d0[k]))
        bm.faces.new((d0[k], d0[j], d1[j], d1[k]))
        bm.faces.new((f0[k], f1[k], f1[j], f0[j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)


def cilindro_hueco(bm, c, r, z0, z1, n=40):
    """Tubo abierto (solo la pared) del pozo."""
    bmesh.ops.create_cone(bm, cap_ends=False, segments=n, radius1=r, radius2=r, depth=z1 - z0,
                          matrix=Matrix.Translation((c[0], c[1], (z0 + z1) / 2)))


def plato(bm, x, y, z, r=0.12):
    """Plato llano: base estrecha y ala que se abre."""
    bmesh.ops.create_cone(bm, cap_ends=True, segments=40, radius1=r * 0.6, radius2=r, depth=0.018,
                          matrix=Matrix.Translation((x, y, z + 0.009)))


DISPENSADORES = (                                   # tipo, x del pozo, radio del pozo
    ("platos", -2.92, 0.145),
    ("tazas", -2.54, 0.075),
    ("vasos", -2.24, 0.055),
)
Y_DISP = 6.64


def contorno_cubierto(tipo):
    """Silueta plana (u a lo largo, v a lo ancho, en m) de un tenedor, un cuchillo o una cuchara de 19 cm."""
    mango = [(0.0, -0.007), (0.004, -0.009), (0.09, -0.006), (0.11, -0.005)]
    if tipo == "cuchillo":
        hoja = [(0.115, -0.008), (0.16, -0.009), (0.182, -0.006), (0.19, 0.0), (0.185, 0.006), (0.115, 0.009)]
        return mango + hoja + [(0.11, 0.005), (0.09, 0.006), (0.004, 0.009), (0.0, 0.007)]
    if tipo == "tenedor":
        pts = mango + [(0.13, -0.012), (0.148, -0.013)]
        dientes = 4
        w, g = 0.0045, (0.026 - 4 * 0.0045) / 3
        v = -0.013
        for k in range(dientes):
            pts += [(0.19, v), (0.19, v + w)]
            v += w
            if k < dientes - 1:
                pts += [(0.155, v), (0.155, v + g)]
                v += g
        pts += [(0.148, 0.013), (0.13, 0.012), (0.11, 0.005), (0.09, 0.006), (0.004, 0.009), (0.0, 0.007)]
        return pts
    # cuchara: mango y cazo ovalado
    pts = list(mango)
    cu, rv, ru = 0.158, 0.021, 0.034
    for k in range(33):
        a = -(math.pi - 0.3) + 2 * (math.pi - 0.3) * k / 32
        pts.append((cu + ru * math.cos(a), rv * math.sin(a)))
    pts += [(0.11, 0.005), (0.09, 0.006), (0.004, 0.009), (0.0, 0.007)]
    return pts


def cubierto(bm, tipo, f, t0, t1):
    """Cubierto plano extruido entre t0 y t1 con la transformacion f(u, v, t)."""
    prisma(bm, contorno_cubierto(tipo), f, t0, t1)


def dispensador(bdm, bin_, bit, bmu_, bres, btop, bcr, bdev):
    """Mueble dispensador en la barra trasera (x -3,2 a -0,9): quien coge el plato, la taza o el vaso de arriba deja
    que el muelle del pozo suba el siguiente hasta la encimera. A la derecha, boca de devolucion de trastes
    sucios; detras de los pozos, dispensador vertical de cubiertos. Las piezas de arriba son objetos sueltos con `dispensador` (tipo) y
    `repone` = 1 para que el juego saque otra al cogerlas."""
    x0, x1, y0, y1 = -3.2, -0.9, 6.35, 6.98
    zt = 0.94
    # caja hueca: zocalo, frente, costados y fondo
    caja(bdm, (x0, y0, 0.0), (x1, y1, 0.05))
    caja(bdm, (x0, y0, 0.05), (x1, y0 + 0.03, 0.9))
    caja(bdm, (x0, y1 - 0.03, 0.05), (x1, y1, 0.9))
    caja(bdm, (x0, y0 + 0.03, 0.05), (x0 + 0.03, y1 - 0.03, 0.9))
    caja(bdm, (x1 - 0.03, y0 + 0.03, 0.05), (x1, y1 - 0.03, 0.9))
    # tapa de acero por tramos, cada pozo con su placa agujereada
    # cada pozo en una placa cuadrada centrada en el; el resto de la tapa son placas rectas
    cortes = [x0 - 0.02]
    for tipo, x, r in DISPENSADORES:
        h = r + 0.03
        if x - h > cortes[-1] + 1e-4:
            caja(bin_, (cortes[-1], y0 - 0.05, 0.9), (x - h, y1, zt))
        placa_con_hueco(bin_, x - h, x + h, Y_DISP - h, Y_DISP + h, (x, Y_DISP), r, 0.9, zt)
        caja(bin_, (x - h, y0 - 0.05, 0.9), (x + h, Y_DISP - h, zt))
        caja(bin_, (x - h, Y_DISP + h, 0.9), (x + h, y1, zt))
        cortes.append(x + h)
    # tapa del cajon de cubiertos: marco alrededor de un hueco rectangular
    xa, xb, ya, yb = -1.85, -1.1, 6.5, 6.8
    for (p, q) in (((cortes[-1], y0 - 0.05), (xa, y1)), ((xb, y0 - 0.05), (x1 + 0.02, y1)),
                   ((xa, y0 - 0.05), (xb, ya)), ((xa, yb), (xb, y1))):
        caja(bin_, (p[0], p[1], 0.9), (q[0], q[1], zt))
    canto_goma(GOMA, [(xa, ya), (xb, ya), (xb, yb), (xa, yb)], 0.9, zt, True, hueco=True, lab=0.01)
    # pozos: tubo, aro de borde, plataforma con muelle y la pila que sube
    for tipo, x, r in DISPENSADORES:
        cilindro_hueco(bin_, (x, Y_DISP), r, 0.08, 0.9)
        canto_goma(GOMA, [(x + r * math.cos(2 * math.pi * k / 48), Y_DISP + r * math.sin(2 * math.pi * k / 48)) for k in range(48)],
                   0.9, zt, True, hueco=True, lab=0.01)
        disco(bmu_, (x, Y_DISP), r - 0.01, 0.05, 0.08, 32)
        zp = 0.5                                        # plataforma (la pila llena empuja el muelle hasta aqui)
        tubo_camino(bres, [Vector((x + (r * 0.6) * math.cos(a), Y_DISP + (r * 0.6) * math.sin(a), 0.08 + (zp - 0.1) * a / (2 * math.pi * 7)))
                           for a in [2 * math.pi * 7 * t / 200 for t in range(201)]], 0.004, False, 6, 0, 0)
        disco(bmu_, (x, Y_DISP), r - 0.008, zp - 0.02, zp, 32)
        z = zp
        if tipo == "platos":
            n, paso = int((zt - zp) / 0.022), 0.022
            for k in range(n - 1):
                plato(bit, x, Y_DISP, zp + paso * k, r - 0.015)
            plato(btop["platos"], x, Y_DISP, zp + paso * (n - 1), r - 0.015)
        elif tipo == "tazas":
            n = int((zt + 0.03 - zp) / 0.065)
            for k in range(n - 1):
                taza(bit, x, Y_DISP, zp + 0.065 * k, h=0.065, r=0.04)
            taza(btop["tazas"], x, Y_DISP, zp + 0.065 * (n - 1), h=0.065, r=0.04)
        else:
            n, paso = int((zt - 0.08 - zp) / 0.022) + 1, 0.022
            for k in range(n):
                zz = zp + paso * k
                dst = btop["vasos"] if k == n - 1 else bcr
                bmesh.ops.create_cone(dst, cap_ends=False, segments=24, radius1=0.035, radius2=r - 0.008, depth=0.11,
                                      matrix=Matrix.Translation((x, Y_DISP, zz + 0.055)))
                disco(dst, (x, Y_DISP), 0.035, zz, zz + 0.004, 24)
    # devolucion de trastes sucios: el hueco lleva un labio de goma y, dentro, una rejilla inclinada que los baja
    # hacia el fondo (al lavavajillas). La rejilla es su propio objeto, con `devolucion` = 1, para que el juego la
    # use de zona donde dejar los trastes.
    tubo_camino(bmu_, [Vector((x, y, zt + 0.006)) for (x, y) in rect_redondo(xa + 0.01, xb - 0.01, ya + 0.01, yb - 0.01, 0.02)],
                0.01, True, 10, 0, 0)
    for (p, q) in (((xa, ya), (xa + 0.01, yb)), ((xb - 0.01, ya), (xb, yb)), ((xa, ya), (xb, ya + 0.01)), ((xa, yb - 0.01), (xb, yb))):
        caja(bin_, (p[0], p[1], 0.62), (q[0], q[1], 0.9))
    for k in range(16):
        x = xa + 0.03 + k * (xb - xa - 0.06) / 15
        tubo(bdev, (x, ya + 0.015, 0.84), (x, yb - 0.015, 0.74), 0.006, 8)
    for y, z in ((ya + 0.015, 0.84), (yb - 0.015, 0.74)):
        tubo(bdev, (xa + 0.01, y, z), (xb - 0.01, y, z), 0.008, 8)
    caja(bmu_, (xa + 0.01, ya + 0.01, 0.62), (xb - 0.01, yb - 0.01, 0.64))
    # dispensador de cubiertos detras de los pozos: torre plana y opaca de tres columnas (tenedor, cuchillo,
    # cuchara). Cada una ensena su cubierto en el frente, tiene boton y boca, y deja uno en su bandejita.
    tx0, tx1, ty0, ty1 = -3.14, -2.16, 6.92, 6.975
    losa(bdm, tx0, tx1, ty0, ty1, zt, 1.4, 0.015)
    for i, tipo in enumerate(("tenedor", "cuchillo", "cuchara")):
        cx = tx0 + 0.035 + 0.31 * i + 0.14
        prisma(bmu_, rect_redondo(cx - 0.06, cx + 0.06, 1.1, 1.36, 0.02), lambda x, z, t: (x, ty0 - t, z), 0.0, 0.004)
        cubierto(bin_, tipo, lambda u, v, t: (cx + v, ty0 - 0.004 - t, 1.135 + u), 0.0, 0.003)   # muestra
        tubo(bmu_, (cx, ty0, 1.05), (cx, ty0 - 0.012, 1.05), 0.016, 16)                       # boton
        caja(bmu_, (cx - 0.11, ty0 - 0.003, 0.955), (cx + 0.11, ty0, 0.985))                    # boca
        caja(bdm, (cx - 0.13, 6.84, zt), (cx + 0.13, ty0, zt + 0.008))                          # bandejita
        cubierto(btop["cubiertos"], tipo, lambda u, v, t: (cx - 0.095 + u, 6.88 + v, zt + 0.008 + t), 0.0, 0.003)
    choque("dispensador_cubiertos", (tx0, 6.84, zt), (tx1, ty1, 1.4))
    choque("dispensador", (x0, y0 - 0.05, 0), (x1, y1, zt))


def cafetera(bi, bn, bnc, bes, bgr, btz):
    """Cafetera de tres grupos, con calientatazas y barandilla, bandeja de goteo con rejilla, portafiltros,
    manometros, botoneras, dos lancetas de vapor y molinillo con tolva de granos."""
    for x in (-0.7, 0.4):
        for y in (6.55, 6.87):
            disco(bnc, (x, y), 0.025, 0.94, 0.99, 16)
    losa(bi, -0.75, 0.45, 6.5, 6.92, 0.99, 1.42, 0.05)
    for xa, xb in ((-0.77, -0.75), (0.45, 0.47)):
        losa(bnc, xa, xb, 6.53, 6.89, 1.03, 1.38, 0.008)
    # calientatazas con barandilla (las tazas salen del dispensador)
    losa(bi, -0.72, 0.42, 6.53, 6.89, 1.42, 1.435, 0.01)
    canto_goma(GOMA, rect_redondo(-0.72, 0.42, 6.53, 6.89, 0.01), 1.42, 1.435, True, lab=0.008)
    esq = [(-0.71, 6.54), (0.41, 6.54), (0.41, 6.88), (-0.71, 6.88)]
    tubo_camino(bi, [Vector((x, y, 1.53)) for (x, y) in esq], 0.006, True, 8, 0, 0)
    for (x, y) in esq:
        tubo(bi, (x, y, 1.435), (x, y, 1.53), 0.006, 8)
    # bandeja de goteo y rejilla
    losa(bi, -0.72, 0.42, 6.3, 6.5, 0.94, 0.99, 0.01)
    canto_goma(GOMA, [(-0.72, 6.5), (-0.72, 6.3), (0.42, 6.3), (0.42, 6.5)], 0.94, 0.99, False, lab=0.008)
    for k in range(11):
        y = 6.315 + 0.016 * k
        caja(bi, (-0.7, y, 0.99), (0.4, y + 0.008, 0.995))
    # grupos: brida, cabezal, portafiltro con mango, dos picos y botonera encima (sin taza servida)
    for x in (-0.5, -0.15, 0.2):
        tubo(bi, (x, 6.5, 1.25), (x, 6.44, 1.25), 0.06, 32)
        disco(bi, (x, 6.44), 0.045, 1.13, 1.19, 24)
        disco(bi, (x, 6.44), 0.042, 1.09, 1.13, 24)
        tubo_camino(bnc, [Vector((x, 6.41, 1.11)), Vector((x, 6.3, 1.1)), Vector((x, 6.18, 1.08))], 0.013, False, 12, 0, 1)
        for dx in (-0.015, 0.015):
            tubo(bi, (x + dx, 6.44, 1.09), (x + dx, 6.44, 1.063), 0.005, 8)
        losa(bnc, x - 0.06, x + 0.06, 6.49, 6.5, 1.33, 1.4, 0.004)
        for i in range(4):
            tubo(bes, (x - 0.045 + 0.03 * i, 6.49, 1.365), (x - 0.045 + 0.03 * i, 6.484, 1.365), 0.009, 10)
    # manometros
    for xm in (-0.325, 0.025):
        tubo(bi, (xm, 6.5, 1.35), (xm, 6.47, 1.35), 0.05, 32)
        tubo(bes, (xm, 6.47, 1.35), (xm, 6.468, 1.35), 0.042, 32)
        caja(bnc, (xm - 0.002, 6.466, 1.35), (xm + 0.002, 6.468, 1.385))
    # lancetas de vapor: mando, brazo, rotula y lanceta
    for xw in (-0.68, 0.38):
        tubo(bnc, (xw, 6.5, 1.36), (xw, 6.45, 1.36), 0.022, 16)
        tubo(bi, (xw, 6.5, 1.22), (xw, 6.42, 1.22), 0.012, 12)
        bmesh.ops.create_uvsphere(bi, u_segments=12, v_segments=8, radius=0.018, matrix=Matrix.Translation((xw, 6.42, 1.22)))
        tubo_camino(bi, [Vector((xw, 6.42, 1.22)), Vector((xw, 6.38, 1.12)), Vector((xw, 6.37, 1.04))], 0.006, False, 10, 0, 1)
    losa(bnc, -0.33, 0.03, 6.49, 6.5, 1.03, 1.08, 0.008)       # placa de la marca
    # molinillo de espresso a demanda: bandeja de posos, cuerpo negro, pantalla y botones, horquilla con
    # portafiltro, salida de molido, camara de muelas con anillo de ajuste moleteado, compuerta y tolva pequena
    cx, cy = 0.8, 6.685
    losa(bi, 0.65, 0.95, 6.5, 6.85, 0.94, 1.0, 0.02)
    canto_goma(GOMA, rect_redondo(0.65, 0.95, 6.5, 6.85, 0.02), 0.94, 1.0, True, lab=0.008)
    for k in range(9):                                  # rejilla de la bandeja de posos
        yy = 6.515 + 0.012 * k
        caja(bi, (0.69, yy, 1.0), (0.91, yy + 0.006, 1.004))
    losa(bnc, 0.69, 0.91, 6.57, 6.82, 1.0, 1.3, 0.03)                     # cuerpo
    losa(bi, 0.7, 0.9, 6.58, 6.81, 1.295, 1.315, 0.02)                    # tapa de acero del cuerpo
    for z in (1.04, 1.06, 1.08, 1.1):                    # rejillas de ventilacion en los costados
        for xs in (0.689, 0.909):
            caja(bi, (xs, 6.65, z), (xs + 0.002, 6.76, z + 0.008))
    # frente: pantalla con marco, dos botones de dosis y uno de molido manual
    caja(bi, (0.73, 6.565, 1.215), (0.87, 6.57, 1.285))
    caja(bes, (0.74, 6.562, 1.225), (0.86, 6.565, 1.275))
    for xb_ in (0.75, 0.8, 0.85):
        tubo(bnc, (xb_, 6.57, 1.19), (xb_, 6.56, 1.19), 0.009, 12)
    # salida de molido: tobogan de acero que baja al portafiltro
    tubo_camino(bi, [Vector((cx, 6.57, 1.17)), Vector((cx, 6.53, 1.15)), Vector((cx, 6.5, 1.125))], 0.012, False, 12, 0, 1)
    # horquilla: dos brazos de acero forrados de goma
    for xf in (cx - 0.045, cx + 0.045):
        tubo(bi, (xf, 6.57, 1.075), (xf, 6.43, 1.075), 0.006, 10)
        tubo(GOMA, (xf, 6.52, 1.075), (xf, 6.44, 1.075), 0.008, 10)
    # portafiltro vacio apoyado en la horquilla: cazo, cesto y mango negro
    torno(bi, [(0.0, 0.0), (0.04, 0.0), (0.044, 0.025), (0.0405, 0.025), (0.036, 0.006), (0.0, 0.006)], (cx, 6.48, 1.06), seg=28)
    tubo(bi, (cx, 6.44, 1.075), (cx, 6.41, 1.07), 0.009, 10)
    tubo_camino(bn, [Vector((cx, 6.41, 1.07)), Vector((cx, 6.33, 1.06)), Vector((cx, 6.27, 1.05))], 0.013, False, 14, 0, 1)
    # camara de muelas y anillo de ajuste moleteado con su indicador
    torno(bi, [(0.0, 0.0), (0.065, 0.0), (0.065, 0.025), (0.058, 0.03), (0.0, 0.03)], (cx, cy, 1.315), seg=40)
    for k in range(24):
        an = 2 * math.pi * k / 24
        px, py = cx + 0.066 * math.cos(an), cy + 0.066 * math.sin(an)
        caja(bnc, (px - 0.004, py - 0.004, 1.32), (px + 0.004, py + 0.004, 1.335))
    caja(bes, (cx - 0.003, cy - 0.074, 1.322), (cx + 0.003, cy - 0.068, 1.334))
    # cuello y compuerta de la tolva
    disco(bi, (cx, cy), 0.035, 1.345, 1.375, 24)
    caja(bi, (cx + 0.03, cy - 0.006, 1.355), (cx + 0.06, cy + 0.006, 1.362))
    tubo(bnc, (cx + 0.06, cy, 1.358), (cx + 0.07, cy, 1.358), 0.006, 10)

MENUS_RACION = (                                  # nombre del menu y color de su sobre o lata
    ("Estofado de ternera", (0.75, 0.12, 0.05)),
    ("Curry de garbanzos", (1.0, 0.6, 0.0)),
    ("Pasta al pesto", (0.1, 0.65, 0.15)),
    ("Arroz con verduras", (1.0, 0.9, 0.1)),
    ("Pollo teriyaki", (0.55, 0.25, 0.05)),
    ("Lasana vegetal", (0.9, 0.3, 0.45)),
    ("Sopa de miso", (0.95, 0.75, 0.45)),
    ("Chili de alubias", (0.9, 0.05, 0.05)),
    ("Guiso de lentejas", (0.15, 0.25, 0.85)),
    ("Ramen de setas", (0.0, 0.7, 0.75)),
    ("Tortilla de patata", (0.6, 0.85, 0.1)),
    ("Compota de fruta", (0.65, 0.1, 0.7)),
)


def con_indice(bm, idx, fn):
    """Llama a fn() y pone material idx a las caras que haya creado."""
    n0 = len(bm.faces)
    fn()
    for f in list(bm.faces)[n0:]:
        f.material_index = idx


def texto(bm, cadena, x, y, z, alto):
    """Letras planas en el plano xz, de cara a -y, con la esquina inferior izquierda en (x, z)."""
    cu = bpy.data.curves.new("tmp_texto", "FONT")
    cu.body, cu.size = cadena, alto
    ob = bpy.data.objects.new("tmp_texto", cu)
    me = bpy.data.meshes.new_from_object(ob)
    t = bmesh.new()
    t.from_mesh(me)
    for v in t.verts:
        v.co = Vector((x + v.co.x, y, z + v.co.y))
    m = bpy.data.meshes.new("tmp_texto_m")
    t.to_mesh(m)
    bm.from_mesh(m)
    t.free()
    for d in (me, m):
        bpy.data.meshes.remove(d)
    bpy.data.objects.remove(ob)
    bpy.data.curves.remove(cu)


def mat_luz(nombre, color, fuerza):
    m = mat(nombre, color, 0.4)
    bs = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    for k in ("Emission Color", "Emission"):
        if k in bs.inputs:
            bs.inputs[k].default_value = (*color, 1.0)
            break
    if "Emission Strength" in bs.inputs:
        bs.inputs["Emission Strength"].default_value = fuerza
    return m


def expendedora(x0, x1, tipo, menus):
    """Expendedora gratuita de raciones de pie en el suelo, con la espalda contra la pared del fondo (y = 6,98) y
    de cara al comedor (-y). Cuerpo forrado de placas atornilladas con su junta; arriba, la franja de colores, la
    pantalla (la carta la pinta el juego, `cafeteria_raciones`) y el teclado de 9 cifras con C, < y OK. Abajo, la
    racion sale por una banda transportadora que atraviesa una cortina de lamas de plomo y llega a una bandeja
    saliente, donde queda la racion (objeto con `expende` = tipo)."""
    y0, y1, zt = 6.2, 6.98, 2.15
    cols = [mat_luz("racion_" + n.lower().replace(" ", "_"), c, 0.35) for n, c in menus]
    bc, bpl, bp, bn, bm_, bs, bt, bf, bt_ok, bt_c, bkey, bpb, bbd, bgo = (bmesh.new() for _ in range(14))
    n = len(menus)
    g = 0.008                                           # junta entre placas
    xm = (x0 + x1) / 2
    losa(bc, x0 + 0.01, x1 - 0.01, y0 + 0.02, y1, 0.0, zt, 0.03)
    def placa_f(a, b, za, zb):                          # placa del frente
        prisma(bpl, rect_redondo(a, b, za, zb, 0.015), lambda x, z, t: (x, y0 + 0.02 - t, z), 0.0, 0.02)
    def placa_l(xx, sgn, a, b, za, zb):                 # placa de un costado
        prisma(bpl, rect_redondo(a, b, za, zb, 0.015), lambda y, z, t: (xx + sgn * t, y, z), 0.0, 0.02)
    # boca de la banda
    xa, xb, zo0, zo1 = x0 + 0.1, x1 - 0.1, 0.76, 1.1
    zbt = zo0 + 0.04                                    # cara de la banda
    caja(bn, (x0 + 0.01, y0 + 0.0, 0.0), (x1 - 0.01, y0 + 0.02, 0.11))                    # zocalo negro
    for (za, zb) in ((0.11 + g, 0.43), (0.43 + g, zo0 - 0.03)):
        placa_f(x0 + 0.01, xm - g / 2, za, zb)
        placa_f(xm + g / 2, x1 - 0.01, za, zb)
    placa_f(x0 + 0.01, xa - 0.03, zo0 - 0.03 + g, zo1 + 0.03)
    placa_f(xb + 0.03, x1 - 0.01, zo0 - 0.03 + g, zo1 + 0.03)
    placa_f(x0 + 0.01, x1 - 0.01, zo1 + 0.03 + g, 1.96)
    placa_f(x0 + 0.01, x1 - 0.01, 1.96 + g, zt - 0.01)
    placa_f(xa - 0.03 + g, xb + 0.03 - g, zo0 - 0.03 + g, zo0 - 0.012)                 # repisa bajo la boca
    placa_f(xa - 0.03 + g, xb + 0.03 - g, zo1 + 0.012, zo1 + 0.03)                     # dintel
    for (xx, sgn) in ((x0 + 0.01, -1), (x1 - 0.01, 1)):
        for (za, zb) in ((0.01, 0.7), (0.7 + g, 1.4), (1.4 + g, zt - 0.01)):
            ym = (y0 + 0.03 + y1 - 0.01) / 2
            placa_l(xx, sgn, y0 + 0.03, ym - g / 2, za, zb)
            placa_l(xx, sgn, ym + g / 2, y1 - 0.01, za, zb)
    # tornillos en las esquinas de las placas grandes del frente
    for (a, b, za, zb) in ((x0 + 0.01, xm, 0.11, 0.43), (xm, x1 - 0.01, 0.11, 0.43), (x0 + 0.01, xm, 0.43, zo0 - 0.03),
                           (xm, x1 - 0.01, 0.43, zo0 - 0.03), (x0 + 0.01, x1 - 0.01, zo1 + 0.03, 1.96)):
        for px in (a + 0.035, b - 0.035):
            for pz in (za + 0.035, zb - 0.035):
                tubo(bm_, (px, y0 + 0.001, pz), (px, y0 - 0.004, pz), 0.008, 10)
    # hueco oscuro, marco de acero y cortina de lamas de plomo
    caja(bn, (xa, y0 + 0.015, zo0), (xb, y0 + 0.02, zo1))
    tubo_camino(bm_, [Vector((x, y0 - 0.006, z)) for (x, z) in rect_redondo(xa - 0.012, xb + 0.012, zo0 - 0.012, zo1 + 0.012, 0.02)],
                0.008, True, 8, 0, 0)
    caja(bm_, (xa, y0 - 0.03, zo1 - 0.025), (xb, y0 - 0.006, zo1 - 0.005))                # riel de la cortina
    nl = int((xb - xa) / 0.064)
    wl = (xb - xa) / nl
    for k in range(nl):
        caja(bpb, (xa + wl * k + 0.002, y0 - 0.022, zbt + 0.006), (xa + wl * (k + 1) - 0.002, y0 - 0.017, zo1 - 0.025))
    # banda: cinta de goma con dos rodillos, rieles, bandeja de goteo y tope al final
    yb0 = y0 - 0.42
    losa(bbd, xa + 0.03, xb - 0.03, yb0 + 0.01, y0 + 0.012, zbt - 0.03, zbt, 0.014)
    for yy in (yb0 + 0.025, y0 - 0.005):
        tubo(bm_, (xa + 0.015, yy, zbt - 0.015), (xb - 0.015, yy, zbt - 0.015), 0.012, 12)
    for (u0, u1) in ((xa - 0.005, xa + 0.015), (xb - 0.015, xb + 0.005)):
        caja(bm_, (u0, yb0, zbt - 0.06), (u1, y0 + 0.012, zbt + 0.035))
    caja(bm_, (xa - 0.005, yb0, zbt - 0.07), (xb + 0.005, y0 + 0.012, zbt - 0.06))
    caja(bm_, (xa - 0.005, yb0 - 0.015, zbt - 0.07), (xb + 0.005, yb0, zbt + 0.05))
    for xx in (xa + 0.005, xb - 0.005):                 # cantos de goma en lo alto de los rieles y del tope
        tubo(bgo, (xx, yb0, zbt + 0.035), (xx, y0 - 0.005, zbt + 0.035), 0.007, 8)
    tubo(bgo, (xa - 0.005, yb0 - 0.0075, zbt + 0.05), (xb + 0.005, yb0 - 0.0075, zbt + 0.05), 0.009, 8)
    for xx in (xa + 0.06, xb - 0.06):                   # escuadras bajo la bandeja hasta el frente
        prisma(bm_, [(y0 + 0.0, zbt - 0.07), (yb0 + 0.06, zbt - 0.07), (y0 + 0.0, zbt - 0.3)],
               lambda y, z, t: (xx - 0.006 + t, y, z), 0.0, 0.012)
    # franja de colores, pantalla y teclado
    w = (x1 - x0 - 0.16) / n
    for k in range(n):
        con_indice(bp, k, lambda: caja(bp, (x0 + 0.08 + w * k, y0 - 0.004, zt - 0.13), (x0 + 0.08 + w * (k + 1), y0, zt - 0.07)))
    sx0, sx1, sz0, sz1 = x0 + 0.1, x1 - 0.38, 1.3, 1.88
    caja(bn, (sx0 - 0.02, y0 - 0.006, sz0 - 0.02), (sx1 + 0.02, y0, sz1 + 0.02))
    v = [bs.verts.new((a, y0 - 0.0065, b)) for (a, b) in ((sx0, sz0), (sx1, sz0), (sx1, sz1), (sx0, sz1))]
    bs.faces.new(list(reversed(v)))
    kx0, kx1 = x1 - 0.33, x1 - 0.08
    losa(bn, kx0, kx1, y0 - 0.02, y0, 1.3, 1.64, 0.015)
    teclas = ["1", "2", "3", "4", "5", "6", "7", "8", "9", "C", "<", "OK"]
    for k, et in enumerate(teclas):
        bx = kx0 + 0.05 + 0.075 * (k % 3)
        bz = 1.58 - 0.08 * (k // 3)
        tecla = bt_ok if et == "OK" else (bt_c if et in ("C", "<") else bkey)
        prisma(tecla, rect_redondo(bx - 0.03, bx + 0.03, bz - 0.028, bz + 0.028, 0.01), lambda x, z, t: (x, y0 - 0.02 - t, z), 0.0, 0.012)
        texto(bt, et, bx - 0.008 * len(et), y0 - 0.0325, bz - 0.011, 0.024)
    # la bandeja queda vacia: la racion la saca el juego al pedirla, en el punto de entrega
    cx, cy = xm, yb0 + 0.17
    nm = "expendedora_" + tipo
    pieza(nm + "_carcasa", bc, MT["mueble"], bisel=0.01, seg=2)
    pieza(nm + "_placas", bpl, mat("placa_expendedora", (0.82, 0.83, 0.85), 0.35), bisel=0.004, seg=2)
    pieza(nm + "_colores", bp, cols, bisel=0.0)
    pieza(nm + "_negro", bn, mat("plastico_negro", (0.03, 0.03, 0.03), 0.4), bisel=0.003, seg=1)
    pieza(nm + "_metal", bm_, mat("acero_inox", (0.75, 0.75, 0.74), 0.25, metal=1.0), bisel=0.002, seg=1)
    pieza(nm + "_cortina_plomo", bpb, mat("plomo", (0.36, 0.37, 0.4), 0.45, metal=0.8), bisel=0.0)
    pieza(nm + "_banda", bbd, MT["goma"], bisel=0.0)
    pieza(nm + "_cantos_goma", bgo, MT["goma"], bisel=0.0)
    o = pieza(nm + "_pantalla", bs, MT["pantalla"], suave=False)
    uv_plano(o, Vector((1, 0, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, "cafeteria_raciones")
    pieza(nm + "_teclas", bkey, mat("tecla_gris", (0.75, 0.75, 0.73), 0.35), bisel=0.002, seg=1)
    pieza(nm + "_tecla_ok", bt_ok, mat("tecla_verde", (0.1, 0.6, 0.2), 0.35), bisel=0.002, seg=1)
    pieza(nm + "_teclas_borrar", bt_c, mat("tecla_ambar", (0.9, 0.55, 0.05), 0.35), bisel=0.002, seg=1)
    pieza(nm + "_rotulos", bt, mat("rotulo_tecla", (0.05, 0.05, 0.05), 0.5), suave=False)
    bf.free()
    o_ = o
    o = bpy.data.objects.new(PREFIJO + nm + "_entrega", None)    # vacio: donde aparece la racion pedida
    o.empty_display_type = "ARROWS"
    o.empty_display_size = 0.08
    o.matrix_world = o_.matrix_world @ Matrix.Translation((cx, cy, zbt))
    for col in o_.users_collection:
        col.objects.link(o)
    o["expende"] = tipo
    o["catalogo"] = "raciones.py"
    choque(nm, (x0 - 0.01, y0 - 0.02, 0.0), (x1 + 0.01, y1, zt))
    choque(nm + "_banda", (xa - 0.005, yb0 - 0.015, zbt - 0.3), (xb + 0.005, y0, zbt + 0.05))


def maquinas_x(ox):
    """Tramos x (locales al quiosco ox) de la expendedora de latas y la de sobres. Si una tapa el aro de la boca
    del fondo, pasa al otro lado, junto a su pareja."""
    tapa = lambda a, b: a + ox < BOCA_FONDO + 2.55 and b + ox > BOCA_FONDO - 2.55
    lat, sob = (-4.45, -3.3), (1.7, 2.85)
    if tapa(*lat):
        lat = (2.95, 4.1)
    elif tapa(*sob):
        sob = (-5.65, -4.5)
    return lat, sob


def huecos_fondo(ox):
    """Tramos del muro del fondo sin cojines en el quiosco ox: barra trasera y expendedoras, unidos si se tocan."""
    tr = sorted([(-3.3, 1.7)] + [(a - 0.03, b + 0.03) for (a, b) in maquinas_x(ox)])
    out = [list(tr[0])]
    for (a, b) in tr[1:]:
        if a <= out[-1][1] + 0.15:
            out[-1][1] = max(out[-1][1], b)
        else:
            out.append([a, b])
    return [(a + ox - X0, b + ox - X0) for (a, b) in out]


def canto_goma(bm, pts, z0, z1, cerrado, e=0.006, lab=0.012, m=0.003, hueco=False):
    """Perfil de goma en U que abraza el canto de una placa de z0 a z1 siguiendo su contorno pts (x, y): sobresale e
    por fuera, cubre m por arriba y por abajo y monta lab sobre la cara de arriba y la de abajo. El lado de fuera
    es la derecha del recorrido (en un contorno cerrado se corrige solo); las esquinas van a inglete."""
    P = []
    for p in pts:
        v = Vector((p[0], p[1], 0.0))
        if not P or (v - P[-1]).length > 1e-6:
            P.append(v)
    if cerrado and (P[0] - P[-1]).length < 1e-6:
        P.pop()
    if cerrado:
        area = sum(P[i].x * P[(i + 1) % len(P)].y - P[(i + 1) % len(P)].x * P[i].y for i in range(len(P)))
        if (area > 0) != hueco:                         # fuera a la derecha; en un hueco, fuera es hacia dentro
            P.reverse()
    N = len(P)
    def nseg(i):
        t = (P[(i + 1) % N] - P[i]).normalized()
        return Vector((t.y, -t.x, 0.0))
    prof = [(-lab, z1 + m), (e, z1 + m), (e, z0 - m), (-lab, z0 - m)]
    aros = []
    for i in range(N):
        if cerrado:
            n1, n2 = nseg(i - 1), nseg(i)
        else:
            n1 = nseg(max(i - 1, 0)) if i > 0 else nseg(0)
            n2 = nseg(min(i, N - 2))
        nc = (n1 + n2).normalized()
        k = 1.0 / max(nc.dot(n1), 0.3)
        aros.append([bm.verts.new((P[i].x + nc.x * d * k, P[i].y + nc.y * d * k, z)) for (d, z) in prof])
    tramos = N if cerrado else N - 1
    for i in range(tramos):
        A, B = aros[i], aros[(i + 1) % N]
        for j in range(4):
            bm.faces.new((A[j], A[(j + 1) % 4], B[(j + 1) % 4], B[j]))
    if not cerrado:
        bm.faces.new(aros[0])
        bm.faces.new(list(reversed(aros[-1])))


ESPECIAS = (("sal", (0.95, 0.95, 0.93)), ("pimienta", (0.12, 0.1, 0.08)), ("pimenton", (0.75, 0.15, 0.05)),
            ("curcuma", (0.9, 0.6, 0.05)), ("oregano", (0.3, 0.4, 0.15)), ("canela", (0.55, 0.3, 0.15)),
            ("azucar", (0.98, 0.97, 0.95)), ("chile", (0.6, 0.08, 0.04)), ("curry", (0.8, 0.55, 0.15)),
            ("comino", (0.5, 0.38, 0.2)))


def barra():
    ENC = mat("encimera_oscura", (0.08, 0.07, 0.07), 0.25)
    INOX = mat("acero_inox", (0.75, 0.75, 0.74), 0.25, metal=1.0)
    CRIS = MT.get("cristal") or mat("cristal_vitrina", (0.8, 0.9, 0.95), 0.05, alfa=0.25)
    bmu, ben, bco, bvm, bbo, bin_, bta = (bmesh.new() for _ in range(7))
    bpn, bnc, bes, bgr, btz, bal = (bmesh.new() for _ in range(6))
    global GOMA
    besp, bgoma, bneg = (bmesh.new() for _ in range(3))
    GOMA = bgoma                                        # cantos de goma de la cafetera y del dispensador
    tarros = []
    # canto de goma negra abrazando el borde de las encimeras: la delantera por todo el contorno; la trasera y la
    # tapa del dispensador por delante y por los extremos hasta la pared
    canto_goma(bneg, rect_redondo(-3.08, 1.48, 4.22, 4.9, 0.03), 1.03, 1.08, True)
    canto_goma(bneg, [(-3.22, 6.98), (-3.22, 6.3), (1.62, 6.3), (1.62, 6.98)], 0.9, 0.94, False)
    # canto de goma en la balda de acero
    canto_goma(bgoma, [(-3.2, 6.98), (-3.2, 6.75), (1.6, 6.75), (1.6, 6.98)], 1.6, 1.63, False)
    # barra delantera: cuerpo, frente acolchado en cuarterones y encimera con vuelo
    losa(bmu, -3.0, 1.4, 4.35, 4.85, 0.0, 1.03, 0.04)
    for k in range(6):
        x0 = -2.95 + k * 0.725
        prisma(bco, rect_redondo(x0, x0 + 0.69, 0.12, 0.95, 0.06), lambda x, z, t: (x, 4.35 - t, z), 0.0, 0.06)
        # manija de acero arriba de cada puerta acolchada, con dos patas hasta el cojin
        xm = x0 + 0.345
        tubo(bvm, (xm - 0.16, 4.255, 0.84), (xm + 0.16, 4.255, 0.84), 0.009, 12)
        for dx in (-0.15, 0.15):
            tubo(bvm, (xm + dx, 4.30, 0.84), (xm + dx, 4.255, 0.84), 0.007, 10)
    losa(ben, -3.08, 1.48, 4.22, 4.9, 1.03, 1.08, 0.03)
    choque("barra", (-3.08, 4.22, 0), (1.48, 4.9, 1.08))
    # expendedoras de raciones de pie contra la pared, a los lados de la barra trasera (todo es gratis a bordo)
    # si una tapa el aro de la boca del fondo, pasa al otro lado, junto a su pareja
    lat, sob = maquinas_x(ox)
    expendedora(*lat, "latas", MENUS_RACION[:6])
    expendedora(*sob, "sobres", MENUS_RACION[6:])
    # barra trasera contra el fondo, encimera, balda con escuadras y tarros
    losa(bmu, -0.9, 1.6, 6.35, 6.98, 0.0, 0.9, 0.03)
    # puertas del gabinete trasero: juntas y manija vertical en cada una
    for k in range(4):
        xa_, xb_ = -0.88 + k * 0.62, -0.88 + (k + 1) * 0.62
        losa(bmu, xa_ + 0.01, xb_ - 0.01, 6.335, 6.35, 0.08, 0.86, 0.01)
        xm = xb_ - 0.07 if k % 2 == 0 else xa_ + 0.07
        tubo(bvm, (xm, 6.3, 0.55), (xm, 6.3, 0.78), 0.008, 12)
        for zz in (0.56, 0.77):
            tubo(bvm, (xm, 6.335, zz), (xm, 6.3, zz), 0.006, 10)
    losa(ben, -0.88, 1.62, 6.3, 6.98, 0.9, 0.94, 0.02)
    losa(bvm, -3.2, 1.6, 6.75, 6.98, 1.6, 1.63, 0.01)
    for x in (-2.9, -0.8, 1.3):
        caja(bvm, (x - 0.015, 6.94, 1.42), (x + 0.015, 6.98, 1.6))
    for i in range(12):
        x = -3.05 + i * 0.38
        if -0.8 < x < 0.6:
            continue
        disco(bta, (x, 6.86), 0.055, 1.63, 1.82, 20)
        disco(bvm, (x, 6.86), 0.058, 1.82, 1.85, 20)
        k = len(tarros)
        tarros.append(x)
        h = 0.05 + 0.1 * ((k * 37) % 11) / 10          # especia hasta una altura distinta en cada tarro
        con_indice(besp, k % len(ESPECIAS), lambda: disco(besp, (x, 6.86), 0.05, 1.636, 1.636 + h, 20))
        # agarradera: aro de acero forrado de goma a media altura, con brazo hasta la pared
        for zz in (1.67, 1.78):
            tubo_camino(bgoma, [Vector((x + 0.061 * math.cos(a), 6.86 + 0.061 * math.sin(a), zz)) for a in
                                [2 * math.pi * q / 32 for q in range(32)]], 0.006, True, 8, 0, 0)
        caja(bvm, (x - 0.006, 6.92, 1.66), (x + 0.006, 6.98, 1.79))
    choque("barra_trasera", (-3.22, 6.3, 0), (1.62, 6.98, 0.94))
    # paneles de la pared detras de la barra trasera: tres placas con junta, de la encimera a lo alto de la balda
    for (a, b) in ((-3.2, -1.6), (-1.6, 0.0), (0.0, 1.6)):
        prisma(bpn, rect_redondo(a + 0.003, b - 0.003, 0.945, 1.95, 0.03), lambda x, z, t: (x, 7.0 - t, z), 0.0, 0.02)
    cafetera(bin_, bbo, bnc, bes, bgr, btz)
    # tolva de cristal pequena con pared gruesa, granos y tapa con pomo (bajo la balda)
    torno(bta, [(0.033, 0.0), (0.075, 0.13), (0.075, 0.16), (0.07, 0.16), (0.07, 0.13), (0.028, 0.004)], (0.8, 6.685, 1.375), seg=40)
    torno(bgr, [(0.0, 0.0), (0.03, 0.0), (0.062, 0.085), (0.0, 0.1)], (0.8, 6.685, 1.379), seg=32)
    for k in range(40):                                 # granos sueltos en lo alto del monton
        an, rr = 2.4 * k, 0.012 + 0.045 * ((k * 7) % 10) / 10
        z = 1.379 + 0.085 + 0.015 * (1 - rr / 0.062) + 0.004
        bmesh.ops.create_uvsphere(bgr, u_segments=6, v_segments=4, radius=0.005,
                                  matrix=Matrix.Translation((0.8 + rr * math.cos(an), 6.685 + rr * math.sin(an), z))
                                  @ Matrix.Rotation(an, 4, "Z") @ Matrix.Diagonal((1.3, 0.9, 0.6, 1.0)))
    disco(bnc, (0.8, 6.685), 0.08, 1.535, 1.55, 40)
    disco(bnc, (0.8, 6.685), 0.073, 1.52, 1.535, 40)
    torno(bnc, [(0.0, 0.0), (0.014, 0.0), (0.016, 0.01), (0.008, 0.02), (0.0, 0.022)], (0.8, 6.685, 1.55), seg=20)
    btop = {k: bmesh.new() for k in ("platos", "tazas", "vasos", "cubiertos")}
    bdm, bres = bmesh.new(), bmesh.new()
    bdev = bmesh.new()
    dispensador(bdm, bal, btz, bnc, bres, btop, bta, bdev)
    for p, nm_ in ((bmu, "barra"), (bco, "barra_frente")):
        pass
    pieza("barra", bmu, MT["mueble"], bisel=0.015, seg=3)
    pieza("barra_frente", bco, MT["cojin"], bisel=0.03, seg=3)
    pieza("encimeras", ben, ENC, bisel=0.008, seg=2)
    pieza("balda_acero", bvm, INOX, bisel=0.004, seg=1)
    pieza("cafetera", bin_, INOX, bisel=0.01, seg=2)
    pieza("cafetera_mandos", bbo, MT["goma"], bisel=0.002, seg=1)
    pieza("tarros", bta, CRIS, suave=False)
    pieza("tarros_especias", besp, [mat("especia_" + nm_, c, 0.8) for nm_, c in ESPECIAS], bisel=0.0)
    pieza("cantos_goma", bgoma, MT["goma"], bisel=0.0)
    pieza("encimeras_canto_negro", bneg, mat("goma_negra", (0.02, 0.02, 0.02), 0.6), bisel=0.0)
    pieza("barra_paneles", bpn, MT["mueble"], bisel=0.006, seg=2)
    pieza("cafetera_negro", bnc, mat("plastico_negro", (0.03, 0.03, 0.03), 0.4), bisel=0.003, seg=1)
    pieza("cafetera_esferas", bes, mat("esfera_manometro", (0.92, 0.9, 0.85), 0.3), suave=False)
    pieza("cafe_grano", bgr, mat("cafe_grano", (0.18, 0.09, 0.04), 0.5))
    pieza("tazas", btz, mat("porcelana", (0.95, 0.94, 0.92), 0.15), bisel=0.0)
    pieza("dispensador_acero", bal, INOX, bisel=0.003, seg=1)
    pieza("dispensador_mueble", bdm, MT["mueble"], bisel=0.01, seg=2)
    pieza("dispensador_muelles", bres, INOX)
    o = pieza("devolucion_rejilla", bdev, INOX)
    o["devolucion"] = 1
    for k, bm_ in btop.items():
        o = pieza("dispensador_%s_arriba" % k, bm_, mat("porcelana", (0.95, 0.94, 0.92), 0.15) if k not in ("cubiertos", "vasos") else (INOX if k == "cubiertos" else CRIS))
        o["dispensador"] = k
        o["repone"] = 1


def menus_y_lamparas():
    bmc, bv, bl, bk, bpan, bgo = (bmesh.new() for _ in range(6))
    bgm = bmesh.new()
    for (x0, x1) in ((-3.0, -1.7), (-1.4, -0.1), (0.2, 1.5)):
        prisma(bmc, rect_redondo(x0, x1, 2.0, 2.7, 0.04), lambda x, z, t: (x, Y1 - t, z), 0.0, 0.05)
        # canto de goma alrededor del marco: se hace tumbado (x, z) y se levanta contra la pared
        tmp = bmesh.new()
        canto_goma(tmp, rect_redondo(x0, x1, 2.0, 2.7, 0.04), 0.0, 0.05, True, lab=0.01)
        for v in tmp.verts:
            v.co = Vector((v.co.x, Y1 - v.co.z, v.co.y))
        me_ = bpy.data.meshes.new("tmp_canto")
        tmp.to_mesh(me_)
        bgm.from_mesh(me_)
        bpy.data.meshes.remove(me_)
        tmp.free()
    for i, (x0, x1) in enumerate(((-3.0, -1.7), (-1.4, -0.1), (0.2, 1.5))):
        b = bmesh.new()
        v = [b.verts.new((a, Y1 - 0.0505, c)) for (a, c) in ((x0 + 0.04, 2.04), (x1 - 0.04, 2.04), (x1 - 0.04, 2.66), (x0 + 0.04, 2.66))]
        b.faces.new(list(reversed(v)))
        o = pieza("menu_%d" % i, b, MT["pantalla"], suave=False)
        uv_plano(o, Vector((1, 0, 0)), Vector((0, 0, 1)))
        marcar_pantalla(o, "cafeteria_menu")
    for x in (-2.1, -0.8, 0.5):
        y = 4.55
        # taco de goma que atraviesa los cojines del techo; base de metal atornillada a el
        zc = ALTO - 0.12
        disco(bgo, (x, y), 0.11, zc - 0.04, ALTO, 32)
        disco(bk, (x, y), 0.09, zc - 0.06, zc - 0.04, 32)
        disco(bk, (x, y), 0.03, zc - 0.1, zc - 0.06, 20)
        for k in range(4):
            a = math.pi / 4 + k * math.pi / 2
            px, py = x + 0.068 * math.cos(a), y + 0.068 * math.sin(a)
            disco(bk, (px, py), 0.009, zc - 0.066, zc - 0.06, 12)
            caja(bk, (px - 0.007, py - 0.0012, zc - 0.067), (px + 0.007, py + 0.0012, zc - 0.066))
        tubo(bk, (x, y, zc - 0.1), (x, y, 2.4), 0.005, 6)
        bmesh.ops.create_cone(bpan, cap_ends=False, segments=32, radius1=0.2, radius2=0.04, depth=0.24,
                              matrix=Matrix.Translation((x, y, 2.25)))
        # foco: portalamparas y bombilla de luz dirigida hacia la barra
        disco(bk, (x, y), 0.035, 2.3, 2.4, 20)
        disco(bk, (x, y), 0.03, 2.24, 2.3, 20)
        bmesh.ops.create_uvsphere(bl, u_segments=20, v_segments=10, radius=0.045, matrix=Matrix.Translation((x, y, 2.2)))
        lz = bpy.data.lights.new(PREFIJO + "lampara_%d" % int(x * 10), "SPOT")
        lz.energy, lz.color, lz.shadow_soft_size = 150, (1.0, 0.8, 0.55), 0.05
        lz.spot_size, lz.spot_blend = math.radians(80), 0.4
        lo = bpy.data.objects.new(PREFIJO + "lampara_%d" % int(x * 10), lz)
        COL.objects.link(lo)
        lo.location = ORIGEN + Vector((x, y, 2.14))
    pieza("menus_marco", bmc, MT["estructura"], bisel=0.01, seg=2)
    pieza("menus_marco_goma", bgm, MT["goma"], bisel=0.0)
    pieza("lamparas_herrajes", bk, MT["metal"], bisel=0.002, seg=1)
    pieza("lamparas_tacos_goma", bgo, MT["goma"], bisel=0.01, seg=2)
    pieza("lamparas_pantalla", bpan, mat("laton_lampara", (0.75, 0.5, 0.25), 0.3, metal=1.0), bisel=0.0)
    pieza("lamparas_bombilla", bl, MT["luz_calida"] if "luz_calida" in MT else M_("luz_calida"), suave=False)


def contorno_circ(cx, cy, r, n=32):
    return [(cx + r * math.cos(2 * math.pi * k / n), cy + r * math.sin(2 * math.pi * k / n)) for k in range(n)]


def vaso(bm, fuera_abajo, fuera_arriba, dentro, z_arriba, z_fondo):
    """Maceta hueca: costado de fuera (puede estrecharse abajo), canto superior, pared de dentro y fondo interior."""
    n = len(fuera_arriba)
    fb = [bm.verts.new((x, y, 0.0)) for (x, y) in fuera_abajo]
    ft = [bm.verts.new((x, y, z_arriba)) for (x, y) in fuera_arriba]
    dt = [bm.verts.new((x, y, z_arriba)) for (x, y) in dentro]
    db = [bm.verts.new((x, y, z_fondo)) for (x, y) in dentro]
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((fb[i], fb[j], ft[j], ft[i]))
        bm.faces.new((ft[i], ft[j], dt[j], dt[i]))
        bm.faces.new((dt[i], dt[j], db[j], db[i]))
    bm.faces.new(list(reversed(fb)))
    bm.faces.new(db)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)


def tierra(bm, dentro, z, rugosidad=0.025):
    """Tierra irregular: abanico de tres anillos con alturas al azar, encajado en la pared de dentro."""
    cx = sum(p[0] for p in dentro) / len(dentro)
    cy = sum(p[1] for p in dentro) / len(dentro)
    n = len(dentro)
    anillos = []
    for f in (1.0, 0.7, 0.4):
        anillos.append([bm.verts.new((cx + (x - cx) * f, cy + (y - cy) * f,
                                      z + (0.0 if f == 1.0 else random.uniform(-rugosidad, rugosidad))))
                        for (x, y) in dentro])
    c = bm.verts.new((cx, cy, z + random.uniform(0, rugosidad)))
    for a, b in zip(anillos, anillos[1:]):
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((a[i], a[j], b[j], b[i]))
    for i in range(n):
        bm.faces.new((anillos[-1][i], anillos[-1][(i + 1) % n], c))
    # algunos terrones sueltos
    for _ in range(6):
        a = random.uniform(0, 2 * math.pi)
        r = random.uniform(0.2, 0.6)
        p = (cx + (dentro[0][0] - cx) * r * math.cos(a), cy + (dentro[0][0] - cx) * r * math.sin(a))
        bmesh.ops.create_icosphere(bm, subdivisions=1, radius=random.uniform(0.012, 0.025),
                                   matrix=Matrix.Translation((p[0], p[1], z + 0.005)))


def hoja(bm, p0, d, largo, ancho, caida, mi, filas=8):
    d = Vector(d).normalized()
    lat = d.cross(Z)
    lat = lat.normalized() if lat.length > 1e-4 else Vector((1, 0, 0))
    nrm = lat.cross(d).normalized()
    fil = []
    for k in range(filas + 1):
        s = k / filas
        p = Vector(p0) + d * (largo * s) - Z * (caida * s * s)
        w = ancho * math.sin(math.pi * min(1.0, s * 1.05 + 0.04))
        fil.append((bm.verts.new(p - lat * w / 2), bm.verts.new(p + nrm * w * 0.12), bm.verts.new(p + lat * w / 2)))
    for k in range(filas):
        for j in range(2):
            f = bm.faces.new((fil[k][j], fil[k][j + 1], fil[k + 1][j + 1], fil[k + 1][j]))
            f.material_index = mi
            f.smooth = True


def planta_roseta(bh, bt, c, z):
    """Roseta de hojas anchas sobre un tallo corto y grueso."""
    top = Vector((c[0], c[1], z + 0.24))
    tubo_camino(bt, [Vector((c[0], c[1], z - 0.02)), Vector((c[0] + 0.01, c[1], z + 0.08)), top], 0.022, False, 10, 0, 1)
    for i in range(14):
        a = 2 * math.pi * i / 14 + random.uniform(-0.2, 0.2)
        el = random.uniform(0.35, 1.0)
        hoja(bh, top, (math.cos(a), math.sin(a), el), random.uniform(0.45, 0.7), random.uniform(0.09, 0.13), 0.14, i % 2)


def planta_ficus(bh, bt, c, z):
    """Arbolito: tronco curvado, cuatro ramas y racimos de hojas pequenas en las puntas."""
    tr = [Vector((c[0], c[1], z - 0.02)), Vector((c[0] + 0.03, c[1], z + 0.5)), Vector((c[0] - 0.02, c[1] + 0.02, z + 1.0)), Vector((c[0], c[1], z + 1.35))]
    tubo_camino(bt, tr, 0.028, False, 10, 0, 2)
    puntas = [tr[-1]]
    for k in range(4):
        a = 2 * math.pi * k / 4 + 0.5
        p0 = Vector((c[0], c[1], z + 0.75 + 0.15 * k))
        p1 = p0 + Vector((0.32 * math.cos(a), 0.32 * math.sin(a), 0.22))
        tubo_camino(bt, [p0, p0.lerp(p1, 0.5) + Vector((0, 0, 0.03)), p1], 0.012, False, 8, 0, 1)
        puntas.append(p1)
    for p in puntas:
        for i in range(30):
            d = Vector((random.uniform(-1, 1), random.uniform(-1, 1), random.uniform(-0.3, 1.0)))
            q = p + d.normalized() * random.uniform(0.0, 0.18)
            hoja(bh, q, d, random.uniform(0.13, 0.2), random.uniform(0.07, 0.09), 0.03, i % 2, 5)


def planta_sansevieria(bh, bt, c, z):
    """Lengua de suegra: hojas rectas y altas, variegadas, que salen de un cuello corto."""
    for i in range(10):
        a = random.uniform(0, 2 * math.pi)
        r = random.uniform(0.0, 0.08)
        p = Vector((c[0] + r * math.cos(a), c[1] + r * math.sin(a), z + 0.04))
        tubo(bt, (p.x, p.y, z - 0.02), (p.x, p.y, z + 0.05), 0.014, 8)
        d = (0.12 * math.cos(a) + random.uniform(-0.05, 0.05), 0.12 * math.sin(a) + random.uniform(-0.05, 0.05), 1.0)
        hoja(bh, p, d, random.uniform(0.55, 0.9), random.uniform(0.06, 0.08), 0.0, 2)


def planta_palmera(bh, bt, c, z):
    """Palmera de interior (areca): seis tallos que se arquean hacia fuera con foliolos a los dos lados."""
    for k in range(6):
        a = 2 * math.pi * k / 6 + random.uniform(-0.3, 0.3)
        o = Vector((math.cos(a), math.sin(a), 0))
        alto = random.uniform(1.0, 1.4)
        pts = [Vector((c[0], c[1], z - 0.02)) + o * 0.03, Vector((c[0], c[1], z + alto * 0.45)) + o * 0.12,
               Vector((c[0], c[1], z + alto * 0.85)) + o * 0.38, Vector((c[0], c[1], z + alto * 0.95)) + o * 0.62]
        tubo_camino(bt, pts, 0.01, False, 8, 0, 2)
        P = suaviza(pts, False, 2)
        for i in range(len(P) // 3, len(P) - 1):
            p, q = P[i], P[i + 1]
            t = (q - p).normalized()
            lat = t.cross(Z).normalized()
            for sg in (-1, 1):
                d = lat * sg + t * 0.6 - Z * 0.2
                hoja(bh, p, d, 0.32, 0.05, 0.1, (i + sg) % 2 if sg > 0 else 0, 5)


TIPOS_MACETA = ("cuadrada", "alta", "cuenco")
TIPOS_PLANTA = (planta_roseta, planta_ficus, planta_sansevieria, planta_palmera)


def _malla_a_bm(bm, ob, desplaza, mi=0):
    """Copia la malla evaluada de ob en bm, movida por desplaza, con material mi."""
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    me.transform(ob.matrix_world)
    me.transform(Matrix.Translation(desplaza))
    n0 = len(bm.faces)
    bm.from_mesh(me)
    for f in list(bm.faces)[n0:]:
        f.material_index = mi
    bpy.data.meshes.remove(me)


def _borrar(objs):
    for o in objs:
        d = o.data
        bpy.data.objects.remove(o)
        if d is not None and d.users == 0:
            for col in (bpy.data.meshes, bpy.data.curves, getattr(bpy.data, "hair_curves", None)):
                if col is not None and d.name in col and col[d.name] == d:
                    col.remove(d)
                    break


SAPLING_BASE = dict(scaleV=0.02, ratio=0.018, bevel=True, bevelRes=4, showLeaves=True, leafDist="6", do_update=True)
SAPLING = {                                           # parametros de Sapling Tree Gen para cada planta de maceta
    "roseta": dict(scale=0.12, levels=2, branches=(0, 18, 0, 0), length=(1.0, 3.0, 0.5, 0.4), baseSize=0.3,
                   curveRes=(2, 6, 3, 1), downAngle=(90, 65, 45, 45), downAngleV=(0, 15, 10, 10),
                   curve=(0, -60, 0, 0), curveV=(0, 25, 0, 0), ratio=0.06, leaves=5, leafScale=0.11,
                   leafScaleX=0.75, leafShape="hex", leafDownAngle=30),
    "ficus": dict(scale=1.3, scaleV=0.15, levels=3, branches=(18, 14, 6, 0), length=(1.0, 0.35, 0.5, 0.4),
                  baseSize=0.45, curveRes=(4, 4, 3, 1), downAngle=(90, 55, 45, 45), downAngleV=(0, -20, 10, 10),
                  curve=(0, -20, -30, 0), curveV=(15, 40, 50, 0), leaves=22, leafScale=0.1, leafScaleX=0.55,
                  leafShape="hex", leafDownAngle=40),
    "sansevieria": dict(scale=0.08, levels=2, branches=(0, 14, 0, 0), length=(1.0, 8.0, 0.5, 0.4), baseSize=0.2,
                        curveRes=(2, 5, 3, 1), downAngle=(90, 12, 45, 45), downAngleV=(0, 8, 10, 10),
                        curve=(0, 8, 0, 0), curveV=(0, 10, 0, 0), ratio=0.08, showLeaves=False),
    "palmera": dict(scale=1.2, scaleV=0.15, levels=1, branches=(0, 0, 0, 0), length=(1.0, 0.75, 0.5, 0.4),
                    baseSize=0.86, shape="3", curveRes=(5, 8, 3, 1), downAngle=(90, 45, 45, 45),
                    downAngleV=(0, 25, 10, 10), curve=(0, -80, 0, 0), curveV=(10, 20, 0, 0), ratio=0.075,
                    showLeaves=False),
}
NOMBRES_PLANTA = ("roseta", "ficus", "sansevieria", "palmera")


def hojas_organicas(bh, ob, desplaza, mi, eje=None, caida=0.25, filas=6):
    """Cambia cada hoja plana (un poligono) de Sapling o Ivy Gen por una hoja curva de `hoja`: misma posicion,
    largo y ancho, con nervio central y caida hacia la punta. La base es el extremo mas cercano al eje del tallo
    (eje = (x, y)) o, sin eje, el mas cercano al centro de la planta."""
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    me.transform(ob.matrix_world)
    me.transform(Matrix.Translation(desplaza))
    vs = [v.co.copy() for v in me.vertices]
    if eje is None and vs:
        cen = sum(vs, Vector()) / len(vs)
        eje = (cen.x, cen.y)
    for p in me.polygons:
        pts = [vs[i] for i in p.vertices]
        a, b, L = None, None, 0.0
        for i in range(len(pts)):
            for j in range(i + 1, len(pts)):
                l = (pts[i] - pts[j]).length
                if l > L:
                    a, b, L = pts[i], pts[j], l
        if L < 1e-4:
            continue
        da = math.hypot(a.x - eje[0], a.y - eje[1])
        db = math.hypot(b.x - eje[0], b.y - eje[1])
        if db < da:
            a, b = b, a
        ancho = max(p.area / L * 1.3, L * 0.12)
        hoja(bh, a, b - a, L * 1.05, ancho, L * caida, mi, filas)
    bpy.data.meshes.remove(me)


def _remuestrear(pts, n):
    """n+1 puntos repartidos a lo largo de la polilinea pts."""
    L = [0.0]
    for i in range(1, len(pts)):
        L.append(L[-1] + (pts[i] - pts[i - 1]).length)
    out = []
    for k in range(n + 1):
        t = L[-1] * k / n
        i = 1
        while i < len(pts) - 1 and L[i] < t:
            i += 1
        seg = max(L[i] - L[i - 1], 1e-9)
        out.append(pts[i - 1].lerp(pts[i], min(1.0, (t - L[i - 1]) / seg)))
    return out, L[-1]


def hoja_espada(bm, pts, ancho, mi, giro=0.0, filas=14):
    """Hoja larga de sansevieria siguiendo la polilinea pts: ancha casi hasta arriba, punta afilada, canal en el
    centro y un leve giro sobre si misma."""
    P, _ = _remuestrear(pts, filas)
    fil = []
    for k, p in enumerate(P):
        s = k / filas
        t = (P[min(k + 1, filas)] - P[max(k - 1, 0)]).normalized()
        lat = t.cross(Z)
        lat = lat.normalized() if lat.length > 1e-4 else Vector((1, 0, 0))
        lat = Matrix.Rotation(giro * s, 3, t) @ lat
        nrm = lat.cross(t).normalized()
        w = ancho * (0.55 + 0.45 * math.sin(math.pi * min(1.0, s / 0.35) / 2)) * (1.0 if s < 0.7 else max(0.0, (1 - s) / 0.3))
        fil.append((bm.verts.new(p - lat * w / 2 + nrm * w * 0.15), bm.verts.new(p - nrm * w * 0.05),
                    bm.verts.new(p + lat * w / 2 + nrm * w * 0.15)))
    for k in range(filas):
        for j in range(2):
            f = bm.faces.new((fil[k][j], fil[k][j + 1], fil[k + 1][j + 1], fil[k + 1][j]))
            f.material_index = mi
            f.smooth = True


def fronda(bh, pts, mi, rnd):
    """Fronda de palmera sobre el raquis pts: foliolos a los dos lados, largos en medio, cortos en la base y la
    punta, abiertos hacia delante y caidos."""
    P, L = _remuestrear(pts, 40)
    for k in range(5, 40, 2):
        s = k / 40
        p = P[k]
        t = (P[k + 1] - P[k - 1]).normalized()
        lat = t.cross(Z)
        lat = lat.normalized() if lat.length > 1e-4 else Vector((1, 0, 0))
        largo = L * (0.08 + 0.32 * math.sin(math.pi * min(1.0, s * 1.1)))
        for lado in (-1, 1):
            d = lat * lado * 0.8 + t * 0.55 - Z * (0.25 + 0.2 * rnd.random())
            hoja(bh, p, d, largo, 0.022, largo * 0.35, mi, 4)


def curvas_sapling(objs, d):
    """Polilineas de las ramas (objeto CURVES de Sapling), movidas por d; la 0 es el tronco."""
    out = []
    for o in objs:
        if o.type == "CURVES":
            for c in o.data.curves:
                out.append([o.matrix_world @ p.position + d for p in c.points])
    return out


def planta_sapling(bh, bt, c, z, semilla=0, tipo="ficus"):
    """Planta de maceta generada con Sapling Tree Gen segun SAPLING[tipo]."""
    bpy.context.scene.cursor.location = (0.0, 0.0, 0.0)   # Sapling crea el arbol en el cursor
    antes = set(bpy.data.objects)
    bpy.ops.curve.tree_add(seed=semilla, **{**SAPLING_BASE, **SAPLING[tipo]})
    nuevos = [o for o in bpy.data.objects if o not in antes]
    d = Vector((c[0], c[1], z - 0.02))
    if tipo in ("sansevieria", "palmera"):              # hojas propias sobre las ramas de Sapling
        rnd = random.Random(semilla)
        todas = curvas_sapling(nuevos, d)
        ramas = todas[1:]
        if tipo == "palmera":                          # frondas arqueadas desde la punta del tronco
            top = todas[0][-1]
            ramas = []
            for k in range(13):
                ang = 2 * math.pi * k / 13 + rnd.uniform(-0.2, 0.2)
                el, L = rnd.uniform(0.35, 1.0), rnd.uniform(0.7, 0.95)
                u = Vector((math.cos(ang), math.sin(ang), 0.0))
                ramas.append([top + u * (L * t * math.cos(el)) + Z * (L * t * math.sin(el) - 0.85 * L * t * t)
                              for t in [i / 12 for i in range(13)]])
        for k, r in enumerate(ramas):
            if len(r) < 2:
                continue
            if tipo == "sansevieria":
                hoja_espada(bh, r, rnd.uniform(0.05, 0.075), k % 2, giro=rnd.uniform(-0.8, 0.8))
            else:
                fronda(bh, r, k % 2, rnd)
                tubo_camino(bt, r, lambda s: 0.0055 * (1 - s) ** 1.5 + 0.0008, False, 6, 0, 0)   # raquis que se afina hacia la punta
        if tipo == "palmera":                          # tronco propio: grueso en la base, mas fino arriba
            tr, _ = _remuestrear([todas[0][0] - Z * 0.03] + todas[0], 132)   # denso para que se vean los anillos
            tubo_camino(bt, tr, lambda s: (0.05 - 0.022 * s + 0.012 * max(0.0, 0.1 - s) / 0.1)
                        + 0.0045 * max(0.0, math.cos(2 * math.pi * s * 22)) ** 6 * (s > 0.06),   # anillos de corteza
                        False, 14, 0, 0)
        _borrar(nuevos)
        return
    for o in nuevos:
        if o.type == "MESH" and o.name.startswith("tree"):
            _malla_a_bm(bt, o, d)
        elif o.type == "MESH":
            hojas_organicas(bh, o, d, semilla % 2, eje=c, caida=0.3 if tipo != "sansevieria" else 0.05)
    _borrar(nuevos)


def hiedra(bh, bt, apoyo, inicio, semilla):
    """Hiedra de Ivy Gen que nace en `inicio` (local) y cuelga por la superficie del objeto `apoyo`."""
    for o in bpy.context.selected_objects:
        o.select_set(False)
    bpy.context.view_layer.objects.active = apoyo
    apoyo.select_set(True)
    bpy.context.scene.cursor.location = ORIGEN + Vector(inicio)
    p = bpy.context.window_manager.ivy_gen_props
    p.randomSeed, p.maxIvyLength, p.ivySize, p.ivyLeafSize, p.ivyBranchSize = semilla, 0.9, 0.01, 0.035, 0.002
    p.gravityWeight, p.maxTime, p.growLeaves = 2.0, 0, True
    antes = set(bpy.data.objects)
    win = bpy.context.window_manager.windows[0]
    area = next(a for a in win.screen.areas if a.type == "VIEW_3D")
    reg = next(r for r in area.regions if r.type == "WINDOW")
    with bpy.context.temp_override(window=win, area=area, region=reg, active_object=apoyo, object=apoyo):
        bpy.ops.curve.ivy_gen(updateIvy=True, defaultIvy=False)
    nuevos = [o for o in bpy.data.objects if o not in antes]
    for o in nuevos:
        if o.type == "CURVE":
            _malla_a_bm(bt, o, -ORIGEN)
        elif o.type == "MESH":
            hojas_organicas(bh, o, -ORIGEN, 1, caida=0.15, filas=4)
    _borrar(nuevos)
    apoyo.select_set(False)
    bpy.context.scene.cursor.location = (0.0, 0.0, 0.0)


def plantas(sitios):
    """Cada sitio lleva una maceta hueca (cuadrada, alta redonda o cuenco bajo) con la tierra hundida e irregular
    y una de las cuatro plantas, alternando para que no se repitan seguidas."""
    bmac, bcer, bpie, bti, bh, bt = (bmesh.new() for _ in range(6))
    con_hiedra = []
    random.seed(11)
    for n, (px, py) in enumerate(sitios):
        tipo = TIPOS_MACETA[(n + n // 4) % 3]
        if tipo == "cuadrada":
            z_top, z_s = 0.62, 0.48
            vaso(bmac, rect_redondo(px - 0.38, px + 0.38, py - 0.38, py + 0.38, 0.14), rect_redondo(px - 0.4, px + 0.4, py - 0.4, py + 0.4, 0.15),
                 rect_redondo(px - 0.33, px + 0.33, py - 0.33, py + 0.33, 0.1), z_top, z_s - 0.05)
            dentro = rect_redondo(px - 0.33, px + 0.33, py - 0.33, py + 0.33, 0.1)
        elif tipo == "alta":
            z_top, z_s = 0.72, 0.6
            vaso(bcer, contorno_circ(px, py, 0.24), contorno_circ(px, py, 0.34), contorno_circ(px, py, 0.3), z_top, z_s - 0.05)
            disco(bpie, (px, py), 0.26, 0.0, 0.03, 32)
            dentro = contorno_circ(px, py, 0.3)
        else:
            z_top, z_s = 0.42, 0.34
            vaso(bcer, contorno_circ(px, py, 0.22), contorno_circ(px, py, 0.4), contorno_circ(px, py, 0.36), z_top, z_s - 0.05)
            dentro = contorno_circ(px, py, 0.36)
        tierra(bti, dentro, z_s)
        planta_sapling(bh, bt, (px, py), z_s, n, NOMBRES_PLANTA[n % 4])   # todas salen de Sapling Tree Gen
        if tipo == "cuadrada":
            con_hiedra.append((px, py, n))
        choque("maceta_%d_%d" % (round(px * 10), round(py * 10)), (px - 0.4, py - 0.4, 0), (px + 0.4, py + 0.4, z_top))
    om = pieza("macetas", bmac, MT["mueble"], bisel=0.015, seg=2)
    for (px, py, n) in con_hiedra:                       # hiedra de Ivy Gen colgando por un canto de cada maceta cuadrada
        hiedra(bh, bt, om, (px + 0.35, py - 0.2, 0.62), n + 1)
    pieza("macetas_ceramica", bcer, mat("ceramica_terracota", (0.62, 0.32, 0.2), 0.6), bisel=0.01, seg=2)
    pieza("macetas_pie", bpie, MT["metal"], bisel=0.004, seg=1)
    pieza("macetas_tierra", bti, mat("tierra_jardin", (0.16, 0.1, 0.06), 0.95))
    pieza("plantas", bh, [mat("hoja_verde", (0.12, 0.36, 0.12), 0.55), mat("hoja_verde_clara", (0.3, 0.52, 0.18), 0.55),
                          mat("hoja_variegada", (0.35, 0.45, 0.12), 0.5)])
    pieza("plantas_tallos", bt, mat("tallo_planta", (0.28, 0.22, 0.12), 0.8))


def desplazar(antes, d):
    """Lleva a d los objetos de COL y de choques creados desde `antes`."""
    for o in (set(COL.objects) | set(bpy.data.collections["choques"].objects)) - antes:
        if o.parent is not None:
            continue
        if o.type == "MESH":
            o.data.transform(Matrix.Translation(d))
        else:
            o.location += d


def aro_cuero(bm, c, r, z, grueso):
    """Rollo de cuero (toro) de radio r alrededor del punto c, a la altura z."""
    tubo_camino(bm, [Vector((c[0] + r * math.cos(2 * math.pi * k / 48), c[1] + r * math.sin(2 * math.pi * k / 48), z))
                     for k in range(48)], grueso, True, 12, 0, 0)


def pilares():
    """Pilares acolchados de cabo a rabo: pie de cojin, cinco cojines redondos apilados separados por rollos de cuero
    y capitel acolchado contra el techo. El nucleo de acero queda dentro y no se ve."""
    bn, bc, bv = bmesh.new(), bmesh.new(), bmesh.new()
    for (x, y) in PILARES:
        disco(bn, (x, y), 0.45, 0.0, ALTO, 40)
        disco(bc, (x, y), 0.8, 0.0, 0.24, 48)                       # pie
        aro_cuero(bv, (x, y), 0.74, 0.26, 0.05)
        n, z0, z1 = 5, 0.31, ALTO - 0.45
        h = (z1 - z0) / n
        for k in range(n):
            disco(bc, (x, y), 0.68, z0 + k * h + 0.03, z0 + (k + 1) * h - 0.03, 48)
            if k:
                aro_cuero(bv, (x, y), 0.66, z0 + k * h, 0.045)
        aro_cuero(bv, (x, y), 0.74, z1 + 0.02, 0.05)
        disco(bc, (x, y), 0.82, z1 + 0.07, ALTO, 48)                # capitel
        choque("pilar_%d_%d" % (int(x), int(y)), (x - 0.82, y - 0.82, 0), (x + 0.82, y + 0.82, ALTO))
    pieza("pilares_nucleo", bn, MT["estructura"], bisel=0.01, seg=2)
    pieza("pilares_cojines", bc, MT["cojin"], bisel=0.1, seg=5)
    pieza("pilares_vivos", bv, M_("vivo_cuero"))


def girar_nuevos(antes, W):
    """Aplica W (en coordenadas de la sala) a los objetos de COL y de choques creados desde `antes`."""
    Wm = Matrix.Translation(ORIGEN) @ W @ Matrix.Translation(-ORIGEN)
    for o in (set(COL.objects) | set(bpy.data.collections["choques"].objects)) - antes:
        if o.parent is not None:
            continue
        if o.type == "MESH":
            o.data.transform(o.matrix_world.inverted() @ Wm @ o.matrix_world)
        else:
            o.matrix_world = Wm @ o.matrix_world


def boca_lado(lado, yc):
    """Boca de pasillo, con su tramo de pasillo fuera, en el muro de babor o de estribor centrada en y = yc. Se arma
    como la del muro de y = 0 (con el muro de largo Y1 - Y0) y se gira 90 grados a su sitio."""
    global X0, X1, PREFIJO
    x0, x1, pre = X0, X1, PREFIJO
    if lado == "estribor":
        X0, X1 = Y0 - yc + G, Y1 - yc - G
        W = Matrix.Translation((x1, yc, 0)) @ Matrix.Rotation(math.pi / 2, 4, "Z")
    else:
        X0, X1 = yc - Y1 + G, yc - Y0 - G
        W = Matrix.Translation((x0, yc, 0)) @ Matrix.Rotation(-math.pi / 2, 4, "Z")
    PREFIJO = pre + lado + "_"
    antes = set(COL.objects) | set(bpy.data.collections["choques"].objects)
    muro_boca()
    pasillo_fuera()
    girar_nuevos(antes, W)
    X0, X1, PREFIJO = x0, x1, pre


def carcasa_cuatro_bocas(xf, yl, excl_fondo, excl_boca):
    """Carcasa de la cafeteria con cuatro bocas de pasillo: y = 0 en x = 0, fondo en x = xf y los dos costados en
    y = yl. La cornisa sube por encima de los aros (4,4 m) y rodea la sala entera."""
    global Z_CORNISA
    Z_CORNISA = 4.4
    muros([], (X0 - G, X1 + G, Y0 - G, Y1 + G), MT["suelo"], MT["techo"])
    muro_boca()
    pasillo_fuera()
    muro_boca(xf)
    pasillo_fuera(xf)
    for lado in ("babor", "estribor"):
        boca_lado(lado, yl)
    fz = semiancho_aro()
    cojines([
        ((X0, Y0), X, Y, X1 - X0, list(excl_boca), (-X0, fz)),
        ((X1, Y0), Y, -X, Y1 - Y0, [], (yl - Y0, fz)),
        ((X0, Y0), Y, X, Y1 - Y0, [], (yl - Y0, fz)),
        ((X0, Y1), X, -Y, X1 - X0, list(excl_fondo), (xf - X0, fz)),
    ], MT["cojin"], filas=FILAS)
    cornisa([(X0, X1, Y0, Y1)], MT["mueble"])
    pared_alta(xf, yl, excl_fondo, excl_boca)
    Z_CORNISA = 3.30
    techo_acolchado()


def pared_alta(xf, yl, excl_fondo, excl_boca):
    """Cojines del resto de la pared: una fila por encima de los aros de las bocas (que se aparta de ellas), otra
    hasta la cornisa y dos entre la cornisa y el techo."""
    global PREFIJO
    pre = PREFIJO
    h = 2.3                                        # semiancho que se deja libre sobre cada boca
    caras = [
        ((X0, Y0), X, Y, X1 - X0, list(excl_boca) + [(-X0 - h, -X0 + h)]),
        ((X1, Y0), Y, -X, Y1 - Y0, [(yl - Y0 - h, yl - Y0 + h)]),
        ((X0, Y0), Y, X, Y1 - Y0, [(yl - Y0 - h, yl - Y0 + h)]),
        ((X0, Y1), X, -Y, X1 - X0, list(excl_fondo) + [(xf - X0 - h, xf - X0 + h)]),
    ]
    PREFIJO = pre + "alto_"
    cojines(caras, MT["cojin"], filas=((3.10, 3.70),))
    PREFIJO = pre + "alto2_"
    cojines([c[:4] + ([],) for c in caras], MT["cojin"], filas=((3.70, 4.36), (4.56, 5.25), (5.25, ALTO - 0.12)))
    for p in ("alto_", "alto2_"):
        z = bpy.data.objects.get(pre + p + "zocalos")
        if z:
            bpy.data.objects.remove(z)
    PREFIJO = pre


def techo_acolchado():
    """Techo de cojines de 2,5 m (con 3 cm de junta), en rejilla centrada en los pilares: la losa de cada pilar se
    deja fuera porque la ocupa su capitel. Los bordes junto a los muros son tiras de 1,25 m."""
    bc = bmesh.new()
    cortes = lambda a, b: [a] + [a + 1.25 + 2.5 * k for k in range(int(round((b - a - 2.5) / 2.5)) + 1)] + [b]
    xs, ys = cortes(X0, X1), cortes(Y0, Y1)
    for x0, x1 in zip(xs, xs[1:]):
        for y0, y1 in zip(ys, ys[1:]):
            if any(x0 < px < x1 and y0 < py < y1 for (px, py) in PILARES):
                continue
            losa(bc, x0 + 0.015, x1 - 0.015, y0 + 0.015, y1 - 0.015, ALTO - 0.12, ALTO, 0.06)
    pieza("techo_cojines", bc, MT["cojin"], bisel=0.03, seg=3)


def redes_cuerda(tramos, postes, zt):
    """Redes de cuerda horizontales (paralelas al suelo y al techo) a 3,0 m, la altura de la barra de arriba de los
    pasamanos, por toda la sala menos la zona de los quioscos (y > 46,8, donde cuelgan las lamparas). Los bordes que
    dan a una barra se atan a ella; los demas (junto a los muros y delante de los quioscos) y el interior de los panos
    grandes cuelgan del techo con tirantes de cuerda. Alrededor de los pilares, la red se abre con su relinga."""
    br, bat, bpl = bmesh.new(), bmesh.new(), bmesh.new()
    rc, rb, rp = 0.006, 0.035, 0.04                    # radio de la cuerda, de las barras y de los postes
    z = 3.0
    d = rp + rc + 0.004                                # de la barra a la relinga (libra los postes)
    paso = 0.25
    YQ = 46.8                                          # fin de la red delante de los quioscos
    XM = 24.6                                          # borde junto a los muros de babor y estribor

    def huecos(a, b, centros):
        out, c0 = [], a
        for c in sorted(centros):
            if a < c < b:
                if c - 0.95 - c0 > 0.3:
                    out.append((c0, c - 0.95))
                c0 = c + 0.95
        if b - c0 > 0.3:
            out.append((c0, b))
        return out

    # (x0, x1, y0, y1, bordes {lado: 'barra' | 'techo'}, agujeros [(x0, x1, y0, y1)])
    panos = []
    for y0, y1 in huecos(0.6, 48.6, [py for (px, py) in PILARES if abs(px) < 1.5]):
        panos.append((-1.5 + d, 1.5 - d, y0, y1, {"x0": "barra", "x1": "barra"}, []))
    for sg in (-1, 1):
        for a, b in huecos(1.5 + d, 24.4, [abs(px) for (px, py) in PILARES if abs(py - 25.0) < 0.1 and px * sg > 0]):
            x0, x1 = sorted((sg * a, sg * b))
            panos.append((x0, x1, 24.0 + d, 26.0 - d, {"y0": "barra", "y1": "barra"}, []))
        # cuadrantes: de la barra del pasillo central al muro, a cada lado del transversal
        xa, xb = sorted((sg * (1.5 + d), sg * XM))
        lado_barra, lado_muro = ("x0", "x1") if sg > 0 else ("x1", "x0")
        for y0, y1, bt, bb in ((0.6, 24.0 - d, "y0", "y1"), (26.0 + d, YQ, "y1", "y0")):
            ag = [(px - 0.95, px + 0.95, py - 0.95, py + 0.95) for (px, py) in PILARES
                  if xa < px < xb and y0 < py < y1]
            panos.append((xa, xb, y0, y1, {lado_barra: "barra", lado_muro: "techo", bt: "techo", bb: "barra"}, ag))

    tirantes = []

    def anclaje(x, y):
        """Tirante de cuerda de la red al techo, con placa de anclaje y lazo en la red."""
        tirantes.append((round(x, 4), round(y, 4)))
        tubo(br, (x, y, z), (x, y, zt - 0.012), rc, 6)
        disco(bpl, (x, y), 0.045, zt - 0.012, zt, 16)
        tubo_camino(bat, [Vector((x + 0.014 * math.cos(2 * math.pi * q / 8), y + 0.014 * math.sin(2 * math.pi * q / 8), z + 0.012))
                          for q in range(8)], rc * 0.7, True, 5, 0, 0)

    def recorte(p, q, ag):
        """Trozos del segmento p-q (en el plano) que quedan fuera de los agujeros."""
        tramos_ = [(0.0, 1.0)]
        for (ax0, ax1, ay0, ay1) in ag:
            t0, t1 = 0.0, 1.0
            dx, dy = q[0] - p[0], q[1] - p[1]
            ok = True
            for pp, qq in ((-dx, p[0] - ax0), (dx, ax1 - p[0]), (-dy, p[1] - ay0), (dy, ay1 - p[1])):
                if abs(pp) < 1e-12:
                    if qq < 0:
                        ok = False
                        break
                else:
                    t = qq / pp
                    if pp < 0:
                        t0 = max(t0, t)
                    else:
                        t1 = min(t1, t)
            if not ok or t0 >= t1:
                continue
            nuevo = []
            for a, b in tramos_:
                if t1 <= a or t0 >= b:
                    nuevo.append((a, b))
                else:
                    if t0 > a:
                        nuevo.append((a, t0))
                    if t1 < b:
                        nuevo.append((t1, b))
            tramos_ = nuevo
        return [((p[0] + (q[0] - p[0]) * a, p[1] + (q[1] - p[1]) * a), (p[0] + (q[0] - p[0]) * b, p[1] + (q[1] - p[1]) * b))
                for a, b in tramos_ if b - a > 1e-4]

    for x0, x1, y0, y1, bordes, ag in panos:
        tubo_camino(br, [Vector((x0, y0, z)), Vector((x1, y0, z)), Vector((x1, y1, z)), Vector((x0, y1, z))], rc, True, 6, 0, 0)
        for (ax0, ax1, ay0, ay1) in ag:                # relinga alrededor de cada pilar
            tubo_camino(br, [Vector((ax0, ay0, z)), Vector((ax1, ay0, z)), Vector((ax1, ay1, z)), Vector((ax0, ay1, z))], rc, True, 6, 0, 0)
        W, H = x1 - x0, y1 - y0
        n = int((W + H) / paso) + 1
        for k in range(1, n):
            c = k * paso
            for sgd in (1, -1):
                pts = []
                for v in (0.0, H):
                    u = (c - v) if sgd > 0 else (c - H + v)
                    if 0.0 <= u <= W:
                        pts.append((u, v))
                for u in (0.0, W):
                    v = (c - u) if sgd > 0 else (u - c + H)
                    if 0.0 < v < H:
                        pts.append((u, v))
                if len(pts) >= 2:
                    p = (x0 + pts[0][0], y0 + pts[0][1])
                    q = (x0 + pts[1][0], y0 + pts[1][1])
                    for a, b in recorte(p, q, ag):
                        if math.hypot(b[0] - a[0], b[1] - a[1]) > 0.03:
                            tubo(br, (a[0], a[1], z), (b[0], b[1], z), rc * 0.8, 6)
        R = d / 2 + rb + rc + 0.002
        for lado, tipo in bordes.items():
            eje_x = lado in ("x0", "x1")                # el borde corre a lo largo de y
            fijo = {"x0": x0, "x1": x1, "y0": y0, "y1": y1}[lado]
            fuera = -1 if lado in ("x0", "y0") else 1
            a, b = (y0, y1) if eje_x else (x0, x1)
            if tipo == "techo":
                m = max(1, round((b - a) / 1.5))
                for k in range(m + 1):
                    t = a + (b - a) * k / m
                    anclaje(fijo, t) if eje_x else anclaje(t, fijo)
                continue
            bar = fijo + fuera * d
            m = max(1, int((b - a) / 0.45))
            for k in range(m + 1):
                t = a + (b - a) * k / m
                bx, by = (bar, t) if eje_x else (t, bar)
                if any(math.hypot(bx - px, by - py) < 0.09 for (px, py) in postes):
                    continue                           # ahi pasa un poste
                if not eje_x and abs(bx) > 24.4:
                    continue                           # la barra transversal acaba en 24,4
                cm = (fijo + bar) / 2
                pts = [Vector((cm + R * math.cos(2 * math.pi * q / 10), t, z + R * math.sin(2 * math.pi * q / 10))) if eje_x else
                       Vector((t, cm + R * math.cos(2 * math.pi * q / 10), z + R * math.sin(2 * math.pi * q / 10))) for q in range(10)]
                tubo_camino(bat, pts, rc * 0.8, True, 5, 0, 0)
        # tirantes en el interior de los panos grandes, cada 4,5 m, en un nudo de la malla
        if W > 4.0 and H > 4.0:
            for i in range(1, int(W / 4.5) + 1):
                for j in range(1, int(H / 4.5) + 1):
                    us, vs = W * i / (int(W / 4.5) + 1), H * j / (int(H / 4.5) + 1)
                    k1, k2 = round((us + vs) / paso), round((us - vs + H) / paso)
                    u, v = (k1 + k2) * paso / 2 - H / 2, (k1 - k2) * paso / 2 + H / 2
                    x, y = x0 + u, y0 + v
                    if any(ax0 - 0.6 < x < ax1 + 0.6 and ay0 - 0.6 < y < ay1 + 0.6 for (ax0, ax1, ay0, ay1) in ag):
                        continue
                    anclaje(x, y)
    cuerda = mat("cuerda", (0.72, 0.6, 0.42), 0.9)
    o = pieza("redes_cuerda", br, cuerda)
    pieza("redes_ataduras", bat, cuerda)
    pieza("redes_anclajes", bpl, M_("metal_calido"), bisel=0.004, seg=1)
    # datos para que el juego simule las redes como cuerdas que se deforman al chocar un jugador (movimiento por
    # impactos en la nave): cada pano con su rectangulo, bordes, agujeros y tirantes, en coordenadas de la sala.
    # Las cifras fisicas son iniciales, para probar y ajustar.
    import json
    datos = {
        "z": z, "paso": paso, "radio_cuerda": rc,
        "fisica": {"masa_kg_m": 0.03, "rigidez_N_m": 4000.0, "amortiguacion": 0.08, "estiramiento_max": 0.15},
        "panos": [{"x0": round(x0, 4), "x1": round(x1, 4), "y0": round(y0, 4), "y1": round(y1, 4),
                   "bordes": b_, "agujeros": [[round(v, 4) for v in a_] for a_ in ag_]}
                  for (x0, x1, y0, y1, b_, ag_) in panos],
        "tirantes": tirantes, "z_techo": zt,
    }
    ruta = bpy.path.abspath("//cafeteria_redes.json")
    with open(ruta, "w", encoding="utf-8", newline="\n") as f:
        json.dump(datos, f, ensure_ascii=False, indent=1)
    o["deformable"] = 1
    o["datos_red"] = "cafeteria_redes.json"


def pasamanos():
    """Pasamanos para ir a las salidas si falla la gravedad: postes del suelo al techo cada 3 m con dos barras
    de goma por encima de la cabeza (a 2,2 y 3,0 m, para pasar por debajo). Bajan por el pasillo central (x = +-1,5) de la entrada al fondo y cruzan por
    el pasillo transversal (y = 24 y 26) hacia las bocas de babor y estribor."""
    bp, bb, bf = bmesh.new(), bmesh.new(), bmesh.new()
    zt = ALTO - 0.12                                   # cara de abajo de los cojines del techo
    tramos = [((sx, 0.6), (sx, 48.6)) for sx in (-1.5, 1.5)]
    tramos += [((sg * 1.5, y), (sg * 24.4, y)) for sg in (-1, 1) for y in (24.0, 26.0)]
    postes = set()
    for (x0, y0), (x1, y1) in tramos:
        for z in (2.2, 3.0):
            tubo(bb, (x0, y0, z), (x1, y1, z), 0.035, 16)
            for p in ((x0, y0), (x1, y1)):              # remate redondo en las puntas
                bmesh.ops.create_uvsphere(bb, u_segments=16, v_segments=8, radius=0.035, matrix=Matrix.Translation((p[0], p[1], z)))
        L = math.hypot(x1 - x0, y1 - y0)
        n = max(1, round(L / 3.0))
        for k in range(n + 1):
            p = (round(x0 + (x1 - x0) * k / n, 3), round(y0 + (y1 - y0) * k / n, 3))
            if any(math.hypot(p[0] - px, p[1] - py) < 1.3 for (px, py) in PILARES):
                continue
            if any(math.hypot(p[0] - q[0], p[1] - q[1]) < 0.5 for q in postes):
                continue
            postes.add(p)
    for (x, y) in postes:
        disco(bp, (x, y), 0.04, 0.0, zt, 16)
        disco(bf, (x, y), 0.09, 0.0, 0.03, 24)
        disco(bf, (x, y), 0.09, zt - 0.03, zt, 24)
        choque("pasamanos_%d_%d" % (round(x * 10), round(y * 10)), (x - 0.09, y - 0.09, 0), (x + 0.09, y + 0.09, zt))
    for (x0, y0), (x1, y1) in tramos:
        choque("pasamanos_barra_%d_%d" % (round(x0 * 10), round(y0 * 10)), (min(x0, x1) - 0.04, min(y0, y1) - 0.04, 2.16), (max(x0, x1) + 0.04, max(y0, y1) + 0.04, 3.04))
    redes_cuerda(tramos, postes, zt)
    pieza("pasamanos_postes", bp, M_("goma_calida"), bisel=0.004, seg=1)
    pieza("pasamanos_bridas", bf, M_("metal_calido"), bisel=0.008, seg=2)
    pieza("pasamanos_barras", bb, M_("goma_calida"))


def main_cafeteria():
    global X0, X1, Y0, Y1, ALTO, PREFIJO, MESAS, ox
    X0, X1, Y0, Y1, ALTO = -25.0, 25.0, 0.0, 50.0, 6.0
    modulo("cafeteria", "caf_", 290.0)
    # cojines: fuera detras de cada barra trasera y junto a las jardineras de las esquinas de la entrada
    fondo = [h for ox in KIOSCOS for h in huecos_fondo(ox)]
    carcasa_cuatro_bocas(BOCA_FONDO, 25.0, fondo, [(0.0, 1.0), (49.0, 50.0)])
    # luz: rejilla de paneles en el techo, sin sombras (Eevee se queda sin sitio para tantas)
    for i in range(5):
        for j in range(5):
            o = luz_area("luz_%d_%d" % (i, j), (-20 + 10 * i, 5 + 10 * j), 6.0, 6.0, 900, (1.0, 0.87, 0.72))
            o.data.use_shadow = False
            o.location.z = ALTO - 0.2                   # bajo los cojines del techo
    for i in range(5):                            # luz hacia arriba para el techo y lo alto de los muros
        for j in range(5):
            o = luz_area("luz_techo_%d_%d" % (i, j), (-20 + 10 * i, 5 + 10 * j), 10.0, 10.0, 650, (1.0, 0.85, 0.68), z=ALTO - 1.4)
            o.rotation_euler = (math.pi, 0, 0)
            o.data.use_shadow = False
    # cuatro quioscos contra el fondo: cada uno es la barra con su cafetera, menus y lamparas
    for n, ox in enumerate(KIOSCOS):
        PREFIJO = "caf_k%d_" % n
        antes = set(COL.objects) | set(bpy.data.collections["choques"].objects)
        Y1 = 7.0
        barra()
        menus_y_lamparas()
        Y1 = 50.0
        desplazar(antes, Vector((ox, 43.0, 0.0)))
    PREFIJO = "caf_"
    pilares()
    # mesas en rejilla, dejando libres el pasillo central, los pilares y la zona de los quioscos
    MESAS = []
    for i in range(13):
        x = -21.0 + 3.5 * i
        if abs(x) < 2.5:
            continue
        for j in range(11):
            y = 4.0 + 3.5 * j
            if any(abs(x - px) < 1.9 and abs(y - py) < 1.9 for (px, py) in PILARES):
                continue
            if abs(y - 25.0) < 2.0:                              # pasillo transversal hacia las bocas de babor y estribor
                continue
            MESAS.append((x, y))
    mesas()
    plantas([(-3.45, 0.55), (3.45, 0.55)] + [(s * 2.2, 3.0 + 6.0 * k) for s in (-1, 1) for k in range(1, 7)]
            + [(ox + 3.7, 47.0) for ox in KIOSCOS[:-1] if abs(ox + 3.7 - BOCA_FONDO) > 3.0
               and not (ox - 4.45 < BOCA_FONDO + 2.55 and ox - 3.3 > BOCA_FONDO - 2.55)])
    pasamanos()
    camara_sala(18.0, 2.0, 35)
    c = bpy.data.objects[PREFIJO + "camara"]
    c.location.z = 4.0
    c.rotation_euler.x = math.radians(78)


main_cafeteria()
_A = bpy.path.abspath("//cafeteria_anim.py")          # animaciones de las maquinas sobre los objetos ya hechos
exec(compile(open(_A, encoding="utf-8").read(), _A, "exec"))
main_anim(KIOSCOS)
