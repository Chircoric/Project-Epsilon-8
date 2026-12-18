# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# alisar_corva_razas.py - Alisa en reposo la malla de la corva (detras de la rodilla) de cuerpo_felino_h y cuerpo_felino, y la
# muesca del lado interno de la rodilla de felino. La malla de Tripo trae pliegues esculpidos ahi que, al doblar la pierna, se
# apilan en bordes dentados (la piel por huesos no puede quitarlos). Toca avatar.blend: lo abre, cambia solo esas dos mallas
# y lo guarda.
#
#   blender --background avatar.blend --python alisar_corva_razas.py
#
# Despues: exportar_avatar.py, transferir_pesos_razas.py -- felino felino_h y exportar_rig.py. Es idempotente solo a medias
# (alisar dos veces alisa mas): ejecutalo una vez sobre la malla sin alisar.
# El alisado es de Taubin (un paso que alisa y otro que devuelve el volumen), con una mascara suave: la franja de detras del
# eje de la rodilla (de 5 a 10 cm arriba y abajo de el, 13 cm a cada lado) y dos esferas en la muesca.

import bpy
import numpy as np

RAZAS = ("cuerpo_felino_h", "cuerpo_felino")
RODILLAS = {1: np.array((0.140, 0.0, 0.542)), -1: np.array((-0.133, 0.0, 0.542))}   # eje de la rodilla (cabeza de calf) en reposo
VUELTAS = 15
MUESCA = ((-0.076, -0.067, 0.011), (-0.073, -0.013, 0.029))   # m, respecto a la rodilla izquierda (x hacia dentro negativo)


def mascara(P):
    m = np.zeros(len(P))
    for sg, H in RODILLAS.items():
        dz = np.abs(P[:, 2] - H[2])
        atras = np.clip((P[:, 1] - H[1] + 0.005) / 0.03, 0, 1)
        lado = np.abs(P[:, 0] - H[0]) < 0.13
        m = np.maximum(m, atras * lado * (1 - np.clip((dz - 0.05) / 0.05, 0, 1)))
        for c in MUESCA:
            d = np.linalg.norm(P - (H + np.array(c) * [sg, 1, 1]), axis=1)
            m = np.maximum(m, 1 - np.clip((d - 0.02) / 0.025, 0, 1))
    return m


def alisar(P, aristas, m):
    cuenta = np.zeros(len(P))
    np.add.at(cuenta, aristas[:, 0], 1)
    np.add.at(cuenta, aristas[:, 1], 1)
    cuenta = np.maximum(cuenta, 1)[:, None]
    for _ in range(VUELTAS):
        for lam in (0.5, -0.53):
            s = np.zeros_like(P)
            np.add.at(s, aristas[:, 0], P[aristas[:, 1]])
            np.add.at(s, aristas[:, 1], P[aristas[:, 0]])
            P = P + lam * m[:, None] * (s / cuenta - P)
    return P


for nombre in RAZAS:
    ob = bpy.data.objects[nombre]
    me = ob.data
    P = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", P)
    P = P.reshape(-1, 3)
    aristas = np.array([tuple(e.vertices) for e in me.edges])
    Q = alisar(P, aristas, mascara(P))
    d = Q - P
    me.vertices.foreach_set("co", Q.ravel())
    if me.shape_keys:   # las formas se mueven igual que la base, para no cambiar lo que desplaza cada una
        for kb in me.shape_keys.key_blocks:
            K = np.empty(len(me.vertices) * 3)
            kb.data.foreach_get("co", K)
            kb.data.foreach_set("co", (K.reshape(-1, 3) + d).ravel())
    me.update()
    print(f"ALISADO {nombre}: {int((np.linalg.norm(d, axis=1) > 1e-4).sum())} vertices movidos, maximo {1000 * np.linalg.norm(d, axis=1).max():.1f} mm, formas: {len(me.shape_keys.key_blocks) if me.shape_keys else 0}")
bpy.ops.wm.save_mainfile()
print("ALISADO guardado", bpy.data.filepath)
