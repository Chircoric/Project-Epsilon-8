# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Enfermeria de la nave (estilo acolchado v2).

Se ejecuta dentro de Blender con pasillo_prototipo.blend abierto. Crea la coleccion `enfermeria`, en x = 84, y sus
cajas `choque_enf_*` en `choques`. Usa sala_lib.py. Volver a ejecutarlo la rehace.

Planta (metros, locales; el pasillo queda en y < 0): sala de 8 x 7 m, x de -4 a 4, y de 0 a 7, techo a 2,70.
- Entrada en el muro del pasillo (x de -0,6 a 0,6): puerta corredera de bolsillo, con lector de manos y piloto.
- Babor (x = -4): tres camillas con la cabecera contra la pared (y = 1,5 / 3,5 / 5,5). Cada una: base con columna,
  bastidor, colchon y almohada, barandillas, panel de cabecera con tomas, monitor en brazo articulado, riel de
  cortina en el techo con la cortina recogida y una luz fria de examen encima.
- Estribor (x = 4): tres armarios altos de suministros con puertas de cristal, baldas y cajas, y una cruz verde.
- Fondo a estribor: escaner medico: anillo sobre su bancada y camilla que pasa por dentro.
- Fondo (y = 7): escritorio medico con dos cajoneras, silla y pantalla mural.
- Muro del pasillo, a estribor de la entrada: lavabo clinico con mueble, grifo de codo y dispensadores.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

LIB = bpy.path.abspath("//pasillo_lib.py")
exec(compile(open(LIB, encoding="utf-8").read(), LIB, "exec"))

ORIGEN = Vector((84.0, 0.0, 0.0))
PREFIJO = "enf_"
ALTO = 2.70
Z_COJIN = (0.14, 2.46)
Z_CORNISA = 2.47
SALA = bpy.path.abspath("//sala_lib.py")
exec(compile(open(SALA, encoding="utf-8").read(), SALA, "exec"))
# hospital.py reutiliza estas piezas: define SOLO_HERRAMIENTAS y no se construye la sala
COL = None if globals().get("SOLO_HERRAMIENTAS") else vaciar_sala("enfermeria")

MT = {
    "cojin": mat("cojin_clinico", (0.88, 0.84, 0.78), 0.6),
    "suelo": mat("suelo_clinico", (0.62, 0.6, 0.56), 0.45),
    "techo": mat("techo_clinico", (0.9, 0.88, 0.84), 0.5),
    "mueble": mat("mueble_crema", (0.82, 0.72, 0.6), 0.45),
    "blanco": mat("plastico_clinico", (0.93, 0.92, 0.9), 0.35),
    "sabana": mat("sabana_apto", (0.93, 0.9, 0.84), 0.85),
    "cortina": mat("cortina_clinica", (0.72, 0.8, 0.76), 0.9),
    "luz_fria": mat("luz_fria", (0.9, 0.95, 1.0), 0.3, emit=(0.85, 0.93, 1.0), fuerza=6.0),
    "cruz": mat("cruz_verde", (0.2, 0.7, 0.35), 0.3, emit=(0.25, 1.0, 0.45), fuerza=2.5),
    "ceramica": mat("ceramica_apto", (0.92, 0.88, 0.83), 0.2),
    "metal": bpy.data.materials["metal_calido"],
    "estructura": bpy.data.materials["estructura_calida"],
    "goma": bpy.data.materials["goma_calida"],
    "pantalla": bpy.data.materials.get("pantalla_consola") or bpy.data.materials["lector_luz"],
    "cristal": bpy.data.materials["cristal_puerta"],
    "vivo": bpy.data.materials["vivo_cuero"],
}

MUROS = [
    ("muro_pasillo", (-4.2, -0.1), (4.2, -0.1), 0.2, [(3.6, 4.8, 2.15)], True),
    ("muro_fondo", (-4.2, 7.1), (4.2, 7.1), 0.2, [], False),
    ("muro_babor", (-4.1, 0.0), (-4.1, 7.0), 0.2, [], False),
    ("muro_estribor", (4.1, 0.0), (4.1, 7.0), 0.2, [], False),
]
CAMAS_Y = (1.5, 3.5, 5.5)
CARAS = [
    ((-4, 0), X, Y, 8.0, [(3.28, 5.0), (5.95, 7.25)]),                    # pasillo: entrada, lector y lavabo
    ((4, 0), Y, -X, 7.0, [(0.25, 3.35)]),                                  # estribor: armarios
    ((-4, 0), Y, X, 7.0, [(y - 0.6, y + 0.6) for y in CAMAS_Y]),           # babor: cabeceras
    ((-4, 7), X, -Y, 8.0, [(2.75, 5.25)]),                                 # fondo: escritorio y pantalla
]


# ============================================================================================ camillas
def camillas():
    bb, bm_, bs, bc, bpan, bmon, bpt, bcort, briel, bluz = (bmesh.new() for _ in range(10))
    bgo, bpap, bsu, bvia, bmd, bvid, bver = (bmesh.new() for _ in range(7))
    bpl, bviv, bman, brl = (bmesh.new() for _ in range(4))
    for i, yc in enumerate(CAMAS_Y):
        x0, x1 = -3.65, -1.65
        xc = (x0 + x1) / 2
        # --- chasis bajo con su carenado, sobre cuatro ruedas de 125 mm con horquilla y caja giratoria
        losa(bb, x0 + 0.12, x1 - 0.12, yc - 0.36, yc + 0.36, 0.13, 0.22, 0.09)
        for xr in (x0 + 0.2, x1 - 0.2):
            for sy in (-1, 1):
                c = Vector((xr, yc + sy * 0.30, 0.0625))
                bmesh.ops.create_cone(bgo, cap_ends=True, segments=24, radius1=0.0625, radius2=0.0625, depth=0.035,
                                      matrix=T(c) @ Matrix.Rotation(math.radians(90), 4, "X"))
                tubo(bpt, (c.x, c.y - 0.03, c.z), (c.x, c.y + 0.03, c.z), 0.008, 10)            # eje
                for s2 in (-1, 1):                                                           # horquilla
                    caja(bpt, (c.x - 0.025, c.y + min(s2 * 0.0215, s2 * 0.03), 0.055), (c.x + 0.025, c.y + max(s2 * 0.0215, s2 * 0.03), 0.115))
                caja(bpt, (c.x - 0.025, c.y - 0.03, 0.105), (c.x + 0.025, c.y + 0.03, 0.115))
                disco(bpt, (c.x, c.y), 0.032, 0.115, 0.13, 20)                               # caja giratoria
        # freno central: barra hexagonal a lo largo del chasis, con sus soportes, y pedales en los pies
        for sy in (-1, 1):
            tubo(bpt, (x0 + 0.2, yc + sy * 0.37, 0.15), (x1 - 0.2, yc + sy * 0.37, 0.15), 0.009, 6)
            for xr in (x0 + 0.2, x1 - 0.2):
                caja(bpt, (xr - 0.015, yc + min(sy * 0.35, sy * 0.375), 0.14), (xr + 0.015, yc + max(sy * 0.35, sy * 0.375), 0.16))
            caja(bmd, (x1 - 0.27, yc + sy * 0.37 - 0.03, 0.135), (x1 - 0.17, yc + sy * 0.37 + 0.03, 0.15))
        # dos columnas telescopicas (cuerpo y cana) que suben el somier
        for xr in (x0 + 0.45, x1 - 0.45):
            losa(bb, xr - 0.09, xr + 0.09, yc - 0.07, yc + 0.07, 0.22, 0.38, 0.04)
            losa(bmd, xr - 0.075, xr + 0.075, yc - 0.055, yc + 0.055, 0.38, 0.475, 0.03)
        # bastidor del somier: dos largueros, travesanos en las columnas y en los extremos, y topes de goma
        for sy in (-1, 1):
            losa(bpt, x0, x1, yc + sy * 0.42 - 0.025, yc + sy * 0.42 + 0.025, 0.475, 0.53, 0.012)
            for xr in (x0 + 0.05, x1 - 0.05):
                disco(bgo, (xr, yc + sy * 0.475), 0.03, 0.475, 0.53, 20)
        for xr in (x0 + 0.03, x0 + 0.45, x1 - 0.45, x1 - 0.03):
            losa(bpt, xr - 0.03, xr + 0.03, yc - 0.40, yc + 0.40, 0.475, 0.525, 0.01)
        # somier en dos tramos: el de pies fijo y el respaldo levantado 30 grados, con su piston
        caja(bpl, (x0 + 0.78, yc - 0.40, 0.53), (x1 - 0.06, yc + 0.40, 0.545))
        bisagra = Vector((x0 + 0.76, yc, 0.545))
        Rb = T(bisagra) @ Matrix.Rotation(math.radians(30), 4, "Y") @ T(-bisagra)

        def girar(bm, n0, M=Rb):
            bm.verts.ensure_lookup_table()
            bmesh.ops.transform(bm, matrix=M, verts=[v for v in bm.verts if v not in n0])
        n0 = set(bpl.verts)
        caja(bpl, (x0 + 0.06, yc - 0.40, 0.53), (x0 + 0.75, yc + 0.40, 0.545))
        girar(bpl, n0)
        tubo(bpt, (x0 + 0.45, yc, 0.525), Rb @ Vector((x0 + 0.28, yc, 0.53)), 0.016, 12)

        # colchon: dos bloques de 14 cm con los cantos muy redondos y un vivo cosido alrededor de la cara de arriba
        def colchon(xa, xb):
            losa(bm_, xa, xb, yc - 0.43, yc + 0.43, 0.545, 0.685, 0.10)
            pts = [Vector((p[0], p[1], 0.672)) for p in rect_redondo(xa + 0.012, xb - 0.012, yc - 0.418, yc + 0.418, 0.088, 6)]
            tubo_camino(bviv, pts, 0.006, True, 8)
        colchon(x0 + 0.78, x1 - 0.04)
        n0, n1 = set(bm_.verts), set(bviv.verts)
        colchon(x0 + 0.04, x0 + 0.76)
        girar(bm_, n0)
        girar(bviv, n1)
        # almohada abombada sobre el respaldo y manta doblada a los pies
        n0 = set(bs.verts)
        losa(bs, x0 + 0.10, x0 + 0.46, yc - 0.30, yc + 0.30, 0.685, 0.765, 0.07)
        girar(bs, n0)
        losa(bman, x1 - 0.52, x1 - 0.10, yc - 0.40, yc + 0.40, 0.685, 0.715, 0.03)
        losa(bman, x1 - 0.50, x1 - 0.12, yc - 0.39, yc + 0.39, 0.715, 0.74, 0.03)
        # cabecero y piecero moldeados, con asidero hundido arriba, encajados en dos casquillos del bastidor
        for cab in (True, False):
            xa, xb, alto = (x0 - 0.05, x0 - 0.01, 1.02) if cab else (x1 + 0.01, x1 + 0.05, 0.92)
            prisma(bb, rect_redondo(yc - 0.47, yc + 0.47, 0.40, alto, 0.12), lambda a, b, t: (t, a, b), xa, xb)
            ta, tb = (xa - 0.004, xa + 0.002) if cab else (xb - 0.002, xb + 0.004)
            prisma(bmd, rect_redondo(yc - 0.22, yc + 0.22, alto - 0.12, alto - 0.05, 0.035), lambda a, b, t: (t, a, b), ta, tb)
            xs0, xs1 = (xb, x0) if cab else (x1, xa)
            for sy in (-0.3, 0.3):
                caja(bpt, (xs0, yc + sy - 0.03, 0.48), (xs1, yc + sy + 0.03, 0.52))

        # barandillas partidas: las de cabeza van con el respaldo, las de pies con el bastidor. Cada una es un
        # marco de plastico con un larguero en medio, sobre dos bielas que bajan al larguero del bastidor
        def barandilla(xa, xb, za, zb, ys, base_z, M=None):
            n0, n1 = set(brl.verts), set(bpt.verts)
            pts = [Vector((p[0], ys, p[1])) for p in rect_redondo(xa, xb, za, zb, 0.06, 5)]
            tubo_camino(brl, pts, 0.02, True, 10)
            tubo(brl, (xa + 0.02, ys, (za + zb) / 2), (xb - 0.02, ys, (za + zb) / 2), 0.012, 10)
            sg = 1 if ys > yc else -1
            yb = yc + sg * 0.452
            for xr in (xa + 0.12, xb - 0.12):
                tubo(bpt, (xr, ys, za), (xr, yb, base_z + 0.015), 0.012, 10)
                caja(bpt, (xr - 0.02, min(yb, yc + sg * 0.44), base_z - 0.005), (xr + 0.02, max(yb, yc + sg * 0.44), base_z + 0.03))
            if M is not None:
                girar(brl, n0, M)
                girar(bpt, n1, M)
        for sy in (-1, 1):
            ys = yc + sy * 0.49
            barandilla(x0 + 0.10, x0 + 0.68, 0.62, 0.92, ys, 0.53, Rb)
            barandilla(x0 + 0.98, x1 - 0.20, 0.60, 0.90, ys, 0.50)
        # mandos de enfermeria en la cara de fuera de la barandilla de pies de estribor
        prisma(bmd, rect_redondo(x0 + 1.22, x0 + 1.52, 0.66, 0.84, 0.03), lambda a, b, t: (a, t, b), yc + 0.508, yc + 0.522)
        for k in range(4):
            caja(bpt, (x0 + 1.26 + 0.06 * k, yc + 0.522, 0.72), (x0 + 1.30 + 0.06 * k, yc + 0.528, 0.76))
        # gotero: soporte en la esquina del bastidor, palo, ganchos, bolsa de suero, camara de goteo y via
        gx, gy = x0 + 0.12, yc - 0.53
        caja(bpt, (gx - 0.03, yc - 0.55, 0.48), (gx + 0.03, yc - 0.445, 0.525))
        tubo(bpt, (gx, gy, 0.40), (gx, gy, 2.05), 0.011, 10)
        for d in (-1, 1):
            tubo_camino(bpt, [Vector((gx, gy, 2.03)), Vector((gx + d * 0.1, gy, 2.03)), Vector((gx + d * 0.12, gy, 2.0))], 0.005, False, 6, 0, 1)
        losa(bsu, gx + 0.04, gx + 0.18, gy - 0.015, gy + 0.015, 1.62, 1.95, 0.03)
        tubo(bsu, (gx + 0.11, gy, 1.62), (gx + 0.11, gy, 1.52), 0.01, 10)
        tubo_camino(bvia, [Vector((gx + 0.11, gy, 1.52)), Vector((x0 + 0.55, yc - 0.60, 1.25)), Vector((x0 + 0.84, yc - 0.57, 0.95)),
                           Vector((x0 + 0.86, yc - 0.47, 0.78)), Vector((x0 + 0.95, yc - 0.34, 0.692))], 0.003, False, 6, 0, 2)
        # mando de la cama colgado del marco de la barandilla de pies de estribor, con su cable al bastidor
        mx = x0 + 1.70
        tubo_camino(bpt, [Vector((mx, yc + 0.49, 0.925)), Vector((mx, yc + 0.535, 0.92)), Vector((mx, yc + 0.535, 0.86))], 0.004, False, 6, 0, 1)
        losa(bmd, mx - 0.03, mx + 0.03, yc + 0.52, yc + 0.55, 0.69, 0.86, 0.012)
        tubo_camino(bvia, [Vector((mx, yc + 0.535, 0.69)), Vector((mx + 0.02, yc + 0.53, 0.60)), Vector((mx + 0.05, yc + 0.445, 0.53))], 0.003, False, 6, 0, 2)
        # caudalimetro de oxigeno en la primera toma del panel
        caja(bmd, (-3.90, yc - 0.355, 1.52), (-3.86, yc - 0.305, 1.58))
        tubo(bvid, (-3.88, yc - 0.33, 1.58), (-3.88, yc - 0.33, 1.72), 0.014, 16)
        bmesh.ops.create_uvsphere(bver, u_segments=12, v_segments=6, radius=0.016, matrix=T((-3.88, yc - 0.33, 1.735)))
        # panel de cabecera en la pared: tomas de gases y enchufes
        prisma(bpan, rect_redondo(yc - 0.5, yc + 0.5, 0.95, 1.75, 0.08), lambda a, b, t: (t, a, b), -4.0, -3.93)
        for k in range(4):
            c = Vector((-3.93, yc - 0.33 + 0.22 * k, 1.55))
            bmesh.ops.create_cone(bpt, cap_ends=True, segments=20, radius1=0.035, radius2=0.03, depth=0.03,
                                  matrix=T(c + Vector((0.015, 0, 0))) @ Matrix.Rotation(math.radians(90), 4, "Y"))
        for k in range(3):
            caja(bpt, (-3.935, yc - 0.25 + 0.25 * k - 0.04, 1.08), (-3.92, yc - 0.25 + 0.25 * k + 0.04, 1.16))
        # monitor en brazo articulado, atornillado al panel
        a0 = Vector((-3.93, yc + 0.38, 1.70))
        a1 = Vector((-3.62, yc + 0.38, 1.82))
        a2 = Vector((-3.40, yc + 0.20, 1.95))
        caja(bpt, (-3.93, yc + 0.33, 1.65), (-3.90, yc + 0.43, 1.75))
        tubo(bpt, a0 + Vector((0.03, 0, 0)), a1, 0.02, 12)
        tubo(bpt, a1, a2, 0.018, 12)
        for p in (a1, a2):
            bmesh.ops.create_uvsphere(bpt, u_segments=12, v_segments=6, radius=0.03, matrix=T(p))
        prisma(bmon, rect_redondo(yc - 0.05, yc + 0.40, 1.82, 2.12, 0.03), lambda a, b, t: (t, a, b), -3.40, -3.36)
        bpan_s = bmesh.new()
        v = [bpan_s.verts.new((-3.358, a, b)) for (a, b) in ((yc + 0.37, 1.85), (yc - 0.02, 1.85), (yc - 0.02, 2.09), (yc + 0.37, 2.09))]
        bpan_s.faces.new(v)
        op = pieza("monitor_pantalla_%d" % i, bpan_s, MT["pantalla"], suave=False)
        uv_plano(op, Vector((0, -1, 0)), Vector((0, 0, 1)))
        marcar_pantalla(op, "enfermeria_constantes")
        # riel de cortina en el techo, en U alrededor de la camilla, con sus varillas, y la cortina recogida
        ry0, ry1, rx = yc - 0.68, yc + 0.68, -1.30
        pts = [Vector((-3.95, ry1, ALTO - 0.10))] + [Vector((p[0], p[1], ALTO - 0.10)) for p in arco((rx - 0.15, ry1 - 0.15), 0.15, 90, 0, 6)] + \
              [Vector((p[0], p[1], ALTO - 0.10)) for p in arco((rx - 0.15, ry0 + 0.15), 0.15, 0, -90, 6)] + [Vector((-3.95, ry0, ALTO - 0.10))]
        tubo_camino(briel, pts, 0.014, False, 10, 0, 0)
        for p in (pts[0], pts[7], pts[-1], Vector((-2.6, ry1, 2.6)), Vector((-2.6, ry0, 2.6))):
            tubo(briel, (p.x, p.y, ALTO - 0.10), (p.x, p.y, ALTO), 0.006, 8)
        cort = [(-3.78 + 0.03 * k, ry1 - 0.02 + 0.02 * math.sin(k * 1.4)) for k in range(12)]   # lejos de los cojines
        cort = cort + [(x, y - 0.06) for (x, y) in reversed(cort)]
        prisma(bcort, cort, lambda a, b, t: (a, b, t), 0.35, ALTO - 0.14)
        # luz fria de examen sobre la camilla, empotrada con su marco
        losa(bluz, -3.3, -2.0, yc - 0.3, yc + 0.3, ALTO - 0.012, ALTO, 0.08)
        luz_area("luz_examen_%d" % i, (-2.65, yc), 1.2, 0.5, 90, (0.88, 0.94, 1.0))
    pieza("camillas_base", bb, MT["blanco"], bisel=0.015, seg=3)
    pieza("camillas_somier", bpl, MT["metal"], bisel=0.004, seg=2)
    pieza("camillas_colchon_vivo", bviv, bpy.data.materials["vivo_cuero"])
    pieza("camillas_manta", bman, mat("manta_camilla", (0.62, 0.36, 0.26), 0.95), bisel=0.012, seg=3)
    pieza("camillas_barandillas", brl, MT["blanco"])
    pieza("camillas_colchon", bm_, MT["cojin"], bisel=0.03, seg=4)
    pieza("camillas_almohada", bs, MT["sabana"], bisel=0.03, seg=4)
    pieza("camillas_herrajes", bpt, MT["metal"], bisel=0.002, seg=1)
    pieza("cabecera_panel", bpan, MT["blanco"], bisel=0.01, seg=2)
    pieza("monitor", bmon, MT["estructura"], bisel=0.008, seg=2)
    pieza("cortina_riel", briel, MT["metal"])
    pieza("cortinas", bcort, MT["cortina"])
    pieza("luz_examen", bluz, MT["luz_fria"], bisel=0.004, seg=1)
    pieza("camillas_ruedas", bgo, MT["goma"], bisel=0.006, seg=2)
    pieza("camillas_portapapeles", bpap, MT["sabana"], bisel=0.002, seg=1)
    pieza("camillas_suero", bsu, mat("bolsa_suero", (0.85, 0.9, 0.95), 0.15, alfa=0.55), bisel=0.01, seg=2)
    pieza("camillas_vias", bvia, mat("via_transparente", (0.9, 0.92, 0.95), 0.1, alfa=0.6))
    pieza("camillas_mandos", bmd, MT["estructura"], bisel=0.006, seg=2)
    pieza("camillas_caudalimetro", bvid, MT["cristal"])
    pieza("camillas_caudalimetro_mando", bver, MT["cruz"])
    for yc in CAMAS_Y:
        choque("camilla_%d" % int(yc * 10), (-3.70, yc - 0.52, 0.0), (-1.60, yc + 0.52, 0.95))


# ============================================================================================ armarios
def armarios():
    bc, bv, bcr, bk, bcx = (bmesh.new() for _ in range(5))
    cajas_mat = [MT["blanco"], mat("caja_suministro_azul", (0.45, 0.6, 0.7), 0.5), mat("caja_suministro_ambar", (0.85, 0.6, 0.3), 0.5)]
    for k in range(3):
        y0, y1 = 0.30 + k * 1.0, 1.28 + k * 1.0
        xf = 3.45
        caja(bc, (xf, y0, 0.0), (4.0, y0 + 0.03, 2.2))                 # costados
        caja(bc, (xf, y1 - 0.03, 0.0), (4.0, y1, 2.2))
        caja(bc, (xf, y0 + 0.03, 2.17), (4.0, y1 - 0.03, 2.2))         # techo
        caja(bc, (xf, y0 + 0.03, 0.0), (4.0, y1 - 0.03, 0.10))         # zocalo
        caja(bc, (3.97, y0 + 0.03, 0.10), (4.0, y1 - 0.03, 2.17))      # fondo
        for z in (0.55, 1.0, 1.45, 1.9):                               # baldas y cajas encima
            caja(bc, (xf + 0.03, y0 + 0.03, z - 0.015), (3.97, y1 - 0.03, z))
            for j in range(3):
                w = 0.26
                ya = y0 + 0.07 + j * 0.30
                h = 0.12 + 0.06 * ((j + k) % 3)
                caja(bk, (xf + 0.08, ya, z), (3.9, ya + w, z + h), mi=(j + k + int(z * 3)) % 3)
        # dos puertas de cristal con marco y tirador
        ym = (y0 + y1) / 2
        for (ya, yb) in ((y0 + 0.03, ym - 0.004), (ym + 0.004, y1 - 0.03)):
            caja(bv, (xf - 0.025, ya, 0.11), (xf - 0.005, ya + 0.03, 2.16))
            caja(bv, (xf - 0.025, yb - 0.03, 0.11), (xf - 0.005, yb, 2.16))
            caja(bv, (xf - 0.025, ya + 0.03, 0.11), (xf - 0.005, yb - 0.03, 0.14))
            caja(bv, (xf - 0.025, ya + 0.03, 2.13), (xf - 0.005, yb - 0.03, 2.16))
            caja(bcr, (xf - 0.017, ya + 0.03, 0.14), (xf - 0.013, yb - 0.03, 2.13))
            yt = yb - 0.06 if ya < ym else ya + 0.06
            tubo(bv, (xf - 0.025, yt, 1.0), (xf - 0.06, yt, 1.0), 0.008, 8)
            tubo(bv, (xf - 0.06, yt, 0.95), (xf - 0.06, yt, 1.25), 0.01, 10)
            tubo(bv, (xf - 0.025, yt, 1.25), (xf - 0.06, yt, 1.25), 0.008, 8)
        choque("armario_%d" % k, (xf - 0.03, y0, 0.0), (4.0, y1, 2.2))
    # cruz verde sobre el armario de en medio
    caja(bcx, (3.43, 1.73, 2.28), (3.46, 1.87, 2.42))
    caja(bcx, (3.43, 1.66, 2.31), (3.46, 1.94, 2.39))
    caja(bc, (3.46, 1.62, 2.24), (4.0, 1.98, 2.46))                    # su caja de luz, en la pared
    pieza("armarios", bc, MT["mueble"], bisel=0.008, seg=2)
    pieza("armarios_puertas", bv, MT["metal"], bisel=0.003, seg=2)
    pieza("armarios_cristal", bcr, MT["cristal"], suave=False)
    pieza("armarios_cajas", bk, cajas_mat, bisel=0.01, seg=2)
    pieza("cruz", bcx, MT["cruz"], bisel=0.004, seg=1)


# ============================================================================================ escaner
def escaner():
    bm_, bl, bb, bt, bc = (bmesh.new() for _ in range(5))
    cx, cy, cz = 2.2, 5.2, 1.05
    anillo(bm_, Vector((cx, cy, cz)), Vector((1, 0, 0)), 0.42, 0.95, 0.62, 64)
    anillo(bl, Vector((cx - 0.312, cy, cz)), Vector((1, 0, 0)), 0.46, 0.50, 0.006, 64)   # aro de luz en la cara
    anillo(bl, Vector((cx + 0.312, cy, cz)), Vector((1, 0, 0)), 0.46, 0.50, 0.006, 64)
    # bancada: plinto bajo el anillo y dos montantes que lo abrazan por los lados
    losa(bb, cx - 0.30, cx + 0.30, cy - 0.70, cy + 0.70, 0.0, cz - 0.95, 0.06)
    for sy in (-1, 1):
        y0, y1 = sorted((cy + sy * 0.955, cy + sy * 1.15))
        losa(bb, cx - 0.28, cx + 0.28, y0, y1, 0.0, cz + 0.10, 0.05)
    # camilla del escaner: tablero que entra por el anillo, sobre una columna fuera de el
    losa(bt, 0.70, 3.40, cy - 0.30, cy + 0.30, 0.78, 0.84, 0.08)
    losa(bc, 0.74, 3.36, cy - 0.27, cy + 0.27, 0.84, 0.92, 0.06)
    losa(bt, 0.95, 1.45, cy - 0.30, cy + 0.30, 0.0, 0.06, 0.08)
    disco(bt, (1.2, cy), 0.12, 0.06, 0.78, 32)
    pieza("escaner_anillo", bm_, MT["blanco"], bisel=0.03, seg=4)
    pieza("escaner_luz", bl, MT["luz_fria"], suave=False)
    pieza("escaner_bancada", bb, MT["estructura"], bisel=0.02, seg=3)
    pieza("escaner_camilla", bt, MT["blanco"], bisel=0.015, seg=3)
    pieza("escaner_colchon", bc, MT["cojin"], bisel=0.025, seg=3)
    choque("escaner", (cx - 0.31, cy - 1.15, 0.0), (cx + 0.31, cy + 1.15, 2.0))
    choque("escaner_camilla", (0.7, cy - 0.3, 0.0), (3.4, cy + 0.3, 0.92))


# ============================================================================================ escritorio y lavabo
def escritorio():
    bd, bs, bp, bv = (bmesh.new() for _ in range(4))
    losa(bd, -1.15, 1.15, 6.35, 6.98, 0.72, 0.76, 0.06)
    for x0, x1 in ((-1.12, -0.62), (0.62, 1.12)):
        losa(bd, x0, x1, 6.40, 6.98, 0.0, 0.72, 0.04)
        for z in (0.12, 0.33, 0.54):
            caja(bp, ((x0 + x1) / 2 - 0.08, 6.385, z + 0.08), ((x0 + x1) / 2 + 0.08, 6.40, z + 0.10))
    # silla: asiento y respaldo acolchados sobre columna y base de cinco patas con ruedas
    losa(bs, -0.25, 0.25, 5.65, 6.15, 0.45, 0.53, 0.12)
    prisma(bs, rect_redondo(-0.22, 0.22, 0.58, 0.98, 0.1), lambda a, b, t: (a, 5.62 + t, b), 0.0, 0.07)
    disco(bp, (0, 5.9), 0.03, 0.08, 0.45, 16)
    caja(bp, (-0.02, 5.6, 0.47), (0.02, 5.66, 0.80))
    for k in range(5):
        a = 2 * math.pi * k / 5
        p = Vector((0.28 * math.cos(a), 5.9 + 0.28 * math.sin(a), 0.07))
        tubo(bp, (0, 5.9, 0.08), p, 0.015, 8)
        bmesh.ops.create_uvsphere(bp, u_segments=10, v_segments=5, radius=0.025, matrix=T(p - Vector((0, 0, 0.045))))
    # pantalla mural con marco
    prisma(bd, rect_redondo(-1.05, 1.05, 1.25, 2.20, 0.06), lambda a, b, t: (a, 7.0 - t, b), 0.0, 0.05)
    v = [bv.verts.new((a, 6.948, b)) for (a, b) in ((-0.98, 1.31), (0.98, 1.31), (0.98, 2.14), (-0.98, 2.14))]
    bv.faces.new(v)
    pieza("escritorio", bd, MT["mueble"], bisel=0.012, seg=3)
    pieza("silla", bs, MT["cojin"], bisel=0.03, seg=3)
    pieza("escritorio_herrajes", bp, MT["metal"], bisel=0.003, seg=1)
    o = pieza("pantalla_mural", bv, MT["pantalla"], suave=False)
    uv_plano(o, Vector((1, 0, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, "enfermeria_mural")
    choque("escritorio", (-1.15, 6.35, 0.0), (1.15, 7.0, 0.76))


def lavabo():
    bm_, bc, bp = bmesh.new(), bmesh.new(), bmesh.new()
    losa(bm_, 2.05, 3.15, 0.0, 0.52, 0.0, 0.84, 0.04)
    losa(bc, 2.02, 3.18, 0.0, 0.56, 0.84, 0.90, 0.05)
    # pila: un cuenco ovalado que asoma un poco de la encimera
    pts = [(2.6 + 0.24 * math.cos(2 * math.pi * k / 32), 0.28 + 0.16 * math.sin(2 * math.pi * k / 32)) for k in range(32)]
    prisma(bc, pts, lambda a, b, t: (a, b, t), 0.90, 0.905)
    # grifo de codo, dispensadores en la pared
    tubo(bp, (2.6, 0.04, 0.905), (2.6, 0.04, 1.15), 0.016, 12)
    tubo(bp, (2.6, 0.04, 1.15), (2.6, 0.20, 1.15), 0.014, 12)
    tubo(bp, (2.6, 0.20, 1.15), (2.6, 0.20, 1.10), 0.012, 12)
    caja(bp, (2.66, 0.02, 1.0), (2.82, 0.04, 1.01))                    # palanca de codo
    for x in (2.15, 2.95):
        losa(bm_, x - 0.07, x + 0.07, 0.0, 0.10, 1.15, 1.42, 0.03)
        caja(bp, (x - 0.02, 0.09, 1.16), (x + 0.02, 0.11, 1.19))
    for x in (2.2, 3.0):
        caja(bp, (x - 0.08, 0.517, 0.70), (x + 0.08, 0.53, 0.72))
    pieza("lavabo_mueble", bm_, MT["blanco"], bisel=0.012, seg=3)
    pieza("lavabo_encimera", bc, MT["ceramica"], bisel=0.015, seg=3)
    pieza("lavabo_herrajes", bp, MT["metal"], bisel=0.002, seg=1)
    choque("lavabo", (2.02, 0.0, 0.0), (3.18, 0.56, 0.9))


def camara():
    c = bpy.data.objects.new(PREFIJO + "camara", bpy.data.cameras.new(PREFIJO + "camara"))
    COL.objects.link(c)
    c.data.lens = 14
    c.location = ORIGEN + Vector((3.2, 0.7, 1.7))
    c.rotation_euler = (math.radians(84), 0, math.radians(48))


def main():
    muros(MUROS, (-4.2, 4.2, -0.2, 7.2), MT["suelo"], MT["techo"])
    puerta_bolsillo("entrada", (-4.2, -0.1), (4.2, -0.1), 0.2, 3.6, 4.8, 2.15)
    cojines(CARAS, MT["cojin"])
    cornisa([(-4, 4, 0, 7)], MT["mueble"])
    luz_area("luz_sala", (0, 3.5), 5.0, 4.0, 260, (1.0, 0.85, 0.7))
    # la cornisa ilumina el techo: luz de area mirando hacia arriba, a la altura de la cornisa
    o = luz_area("luz_techo", (0, 3.5), 7.4, 6.4, 180, (1.0, 0.82, 0.62), z=2.56)
    o.rotation_euler = (math.pi, 0, 0)
    camillas()
    armarios()
    escaner()
    escritorio()
    lavabo()
    camara()


if not globals().get("SOLO_HERRAMIENTAS"):
    main()
