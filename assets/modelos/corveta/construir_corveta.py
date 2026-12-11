# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Corveta humana (docs/naves/01-corveta.md) para Nebulosa: casco ligero, normal y pesado.
#
# Se ejecuta sin abrir Blender a mano:
#     blender --background --factory-startup --python construir_corveta.py
# Por defecto escribe los tres .gltf y sus .bin en game/assets/modelos (corveta_ligera.gltf, corveta.gltf,
# corveta_pesada.gltf). Con la variable de entorno EPSILON_DESTINO, en otra carpeta; con EPSILON_VARIANTES
# (por ejemplo "normal"), solo esas. Las texturas son las de la nave inicial: el glTF las nombra con la
# misma ruta (texturas/...) y no se copian.
#
# Ejes de Blender, en metros reales: proa a +Y, arriba +Z, babor a -X, origen a media eslora (en el
# motor, proa a +Z). Las piezas se reparten en las 15 zonas por el principio del nombre (ZoneOfPart,
# HullZones.cpp): evitar «port», «ring», «core», «bow», «engine» dentro de otros nombres («soporte»
# contiene «port» y cambiaria el lado de un radiador: se escribe «apoyo»).
# Anclajes: nodos vacios hp_torreta_N con +Z hacia fuera del casco y los extras tipo/ranura/base
# («ligera»: la base de torreta pequeña de la corveta no admite armas pesadas).

import bpy, bmesh, math, os, sys
from mathutils import Vector

SOLO_FUNCIONES = True
RAIZ = r"C:\Users\Admin\Desktop\PROYECTO EPLSILON-0\EpsilonEngine"
exec(open(RAIZ + r"\assets\modelos\estacion_origami\construir_estacion.py", encoding="utf-8").read())

DESTINO = os.environ.get("EPSILON_DESTINO", RAIZ + r"\game\assets\modelos")
ELEGIDAS = [v for v in os.environ.get("EPSILON_VARIANTES", "ligera,normal,pesada").split(",") if v]

# Tabla de parametros: todo lo demas sale de las cifras de la normal (300 m) escaladas.
#   sl: escala de las longitudes (eslora/300)   sw: escala de los anchos de casco y tanques
#   rr: radio del anillo   rw: ancho de los anillos (babor, estribor)   rad: escala de los paneles
#   radio: radio de los radios   torretas: anclajes   costillas: blindaje de cabeza y tanques
VARIANTES = {
    "ligera": dict(archivo="corveta_ligera.gltf", sl=250 / 300, sw=0.85, rr=60.0, rw=(9.0, 7.0), rad=0.7,
                   radio=0.65, torretas=2, costillas=False),
    "normal": dict(archivo="corveta.gltf", sl=1.0, sw=1.0, rr=66.0, rw=(10.0, 8.0), rad=1.0,
                   radio=0.9, torretas=2, costillas=False),
    "pesada": dict(archivo="corveta_pesada.gltf", sl=400 / 300, sw=1.25, rr=74.0, rw=(12.0, 9.0), rad=1.4,
                   radio=1.2, torretas=3, costillas=True),
}

MATS_EXTRA = ["ceramica_ablativa", "casco_puente", "tobera_hex", "escape", "emisor_azul", "ventanal_puente",
              "acero_blindaje", "luces_anillo", "ventana_luz"]

def materiales_corveta():
    nombres = MATS_NAVE + MATS_EXTRA
    falta = [m for m in nombres if m not in bpy.data.materials]
    with bpy.data.libraries.load(SHIP_BLEND, link=False) as (src, dst):
        dst.materials = [m for m in src.materials if m in falta]
    for m in nombres:
        assert m in bpy.data.materials, "falta el material " + m

# ---------------------------------------------------------------- geometria
def ring_el(y, rx, rz, cx=0.0, cz=0.0, n=20, p=2.0):
    """Seccion (super)elipse perpendicular al eje Y, p = 2 elipse, mayor = mas cuadrada."""
    pts = []
    for k in range(n):
        t = 2 * math.pi * k / n
        c, s = math.cos(t), math.sin(t)
        pts.append(Vector((cx + rx * math.copysign(abs(c) ** (2 / p), c), y,
                           cz + rz * math.copysign(abs(s) ** (2 / p), s))))
    return pts

def body(bm, uvl, st, n=20, p=2.0, tile=14.0, caps=True):
    """Casco por secciones: lista de (y, rx, rz[, cx, cz])."""
    loft(bm, uvl, [ring_el(*s[:3], *(s[3:5] if len(s) > 3 else (0.0, 0.0)), n=n, p=p) for s in st],
         cap0=caps, cap1=caps, tile=tile)

def lerp_st(st, y):
    """(rx, rz) del casco en la estacion y (lista ordenada por y creciente)."""
    if y <= st[0][0]: return st[0][1], st[0][2]
    for a, b in zip(st, st[1:]):
        if y <= b[0]:
            t = (y - a[0]) / (b[0] - a[0]); return a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t
    return st[-1][1], st[-1][2]

def aro_y(bm, uvl, yc, ancho, ro, prof, segs=48, tile=14.0):
    """Anillo de eje Y: seccion rectangular achaflanada cerrada, de radio exterior ro y profundidad prof."""
    ri, c = ro - prof, 0.8
    s = [(-ancho / 2, ri), (-ancho / 2, ro - c), (-ancho / 2 + c, ro), (ancho / 2 - c, ro), (ancho / 2, ro - c), (ancho / 2, ri), (-ancho / 2, ri)]
    loft(bm, uvl, [circle((0, yc + dy, 0), (0, 1, 0), r, segs) for dy, r in s], cap0=False, cap1=False, tile=tile)

def coleccion(nombre):
    global COL
    COL = bpy.data.collections.new(nombre); bpy.context.scene.collection.children.link(COL)
    root = bpy.data.objects.new(nombre, None); COL.objects.link(root)
    return root

# ---------------------------------------------------------------- la nave
def construir(var, P):
    sl, sw = P["sl"], P["sw"]
    Y = lambda v: v * sl
    root = coleccion(var)
    M = {}   # nombre de pieza -> (malla)

    def pieza(nombre, mat, f):
        bm, uvl = bm_new(); f(bm, uvl)
        M[nombre] = mesh_from("corveta_" + nombre, bm, mat)

    # --- cabeza (platillo en gota de 62 m x 20 m en la normal), proa y puente
    cab = [(Y(92), 7 * sw, 6 * sw), (Y(97), 19 * sw, 8 * sw), (Y(106), 31 * sw, 10 * sw), (Y(118), 29 * sw, 9.4 * sw),
           (Y(128), 22 * sw, 7.6 * sw), (Y(134), 13 * sw, 4.2 * sw)]
    pieza("puente_platillo", "casco_blanco", lambda bm, u: body(bm, u, cab, n=28, p=2.2, tile=16.0))
    pieza("puente_franja", "franja_aviso", lambda bm, u: body(bm, u, [(Y(105.2), 31.15 * sw, 10.15 * sw), (Y(106.8), 31.15 * sw, 10.15 * sw)], n=28, p=2.2, caps=False))
    pieza("puente_cuello", "casco_blanco", lambda bm, u: body(bm, u, [(Y(78), 4.2, 4.2), (Y(86), 5.2 * sw, 5.0 * sw), (Y(93), 8 * sw, 6.5 * sw)], n=16))
    zc = 6.0 * sw
    cy = Y(120)
    pieza("puente_cupula", "casco_puente", lambda bm, u: lathe_z(bm, u, [(9 * sw, 0), (9 * sw, 5.0), (7.8 * sw, 7.0), (4.6 * sw, 8.6), (0.5, 9.2)], segs=28, c=(0, cy, zc)))
    def ventanal(bm, u):
        r0 = 9.2 * sw
        rings = []
        for k in range(13):
            a = math.radians(90 - 48 + 96 * k / 12)
            ur = Vector((math.cos(a), math.sin(a), 0)); pc = Vector((0, cy, 0)) + ur * r0
            rings.append([pc + ur * dx + Vector((0, 0, z)) for dx, z in ((0.25, zc + 0.6), (0.25, zc + 5.1), (-0.25, zc + 5.1), (-0.25, zc + 0.6))])
        loft(bm, u, rings, tile=4.0, smooth=False)
    pieza("puente_ventanal", "ventanal_puente", ventanal)
    pieza("proa_escudo", "ceramica_ablativa", lambda bm, u: body(bm, u, [(Y(134), 13 * sw, 4.2 * sw), (Y(141), 9.5 * sw, 3.1 * sw), (Y(146), 4.5 * sw, 1.6 * sw), (Y(148), 1.6, 0.8)], n=20, tile=10.0))
    pieza("proa_emisor", "emisor_azul", lambda bm, u: cyl(bm, u, (0, Y(147), 0), (0, Y(150), 0), 1.0, 10, r1=0.35))

    # --- bases de torreta (10 m de radio, como la ficha) y anclajes
    zt = lambda y: lerp_st(cab, y)[1]
    yb = Y(97)
    pieza("puente_ranura_torreta_1", "montaje_torreta", lambda bm, u: (cyl(bm, u, (0, yb, 3.0), (0, yb, zt(yb) + 0.8), 10.0 * sw, 20, tile=4.0)))
    pieza("puente_ranura_torreta_2", "montaje_torreta", lambda bm, u: (cyl(bm, u, (0, yb, -3.0), (0, yb, -zt(yb) - 0.8), 10.0 * sw, 20, tile=4.0)))

    # --- atraque: collarin octogonal en la panza, con compuerta y cuatro garras
    ya = Y(116); za = lerp_st(cab, ya)[1]
    def atraque(bm, u):
        cyl(bm, u, (0, ya, -za + 4.0), (0, ya, -za - 1.6), 9.0 * sw, 8, tile=4.0)
    pieza("puente_bahia_atraque", "metal_gris", atraque)
    pieza("puente_bahia_compuerta", "compuerta_carga", lambda bm, u: cyl(bm, u, (0, ya, -za - 1.6), (0, ya, -za - 1.9), 5.4 * sw, 8, tile=4.0))
    def garras(bm, u):
        for k in range(4):
            a = math.radians(45 + 90 * k)
            c = Vector((math.cos(a) * 8.4 * sw, ya + math.sin(a) * 8.4 * sw, -za - 1.2))
            box(bm, u, c, 0.9, 0.9, 0.9, 3.0)
    pieza("puente_bahia_garras", "franja_negra", garras)

    # --- luces de navegacion
    def navegacion(sx, mat, nombre):
        rx = lerp_st(cab, Y(106))[0]
        x = sx * (rx + 1.7)
        pieza(f"puente_luz_{nombre}", mat, lambda bm, u: box(bm, u, (x, Y(106), 0), 0.6, 0.6, 0.6, 1.0))
        pieza(f"puente_luz_{nombre}_apoyo", "metal_gris", lambda bm, u: box(bm, u, (sx * (rx + 0.5), Y(106), 0), 0.9, 0.45, 0.35, 1.0))
    navegacion(-1, "luz_roja", "babor")
    navegacion(1, "luz_verde", "estribor")

    # --- espina: eje, cuello, cojinetes de los anillos, torre de sensores y balizas
    rr = P["rr"]
    ys = (Y(10), Y(-16))
    rw = P["rw"]
    pieza("espina_central", "casco_blanco", lambda bm, u: cyl(bm, u, (0, Y(100), 0), (0, Y(-30), 0), 4.0 * sw, 14, tile=10.0))
    def cojinetes(bm, u):
        for yc, w in zip(ys, rw): cyl(bm, u, (0, yc - w / 2 - 3, 0), (0, yc + w / 2 + 3, 0), 8.0 * sw, 18, tile=6.0)
    pieza("espina_cojinete", "metal_gris", cojinetes)
    yt = Y(72)
    def torre(bm, u):
        cyl(bm, u, (0, yt, 3.5 * sw), (0, yt, 15.0), 1.1, 8, tile=4.0)
        cyl(bm, u, (0, yt, 15.0), (0, yt, 18.0), 3.2, 14, tile=4.0)
        cyl(bm, u, (0, yt + 3.4, 17.0), (0, yt + 3.9, 17.0), 2.4, 12, tile=4.0)
    pieza("espina_torre_sensores", "casco_blanco", torre)
    pieza("espina_torre_sensores_bridas", "metal_gris", lambda bm, u: cyl(bm, u, (0, yt, 3.4 * sw), (0, yt, 5.5), 2.6, 10, tile=4.0))
    pieza("espina_baliza_dorsal", "luz_blanca", lambda bm, u: box(bm, u, (0, yt, 18.9), 0.7, 0.7, 0.7, 1.0))
    yv = Y(40)
    pieza("espina_baliza_ventral", "luz_blanca", lambda bm, u: box(bm, u, (0, yv, -8.2), 0.7, 0.7, 0.7, 1.0))
    pieza("espina_baliza_ventral_mastil", "metal_gris", lambda bm, u: cyl(bm, u, (0, yv, -3.6 * sw), (0, yv, -7.6), 0.5, 6, tile=3.0))

    # --- bodegas: dos tanques opuestos
    for i, sgn in ((1, 1), (2, -1)):
        cz = sgn * 24.0 * sw; r = 6.8 * sw
        y0, y1 = Y(32), Y(60)
        pieza(f"bodega_{i}", "casco_blanco", lambda bm, u, cz=cz, r=r: body(bm, u, [(y0, r * 0.45, r * 0.45, 0, cz), (y0 + 2.5, r, r, 0, cz), (y1 - 2.5, r, r, 0, cz), (y1, r * 0.45, r * 0.45, 0, cz)], n=20, tile=8.0))
        def herrajes(bm, u, cz=cz, sgn=sgn, r=r):
            for yy in (y0 + 5.0, y1 - 5.0):
                box(bm, u, (0, yy, sgn * (4.0 * sw + (abs(cz) - r - 4.0 * sw) / 2 + 1.0)), 1.1, 1.3, (abs(cz) - r - 4.0 * sw) / 2 + 1.5, 3.0)
        pieza(f"bodega_{i}_herrajes", "metal_gris", herrajes)
        pieza(f"bodega_{i}_compuerta", "compuerta_carga", lambda bm, u, cz=cz, r=r: box(bm, u, (r - 0.2, (y0 + y1) / 2, cz), 0.4, 5.0 * sl, 3.4 * sw, 3.0))
        def marco(bm, u, cz=cz, r=r):
            x = r + 0.1; ym = (y0 + y1) / 2; h = 5.4 * sl; v = 3.8 * sw
            box(bm, u, (x, ym, cz + v), 0.6, h, 0.35, 2.0); box(bm, u, (x, ym, cz - v), 0.6, h, 0.35, 2.0)
            box(bm, u, (x, ym + h, cz), 0.6, 0.35, v, 2.0); box(bm, u, (x, ym - h, cz), 0.6, 0.35, v, 2.0)
        pieza(f"bodega_{i}_marco", "metal_gris", marco)
        pieza(f"bodega_{i}_luces", "luz_blanca", lambda bm, u, cz=cz, r=r: (box(bm, u, (r + 0.6, (y0 + y1) / 2 - 7.0 * sl, cz + sgn * 5.0 * sw), 0.4, 0.5, 0.4, 1.0), box(bm, u, (r + 0.6, (y0 + y1) / 2 + 7.0 * sl, cz + sgn * 5.0 * sw), 0.4, 0.5, 0.4, 1.0)))
        if P["costillas"]:
            def costillas(bm, u, cz=cz, r=r):
                for k in range(4):
                    yy = y0 + 6.0 + k * (y1 - y0 - 12.0) / 3
                    cyl(bm, u, (0, yy - 0.7, cz), (0, yy + 0.7, cz), r + 0.5, 20, tile=4.0)
            pieza(f"bodega_{i}_blindaje", "acero_blindaje", costillas)

    # --- nucleo y popa
    ys_n = [(Y(-30), 12 * sw, 10 * sw), (Y(-34), 20 * sw, 15 * sw), (Y(-90), 20 * sw, 15 * sw), (Y(-100), 14 * sw, 11 * sw)]
    pieza("nucleo_modulo_popa", "casco_blanco", lambda bm, u: body(bm, u, ys_n[::-1], n=24, p=3.0, tile=16.0))
    pieza("nucleo_blindaje_popa", "acero_blindaje", lambda bm, u: body(bm, u, [(Y(-99), 14.6 * sw, 11.6 * sw), (Y(-103), 14.6 * sw, 11.6 * sw)], n=24, p=3.0))
    def motor(prefix, x, z, escala=1.0):
        r = 4.5 * sw * escala
        pieza(prefix + "_motor", "metal_gris", lambda bm, u: cyl(bm, u, (x, Y(-100), z), (x, Y(-128), z), r, 16, tile=5.0))
        pieza(prefix + "_tobera", "tobera_hex", lambda bm, u: cyl(bm, u, (x, Y(-128), z), (x, Y(-149), z), r, 16, tile=5.0, r1=r * 1.35))
        pieza(prefix + "_escape", "escape", lambda bm, u: cyl(bm, u, (x, Y(-149), z), (x, Y(-149.4), z), r * 1.3, 16, tile=3.0))
    motor("nucleo_motor_principal", 0.0, 9.0 * sw)
    motor("gondola_babor", -11.0 * sw, -5.5 * sw)
    motor("gondola_estribor", 11.0 * sw, -5.5 * sw)
    def rcs(bm, u):
        for sx in (-1, 1):
            for sz in (-1, 1): box(bm, u, (sx * (20 * sw + 0.7), Y(-42), sz * 6.0 * sw), 0.8, 1.6, 1.0, 2.0)
    pieza("nucleo_rcs", "metal_gris", rcs)
    pieza("nucleo_antena", "metal_gris", lambda bm, u: (cyl(bm, u, (-8 * sw, Y(-62), 15 * sw), (-8 * sw, Y(-62), 15 * sw + 9.0), 0.3, 6, tile=3.0), cyl(bm, u, (-8 * sw, Y(-62), 15 * sw + 9.0), (-8 * sw, Y(-62), 15 * sw + 9.6), 1.1, 10, tile=3.0)))
    if P["torretas"] >= 3:
        yb3 = Y(-55); zt3 = 15.0 * sw
        pieza("nucleo_ranura_torreta_3", "montaje_torreta", lambda bm, u: cyl(bm, u, (0, yb3, zt3 - 3.0), (0, yb3, zt3 + 0.8), 10.0 * sw, 20, tile=4.0))

    # --- radiadores: dos paneles solares a popa
    s = P["rad"]
    for lado, sx in (("babor", -1), ("estribor", 1)):
        hx, hy = 9.0 * s, 15.0 * s
        x0 = sx * (20 * sw + 5.0 + hx); ym = Y(-80)
        pieza(f"radiador_{lado}", "panel_solar_celulas", lambda bm, u: box(bm, u, (x0, ym, 0.2), hx, hy, 0.15, 6.0))
        def dorso(bm, u):
            box(bm, u, (x0, ym, -0.3), hx, hy, 0.35, 6.0)
            for k in (-1, 0, 1): box(bm, u, (x0, ym + k * hy * 0.55, -0.9), hx, 0.4, 0.4, 3.0)
        pieza(f"radiador_{lado}_dorso", "metal_gris", dorso)
        pieza(f"radiador_{lado}_mastil", "metal_gris", lambda bm, u: box(bm, u, (sx * (20 * sw + 2.5), ym, -0.3), 2.5, 1.2, 0.9, 3.0))
        pieza(f"radiador_{lado}_apoyo", "metal_gris", lambda bm, u: box(bm, u, (sx * (20 * sw + 5.2), ym, -0.3), 0.6, 2.2, 1.2, 3.0))

    # --- anillos contrarrotatorios (rotor1 = babor, camarotes; rotor2 = estribor, invernadero)
    for k, (yc, w) in enumerate(zip(ys, rw), start=1):
        pre = f"rotor{k}_anillo"
        pieza(f"{pre}_banda", "anillo_blanco", lambda bm, u: aro_y(bm, u, yc, w, rr, 4.2, segs=64))
        pieza(f"{pre}_luces", "luces_anillo", lambda bm, u: cyl(bm, u, (0, yc - w * 0.18, 0), (0, yc + w * 0.18, 0), rr + 0.12, 64, tile=6.0, caps=False))
        pieza(f"{pre}_cubo", "metal_gris", lambda bm, u: cyl(bm, u, (0, yc - w / 2 + 0.5, 0), (0, yc + w / 2 - 0.5, 0), 9.0 * sw, 18, tile=6.0))
        def radios(bm, u, yc=yc, w=w):
            ri = rr - 4.2; hub = 9.0 * sw; sp = 5.0 * sl
            for phi in (0.0, math.pi):
                d = Vector((math.cos(phi), 0, math.sin(phi)))
                for dy in (-1, 1):
                    cyl(bm, u, d * hub + Vector((0, yc + dy * w * 0.35, 0)), d * (ri + 0.4) + Vector((0, yc + dy * w * 0.12, 0)), P["radio"], 6, tile=4.0)
        pieza(f"{pre}_radios", "metal_gris", radios)
        def uniones(bm, u, yc=yc):
            ri = rr - 4.2
            for phi in (0.0, math.pi):
                d = Vector((math.cos(phi), 0, math.sin(phi)))
                box(bm, u, d * (ri - 0.2) + Vector((0, yc, 0)), 1.6, w * 0.3, 1.6, 3.0)
        pieza(f"{pre}_uniones", "metal_gris", uniones)
        for j, phi in enumerate((math.pi / 2, 3 * math.pi / 2), start=1):
            d = Vector((math.cos(phi), 0, math.sin(phi)))
            pieza(f"{pre}_baliza_{j}", "luz_blanca", lambda bm, u, d=d: box(bm, u, d * (rr + 1.9) + Vector((0, yc, 0)), 0.6, 0.6, 0.6, 1.0))
            pieza(f"{pre}_baliza_apoyos_{j}", "metal_gris", lambda bm, u, d=d: box(bm, u, d * (rr + 0.6) + Vector((0, yc, 0)), 0.9, 0.7, 0.9, 1.0))

    # --- costillas de blindaje de la cabeza (solo la pesada)
    if P["costillas"]:
        def cost(bm, u):
            for yy in (Y(101), Y(111), Y(121)):
                rx, rz = lerp_st(cab, yy)
                body(bm, u, [(yy - 0.8, rx * 1.025, rz * 1.04), (yy + 0.8, rx * 1.025, rz * 1.04)], n=28, p=2.2, caps=False)
        pieza("puente_blindaje_costillas", "acero_blindaje", cost)

    # --- objetos
    for nombre, me in M.items():
        obj(nombre, me, root)
    def ancla(nombre, loc, rot, extras):
        o = bpy.data.objects.new(nombre, None); COL.objects.link(o); o.parent = root
        o.empty_display_size = 6.0; o.location = loc; o.rotation_euler = rot
        for k, v in extras.items(): o[k] = v
    ancla("hp_torreta_1", (0, yb, zt(yb) + 0.8), (0, 0, 0), dict(tipo="torreta", ranura=1, base="ligera"))
    ancla("hp_torreta_2", (0, yb, -zt(yb) - 0.8), (math.pi, 0, 0), dict(tipo="torreta", ranura=2, base="ligera"))
    if P["torretas"] >= 3:
        ancla("hp_torreta_3", (0, Y(-55), 15.0 * sw + 0.8), (0, 0, 0), dict(tipo="torreta", ranura=3, base="ligera"))
    ancla("atraque", (0, ya, -za - 1.9), (math.pi, 0, 0), {})
    return root, M

# ---------------------------------------------------------------- exportacion
def exportar(root, archivo):
    bpy.ops.object.select_all(action="DESELECT")
    for o in COL.all_objects: o.select_set(True)
    bpy.context.view_layer.objects.active = root
    bpy.ops.export_scene.gltf(filepath=os.path.join(DESTINO, archivo), export_format="GLTF_SEPARATE",
                              use_selection=True, export_texture_dir="texturas", export_yup=True,
                              export_apply=True, export_animations=False, export_extras=True)
    print("Exportado", archivo)

def medir(M):
    lo = Vector((1e9,) * 3); hi = Vector((-1e9,) * 3); tris = 0
    for me in M.values():
        tris += sum(len(p.vertices) - 2 for p in me.polygons)
        for v in me.vertices:
            for i in range(3): lo[i] = min(lo[i], v.co[i]); hi[i] = max(hi[i], v.co[i])
    return lo, hi, tris

bpy.ops.wm.read_factory_settings(use_empty=True)
materiales_corveta()
for var in ELEGIDAS:
    P = VARIANTES[var]
    root, M = construir(var, P)
    lo, hi, tris = medir(M)
    print(f"{var}: eslora {hi.y - lo.y:.1f} m, ancho {hi.x - lo.x:.1f} m, alto {hi.z - lo.z:.1f} m, {len(M)} piezas, {tris} triangulos")
    exportar(root, P["archivo"])
    for o in list(COL.all_objects): bpy.data.objects.remove(o, do_unlink=True)   # los nombres no se repiten con sufijo
    for me in list(bpy.data.meshes): bpy.data.meshes.remove(me)
    bpy.data.collections.remove(COL)
