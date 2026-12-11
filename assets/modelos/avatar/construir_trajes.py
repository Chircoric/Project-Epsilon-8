# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# El traje de vuelo con placas, modelado sobre cada cuerpo de raza:
#
#   blender --background avatar.blend --python construir_trajes.py -- avatar.blend raza [raza ...]
#
# Salen cuatro piezas por cuerpo (el juego pinta debajo el cuerpo entero como malla oscura):
#   traje_placas_<id>   placas rigidas (pecho, espalda, hombros, antebrazos, muslos, rodillas, espinillas) y botas
#   traje_detalle_<id>  cuello, cinturon, hebilla, bolsas y suelas
#   traje_luz_<id>      tiras de luz
#   traje_mochila_<id>  la mochila, apoyada en la placa de la espalda
# Es repetible.
import os
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
sys.dont_write_bytecode = True
from construir_cuerpos_tripo import alisar, aristas, brazos, centro_torso, coords, malla  # noqa: E402


def minimo(*campos, r=0.018):
    """El minimo con las esquinas redondeadas: > 0 es dentro de la placa."""
    m = campos[0]
    for c in campos[1:]:
        h = np.maximum(r - np.abs(m - c), 0.0) / r
        m = np.minimum(m, c) - h * h * r * 0.25
    return m


class Superficie:
    def __init__(self, ident):
        me = bpy.data.objects["cuerpo_" + ident].data
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.triangulate(bm, faces=bm.faces[:])
        bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=1, use_grid_fill=True)
        bmesh.ops.triangulate(bm, faces=bm.faces[:])
        tmp = bpy.data.meshes.new("_s")
        bm.to_mesh(tmp)
        bm.free()
        self.P = coords(tmp)
        self.yc = centro_torso(self.P)
        self.brazo, self.punta = brazos(tmp, self.yc)
        # Sin musculos: las placas van sobre una copia alisada del cuerpo.
        ab = aristas(tmp)
        w = np.ones(len(self.P))
        S = alisar(self.P.copy(), ab, w, 14, taubin=True)
        S = alisar(S, ab, w, 10)
        # Que ninguna placa quede por dentro del cuerpo: lo que el alisado hundio, vuelve afuera (suave).
        tmp.update()
        n0 = np.array([v.normal[:] for v in tmp.vertices])
        hundido = np.maximum(((self.P - S) * n0).sum(axis=1), 0.0)
        D = np.stack([hundido] * 3, axis=1)
        for _ in range(8):
            D = np.maximum(alisar(D, ab, w, 1), np.stack([hundido] * 3, axis=1) * 0.8)
        S = S + n0 * alisar(D, ab, w, 4)[:, :1]
        tmp.vertices.foreach_set("co", S.astype(np.float32).ravel())
        tmp.update()
        self.S = S
        N = alisar(np.array([v.normal[:] for v in tmp.vertices]), ab, w, 6)
        self.N = N / np.maximum(np.linalg.norm(N, axis=1), 1e-9)[:, None]
        self.F = [tuple(p.vertices) for p in tmp.polygons]
        bpy.data.meshes.remove(tmp)
        self.bvh = BVHTree.FromPolygons([Vector(p) for p in self.P], self.F)

    def placa(self, campo, alza, grueso=0.007):
        """Recorta la superficie por la linea campo = 0 (bordes limpios), la separa `alza` y le pone canto."""
        V, N, F, hechos = [], [], [], {}

        def vertice(i, j=None):
            k = (i, i) if j is None else (min(i, j), max(i, j))
            if k not in hechos:
                a, b = k
                t = 0.0 if a == b else float(campo[a] / (campo[a] - campo[b]))
                hechos[k] = len(V)
                V.append(self.S[a] * (1 - t) + self.S[b] * t)
                n = self.N[a] * (1 - t) + self.N[b] * t
                N.append(n / (np.linalg.norm(n) or 1.0))
            return hechos[k]

        for f in self.F:
            if all(campo[i] <= 0 for i in f):
                continue
            cara = []
            for k in range(3):
                i, j = f[k], f[(k + 1) % 3]
                if campo[i] > 0:
                    cara.append(vertice(i))
                if (campo[i] > 0) != (campo[j] > 0):
                    cara.append(vertice(i, j))
            if len(cara) >= 3:
                F.append(cara)
        if not F:
            return [], []
        V, N = np.array(V), np.array(N)
        arriba = V + N * (alza + grueso)
        abajo = V + N * alza
        dirigidas = {(f[k], f[(k + 1) % len(f)]) for f in F for k in range(len(f))}
        borde = [(a, b) for a, b in dirigidas if (b, a) not in dirigidas]
        # El borde recortado se relaja sobre si mismo: sin dientes.
        vecinos = {}
        for a, b in borde:
            vecinos.setdefault(a, []).append(b)
            vecinos.setdefault(b, []).append(a)
        for _ in range(10):
            for P in (arriba, abajo):
                nuevo = {a: 0.5 * P[a] + 0.5 * P[v].mean(axis=0) for a, v in vecinos.items() if len(v) == 2}
                for a, c in nuevo.items():
                    P[a] = c
        # El canto va con sus propios vertices, para que el borde quede marcado y no redondeado.
        todos = list(arriba)
        caras = list(F)
        for a, b in borde:
            k = len(todos)
            todos += [arriba[a], arriba[b], abajo[b], abajo[a]]
            caras.append([k + 1, k, k + 3, k + 2])
        return todos, caras


def juntar(partes):
    V, F = [], []
    for v, f in partes:
        base = len(V)
        V += list(v)
        F += [[base + i for i in c] for c in f]
    return V, F


def anillo(sup, z, filtro, centro, n=48):
    """El contorno del cuerpo a la altura z: radio por angulo alrededor de `centro` (el mayor, y alisado)."""
    s = (np.abs(sup.P[:, 2] - z) < 0.014) & filtro
    d = sup.P[s][:, :2] - centro
    ang = 2 * np.pi * np.arange(n) / n
    dirs = np.stack([np.cos(ang), np.sin(ang)], axis=1)
    r = (d @ dirs.T).max(axis=0)  # funcion de apoyo: un contorno convexo, como una correa tensa
    pts = []
    for k in range(n):
        a, b = dirs[k - 1], dirs[(k + 1) % n]
        pts.append(np.linalg.solve(np.stack([a, b]), np.array([r[k - 1], r[(k + 1) % n]])) * 0.5 + dirs[k] * r[k] * 0.5)
    return np.array(pts) + centro


def cinta(perfiles, tapas=(False, False)):
    """Un tubo de anillos [(contorno (n, 2), z)] de abajo arriba."""
    n = len(perfiles[0][0])
    V = [(p[0], p[1], z) for c, z in perfiles for p in c]
    F = []
    for k in range(len(perfiles) - 1):
        for i in range(n):
            a, b = k * n + i, k * n + (i + 1) % n
            F.append([a, b, b + n, a + n])
    if tapas[0]:
        F.append(list(range(n))[::-1])
    if tapas[1]:
        F.append([(len(perfiles) - 1) * n + i for i in range(n)])
    return V, F


def inflar(contorno, d):
    c = contorno.mean(axis=0)
    v = contorno - c
    return contorno + v / np.linalg.norm(v, axis=1)[:, None] * d


def bloque(centro, medidas, bisel=0.012):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * medidas[0], v.co.y * medidas[1], v.co.z * medidas[2])) + Vector(centro)
    bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bisel, segments=2, affect="EDGES", profile=0.5)
    bm.verts.index_update()
    V = [v.co.copy() for v in bm.verts]
    F = [[v.index for v in f.verts] for f in bm.faces]
    bm.free()
    return V, F


def pieza(nombre, partes, angulo=38):
    V, F = juntar(partes)
    ob = malla(nombre, V, F, "equipo")
    me = ob.data
    # Aristas marcadas donde la forma dobla: las placas y los bloques no se ven como goma.
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.normal_update()
    marcadas = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0.0) > np.radians(angulo)]
    bmesh.ops.split_edges(bm, edges=marcadas)
    bm.to_mesh(me)
    bm.free()
    me.update()
    print(f"  {nombre}: {len(me.vertices)} v")


def construir(ident):
    sup = Superficie(ident)
    P, br, pu = sup.P, sup.brazo, sup.punta
    # Los recortes se miden en la superficie alisada: asi las lineas salen rectas.
    x, y, z = sup.S[:, 0], sup.S[:, 1], sup.S[:, 2]
    X = np.abs(x)
    yc = sup.yc
    delante = yc - y          # > 0 por delante del eje del torso
    tronco = np.where(br, -0.02, 0.02)
    placas, detalle, luz = [], [], []
    # Pecho: dos piezas con una ranura en medio y el borde de abajo en V.
    placas.append(sup.placa(minimo(X - 0.007, 0.168 - X, z - (1.215 + 0.30 * np.maximum(X - 0.05, 0)), 1.415 - 0.25 * np.maximum(X - 0.07, 0) - z, delante - 0.02, tronco), 0.012, 0.011))
    # Abdomen: tres laminas.
    for z0, w in ((1.152, 0.098), (1.103, 0.088), (1.054, 0.080)):
        placas.append(sup.placa(minimo(w - X, z - z0, z0 + 0.040 - z, delante - 0.02, tronco, r=0.008), 0.010, 0.006))
    # Espalda.
    placas.append(sup.placa(minimo(0.155 - X, z - (1.13 + 0.5 * X), 1.43 - z, -delante - 0.03, tronco), 0.012, 0.011))
    # Hombreras y antebrazos (el eje del brazo: la distancia a la punta de los dedos).
    largo = np.percentile(pu[br & (z > 1.36)], 60)
    enbrazo = np.where(br | ((X > 0.19) & (z > 1.30)), 0.02, -0.02)
    placas.append(sup.placa(minimo(X - 0.185, pu - (largo - 0.15), z - 1.27, enbrazo, 1.50 - z, r=0.03), 0.018, 0.012))
    brazo = np.where(br, 0.02, -0.02)
    placas.append(sup.placa(minimo(pu - 0.215, 0.385 - pu, brazo, r=0.008), 0.013, 0.010))
    detalle.append(sup.placa(minimo(pu - 0.180, 0.212 - pu, brazo, r=0.004), 0.008, 0.008))
    luz.append(sup.placa(minimo(pu - 0.25, 0.35 - pu, 0.008 - np.abs(delante + 0.02), X - 0.30, brazo, r=0.004), 0.0255, 0.003))
    # Piernas: muslo por delante y por fuera, rodillera y espinillera.
    pierna = np.where(br, -0.02, 0.02)
    medio = {}
    for h in (0.74, 0.52, 0.33):
        s = (np.abs(z - h) < 0.015) & (x > 0.01) & ~br
        medio[h] = (0.5 * (x[s].min() + x[s].max()), 0.5 * (y[s].min() + y[s].max()))
    cx, cy = medio[0.74]
    placas.append(sup.placa(minimo(z - (0.64 + 0.3 * np.abs(X - cx)), 0.86 - 0.4 * np.maximum(cx - X, 0) - z, np.maximum(cy - y - 0.015, np.minimum(X - cx - 0.035, cy - y + 0.04)), X - 0.045, pierna), 0.011, 0.010))
    cx, cy = medio[0.52]
    placas.append(sup.placa(minimo(0.052 - np.abs(X - cx), 0.062 - np.abs(z - 0.52), cy - y - 0.01, pierna, r=0.035), 0.017, 0.012))
    cx, cy = medio[0.33]
    placas.append(sup.placa(minimo(z - 0.23, 0.44 - 1.2 * np.abs(X - cx) - z, cy - y + 0.012, pierna), 0.013, 0.010))
    luz.append(sup.placa(minimo(z - 0.27, 0.39 - z, 0.007 - np.abs(X - cx), cy - y, pierna, r=0.004), 0.0255, 0.003))
    # Luces del pecho.
    luz.append(sup.placa(minimo(X - 0.05, 0.12 - X, 0.006 - np.abs(z - 1.352), delante - 0.02, tronco, r=0.004), 0.031, 0.003))

    # Botas: contornos apilados alrededor de cada pie, con suela.
    for lado in (1, -1):
        suyo = (x * lado > 0.0) & ~br
        pie = suyo & (z < 0.06)
        c = np.array((P[pie, 0].mean(), P[pie, 1].mean()))
        perfiles = []
        for h, d in ((0.045, 0.012), (0.075, 0.012), (0.11, 0.012), (0.15, 0.012), (0.19, 0.014), (0.215, 0.017)):
            s = suyo & (np.abs(z - h) < 0.02)
            cc = np.array((P[s, 0].mean(), P[s, 1].mean())) if h > 0.1 else c
            banda = suyo if h > 0.1 else suyo & (z < h + 0.03)
            perfiles.append((inflar(anillo(sup, h, banda, cc), d), h))
        suelo = float(z[pie].min())
        perfiles.insert(0, (perfiles[0][0], suelo + 0.012))
        placas.append(cinta(perfiles, tapas=(False, False)))
        boca = perfiles[-1][0]
        detalle.append(cinta([(inflar(boca, 0.003), 0.200), (inflar(boca, 0.006), 0.212), (inflar(boca, 0.003), 0.228), (inflar(boca, -0.012), 0.228)]))
        base = perfiles[0][0]
        detalle.append(cinta([(inflar(base, 0.0), suelo - 0.006), (inflar(base, 0.009), suelo), (inflar(base, 0.009), suelo + 0.022), (inflar(base, 0.001), suelo + 0.028)], tapas=(True, False)))

    # Cuello rigido y cinturon.
    centro = np.array((0.0, yc))
    cuello = (X < 0.12) & ~br
    bajo = inflar(anillo(sup, 1.455, cuello & (X < 0.095), centro), 0.016)
    alto = inflar(anillo(sup, 1.49, cuello & (X < 0.085), centro), 0.014)
    detalle.append(cinta([(inflar(bajo, 0.016), 1.425), (bajo, 1.455), (alto, 1.495), (inflar(alto, -0.008), 1.497), (inflar(alto, -0.012), 1.48)]))
    cintura = ~br & (X < 0.24)
    c0 = inflar(anillo(sup, 0.985, cintura, centro), 0.010)
    c1 = inflar(anillo(sup, 1.030, cintura, centro), 0.010)
    detalle.append(cinta([(inflar(c0, -0.008), 0.982), (c0, 0.988), (c1, 1.028), (inflar(c1, -0.008), 1.034)]))
    frente = float(min(c0[:, 1].min(), c1[:, 1].min()))
    placas.append(bloque((0.0, frente - 0.004, 1.008), (0.075, 0.020, 0.052), 0.007))
    luz.append(bloque((0.0, frente - 0.015, 1.008), (0.030, 0.004, 0.008), 0.0015))
    ancho = float(c0[:, 0].max())
    for lado in (1, -1):
        detalle.append(bloque((lado * (ancho + 0.008), yc + 0.01, 0.985), (0.034, 0.070, 0.085)))

    # Mochila, apoyada en la placa de la espalda.
    s = (X < 0.12) & (z > 1.14) & (z < 1.40) & ~br
    espalda = float(y[s].max()) + 0.018
    mochila = [bloque((0.0, espalda + 0.050, 1.285), (0.215, 0.100, 0.285), 0.032)]
    mochila.append(bloque((0.0, espalda + 0.103, 1.305), (0.130, 0.022, 0.165), 0.009))
    for lado in (1, -1):
        mochila.append(bloque((lado * 0.120, espalda + 0.045, 1.250), (0.050, 0.068, 0.190), 0.022))
        luz.append(bloque((lado * 0.040, espalda + 0.116, 1.355), (0.016, 0.006, 0.034), 0.002))

    pieza("traje_placas_" + ident, placas)
    pieza("traje_detalle_" + ident, detalle)
    pieza("traje_luz_" + ident, luz)
    pieza("traje_mochila_" + ident, mochila)


def main():
    a = sys.argv[sys.argv.index("--") + 1:]
    for ident in a[1:]:
        print(ident)
        construir(ident)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(a[0]))


main()
