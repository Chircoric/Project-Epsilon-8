# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Plaza rectangular: el mismo nexo que plaza.py, pero de planta rectangular (estilo acolchado v2).

Se ejecuta dentro de Blender con pasillo_prototipo.blend abierto. Crea la coleccion `plaza_rect`, en x = 126, y sus
cajas `choque_plazar_*` en `choques`. Reutiliza las herramientas de plaza.py (que se carga sin construir la
octogonal). Volver a ejecutarlo la rehace.

- Planta de 2 HX x 2 HY = 15 x 9,6 m (unos 144 m2), techo a 4,4 m.
- Seis bocas con la seccion del pasillo: dos en cada lado largo (x = -4,8 y 4,8) y una en cada lado corto.
  Cada boca va en un panel de muro con su hueco exacto, su aro acolchado y dos paneles acolchados encima; entre panel
  y panel, muro liso. Detras de cada boca empieza un tramo de pasillo.
- Pilastras acolchadas en las cuatro esquinas y entre los paneles de los lados largos.
- En el centro, como la octogonal: dos pilares acolchados con jardinera, plantas y bancos curvos, y el techo con el
  cono recortado, el medallon, los cojines en corona y el neon. En los extremos del techo, cojines rectangulares.
"""
import bpy, math
from mathutils import Vector, Matrix

NOMBRE_PLAZA = "plaza_rect"
PREFIJO_PLAZA = "plazar_"
ORIGEN_PLAZA = (126.0, 0.0, 0.0)
PILAR_X_PLAZA = 2.6
SOLO_HERRAMIENTAS = True
_P = bpy.path.abspath("//plaza.py")
exec(compile(open(_P, encoding="utf-8").read(), _P, "exec"))

HX, HY = 7.5, 4.8
X_BOCAS = (-4.8, 4.8)                 # dos bocas en cada lado largo (sin la de en medio: las salas encajan mejor)
BOCAS = [(Vector((0, 1, 0)), x) for x in X_BOCAS] + [(Vector((0, -1, 0)), x) for x in X_BOCAS] + \
        [(Vector((1, 0, 0)), 0.0), (Vector((-1, 0, 0)), 0.0)]
MEDIO_PANEL = 2.4
CORONA_FUERA = (3.82, 4.55)


def contorno_planta():
    return [(-HX - GROSOR, -HY - GROSOR), (HX + GROSOR, -HY - GROSOR), (HX + GROSOR, HY + GROSOR), (-HX - GROSOR, HY + GROSOR)]


def marco_de(n):
    """Para un lado de normal n (hacia fuera): su tangente t (con n, t, Z a derechas) y la distancia al centro."""
    t = Vector((-n.y, n.x, 0))
    apo = HY if abs(n.y) > 0.5 else HX
    return t, apo


def muros_rect():
    bm, bar, bpil, bpan, bpv = (bmesh.new() for _ in range(5))
    hueco = seccion_hueco()
    hueco_cerrado = [(u, z if z > 0.001 else -0.03) for (u, z) in hueco] + [(-1.95, -0.03), (1.95, -0.03)]
    C = Vector((0.0, 1.6))
    nf = 160
    for k, (n, u0) in enumerate(BOCAS):
        t, apo = marco_de(n)
        P = n * apo + t * u0
        # panel con el hueco: cara de dentro, cara de fuera, canto del hueco y cantos del panel
        rect = [(-MEDIO_PANEL, -0.03), (MEDIO_PANEL, -0.03), (MEDIO_PANEL, ALTO), (-MEDIO_PANEL, ALTO)]
        caras = []
        for d_ in (0.0, GROSOR):
            fh, fr = [], []
            for j in range(nf):
                a = 2 * math.pi * j / nf
                dd = Vector((math.cos(a), math.sin(a)))
                ph = C + dd * rayo2d(hueco_cerrado, C, dd)
                pr = C + dd * rayo2d(rect, C, dd)
                fh.append(bm.verts.new(P + n * d_ + t * ph.x + Z * ph.y))
                fr.append(bm.verts.new(P + n * d_ + t * pr.x + Z * pr.y))
            caras.append((fh, fr))
        (h0, r0), (h1, r1) = caras
        for j in range(nf):
            j2 = (j + 1) % nf
            bm.faces.new((h0[j], r0[j], r0[j2], h0[j2]))
            bm.faces.new((h1[j], h1[j2], r1[j2], r1[j]))
            bm.faces.new((h0[j], h0[j2], h1[j2], h1[j]))
            bm.faces.new((r0[j], r1[j], r1[j2], r0[j2]))
        # aro acolchado y zapatas
        camino = [P - n * 0.08 + t * u + Z * max(0.09, z) for (u, z) in
                  [(1.95 + 0.08, 0.0)] + [(2.03, 0.40)] + [(u + (0.08 if u > 0 else -0.08), z + 0.08 * (z / 3.45)) for (u, z) in hueco[1:-1] if z > 0.75] + [(-2.03, 0.40)] + [(-1.95 - 0.08, 0.0)]]
        tubo_camino(bar, camino, 0.08, False, 16, 0, 2)
        for s in (-1, 1):
            c = P - n * 0.08 + t * (s * 2.03)
            disco(bpv, (c.x, c.y), 0.11, 0.0, 0.025, 32)
            disco(bpv, (c.x, c.y), 0.088, 0.025, 0.09, 32)
        for (s0, s1) in ((-MEDIO_PANEL + 0.25, -0.05), (0.05, MEDIO_PANEL - 0.25)):
            viv = cojin_plano(bpan, P + t * 0.0, t, -n, s0, s1, 3.72, 4.05, nu=10, nv=6)
            tubo_camino(bpan, viv, 0.008, True, 8)
        for s in (-1, 1):
            q0, q1 = P + t * (s * 1.95), P + n * GROSOR + t * (s * MEDIO_PANEL)
            choque("boca_%d_%s" % (k, "a" if s < 0 else "b"), (min(q0.x, q1.x), min(q0.y, q1.y), 0), (max(q0.x, q1.x), max(q0.y, q1.y), ALTO))
        q0, q1 = P - t * 1.95, P + n * GROSOR + t * 1.95
        choque("boca_%d_dintel" % k, (min(q0.x, q1.x), min(q0.y, q1.y), 3.45), (max(q0.x, q1.x), max(q0.y, q1.y), ALTO))
    # muro liso entre paneles: lados largos (de punta a punta, con las esquinas) y lados cortos
    lisos = []
    for sy in (-1, 1):
        y0, y1 = sorted((sy * HY, sy * (HY + GROSOR)))
        cortes = [-HX - GROSOR] + [v for x in X_BOCAS for v in (x - MEDIO_PANEL, x + MEDIO_PANEL)] + [HX + GROSOR]
        for i in range(0, len(cortes), 2):
            if cortes[i + 1] - cortes[i] > 1e-3:
                lisos.append(((cortes[i], y0, 0.0), (cortes[i + 1], y1, ALTO)))
    for sx in (-1, 1):
        x0, x1 = sorted((sx * HX, sx * (HX + GROSOR)))
        for (a, b) in ((-HY, -MEDIO_PANEL), (MEDIO_PANEL, HY)):
            lisos.append(((x0, a, 0.0), (x1, b, ALTO)))
    for i, (lo, hi) in enumerate(lisos):
        caja(bm, lo, hi)
        choque("liso_%d" % i, lo, hi)
    pieza("muros", bm, MT["estructura"], bisel=0.0)
    pieza("bocas_aro", bar, MT["vivo"])
    pieza("paneles", bpan, MT["cojin"])
    # pilastras: esquinas y juntas de paneles de los lados largos
    sitios = [(sx * (HX - 0.10), sy * (HY - 0.10)) for sx in (-1, 1) for sy in (-1, 1)]
    sitios += [(x, sy * (HY - 0.10)) for x in (-2.4, 2.4) for sy in (-1, 1)]
    for (x, y) in sitios:
        tubo(bpil, (x, y, 0.16), (x, y, ALTO - 0.35), 0.12, 20)
        for z in (0.0, ALTO - 0.35):
            disco(bpv, (x, y), 0.16, z, z + 0.16, 24)
    pieza("pilastras", bpil, MT["cojin"])
    pieza("pilastras_pies", bpv, MT["metal"], bisel=0.01, seg=2)
    # suelo con su anillo de goma
    bs, bg = bmesh.new(), bmesh.new()
    caja(bs, (-HX - GROSOR, -HY - GROSOR, -0.12), (HX + GROSOR, HY + GROSOR, 0.0))
    anillo(bg, Vector((0, 0, 0.003)), Vector((0, 0, 1)), 4.0, 4.5, 0.006, 96)
    pieza("suelo", bs, MT["suelo"], bisel=0.01, seg=2)
    pieza("suelo_anillo", bg, MT["goma"], suave=False)
    choque("suelo", (-HX - GROSOR, -HY - GROSOR, -0.12), (HX + GROSOR, HY + GROSOR, 0.0))
    choque("techo", (-HX - GROSOR, -HY - GROSOR, ALTO), (HX + GROSOR, HY + GROSOR, ALTO + 0.12))


def cornisa_rect():
    bc, bl, bn, bh = (bmesh.new() for _ in range(4))
    d = 0.14
    pts = [Vector((x, y, Z_CORNISA + 0.05)) for (x, y) in ((-HX + d, -HY + d), (HX - d, -HY + d), (HX - d, HY - d), (-HX + d, HY - d))]
    tubo_camino(bc, pts, 0.09, True, 16, 0, 0)
    a, b = HX - d, HY - d
    for (p0, p1) in (((-a, -b), (a, -b)), ((a, -b), (a, b)), ((a, b), (-a, b)), ((-a, b), (-a, -b))):
        q0 = Vector(p0) * 0.985
        q1 = Vector(p1) * 0.985
        v = [bl.verts.new((p.x, p.y, Z_CORNISA + 0.145)) for p in (Vector(p0), Vector(p1), q1, q0)]
        bl.faces.new(list(reversed(v)))
    rn = 3.6
    pts = [Vector((rn * math.cos(2 * math.pi * k / 96), rn * math.sin(2 * math.pi * k / 96), ALTO - 0.35)) for k in range(96)]
    tubo_camino(bn, pts, 0.035, True, 14, 0, 0)
    for k in range(12):
        an = 2 * math.pi * (k + 0.5) / 12
        x, y = rn * math.cos(an), rn * math.sin(an)
        tubo(bh, (x, y, ALTO - 0.39), (x, y, ALTO), 0.01, 10)
        anillo(bh, Vector((x, y, ALTO - 0.35)), Vector((-math.sin(an), math.cos(an), 0)), 0.038, 0.048, 0.03, 16)
        # base en el techo (en el hueco entre las dos coronas de cojines): roseta plana pegada al techo, collar
        # y cuatro tornillos de cabeza abombada en su cara de abajo
        bmesh.ops.create_cone(bh, cap_ends=True, segments=32, radius1=0.055, radius2=0.065, depth=0.022, matrix=T((x, y, ALTO - 0.011)))
        anillo(bh, Vector((x, y, ALTO - 0.03)), Vector((0, 0, 1)), 0.01, 0.02, 0.016, 16)
        for j in range(4):
            q = 2 * math.pi * j / 4 + math.pi / 4
            perno(bh, (x + 0.04 * math.cos(q), y + 0.04 * math.sin(q), ALTO - 0.022), Vector((0, 0, -1)), r=0.007, h=0.004)
    pieza("cornisa", bc, MT["mueble"])
    pieza("cornisa_luz", bl, MT["luz"], suave=False)
    pieza("neon", bn, MT["luz"])
    pieza("neon_colgantes", bh, MT["metal"], bisel=0.002, seg=1)


def techo_extremos():
    """Cojines rectangulares en los dos extremos del techo, por fuera de la corona."""
    bc, bv = bmesh.new(), bmesh.new()
    for sx in (-1, 1):
        xa, xb = sorted((sx * 4.75, sx * (HX - 0.30)))
        for i in range(3):
            ya = -HY + 0.30 + i * (2 * HY - 0.60) / 3
            yb = ya + (2 * HY - 0.60) / 3
            def F(u, v, xa=xa, xb=xb, ya=ya, yb=yb):
                return Vector((xa + (xb - xa) * u, ya + (yb - ya) * v, ALTO)), Vector((0, 0, -1))
            cojin_param(bc, bv, F, nu=8, nv=10, grosor=0.20)
    pieza("techo_extremos", bc, MT["cojin"])
    pieza("techo_extremos_vivos", bv, MT["vivo"])


def pasillos_rect():
    mods = [o for o in bpy.data.objects if (o.name.endswith("_0") or o.name.endswith("_0_b")) and o.type == "MESH"
            and o.users_collection and o.users_collection[0].name == "pasillo_prototipo"]
    for k, (n, u0) in enumerate(BOCAS):
        t, apo = marco_de(n)
        P = n * (apo + GROSOR) + t * u0
        R = Matrix.Rotation(math.atan2(n.y, n.x) - math.pi / 2, 4, "Z")
        base = T(ORIGEN) @ T(P) @ R
        for srcn, z in (("prueba_luz_0", 3.15), ("prueba_techo_0", 2.6)):
            sl = bpy.data.objects.get(srcn)
            if sl:
                ol = bpy.data.objects.new(PREFIJO + "boca%d_%s" % (k, srcn), sl.data)
                COL.objects.link(ol)
                ol.matrix_world = base @ T((0, 1.0, z))
        for src in mods:
            o = bpy.data.objects.new(PREFIJO + "boca%d_%s" % (k, src.name), src.data)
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


def main_rect():
    muros_rect()
    cornisa_rect()
    techo_plaza()
    techo_extremos()
    centro()
    pasillos_rect()
    luz_area("luz_centro", (0, 0), 10.0, 4.0, 1000, (1.0, 0.84, 0.66))
    o = luz_area("luz_techo", (0, 0), 14.0, 9.0, 450, (1.0, 0.82, 0.62), z=Z_CORNISA + 0.1)
    o.rotation_euler = (math.pi, 0, 0)
    c = bpy.data.objects.new(PREFIJO + "camara", bpy.data.cameras.new(PREFIJO + "camara"))
    COL.objects.link(c)
    c.data.lens = 14
    c.location = ORIGEN + Vector((-6.2, -3.6, 1.7))
    c.rotation_euler = (math.radians(86), 0, math.radians(-62))


main_rect()
