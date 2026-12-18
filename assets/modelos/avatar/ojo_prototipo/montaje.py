# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# montaje.py - Junta los renders de prototipo_ojo.py en render/comparacion.png: a la izquierda el ojo actual,
# a la derecha el nuevo (ambos ojos, de frente, a 45 grados y de perfil), y debajo los tres tonos.
#
#   blender --factory-startup --background --python montaje.py
import os
import sys

import bpy
import numpy as np

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
from texturas_ojo import png  # noqa: E402

R = os.path.join(AQUI, "render")


def leer(nombre, ancho):
    im = bpy.data.images.load(os.path.join(R, nombre + ".png"))
    w, h = im.size
    px = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(px)
    a = px.reshape(h, w, 4)[::-1, :, :3]
    paso = w / ancho
    filas = (np.arange(int(h / paso)) * paso).astype(int)
    cols = (np.arange(ancho) * paso).astype(int)
    return a[filas][:, cols]


def fila(imgs, sep=6):
    alto = max(i.shape[0] for i in imgs)
    trozos = []
    for i in imgs:
        trozos += [np.pad(i, ((0, alto - i.shape[0]), (0, 0), (0, 0))), np.ones((alto, sep, 3)) * 0.08]
    return np.concatenate(trozos[:-1], axis=1)


filas = [fila([leer("antes_" + n, 800), leer("nuevo_" + n, 800)]) for n in ("ambos", "frente", "45", "perfil")]
filas.append(fila([leer(n, 532) for n in ("nuevo_frente", "nuevo_frente_azul", "nuevo_frente_verde")]))
ancho = max(f.shape[1] for f in filas)
total = []
for f in filas:
    total += [np.pad(f, ((0, 0), (0, ancho - f.shape[1]), (0, 0))), np.ones((6, ancho, 3)) * 0.08]
png(os.path.join(R, "comparacion.png"), np.concatenate(total[:-1], axis=0))
print("montaje escrito")
