# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Rampa del pasillo acolchado (estilo v2), con dos caminos: escalera a babor y rampa libre a estribor.

Se ejecuta dentro de Blender con pasillo_prototipo.blend abierto, despues de esquina.py (usa sus mallas densas
`densa_*`; si no estan, las hace). Crea la coleccion `rampa`, en x = 14:

- `rampa_curva`: el eje del suelo en el plano YZ: llano, subida en coseno (la pendiente empieza y acaba en cero) y
  llano. Sube SUBIDA en LARGO_SUBIDA.
- Los modulos (copias de las piezas del modulo 0, densas) doblados sobre la curva con un modificador Curve, como el
  codo: el tubo entero sube, con sus cuadernas, cojines, rejillas y zocalos.
- Estribor (x de 0 a 1,1): la rampa libre es la propia pasarela doblada, con tiras de goma antideslizante.
- Babor (x de -1,08 a -0,06): escalera de N_PELDANOS. Cada peldano apoya sobre la rampa (su base sigue el suelo, no
  lo atraviesa): huella llana, tabica vertical, nariz redondeada con goma y una luz calida bajo la nariz.
- En medio (x = 0), una barandilla: postes con pie atornillado y un pasamanos acolchado de un solo tramo, que baja en
  curva hasta el suelo en los dos extremos.
- Cajas de choque toscas `choque_rampa_*` en `choques`: el suelo de la rampa por tramos girados, una caja por
  peldano, techo y paredes.

Volver a ejecutarlo rehace la coleccion.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

LIB = bpy.path.abspath("//pasillo_lib.py")
exec(compile(open(LIB, encoding="utf-8").read(), LIB, "exec"))

PASO = 2.0
# Cifras por defecto (la rampa corta). Otro script puede cambiarlas definiendo PARAMS_RAMPA antes de ejecutar este
# (asi hace rampa_piso.py): nombre de la coleccion y prefijo, origen, subida, largo y peldanos.
_P = globals().get("PARAMS_RAMPA", {})
NOMBRE = _P.get("nombre", "rampa")
ORIGEN = Vector(_P.get("origen", (14.0, 0.0, 0.0)))
LLANO = 2.0                  # llano antes y despues de la subida
LARGO_SUBIDA = _P.get("largo", 8.0)     # en planta
SUBIDA = _P.get("subida", 1.2)          # m: pendiente maxima pi/2 * subida / largo (1,2 en 8: 0,236, 13 grados)
N_PELDANOS = _P.get("peldanos", 8)      # tabicas de 15 cm
N_MODULOS = int(round((2 * LLANO + LARGO_SUBIDA) / 2.0))
ESC_X = (-1.08, -0.06)       # la escalera, entre el canto de goma de babor y la barandilla
BARANDA_ALTO = 0.95
APOYO = 0.013               # la pasarela tiene 12 mm de alto: los peldanos apoyan encima, sin hundirse

T = Matrix.Translation
PROPS = ("width", "segments", "limit_method", "angle_limit", "harden_normals", "keep_sharp", "profile",
         "levels", "render_levels", "mode", "weight", "thickness")


def M(n):
    return bpy.data.materials[n]


def preparar():
    col = bpy.data.collections.get(NOMBRE)
    if col:
        for o in list(col.objects):
            bpy.data.objects.remove(o)
    else:
        col = bpy.data.collections.new(NOMBRE)
        bpy.context.scene.collection.children.link(col)
    for o in list(bpy.data.collections["choques"].objects):
        if o.name.startswith("choque_" + NOMBRE + "_"):
            bpy.data.objects.remove(o)
    for cu in list(bpy.data.curves):
        if cu.users == 0 and cu.name.startswith(NOMBRE + "_curva"):
            bpy.data.curves.remove(cu)
    return col


COL = preparar()


def zsuelo(y):
    """Altura del suelo en el eje, en planta (y desde el principio del primer llano)."""
    if y <= LLANO:
        return 0.0
    if y >= LLANO + LARGO_SUBIDA:
        return SUBIDA
    u = (y - LLANO) / LARGO_SUBIDA
    return SUBIDA * (1 - math.cos(math.pi * u)) / 2


def pendiente(y):
    if y <= LLANO or y >= LLANO + LARGO_SUBIDA:
        return 0.0
    u = (y - LLANO) / LARGO_SUBIDA
    return SUBIDA * math.pi / (2 * LARGO_SUBIDA) * math.sin(math.pi * u)


def y_de_altura(z):
    """La y (en la subida) donde el suelo esta a la altura z."""
    u = math.acos(1 - 2 * z / SUBIDA) / math.pi
    return LLANO + u * LARGO_SUBIDA


def modulo0():
    return [o for o in bpy.data.objects if (o.name.endswith("_0") or o.name.endswith("_0_b")) and o.type == "MESH"
            and o.users_collection and o.users_collection[0].name == "pasillo_prototipo"]


def densa(me):
    """Como en esquina.py: la malla partida a lo largo, para que el Curve la doble sin trozos rectos."""
    d = bpy.data.meshes.get("densa_" + me.name)
    if d:
        return d
    bm = bmesh.new()
    bm.from_mesh(me)
    for k in list(range(-1, 7)) + list(range(8, 40, 2)):
        geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
        bmesh.ops.bisect_plane(bm, geom=geom, plane_co=(0, k * 0.05, 0), plane_no=(0, 1, 0), dist=1e-5)
    d = bpy.data.meshes.new("densa_" + me.name)
    bm.to_mesh(d)
    bm.free()
    for m in me.materials:
        d.materials.append(m)
    return d


def copia(nombre, src, matriz, malla=None):
    o = bpy.data.objects.new(nombre, malla or src.data)
    COL.objects.link(o)
    o.matrix_world = matriz
    for m in src.modifiers:
        nm = o.modifiers.new(m.name, m.type)
        for p in PROPS:
            if hasattr(m, p):
                try:
                    setattr(nm, p, getattr(m, p))
                except Exception:
                    pass
    return o


def pieza(nombre, bm, mats, bisel=0.0, seg=3, suave=True):
    o = objeto(nombre, bm, mats, COL, bisel=bisel, segmentos=seg, suave=suave)
    o.matrix_world = T(ORIGEN)
    return o


def caja_choque(nombre, lo, hi, matriz):
    col = bpy.data.collections["choques"]
    bm = bmesh.new()
    caja(bm, lo, hi)
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(nombre, me)
    col.objects.link(o)
    o.matrix_world = matriz
    mat = bpy.data.materials.get("choque")
    if mat:
        me.materials.append(mat)
    o.display_type = "WIRE"
    o.hide_render = True


# ============================================================================================ el tubo doblado
def tubo_doblado():
    cu = bpy.data.curves.new(NOMBRE + "_curva", "CURVE")
    cu.dimensions = "3D"
    cu.twist_mode = "Z_UP"
    sp = cu.splines.new("POLY")
    total = 2 * LLANO + LARGO_SUBIDA
    n = 160
    sp.points.add(n)
    for k in range(n + 1):
        y = total * k / n
        sp.points[k].co = (0.0, y, zsuelo(y), 1.0)
        sp.points[k].tilt = math.pi / 2       # como en el codo: sin esto el Curve cambia X por Z
    guia = bpy.data.objects.new(NOMBRE + "_curva", cu)
    COL.objects.link(guia)
    guia.matrix_world = T(ORIGEN)
    guia.hide_render = True
    for k in range(N_MODULOS):
        for src in modulo0():
            me = src.data if src.name.startswith("cuaderna") else densa(src.data)
            o = copia(NOMBRE + "_m%d_%s" % (k, src.name), src, T(ORIGEN) @ T((0, k * PASO, 0)) @ src.matrix_world, me)
            m = o.modifiers.new("subida", "CURVE")
            m.object = guia
            m.deform_axis = "POS_Y"
            o.modifiers.move(len(o.modifiers) - 1, 0)
    # cuaderna de cierre al final, a la altura de arriba
    for nm in ("cuaderna_0", "cuaderna_parachoques_0"):
        src = bpy.data.objects[nm]
        copia(NOMBRE + "_%s_fin" % nm[:-2], src, T(ORIGEN) @ T((0, N_MODULOS * PASO + 0.06, SUBIDA)) @ src.matrix_world)
    # luces de prueba
    for k in range(N_MODULOS):
        y = (k + 0.5) * PASO
        for suf, srcn, z in (("luz", "prueba_luz_0", 3.15), ("relleno", "prueba_techo_0", 2.6)):
            s = bpy.data.objects.get(srcn)
            if s:
                o = bpy.data.objects.new(NOMBRE + "_%s_%d" % (suf, k), s.data)
                COL.objects.link(o)
                o.location = ORIGEN + Vector((0, y, zsuelo(y) + z))


# ============================================================================================ escalera
def perfil_peldano(y0, y1, ztop, r=0.035, n=6):
    """Contorno (y, z) de un peldano: tabica en y0, huella llana a ztop hasta y1, y la base siguiendo el suelo
    (apoyada encima de la pasarela). La nariz va redondeada (radio r)."""
    pts = [(y0, zsuelo(y0) + APOYO)]
    for k in range(n + 1):                    # nariz: de la tabica a la huella
        a = math.radians(180 - 90 * k / n)
        pts.append((y0 + r + r * math.cos(a), ztop - r + r * math.sin(a)))
    pts.append((y1, ztop))
    m = max(2, int((y1 - y0) / 0.05))
    for k in range(m + 1):                    # base: de atras hacia delante, sobre el suelo
        y = y1 - (y1 - y0) * k / m
        if k == m:
            break
        pts.append((y, zsuelo(y) + APOYO))
    return pts


def extruir_x(bm, pts, x0, x1, mi=0):
    """Extruye un contorno (y, z) a lo largo de x, con tapas."""
    a = [bm.verts.new((x0, y, z)) for (y, z) in pts]
    b = [bm.verts.new((x1, y, z)) for (y, z) in pts]
    n = len(pts)
    for i in range(n):
        f = bm.faces.new((a[i], b[i], b[(i + 1) % n], a[(i + 1) % n]))
        f.material_index = mi
    bm.faces.new(list(reversed(a))).material_index = mi
    bm.faces.new(b).material_index = mi


def escalera():
    h = SUBIDA / N_PELDANOS
    bp, bg, bl = bmesh.new(), bmesh.new(), bmesh.new()
    x0, x1 = ESC_X
    for k in range(1, N_PELDANOS + 1):
        y0 = y_de_altura((k - 1) * h) if k > 1 else LLANO
        y1 = y_de_altura(k * h) if k < N_PELDANOS else LLANO + LARGO_SUBIDA
        ztop = k * h
        extruir_x(bp, perfil_peldano(y0, y1, ztop), x0, x1)
        # goma antideslizante: una banda en la huella, junto a la nariz, con estrias
        for j in range(4):
            yy = y0 + 0.05 + j * 0.03
            caja(bg, (x0 + 0.04, yy, ztop), (x1 - 0.04, yy + 0.018, ztop + 0.004))
        # luz calida bajo la nariz, metida en la tabica
        caja(bl, (x0 + 0.06, y0 - 0.002, ztop - 0.075), (x1 - 0.06, y0 + 0.004, ztop - 0.06))
    pieza(NOMBRE + "_peldanos", bp, M("estructura_calida"), bisel=0.012, seg=3)
    pieza(NOMBRE + "_peldanos_goma", bg, M("goma_calida"), bisel=0.002, seg=1)
    pieza(NOMBRE + "_peldanos_luz", bl, M("luz_calida"), suave=False)
    caja_choques_escalera(h)


def caja_choques_escalera(h):
    x0, x1 = ESC_X
    for k in range(1, N_PELDANOS + 1):
        y0 = y_de_altura((k - 1) * h) if k > 1 else LLANO
        y1 = y_de_altura(k * h) if k < N_PELDANOS else LLANO + LARGO_SUBIDA
        caja_choque("choque_" + NOMBRE + "_peldano_%d" % k, (x0, y0, zsuelo(y0) - 0.1), (x1, y1, k * h), T(ORIGEN))


# ============================================================================================ rampa libre
def goma_rampa():
    """Tiras de goma antideslizante en la rampa de estribor, cada 40 cm, siguiendo el suelo."""
    bm = bmesh.new()
    y = LLANO + 0.3
    while y < LLANO + LARGO_SUBIDA - 0.2:
        a = math.atan(pendiente(y))
        R = T((0.55, y, zsuelo(y) + 0.003)) @ Matrix.Rotation(a, 4, "X")
        caja(bm, (-0.45, -0.03, 0.0), (0.45, 0.03, 0.005), M=R)
        y += 0.4
    pieza(NOMBRE + "_goma", bm, M("goma_calida"), bisel=0.002, seg=1)


# ============================================================================================ barandilla
def barandilla():
    """Barandilla en el eje: postes con pie atornillado y un pasamanos acolchado de un solo tramo que baja en curva
    hasta el suelo en los dos extremos."""
    bpost, bpm, bpie = bmesh.new(), bmesh.new(), bmesh.new()
    ya, yb = LLANO - 0.4, LLANO + LARGO_SUBIDA + 0.4
    # el pasamanos: sube del suelo en ya, sigue el suelo a BARANDA_ALTO y vuelve a bajar en yb
    r = 0.35
    pts = []
    for k in range(9):                        # bajada de entrada: cuarto de circulo
        a = math.radians(180 - 90 * k / 8)
        pts.append(Vector((0, ya + r + r * math.cos(a), zsuelo(ya) + 0.06 + (BARANDA_ALTO - 0.06 - r) + r * math.sin(a))))
    n = 80
    for k in range(1, n):
        y = ya + r + (yb - ya - 2 * r) * k / n
        pts.append(Vector((0, y, zsuelo(y) + BARANDA_ALTO)))
    for k in range(9):
        a = math.radians(90 - 90 * k / 8)
        pts.append(Vector((0, yb - r + r * math.cos(a), zsuelo(yb) + 0.06 + (BARANDA_ALTO - 0.06 - r) + r * math.sin(a))))
    tubo_camino(bpm, pts, 0.032, False, 16, 0, 2)
    for p in (pts[0], pts[-1]):               # remates redondos en los pies
        bmesh.ops.create_uvsphere(bpm, u_segments=16, v_segments=8, radius=0.032, matrix=T(p))
    # postes cada ~1,2 m, del pie al pasamanos
    npost = max(2, int((yb - ya - 2 * r - 0.3) / 1.2) + 1)
    ys = [ya + r + 0.15 + i * (yb - ya - 2 * r - 0.3) / (npost - 1) for i in range(npost)]
    for y in ys:
        z0 = zsuelo(y)
        tubo(bpost, (0, y, z0 + 0.02), (0, y, z0 + BARANDA_ALTO - 0.02), 0.025, 16)
        # pie: plato redondo atornillado, inclinado con el suelo
        a = math.atan(pendiente(y))
        R = T((0, y, z0)) @ Matrix.Rotation(a, 4, "X")
        bmesh.ops.create_cone(bpie, cap_ends=True, segments=32, radius1=0.07, radius2=0.06, depth=0.02,
                              matrix=R @ T((0, 0, 0.01)))
        for j in range(4):
            q = math.radians(45 + 90 * j)
            perno(bpie, (R @ Vector((0.045 * math.cos(q), 0.045 * math.sin(q), 0.02))), (R.to_3x3() @ Vector((0, 0, 1))),
                  r=0.008, h=0.005, mi=1)
    for p in (pts[0], pts[-1]):               # pies de los extremos
        bmesh.ops.create_cone(bpie, cap_ends=True, segments=32, radius1=0.07, radius2=0.06, depth=0.02,
                              matrix=T((0, p.y, zsuelo(p.y) + 0.01)))
    pieza(NOMBRE + "_baranda_postes", bpost, M("metal_calido"), bisel=0.004, seg=2)
    pieza(NOMBRE + "_baranda_pasamanos", bpm, M("vivo_cuero"))
    pieza(NOMBRE + "_baranda_pies", bpie, [M("estructura_calida"), M("metal_calido")], bisel=0.004, seg=2)


# ============================================================================================ choques
def choques():
    O = T(ORIGEN)
    total = 2 * LLANO + LARGO_SUBIDA
    n = 12
    for k in range(n):
        y0, y1 = total * k / n, total * (k + 1) / n
        ym = (y0 + y1) / 2
        a = math.atan(pendiente(ym))
        R = O @ T((0, ym, zsuelo(ym))) @ Matrix.Rotation(a, 4, "X")
        lf = (y1 - y0) / 2 / math.cos(a) + 0.02
        caja_choque("choque_" + NOMBRE + "_suelo_%d" % k, (0.0, -lf, -0.4), (2.0, lf, 0.0), R)
        caja_choque("choque_" + NOMBRE + "_suelo_b_%d" % k, (-2.0, -lf, -0.4), (0.0, lf, 0.0), R)
        caja_choque("choque_" + NOMBRE + "_techo_%d" % k, (-2.0, -lf, 3.05), (2.0, lf, 3.8), R)
        caja_choque("choque_" + NOMBRE + "_babor_%d" % k, (-2.45, -lf, 0.0), (-1.62, lf, 3.0), R)
        caja_choque("choque_" + NOMBRE + "_estribor_%d" % k, (1.62, -lf, 0.0), (2.45, lf, 3.0), R)
    caja_choque("choque_" + NOMBRE + "_baranda", (-0.05, LLANO - 0.4, 0.0), (0.05, LLANO + LARGO_SUBIDA + 0.4, SUBIDA + 1.0), O)


def main():
    tubo_doblado()
    escalera()
    goma_rampa()
    barandilla()
    choques()


main()
