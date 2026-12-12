# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Plantas y piedras de la zona recreativa, por procedimiento. Lo carga construir_recreativa.py. Cada funcion devuelve
# una malla (bpy Mesh) con el pie en el origen, que luego se reparte en copias enlazadas.
import math
import random

import bmesh
import bpy
from mathutils import Matrix, Vector, noise


def _malla(nombre, bm, mats, suave=True):
    me = bpy.data.meshes.new(nombre)
    bm.normal_update()
    bm.to_mesh(me)
    bm.free()
    for m in mats:
        me.materials.append(m)
    for p in me.polygons:
        p.use_smooth = suave
    return me


def tubo(bm, pts, radios, seg=8, mi=0):
    """Tubo de radio variable por los puntos."""
    P = [Vector(p) for p in pts]
    previo, lado = None, None
    for i, p in enumerate(P):
        t = (P[min(i + 1, len(P) - 1)] - P[max(i - 1, 0)]).normalized()
        if lado is None:
            lado = t.orthogonal().normalized()
        lado = (lado - t * lado.dot(t)).normalized()
        b = t.cross(lado)
        r = radios[i] if hasattr(radios, "__len__") else radios
        an = [bm.verts.new(p + (lado * math.cos(a) + b * math.sin(a)) * r) for a in (2 * math.pi * k / seg for k in range(seg))]
        if previo:
            for k in range(seg):
                bm.faces.new((previo[k], previo[(k + 1) % seg], an[(k + 1) % seg], an[k])).material_index = mi
        previo = an


def hoja(bm, base, d, largo, ancho, caida=0.4, seg=5, mi=0, pliegue=0.18, forma=None, giro=0.0):
    """Hoja doblada por el nervio: sale de base en la direccion d y se vence por su peso."""
    d = Vector(d).normalized()
    lado = d.cross(Vector((0, 0, 1)))
    if lado.length < 1e-3:
        lado = Vector((1, 0, 0))
    lado = (Matrix.Rotation(giro, 3, d) @ lado.normalized())
    p, paso, fila = Vector(base), largo / seg, None
    uvl = bm.loops.layers.uv.verify()
    for i in range(seg + 1):
        t = i / seg
        w = ancho * (forma(t) if forma else math.sin(math.pi * (0.06 + 0.94 * t) ** 0.8))
        n = lado.cross(d).normalized()
        v = [bm.verts.new(p - lado * w * 0.5 + n * w * pliegue), bm.verts.new(p), bm.verts.new(p + lado * w * 0.5 + n * w * pliegue)]
        if fila:
            for k in (0, 1):
                f = bm.faces.new((fila[k], fila[k + 1], v[k + 1], v[k]))
                f.material_index = mi
                for lp, uv in zip(f.loops, ((k / 2, (i - 1) / seg), ((k + 1) / 2, (i - 1) / seg), ((k + 1) / 2, t), (k / 2, t))):
                    lp[uvl].uv = uv
        fila = v
        p = p + d * paso
        d = (d + Vector((0, 0, -caida / seg))).normalized()
    return p


def curva(base, d, largo, caida, n):
    p, d, out = Vector(base), Vector(d).normalized(), []
    for i in range(n + 1):
        out.append((p.copy(), d.copy()))
        p += d * (largo / n)
        d = (d + Vector((0, 0, -caida / n))).normalized()
    return out


def fronda(bm, base, d, largo, caida, pares, largo_f, ancho_f, mi_t, mi_h, angulo=0.9):
    """Rama con foliolos a los dos lados (helechos y palmeras)."""
    pts = curva(base, d, largo, caida, pares)
    tubo(bm, [p for p, _ in pts], [0.012 * largo * (1 - 0.8 * i / pares) for i in range(pares + 1)], 5, mi_t)
    for i, (p, t) in enumerate(pts[1:], 1):
        s = i / pares
        lado = t.cross(Vector((0, 0, 1))).normalized()
        L = largo_f * math.sin(math.pi * (0.12 + 0.86 * s)) ** 0.7
        for sg in (-1, 1):
            dd = (t * math.cos(angulo) + lado * sg * math.sin(angulo) + Vector((0, 0, 0.12))).normalized()
            hoja(bm, p, dd, L, ancho_f * (0.5 + 0.5 * L / largo_f), 0.5, 3, mi_h)


def helecho(mats, sem):
    r = random.Random(sem)
    bm = bmesh.new()
    n = 15
    for k in range(n):
        a = 2 * math.pi * k / n + r.uniform(-0.2, 0.2)
        el = r.uniform(0.5, 1.25)
        fronda(bm, (0, 0, 0), (math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el)), r.uniform(0.6, 1.0), 1.7, 13,
               0.2, 0.05, 1, 0)
    return _malla("pl_helecho", bm, mats)


def palmera(mats, sem, alto=5.0):
    r = random.Random(sem)
    bm = bmesh.new()
    inc = Vector((r.uniform(-0.6, 0.6), r.uniform(-0.6, 0.6), 0))
    pts, rad = [], []
    for i in range(41):
        t = i / 40
        pts.append(inc * t * t + Vector((0, 0, alto * t)))
        rad.append((0.2 - 0.09 * t + 0.1 * max(0, 0.08 - t) / 0.08) * (1.0 + (0.1 if i % 2 else -0.04)))
    tubo(bm, pts, rad, 12, 1)
    # munones de las ramas cortadas, en espiral: cortos y gastados abajo, grandes y apretados en la pina de arriba
    n_mun = int(alto * 62)
    for k in range(n_mun):
        t = 0.12 + 0.86 * (k / n_mun) ** 0.8
        i = min(39, int(t * 40))
        f = t * 40 - i
        eje = pts[i].lerp(pts[i + 1], f)
        rr = rad[i] + (rad[i + 1] - rad[i]) * f
        tg = (pts[i + 1] - pts[i]).normalized()
        a = k * 2.399963 + r.uniform(-0.08, 0.08)
        fuera = Vector((math.cos(a), math.sin(a), 0))
        fuera = (fuera - tg * fuera.dot(tg)).normalized()
        pina = max(0.0, (t - 0.8) / 0.18)
        largo = (0.05 + 0.12 * t + 0.16 * pina) * r.uniform(0.75, 1.2)
        ancho = (0.11 + 0.05 * pina) * r.uniform(0.85, 1.15)
        munon(bm, eje + fuera * rr * 0.82, fuera, tg, largo, ancho, 0.05 + 0.03 * pina, 0.55 + 0.25 * pina, 1, 3)
    top = pts[-1]
    for k in range(22):
        a = k * 2.399963
        el = 1.25 - 1.5 * k / 22
        fronda(bm, top, (math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el)), r.uniform(2.0, 2.6), 1.6, 22,
               0.62, 0.06, 2, 0, 0.8)
    return _malla("pl_palmera", bm, mats)


def munon(bm, base, fuera, arriba, largo, ancho, grueso, subida, mi_lado, mi_corte):
    """Base de una rama cortada: cuna aplastada que sale del tronco hacia fuera y arriba, con el corte en bisel."""
    d = (fuera * (1 - subida) + arriba * subida).normalized()
    lado = d.cross(fuera if abs(d.dot(fuera)) < 0.99 else arriba).normalized()
    nrm = lado.cross(d).normalized()
    if nrm.dot(fuera) < 0:
        nrm = -nrm
    anillos = []
    for s, k, sesgo in ((0.0, 1.0, 0.0), (0.55, 0.92, 0.0), (1.0, 0.78, 1.0)):
        c = base + d * largo * s + arriba * (largo * 0.35 * sesgo)       # el corte sube por fuera: queda en bisel
        w, h = ancho * k * 0.5, grueso * k * 0.5
        anillos.append([bm.verts.new(c + lado * x * w + nrm * y * h) for x, y in ((-1, -0.6), (1, -0.6), (0.75, 1), (-0.75, 1))])
    for a0, a1 in zip(anillos[:-1], anillos[1:]):
        for j in range(4):
            bm.faces.new((a0[j], a0[(j + 1) % 4], a1[(j + 1) % 4], a1[j])).material_index = mi_lado
    bm.faces.new(anillos[-1]).material_index = mi_corte


def platanera(mats, sem, alto=1.5):
    """Hojas grandes de ave del paraiso."""
    r = random.Random(sem)
    bm = bmesh.new()
    for k in range(11):
        a = k * 2.399963
        el = 1.4 - 0.07 * k
        d = Vector((math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el)))
        c = curva((0, 0, 0), d, alto * r.uniform(0.6, 1.0), 0.35, 6)
        tubo(bm, [p for p, _ in c], [0.03 - 0.003 * i for i in range(7)], 6, 1)
        hoja(bm, c[-1][0], c[-1][1], r.uniform(0.9, 1.3), r.uniform(0.34, 0.46), 1.3, 9, 0, 0.14)
    return _malla("pl_platanera", bm, mats)


def monstera(mats, sem):
    r = random.Random(sem)
    bm = bmesh.new()

    def forma(t):
        return max(0.02, (1 - t) ** 0.55 * min(1.0, 0.55 + 3 * t) * (1.0 if int(t * 10) % 2 == 0 else 0.6))
    for k in range(13):
        a = k * 2.399963
        el = 1.2 - 0.06 * k
        d = Vector((math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el)))
        c = curva((0, 0, 0), d, r.uniform(0.4, 0.85), 0.5, 5)
        tubo(bm, [p for p, _ in c], 0.012, 5, 1)
        e = c[-1][1]
        hoja(bm, c[-1][0], Vector((e.x, e.y, e.z * 0.2)), r.uniform(0.38, 0.55), r.uniform(0.38, 0.5), 0.9, 10, 0, 0.1, forma)
    return _malla("pl_monstera", bm, mats)


def bambu(mats, sem):
    r = random.Random(sem)
    bm = bmesh.new()
    for k in range(13):
        a, ra = r.uniform(0, 6.28), 0.75 * math.sqrt(r.random())
        base = Vector((ra * math.cos(a), ra * math.sin(a), 0))
        alto, rc = r.uniform(3.2, 5.6), r.uniform(0.022, 0.038)
        inc = Vector((math.cos(a), math.sin(a), 0)) * r.uniform(0.1, 0.6)
        nud = int(alto / 0.32)
        pts, rad = [], []
        for i in range(nud):
            for f, kk in ((0.0, 1.2), (0.12, 1.0), (0.88, 1.0)):
                t = (i + f) / nud
                pts.append(base + inc * t ** 2.2 + Vector((0, 0, alto * t)))
                rad.append(rc * kk * (1 - 0.6 * t))
        tubo(bm, pts, rad, 8, 1)
        for i in range(nud // 3, nud):
            p = pts[i * 3]
            for _ in range(2):
                b = r.uniform(0, 6.28)
                d = Vector((math.cos(b), math.sin(b), r.uniform(0.2, 0.8)))
                q = p + d.normalized() * r.uniform(0.25, 0.5)
                tubo(bm, [p, q], 0.005, 4, 1)
                for _ in range(4):
                    b2 = b + r.uniform(-1.0, 1.0)
                    hoja(bm, p.lerp(q, r.uniform(0.5, 1)), (math.cos(b2), math.sin(b2), r.uniform(-0.2, 0.4)), r.uniform(0.2, 0.34), 0.035, 1.1, 3, 0)
    return _malla("pl_bambu", bm, mats)


def arbol(mats, sem, alto=5.5):
    """Arbol de copa ancha: ramas por recursion y hojas en las ultimas."""
    r = random.Random(sem)
    bm = bmesh.new()

    def rama(p, d, largo, rad, nivel):
        pts, q, dd = [p], Vector(p), Vector(d)
        for _ in range(4):
            dd = (dd + Vector((r.uniform(-1, 1), r.uniform(-1, 1), r.uniform(-0.2, 0.5))) * 0.16).normalized()
            q = q + dd * largo / 4
            pts.append(q.copy())
        tubo(bm, pts, [rad * (1 - 0.1 * i) for i in range(5)], 10 if nivel == 0 else 6 if nivel < 3 else 4, 1)
        if nivel >= 3:
            for _ in range(26):
                pb = pts[r.randint(1, 4)]
                a = r.uniform(0, 6.28)
                hoja(bm, pb, (math.cos(a), math.sin(a), r.uniform(-0.3, 0.8)), r.uniform(0.2, 0.33), r.uniform(0.09, 0.14), 0.8, 3, 0)
        if nivel < 4:
            hijos = 4 if nivel == 0 else 3
            a0 = r.uniform(0, 6.28)
            for k in range(hijos):
                a = a0 + 2 * math.pi * k / hijos + r.uniform(-0.4, 0.4)
                ab = r.uniform(0.45, 0.85)
                lat = dd.orthogonal().normalized()
                nd = Matrix.Rotation(a, 3, dd) @ (dd * math.cos(ab) + lat * math.sin(ab))
                rama(pts[-1] if k else pts[-2], nd, largo * r.uniform(0.6, 0.78), rad * 0.6, nivel + 1)
    # raices que se abren en el pie
    for k in range(6):
        a = k * 1.05 + r.uniform(-0.2, 0.2)
        tubo(bm, [(0, 0, 0.5), (0.18 * math.cos(a), 0.18 * math.sin(a), 0.18), (0.55 * math.cos(a), 0.55 * math.sin(a), -0.08)], [0.1, 0.09, 0.03], 7, 1)
    rama(Vector((0, 0, -0.1)), Vector((0, 0, 1)), alto * 0.36, 0.17, 0)
    return _malla("pl_arbol", bm, mats)


def hierba(mats, sem, n=34, alto=0.26, radio=0.2):
    r = random.Random(sem)
    bm = bmesh.new()
    for _ in range(n):
        a, ra, b = r.uniform(0, 6.28), radio * math.sqrt(r.random()), r.uniform(0, 6.28)
        hoja(bm, (ra * math.cos(a), ra * math.sin(a), 0), (math.cos(b) * 0.4, math.sin(b) * 0.4, 1), alto * r.uniform(0.5, 1.1), 0.014, 1.1, 3, 0)
    return _malla("pl_hierba", bm, mats)


def flores(mats, sem):
    """Mata con flores de seis petalos; mats: hoja, tallo, petalo, centro."""
    r = random.Random(sem)
    bm = bmesh.new()
    for _ in range(26):
        b = r.uniform(0, 6.28)
        hoja(bm, (0, 0, 0), (math.cos(b), math.sin(b), r.uniform(0.6, 2)), r.uniform(0.2, 0.42), 0.045, 1.2, 4, 0)
    for _ in range(9):
        b = r.uniform(0, 6.28)
        c = curva((0, 0, 0), (math.cos(b) * 0.4, math.sin(b) * 0.4, 1), r.uniform(0.3, 0.55), 0.25, 4)
        tubo(bm, [p for p, _ in c], 0.005, 4, 1)
        for k in range(6):
            a = k * math.pi / 3
            hoja(bm, c[-1][0], (math.cos(a), math.sin(a), 0.6), 0.085, 0.055, 0.9, 3, 2)
        g = bmesh.ops.create_icosphere(bm, subdivisions=1, radius=0.018, matrix=Matrix.Translation(c[-1][0] + Vector((0, 0, 0.012))))
        for f in {f for v in g["verts"] for f in v.link_faces}:
            f.material_index = 3
    return _malla("pl_flores", bm, mats)


def enredadera(mats, sem, largo=2.4):
    """Cuelga de z = 0 hacia abajo."""
    r = random.Random(sem)
    bm = bmesh.new()
    for _ in range(7):
        L = largo * r.uniform(0.4, 1)
        n = int(L / 0.12) + 2
        p = Vector((r.uniform(-0.3, 0.3), r.uniform(-0.1, 0.1), 0))
        pts = []
        for i in range(n):
            pts.append(p.copy())
            p += Vector((r.uniform(-0.02, 0.02), r.uniform(-0.02, 0.02), -L / n))
        tubo(bm, pts, 0.005, 4, 1)
        for q in pts:
            for _ in range(2):
                b = r.uniform(0, 6.28)
                hoja(bm, q, (math.cos(b), math.sin(b), 0.1), r.uniform(0.07, 0.12), r.uniform(0.06, 0.09), 1.4, 4, 0,
                     forma=lambda t: max(0.02, (1 - t) ** 0.6 * min(1, 0.5 + 4 * t)))
    return _malla("pl_enredadera", bm, mats)


def nenufar(mats, sem):
    r = random.Random(sem)
    bm = bmesh.new()
    for k in range(6):
        a, d, R = k * 1.1, r.uniform(0.0, 0.5) if k else 0, r.uniform(0.14, 0.26)
        c = Vector((d * math.cos(a) * 1.4, d * math.sin(a) * 1.4, 0.012 + 0.002 * k))
        cv = bm.verts.new(c)
        g0 = r.uniform(0, 6)
        vs = [bm.verts.new(c + Vector((R * math.cos(g0 + 0.2 + 5.9 * i / 18), R * math.sin(g0 + 0.2 + 5.9 * i / 18), 0.012))) for i in range(19)]
        for i in range(18):
            bm.faces.new((cv, vs[i], vs[i + 1])).material_index = 0
    for anillo, (n, el, L) in enumerate(((9, 0.5, 0.13), (7, 0.9, 0.1))):
        for k in range(n):
            a = 2 * math.pi * k / n + anillo * 0.3
            hoja(bm, (0.1, 0.05, 0.03), (math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el)), L, 0.045, -0.5, 4, 2)
    return _malla("pl_nenufar", bm, mats)


def piedra(mats, sem, sub=4, planos=11, aplastada=0.75):
    """Canto facetado: una bola cortada por planos al azar, con relieve grueso y fino encima."""
    r = random.Random(sem)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    cortes = []
    for _ in range(planos):
        v = Vector((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, 0.8))).normalized()
        cortes.append((v, r.uniform(0.62, 0.86)))
    off = Vector((sem * 7.13, sem * 3.7, sem * 1.9))
    for v in bm.verts:
        p = v.co.copy()
        for n, d in cortes:
            k = p.dot(n) - d
            if k > 0:
                p -= n * k * 0.93
        dn = p.normalized()
        p += dn * (noise.fractal(p * 1.6 + off, 1.0, 2.0, 4) * 0.09 + noise.fractal(p * 7 + off, 0.9, 2.1, 4) * 0.022)
        estrato = noise.noise(Vector((0.4 * p.x, 0.4 * p.y, p.z * 6)) + off)
        p += Vector((dn.x, dn.y, 0)) * estrato * 0.035
        v.co = Vector((p.x, p.y, p.z * aplastada))
    return _malla("piedra_%d" % sem, bm, mats)
