# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Esclusa del pasillo acolchado (estilo v2), como micromodulo que se pone entre dos modulos cualesquiera.

Se ejecuta dentro de Blender con pasillo_prototipo.blend abierto. Crea:

- `micro_esclusa`: la biblioteca, en el origen y excluida de la vista. Mide LARGO = 3,68 m a lo largo de y:
  su cuaderna (0 .. 0,25), el mamparo exterior (0,30 .. 0,90), la camara (un modulo entero, de 1,0 a 3,0) y el
  mamparo interior (3,02 .. 3,62), pegado a la cuaderna del modulo siguiente (en y = LARGO).
- `esclusa`: una instancia de muestra en x = 56, con un modulo normal antes y otro despues.

Mamparos de 60 cm: dos chapas que llenan la seccion del pasillo, con un hueco cuadrado (esquinas de 10 cm de radio,
1,5 x 2,0 m, brazola de 20 cm) y una cavidad entre ellas donde se esconde la puerta.
Puerta: una losa de 24 cm que corre de lado (hacia estribor, DESLIZA m) dentro del mamparo. Sus cantos entran 5 cm
en las ranuras de los cuatro lados del hueco. El origen de la losa (`esclusa_hoja_a` / `_b`) esta en su centro, con
la propiedad `desliza` (metros en +X al abrir).
Mecanismos pesados, en cada cara: marco de acero, tres cerrojos con su cilindro hidraulico (a babor), una viga
motriz arriba con su motor, nervios en la losa y franjas de aviso en su canto.
Camara: rejillas hexagonales en las dos paredes (absorben y presurizan el aire), con un pleno que brilla detras y un
marco acolchado que tapa el corte de los cojines; pantalla de estado y baliza sobre cada puerta, y un panel a
estribor en cada cara de cada mamparo (manometro, ciclo, parada y piloto con la propiedad `estado`).
Cajas de choque toscas `choque_esclusa_*` dentro del micromodulo (cada instancia lleva las suyas).

Volver a ejecutarlo rehace las dos colecciones.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

LIB = bpy.path.abspath("//pasillo_lib.py")
exec(compile(open(LIB, encoding="utf-8").read(), LIB, "exec"))

PASO = 2.0
LARGO = 3.93
MAMPAROS = {"a": (0.30, 0.90), "b": (3.27, 3.87)}
Y_CAMARA = 1.25
PIEL = 0.10                          # grosor de cada chapa del mamparo
HUECO = (-0.75, 0.75, 0.20, 2.20)    # x0, x1, z0, z1
R_ESQ = 0.10
LOSA = 0.24
ENTRA = 0.05                         # lo que entra la losa en las ranuras
DESLIZA = 0.80                       # cada hoja corre esto hacia su lado
REJILLA_Y = (0.55, 1.65)             # en el modulo de la camara
REJILLA_TH = (-20.0, 21.0)           # la rejilla, en angulo sobre la pared (como las filas de cojines)
REJILLA_Z = tuple(1.5 + 1.95 * math.sin(math.radians(t)) for t in REJILLA_TH)   # 0,83 .. 2,20
ORIGEN_MUESTRA = Vector((56.0, 0.0, 0.0))

T = Matrix.Translation
PROPS = ("width", "segments", "limit_method", "angle_limit", "harden_normals", "keep_sharp", "profile",
         "levels", "render_levels", "mode", "weight", "thickness")


def M(n):
    return bpy.data.materials[n]


def vaciar(nombre):
    col = bpy.data.collections.get(nombre)
    if col:
        for o in list(col.objects):
            bpy.data.objects.remove(o)
    else:
        col = bpy.data.collections.new(nombre)
        bpy.context.scene.collection.children.link(col)
    return col


LIBC = vaciar("micro_esclusa")
MUESTRA = vaciar("esclusa")
for me in list(bpy.data.meshes):
    if me.name.startswith("esclusa_corte_") and me.users == 0:
        bpy.data.meshes.remove(me)


def material(nombre, color, rough=0.4, metal=0.0, emit=None, fuerza=0.0):
    m = bpy.data.materials.get(nombre)
    if m:
        return m
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = color
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emit:
        b.inputs["Emission Color"].default_value = emit
        b.inputs["Emission Strength"].default_value = fuerza
    return m


def pieza(nombre, bm, mats, bisel=0.0, seg=3, suave=True):
    return objeto(nombre, bm, mats, LIBC, bisel=bisel, segmentos=seg, suave=suave)


def copia(nombre, src, matriz, malla=None, col=None):
    o = bpy.data.objects.new(nombre, malla or src.data)
    (col or LIBC).objects.link(o)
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


def modulo0():
    return [o for o in bpy.data.objects if (o.name.endswith("_0") or o.name.endswith("_0_b")) and o.type == "MESH"
            and o.users_collection and o.users_collection[0].name == "pasillo_prototipo"]


def base_de(o):
    return o.name[:-2] if o.name.endswith("_0") else o.name[:-4]


# ============================================================================================ geometria comun
def pared(z):
    """Pared de estribor a la altura z: (x, normal hacia dentro en xz)."""
    if z <= 0.382:
        return 1.95 - 0.107 * z / 0.382, Vector((-1.0, 0.28)).normalized()
    lo, hi = -35.0, 90.0
    for _ in range(40):
        mid = (lo + hi) / 2
        if elipse(mid)[0].y < z:
            lo = mid
        else:
            hi = mid
    p, n = elipse((lo + hi) / 2)
    return p.x, n


def contorno_seccion(margen=0.06):
    der = [(1.95 - 0.107 * s + margen, 0.382 * s) for s in (0.0, 0.5)]
    for k in range(41):
        th = -35.0 + 125.0 * k / 40
        p, n = elipse(th)
        der.append((p.x - n.x * margen, p.y - n.y * margen))
    izq = [(-x, z) for (x, z) in reversed(der)]
    return [(x, max(0.0, z)) for (x, z) in der] + [(x, max(0.0, z)) for (x, z) in izq[1:]] + [(0.0, -0.001)]


def rect_redondo(a0, a1, b0, b1, r, n=6):
    pts = []
    for (ca, cb, g0) in ((a1 - r, b0 + r, -90), (a1 - r, b1 - r, 0), (a0 + r, b1 - r, 90), (a0 + r, b0 + r, 180)):
        for k in range(n + 1):
            g = math.radians(g0 + 90 * k / n)
            pts.append((ca + r * math.cos(g), cb + r * math.sin(g)))
    return pts


def rayo(contorno, c, d):
    mejor = 1e9
    n = len(contorno)
    for i in range(n):
        a, b = Vector(contorno[i]), Vector(contorno[(i + 1) % n])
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


def cortar(bm, co, no):
    geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
    ret = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=co, plane_no=no, dist=1e-5, clear_inner=True)
    corte = [e for e in ret["geom_cut"] if isinstance(e, bmesh.types.BMEdge) and e.is_valid and e.is_boundary]
    if corte:
        try:
            bmesh.ops.holes_fill(bm, edges=corte, sides=0)
        except Exception:
            pass


def juntar(destino, bm):
    tmp = bpy.data.meshes.new("_tmp")
    bm.to_mesh(tmp)
    bm.free()
    destino.from_mesh(tmp)
    bpy.data.meshes.remove(tmp)


# ============================================================================================ mamparo y puerta
# Cada puerta va en la cara del mamparo que da a la camara. d: distancia desde esa cara hacia la camara.
# Hojas: d 0,015 .. 0,175. Viga: d 0 .. 0,12, z 2,42 .. 2,62. Riel en su cara: d 0,12 .. 0,15, z 2,50 .. 2,54.
# Ruedas: d 0,135 .. 0,165. Placas de los carros: d 0,175 .. 0,195. Correa sobre la viga: z 2,63 .. 2,66.
HOJA_D = (0.015, 0.175)
HOJA_Z = (0.115, 2.30)
SOLAPE = 0.08                        # lo que cada hoja pisa el marco del hueco
VIGA_Z = (2.42, 2.62)
POLEA_X = 1.45
JUNTA = 0.006                        # junta de goma en los cantos de las hojas


def hoja_x(lado):
    """Hoja de babor (lado -1) o de estribor (+1), cerrada: (x0, x1)."""
    x0, x1, _, _ = HUECO
    return (x0 - SOLAPE, -JUNTA) if lado < 0 else (JUNTA, x1 + SOLAPE)


def mamparo(et):
    ya, yb = MAMPAROS[et]
    x0, x1, z0, z1 = HUECO
    cont = contorno_seccion()
    hueco = rect_redondo(x0, x1, z0, z1, R_ESQ)
    C = Vector(((x0 + x1) / 2, (z0 + z1) / 2))
    bm = bmesh.new()
    nf = 128
    anillos = []
    for k in range(nf):
        a = 2 * math.pi * k / nf
        d = Vector((math.cos(a), math.sin(a)))
        anillos.append((C + d * rayo(hueco, C, d), C + d * rayo(cont, C, d)))
    for (y0, y1) in ((ya, ya + PIEL), (yb - PIEL, yb)):
        a0 = [bm.verts.new((p.x, y0, p.y)) for (p, q) in anillos]
        b0 = [bm.verts.new((q.x, y0, q.y)) for (p, q) in anillos]
        a1 = [bm.verts.new((p.x, y1, p.y)) for (p, q) in anillos]
        b1 = [bm.verts.new((q.x, y1, q.y)) for (p, q) in anillos]
        for k in range(nf):
            k2 = (k + 1) % nf
            bm.faces.new((a0[k], b0[k], b0[k2], a0[k2]))
            bm.faces.new((a1[k], a1[k2], b1[k2], b1[k]))
            bm.faces.new((a0[k], a0[k2], a1[k2], a1[k]))
            bm.faces.new((b0[k], b1[k], b1[k2], b0[k2]))
    # forro del hueco entre las dos chapas: un tunel cerrado
    s0, s1 = ya + PIEL, yb - PIEL
    caja(bm, (x0 - 0.12, s0, z0 - 0.15), (x1 + 0.12, s1, z0))
    caja(bm, (x0 - 0.12, s0, z1), (x1 + 0.12, s1, z1 + 0.15))
    caja(bm, (x0 - 0.12, s0, z0), (x0, s1, z1))
    caja(bm, (x1, s0, z0), (x1 + 0.12, s1, z1))
    pieza("esclusa_mamparo_" + et, bm, M("estructura_calida"), bisel=0.008, seg=2)
    # la cara de la camara y la de fuera
    if et == "a":
        cara_c, sg_c, cara_f, sg_f = yb, 1, ya, -1
    else:
        cara_c, sg_c, cara_f, sg_f = ya, -1, yb, 1
    puerta(et, cara_c, sg_c)
    marco_fuera("esclusa_fuera_" + et, cara_f, sg_f)


def P(yf, sg, x, d, z):
    return Vector((x, yf + sg * d, z))


def bloque(bm, yf, sg, x0, x1, d0, d1, z0, z1, mi=0):
    a, b = yf + sg * d0, yf + sg * d1
    caja(bm, (x0, min(a, b), z0), (x1, max(a, b), z1), mi=mi)


def puerta(et, yf, sg):
    x0, x1, z0, z1 = HUECO
    n = "esclusa_%s_" % et
    ejeD = Matrix.Rotation(math.radians(90), 4, "X")      # cilindros con el eje en y
    # --- junta de goma alrededor del hueco: el asiento de las hojas
    bj = bmesh.new()
    g = 0.06
    bloque(bj, yf, sg, x0 - g, x1 + g, 0.0, HOJA_D[0], z1, z1 + g)
    bloque(bj, yf, sg, x0 - g, x1 + g, 0.0, HOJA_D[0], z0 - g, z0)
    bloque(bj, yf, sg, x0 - g, x0, 0.0, HOJA_D[0], z0, z1)
    bloque(bj, yf, sg, x1, x1 + g, 0.0, HOJA_D[0], z0, z1)
    pieza(n + "junta", bj, M("goma_calida"), bisel=0.004, seg=2)
    # --- viga, riel y canal de abajo (fijos, atornillados al mamparo)
    bv, bt = bmesh.new(), bmesh.new()
    bloque(bv, yf, sg, -1.72, 1.72, 0.0, 0.12, VIGA_Z[0], VIGA_Z[1])
    bloque(bv, yf, sg, -1.70, 1.70, 0.12, 0.15, 2.50, 2.54, mi=1)                     # riel
    for x in [-1.6 + 0.4 * k for k in range(9)]:
        perno(bt, P(yf, sg, x, 0.12, 2.46), Vector((0, sg, 0)), r=0.012, h=0.006)
        perno(bt, P(yf, sg, x, 0.12, 2.585), Vector((0, sg, 0)), r=0.012, h=0.006)
    # canal guia: fondo, labio de atras y labio de delante
    # (por encima del canto de goma de la pasarela, que llega a 4 cm: el canal va sobre patas)
    bloque(bv, yf, sg, -1.62, 1.62, 0.0, 0.215, 0.045, 0.06)
    bloque(bv, yf, sg, -1.62, 1.62, 0.0, 0.01, 0.06, 0.135)
    bloque(bv, yf, sg, -1.62, 1.62, 0.195, 0.215, 0.06, 0.135)
    for x in (-1.0, -0.4, 0.4, 1.0):                                                       # patas sobre la pasarela, sin tocar el canto
        bloque(bv, yf, sg, x - 0.06, x + 0.06, 0.02, 0.195, 0.012, 0.045)
    for x in (-1.5, -0.9, 0.9, 1.5):
        perno(bt, P(yf, sg, x, 0.035, 0.06), Vector((0, 0, 1)), r=0.012, h=0.006)
        perno(bt, P(yf, sg, x, 0.155, 0.06), Vector((0, 0, 1)), r=0.012, h=0.006)
    bloque(bv, yf, sg, -1.60, 1.60, 0.085, 0.10, 0.06, 0.072, mi=1)                     # riel de abajo
    # refuerzos: cartelas bajo la viga y placas gruesas en sus extremos
    for x in (-1.55, -1.0, -0.5, 0.5, 1.0, 1.55):
        tri = [P(yf, sg, x - 0.008, 0.0, VIGA_Z[0]), P(yf, sg, x - 0.008, 0.10, VIGA_Z[0]), P(yf, sg, x - 0.008, 0.0, VIGA_Z[0] - 0.10)]
        tri2 = [p + Vector((0.016, 0, 0)) for p in tri]
        v = [bv.verts.new(p) for p in tri + tri2]
        for f in ((0, 1, 2), (5, 4, 3), (0, 3, 4, 1), (1, 4, 5, 2), (2, 5, 3, 0)):
            bv.faces.new([v[i] for i in f])
        perno(bt, P(yf, sg, x, 0.005, VIGA_Z[0] - 0.07), Vector((0, sg, 0)), r=0.008, h=0.004)
    for x0_, x1_ in ((-1.78, -1.72), (1.72, 1.78)):
        bloque(bv, yf, sg, x0_, x1_, 0.0, 0.14, VIGA_Z[0] - 0.08, VIGA_Z[1] + 0.02)
        for z in (VIGA_Z[0] - 0.04, VIGA_Z[1] - 0.02):
            perno(bt, P(yf, sg, (x0_ + x1_) / 2, 0.14, z), Vector((0, sg, 0)), r=0.012, h=0.006)
    # --- correa dentada sobre la viga, con su polea loca (babor) y la del motor (estribor)
    bc, bp, bmot = bmesh.new(), bmesh.new(), bmesh.new()
    dc, rp = 0.065, 0.035
    pts = []
    for k in range(13):
        a = math.radians(90 + 180 * k / 12)
        pts.append((-POLEA_X + rp * math.cos(a), dc + rp * math.sin(a)))
    for k in range(13):
        a = math.radians(-90 + 180 * k / 12)
        pts.append((POLEA_X + rp * math.cos(a), dc + rp * math.sin(a)))
    for i in range(len(pts)):
        (xa, da), (xb, db) = pts[i], pts[(i + 1) % len(pts)]
        m = max(1, int(math.hypot(xb - xa, db - da) / 0.1))
        for k in range(m):
            t = k / m
            xx, dd = xa + (xb - xa) * t, da + (db - da) * t
            nx, nd = -(db - da), (xb - xa)
            ln = math.hypot(nx, nd) or 1
            o = 0.004 / ln
            for (u, w) in ((xx - nx * o, dd - nd * o),):
                pass
    # la correa como cinta: un tubo de seccion plana aproximado con tubo_camino fino
    camino = [P(yf, sg, x, d, 2.645) for (x, d) in pts]
    tubo_camino(bc, camino, 0.015, True, 4, 0, 0)
    for x in (-POLEA_X, POLEA_X):
        c = P(yf, sg, x, dc, 2.62)
        bmesh.ops.create_cone(bp, cap_ends=True, segments=32, radius1=rp - 0.004, radius2=rp - 0.004, depth=0.05,
                              matrix=T(c + Vector((0, 0, 0.025))))
        for zz in (2.624, 2.666):
            bmesh.ops.create_cone(bp, cap_ends=True, segments=32, radius1=rp + 0.01, radius2=rp + 0.01, depth=0.006,
                                  matrix=T(P(yf, sg, x, dc, zz)))
    # las poleas son ruedas dentadas: dientes alrededor
    for x in (-POLEA_X, POLEA_X):
        for k in range(18):
            a = 2 * math.pi * k / 18
            c = P(yf, sg, x + (rp + 0.004) * math.cos(a), dc + sg * 0 + (rp + 0.004) * math.sin(a) * sg, 2.645)
            R = T(c) @ Matrix.Rotation(a * (1 if sg > 0 else -1), 4, "Z")
            caja(bp, (-0.005, -0.004, -0.018), (0.005, 0.004, 0.018), M=R)
    # reductora: rueda grande sobre la polea de estribor y pinon del motor, encima
    rg, rpn = 0.058, 0.022
    xg, xp = POLEA_X, POLEA_X - rg - rpn - 0.004
    for (x, r_, nd) in ((xg, rg, 28), (xp, rpn, 11)):
        bmesh.ops.create_cone(bp, cap_ends=True, segments=48, radius1=r_, radius2=r_, depth=0.016,
                              matrix=T(P(yf, sg, x, dc, 2.69)))
        for k in range(nd):
            a = 2 * math.pi * k / nd
            c = P(yf, sg, x + (r_ + 0.004) * math.cos(a), dc + (r_ + 0.004) * math.sin(a) * sg, 2.69)
            caja(bp, (-0.005, -0.004, -0.008), (0.005, 0.004, 0.008), M=T(c) @ Matrix.Rotation(a * (1 if sg > 0 else -1), 4, "Z"))
    tubo(bp, P(yf, sg, xg, dc, 2.62), P(yf, sg, xg, dc, 2.71), 0.012, 16)              # eje comun polea y rueda
    bloque(bv, yf, sg, xp - 0.07, xp + 0.03, 0.005, 0.13, 2.62, 2.628)                  # bancada del motor (no llega a la polea)
    # motor sobre el pinon, con brida
    POLEA_M = xp
    cm = P(yf, sg, POLEA_M, dc, 2.70)
    bmesh.ops.create_cone(bmot, cap_ends=True, segments=32, radius1=0.07, radius2=0.07, depth=0.012, matrix=T(cm + Vector((0, 0, 0.006))))
    bmesh.ops.create_cone(bmot, cap_ends=True, segments=32, radius1=0.06, radius2=0.06, depth=0.19, matrix=T(cm + Vector((0, 0, 0.107))))
    for k in range(6):
        anillo(bmot, cm + Vector((0, 0, 0.04 + 0.025 * k)), Vector((0, 0, 1)), 0.06, 0.068, 0.008, 32)
    for k in range(3):                                                                   # columnas de la brida
        a = 2 * math.pi * k / 3 + 0.5
        tubo(bmot, P(yf, sg, POLEA_M + 0.05 * math.cos(a), dc + 0.05 * math.sin(a) * sg, 2.628),
             P(yf, sg, POLEA_M + 0.05 * math.cos(a), dc + 0.05 * math.sin(a) * sg, 2.70), 0.006, 8)
    pieza(n + "viga", bv, [M("estructura_calida"), M("metal_calido")], bisel=0.01, seg=2)
    pieza(n + "tornillos", bt, M("metal_calido"), bisel=0.002, seg=1)
    pieza(n + "correa", bc, material("aviso_negro", (0.05, 0.045, 0.04, 1), 0.6))
    pieza(n + "poleas", bp, M("metal_calido"), bisel=0.002, seg=1)
    pieza(n + "motor", bmot, M("metal_calido"), bisel=0.003, seg=2)
    # --- las dos hojas, con sus carros, bridas a la correa, zapatas, talones y nervios
    for lado in (-1, 1):
        hoja(et, yf, sg, lado)
    # --- cerrojo: cilindro hidraulico vertical en el centro que baja una cuna entre los talones de las hojas
    bh = bmesh.new()
    dcil = 0.26
    bloque(bh, yf, sg, -0.05, 0.05, 0.12, dcil, 2.56, 2.62)                              # mensula en la viga
    cc = P(yf, sg, 0.0, dcil, 0.0)
    bmesh.ops.create_cone(bh, cap_ends=True, segments=32, radius1=0.045, radius2=0.045, depth=0.40, matrix=T((cc.x, cc.y, 2.60)))
    anillo(bh, Vector((cc.x, cc.y, 2.59)), Vector((0, 0, 1)), 0.045, 0.06, 0.06, 32)    # abrazadera
    tubo(bh, (cc.x, cc.y, 2.37), (cc.x, cc.y, 2.41), 0.02, 16)                           # vastago
    bloque(bh, yf, sg, -0.085, 0.085, 0.18, 0.30, 2.30, 2.37)                            # cuna
    ejeX = Matrix.Rotation(math.radians(90), 4, "Y")
    for zp in (2.76, 2.44):
        bloque(bh, yf, sg, -0.065, -0.035, dcil - 0.022, dcil + 0.022, zp - 0.022, zp + 0.022)          # bloque del puerto
        bmesh.ops.create_cone(bh, cap_ends=True, segments=6, radius1=0.016, radius2=0.016, depth=0.012,
                              matrix=T(P(yf, sg, -0.071, dcil, zp)) @ ejeX)                             # tuerca
        bmesh.ops.create_cone(bh, cap_ends=True, segments=20, radius1=0.012, radius2=0.012, depth=0.02,
                              matrix=T(P(yf, sg, -0.087, dcil, zp)) @ ejeX)                             # espiga
    pieza(n + "cerrojo", bh, M("metal_calido"), bisel=0.004, seg=2)
    # --- unidad hidraulica atornillada al mamparo, con dos latiguillos al cilindro
    bu, bl = bmesh.new(), bmesh.new()
    bloque(bu, yf, sg, -1.25, -0.80, 0.0, 0.12, 2.70, 2.90)
    bmesh.ops.create_cone(bu, cap_ends=True, segments=24, radius1=0.04, radius2=0.04, depth=0.12,
                          matrix=T(P(yf, sg, -1.12, 0.12 + 0.04, 2.80)))                 # deposito
    pieza(n + "unidad_hidraulica", bu, M("estructura_calida"), bisel=0.015, seg=3)
    # detalles de la unidad: tapa atornillada arriba, placa de servicio y nervios delante, abrazaderas del deposito,
    # prensaestopas donde entran latiguillos y cable, y una micro pantalla con su marco
    bd, bk, bpn = bmesh.new(), bmesh.new(), bmesh.new()
    bloque(bd, yf, sg, -1.23, -0.82, 0.01, 0.11, 2.90, 2.912)                            # tapa
    for x in (-1.21, -0.84):
        for d in (0.025, 0.095):
            perno(bk, P(yf, sg, x, d, 2.912), Vector((0, 0, 1)), r=0.006, h=0.003)
    bloque(bd, yf, sg, -1.02, -0.82, 0.12, 0.126, 2.72, 2.89)                            # placa de servicio
    for (x, z) in ((-1.005, 2.735), (-0.835, 2.735), (-1.005, 2.875), (-0.835, 2.875)):
        perno(bk, P(yf, sg, x, 0.126, z), Vector((0, sg, 0)), r=0.005, h=0.003)
    for z in (2.735, 2.755):                                                               # nervios bajo la pantalla
        bloque(bd, yf, sg, -0.99, -0.85, 0.126, 0.132, z - 0.004, z + 0.004)
    for z in (2.755, 2.845):                                                               # abrazaderas del deposito
        anillo(bk, P(yf, sg, -1.12, 0.16, z), Vector((0, 0, 1)), 0.04, 0.046, 0.012, 24)
        bloque(bk, yf, sg, -1.125, -1.115, 0.115, 0.125, z - 0.006, z + 0.006)
    # prensaestopas: tuerca hexagonal y manguito en cada salida
    def puerto(c, eje):
        q = eje.to_track_quat("Z", "Y").to_matrix().to_4x4()
        bmesh.ops.create_cone(bk, cap_ends=True, segments=6, radius1=0.02, radius2=0.02, depth=0.012, matrix=T(c + eje * 0.006) @ q)
        bmesh.ops.create_cone(bk, cap_ends=True, segments=20, radius1=0.015, radius2=0.013, depth=0.02, matrix=T(c + eje * 0.022) @ q)
    puerto(P(yf, sg, -0.80, 0.08, 2.86), Vector((1, 0, 0)))
    puerto(P(yf, sg, -0.80, 0.06, 2.74), Vector((1, 0, 0)))
    puerto(P(yf, sg, -1.02, 0.02, 2.912), Vector((0, 0, 1)))
    # micro pantalla en la placa de servicio
    bf, bs = bmesh.new(), bmesh.new()
    bloque(bf, yf, sg, -0.98, -0.86, 0.126, 0.136, 2.775, 2.875)
    q = [bs.verts.new(P(yf, sg, x, 0.1365, z)) for (x, z) in ((-0.97, 2.785), (-0.87, 2.785), (-0.87, 2.865), (-0.97, 2.865))]
    bs.faces.new(q if sg < 0 else list(reversed(q)))
    bmesh.ops.create_uvsphere(bpn, u_segments=12, v_segments=6, radius=0.006, matrix=T(P(yf, sg, -0.92, 0.128, 2.765)))
    pieza(n + "unidad_detalles", bd, M("estructura_calida"), bisel=0.003, seg=2)
    pieza(n + "unidad_herrajes", bk, M("metal_calido"), bisel=0.001, seg=1)
    pieza(n + "unidad_pantalla_marco", bf, material("plastico_oscuro", (0.06, 0.055, 0.05, 1), 0.5), bisel=0.003, seg=2)
    o = pieza(n + "unidad_pantalla", bs, bpy.data.materials.get("pantalla_consola") or M("lector_luz"), suave=False)
    me = o.data
    uv = me.uv_layers.new(name="pantalla")
    for poly in me.polygons:
        for li in poly.loop_indices:
            v = me.vertices[me.loops[li].vertex_index].co
            u = (v.x + 0.97) / 0.10
            uv.data[li].uv = (u if sg > 0 else 1 - u, (v.z - 2.785) / 0.08)
    o["pantalla_id"] = "esclusa_hidraulica"
    o["pantalla_gif"] = ""
    o["pantalla_anima"] = True
    pieza(n + "unidad_piloto", bpn, M("piloto_estado"))
    def lati(pts_, r=0.011):
        tubo_camino(bl, [P(yf, sg, x, d, z) for (x, d, z) in pts_], r, False, 10, 0, 2)
    lati([(-0.80, 0.08, 2.86), (-0.55, 0.16, 2.88), (-0.30, 0.24, 2.84), (-0.16, dcil, 2.78), (-0.097, dcil, 2.76)])
    lati([(-0.80, 0.06, 2.75), (-0.50, 0.24, 2.72), (-0.25, dcil + 0.02, 2.52), (-0.16, dcil, 2.45), (-0.097, dcil, 2.44)])
    # cables: motor y unidad hidraulica a la pantalla de estado (el controlador)
    lati([(POLEA_X - 0.084, dc + 0.055, 2.84), (1.20, 0.04, 2.92), (0.80, 0.03, 3.0), (0.50, 0.03, 3.05)], r=0.008)
    lati([(-1.02, 0.02, 2.90), (-0.85, 0.02, 2.98), (-0.50, 0.03, 3.05)], r=0.008)
    pieza(n + "latiguillos", bl, material("plastico_oscuro", (0.06, 0.055, 0.05, 1), 0.5))


def hoja(et, yf, sg, lado):
    """Una hoja colgada de dos carros. El origen esta en su centro; se abre `desliza` m hacia fuera."""
    hx0, hx1 = hoja_x(lado)
    zb, zt = HOJA_Z
    d0, d1 = HOJA_D
    bm = bmesh.new()
    mats = [M("estructura_calida"), M("metal_calido"), M("aviso_calido"), material("aviso_negro", (0.05, 0.045, 0.04, 1), 0.6)]
    bloque(bm, yf, sg, hx0, hx1, d0, d1, zb, zt)
    # nervios horizontales en la cara de la camara
    for z in (0.70, 1.20, 1.70):
        bloque(bm, yf, sg, hx0 + 0.08, hx1 - 0.08, d1, d1 + 0.025, z - 0.035, z + 0.035, mi=1)
    # franjas de aviso en el canto que cierra (el del centro)
    xm = 0.0
    for k in range(10):
        zz = zb + 0.1 + k * (zt - zb - 0.3) / 10
        xa = xm + lado * 0.006
        xb_ = xm + lado * 0.05
        vs = [(xa, zz), (xb_, zz + 0.045), (xb_, zz + 0.14), (xa, zz + 0.095)]
        v = [bm.verts.new(P(yf, sg, x, d1 + 0.002, z)) for (x, z) in vs]
        f = bm.faces.new(v if (sg * lado) < 0 else list(reversed(v)))
        f.material_index = 2 if k % 2 == 0 else 3
    # talon del cerrojo en la esquina de arriba del centro
    bloque(bm, yf, sg, min(xm + lado * 0.008, xm + lado * 0.10), max(xm + lado * 0.008, xm + lado * 0.10), d1, 0.30, 2.18, zt, mi=1)
    # horquillas atornilladas bajo la hoja, cada una con su rueda de garganta sobre el riel del canal
    brd = bmesh.new()
    for f_ in (0.2, 0.8):
        x = hx0 + (hx1 - hx0) * f_
        bloque(bm, yf, sg, x - 0.05, x + 0.05, 0.06, 0.13, zb - 0.006, zb, mi=1)            # placa
        for dd in (0.065, 0.12):
            bloque(bm, yf, sg, x - 0.03, x + 0.03, dd, dd + 0.005, 0.075, zb - 0.006, mi=1)   # mejillas
        c = P(yf, sg, x, 0.0925, 0.09)
        ejeR = Matrix.Rotation(math.radians(90), 4, "X")
        bmesh.ops.create_cone(brd, cap_ends=True, segments=24, radius1=0.018, radius2=0.018, depth=0.045, matrix=T(c) @ ejeR)
        tubo(brd, P(yf, sg, x, 0.062, 0.09), P(yf, sg, x, 0.128, 0.09), 0.006, 10)
    # nervios verticales de refuerzo en los cantos de fuera y filas de tornillos en los horizontales
    for x in (hx0 + 0.04, hx1 - 0.04):
        if abs(x) < 0.1:
            continue
        bloque(bm, yf, sg, x - 0.03, x + 0.03, d1, d1 + 0.03, zb + 0.05, 2.15, mi=1)
    for z in (0.70, 1.20, 1.70):
        for k in range(5):
            x = hx0 + 0.15 + (hx1 - hx0 - 0.3) * k / 4
            perno(brd, P(yf, sg, x, d1 + 0.025, z), Vector((0, sg, 0)), r=0.009, h=0.005)
    # junta de goma en todo el contorno de la hoja (canto del centro incluido)
    bj = bmesh.new()
    gj = JUNTA
    a0, a1 = d0 + 0.02, d1 - 0.02
    bloque(bj, yf, sg, hx0 - gj, hx1 + gj, a0, a1, zt, zt + gj)
    bloque(bj, yf, sg, hx0 - gj, hx1 + gj, a0, a1, zb - gj, zb)
    bloque(bj, yf, sg, hx0 - gj, hx0, a0, a1, zb, zt)
    bloque(bj, yf, sg, hx1, hx1 + gj, a0, a1, zb, zt)
    o = pieza("esclusa_hoja_%s_%s" % (et, "b" if lado < 0 else "e"), bm, mats, bisel=0.01, seg=2)
    pieza("esclusa_hoja_%s_%s_ruedas_bajas" % (et, "b" if lado < 0 else "e"), brd, M("metal_calido"), bisel=0.002, seg=1)
    pieza("esclusa_hoja_%s_%s_junta" % (et, "b" if lado < 0 else "e"), bj, M("goma_calida"), bisel=0.002, seg=1)
    # carros: placa atornillada a la hoja, dos ruedas sobre el riel y debajo; brida a la correa en el de dentro
    bc, br = bmesh.new(), bmesh.new()
    cx_in = hx1 - 0.165 if lado < 0 else hx0 + 0.165
    cx_out = hx0 + 0.165 if lado < 0 else hx1 - 0.165
    for cx in (cx_in, cx_out):
        bloque(bc, yf, sg, cx - 0.06, cx + 0.06, 0.175, 0.195, 2.20, 2.69)
        for zc in (2.575, 2.465):
            c = P(yf, sg, cx, 0.15, zc)
            bmesh.ops.create_cone(br, cap_ends=True, segments=24, radius1=0.035, radius2=0.035, depth=0.03, matrix=T(c) @ Matrix.Rotation(math.radians(90), 4, "X"))
            tubo(br, P(yf, sg, cx, 0.13, zc), P(yf, sg, cx, 0.175, zc), 0.01, 12)
        for zc in (2.25, 2.33):
            perno(br, P(yf, sg, cx - 0.03, 0.195, zc), Vector((0, sg, 0)), r=0.009, h=0.005)
            perno(br, P(yf, sg, cx + 0.03, 0.195, zc), Vector((0, sg, 0)), r=0.009, h=0.005)
    # brida: del carro de dentro, por encima de la viga, al tramo de correa que le toca
    dbr = 0.03 if lado < 0 else 0.10                       # babor al tramo de atras, estribor al de delante
    bloque(bc, yf, sg, cx_in - 0.04, cx_in + 0.04, dbr - 0.015, 0.195, 2.67, 2.69)
    bloque(bc, yf, sg, cx_in - 0.04, cx_in + 0.04, dbr - 0.015, dbr + 0.015, 2.625, 2.67)
    pieza("esclusa_hoja_%s_%s_carros" % (et, "b" if lado < 0 else "e"), bc, M("metal_calido"), bisel=0.004, seg=2)
    pieza("esclusa_hoja_%s_%s_ruedas" % (et, "b" if lado < 0 else "e"), br, M("metal_calido"), bisel=0.002, seg=1)
    # mirilla
    bv = bmesh.new()
    xc = (hx0 + hx1) / 2
    bloque(bv, yf, sg, xc - 0.07, xc + 0.07, d0 - 0.002, d1 + 0.002, 1.85, 2.08)
    og = pieza("esclusa_hoja_%s_%s_mirilla" % (et, "b" if lado < 0 else "e"), bv,
               bpy.data.materials.get("cristal_puerta") or M("lector_cristal"), bisel=0.015, seg=3)
    # borde blindado de la mirilla en las dos caras: marco grueso de cuatro piezas con remaches alrededor
    bb, brm = bmesh.new(), bmesh.new()
    mx0, mx1, mz0, mz1, w = xc - 0.07, xc + 0.07, 1.85, 2.08, 0.045
    for (ea, eb, nd) in ((d1, d1 + 0.022, 1), (d0 - 0.012, d0, -1)):
        bloque(bb, yf, sg, mx0 - w, mx1 + w, ea, eb, mz1, mz1 + w)
        bloque(bb, yf, sg, mx0 - w, mx1 + w, ea, eb, mz0 - w, mz0)
        bloque(bb, yf, sg, mx0 - w, mx0, ea, eb, mz0, mz1)
        bloque(bb, yf, sg, mx1, mx1 + w, ea, eb, mz0, mz1)
        dr = eb if nd > 0 else ea
        nrm = Vector((0, sg * nd, 0))
        pts = [(mx0 - w / 2 + (mx1 - mx0 + w) * k / 4, z) for k in range(5) for z in (mz0 - w / 2, mz1 + w / 2)]
        pts += [(x, mz0 + (mz1 - mz0) * k / 3) for k in (1, 2) for x in (mx0 - w / 2, mx1 + w / 2)]
        for (x, z) in pts:
            bmesh.ops.create_uvsphere(brm, u_segments=10, v_segments=5, radius=0.007,
                                      matrix=T(P(yf, sg, x, dr, z)) @ Matrix.Diagonal((1, 1, 1, 1)))
    ob = pieza("esclusa_hoja_%s_%s_blindaje" % (et, "b" if lado < 0 else "e"), bb, M("metal_calido"), bisel=0.008, seg=3)
    orm = pieza("esclusa_hoja_%s_%s_remaches" % (et, "b" if lado < 0 else "e"), brm, M("metal_calido"))
    # origen en el centro; carros, ruedas y mirilla, hijos
    c = P(yf, sg, xc, (d0 + d1) / 2, (zb + zt) / 2)
    o.data.transform(T(-c))
    o.matrix_world = T(c)
    for nm in ("_carros", "_ruedas", "_mirilla", "_blindaje", "_remaches", "_ruedas_bajas", "_junta"):
        h = bpy.data.objects["esclusa_hoja_%s_%s%s" % (et, "b" if lado < 0 else "e", nm)]
        mw = h.matrix_world.copy()
        h.parent = o
        h.matrix_world = mw
    o["desliza"] = lado * DESLIZA
    o.id_properties_ui("desliza").update(description="Metros que corre en X al abrirse (la de babor, negativo)")


def marco_fuera(nombre, yf, sg):
    """Cara de fuera del mamparo: marco de acero alrededor del hueco, franjas de aviso abajo y panel."""
    x0, x1, z0, z1 = HUECO
    bm = bmesh.new()
    bloque(bm, yf, sg, x0 - 0.16, x1 + 0.16, 0.0, 0.05, z1, z1 + 0.14)
    bloque(bm, yf, sg, x0 - 0.16, x1 + 0.16, 0.0, 0.05, z0 - 0.12, z0)
    bloque(bm, yf, sg, x0 - 0.16, x0, 0.0, 0.05, z0, z1)
    bloque(bm, yf, sg, x1, x1 + 0.16, 0.0, 0.05, z0, z1)
    bt = bmesh.new()
    for (xc, zc, sx, sz) in ((x0 - 0.16, z1 + 0.14, 1, -1), (x1 + 0.16, z1 + 0.14, -1, -1),
                             (x0 - 0.16, z0 - 0.12, 1, 1), (x1 + 0.16, z0 - 0.12, -1, 1)):
        tri = [(xc, zc), (xc + sx * 0.28, zc), (xc, zc + sz * 0.28)]
        v = [bm.verts.new(P(yf, sg, x, d, z)) for d in (0.05, 0.065) for (x, z) in tri]
        for f in ((0, 1, 2), (5, 4, 3), (0, 3, 4, 1), (1, 4, 5, 2), (2, 5, 3, 0)):
            bm.faces.new([v[i] for i in f])
        for (a, b) in ((0.05, 0.05), (0.15, 0.05), (0.05, 0.15)):
            perno(bt, P(yf, sg, xc + sx * a, 0.065, zc + sz * b), Vector((0, sg, 0)), r=0.009, h=0.005)
    pieza(nombre + "_marco", bm, M("estructura_calida"), bisel=0.015, seg=3)
    pieza(nombre + "_remaches", bt, M("metal_calido"), bisel=0.001, seg=1)
    ba = bmesh.new()
    for k in range(12):
        xx = x0 - 0.14 + k * (x1 - x0 + 0.28) / 12
        vs = [(xx, z0 - 0.11), (xx + 0.06, z0 - 0.11), (xx + 0.10, z0 - 0.01), (xx + 0.04, z0 - 0.01)]
        v = [ba.verts.new(P(yf, sg, x, 0.052, z)) for (x, z) in vs]
        ba.faces.new(v if sg > 0 else list(reversed(v))).material_index = k % 2
    pieza(nombre + "_aviso", ba, [M("aviso_calido"), material("aviso_negro", (0.05, 0.045, 0.04, 1), 0.6)], suave=False)
    panel(nombre + "_panel", yf, sg)


def panel(nombre, yf, sg):
    """Panel a estribor del hueco: manometro, boton de ciclo, boton de parada y piloto de estado."""
    x0, x1, z0, z1 = 1.12, 1.44, 1.00, 1.55
    fy = yf + sg * 0.07
    bc = bmesh.new()
    caja(bc, (x0, min(yf, fy), z0), (x1, max(yf, fy), z1))
    pieza(nombre, bc, M("estructura_calida"), bisel=0.025, seg=4)
    eje = Matrix.Rotation(math.radians(90 * sg), 4, "X")
    bm_, bd, bb, bp, bl = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    cm = Vector(((x0 + x1) / 2, fy, 1.38))
    anillo(bm_, cm + Vector((0, sg * 0.01, 0)), Vector((0, 1, 0)), 0.09, 0.11, 0.025, 40)
    bmesh.ops.create_cone(bd, cap_ends=True, segments=40, radius1=0.09, radius2=0.09, depth=0.004,
                          matrix=T(cm + Vector((0, sg * 0.004, 0))) @ eje)
    for (x, r, b_) in ((cm.x - 0.06, 0.035, bb), (cm.x + 0.07, 0.028, bp)):
        bmesh.ops.create_cone(b_, cap_ends=True, segments=24, radius1=r, radius2=r * 0.85, depth=0.02,
                              matrix=T((x, fy + sg * 0.01, 1.13)) @ eje)
    bmesh.ops.create_uvsphere(bl, u_segments=16, v_segments=8, radius=0.022, matrix=T((cm.x, fy, z1 - 0.04)))
    pieza(nombre + "_manometro", bm_, M("metal_calido"), bisel=0.003, seg=2)
    pieza(nombre + "_esfera", bd, material("esfera_manometro", (0.92, 0.88, 0.8, 1), 0.3, emit=(1, 0.9, 0.7, 1), fuerza=0.3), suave=False)
    pieza(nombre + "_ciclo", bb, material("boton_verde", (0.2, 0.6, 0.3, 1), 0.3, emit=(0.3, 1, 0.4, 1), fuerza=1.0), bisel=0.003, seg=2)
    pieza(nombre + "_parada", bp, material("boton_rojo", (0.7, 0.15, 0.1, 1), 0.3), bisel=0.003, seg=2)
    o = pieza(nombre + "_piloto", bl, M("piloto_estado"))
    o["estado"] = 2
    o.id_properties_ui("estado").update(min=0, max=2, description="0 abierta, 1 cerrada a mano, 2 cerrada por el sistema (ciclo)")


# ============================================================================================ camara
def pantalla_estado(nombre, yf, sg):
    """Pantalla de estado de la esclusa sobre la puerta (cara de la camara), con marco redondeado. UV de 0 a 1."""
    x0, x1, z0, z1 = -0.50, 0.50, 2.94, 3.22
    bf, bs = bmesh.new(), bmesh.new()
    prf = rect_redondo(x0, x1, z0, z1, 0.05)
    a = [bf.verts.new((x, yf, z)) for (x, z) in prf]
    b = [bf.verts.new((x, yf + sg * 0.05, z)) for (x, z) in prf]
    for i in range(len(prf)):
        bf.faces.new((a[i], a[(i + 1) % len(prf)], b[(i + 1) % len(prf)], b[i]))
    bf.faces.new(b if sg > 0 else list(reversed(b)))
    prs = rect_redondo(x0 + 0.04, x1 - 0.04, z0 + 0.04, z1 - 0.04, 0.025)
    v = [bs.verts.new((x, yf + sg * 0.052, z)) for (x, z) in prs]
    bs.faces.new(v if sg > 0 else list(reversed(v)))
    pieza(nombre + "_marco", bf, M("estructura_calida"), bisel=0.008, seg=2)
    m = bpy.data.materials.get("pantalla_consola") or material("pantalla_consola", (0.02, 0.018, 0.015, 1), 0.08,
                                                              emit=(1.0, 0.55, 0.18, 1), fuerza=0.6)
    o = pieza(nombre, bs, m, suave=False)
    me = o.data
    uv = me.uv_layers.new(name="pantalla")
    for poly in me.polygons:
        for li in poly.loop_indices:
            p = me.vertices[me.loops[li].vertex_index].co
            u = (p.x - x0) / (x1 - x0)
            uv.data[li].uv = (u if sg < 0 else 1 - u, (p.z - z0) / (z1 - z0))
    o["pantalla_id"] = "esclusa_estado"
    o["pantalla_gif"] = ""
    o["pantalla_anima"] = True
    # baliza a estribor de la pantalla
    c = Vector((0.80, yf + sg * 0.07, 3.08))
    bb, bd = bmesh.new(), bmesh.new()
    caja(bb, (c.x - 0.12, min(yf, c.y), c.z - 0.09), (c.x + 0.12, max(yf, c.y), c.z + 0.09))
    bmesh.ops.create_uvsphere(bd, u_segments=24, v_segments=12, radius=0.085, matrix=T(c + Vector((0, sg * 0.03, 0))))
    pieza(nombre + "_baliza", bb, M("estructura_calida"), bisel=0.015, seg=3)
    pieza(nombre + "_baliza_cupula", bd, material("baliza_ambar", (1.0, 0.55, 0.1, 1), 0.2, emit=(1.0, 0.5, 0.1, 1), fuerza=4.0))


def malla_sin_rejilla(src, s):
    """La pieza de la pared de la camara sin el hueco de la rejilla (en coordenadas del modulo)."""
    y0, y1 = REJILLA_Y
    z0, z1 = REJILLA_Z
    res = bmesh.new()
    for (co, no) in (((0, y0, 0), (0, -1, 0)), ((0, y1, 0), (0, 1, 0))):
        b = bmesh.new()
        b.from_mesh(src.data)
        cortar(b, co, no)
        juntar(res, b)
    for (co, no) in (((0, 0, z0), (0, 0, -1)), ((0, 0, z1), (0, 0, 1))):
        b = bmesh.new()
        b.from_mesh(src.data)
        cortar(b, (0, y0, 0), (0, 1, 0))
        cortar(b, (0, y1, 0), (0, -1, 0))
        cortar(b, co, no)
        juntar(res, b)
    me = bpy.data.meshes.new("esclusa_corte_" + src.name)
    res.to_mesh(me)
    res.free()
    for m in src.data.materials:
        me.materials.append(m)
    return me


def rejilla_hex(s):
    """Rejilla hexagonal sobre la pared de la camara (s = 1 estribor, -1 babor), con su pleno y su marco."""
    y0, y1 = REJILLA_Y
    z0, z1 = REJILLA_Z
    # la pared entre z0 y z1, por longitud de arco
    zs = [z0 + (z1 - z0) * k / 80 for k in range(81)]
    pts = [(pared(z)[0], z) for z in zs]
    largo = [0.0]
    for k in range(80):
        largo.append(largo[-1] + math.hypot(pts[k + 1][0] - pts[k][0], pts[k + 1][1] - pts[k][1]))
    def en_pared(v, y, sobre):
        v = max(0.0, min(largo[-1], v))
        k = max(0, min(79, next((i for i in range(80) if largo[i + 1] >= v), 79)))
        t = (v - largo[k]) / max(1e-9, largo[k + 1] - largo[k])
        z = zs[k] + (zs[k + 1] - zs[k]) * t
        x, n = pared(z)
        p = Vector((x, z)) + n * sobre
        return Vector((s * p.x, Y_CAMARA + y, p.y))
    margen = 0.07
    # pleno: chapa oscura que brilla, un poco por delante de la pared
    bpl = bmesh.new()
    nu, nv = 12, 24
    V = [[bpl.verts.new(en_pared(largo[-1] * j / nv, y0 + (y1 - y0) * i / nu, 0.02)) for j in range(nv + 1)] for i in range(nu + 1)]
    for i in range(nu):
        for j in range(nv):
            f = (V[i][j], V[i + 1][j], V[i + 1][j + 1], V[i][j + 1])
            bpl.faces.new(f if s > 0 else tuple(reversed(f)))
    pieza("esclusa_pleno_%s" % ("e" if s > 0 else "b"), bpl, M("brillo_bajo_rejilla"), suave=True)
    # tres paneles de rejilla hexagonal, cada uno con su marco de cuatro piezas (dos largueros y dos travesanos)
    # atornillado; entre paneles, un montante. Las celdas acaban bajo el marco: no se ve su borde.
    lado = "e" if s > 0 else "b"
    bh, bmk, bt = bmesh.new(), bmesh.new(), bmesh.new()

    def tira(b, ua, ub, va, vb, s0, s1, nv=None):
        """Pieza curva (sigue la pared) de ua a ub en y, de va a vb por la pared, de s0 a s1 sobre ella."""
        nv = nv or max(2, int((vb - va) / 0.05))
        filas = []
        for j in range(nv + 1):
            v = va + (vb - va) * j / nv
            filas.append([b.verts.new(en_pared(v, u, so)) for (u, so) in ((ua, s0), (ub, s0), (ub, s1), (ua, s1))])
        for j in range(nv):
            a_, c_ = filas[j], filas[j + 1]
            for k in range(4):
                b.faces.new((a_[k], a_[(k + 1) % 4], c_[(k + 1) % 4], c_[k]))
        b.faces.new(filas[0])
        b.faces.new(list(reversed(filas[-1])))

    borde = 0.065                                   # los paneles entran 1 cm bajo el marco acolchado (radio 7,5 cm): sin rendija
    ua0, ua1 = y0 + borde, y1 - borde
    va0, va1 = borde, largo[-1] - borde
    mont = 0.04                                     # montante entre paneles
    ancho = (ua1 - ua0 - 2 * mont) / 3
    fm = 0.03                                       # ancho de las piezas del marco
    r = 0.018
    dx, dv = r * 1.5, r * math.sqrt(3)
    for i in range(3):
        pu0 = ua0 + i * (ancho + mont)
        pu1 = pu0 + ancho
        # marco del panel: cuatro piezas que se tocan sin cruzarse
        tira(bmk, pu0, pu0 + fm, va0, va1, 0.045, 0.075)                  # larguero
        tira(bmk, pu1 - fm, pu1, va0, va1, 0.045, 0.075)                  # larguero
        tira(bmk, pu0 + fm, pu1 - fm, va0, va0 + fm, 0.045, 0.075, 2)     # travesano de abajo
        tira(bmk, pu0 + fm, pu1 - fm, va1 - fm, va1, 0.045, 0.075, 2)     # travesano de arriba
        for (u, v) in ((pu0 + fm / 2, va0 + 0.06), (pu1 - fm / 2, va0 + 0.06), (pu0 + fm / 2, va1 - 0.06),
                       (pu1 - fm / 2, va1 - 0.06), (pu0 + fm / 2, (va0 + va1) / 2), (pu1 - fm / 2, (va0 + va1) / 2)):
            p0 = en_pared(v, u, 0.075)
            n3 = (en_pared(v, u, 0.08) - p0).normalized()
            perno(bt, p0, n3, r=0.006, h=0.003)
        # celdas: de borde a borde del hueco del marco, metidas 1 cm bajo el
        cu0, cu1 = pu0 + fm - 0.01, pu1 - fm + 0.01
        cv0, cv1 = va0 + fm - 0.01, va1 - fm + 0.01
        ncol = int((cu1 - cu0) / dx) + 1
        nfil = int((cv1 - cv0) / dv) + 1
        uc = cu0 + ((cu1 - cu0) - (ncol - 1) * dx) / 2
        vc = cv0 + ((cv1 - cv0) - (nfil - 1) * dv) / 2
        for col in range(ncol):
            u = uc + col * dx
            for fil in range(nfil):
                v = vc + fil * dv + (dv / 2 if col % 2 else 0.0)
                if v > cv1 - r * 0.3:
                    continue
                fuera = [en_pared(v + r * math.sin(math.radians(60 * k)), min(cu1, max(cu0, u + r * math.cos(math.radians(60 * k)))), 0.05) for k in range(6)]
                dentro = [en_pared(v + 0.8 * r * math.sin(math.radians(60 * k)), u + 0.8 * r * math.cos(math.radians(60 * k)), 0.05) for k in range(6)]
                a_ = [bh.verts.new(p) for p in fuera]
                b_ = [bh.verts.new(p) for p in dentro]
                for k in range(6):
                    f = (a_[k], a_[(k + 1) % 6], b_[(k + 1) % 6], b_[k])
                    bh.faces.new(f if s < 0 else tuple(reversed(f)))
        if i < 2:                                   # montante, entre este panel y el siguiente
            tira(bmk, pu1, pu1 + mont, va0 - 0.02, va1 + 0.02, 0.03, 0.08)
    # travesanos de base, arriba y abajo, de lado a lado: sobre ellos apoyan los paneles y los montantes
    tira(bmk, ua0, ua1, va0 - 0.03, va0, 0.03, 0.08, 2)
    tira(bmk, ua0, ua1, va1, va1 + 0.03, 0.03, 0.08, 2)
    pieza("esclusa_rejilla_marcos_" + lado, bmk, M("metal_calido"), bisel=0.004, seg=2)
    pieza("esclusa_rejilla_tornillos_" + lado, bt, M("metal_calido"), bisel=0.001, seg=1)
    o = pieza("esclusa_rejilla_%s" % ("e" if s > 0 else "b"), bh, M("rejilla_calida"), suave=False)
    o.modifiers.new("grosor", "SOLIDIFY").thickness = 0.015
    # marco acolchado alrededor (tapa el corte de los cojines)
    bm = bmesh.new()
    cont = []
    for (vv, yy) in [(0.0, y0 + (y1 - y0) * k / 20) for k in range(20)] + [(largo[-1] * k / 30, y1) for k in range(30)] + \
                     [(largo[-1], y1 - (y1 - y0) * k / 20) for k in range(20)] + [(largo[-1] * (1 - k / 30), y0) for k in range(30)]:
        cont.append(en_pared(vv, yy, 0.07))
    tubo_camino(bm, cont, 0.075, True, 16, 0, 2)
    pieza("esclusa_rejilla_marco_%s" % ("e" if s > 0 else "b"), bm, M("vivo_cuero"))


def cojines_camara():
    """Cojines de las dos paredes de la camara, rehechos alrededor de la rejilla: cojines enteros (no cortados), cada
    uno con su vivo cuadrado. Las filas que cruzan la rejilla se parten en una tira a cada lado de ella."""
    tha, thb = REJILLA_TH
    ya, yb = REJILLA_Y
    g_th, g_y = 2.4, 0.08                                  # lo que se apartan de la rejilla (lo tapa el marco)
    piezas = [
        (-35.0, tha - g_th, 0.25, 2.0),                    # fila de abajo, entera, bajo la rejilla
        (tha - g_th, 2.0, 0.25, ya - g_y), (tha - g_th, 2.0, yb + g_y, 2.0),       # tiras a los lados
        (2.0, thb + g_th, 0.25, ya - g_y), (2.0, thb + g_th, yb + g_y, 2.0),
        (thb + g_th, 38.0, 0.25, 2.0),                     # fila de encima, entera
        (38.0, 63.0, 0.25, 2.0), (72.0, 90.0, 0.25, 2.0),  # las de arriba, como en el modulo
    ]
    for s in (1, -1):
        bm, bv = bmesh.new(), bmesh.new()
        for (t0, t1, y0, y1) in piezas:
            vivo = cojin_curvo(bm, t0, t1, y0, y1)
            tubo_camino(bv, vivo, 0.008, True, 10, 0, 1)
        for b in (bm, bv):
            if s < 0:
                for v in b.verts:
                    v.co.x = -v.co.x
                bmesh.ops.reverse_faces(b, faces=b.faces)
            for v in b.verts:
                v.co.y += Y_CAMARA
        et = "e" if s > 0 else "b"
        o = pieza("esclusa_camara_cojines_" + et, bm, M("cojin_carne"))
        sub = o.modifiers.new("subsurf", "SUBSURF")
        sub.levels = sub.render_levels = 1
        o.modifiers.move(len(o.modifiers) - 1, 0)
        pieza("esclusa_camara_cojines_vivos_" + et, bv, M("vivo_cuero"))


# ============================================================================================ relleno, choques
def relleno():
    S = lambda a, b: T((0, a, 0)) @ Matrix.Diagonal((1, (b - a) / PASO, 1, 1))
    CORTADAS = ("cojines_mant", "cojines_mant_vivos", "trampilla", "trampilla_marco",
                "trampilla_herrajes", "trampilla_rotulo", "casco")
    for src in modulo0():
        base = base_de(src)
        if base.startswith("cuaderna"):
            copia("esclusa_" + src.name, src, src.matrix_world)
        if base in ("cojines", "cojines_vivos"):
            pass                                  # en la camara se rehacen alrededor de la rejilla (cojines_camara)
        elif base in CORTADAS:
            s = -1 if src.name.endswith("_b") else 1
            copia("esclusa_camara_" + src.name, src, T((0, Y_CAMARA, 0)) @ src.matrix_world, malla_sin_rejilla(src, s))
        else:
            copia("esclusa_camara_" + src.name, src, T((0, Y_CAMARA, 0)) @ src.matrix_world)
        if base in ("casco", "pasarela", "pasarela_canto"):
            copia("esclusa_ante_" + src.name, src, S(0.0, Y_CAMARA) @ src.matrix_world)
            copia("esclusa_post_" + src.name, src, S(Y_CAMARA + PASO, LARGO) @ src.matrix_world)
    bm = bmesh.new()
    for (a, b) in ((0.25, Y_CAMARA), (Y_CAMARA + PASO, LARGO)):
        for s in (1, -1):
            x0, x1 = sorted((s * 1.10, s * 1.66))
            caja(bm, (x0, a + 0.003, -0.05), (x1, b - 0.003, 0.012))
    pieza("esclusa_pletinas", bm, [M("estructura_calida"), M("metal_calido")], bisel=0.005, seg=2)


def choques():
    mat = bpy.data.materials.get("choque")
    def c(nombre, lo, hi):
        bm = bmesh.new()
        caja(bm, lo, hi)
        me = bpy.data.meshes.new(nombre)
        bm.to_mesh(me)
        bm.free()
        o = bpy.data.objects.new(nombre, me)
        LIBC.objects.link(o)
        if mat:
            me.materials.append(mat)
        o.display_type = "WIRE"
        o.hide_render = True
    c("choque_esclusa_suelo", (-2.0, 0.0, -0.4), (2.0, LARGO, 0.0))
    c("choque_esclusa_techo", (-2.0, 0.0, 3.05), (2.0, LARGO, 3.8))
    c("choque_esclusa_babor", (-2.45, 0.0, 0.0), (-1.62, LARGO, 3.0))
    c("choque_esclusa_estribor", (1.62, 0.0, 0.0), (2.45, LARGO, 3.0))
    x0, x1, z0, z1 = HUECO
    for et, (ya, yb) in MAMPAROS.items():
        c("choque_esclusa_brazola_" + et, (x0, ya, 0.0), (x1, yb, z0))
        c("choque_esclusa_jamba_b_" + et, (-2.3, ya, 0.0), (x0, yb, 3.5))
        c("choque_esclusa_jamba_e_" + et, (x1, ya, 0.0), (2.3, yb, 3.5))
        c("choque_esclusa_dintel_" + et, (x0, ya, z1), (x1, yb, 3.5))
        yf, sg = (yb, 1) if et == "a" else (ya, -1)
        h0, h1 = sorted((yf + sg * 0.015, yf + sg * 0.175))
        c("choque_esclusa_hoja_%s_b" % et, (x0 - 0.08, h0, 0.115), (0.0, h1, 2.30))
        c("choque_esclusa_hoja_%s_e" % et, (0.0, h0, 0.115), (x1 + 0.08, h1, 2.30))


def muestra():
    O = T(ORIGEN_MUESTRA)
    for src in modulo0():
        for k, y in (("antes", -PASO), ("despues", LARGO)):
            copia("esclusa_%s_%s" % (k, src.name), src, O @ T((0, y, 0)) @ src.matrix_world, col=MUESTRA)
    e = bpy.data.objects.new("esclusa_instancia", None)
    e.instance_type = "COLLECTION"
    e.instance_collection = LIBC
    MUESTRA.objects.link(e)
    e.matrix_world = O
    for suf, srcn, z in (("luz", "prueba_luz_0", 3.15), ("relleno", "prueba_techo_0", 2.6)):
        s = bpy.data.objects.get(srcn)
        if s:
            for k, y in (("a", -1.0), ("b", Y_CAMARA + 1.0), ("c", LARGO + 1.0)):
                o = bpy.data.objects.new("esclusa_%s_%s" % (suf, k), s.data)
                MUESTRA.objects.link(o)
                o.location = ORIGEN_MUESTRA + Vector((0, y, z))


def main():
    relleno()
    cojines_camara()
    for et in MAMPAROS:
        mamparo(et)
    pantalla_estado("esclusa_pantalla_a", MAMPAROS["a"][1], 1)
    pantalla_estado("esclusa_pantalla_b", MAMPAROS["b"][0], -1)
    for s in (1, -1):
        rejilla_hex(s)
    choques()
    muestra()
    bpy.context.view_layer.layer_collection.children["micro_esclusa"].exclude = True


main()
