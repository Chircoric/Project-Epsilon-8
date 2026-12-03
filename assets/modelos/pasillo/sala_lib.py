# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Herramientas comunes para las salas del interior (enfermeria, zona de descanso, sala recreativa).

Se carga con exec desde el script de cada sala, despues de pasillo_lib.py. El script define antes:
COL (coleccion), ORIGEN (Vector), PREFIJO ("enf_"...), ALTO (techo), Z_COJIN (z0, z1) y Z_CORNISA.

Hay: geometria 2D redondeada (arco, rect_redondo, prisma, disco), cojines planos con vivo (cojin_plano),
muros con vanos redondeados y marco acolchado (muros), cojines por cara de muro saltando muebles (cojines),
cornisa de luz calida (cornisa), puerta corredera de bolsillo con lector y piloto (puerta_bolsillo) y cajas de
choque (choque). La forma de los cojines y la cornisa es la del apartamento tipo, para que las salas casen.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

T = Matrix.Translation
X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
R_VANO = 0.35


def mat(nombre, color, rough=0.5, metal=0.0, emit=None, fuerza=0.0, alfa=1.0):
    m = bpy.data.materials.get(nombre)
    if m:
        return m
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1) if len(color) == 3 else color
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emit:
        b.inputs["Emission Color"].default_value = (*emit, 1) if len(emit) == 3 else emit
        b.inputs["Emission Strength"].default_value = fuerza
    if alfa < 1:
        b.inputs["Alpha"].default_value = alfa
        try:
            m.surface_render_method = "BLENDED"
        except Exception:
            pass
    return m


def vaciar_sala(nombre):
    col = bpy.data.collections.get(nombre)
    if col:
        for o in list(col.objects):
            bpy.data.objects.remove(o)
    else:
        col = bpy.data.collections.new(nombre)
        bpy.context.scene.collection.children.link(col)
    for o in list(bpy.data.collections["choques"].objects):
        if o.name.startswith("choque_" + PREFIJO):
            bpy.data.objects.remove(o)
    return col


def pieza(nombre, bm, mats, bisel=0.0, seg=3, suave=True):
    o = objeto(PREFIJO + nombre, bm, mats if isinstance(mats, (list, tuple)) else [mats], COL, bisel=bisel,
               segmentos=seg, suave=suave)
    o.matrix_world = T(ORIGEN)
    return o


def choque(nombre, lo, hi):
    bm = bmesh.new()
    caja(bm, lo, hi)
    me = bpy.data.meshes.new("choque_" + PREFIJO + nombre)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new("choque_" + PREFIJO + nombre, me)
    bpy.data.collections["choques"].objects.link(o)
    o.matrix_world = T(ORIGEN)
    m = bpy.data.materials.get("choque")
    if m:
        me.materials.append(m)
    o.display_type = "WIRE"
    o.hide_render = True


def luz_area(nombre, centro, sx, sy, energia, color, z=None):
    l = bpy.data.lights.new(PREFIJO + nombre, "AREA")
    l.energy = energia
    l.color = color
    l.shape = "RECTANGLE"
    l.size, l.size_y = sx, sy
    o = bpy.data.objects.new(PREFIJO + nombre, l)
    COL.objects.link(o)
    o.matrix_world = T(ORIGEN) @ T((centro[0], centro[1], ALTO - 0.02 if z is None else z))
    return o


def uv_plano(o, eje_u, eje_v):
    me = o.data
    uv = me.uv_layers.new(name="pantalla")
    pts = [v.co for v in me.vertices]
    us, vs = [p.dot(eje_u) for p in pts], [p.dot(eje_v) for p in pts]
    u0, u1, v0, v1 = min(us), max(us), min(vs), max(vs)
    for poly in me.polygons:
        for li in poly.loop_indices:
            p = me.vertices[me.loops[li].vertex_index].co
            uv.data[li].uv = ((p.dot(eje_u) - u0) / max(1e-6, u1 - u0), (p.dot(eje_v) - v0) / max(1e-6, v1 - v0))


def marcar_pantalla(o, ident):
    o["pantalla_id"] = ident
    o["pantalla_gif"] = ""
    o["pantalla_anima"] = True


# ============================================================================================ geometria 2D
def arco(c, r, g0, g1, n=8):
    return [(c[0] + r * math.cos(math.radians(g0 + (g1 - g0) * k / n)), c[1] + r * math.sin(math.radians(g0 + (g1 - g0) * k / n))) for k in range(n + 1)]


def rect_redondo(a0, a1, b0, b1, r, n=6):
    pts = []
    for (ca, cb, g0) in ((a1 - r, b0 + r, -90), (a1 - r, b1 - r, 0), (a0 + r, b1 - r, 90), (a0 + r, b0 + r, 180)):
        pts += arco((ca, cb), r, g0, g0 + 90, n)
    return pts


def limpia(pts, cerrado=True):
    out = []
    for p in pts:
        if not out or (Vector(p) - Vector(out[-1])).length > 1e-5:
            out.append(p)
    if cerrado and len(out) > 2 and (Vector(out[0]) - Vector(out[-1])).length < 1e-5:
        out.pop()
    return out


def prisma(bm, pts, f, t0, t1, mi=0):
    """Poligono 2D (a, b) barrido en t: f(a, b, t) -> punto 3D."""
    pts = limpia(pts)
    A = [bm.verts.new(f(a, b, t0)) for a, b in pts]
    B = [bm.verts.new(f(a, b, t1)) for a, b in pts]
    n = len(pts)
    caras = [bm.faces.new(list(reversed(A))), bm.faces.new(B)]
    for i in range(n):
        j = (i + 1) % n
        caras.append(bm.faces.new((A[i], A[j], B[j], B[i])))
    for c in caras:
        c.material_index = mi
    return caras


def losa(bm, x0, x1, y0, y1, z0, z1, r, mi=0):
    """Losa de planta redondeada (radio r en las esquinas), de z0 a z1."""
    return prisma(bm, rect_redondo(x0, x1, y0, y1, r), lambda a, b, t: (a, b, t), z0, z1, mi)


def disco(bm, c, r, z0, z1, seg=40, mi=0):
    pts = [(c[0] + r * math.cos(2 * math.pi * k / seg), c[1] + r * math.sin(2 * math.pi * k / seg)) for k in range(seg)]
    return prisma(bm, pts, lambda a, b, t: (a, b, t), z0, z1, mi)


def cojin_plano(bm, O, U, N, s0, s1, z0, z1, grosor=0.20, borde=0.06, puff=0.25, hueco=0.012, nu=10, nv=12, mi=0,
                f0=None, f1=None):
    """Cojin sobre una pared plana, con cantos redondos y la cara abombada. Devuelve el contorno para el vivo.
    f0 / f1: funciones z -> s que recortan el canto de ese lado siguiendo una curva (el aro de una boca)."""
    O, U, N = Vector(O), Vector(U), Vector(N)
    alto = z1 - z0
    zs = [z0 + hueco + (alto - 2 * hueco) * j / nv for j in range(nv + 1)]
    fr, bk = {}, {}
    for j, z in enumerate(zs):
        a_ = max(s0, f0(z)) if f0 else s0
        b_ = min(s1, f1(z)) if f1 else s1
        ancho = b_ - a_
        dv = min(j, nv - j) / nv * alto
        for i in range(nu + 1):
            s = a_ + hueco + (ancho - 2 * hueco) * i / nu
            du = min(i, nu - i) / nu * ancho
            e = math.sin(min(1.0, min(du, dv) / borde) * math.pi / 2)
            d = max(0.004, grosor * e) + puff * grosor * math.sin(math.pi * i / nu) * math.sin(math.pi * j / nv) * e
            base = O + U * s + Z * z
            fr[i, j] = bm.verts.new(base + N * d)
            bk[i, j] = bm.verts.new(base)
    caras = []
    for i in range(nu):
        for j in range(nv):
            caras.append(bm.faces.new((fr[i, j], fr[i + 1, j], fr[i + 1, j + 1], fr[i, j + 1])))
            caras.append(bm.faces.new((bk[i, j], bk[i, j + 1], bk[i + 1, j + 1], bk[i + 1, j])))
    bo = [(i, 0) for i in range(nu)] + [(nu, j) for j in range(nv)] + [(i, nv) for i in range(nu, 0, -1)] + [(0, j) for j in range(nv, 0, -1)]
    for k in range(len(bo)):
        a_, b_ = bo[k], bo[(k + 1) % len(bo)]
        caras.append(bm.faces.new((fr[a_], bk[a_], bk[b_], fr[b_])))
    for c in caras:
        c.material_index = mi
        c.smooth = True
    ins = 2
    anillo_ij = [(i, ins) for i in range(ins, nu - ins + 1)] + [(nu - ins, j) for j in range(ins + 1, nv - ins + 1)] + \
                [(i, nv - ins) for i in range(nu - ins - 1, ins - 1, -1)] + [(ins, j) for j in range(nv - ins - 1, ins, -1)]
    return [fr[k].co.copy() for k in anillo_ij]


def intervalos(L, excl, margen=0.11, z0=0.0):
    """Tramos libres de [margen, L - margen] quitando los excluidos (a, b) o (a, b, z: solo filas que empiezan bajo z)."""
    libres = [(margen, L - margen)]
    for e in excl:
        a, b = e[0], e[1]
        if len(e) > 2 and z0 >= e[2] - 1e-6:
            continue
        nuevo = []
        for c, d in libres:
            if b <= c or a >= d:
                nuevo.append((c, d))
            else:
                if a > c:
                    nuevo.append((c, a))
                if b < d:
                    nuevo.append((b, d))
        libres = nuevo
    return [(c, d) for c, d in libres if d - c > 0.15]


# ============================================================================================ muros, cojines, cornisa
def mapa_muro(A, B):
    A, B = Vector((*A, 0)), Vector((*B, 0))
    U = (B - A).normalized()
    return A, U, Vector((-U.y, U.x, 0)), (B - A).length


def contorno_muro(L, vanos):
    pts = [(0.0, 0.0)]
    for s0, s1, h in sorted(vanos):
        pts += [(s0, 0.0)] + arco((s0 + R_VANO, h - R_VANO), R_VANO, 180, 90) + arco((s1 - R_VANO, h - R_VANO), R_VANO, 90, 0) + [(s1, 0.0)]
    pts += [(L, 0.0), (L, ALTO), (0.0, ALTO)]
    return pts


def muros(MUROS, planta, mat_suelo, mat_techo):
    """MUROS: (nombre, A, B, grosor, vanos [(s0, s1, alto)], bolsillo). Con bolsillo, el muro son dos pieles con una
    cavidad entre ellas (donde corre la puerta) y una tapa en la jamba de s0. planta: (x0, x1, y0, y1) del suelo."""
    bm, bmarco, bpie, bcep = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    for nombre, A2, B2, g, vanos, bolsillo in MUROS:
        A, U, Nw, L = mapa_muro(A2, B2)
        f = lambda s, z, t: A + U * s + Nw * t + Z * z
        if bolsillo:
            piel = (g - 0.06) / 2
            prisma(bm, contorno_muro(L, vanos), f, -g / 2, -g / 2 + piel)
            prisma(bm, contorno_muro(L, vanos), f, g / 2 - piel, g / 2)
            for s0, s1, h in vanos:
                # tapa de la jamba de s0 (la hoja sale hacia s1) y cepillos de sellado en los labios de la cavidad
                prisma(bm, [(s0 - 0.03, 0.0), (s0, 0.0), (s0, h - R_VANO), (s0 - 0.03, h - R_VANO)], f, -g / 2 + piel, g / 2 - piel)
                for t in (-0.03 + 0.004, 0.03 - 0.004):
                    pts = [(s1, 0.02), (s1, h - R_VANO)] + arco((s1 - R_VANO, h - R_VANO), R_VANO, 0, 90, 8)
                    tubo_camino(bcep, [f(s, z, t) for s, z in pts], 0.004, False, 6, 0, 0)
        else:
            prisma(bm, contorno_muro(L, vanos), f, -g / 2, g / 2)
        cortes = [0.0] + [v for s0, s1, h in sorted(vanos) for v in (s0, s1)] + [L]
        for k in range(0, len(cortes), 2):
            p, q = A + U * cortes[k] - Nw * g / 2, A + U * cortes[k + 1] + Nw * g / 2
            choque("%s_%d" % (nombre, k // 2), (min(p.x, q.x), min(p.y, q.y), 0), (max(p.x, q.x), max(p.y, q.y), ALTO))
        for i, (s0, s1, h) in enumerate(vanos):
            p, q = A + U * s0 - Nw * g / 2, A + U * s1 + Nw * g / 2
            choque("%s_dintel%d" % (nombre, i), (min(p.x, q.x), min(p.y, q.y), h), (max(p.x, q.x), max(p.y, q.y), ALTO))
            rt = 0.05
            for sg in (-1, 1):
                camino = [(s0, rt + 0.01)] + arco((s0 + R_VANO, h - R_VANO), R_VANO, 180, 90, 10) + \
                         arco((s1 - R_VANO, h - R_VANO), R_VANO, 90, 0, 10) + [(s1, rt + 0.01)]
                pts = [A + U * s + Nw * (sg * (g / 2 + rt)) + Z * z for s, z in limpia(camino, False)]
                tubo_camino(bmarco, pts, rt, cerrado=False, seg=14, pasadas=0)
                for s in (s0, s1):
                    c = A + U * s + Nw * (sg * (g / 2 + rt))
                    caja(bpie, (c.x - 0.06, c.y - 0.06, 0.0), (c.x + 0.06, c.y + 0.06, rt + 0.01))
    pieza("muros", bm, M_("estructura_calida"), bisel=0.015, seg=2)
    pieza("vanos_marco", bmarco, M_("vivo_cuero"))
    pieza("vanos_zapatas", bpie, M_("metal_calido"), bisel=0.012, seg=2)
    if bcep.verts:
        pieza("vanos_cepillos", bcep, M_("goma_calida"))
    x0, x1, y0, y1 = planta
    bs, bt = bmesh.new(), bmesh.new()
    caja(bs, (x0, y0, -0.12), (x1, y1, 0.0))
    caja(bt, (x0, y0, ALTO), (x1, y1, ALTO + 0.12))
    pieza("suelo", bs, mat_suelo, bisel=0.01, seg=2)
    pieza("techo", bt, mat_techo, bisel=0.01, seg=2)
    choque("suelo", (x0, y0, -0.12), (x1, y1, 0.0))
    choque("techo", (x0, y0, ALTO), (x1, y1, ALTO + 0.12))


def cojines(CARAS, mat_cojin, filas=None):
    """CARAS: (O, U, N, largo, excluidos). Zocalo acolchado por tramo y dos filas de cojines con vivo."""
    filas = filas or ((Z_COJIN[0], 1.30), (1.30, Z_COJIN[1]))
    bc, bv, bz = bmesh.new(), bmesh.new(), bmesh.new()
    for cara in CARAS:
        O2, U, N, L, excl = cara[:5]
        # sexto campo opcional (sc, fz): boca centrada en s = sc cuyo aro mide fz(z) de semiancho; los cojines de al
        # lado recortan su canto siguiendo esa curva en vez de dejar un hueco rectangular
        boca = cara[5] if len(cara) > 5 else None
        O = Vector((*O2, 0))
        ex0 = list(excl) + ([(boca[0] - boca[1](0.0), boca[0] + boca[1](0.0))] if boca else [])
        for a, b in intervalos(L, ex0):
            p, q = O + U * a, O + U * b + N * 0.06
            caja(bz, (min(p.x, q.x), min(p.y, q.y), 0.0), (max(p.x, q.x), max(p.y, q.y), Z_COJIN[0] - 0.004))
        for z0, z1 in filas:
            exf, m = list(excl), None
            if boca:
                m = min(boca[1](z0 + (z1 - z0) * t / 20) for t in range(21))
                exf.append((boca[0] - m, boca[0] + m))
            for a, b in intervalos(L, exf, z0=z0):
                n = max(1, round((b - a) / 0.9))
                w = (b - a) / n
                for k in range(n):
                    f0 = f1 = None
                    if m is not None and k == 0 and abs(a - (boca[0] + m)) < 1e-6:
                        f0 = lambda z, sc=boca[0], fz=boca[1]: sc + fz(z)
                    if m is not None and k == n - 1 and abs(b - (boca[0] - m)) < 1e-6:
                        f1 = lambda z, sc=boca[0], fz=boca[1]: sc - fz(z)
                    if f0 or f1:                            # un cojin que la curva deja demasiado estrecho no se pone
                        sa, sb = a + w * k, a + w * (k + 1)
                        estrecho = min((min(sb, f1(z)) if f1 else sb) - (max(sa, f0(z)) if f0 else sa)
                                       for z in (z0 + (z1 - z0) * t / 12 for t in range(13)))
                        if estrecho < 0.25:
                            continue
                    viv = cojin_plano(bc, O, U, N, a + w * k, a + w * (k + 1), z0, z1, f0=f0, f1=f1)
                    tubo_camino(bv, viv, 0.008, cerrado=True, seg=8)
    pieza("cojines", bc, mat_cojin)
    pieza("cojines_vivos", bv, M_("vivo_cuero"))
    pieza("zocalos", bz, M_("vivo_cuero"), bisel=0.04, seg=4)


def anillo_rect(bm, x0, x1, y0, y1, perfil, mi=0):
    perfil = limpia(perfil)
    rings = [[bm.verts.new(p) for p in ((x0 + d, y0 + d, z), (x1 - d, y0 + d, z), (x1 - d, y1 - d, z), (x0 + d, y1 - d, z))] for d, z in perfil]
    n = len(rings)
    for i in range(n):
        r0, r1 = rings[i], rings[(i + 1) % n]
        for k in range(4):
            bm.faces.new((r0[k], r0[(k + 1) % 4], r1[(k + 1) % 4], r1[k])).material_index = mi


def cornisa_abierta(bm, x0, x1, y0, y1, perfil, g, remate):
    """Cornisa alrededor del rectangulo, abierta en el muro y = y0 entre x = -g y x = g. Cada extremo se remata
    menguando el vuelo en un cuarto de circulo de largo `remate`, hasta morir contra el muro."""
    perfil = limpia(perfil)
    pasos = [(-g - remate * k / 6, y0, (0.0, 1.0), math.sin(k / 6 * math.pi / 2)) for k in range(7)]
    esquinas = [(x0, y0, (1, 1)), (x0, y1, (1, -1)), (x1, y1, (-1, -1)), (x1, y0, (-1, 1))]
    pasos += [(x, y, dd, 1.0) for (x, y, dd) in esquinas]
    pasos += [(g + remate * k / 6, y0, (0.0, 1.0), math.sin(k / 6 * math.pi / 2)) for k in range(6, -1, -1)]
    rings = []
    for (x, y, (dx, dy), e) in pasos:
        rings.append([bm.verts.new((x + dx * d * e, y + dy * d * e, z)) for d, z in perfil])
    n = len(perfil)
    for a_, b_ in zip(rings, rings[1:]):
        for k in range(n):
            bm.faces.new((a_[k], a_[(k + 1) % n], b_[(k + 1) % n], b_[k]))
    for r in (rings[0], rings[-1]):
        try:
            bm.faces.new(r)
        except ValueError:
            pass
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)


def cornisa(estancias, mat_cornisa, hueco_boca=None, boca_fondo=None):
    """hueco_boca: semiancho (m) del tramo del muro de y = y0 que la cornisa deja libre para el aro de la boca.
    boca_fondo: (xc, semiancho): la ultima estancia deja libre tambien su muro de y = y1 alrededor de x = xc."""
    bc, bl = bmesh.new(), bmesh.new()
    perfil = [(0.0, Z_CORNISA)] + arco((0.16, Z_CORNISA + 0.04), 0.04, -90, 0, 5) + arco((0.16, Z_CORNISA + 0.07), 0.04, 0, 90, 5) + [(0.0, Z_CORNISA + 0.11)]
    luz = [(0.05, Z_CORNISA + 0.11), (0.05, Z_CORNISA + 0.12), (0.15, Z_CORNISA + 0.12), (0.15, Z_CORNISA + 0.11)]
    for i, (x0, x1, y0, y1) in enumerate(estancias):
        if boca_fondo and i == len(estancias) - 1 and not (hueco_boca and i == 0):
            # se arma girada 180 grados (el muro de y1 pasa a ser el de y0, con la boca en x = 0) y se devuelve a su sitio
            xc, g = boca_fondo
            for dst, prf, gg, rem in ((bc, perfil, g + 0.25, 0.25), (bl, luz, g + 0.55, 0.05)):
                tmp = bmesh.new()
                cornisa_abierta(tmp, xc - x1, xc - x0, y0, y1, list(reversed(prf)), gg, rem)
                for v in tmp.verts:
                    v.co.x, v.co.y = xc - v.co.x, y0 + y1 - v.co.y
                me = bpy.data.meshes.new("_tmp_cornisa")
                tmp.to_mesh(me)
                dst.from_mesh(me)
                bpy.data.meshes.remove(me)
            continue
        if hueco_boca and i == 0:
            cornisa_abierta(bc, x0, x1, y0, y1, list(reversed(perfil)), hueco_boca + 0.25, 0.25)
            cornisa_abierta(bl, x0, x1, y0, y1, list(reversed(luz)), hueco_boca + 0.55, 0.05)
            continue
        anillo_rect(bc, x0, x1, y0, y1, list(reversed(perfil)))
        anillo_rect(bl, x0, x1, y0, y1, list(reversed(luz)))
    pieza("cornisa", bc, mat_cornisa, bisel=0.01, seg=2)
    pieza("cornisa_luz", bl, M_("luz_calida"), suave=False)


def puerta_bolsillo(nombre, A2, B2, g, s0, s1, h):
    """Hoja corredera dentro de la cavidad del muro (sale hacia s1), con lector de manos y piloto `estado` en la cara
    de la sala (N del muro). El origen de la hoja queda en su centro; `desliza` = lo que corre hacia s1."""
    A, U, Nw, L = mapa_muro(A2, B2)
    f = lambda s, z, t: A + U * s + Nw * t + Z * z
    r = R_VANO - 0.02
    hoja = [(s0 + 0.0, 0.012), (s1 + 0.04, 0.012)] + arco((s1 + 0.04 - r, h - 0.01 - r), r, 0, 90) + arco((s0 + r, h - 0.01 - r), r, 90, 180)
    bh = bmesh.new()
    prisma(bh, hoja, f, -0.022, 0.022)
    o = pieza(nombre + "_hoja", bh, M_("estructura_calida"), bisel=0.012, seg=3)
    c = f((s0 + s1) / 2, h / 2, 0.0)
    o.data.transform(T(-c))
    o.matrix_world = T(ORIGEN) @ T(c)
    o["desliza"] = (s1 - s0) + 0.02
    # lector y piloto en la cara de la sala, a la derecha del vano
    bl, bp = bmesh.new(), bmesh.new()
    sl = s1 + 0.22
    prisma(bl, rect_redondo(sl - 0.08, sl + 0.08, 1.05, 1.35, 0.03), f, g / 2, g / 2 + 0.03)
    o2 = pieza(nombre + "_lector", bl, M_("lector_cristal"), bisel=0.006, seg=2)
    bmesh.ops.create_uvsphere(bp, u_segments=16, v_segments=8, radius=0.018, matrix=T(f(sl, 1.45, g / 2 + 0.01)))
    op = pieza(nombre + "_piloto", bp, M_("piloto_estado"))
    op["estado"] = 0
    op.id_properties_ui("estado").update(min=0, max=2, description="0 abierta, 1 cerrada a mano, 2 cerrada por el sistema")
    p0, p1 = f(s0, 0, -0.03), f(s1, 0, 0.03)
    choque(nombre + "_hoja", (min(p0.x, p1.x), min(p0.y, p1.y), 0.0), (max(p0.x, p1.x), max(p0.y, p1.y), h))


def M_(n):
    return bpy.data.materials[n]
