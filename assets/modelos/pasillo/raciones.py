# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Raciones de comida de a bordo (coleccion `raciones`, x = 350): catalogo para las expendedoras gratuitas de la
cafeteria y para una mecanica posterior. Habra al menos 100 tipos (ids 1 a 100); por ahora se modelan los 20
primeros. Cada racion tiene tres objetos con `racion_id` y `racion`:

- `rac_NNN_envase`: lata o sobre con el color de la racion.
- `rac_NNN_plato`: el plato, cuenco o copa donde se sirve.
- `rac_NNN_comida`: la comida servida, apoyada en el plato.

Se colocan en una rejilla de 5 x 4 (0,6 m entre raciones), con el envase delante y el plato detras.
"""
import bpy, bmesh, math, random
from mathutils import Vector, Matrix

SOLO_HOSPITAL = True
_H = bpy.path.abspath("//hospital.py")
exec(compile(open(_H, encoding="utf-8").read(), _H, "exec"))

# colores de la comida
C = {
    "carne": (0.35, 0.16, 0.08), "salsa_marron": (0.42, 0.2, 0.08), "zanahoria": (0.95, 0.42, 0.05),
    "arroz": (0.95, 0.93, 0.86), "curry": (0.9, 0.55, 0.08), "garbanzo": (0.85, 0.7, 0.4),
    "pesto": (0.35, 0.55, 0.12), "pasta": (0.95, 0.8, 0.45), "verde": (0.2, 0.6, 0.15), "rojo": (0.8, 0.1, 0.06),
    "azafran": (0.98, 0.78, 0.2), "teriyaki": (0.45, 0.2, 0.05), "tomate": (0.75, 0.15, 0.06),
    "queso": (0.98, 0.88, 0.5), "miso": (0.8, 0.62, 0.38), "tofu": (0.96, 0.95, 0.88), "alubia": (0.4, 0.08, 0.06),
    "lenteja": (0.4, 0.28, 0.12), "caldo": (0.7, 0.45, 0.2), "fideo": (0.96, 0.88, 0.6), "seta": (0.55, 0.42, 0.3),
    "tortilla": (0.98, 0.8, 0.35), "fruta": (0.55, 0.08, 0.35), "pure": (0.97, 0.92, 0.75),
    "cuscus": (0.93, 0.8, 0.5), "alga": (0.1, 0.3, 0.15), "calabaza": (0.95, 0.5, 0.08), "avena": (0.88, 0.8, 0.65),
    "soja": (0.45, 0.3, 0.15), "pan": (0.85, 0.6, 0.3), "pescado": (0.95, 0.9, 0.82), "patata": (0.95, 0.82, 0.4),
    "leche": (0.98, 0.96, 0.9), "canela": (0.55, 0.3, 0.12), "guisante": (0.4, 0.75, 0.2),
}

# id, nombre, envase, color del envase, recipiente, base (forma, color), trozos [(forma, color, cuantos, tamano)]
# formas de base: domo, salsa, liquido, bloque, cuna, filete, crema; trozos: esfera, cubo, tira, tubo, fideo
RACIONES = (
    (1, "Estofado de ternera", "lata", (0.75, 0.12, 0.05), "cuenco", ("liquido", "salsa_marron"),
     [("cubo", "carne", 9, 0.022), ("cubo", "zanahoria", 7, 0.014)]),
    (2, "Curry de garbanzos", "lata", (1.0, 0.6, 0.0), "llano", ("domo", "arroz"),
     [("salsa", "curry", 1, 0.07), ("esfera", "garbanzo", 14, 0.008)]),
    (3, "Pasta al pesto", "lata", (0.1, 0.65, 0.15), "llano", ("salsa", "pesto"),
     [("tubo", "pasta", 30, 0.007), ("esfera", "verde", 6, 0.005)]),
    (4, "Arroz con verduras", "lata", (1.0, 0.9, 0.1), "llano", ("domo", "arroz"),
     [("cubo", "zanahoria", 10, 0.008), ("esfera", "guisante", 14, 0.006), ("cubo", "rojo", 6, 0.008)]),
    (5, "Pollo teriyaki", "lata", (0.55, 0.25, 0.05), "llano", ("domo", "arroz"),
     [("cubo", "teriyaki", 10, 0.02), ("esfera", "tofu", 10, 0.003)]),
    (6, "Lasana vegetal", "lata", (0.9, 0.3, 0.45), "llano", ("bloque", "pasta"),
     [("salsa", "tomate", 1, 0.05), ("cubo", "queso", 6, 0.01)]),
    (7, "Sopa de miso", "sobre", (0.95, 0.75, 0.45), "cuenco", ("liquido", "miso"),
     [("cubo", "tofu", 8, 0.014), ("tira", "alga", 6, 0.03), ("esfera", "verde", 8, 0.004)]),
    (8, "Chili de alubias", "sobre", (0.9, 0.05, 0.05), "cuenco", ("liquido", "tomate"),
     [("esfera", "alubia", 22, 0.008), ("cubo", "carne", 6, 0.01)]),
    (9, "Guiso de lentejas", "sobre", (0.15, 0.25, 0.85), "cuenco", ("liquido", "lenteja"),
     [("esfera", "lenteja", 40, 0.004), ("cubo", "zanahoria", 8, 0.01)]),
    (10, "Ramen de setas", "sobre", (0.0, 0.7, 0.75), "cuenco", ("liquido", "caldo"),
     [("fideo", "fideo", 9, 0.0025), ("cubo", "seta", 6, 0.016), ("tira", "alga", 3, 0.04)]),
    (11, "Tortilla de patata", "sobre", (0.6, 0.85, 0.1), "llano", ("cuna", "tortilla"), []),
    (12, "Compota de fruta", "sobre", (0.65, 0.1, 0.7), "copa", ("crema", "fruta"),
     [("esfera", "rojo", 6, 0.008)]),
    (13, "Pure con albondigas", "lata", (0.85, 0.55, 0.3), "llano", ("domo", "pure"),
     [("esfera", "carne", 5, 0.017), ("salsa", "salsa_marron", 1, 0.045)]),
    (14, "Cuscus con verduras", "sobre", (0.95, 0.65, 0.2), "llano", ("domo", "cuscus"),
     [("esfera", "guisante", 12, 0.006), ("cubo", "calabaza", 8, 0.01)]),
    (15, "Paella de algas", "lata", (0.98, 0.45, 0.1), "llano", ("salsa", "azafran"),
     [("tira", "alga", 10, 0.03), ("esfera", "guisante", 10, 0.006), ("cubo", "rojo", 6, 0.01)]),
    (16, "Crema de calabaza", "sobre", (0.95, 0.4, 0.0), "cuenco", ("liquido", "calabaza"),
     [("cubo", "pan", 7, 0.012)]),
    (17, "Gachas de avena", "sobre", (0.8, 0.7, 0.45), "copa", ("crema", "avena"),
     [("esfera", "fruta", 5, 0.008), ("cubo", "canela", 4, 0.004)]),
    (18, "Hamburguesa de soja", "lata", (0.45, 0.6, 0.2), "llano", ("filete", "soja"),
     [("cubo", "patata", 10, 0.01), ("esfera", "guisante", 8, 0.006)]),
    (19, "Pescado con patatas", "lata", (0.2, 0.45, 0.85), "llano", ("filete", "pescado"),
     [("cubo", "patata", 12, 0.013), ("esfera", "verde", 5, 0.005)]),
    (20, "Arroz con leche", "sobre", (0.95, 0.95, 0.85), "copa", ("crema", "leche"),
     [("cubo", "canela", 8, 0.004)]),
)
TOTAL_PREVISTO = 100                    # ids 21 a 100 reservados para las raciones que faltan


def torno(bm, perfil, seg=40, mi=0, c=(0.0, 0.0), z=0.0, s=1.0):
    """Solido de revolucion de un perfil cerrado [(r, z)] alrededor del eje vertical en c."""
    anillos = []
    for k in range(seg):
        a = 2 * math.pi * k / seg
        anillos.append([bm.verts.new((c[0] + s * r * math.cos(a), c[1] + s * r * math.sin(a), z + s * h)) for (r, h) in perfil])
    n = len(perfil)
    for k in range(seg):
        A, B = anillos[k], anillos[(k + 1) % seg]
        for i in range(n):
            j = (i + 1) % n
            f = bm.faces.new((A[i], A[j], B[j], B[i]))
            f.material_index = mi


PLATO_LLANO = [(0.001, 0.0), (0.065, 0.0), (0.072, 0.006), (0.13, 0.022), (0.128, 0.026), (0.075, 0.012), (0.001, 0.012)]
CUENCO = [(0.001, 0.0), (0.04, 0.0), (0.046, 0.006), (0.086, 0.03), (0.1, 0.066), (0.095, 0.068), (0.081, 0.036),
          (0.04, 0.012), (0.001, 0.012)]
COPA = [(0.001, 0.0), (0.035, 0.0), (0.035, 0.008), (0.012, 0.014), (0.012, 0.04), (0.06, 0.06), (0.07, 0.1),
        (0.066, 0.102), (0.056, 0.064), (0.012, 0.048), (0.001, 0.048)]
SUPERFICIE = {"llano": (0.012, 0.075), "cuenco": (0.045, 0.082), "copa": (0.088, 0.062)}   # z y radio utiles


def base_comida(bm, forma, cx, cy, rec, mi):
    """Devuelve la z de la cara de arriba de la comida."""
    z, r = SUPERFICIE[rec]
    if forma == "liquido":                          # llena el cuenco hasta z siguiendo la pared
        torno(bm, [(0.001, 0.012), (0.04, 0.012), (0.08, 0.0355), (0.0835, z), (0.001, z)], 40, mi, (cx, cy))
        return z
    if forma == "crema":                            # llena la copa y hace una cupula
        p = [(0.001, 0.048), (0.012, 0.048), (0.055, 0.064)] + [(0.065 * math.cos(a), 0.088 + 0.02 * math.sin(a))
                                                               for a in [math.pi / 2 * (i / 8) for i in range(9)]]
        p[3] = (0.06, 0.088)
        torno(bm, p, 40, mi, (cx, cy))
        return 0.105
    if forma == "domo":
        torno(bm, [(0.001, z)] + [(0.07 * math.cos(a) + 0.001, z + 0.04 * math.sin(a)) for a in [math.pi / 2 * i / 10 for i in range(11)]], 40, mi, (cx, cy))
        return z + 0.032
    if forma == "salsa":
        disco(bm, (cx, cy), 0.085, z, z + 0.006, 40, mi)
        return z + 0.006
    if forma == "bloque":
        losa(bm, cx - 0.055, cx + 0.055, cy - 0.04, cy + 0.04, z, z + 0.045, 0.01, mi)
        return z + 0.045
    if forma == "cuna":                             # porcion de tortilla
        pts = [(0.0, 0.0)] + [(0.09 * math.cos(a), 0.09 * math.sin(a)) for a in [-0.45 + 0.9 * i / 10 for i in range(11)]]
        prisma(bm, pts, lambda a, b, t: (cx - 0.04 + a, cy + b, t), z, z + 0.035, mi)
        return z + 0.035
    if forma == "filete":
        losa(bm, cx - 0.05, cx + 0.04, cy - 0.03, cy + 0.035, z, z + 0.018, 0.022, mi)
        return z + 0.018
    raise ValueError(forma)


def trozos(bm, forma, n, t, cx, cy, ztop, radio, mi, rnd):
    for _ in range(n):
        a, d = rnd.uniform(0, 2 * math.pi), radio * math.sqrt(rnd.random())
        x, y = cx + d * math.cos(a), cy + d * math.sin(a)
        z = ztop
        if forma == "esfera":
            bmesh.ops.create_uvsphere(bm, u_segments=10, v_segments=6, radius=t, matrix=Matrix.Translation((x, y, z + t * 0.3)))
        elif forma == "cubo":
            M = Matrix.Translation((x, y, z + t * 0.2)) @ Matrix.Rotation(rnd.uniform(0, 3), 4, "Z") @ Matrix.Rotation(rnd.uniform(-0.4, 0.4), 4, "X")
            bmesh.ops.create_cube(bm, size=t, matrix=M)
        elif forma == "tira":
            b = rnd.uniform(0, math.pi)
            tubo(bm, (x - t / 2 * math.cos(b), y - t / 2 * math.sin(b), z + 0.002), (x + t / 2 * math.cos(b), y + t / 2 * math.sin(b), z + 0.002), 0.003, 6)
        elif forma == "tubo":                       # macarron corto
            b = rnd.uniform(0, math.pi)
            tubo(bm, (x - 0.012 * math.cos(b), y - 0.012 * math.sin(b), z + t), (x + 0.012 * math.cos(b), y + 0.012 * math.sin(b), z + t), t, 10)
        elif forma == "fideo":                      # fideo ondulado que cruza el cuenco
            b = rnd.uniform(0, math.pi)
            u, w = Vector((math.cos(b), math.sin(b), 0)), Vector((-math.sin(b), math.cos(b), 0))
            o = Vector((cx, cy, z + 0.002)) + w * rnd.uniform(-0.04, 0.04)
            tubo_camino(bm, [o + u * (s * 0.065) + w * (0.008 * math.sin(s * 9)) for s in [-1 + 2 * i / 20 for i in range(21)]], t, False, 6, mi, 0)
            continue
    return


def con_mi(bm, mi, fn):
    n0 = len(bm.faces)
    fn()
    for f in list(bm.faces)[n0:]:
        f.material_index = mi


def envase(bm_color, bm_metal, bm_blanco, tipo, x, y):
    """Envase de tamano MRE: lata de 11 x 16 cm o sobre de pie de 18 x 25 x 5 cm."""
    if tipo == "lata":
        disco(bm_metal, (x, y), 0.053, 0.0, 0.007, 40)
        disco(bm_color, (x, y), 0.055, 0.007, 0.155, 40)
        disco(bm_metal, (x, y), 0.053, 0.155, 0.162, 40)
        tubo_camino(bm_metal, [Vector((x + 0.051 * math.cos(a), y + 0.051 * math.sin(a), 0.163)) for a in [2 * math.pi * k / 40 for k in range(40)]], 0.0025, True, 6, 0, 0)
    else:                                           # sobre de pie con fuelle en la base
        prisma(bm_color, rect_redondo(x - 0.09, x + 0.09, 0.0, 0.25, 0.025), lambda a, b, t: (a, y + t, b), -0.025, 0.025)
        caja(bm_blanco, (x - 0.085, y - 0.0255, 0.21), (x + 0.085, y - 0.025, 0.225))     # franja de abrir
        caja(bm_blanco, (x - 0.06, y - 0.0255, 0.08), (x + 0.06, y - 0.025, 0.16))        # etiqueta


def main_raciones():
    modulo("raciones", "rac_", 350.0)
    porcelana = mat("porcelana", (0.95, 0.94, 0.92), 0.15)
    metal = mat("acero_inox", (0.75, 0.75, 0.74), 0.25, metal=1.0)
    blanco = mat("etiqueta_blanca", (0.96, 0.96, 0.94), 0.5)
    mats_comida = {k: mat("comida_" + k, v, 0.45 if k not in ("caldo", "miso", "tomate", "calabaza", "salsa_marron", "lenteja") else 0.15)
                   for k, v in C.items()}
    for (rid, nom, tipo, col, rec, base, extra) in RACIONES:
        i, j = (rid - 1) % 5, (rid - 1) // 5
        x, y = -1.2 + 0.6 * i, 0.5 + 0.6 * j
        rnd = random.Random(rid)
        etiqueta = "%03d_" % rid
        bc, bm_, bb, bp, bf = (bmesh.new() for _ in range(5))
        envase(bc, bm_, bb, tipo, x, y - 0.16)
        perfil = {"llano": PLATO_LLANO, "cuenco": CUENCO, "copa": COPA}[rec]
        torno(bp, perfil, 48, 0, (x, y + 0.1))
        usados = [base[1]] + [c for (_, c, _, _) in extra]
        orden = list(dict.fromkeys(usados))
        ztop = base_comida(bf, base[0], x, y + 0.1, rec, orden.index(base[1]))
        r_util = SUPERFICIE[rec][1] * (0.55 if base[0] in ("domo", "bloque", "filete", "cuna", "crema") else 0.75)
        for (forma, cn, n, t) in extra:
            mi = orden.index(cn)
            if forma == "salsa":
                con_mi(bf, mi, lambda: disco(bf, (x, y + 0.1), t * 0.8, ztop - 0.012, ztop + 0.004, 32))
                continue
            con_mi(bf, mi, lambda: trozos(bf, forma, n, t, x, y + 0.1, ztop, r_util, mi, rnd))
        objs = [
            pieza(etiqueta + "envase", bc, mat("envase_%03d" % rid, col, 0.3), bisel=0.0),
            pieza(etiqueta + "envase_metal", bm_, metal, bisel=0.0) if bm_.faces else None,
            pieza(etiqueta + "envase_etiqueta", bb, blanco, bisel=0.0) if bb.faces else None,
            pieza(etiqueta + "plato", bp, porcelana, bisel=0.0),
            pieza(etiqueta + "comida", bf, [mats_comida[k] for k in orden], bisel=0.0),
        ]
        for o in objs:
            if o is not None:
                o["racion_id"] = rid
                o["racion"] = nom
                o["envase"] = tipo
    o = luz_area("luz_catalogo", (0.0, 1.4), 4.0, 4.0, 400, (1.0, 0.95, 0.9))
    o.location.z = 2.0


main_raciones()
