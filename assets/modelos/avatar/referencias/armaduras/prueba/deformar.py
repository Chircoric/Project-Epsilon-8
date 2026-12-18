# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Prueba de ajuste de armadura. Ejecutar desde esta carpeta:
#   blender -b --python probar.py -- <carpeta de salida>
import math
import numpy as np

NA, NZ, HOLGURA = 48, 24, 0.012

def deformar_pecho(partes, cuerpo):
    """Empuja la coraza hacia fuera donde el torso la atraviesa, sin cambiar su grosor."""
    p = np.array([v.co for o in partes for v in o.data.vertices])
    z0, z1 = p[:, 2].min(), p[:, 2].max()
    cy = -0.045
    def casilla(c):
        a = (math.atan2(c[1] - cy, c[0]) / (2 * math.pi)) % 1.0 * NA
        h = (c[2] - z0) / (z1 - z0) * (NZ - 1)
        return a, h, math.hypot(c[0], c[1] - cy)
    torso = np.zeros((NZ, NA))
    coraza = np.full((NZ, NA), 9.0)
    for v in cuerpo.data.vertices:
        c = v.co
        if z0 <= c.z <= z1 and abs(c.x) < 0.16:
            a, h, r = casilla(c)
            i, j = int(round(h)), int(a) % NA
            torso[i, j] = max(torso[i, j], r)
    grande = max(partes, key=lambda o: len(o.data.vertices))
    for v in grande.data.vertices:
        a, h, r = casilla(v.co)
        i, j = int(round(h)), int(a) % NA
        coraza[i, j] = min(coraza[i, j], r)
    falta = np.where((torso > 0) & (coraza < 9), np.maximum(0, torso + HOLGURA - coraza), 0)
    # por encima de la axila mandan hombros y cuello, que la coraza no debe rodear
    falta[int(NZ * 0.68):] = 0
    falta = np.minimum(falta, 0.06)
    # ensanchar y suavizar para que no queden escalones
    espejo = (NA // 2 - np.arange(NA)) % NA
    falta = np.maximum(falta, falta[:, espejo])
    for modo in (np.max, np.max) + (np.mean,) * 8:
        vec = []
        for di in (-1, 0, 1):
            f = falta[np.clip(np.arange(NZ) + di, 0, NZ - 1)]
            vec += [np.roll(f, dj, axis=1) for dj in (-1, 0, 1)]
        falta = modo(np.array(vec), axis=0)
    def empuje(co):
        a, h, r = casilla(co)
        a -= 0.5
        h = min(max(h, 0), NZ - 1.001)
        i, j = int(h), int(math.floor(a))
        u, w = h - i, a - j
        d = sum(falta[i + di, (j + dj) % NA] * (u if di else 1 - u) * (w if dj else 1 - w)
                for di in (0, 1) for dj in (0, 1))
        return (co[0] / r * d, (co[1] - cy) / r * d) if r > 1e-4 else (0.0, 0.0)
    for o in partes:
        if o == grande or max(v.co.z for v in o.data.vertices) > z0 + 0.75 * (z1 - z0):
            for v in o.data.vertices:
                dx, dy = empuje(v.co)
                v.co.x += dx
                v.co.y += dy
        else:
            todos = np.array([empuje(v.co) for v in o.data.vertices])
            medio = todos.mean(axis=0)
            largo = float(np.linalg.norm(medio))
            e = medio * ((np.linalg.norm(todos, axis=1).max() + 0.003) / largo) if largo > 1e-6 else medio
            for v in o.data.vertices:
                v.co.x += float(e[0])
                v.co.y += float(e[1])
    print('FALTA max mm', round(float(falta.max()) * 1000))

def casco_felino(partes):
    """Visor adelantado para el hocico y cupula mas alta para las orejas; el aro no cambia."""
    cy, cz = -0.06, 1.69
    def suave(t):
        t = min(max(t, 0), 1)
        return t * t * (3 - 2 * t)
    for o in partes:
        for v in o.data.vertices:
            c = v.co
            w = suave((c.z - 1.565) / 0.025)
            if c.y < cy:
                c.y -= 0.065 * w * suave((cy - c.y) / 0.15)
            c.x *= 1 + 0.08 * w
            if c.z > cz:
                c.z += 0.032 * suave((c.z - cz) / 0.15)
