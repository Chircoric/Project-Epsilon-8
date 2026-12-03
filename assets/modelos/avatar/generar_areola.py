# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# generar_areola.py - La imagen de los pezones masculinos: game/assets/modelos/piel/areola.png.
#
#   python generar_areola.py
#
# Es un blanco liso con dos manchas suaves, una por pezon, que el juego pone sobre la piel multiplicando
# el color de la piel elegido (por eso cada una es un tono algo mas oscuro y rojizo, no un color fijo, y
# se adapta a todos los tonos). Solo es color: la malla no cambia.
#
# Como se coloca: AvatarMesh.cpp (ApplyNippleMap) reparte las coordenadas del torso con un plano visto
# de frente, con las dos puntas del pecho a +-kNippleSpotOffset del centro de la imagen y a su altura.
# Cada mancha es un 4 % de la imagen de radio: unos 13 mm con el pecho medio (separacion de las puntas
# de 18 cm). Si cambias algo de aqui, ajusta las constantes de ese archivo.
#
# Es obra propia (CC BY-SA 4.0). Sin dependencias: solo la biblioteca estandar de Python.

import math
import os
import struct
import zlib

TAM = 512
CENTROS = (0.22, 0.78), 0.5  # u de cada mancha (0,5 -+ 0,28) y v de las dos
RADIO = 0.040                # de la areola, en la imagen (~13 mm)
RADIO_PEZON = 0.26           # del pezon, respecto a la areola (~3,4 mm)
ALARGADA = 1.04              # algo mas ancha que alta

BORDE = (0.92, 0.83, 0.81)   # lo que multiplica la piel en el borde de la areola
CENTRO = (0.83, 0.70, 0.67)  # y junto al pezon, algo mas oscuro y rosado (nada de rojo vivo)
PEZON = (0.97, 0.93, 0.93)   # el pezon, un poco mas aun


def hash2(x, y, semilla):
    h = (x * 374761393 + y * 668265263 + semilla * 1442695041) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFFFF) / float(0x1000000)


def ruido(x, y, semilla):
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x - ix, y - iy
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a, b = hash2(ix, iy, semilla), hash2(ix + 1, iy, semilla)
    c, d = hash2(ix, iy + 1, semilla), hash2(ix + 1, iy + 1, semilla)
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy


def suave(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def mezcla(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def pixel(u, v):
    mejor = 0.0
    color = (1.0, 1.0, 1.0)
    for lado, cu in enumerate(CENTROS[0]):
        dx, dy = (u - cu) / ALARGADA, v - CENTROS[1]
        d = math.hypot(dx, dy) / RADIO
        if d > 1.6:
            continue
        # El borde no es un circulo perfecto: ondula un poco y de forma distinta en cada pecho.
        angulo = math.atan2(dy, dx)
        borde = 1.0 + 0.09 * (ruido(math.cos(angulo) * 1.6 + 7.0, math.sin(angulo) * 1.6 + 3.0, 11 + lado) - 0.5)
        t = d / borde
        dentro = 1.0 - suave(0.78, 1.12, t)
        if dentro <= 0.0:
            continue
        tono = mezcla(CENTRO, BORDE, suave(0.20, 1.0, t))
        tono = mezcla(tono, tuple(a * b for a, b in zip(tono, PEZON)), 1.0 - suave(RADIO_PEZON * 0.75, RADIO_PEZON * 1.25, t))
        # Grano fino y manchas anchas muy suaves: la piel no es plana ni lisa del todo.
        grano = 1.0 + 0.035 * (ruido(u * TAM / 2.5, v * TAM / 2.5, 5 + lado) - 0.5) + 0.05 * (ruido(u * TAM / 14.0, v * TAM / 14.0, 9 + lado) - 0.5)
        tono = tuple(min(1.0, c * grano) for c in tono)
        if dentro > mejor:
            mejor, color = dentro, mezcla((1.0, 1.0, 1.0), tono, dentro)
    return color


def png(ruta, filas):
    def trozo(tipo, datos):
        c = struct.pack(">I", len(datos)) + tipo + datos
        return c + struct.pack(">I", zlib.crc32(tipo + datos) & 0xFFFFFFFF)

    crudo = b"".join(b"\x00" + bytes(f) for f in filas)
    with open(ruta, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + trozo(b"IHDR", struct.pack(">IIBBBBB", TAM, TAM, 8, 6, 0, 0, 0))
                + trozo(b"IDAT", zlib.compress(crudo, 9)) + trozo(b"IEND", b""))


if __name__ == "__main__":
    aqui = os.path.dirname(os.path.abspath(__file__))
    destino = os.path.normpath(os.path.join(aqui, "..", "..", "..", "game", "assets", "modelos", "piel", "areola.png"))
    os.makedirs(os.path.dirname(destino), exist_ok=True)
    filas = []
    for y in range(TAM):
        fila = bytearray()
        for x in range(TAM):
            r, g, b = pixel((x + 0.5) / TAM, (y + 0.5) / TAM)
            fila += bytes((round(r * 255), round(g * 255), round(b * 255), 255))
        filas.append(fila)
    png(destino, filas)
    print("Escrito", destino)
