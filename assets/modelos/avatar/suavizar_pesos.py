# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# suavizar_pesos.py - Alisado de pesos de piel cerca de las articulaciones (lo usan transferir_pesos.py y
# transferir_pesos_razas.py). Con la mezcla lineal de huesos, un salto brusco de pesos en el hombro, el codo, la cadera o
# la rodilla se ve como un escalon o un pliegue al doblar; aqui se mezcla cada vertice con sus vecinos, con mas fuerza
# cuanto mas cerca de la articulacion, y se vuelve a dejar en 4 huesos.

import numpy as np

# hueso (su cabeza es la articulacion): radio en m dentro del cual se alisa
ARTICULACIONES = {"upperarm": 0.30, "lowerarm": 0.10, "hand": 0.07, "thigh": 0.15, "calf": 0.12, "foot": 0.08,
                  "clavicle": 0.18, "neck_01": 0.09}
VUELTAS = 120
FUERZA = 0.9
MAX_HUESOS = 4


def suavizar(W, P, aristas, huesos, arm):
    """W: pesos (n, huesos). P: posiciones de los vertices (n, 3). aristas: (m, 2). huesos: nombres en el orden de W.
    arm: el esqueleto de Blender (de el salen las articulaciones)."""
    fuerza = np.zeros(len(P))
    for nombre, radio in ARTICULACIONES.items():
        for lado in ("_l", "_r"):
            b = arm.data.bones.get(nombre + (lado if not nombre.endswith("_01") else ""))
            if b is None:
                continue
            d = np.linalg.norm(P - np.array(b.head_local), axis=1)
            k = np.clip(1 - d / radio, 0, 1)
            fuerza = np.maximum(fuerza, k * k * (3 - 2 * k))
        if nombre.endswith("_01"):
            break
    cuenta = np.zeros(len(W))
    np.add.at(cuenta, aristas[:, 0], 1)
    np.add.at(cuenta, aristas[:, 1], 1)
    cuenta = np.maximum(cuenta, 1)[:, None]
    f = (FUERZA * fuerza)[:, None]
    for _ in range(VUELTAS):
        suma = np.zeros_like(W)
        np.add.at(suma, aristas[:, 0], W[aristas[:, 1]])
        np.add.at(suma, aristas[:, 1], W[aristas[:, 0]])
        W = (1 - f) * W + f * suma / cuenta
    orden = np.argsort(-W, axis=1)[:, MAX_HUESOS:]
    np.put_along_axis(W, orden, 0, axis=1)
    W[W < 0.02] = 0
    return W / np.maximum(W.sum(1), 1e-9)[:, None]
