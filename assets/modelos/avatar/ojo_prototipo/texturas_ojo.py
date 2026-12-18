# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# texturas_ojo.py - Texturas del ojo nuevo (fase 1 de docs/diseno-ojos.md), hechas aqui sin fotos:
#
#   iris_gris.png      el iris en gris (el juego lo tine con el color elegido): fibras radiales onduladas,
#                      criptas, collarete en zigzag, surcos de contraccion, gorguera de la pupila y anillo
#                      limbico. Centrado: el radio 1 de la textura (borde de la imagen) es la raiz del iris.
#   iris_mascara.png   R = zona central (dentro del collarete, para un segundo tono alrededor de la pupila),
#                      G = altura (criptas hundidas, collarete y fibras en relieve), B = fibras claras.
#   esclerotica.png    el blanco, equirrectangular alrededor del eje de la vista (u = angulo alrededor,
#                      0 = hacia la sien; v = angulo desde el frente, de 0 a pi): marfil, mas rosado y con
#                      venillas hacia las comisuras, casi limpio junto al iris.
#
# Se usa desde prototipo_ojo.py, o suelto (solo hace falta numpy, que trae Blender):
#   blender --factory-startup --background --python texturas_ojo.py
import os
import struct
import zlib

import numpy as np

AQUI = os.path.dirname(os.path.abspath(__file__))
PUPILA = 0.30  # radio de la pupila de serie, en fraccion del radio del iris (el shader la mueve)
MEDIA = 0.72   # tono medio del gris del iris (kEyeTextureMean del juego)


def png(ruta, img):
    img = np.clip(img * 255.0 + 0.5, 0, 255).astype(np.uint8) if img.dtype != np.uint8 else img
    if img.ndim == 2:
        img = img[:, :, None]
    alto, ancho, canales = img.shape
    tipo = {1: 0, 3: 2, 4: 6}[canales]
    filas = np.concatenate([np.zeros((alto, 1), np.uint8), img.reshape(alto, ancho * canales)], axis=1).tobytes()

    def bloque(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))

    with open(ruta, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + bloque(b"IHDR", struct.pack(">IIBBBBB", ancho, alto, 8, tipo, 0, 0, 0)))
        f.write(bloque(b"IDAT", zlib.compress(filas, 7)) + bloque(b"IEND", b""))


def ruido(u, v, celdas_u, celdas_v, rng, cierra_u=True):
    """Ruido de valor suave en [0,1). u y v en [0,1); con cierra_u, se repite en u (un angulo)."""
    nu, nv = int(celdas_u), int(celdas_v)
    g = rng.random((nv + 2, nu + 1))
    if cierra_u:
        g[:, nu] = g[:, 0]
    x = (u % 1.0) * nu if cierra_u else np.clip(u, 0, 0.9999) * nu
    y = np.clip(v, 0, 0.9999) * nv
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - x0, y - y0
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    x1 = np.minimum(x0 + 1, nu)
    a = g[y0, x0] * (1 - fx) + g[y0, x1] * fx
    b = g[y0 + 1, x0] * (1 - fx) + g[y0 + 1, x1] * fx
    return a * (1 - fy) + b * fy


def fbm(u, v, cu, cv, rng, octavas=4, cierra_u=True):
    total, peso, suma = 0.0, 1.0, 0.0
    for _ in range(octavas):
        total = total + peso * ruido(u, v, cu, cv, rng, cierra_u)
        suma += peso
        peso *= 0.5
        cu, cv = cu * 2, cv * 2
    return total / suma


def suave(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def iris(lado=1024, semilla=7):
    rng = np.random.default_rng(semilla)
    yy, xx = np.mgrid[0:lado, 0:lado].astype(np.float64)
    cx = (xx + 0.5) / lado * 2 - 1
    cy = (yy + 0.5) / lado * 2 - 1
    r = np.sqrt(cx * cx + cy * cy)
    a = (np.arctan2(cy, cx) / (2 * np.pi)) % 1.0
    # Del borde de la pupila (0) a la raiz (1): las fibras van de una a otra.
    t = np.clip((r - PUPILA) / (1 - PUPILA), 0, 1)

    # Collarete: un anillo en zigzag a un tercio del camino, que separa la zona de la pupila de la ciliar.
    zig = 0.33 + 0.035 * (fbm(a, 0.0 * a, 14, 1, rng, 3) - 0.5) * 2 + 0.012 * np.sin(a * 2 * np.pi * 23)
    central = 1.0 - suave(zig - 0.03, zig + 0.03, t)
    collar = np.exp(-((t - zig) / 0.035) ** 2)

    # Fibras radiales onduladas: el angulo se tuerce un poco al salir (no son rayos rectos).
    torcido = a + 0.0025 * np.sin(t * 7.0 + fbm(a, t, 6, 3, rng, 2) * 6) + 0.006 * (fbm(a, t, 8, 4, rng, 3) - 0.5)
    fino = fbm(torcido, t, 220, 6, rng, 3)
    medio = fbm(torcido, t, 60, 3, rng, 3)
    fibras = np.clip((fino - 0.5) * 2.2 + (medio - 0.5) * 1.4, -1, 1)
    claras = np.clip(fino * 1.6 - 0.95, 0, 1) * (0.4 + 0.6 * (1 - central))  # trabeculas claras, en relieve

    # Criptas: huecos alargados hacia fuera, junto al collarete y algunos en la periferia.
    criptas = np.zeros_like(r)
    for _ in range(150):
        ta = rng.random()
        tt = zig.mean() + abs(rng.normal(0, 0.12)) if rng.random() < 0.75 else rng.uniform(0.55, 0.9)
        largo, ancho = rng.uniform(0.04, 0.12), rng.uniform(0.006, 0.016)
        da = ((a - ta + 0.5) % 1.0 - 0.5) * 2 * np.pi * (PUPILA + tt * (1 - PUPILA))
        dt = (t - tt) * (1 - PUPILA)
        criptas = np.maximum(criptas, np.exp(-(da / ancho) ** 2 - (dt / largo) ** 2) * rng.uniform(0.5, 1.0))
    criptas *= 1 - 0.6 * central

    # Surcos de contraccion: anillos tenues e incompletos en la periferia.
    surcos = np.zeros_like(r)
    for tt in (0.66, 0.80):
        trozo = suave(0.45, 0.6, fbm(a, 0 * a + tt, 5, 1, rng, 2))
        surcos += np.exp(-((t - tt - 0.01 * np.sin(a * 2 * np.pi * 7)) / 0.02) ** 2) * trozo * 0.6

    # Manchas (pecas del iris), pocas.
    pecas = np.zeros_like(r)
    for _ in range(3):
        ta, tt, rad = rng.random(), rng.uniform(0.4, 0.9), rng.uniform(0.012, 0.03)
        da = ((a - ta + 0.5) % 1.0 - 0.5) * 2 * np.pi * (PUPILA + tt * (1 - PUPILA))
        pecas = np.maximum(pecas, suave(rad, rad * 0.5, np.sqrt(da * da + ((t - tt) * (1 - PUPILA)) ** 2)))

    limbo = suave(0.72, 1.0, t)        # el anillo oscuro del borde
    gorguera = np.exp(-((r - PUPILA - 0.012) / 0.012) ** 2)  # el borde pardo de la pupila

    gris = 0.78 + 0.13 * fibras + 0.10 * claras + 0.12 * collar - 0.05 * central
    gris *= 1 - 0.55 * criptas
    gris *= 1 - 0.18 * surcos
    gris *= 1 - 0.15 * pecas
    gris *= 1 - 0.85 * limbo ** 1.3
    gris *= 1 - 0.6 * gorguera
    gris *= 0.92 + 0.08 * fbm(a, t, 5, 3, rng, 3)
    gris = np.where(r < PUPILA, 0.05, np.where(r > 1, 0.25, gris))  # fuera del iris: el limbo, por si el filtro lo toca
    dentro = (r <= 1) & (r >= PUPILA)
    gris *= MEDIA / gris[dentro].mean()

    altura = 0.55 + 0.25 * fibras * (1 - criptas) + 0.25 * collar - 0.45 * criptas - 0.15 * surcos + 0.15 * claras
    altura = np.clip(altura, 0, 1)
    mascara = np.stack([central, altura, claras], axis=2)
    return np.clip(gris, 0, 1), np.clip(mascara, 0, 1)


def esclerotica(ancho=2048, alto=1024, semilla=11):
    rng = np.random.default_rng(semilla)
    yy, xx = np.mgrid[0:alto, 0:ancho].astype(np.float64)
    u = (xx + 0.5) / ancho        # angulo alrededor: 0 sien, 0,25 arriba, 0,5 nariz, 0,75 abajo
    th = (yy + 0.5) / alto * np.pi  # angulo desde el frente
    # Comisuras: lo que queda al descubierto a los lados (sien y nariz), donde el blanco se enrojece.
    lado = np.maximum(np.cos(u * 2 * np.pi), 0) ** 2 * 0.8 + np.maximum(-np.cos(u * 2 * np.pi), 0) ** 2
    marfil = np.array([0.80, 0.77, 0.72])
    rosa = np.array([0.84, 0.66, 0.62])
    lejos = suave(0.45, 1.25, th)  # 0 junto al iris, 1 hacia el ecuador del globo
    mezcla = np.clip(lejos * (0.25 + 0.75 * lado) * 0.55 + 0.08 * (fbm(u, th / np.pi, 12, 6, rng, 4) - 0.5), 0, 1)
    color = marfil[None, None] * (1 - mezcla[..., None]) + rosa[None, None] * mezcla[..., None]
    color *= (0.97 + 0.05 * fbm(u, th / np.pi, 30, 15, rng, 3))[..., None]
    # Un velo gris azulado justo fuera del limbo (la esclera se adelgaza y transparenta).
    # Junto al hueco del iris (a unos 0,42 rad) el limbo: la esclera se adelgaza, se transparenta y se oscurece.
    velo = np.exp(-((th - 0.43) / 0.06) ** 2) + 0.5 * np.exp(-((th - 0.52) / 0.12) ** 2)
    velo = np.clip(velo, 0, 1)
    color = color * (1 - 0.35 * velo[..., None]) + np.array([0.40, 0.42, 0.46]) * 0.20 * velo[..., None]

    # Venillas: caminos que nacen hacia el ecuador y se acercan al iris ramificando y afinando.
    venas = np.zeros((alto, ancho))

    def trazo(u0, t0, grosor, fuerza, pasos, nivel):
        uu, tt = u0, t0
        dirn = -1.0  # hacia el frente
        ang = rng.normal(0, 0.6)
        for _ in range(pasos):
            ang += rng.normal(0, 0.35)
            ang = np.clip(ang, -1.3, 1.3)
            du = np.sin(ang) * 0.001 / max(np.sin(tt), 0.2)
            dt = dirn * np.cos(ang) * 0.003
            uu, tt = (uu + du) % 1.0, tt + dt
            if tt < 0.55:
                break
            px, py = int(uu * ancho), int(tt / np.pi * alto)
            rad = max(1, int(grosor))
            y0, y1 = max(py - rad * 2, 0), min(py + rad * 2 + 1, alto)
            xs = np.arange(px - rad * 2, px + rad * 2 + 1) % ancho
            gy, gx = np.mgrid[y0:y1, 0:len(xs)]
            d2 = (gy - py) ** 2 + (gx - rad * 2) ** 2
            atenua = suave(0.55, 0.95, tt)
            venas[y0:y1, xs] = np.maximum(venas[y0:y1, xs], np.exp(-d2 / (grosor * grosor * 0.6)) * fuerza * atenua)
            grosor *= 0.996
            if nivel < 2 and rng.random() < 0.008:
                trazo(uu, tt, grosor * 0.7, fuerza * 0.8, pasos // 2, nivel + 1)

    for _ in range(22):
        u0 = rng.random()
        peso = 0.35 + 0.65 * (np.maximum(np.cos(u0 * 2 * np.pi), 0) ** 2 + np.maximum(-np.cos(u0 * 2 * np.pi), 0) ** 2)
        if rng.random() > peso:
            continue
        trazo(u0, rng.uniform(1.05, 1.5), rng.uniform(1.0, 2.0), rng.uniform(0.18, 0.45), 600, 0)
    sangre = np.array([0.62, 0.18, 0.16])
    color = color * (1 - venas[..., None] * 0.75) + sangre * venas[..., None] * 0.75
    return np.clip(color, 0, 1)


def escribir(carpeta=AQUI):
    g, m = iris()
    png(os.path.join(carpeta, "iris_gris.png"), g)
    png(os.path.join(carpeta, "iris_mascara.png"), m)
    png(os.path.join(carpeta, "esclerotica.png"), esclerotica())
    print("texturas del ojo escritas en", carpeta)


def juego(carpeta):
    """Las del juego (game/assets/modelos/ojos; mesh.hlsl, material «ojo vivo»):
    ojo_iris.png: R gris del iris, G zona central, B altura, A fibras claras (la mascara de iris()).
    ojo_esclerotica.png: la esclerotica equirrectangular, a 2048 x 1024.
    ojo_vivo_orm.png: liso; su alfa (0,60) es lo que marca el material en mesh.hlsl."""
    g, m = iris()
    png(os.path.join(carpeta, "ojo_iris.png"), np.concatenate([g[..., None], m], axis=2))
    png(os.path.join(carpeta, "ojo_esclerotica.png"), esclerotica())
    orm = np.zeros((4, 4, 4))
    orm[..., 0], orm[..., 1], orm[..., 3] = 1.0, 0.05, 0.60
    png(os.path.join(carpeta, "ojo_vivo_orm.png"), orm)
    print("texturas del juego escritas en", carpeta)


if __name__ == "__main__":
    import sys
    if "--juego" in sys.argv:
        juego(sys.argv[sys.argv.index("--juego") + 1])
    else:
        escribir()
