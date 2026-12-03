# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Zona de elevadores (coleccion `elevadores`, x = 400): vestibulo de 14 x 9 m con el techo a 3,6 m y cuatro
elevadores en el muro del fondo, que llevan del centro de la nave (eje) al anillo.

Usa la carcasa de las salas del hospital (carga `hospital.py` con `SOLO_HOSPITAL`): boca de pasillo en el muro de
y = 0 con su tramo de pasillo, muros acolchados, cornisa de luz y cajas de choque.

- Cuatro elevadores en x = -4,8, -1,6, 1,6 y 4,8 (`ELEVADORES`). Cada uno tiene: puertas de rellano de dos hojas
  que se abren desde el centro (`desliza`), marco de acero con canto de goma, pantalla de piso encima
  (`elevador_N`) con flechas de subida y bajada, y botonera de llamada con piloto `estado`.
- Detras, el hueco: muros oscuros, guias de acero en T y foso; dentro, la cabina (vacio `elevador_N` con
  `elevador`, `destinos` y `parada`; sus piezas cuelgan de el para que el juego la mueva entera). La cabina es
  acolchada, con pasamanos de goma en tres lados, suelo de goma estriada, panel de luz en el techo, botonera
  con los destinos y pantalla interior.
- En el centro del vestibulo, un banco redondo acolchado alrededor de una columna con la pantalla de destinos
  (`elevadores_destinos`) a los dos lados.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

SOLO_HOSPITAL = True
_H = bpy.path.abspath("//hospital.py")
exec(compile(open(_H, encoding="utf-8").read(), _H, "exec"))

ELEVADORES = (-4.8, -1.6, 1.6, 4.8)               # x del centro de cada elevador
DESTINOS = ("Eje", "Anillo")
AP = 0.7                                         # semiancho del vano de la puerta
HP = 2.4                                         # alto del vano
FONDO_CAB = 1.8                                  # fondo interior de la cabina
SEMI_CAB = 0.95                                  # semiancho interior de la cabina
SEMI_HUECO = 1.4                                 # semiancho interior del hueco
Z_CAB = 2.7                                      # alto interior de la cabina


def texto(bm, cadena, x, y, z, alto, giro=False):
    """Letras planas en el plano xz, de cara a -y (con giro, de cara a +y), con la esquina inferior izquierda en (x, z)."""
    cu = bpy.data.curves.new("tmp_texto", "FONT")
    cu.body, cu.size = cadena, alto
    ob = bpy.data.objects.new("tmp_texto", cu)
    me = bpy.data.meshes.new_from_object(ob)
    t = bmesh.new()
    t.from_mesh(me)
    for v in t.verts:
        v.co = Vector((x - v.co.x, y, z + v.co.y)) if giro else Vector((x + v.co.x, y, z + v.co.y))
    m = bpy.data.meshes.new("tmp_texto_m")
    t.to_mesh(m)
    bm.from_mesh(m)
    t.free()
    for d in (me, m):
        bpy.data.meshes.remove(d)
    bpy.data.objects.remove(ob)
    bpy.data.curves.remove(cu)


def colgar(hijos, padre):
    """Cuelga los objetos de padre sin moverlos."""
    for o in hijos:
        mw = o.matrix_world.copy()
        o.parent = padre
        o.matrix_parent_inverse = padre.matrix_world.inverted()
        o.matrix_world = mw


# ============================================================================================ rellano
def rellano(n, xc):
    """Lo que se ve desde el vestibulo: marco, puertas, pantalla de piso y botonera de llamada."""
    yw = Y1 + G                                       # cara de atras del muro del fondo
    bm, bg, bk, bn, bl, bv, bt = (bmesh.new() for _ in range(7))
    # marco de acero alrededor del vano por la cara del vestibulo, con canto de goma por dentro
    contorno = [(xc - AP, 0.0)] + arco((xc - AP + R_VANO, HP - R_VANO), R_VANO, 180, 90, 10) + \
               arco((xc + AP - R_VANO, HP - R_VANO), R_VANO, 90, 0, 10) + [(xc + AP, 0.0)]
    fuera = [(xc - AP - 0.08, 0.0)] + arco((xc - AP + R_VANO, HP - R_VANO), R_VANO + 0.08, 180, 90, 10) + \
            arco((xc + AP - R_VANO, HP - R_VANO), R_VANO + 0.08, 90, 0, 10) + [(xc + AP + 0.08, 0.0)]
    perfil = limpia(fuera + list(reversed(contorno)))
    prisma(bm, perfil, lambda x, z, t: (x, Y1 - t, z), -0.002, 0.025)
    tubo_camino(bg, [Vector((x, Y1 + 0.03, max(z, 0.012))) for (x, z) in limpia(contorno, False)], 0.012, False, 10, 0, 0)
    # umbral de acero con ranura de guia
    caja(bm, (xc - AP, Y1 - 0.06, 0.0), (xc + AP, yw + 0.06, 0.008))
    caja(bn, (xc - AP + 0.02, yw + 0.025, 0.004), (xc + AP - 0.02, yw + 0.035, 0.0085))
    # hojas de rellano: dos, que se abren desde el centro hacia los lados, por detras del muro
    for s in (-1, 1):
        bh = bmesh.new()
        x0, x1 = (xc - AP - 0.03, xc + 0.004) if s < 0 else (xc - 0.004, xc + AP + 0.03)
        losa(bh, x0, x1, yw + 0.005, yw + 0.04, 0.01, HP - 0.02, 0.006)
        for zz in (0.9, 1.5):                         # junquillos de goma horizontales
            caja(bh, (x0 + 0.06, yw + 0.0, zz), (x1 - 0.06, yw + 0.005, zz + 0.02), 1)
        caja(bh, ((xc + 0.004) - 0.006 if s < 0 else (xc - 0.004), yw + 0.0, 0.02),
             ((xc + 0.004) if s < 0 else (xc - 0.004) + 0.006, yw + 0.045, HP - 0.03), 1)   # goma del cierre
        c = Vector(((x0 + x1) / 2, yw + 0.022, HP / 2))
        o = pieza("elevador_%d_hoja_%s" % (n, "b" if s < 0 else "e"), bh, [MT["estructura"], MT["goma"]], bisel=0.006, seg=2)
        o.data.transform(T(-c))
        o.matrix_world = T(ORIGEN) @ T(c)
        o["desliza"] = AP + 0.02
        o["sentido"] = s
        choque("elevador_%d_hoja_%s" % (n, "b" if s < 0 else "e"), (x0, yw, 0.0), (x1, yw + 0.045, HP))
    # pantalla de piso encima del marco, con flechas de subida y bajada a los lados
    zp = HP + 0.12
    losa(bk, xc - 0.32, xc + 0.32, Y1 - 0.03, Y1, zp, zp + 0.26, 0.03)
    caja(bv, (xc - 0.2, Y1 - 0.034, zp + 0.04), (xc + 0.2, Y1 - 0.03, zp + 0.22))
    for s, arriba in ((-1, True), (1, False)):
        x = xc + s * 0.26
        z0, z1 = zp + 0.08, zp + 0.18
        tri = [(x - 0.035, z0), (x + 0.035, z0), (x, z1)] if arriba else [(x - 0.035, z1), (x, z0), (x + 0.035, z1)]
        prisma(bl, tri, lambda x_, z, t: (x_, Y1 - 0.031 - t, z), 0.0, 0.004)
    # botonera de llamada a la derecha: placa redondeada, dos botones (subir, bajar), piloto y rotulo
    xb = xc + AP + 0.32
    prisma(bk, rect_redondo(xb - 0.07, xb + 0.07, 0.95, 1.35, 0.03), lambda x, z, t: (x, Y1 - t, z), 0.0, 0.02)
    for zb in (1.2, 1.08):
        tubo(bm, (xb, Y1 - 0.02, zb), (xb, Y1 - 0.034, zb), 0.026, 20)
        tubo(bl, (xb, Y1 - 0.034, zb), (xb, Y1 - 0.038, zb), 0.02, 20)
    bp = bmesh.new()
    bmesh.ops.create_uvsphere(bp, u_segments=12, v_segments=6, radius=0.012, matrix=T((xb, Y1 - 0.025, 1.3)))
    op = pieza("elevador_%d_piloto" % n, bp, M_("piloto_estado"))
    op["estado"] = 0
    texto(bt, str(n + 1), xc - 0.06, Y1 - 0.004, HP + 0.48, 0.16)
    pieza("elevador_%d_marco" % n, bm, M_("metal_calido"), bisel=0.004, seg=2)
    pieza("elevador_%d_marco_goma" % n, bg, MT["goma"])
    pieza("elevador_%d_placas" % n, bk, MT["estructura"], bisel=0.006, seg=2)
    pieza("elevador_%d_negro" % n, bn, mat("plastico_negro", (0.03, 0.03, 0.03), 0.4))
    pieza("elevador_%d_luces" % n, bl, mat("luz_ambar", (1.0, 0.6, 0.15), 0.4, emit=(1.0, 0.55, 0.12), fuerza=4.0), suave=False)
    pieza("elevador_%d_numero" % n, bt, M_("vivo_cuero"), suave=False)
    o = pieza("elevador_%d_pantalla" % n, bv, MT["pantalla"], suave=False)
    uv_plano(o, Vector((1, 0, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, "elevador_%d" % n)


# ============================================================================================ hueco y cabina
def hueco(n, xc):
    """Hueco de obra detras del muro: paredes oscuras, guias en T y foso. Del suelo de abajo al techo de arriba
    se prolonga 3 m para que no se vea el final al mirar por la rendija."""
    yw = Y1 + G
    y1 = yw + FONDO_CAB + 0.45
    bw, br = bmesh.new(), bmesh.new()
    z0, z1 = -3.0, ALTO + 3.0
    caja(bw, (xc - SEMI_HUECO - G, yw, z0), (xc - SEMI_HUECO, y1 + G, z1))
    caja(bw, (xc + SEMI_HUECO, yw, z0), (xc + SEMI_HUECO + G, y1 + G, z1))
    caja(bw, (xc - SEMI_HUECO, y1, z0), (xc + SEMI_HUECO, y1 + G, z1))
    # muro de rellano por encima y por debajo del vano (el del vestibulo solo llega al techo)
    caja(bw, (xc - SEMI_HUECO, yw, ALTO), (xc + SEMI_HUECO, yw + 0.005, z1))
    caja(bw, (xc - SEMI_HUECO, yw, z0), (xc + SEMI_HUECO, yw + 0.005, -0.12))
    ym = yw + 0.25 + FONDO_CAB / 2
    for s in (-1, 1):                                   # guias de acero en T con sus escuadras
        xg = xc + s * (SEMI_HUECO - 0.03)
        caja(br, (xg - 0.03, ym - 0.05, z0), (xg + 0.03, ym + 0.05, z1))
        caja(br, (min(xg, xg - s * 0.1), ym - 0.008, z0), (max(xg, xg - s * 0.1), ym + 0.008, z1))
        for zz in range(-2, 7):
            caja(br, (min(xg, xg + s * 0.03), ym - 0.07, zz + 0.0), (max(xg, xg + s * 0.03), ym + 0.07, zz + 0.12))
    caja(bw, (xc - SEMI_HUECO, yw, z0 - 0.2), (xc + SEMI_HUECO, y1, z0))
    pieza("elevador_%d_hueco" % n, bw, mat("hueco_obra", (0.18, 0.17, 0.16), 0.8), bisel=0.0)
    pieza("elevador_%d_guias" % n, br, M_("metal_calido"), bisel=0.003, seg=1)
    choque("elevador_%d_hueco_b" % n, (xc - SEMI_HUECO - G, yw, -0.2), (xc - SEMI_CAB - 0.05, y1 + G, ALTO))
    choque("elevador_%d_hueco_e" % n, (xc + SEMI_CAB + 0.05, yw, -0.2), (xc + SEMI_HUECO + G, y1 + G, ALTO))


def cabina(n, xc):
    """Cabina acolchada, con su vacio `elevador_N` en el centro del suelo; todas sus piezas cuelgan de el."""
    yw = Y1 + G
    ya, yb = yw + 0.06, yw + 0.06 + FONDO_CAB          # interior de la cabina
    xa, xb = xc - SEMI_CAB, xc + SEMI_CAB
    nuevos = []
    bc, bco, bv, bpm, bs, bl, bt, bpan, bbt, bvi = (bmesh.new() for _ in range(10))
    # caja de la cabina: suelo, techo, costados y fondo; el frente lleva dos montantes junto a la boca
    caja(bc, (xa - 0.06, ya - 0.04, -0.14), (xb + 0.06, yb + 0.06, -0.02))
    caja(bc, (xa - 0.06, ya - 0.04, Z_CAB), (xb + 0.06, yb + 0.06, Z_CAB + 0.1))
    caja(bc, (xa - 0.06, ya, -0.02), (xa, yb, Z_CAB))
    caja(bc, (xb, ya, -0.02), (xb + 0.06, yb, Z_CAB))
    caja(bc, (xa - 0.06, yb, -0.02), (xb + 0.06, yb + 0.06, Z_CAB))
    for s in (-1, 1):
        x0, x1 = (xa - 0.06, xc - AP) if s < 0 else (xc + AP, xb + 0.06)
        caja(bc, (x0, ya - 0.04, -0.02), (x1, ya, Z_CAB))
    caja(bc, (xc - AP, ya - 0.04, HP), (xc + AP, ya, Z_CAB))
    # suelo de goma estriada
    caja(bs, (xa, ya, -0.02), (xb, yb, -0.005))
    for k in range(int((xb - xa) / 0.05)):
        x = xa + 0.025 + 0.05 * k
        caja(bs, (x - 0.008, ya + 0.02, -0.005), (x + 0.008, yb - 0.02, 0.0))
    # cojines: dos filas en los costados y el fondo, con zocalo
    caras = [((xa, yb), Vector((1, 0, 0)), Vector((0, -1, 0)), xb - xa),
             ((xa, ya), Vector((0, 1, 0)), Vector((1, 0, 0)), yb - ya),
             ((xb, yb), Vector((0, -1, 0)), Vector((-1, 0, 0)), yb - ya)]
    for O2, U, N, L in caras:
        O = Vector((*O2, 0))
        p, q = O + U * 0.02, O + U * (L - 0.02) + N * 0.05
        caja(bpm, (min(p.x, q.x), min(p.y, q.y), 0.0), (max(p.x, q.x), max(p.y, q.y), 0.12))
        nfil = max(1, round((L - 0.04) / 0.6))
        w = (L - 0.04) / nfil
        for k in range(nfil):
            for z0, z1 in ((0.12, 1.25), (1.25, Z_CAB - 0.12)):
                s0, s1 = 0.02 + w * k, 0.02 + w * (k + 1)
                viv = cojin_plano(bco, O, U, N, s0, s1, z0, z1, grosor=0.08)
                tubo_camino(bv, viv, 0.006, cerrado=True, seg=8)
    # pasamanos de goma en tres lados, a 0,9 m, con soportes de metal
    zr = 0.92
    dd = 0.15
    tramo = [Vector((xa + dd, ya + 0.35, zr)), Vector((xa + dd, yb - dd, zr)), Vector((xb - dd, yb - dd, zr)), Vector((xb - dd, ya + 0.35, zr))]
    tubo_camino(bl, tramo, 0.02, False, 14, 0, 2)
    for p in (tramo[0], tramo[-1]):
        bmesh.ops.create_uvsphere(bl, u_segments=14, v_segments=7, radius=0.02, matrix=T(p))
    for p in (tramo[0], (tramo[0] + tramo[1]) / 2, tramo[1] + Vector((0, -0.25, 0)), (tramo[1] + tramo[2]) / 2,
              tramo[2] + Vector((0, -0.25, 0)), (tramo[2] + tramo[3]) / 2, tramo[3]):
        if abs(p.x - xa - dd) < 1e-3:
            q = Vector((xa + 0.05, p.y, zr))
        elif abs(p.x - xb + dd) < 1e-3:
            q = Vector((xb - 0.05, p.y, zr))
        else:
            q = Vector((p.x, yb - 0.05, zr))
        tubo(bpan, p, q, 0.009, 10)
    # panel de luz en el techo y luz real
    losa(bt, xa + 0.2, xb - 0.2, ya + 0.25, yb - 0.25, Z_CAB - 0.03, Z_CAB, 0.08)
    # botonera interior junto a la boca (a la derecha al entrar): placa, pantalla, destinos y abrir/cerrar
    xb_ = xb - 0.095                                   # delante de los cojines (8 cm y su abombado)
    yb_ = ya + 0.32
    prisma(bbt, rect_redondo(yb_ - 0.1, yb_ + 0.1, 0.95, 1.55, 0.03), lambda y, z, t: (xb_ - t, y, z), 0.0, 0.015)
    caja(bvi, (xb_ - 0.019, yb_ - 0.07, 1.42), (xb_ - 0.015, yb_ + 0.07, 1.5))
    rotulos = bmesh.new()
    for i, d in enumerate(DESTINOS):
        zb = 1.3 - 0.1 * i
        tubo(bpan, (xb_ - 0.015, yb_ + 0.05, zb), (xb_ - 0.03, yb_ + 0.05, zb), 0.022, 18)
        tubo(bl, (xb_ - 0.03, yb_ + 0.05, zb), (xb_ - 0.034, yb_ + 0.05, zb), 0.017, 18)
        tmp = bmesh.new()
        texto(tmp, d, 0.0, 0.0, 0.0, 0.03)
        for v in tmp.verts:                               # rotulo en la placa, de cara al interior (-x)
            v.co = Vector((xb_ - 0.016, yb_ + 0.015 - v.co.x, zb - 0.012 + v.co.z))
        me = bpy.data.meshes.new("tmp_r")
        tmp.to_mesh(me)
        rotulos.from_mesh(me)
        bpy.data.meshes.remove(me)
        tmp.free()
    for k, zb in enumerate((1.06, 1.06)):
        yy = yb_ - 0.04 + 0.08 * k
        tubo(bpan, (xb_ - 0.015, yy, 1.0), (xb_ - 0.03, yy, 1.0), 0.018, 16)
    vac = bpy.data.objects.new(PREFIJO + "elevador_%d" % n, None)
    COL.objects.link(vac)
    vac.empty_display_type = "CUBE"
    vac.empty_display_size = 0.3
    vac.matrix_world = T(ORIGEN) @ T((xc, (ya + yb) / 2, 0.0))
    vac["elevador"] = n
    vac["destinos"] = ",".join(DESTINOS)
    vac["parada"] = "Eje"
    nuevos += [pieza("elevador_%d_cabina" % n, bc, MT["estructura"], bisel=0.01, seg=2),
               pieza("elevador_%d_cabina_suelo" % n, bs, mat("goma_estriada", (0.16, 0.16, 0.17), 0.85), bisel=0.002, seg=1),
               pieza("elevador_%d_cabina_cojines" % n, bco, MT["cojin"]),
               pieza("elevador_%d_cabina_vivos" % n, bv, M_("vivo_cuero")),
               pieza("elevador_%d_cabina_zocalo" % n, bpm, M_("vivo_cuero"), bisel=0.03, seg=3),
               pieza("elevador_%d_cabina_pasamanos" % n, bl, MT["goma"]),
               pieza("elevador_%d_cabina_metal" % n, bpan, M_("metal_calido"), bisel=0.002, seg=1),
               pieza("elevador_%d_cabina_luz" % n, bt, M_("luz_calida"), suave=False),
               pieza("elevador_%d_cabina_botonera" % n, bbt, MT["estructura"], bisel=0.005, seg=2),
               pieza("elevador_%d_cabina_rotulos" % n, rotulos, M_("vivo_cuero"), suave=False)]
    o = pieza("elevador_%d_cabina_pantalla" % n, bvi, MT["pantalla"], suave=False)
    uv_plano(o, Vector((0, 1, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, "elevador_%d_cabina" % n)
    nuevos.append(o)
    l = luz_area("elevador_%d_cabina_luz_real" % n, (xc, (ya + yb) / 2), 1.2, 1.2, 60, (1.0, 0.86, 0.72), z=Z_CAB - 0.05)
    nuevos.append(l)
    colgar(nuevos, vac)
    # choques de la cabina (se mueven con ella en el juego: el juego los lee como hijos del vacio)
    choque("elevador_%d_cabina_b" % n, (xa - 0.06, ya - 0.04, -0.14), (xa, yb + 0.06, Z_CAB + 0.1))
    choque("elevador_%d_cabina_e" % n, (xb, ya - 0.04, -0.14), (xb + 0.06, yb + 0.06, Z_CAB + 0.1))
    choque("elevador_%d_cabina_fondo" % n, (xa, yb, -0.14), (xb, yb + 0.06, Z_CAB + 0.1))
    choque("elevador_%d_cabina_suelo" % n, (xa, ya - 0.04, -0.14), (xb, yb, 0.0))


# ============================================================================================ vestibulo
def banco_central():
    """Banco redondo acolchado alrededor de una columna con la pantalla de destinos a los dos lados."""
    cx, cy = 0.0, 4.2
    bb, bs, bco, bv, bpm, bpv = (bmesh.new() for _ in range(6))
    disco(bb, (cx, cy), 1.25, 0.0, 0.08, 64)                           # zocalo de metal
    disco(bs, (cx, cy), 1.2, 0.08, 0.42, 64)                           # cuerpo del banco
    torno(bco, [(0.45, 0.42), (1.18, 0.42), (1.24, 0.45), (1.24, 0.5), (1.18, 0.53), (0.45, 0.53)], (cx, cy, 0.0), seg=64)
    for k in range(12):                                                 # junta entre cojines del asiento
        a = 2 * math.pi * k / 12
        tubo(bv, (cx + 0.47 * math.cos(a), cy + 0.47 * math.sin(a), 0.535), (cx + 1.2 * math.cos(a), cy + 1.2 * math.sin(a), 0.535), 0.008, 8)
    tubo_camino(bv, [Vector((cx + 1.245 * math.cos(2 * math.pi * k / 96), cy + 1.245 * math.sin(2 * math.pi * k / 96), 0.475)) for k in range(96)],
                0.01, True, 8, 0, 0)
    # respaldo: anillo acolchado alrededor de la columna
    torno(bco, [(0.32, 0.53), (0.47, 0.53), (0.47, 1.0), (0.42, 1.06), (0.32, 1.06)], (cx, cy, 0.0), seg=48)
    # columna con dos pantallas de destinos, del respaldo al techo
    # columna acolchada: nucleo y aros de cojin con vivo en las juntas; entre 1,5 y 2,4 m van las pantallas
    disco(bpm, (cx, cy), 0.26, 1.06, ALTO - 0.12, 48)
    tramos = [(1.06, 1.5)] + [(2.4 + k * (ALTO - 0.12 - 2.4) / 2, 2.4 + (k + 1) * (ALTO - 0.12 - 2.4) / 2) for k in range(2)]
    for z0, z1 in tramos:
        zm = (z0 + z1) / 2
        torno(bco, [(0.26, z0 + 0.008), (0.31, z0 + 0.008), (0.34, z0 + 0.04), (0.35, zm), (0.34, z1 - 0.04),
                    (0.31, z1 - 0.008), (0.26, z1 - 0.008)], (cx, cy, 0.0), seg=48)
        for z in (z0 + 0.012, z1 - 0.012):
            tubo_camino(bv, [Vector((cx + 0.318 * math.cos(2 * math.pi * k / 64), cy + 0.318 * math.sin(2 * math.pi * k / 64), z))
                             for k in range(64)], 0.007, True, 8, 0, 0)
    # capitel: corona de metal contra el techo
    torno(bb, [(0.26, ALTO - 0.2), (0.36, ALTO - 0.16), (0.42, ALTO - 0.12), (0.26, ALTO - 0.12)], (cx, cy, 0.0), seg=48)
    for s in (-1, 1):
        y0, y1 = (cy + 0.25, cy + 0.33) if s > 0 else (cy - 0.33, cy - 0.25)
        losa(bpm, cx - 0.42, cx + 0.42, y0, y1, 1.55, 2.35, 0.04)
        yv = y1 + 0.002 if s > 0 else y0 - 0.002
        caja(bpv, (cx - 0.37, min(yv, yv + s * 0.002), 1.6), (cx + 0.37, max(yv, yv + s * 0.002), 2.3))
    pieza("banco_zocalo", bb, M_("metal_calido"), bisel=0.01, seg=2)
    pieza("banco_cuerpo", bs, MT["mueble"], bisel=0.02, seg=2)
    pieza("banco_cojines", bco, MT["cojin"], bisel=0.0)
    pieza("banco_vivos", bv, M_("vivo_cuero"))
    pieza("columna", bpm, MT["estructura"], bisel=0.01, seg=2)
    o = pieza("columna_pantallas", bpv, MT["pantalla"], suave=False)
    marcar_pantalla(o, "elevadores_destinos")
    choque("banco", (cx - 1.25, cy - 1.25, 0.0), (cx + 1.25, cy + 1.25, 0.53))
    choque("columna", (cx - 0.42, cy - 0.33, 0.0), (cx + 0.42, cy + 0.33, ALTO))


def techo_acolchado_elev():
    """Techo de cojines de 2,5 m con 3 cm de junta; junto a los muros, tiras de 1,25 m (como la cafeteria)."""
    bc = bmesh.new()
    cortes = lambda a, b: [a] + [a + 1.25 + 2.5 * k for k in range(int(round((b - a - 2.5) / 2.5)) + 1)] + [b]
    xs, ys = cortes(X0, X1), cortes(Y0, Y1)
    if xs[-2] >= X1 - 0.3:
        xs.pop(-2)
    if ys[-2] >= Y1 - 0.3:
        ys.pop(-2)
    for x0, x1 in zip(xs, xs[1:]):
        for y0, y1 in zip(ys, ys[1:]):
            losa(bc, x0 + 0.015, x1 - 0.015, y0 + 0.015, y1 - 0.015, ALTO - 0.12, ALTO, 0.06)
    pieza("techo_cojines", bc, MT["cojin"], bisel=0.03, seg=3)


def rotulo_vestibulo():
    """Rotulo ELEVADORES sobre el muro del fondo, entre el segundo y el tercer elevador, y franjas de luz en el suelo
    delante de cada puerta."""
    bt, bf = bmesh.new(), bmesh.new()
    texto(bt, "ELEVADORES", -0.75, Y1 - 0.004, 3.125, 0.16)        # entre los cojines (3,10) y la cornisa (3,30)
    for xc in ELEVADORES:
        caja(bf, (xc - AP, Y1 - 0.62, 0.0), (xc + AP, Y1 - 0.58, 0.004))
    pieza("rotulo", bt, M_("vivo_cuero"), suave=False)
    pieza("franjas_suelo", bf, mat("luz_ambar", (1.0, 0.6, 0.15), 0.4, emit=(1.0, 0.55, 0.12), fuerza=4.0), suave=False)


def main_elevadores():
    global X0, X1, Y0, Y1, ALTO
    X0, X1, Y0, Y1, ALTO = -7.0, 7.0, 0.0, 9.0, 3.6
    modulo("elevadores", "elev_", 400.0)
    vanos = [(xc - AP - X0 + G, xc + AP - X0 + G, HP) for xc in ELEVADORES]
    fondo = ("muro_fondo", (X0 - G, Y1 + G / 2), (X1 + G, Y1 + G / 2), G, vanos, False)
    excl = [(xc - AP - 0.15 - X0, xc + AP + 0.45 - X0) for xc in ELEVADORES]
    carcasa([], [], excl, fondo=fondo)
    for x in (-4.6, 4.6):                              # la carcasa alumbra 8 x 7 m: mas luz para los lados
        luz_area("luz_lado_%d" % (x > 0), (x, 4.5), 4.0, 6.0, 320, (1.0, 0.86, 0.72))
    for n, xc in enumerate(ELEVADORES):
        rellano(n, xc)
        hueco(n, xc)
        cabina(n, xc)
    banco_central()
    techo_acolchado_elev()
    for o in COL.objects:                              # las luces del techo, bajo los cojines
        if o.type == "LIGHT" and o.parent is None and o.location.z > ALTO - 0.15:
            o.location.z = ALTO - 0.2
    rotulo_vestibulo()
    camara_sala(0.0, 0.8, 0)


main_elevadores()
