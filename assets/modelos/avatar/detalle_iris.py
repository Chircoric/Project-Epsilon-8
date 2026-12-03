# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# detalle_iris.py - La textura del ojo del tripulante (ojo.png) a partir de la foto gris de MakeHuman.
#
# El juego multiplica el iris por el color elegido; si el gris es casi uniforme, el ojo parece una canica de
# un solo color. Aqui se le da lo que tiene un iris de verdad: fibras radiales finas, criptas (huecos mas
# oscuros), el anillo oscuro del borde (limbo), una corona algo mas clara y calida alrededor de la pupila
# (el collarete) y la pupila, negra y de borde nitido. construir_ojos.py lo usa al escribir ojo.png.
#
# Suelto, rehace solo ojo.png (sin tocar avatar.blend ni hacer falta MPFB activa):
#
#   blender --factory-startup --background --python detalle_iris.py

import os

import numpy as np

OJO_IRIS = ((720, 300), (300, 715))  # centros del iris en la textura de 1024 (px, fila 0 arriba)
OJO_RADIO = 128
PUPILA = 0.30  # radio de la pupila, en fraccion del radio del iris
MEDIA = 0.72   # kEyeTextureMean


def _ruido_angular(angulo, radio, vueltas, semilla):
    """Ruido que cambia rapido alrededor (fibras) y despacio hacia fuera."""
    rng = np.random.default_rng(semilla)
    total = np.zeros_like(angulo)
    for k, peso in ((vueltas, 1.0), (vueltas * 2, 0.6), (vueltas * 4, 0.35)):
        for _ in range(6):
            f = np.round(rng.uniform(0.5, 1.5) * k)
            total += peso * np.sin(f * angulo + rng.uniform(0, 2 * np.pi) + rng.uniform(-3, 3) * radio)
    return total / np.abs(total).max()


def textura_ojo(foto):
    """foto: la imagen RGB del ojo de MakeHuman (1024, fila 0 arriba). Devuelve (rgb, dentro del iris)."""
    alto, ancho = foto.shape[:2]
    yy, xx = np.mgrid[0:alto, 0:ancho].astype(np.float32)
    dentro = np.zeros((alto, ancho), np.float32)
    for cx, cy in OJO_IRIS:
        d = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
        dentro = np.maximum(dentro, np.clip((OJO_RADIO * 1.06 - d) / (OJO_RADIO * 0.08), 0, 1))
    luz = foto @ np.array([0.2126, 0.7152, 0.0722], np.float32)
    gris = luz / luz[dentro > 0.5].mean() * MEDIA
    iris = np.repeat(gris[..., None], 3, axis=2)
    for n, (cx, cy) in enumerate(OJO_IRIS):
        d = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2) / OJO_RADIO  # 0 centro, 1 borde
        a = np.arctan2(yy - cy, xx - cx)
        fibras = _ruido_angular(a, d, 90, 10 + n)
        criptas = np.clip(_ruido_angular(a, d * 3, 22, 20 + n) - 0.45, 0, 1) * np.exp(-((d - 0.6) / 0.18) ** 2)
        limbo = np.clip((d - 0.80) / 0.20, 0, 1) ** 1.5
        collarete = np.exp(-((d - 0.42) / 0.07) ** 2)
        brillo = (1.0 + 0.22 * fibras) * (1.0 - 0.45 * criptas) * (1.0 - 0.55 * limbo) * (1.0 + 0.18 * collarete)
        calido = np.stack([1.0 + 0.10 * collarete, 1.0 + 0.02 * collarete, 1.0 - 0.12 * collarete], axis=-1)
        pupila = np.clip((d - PUPILA) / 0.025, 0, 1)[..., None]
        cerca = (d < 1.2)[..., None]
        iris = np.where(cerca, iris * brillo[..., None] * calido * pupila + 0.02 * (1 - pupila), iris)
    m = dentro > 0.5
    iris = iris * (MEDIA / iris[m].mean())  # el color elegido no se oscurece
    # El blanco, algo mas claro: con la luz del juego quedaba gris.
    ojo = np.clip(foto * 1.10, 0, 1) * (1 - dentro[..., None]) + np.clip(iris, 0, 1) * dentro[..., None]
    return ojo, dentro


if __name__ == "__main__":
    import struct
    import zlib

    import bpy
    aqui = os.path.dirname(os.path.abspath(__file__))
    datos = os.path.join(os.environ["APPDATA"], "Blender Foundation", "Blender", "5.2", "extensions", ".user", "blender_org", "mpfb", "data")
    im = bpy.data.images.load(os.path.join(datos, "eyes", "materials", "grey_eye.png"))
    w, h = im.size
    px = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(px)
    ojo, _ = textura_ojo(px.reshape(h, w, 4)[::-1, :, :3].copy())
    rgb = np.clip(ojo * 255 + 0.5, 0, 255).astype(np.uint8)
    filas = np.concatenate([np.zeros((h, 1), np.uint8), rgb.reshape(h, w * 3)], 1).tobytes()
    b = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    ruta = os.path.normpath(os.path.join(aqui, "..", "..", "..", "game", "assets", "modelos", "ojos", "ojo.png"))
    open(ruta, "wb").write(b"\x89PNG\r\n\x1a\n" + b(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + b(b"IDAT", zlib.compress(filas, 9)) + b(b"IEND", b""))
    print("escrito", ruta)
