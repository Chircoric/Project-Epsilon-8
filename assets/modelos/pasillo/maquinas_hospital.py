# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Maquinas del hospital con detalle para hornear: lo carga hospital.py despues de hospital_detalle.py y sustituye
tac() y sala_rayos_equipo().

Las carcasas se arman en paneles separados por juntas de 6 mm con un fondo oscuro detras, de modo que las lineas de
union son geometria de verdad (salen en el horneado de normales y de oclusion), no una textura pintada.

- TAC: gantry en forma de lapida (arco arriba, costados rectos) en tres cuerpos (tapa delantera, banda y tapa
  trasera), embellecedor acampanado del tunel, forro interior, pilotos, dos paneles de mandos con pantalla, pantalla
  superior, rendija del laser, rejillas traseras y cubos de inclinacion; zocalo gris. Camilla con pedestal, fuelle,
  cuna con franja gris y juntas, rieles, mandos laterales, tablero movil con colchon, cabecero en U y cinchas.
  Inyector de contraste sobre pie de cinco ruedas.
- Rayos X: mesa de caja blanca con zocalo gris, franja de union y tablero fino con canto; columna portatubos sobre
  carril de suelo, con carro, brazo, tubo, colimador con pantalla y asas; bucky mural de pie con detector, asas y
  barra de agarre arriba.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

JUNTA = 0.006


def mats_maquina():
    return {
        "blanco": MT["blanco"],
        "hueso": mat("blanco_hueso", (0.86, 0.85, 0.82), 0.35),
        "gris": mat("gris_equipo", (0.52, 0.53, 0.55), 0.45),
        "junta": mat("junta_oscura", (0.04, 0.04, 0.045), 0.6),
        "led_v": mat("led_verde", (0.1, 1.0, 0.3), 0.3, emit=(0.1, 1.0, 0.3), fuerza=6.0),
        "led_a": mat("led_ambar", (1.0, 0.55, 0.05), 0.3, emit=(1.0, 0.55, 0.05), fuerza=6.0),
        "led_r": mat("led_rojo", (1.0, 0.08, 0.05), 0.3, emit=(1.0, 0.08, 0.05), fuerza=6.0),
        "boton_r": mat("boton_rojo", (0.75, 0.05, 0.04), 0.35),
        "aviso": mat("aviso_amarillo", (0.95, 0.75, 0.05), 0.5),
    }


def girar_x(bm, perfil, cy, cz, seg=96):
    """Superficie de revolucion alrededor del eje x por (cy, cz); perfil cerrado de puntos (x, r)."""
    an = []
    for j in range(seg):
        a = 2 * math.pi * j / seg
        an.append([bm.verts.new((x, cy + r * math.cos(a), cz + r * math.sin(a))) for (x, r) in perfil])
    n = len(perfil)
    for j in range(seg):
        j2 = (j + 1) % seg
        for i in range(n):
            i2 = (i + 1) % n
            bm.faces.new((an[j][i], an[j][i2], an[j2][i2], an[j2][i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)


def lapida(R, zb, rc, cz):
    """Contorno (y, z) del gantry: semicirculo de radio R centrado a la altura cz y costados rectos hasta zb."""
    pts = [(R * math.cos(math.pi * k / 40), cz + R * math.sin(math.pi * k / 40)) for k in range(41)]
    for k in range(1, 9):
        a = math.pi + 0.5 * math.pi * k / 8
        pts.append((-R + rc + rc * math.cos(a), zb + rc + rc * math.sin(a)))
    for k in range(9):
        a = 1.5 * math.pi + 0.5 * math.pi * k / 8
        pts.append((R - rc + rc * math.cos(a), zb + rc + rc * math.sin(a)))
    return pts[:-1]


def losa_con_tunel(bm, prf, rh, x0, x1, cy, cz, nf=128):
    """Losa de contorno prf (y relativo a cy, z) con un agujero redondo de radio rh, extruida de x0 a x1."""
    C = Vector((0.0, cz))
    fil = []
    for x in (x0, x1):
        fh, fr = [], []
        for j in range(nf):
            a = 2 * math.pi * j / nf
            dd = Vector((math.cos(a), math.sin(a)))
            ph, pr = C + dd * rh, C + dd * rayo2d(prf, C, dd)
            fh.append(bm.verts.new((x, cy + ph.x, ph.y)))
            fr.append(bm.verts.new((x, cy + pr.x, pr.y)))
        fil.append((fh, fr))
    (h0, r0), (h1, r1) = fil
    for j in range(nf):
        j2 = (j + 1) % nf
        bm.faces.new((h0[j], r0[j], r0[j2], h0[j2]))
        bm.faces.new((h1[j], h1[j2], r1[j2], r1[j]))
        bm.faces.new((h0[j], h0[j2], h1[j2], h1[j]))
        bm.faces.new((r0[j], r1[j], r1[j2], r0[j2]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)


def boton_x(bm, x, y, z, r, alto, sentido=-1):
    """Boton redondo en una cara normal a x, que sobresale `alto` hacia sentido*x."""
    bmesh.ops.create_cone(bm, cap_ends=True, segments=16, radius1=r, radius2=r * 0.85, depth=alto,
                          matrix=T((x + sentido * alto / 2, y, z)) @ Matrix.Rotation(math.radians(90 * -sentido), 4, "Y"))


def pantalla_x(nombre, x, y0, y1, z0, z1, ident):
    bs = bmesh.new()
    v = [bs.verts.new((x, a, b)) for (a, b) in ((y1, z0), (y0, z0), (y0, z1), (y1, z1))]
    bs.faces.new(v)
    o = pieza(nombre, bs, MT["pantalla"], suave=False)
    uv_plano(o, Vector((0, -1, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, ident)
    return o


# ============================================================================================ TAC
def tac():
    """Tomografo detallado (ver la cabecera del archivo). La cara del tunel mira a -x, hacia la camilla."""
    M = mats_maquina()
    cx, cy, cz, rt = 2.6, 4.9, 1.20, 0.42
    xf, xb = cx - 0.4, cx + 0.4
    R = 0.95
    bt, bb, bj, bgr, bz, bf = (bmesh.new() for _ in range(6))
    # tapa delantera, banda y tapa trasera, con juntas entre ellas y un nucleo oscuro detras
    losa_con_tunel(bt, lapida(R, 0.09, 0.20, cz), rt + 0.10, xf, xf + 0.20, cy, cz)
    losa_con_tunel(bb, lapida(R - 0.012, 0.09, 0.19, cz), rt + 0.03, xf + 0.20 + JUNTA, xb - 0.20 - JUNTA, cy, cz)
    losa_con_tunel(bt, lapida(R, 0.09, 0.20, cz), rt + 0.03, xb - 0.20, xb, cy, cz)
    losa_con_tunel(bj, lapida(R - 0.03, 0.10, 0.17, cz), rt + 0.02, xf + 0.19, xb - 0.19, cy, cz)
    # forro del tunel y embellecedor acampanado de la boca
    girar_x(bz, [(xf + 0.01, rt), (xb - 0.01, rt), (xb - 0.01, rt + 0.025), (xf + 0.01, rt + 0.025)], cy, cz)
    girar_x(bf, [(xf + 0.06, rt + 0.105), (xf - 0.008, rt + 0.105), (xf - 0.022, rt + 0.075), (xf - 0.018, rt + 0.03),
                 (xf + 0.0, rt + 0.004), (xf + 0.06, rt + 0.004)], cy, cz)
    girar_x(bf, [(xb - 0.04, rt + 0.035), (xb + 0.01, rt + 0.035), (xb + 0.016, rt + 0.012), (xb - 0.04, rt + 0.004)], cy, cz)
    # zocalo gris con su retranqueo
    losa(bgr, xf + 0.04, xb - 0.04, cy - 0.86, cy + 0.86, 0.0, 0.09, 0.05)
    losa(bj, xf + 0.07, xb - 0.07, cy - 0.83, cy + 0.83, 0.0, 0.015, 0.03)
    # cubos de inclinacion en los costados de la banda
    for sg in (-1, 1):
        tubo(bgr, (cx, cy + sg * (R - 0.012), cz), (cx, cy + sg * (R + 0.012), cz), 0.20, 48)
        tubo(bj, (cx, cy + sg * (R + 0.012), cz), (cx, cy + sg * (R + 0.016), cz), 0.12, 40)
    pieza("tac_tapas", bt, M["blanco"], bisel=0.035, seg=4)
    pieza("tac_banda", bb, M["hueso"], bisel=0.02, seg=3)
    pieza("tac_juntas", bj, M["junta"], bisel=0.004, seg=1)
    pieza("tac_forro", bz, M["gris"], bisel=0.0)
    pieza("tac_embellecedor", bf, M["blanco"], bisel=0.0)
    pieza("tac_zocalo", bgr, M["gris"], bisel=0.012, seg=2)
    # cara delantera: junta vertical arriba, pilotos, pantalla superior, paneles de mandos y laser
    bl, bp, bbo, bled = bmesh.new(), bmesh.new(), bmesh.new(), {k: bmesh.new() for k in ("led_v", "led_a", "led_r")}
    caja(bl, (xf - 0.0015, cy - 0.003, cz + 0.78), (xf + 0.001, cy + 0.003, cz + R - 0.13))
    for k, col in enumerate(("led_r", "led_a", "led_v", "led_v", "led_a", "led_r")):
        boton_x(bled[col], xf, cy - 0.15 + 0.06 * k, cz + R - 0.10, 0.008, 0.004)
    prisma(bp, rect_redondo(cy - 0.21, cy + 0.21, cz + 0.58, cz + 0.76, 0.03), lambda yy, zz, t: (t, yy, zz), xf, xf - 0.022)
    pantalla_x("tac_pantalla", xf - 0.0225, cy - 0.185, cy + 0.185, cz + 0.6, cz + 0.74, "hospital_tac")
    for sg in (-1, 1):
        yc = cy + sg * 0.66
        prisma(bp, rect_redondo(yc - 0.11, yc + 0.11, cz - 0.16, cz + 0.26, 0.035), lambda yy, zz, t: (t, yy, zz), xf, xf - 0.02)
        pantalla_x("tac_mando_pantalla_%s" % ("b" if sg < 0 else "e"), xf - 0.0205, yc - 0.08, yc + 0.08, cz + 0.12, cz + 0.23, "hospital_tac_mando")
        for k in range(3):
            for m in range(2):
                boton_x(bbo, xf - 0.02, yc - 0.04 + 0.08 * m, cz - 0.10 + 0.08 * k, 0.017, 0.008)
        boton_x(bled["led_v"], xf - 0.02, yc, cz + 0.08, 0.006, 0.003)
    caja(bl, (xf + 0.02, cy - 0.06, cz + rt - 0.002), (xf + 0.08, cy + 0.06, cz + rt + 0.0))
    blas = bmesh.new()
    caja(blas, (xf + 0.03, cy - 0.04, cz + rt - 0.003), (xf + 0.07, cy + 0.04, cz + rt - 0.002))
    # rejillas traseras: lamas oscuras rehundidas en la tapa trasera
    for sg in (-1, 1):
        for k in range(9):
            z = 0.35 + 0.05 * k
            caja(bl, (xb - 0.001, cy + sg * 0.55 - 0.16, z), (xb + 0.0015, cy + sg * 0.55 + 0.16, z + 0.018))
    pieza("tac_lineas", bl, M["junta"], suave=False)
    pieza("tac_paneles", bp, M["gris"], bisel=0.006, seg=2)
    pieza("tac_botones", bbo, M["hueso"], bisel=0.002, seg=1)
    for k, b in bled.items():
        pieza("tac_" + k, b, M[k], suave=False)
    pieza("tac_laser", blas, mat("laser_rojo", (1.0, 0.1, 0.05), 0.3, emit=(1.0, 0.1, 0.05), fuerza=8.0), suave=False)

    # camilla: pedestal gris, fuelle, carro, cuna blanca con franja gris y juntas, rieles y mandos laterales
    bpe, bfu, bcu, bfr, bri, bmd, bj, bbo = (bmesh.new() for _ in range(8))
    losa(bpe, 0.55, 1.95, cy - 0.31, cy + 0.31, 0.0, 0.10, 0.07)
    losa(bj, 0.6, 1.9, cy - 0.28, cy + 0.28, 0.0, 0.012, 0.04)
    z = 0.10
    while z < 0.60 - 0.001:
        losa(bfu, 0.78, 1.72, cy - 0.20, cy + 0.20, z, z + 0.025, 0.05)
        losa(bfu, 0.81, 1.69, cy - 0.17, cy + 0.17, z + 0.025, z + 0.05, 0.03)
        z += 0.05
    losa(bpe, 0.72, 1.78, cy - 0.23, cy + 0.23, 0.60, 0.655, 0.04)
    losa(bcu, 0.25, 2.15, cy - 0.27, cy + 0.27, 0.66, 0.785, 0.06)
    for sg in (-1, 1):
        ys = cy + sg * 0.27
        caja(bfr, (0.4, min(ys, ys + sg * 0.004), 0.685), (2.0, max(ys, ys + sg * 0.004), 0.735))
        caja(bj, (0.3, min(ys, ys + sg * 0.002), 0.752), (2.1, max(ys, ys + sg * 0.002), 0.756))
        tubo(bri, (0.32, cy + sg * 0.245, 0.792), (2.08, cy + sg * 0.245, 0.792), 0.008, 12)
        for x in (0.4, 1.2, 2.0):
            caja(bri, (x - 0.015, cy + sg * 0.245 - 0.01, 0.785), (x + 0.015, cy + sg * 0.245 + 0.01, 0.79))
        y0, y1 = (ys + sg * 0.004, ys + sg * 0.02)
        losa(bmd, 1.86, 2.06, min(y0, y1), max(y0, y1), 0.69, 0.75, 0.006)
        for k in range(3):
            tubo(bbo, (1.9 + 0.06 * k, ys + sg * 0.02, 0.72), (1.9 + 0.06 * k, ys + sg * 0.026, 0.72), 0.011, 12)
    caja(bj, (0.6, cy - 0.27, 0.655), (1.9, cy + 0.27, 0.66))
    pieza("tac_camilla_pedestal", bpe, M["gris"], bisel=0.015, seg=3)
    pieza("tac_camilla_fuelle", bfu, MT["goma"], bisel=0.008, seg=2)
    pieza("tac_camilla_cuna", bcu, M["blanco"], bisel=0.035, seg=4)
    pieza("tac_camilla_franja", bfr, M["gris"], bisel=0.002, seg=1)
    pieza("tac_camilla_rieles", bri, MT["metal"], bisel=0.002, seg=1)
    pieza("tac_camilla_mandos", bmd, M["gris"], bisel=0.004, seg=1)
    pieza("tac_juntas_camilla", bj, M["junta"], bisel=0.002, seg=1)
    pieza("tac_botones_camilla", bbo, M["hueso"], bisel=0.002, seg=1)
    # tablero movil, colchon, cabecero en U y cinchas: el tablero lleva la animacion
    btb, bmc, bci, bca = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    losa(btb, 0.28, 2.12, cy - 0.21, cy + 0.21, 0.79, 0.83, 0.05)
    losa(bmc, 0.32, 1.95, cy - 0.19, cy + 0.19, 0.83, 0.89, 0.05)
    losa(bca, 1.97, 2.11, cy - 0.15, cy + 0.15, 0.83, 0.855, 0.02)
    for sg in (-1, 1):
        losa(bca, 1.97, 2.11, min(cy + sg * 0.09, cy + sg * 0.15), max(cy + sg * 0.09, cy + sg * 0.15), 0.855, 0.95, 0.025)
    for x in (0.8, 1.45):
        caja(bci, (x, cy - 0.215, 0.81), (x + 0.07, cy - 0.19, 0.895))
        caja(bci, (x, cy - 0.19, 0.89), (x + 0.07, cy + 0.19, 0.896))
        caja(bci, (x, cy + 0.19, 0.81), (x + 0.07, cy + 0.215, 0.895))
    tab = pieza("tac_tablero", btb, mat("fibra_carbono", (0.08, 0.08, 0.09), 0.35), bisel=0.015, seg=3)
    hijos = [pieza("tac_colchon", bmc, MT["cojin"], bisel=0.025, seg=3),
             pieza("tac_cinchas", bci, MT["goma"], bisel=0.003, seg=1),
             pieza("tac_cabecero", bca, M["junta"], bisel=0.01, seg=2)]
    c0 = Vector((1.2, cy, 0.84))
    for ob in [tab] + hijos:
        ob.data.transform(T(-c0))
        ob.matrix_world = T(ORIGEN) @ T(c0)
    for ob in hijos:
        ob.parent = tab
        ob.matrix_parent_inverse = tab.matrix_world.inverted()
    tab["desliza"] = 1.3
    tab["anima"] = "tac_camilla_entra"
    tab.id_properties_ui("desliza").update(description="Metros que entra el tablero en el tunel cuando hay alguien tumbado")
    tab.animation_data_create()
    act = bpy.data.actions.get("tac_camilla_entra")
    if act:
        bpy.data.actions.remove(act)
    p0 = tab.location.copy()
    for fr, dx in ((1, 0.0), (20, 0.0), (110, 1.3), (170, 1.3), (260, 0.0)):
        tab.location = p0 + Vector((dx, 0, 0))
        tab.keyframe_insert("location", index=0, frame=fr)
    tab.location = p0
    tab.animation_data.action.name = "tac_camilla_entra"
    tab.animation_data.action.use_fake_user = True
    inyector(1.9, cy - 1.3)
    choque("tac", (xf - 0.03, cy - 0.97, 0), (xb, cy + 0.97, cz + R))
    choque("tac_camilla", (0.25, cy - 0.29, 0), (2.15, cy + 0.29, 0.89))


def inyector(x, y):
    """Inyector de contraste: pie de cinco radios con ruedas, mastil, cabezal con dos jeringas y su panel."""
    M = mats_maquina()
    bpie, brd, bcab, bjer = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    disco(bpie, (x, y), 0.05, 0.06, 0.12, 24)
    for k in range(5):
        a = 2 * math.pi * k / 5
        px, py = x + 0.28 * math.cos(a), y + 0.28 * math.sin(a)
        tubo(bpie, (x, y, 0.09), (px, py, 0.07), 0.016, 10)
        disco(bpie, (px, py), 0.022, 0.05, 0.075, 12)
        tubo(brd, (px - 0.012 * math.sin(a), py + 0.012 * math.cos(a), 0.025), (px + 0.012 * math.sin(a), py - 0.012 * math.cos(a), 0.025), 0.025, 16)
    tubo(bpie, (x, y, 0.12), (x, y, 1.25), 0.018, 16)
    losa(bcab, x - 0.07, x + 0.07, y - 0.09, y + 0.09, 1.25, 1.52, 0.03)
    for sg in (-1, 1):
        tubo(bjer, (x, y + sg * 0.04, 1.25), (x, y + sg * 0.04, 1.03), 0.022, 20)
        tubo(bpie, (x, y + sg * 0.04, 1.03), (x, y + sg * 0.04, 1.0), 0.006, 8)
    prisma(bcab, rect_redondo(y - 0.07, y + 0.07, 1.38, 1.5, 0.015), lambda yy, zz, t: (t, yy, zz), x - 0.07, x - 0.08)
    pieza("inyector_pie", bpie, MT["metal"], bisel=0.004, seg=1)
    pieza("inyector_ruedas", brd, MT["goma"], bisel=0.003, seg=1)
    pieza("inyector_cabezal", bcab, M["blanco"], bisel=0.012, seg=2)
    pieza("inyector_jeringas", bjer, mat("plastico_claro", (0.85, 0.9, 0.95), 0.15, alfa=0.5), bisel=0.002, seg=1)
    pantalla_x("inyector_pantalla", x - 0.0805, y - 0.055, y + 0.055, 1.395, 1.485, "hospital_inyector")
    choque("inyector", (x - 0.3, y - 0.3, 0), (x + 0.3, y + 0.3, 1.52))


# ============================================================================================ rayos X
def sala_rayos_equipo(HX, propia):
    """Mesa, columna portatubos sobre carril de suelo y bucky mural de pie. Coordenadas como la sala de la esquina
    (mesa centrada en x = 3,15, y = 1,8); sala_rayos(propia=True) lo lleva luego a su sitio."""
    M = mats_maquina()
    mx, my = 3.15, 1.8
    # mesa: zocalo gris, caja blanca, franja de union, tablero fino con canto oscuro
    bz, bc, bj, bt, bbo = (bmesh.new() for _ in range(5))
    losa(bz, mx - 0.33, mx + 0.33, my - 0.58, my + 0.58, 0.0, 0.13, 0.04)
    losa(bj, mx - 0.31, mx + 0.31, my - 0.56, my + 0.56, 0.0, 0.015, 0.03)
    # la caja va en dos cuerpos con una junta horizontal que da la vuelta entera (z = 0,40)
    losa(bc, mx - 0.36, mx + 0.36, my - 0.62, my + 0.62, 0.13 + JUNTA, 0.40 - JUNTA / 2, 0.05)
    losa(bc, mx - 0.36, mx + 0.36, my - 0.62, my + 0.62, 0.40 + JUNTA / 2, 0.60, 0.05)
    losa(bj, mx - 0.345, mx + 0.345, my - 0.605, my + 0.605, 0.38, 0.42, 0.04)
    losa(bj, mx - 0.34, mx + 0.34, my - 0.6, my + 0.6, 0.6, 0.63, 0.04)
    losa(bz, mx - 0.3, mx + 0.3, my - 0.5, my + 0.5, 0.63, 0.66, 0.03)
    losa(bt, mx - 0.34, mx + 0.34, my - 1.08, my + 1.08, 0.665, 0.70, 0.02)
    losa(bj, mx - 0.335, mx + 0.335, my - 1.075, my + 1.075, 0.66, 0.665, 0.015)
    # cara de -x: ranura de la bandeja del chasis, panel con boton rojo y triangulos de aviso
    caja(bj, (mx - 0.3615, my - 0.4, 0.48), (mx - 0.358, my + 0.4, 0.51))
    prisma(bz, rect_redondo(my + 0.3, my + 0.5, 0.43, 0.52, 0.015), lambda yy, zz, t: (t, yy, zz), mx - 0.36, mx - 0.375)
    boton_x(bbo, mx - 0.375, my + 0.45, 0.475, 0.02, 0.012)
    bav = bmesh.new()
    for yy in (my - 0.45, my + 0.35):
        v = [bav.verts.new((mx - 0.3605, yy + a, 0.56 + b)) for (a, b) in ((0.025, 0.0), (-0.025, 0.0), (0.0, 0.04))]
        bav.faces.new(v)
    pieza("rx_mesa_zocalo", bz, M["gris"], bisel=0.01, seg=2)
    pieza("rx_mesa", bc, M["blanco"], bisel=0.03, seg=4)
    pieza("rx_tablero", bt, M["hueso"], bisel=0.008, seg=2)
    pieza("rx_boton", bbo, M["boton_r"], bisel=0.002, seg=1)
    pieza("rx_avisos", bav, M["aviso"], suave=False)
    choque("rx_mesa", (mx - 0.36, my - 1.08, 0), (mx + 0.36, my + 1.08, 0.70))
    # carril de suelo paralelo a la mesa, en +x, con la columna, su carro, el brazo y el tubo
    cxc = mx + 0.62
    bca, bco, bbr = bmesh.new(), bmesh.new(), bmesh.new()
    losa(bca, cxc - 0.13, cxc + 0.13, my - 1.2, my + 1.2, 0.0, 0.035, 0.02)
    caja(bj, (cxc - 0.015, my - 1.18, 0.034), (cxc + 0.015, my + 1.18, 0.0365))
    losa(bca, cxc - 0.14, cxc + 0.14, my - 0.2, my + 0.2, 0.035, 0.13, 0.03)
    losa(bco, cxc - 0.08, cxc + 0.08, my - 0.11, my + 0.11, 0.13, 2.25, 0.025)
    caja(bj, (cxc - 0.0815, my - 0.012, 0.3), (cxc - 0.0785, my + 0.012, 2.15))
    for k in range(2):
        caja(bj, (cxc - 0.081, my - 0.11, 1.0 + 0.9 * k), (cxc + 0.081, my + 0.11, 1.004 + 0.9 * k))
    losa(bbr, cxc - 0.11, cxc + 0.11, my - 0.15, my + 0.15, 1.55, 1.85, 0.03)
    losa(bbr, mx + 0.1, cxc - 0.1, my - 0.07, my + 0.07, 1.64, 1.78, 0.03)
    caja(bj, (cxc - 0.112, my - 0.15, 1.7), (cxc - 0.108, my + 0.15, 1.703))
    # tubo: carcasa cilindrica en y con tapas, colimador debajo con pantalla, asas y ventana de luz
    btu, bcol, bas, bluz = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    tubo(btu, (mx, my - 0.2, 1.71), (mx, my + 0.2, 1.71), 0.11, 40)
    for sg in (-1, 1):
        tubo(bj, (mx, my + sg * 0.2, 1.71), (mx, my + sg * 0.206, 1.71), 0.1, 32)
        tubo(bca, (mx, my + sg * 0.206, 1.71), (mx, my + sg * 0.23, 1.71), 0.095, 32)
    losa(bcol, mx - 0.14, mx + 0.14, my - 0.16, my + 0.16, 1.36, 1.6, 0.035)
    caja(bj, (mx - 0.142, my - 0.16, 1.5), (mx + 0.142, my + 0.16, 1.504))
    pantalla_x("rx_colimador_pantalla", mx - 0.1405, my - 0.09, my + 0.09, 1.4, 1.48, "hospital_rayos_colimador")
    for sg in (-1, 1):
        tubo(bas, (mx - 0.06, my + sg * 0.16, 1.42), (mx - 0.06, my + sg * 0.22, 1.42), 0.012, 10)
        tubo(bas, (mx + 0.06, my + sg * 0.16, 1.42), (mx + 0.06, my + sg * 0.22, 1.42), 0.012, 10)
        tubo(bas, (mx - 0.06, my + sg * 0.22, 1.42), (mx + 0.06, my + sg * 0.22, 1.42), 0.014, 12)
    losa(bluz, mx - 0.07, mx + 0.07, my - 0.07, my + 0.07, 1.355, 1.36, 0.01)
    pieza("rx_carril", bca, M["gris"], bisel=0.006, seg=2)
    pieza("rx_columna", bco, M["blanco"], bisel=0.015, seg=3)
    pieza("rx_brazo", bbr, M["blanco"], bisel=0.02, seg=3)
    pieza("rx_tubo", btu, M["hueso"], bisel=0.0)
    pieza("rx_colimador", bcol, M["blanco"], bisel=0.02, seg=3)
    pieza("rx_asas", bas, M["gris"], bisel=0.0)
    pieza("rx_colimador_luz", bluz, MT["luz_fria"], suave=False)
    choque("rx_carril", (cxc - 0.14, my - 1.2, 0), (cxc + 0.14, my + 1.2, 0.13))
    choque("rx_columna", (cxc - 0.11, my - 0.15, 0), (cxc + 0.11, my + 0.15, 2.25))
    # bucky mural de pie, al fondo de la mesa: base, columna, detector con lineas guia, asas y barra de agarre
    bx, by = mx - 0.55, my + 1.55
    bbk, bdet, bag = bmesh.new(), bmesh.new(), bmesh.new()
    losa(bbk, bx - 0.25, bx + 0.25, by - 0.05, by + 0.3, 0.0, 0.025, 0.02)
    losa(bbk, bx - 0.06, bx + 0.06, by + 0.1, by + 0.2, 0.025, 2.1, 0.02)
    caja(bj, (bx - 0.004, by + 0.0985, 0.2), (bx + 0.004, by + 0.1015, 2.0))
    losa(bdet, bx - 0.24, bx + 0.24, by - 0.02, by + 0.1, 0.95, 1.55, 0.05)
    caja(bj, (bx - 0.002, by - 0.0215, 1.0), (bx + 0.002, by - 0.0185, 1.5))
    caja(bj, (bx - 0.19, by - 0.0215, 1.248), (bx + 0.19, by - 0.0185, 1.252))
    for sg in (-1, 1):
        caja(bj, (bx + sg * 0.12 - 0.002, by - 0.0215, 1.06), (bx + sg * 0.12 + 0.002, by - 0.0185, 1.44))
        tubo(bag, (bx + sg * 0.24, by + 0.04, 1.1), (bx + sg * 0.3, by + 0.04, 1.1), 0.012, 10)
        tubo(bag, (bx + sg * 0.24, by + 0.04, 1.4), (bx + sg * 0.3, by + 0.04, 1.4), 0.012, 10)
        tubo(bag, (bx + sg * 0.3, by + 0.04, 1.1), (bx + sg * 0.3, by + 0.04, 1.4), 0.014, 12)
        tubo(bag, (bx + sg * 0.05, by + 0.15, 2.0), (bx + sg * 0.05, by + 0.15, 2.2), 0.012, 10)
    tubo(bag, (bx - 0.25, by + 0.15, 2.2), (bx + 0.25, by + 0.15, 2.2), 0.014, 12)
    for sg in (-1, 1):
        tubo(bag, (bx + sg * 0.25, by + 0.15, 2.2), (bx + sg * 0.25, by + 0.15, 1.95), 0.014, 12)
        tubo(bag, (bx + sg * 0.25, by + 0.15, 1.95), (bx + sg * 0.06, by + 0.15, 1.95), 0.012, 10)
    pieza("rx_bucky", bbk, M["blanco"], bisel=0.01, seg=2)
    pieza("rx_detector", bdet, M["blanco"], bisel=0.025, seg=3)
    pieza("rx_bucky_asas", bag, M["gris"], bisel=0.0)
    pieza("rx_juntas", bj, M["junta"], bisel=0.002, seg=1)
    choque("rx_bucky", (bx - 0.3, by - 0.05, 0), (bx + 0.3, by + 0.3, 2.2))
    luz_area("rx_luz", (mx, my), 1.2, 2.4, 400, (1.0, 0.92, 0.82), z=HX - 0.02)


# ============================================================================================ sala de control
def simbolo_radiacion(bm_am, bm_ne, c, U, N, lado):
    """Placa de aviso: cuadrado amarillo de lado `lado` con el trebol de radiacion negro, en el plano de U y z."""
    c, U, N = Vector(c), Vector(U).normalized(), Vector(N).normalized()
    V = Vector((0, 0, 1))
    f = lambda u, v, t: c + U * u + V * v + N * t
    h = lado / 2
    prisma(bm_am, rect_redondo(-h, h, -h, h, 0.01), f, 0.0, 0.004)
    r0 = 0.12 * lado
    prisma(bm_ne, [(r0 * 0.75 * math.cos(2 * math.pi * k / 24), r0 * 0.75 * math.sin(2 * math.pi * k / 24)) for k in range(24)], f, 0.004, 0.006)
    for k in range(3):
        a0 = math.radians(60 + 120 * k)
        arc = [a0 + math.radians(60) * j / 10 for j in range(11)]
        pts = [(r0 * math.cos(a), r0 * math.sin(a)) for a in arc] + [(0.42 * lado * math.cos(a), 0.42 * lado * math.sin(a)) for a in reversed(arc)]
        prisma(bm_ne, pts, f, 0.004, 0.006)


def sala_control_rayos(yw=1.9, g=0.16):
    """Divide hosp_rayos con un muro plomado en y = yw: delante, la sala de control (por donde entra el pasillo);
    detras, la sala del equipo. Puerta corredera plomada, ventana de vidrio plomado sobre el puesto de mando,
    simbolos de radiacion, rotulo y piloto rojo de disparo sobre la puerta; mesa de mando, generador y silla."""
    M = mats_maquina()
    PLOMO = mat("plomo", (0.32, 0.33, 0.35), 0.55, metal=0.6)
    VIDRIO = mat("vidrio_plomado", (0.55, 0.62, 0.55), 0.05, alfa=0.35)
    s_p, s_v = (0.8, 1.8), (5.0, 6.8)
    tabique("rx_muro_plomo", (X0, yw), (X1, yw), g, [(s_p[0], s_p[1], 2.15), (s_v[0], s_v[1], 2.1)], ALTO, bolsillo=True)
    puerta_bolsillo("rx_puerta_plomo", (X0, yw), (X1, yw), g, s_p[0], s_p[1], 2.15)
    # ventana: antepecho hasta 0,98, marco de plomo y vidrio plomado
    x0v, x1v = X0 + s_v[0], X0 + s_v[1]
    bap, bpl, bvi = bmesh.new(), bmesh.new(), bmesh.new()
    caja(bap, (x0v, yw - g / 2, 0.0), (x1v, yw + g / 2, 0.98))
    for (a, b, c_, d) in ((x0v, x1v, 0.98, 1.04), (x0v, x1v, 2.04, 2.1), (x0v, x0v + 0.06, 1.04, 2.04), (x1v - 0.06, x1v, 1.04, 2.04)):
        caja(bpl, (a, yw - g / 2 - 0.01, c_), (b, yw + g / 2 + 0.01, d))
    caja(bvi, (x0v + 0.06, yw - 0.012, 1.04), (x1v - 0.06, yw + 0.012, 2.04))
    pieza("rx_antepecho", bap, M_("estructura_calida"), bisel=0.01, seg=2)
    pieza("rx_marco_plomo", bpl, PLOMO, bisel=0.008, seg=2)
    pieza("rx_vidrio_plomado", bvi, VIDRIO, suave=False)
    choque("rx_ventana", (x0v, yw - g / 2, 0), (x1v, yw + g / 2, 2.1))
    # avisos: simbolo de radiacion en las dos caras junto a la puerta, rotulo y piloto rojo sobre ella
    xp0, xp1 = X0 + s_p[0], X0 + s_p[1]
    xc = (xp0 + xp1) / 2
    bam, bne, blz, bcz = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    simbolo_radiacion(bam, bne, (xp0 - 0.0 + 1.55, yw - g / 2 - 0.001, 1.5), (-1, 0, 0), (0, -1, 0), 0.3)
    simbolo_radiacion(bam, bne, (xp0 + 1.55 + 0.4, yw + g / 2 + 0.001, 1.5), (1, 0, 0), (0, 1, 0), 0.3)
    yfr = yw - g / 2
    losa(bcz, xc - 0.12, xc + 0.12, yfr - 0.05, yfr, 2.28, 2.38, 0.015)
    losa(blz, xc - 0.1, xc + 0.1, yfr - 0.052, yfr - 0.05, 2.295, 2.365, 0.01)
    pieza("rx_aviso_placa", bam, M["aviso"], bisel=0.002, seg=1)
    pieza("rx_aviso_trebol", bne, M["junta"], suave=False)
    pieza("rx_piloto_caja", bcz, MT["estructura"], bisel=0.006, seg=2)
    o = pieza("rx_piloto_disparo", blz, M["led_r"], suave=False)
    o["estado"] = 0
    o.id_properties_ui("estado").update(description="1 = disparando (rojo encendido), 0 = apagado")
    rotulo("rx_rotulo", "RAYOS X", (xc, yfr, 2.6), (1, 0, 0), (0, -1, 0))
    # puesto de mando bajo la ventana: mesa, monitor, consola, pedal; generador al lado; silla
    bme, bmo, bco, bge, bsi = (bmesh.new() for _ in range(5))
    ym0, ym1 = yw - g / 2 - 0.7, yw - g / 2 - 0.02
    losa(bme, x0v - 0.1, x1v + 0.1, ym0, ym1, 0.72, 0.76, 0.02)
    for xx in (x0v - 0.05, x1v):
        losa(bme, xx, xx + 0.05, ym0 + 0.05, ym1 - 0.05, 0.0, 0.72, 0.01)
        losa(bme, xx - 0.03, xx + 0.08, ym0 + 0.02, ym1 - 0.02, 0.0, 0.03, 0.01)
    xm = (x0v + x1v) / 2
    caja(bmo, (xm - 0.03, ym1 - 0.25, 0.76), (xm + 0.03, ym1 - 0.2, 0.98))
    losa(bmo, xm - 0.12, xm + 0.12, ym1 - 0.32, ym1 - 0.12, 0.76, 0.775, 0.02)
    prisma(bmo, rect_redondo(xm - 0.3, xm + 0.3, 0.92, 1.28, 0.015), lambda x, z, t: (x, t, z), ym1 - 0.24, ym1 - 0.2)
    bs = bmesh.new()
    v = [bs.verts.new((a, ym1 - 0.2405, b)) for (a, b) in ((xm - 0.28, 0.94), (xm + 0.28, 0.94), (xm + 0.28, 1.26), (xm - 0.28, 1.26))]
    bs.faces.new(v)
    os_ = pieza("rx_control_pantalla", bs, MT["pantalla"], suave=False)
    uv_plano(os_, Vector((1, 0, 0)), Vector((0, 0, 1)))
    marcar_pantalla(os_, "hospital_rayos_control")
    losa(bco, xm - 0.55, xm - 0.33, ym0 + 0.12, ym0 + 0.42, 0.76, 0.8, 0.02)
    losa(bco, xm - 0.2, xm + 0.25, ym0 + 0.1, ym0 + 0.26, 0.76, 0.775, 0.008)
    for k in range(4):
        for m in range(2):
            tubo(bco, (xm - 0.52 + 0.05 * k, ym0 + 0.2 + 0.1 * m, 0.8), (xm - 0.52 + 0.05 * k, ym0 + 0.2 + 0.1 * m, 0.81), 0.012, 12)
    losa(bco, xm - 0.1, xm + 0.1, ym0 + 0.05, ym0 + 0.2, 0.0, 0.04, 0.01)
    # generador (armario con rejillas) a estribor del puesto
    xg0, xg1 = x1v + 0.2, X1 - 0.3
    losa(bge, xg0, xg1, ym0 + 0.05, ym1, 0.0, 1.1, 0.025)
    for k in range(10):
        caja(bne2 := bco, (xg0 + 0.06, ym0 + 0.046, 0.45 + 0.05 * k), (xg1 - 0.06, ym0 + 0.052, 0.47 + 0.05 * k))
    # silla de operador sobre cinco ruedas
    sx, sy = xm, ym0 - 0.4
    disco(bsi, (sx, sy), 0.04, 0.05, 0.42, 20)
    for k in range(5):
        a = 2 * math.pi * k / 5
        tubo(bsi, (sx, sy, 0.07), (sx + 0.26 * math.cos(a), sy + 0.26 * math.sin(a), 0.06), 0.015, 10)
        disco(bsi, (sx + 0.26 * math.cos(a), sy + 0.26 * math.sin(a)), 0.025, 0.0, 0.05, 12)
    losa(bsi, sx - 0.24, sx + 0.24, sy - 0.22, sy + 0.24, 0.42, 0.5, 0.06)
    prisma(bsi, rect_redondo(sx - 0.22, sx + 0.22, 0.6, 1.05, 0.08), lambda x, z, t: (x, t, z), sy - 0.28, sy - 0.22)
    tubo(bsi, (sx, sy - 0.25, 0.5), (sx, sy - 0.25, 0.62), 0.02, 10)
    pieza("rx_control_mesa", bme, MT["mueble"], bisel=0.01, seg=2)
    pieza("rx_control_monitor", bmo, MT["estructura"], bisel=0.006, seg=2)
    pieza("rx_control_consola", bco, M["gris"], bisel=0.004, seg=1)
    pieza("rx_generador", bge, M["blanco"], bisel=0.02, seg=3)
    pieza("rx_silla", bsi, MT["cojin"], bisel=0.01, seg=2)
    choque("rx_control_mesa", (x0v - 0.1, ym0, 0), (x1v + 0.1, ym1, 0.76))
    choque("rx_generador", (xg0, ym0 + 0.05, 0), (xg1, ym1, 1.1))
    luz_area("rx_luz_control", ((X0 + X1) / 2, yw / 2), 6.0, 1.4, 160, (1.0, 0.88, 0.75), z=ALTO - 0.02)
