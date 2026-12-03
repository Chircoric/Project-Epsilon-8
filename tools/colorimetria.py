# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Mide el color de un planeta en una captura del juego, sin librerias externas.

    python -I tools/colorimetria.py captura.png [...]          mide un disco centrado
    python -I tools/colorimetria.py --referencias              colores de los planetas reales

Las capturas se hacen con el modo foto (`--cmd "foto 2.6 20"`), que quita interfaz, nave y niebla.
Se mide un circulo en el centro de la imagen; la media se hace en luz lineal y se da en sRGB y en
CIE L*C*h (blanco D65). Los tonos dominantes salen de agrupar los pixeles (k-medias).

El motor escribe sus colores ya codificados para pantalla (destino UNORM, sin conversion), asi que
un valor de la paleta es un valor sRGB y se compara tal cual con lo medido.
"""
import math
import struct
import sys
import zlib

# Albedos geometricos B, V y Rc (Mallama, Krobusek y Pavlov 2017, tabla 7; arXiv 1609.05048).
ALBEDOS = {
    "Mercurio": (0.105, 0.142, 0.158),
    "Venus": (0.658, 0.689, 0.658),
    "Tierra": (0.512, 0.434, 0.392),
    "Marte": (0.088, 0.170, 0.250),
    "Jupiter": (0.443, 0.538, 0.513),
    "Saturno": (0.339, 0.499, 0.646),
    "Urano": (0.561, 0.488, 0.264),
    "Neptuno": (0.562, 0.442, 0.226),
}


def to_linear(v):
    return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4


def to_srgb(v):
    v = min(max(v, 0.0), 1.0)
    return v * 12.92 if v <= 0.0031308 else 1.055 * v ** (1 / 2.4) - 0.055


def lab_lch(rgb):
    """De sRGB (0 a 1) a L*, C* y tono en grados."""
    r, g, b = (to_linear(c) for c in rgb)
    x = (0.4124 * r + 0.3576 * g + 0.1805 * b) / 0.95047
    y = 0.2126 * r + 0.7152 * g + 0.0722 * b
    z = (0.0193 * r + 0.1192 * g + 0.9505 * b) / 1.08883

    def f(t):
        return t ** (1 / 3) if t > 0.008856 else 7.787 * t + 16 / 116

    light = 116 * f(y) - 16
    a = 500 * (f(x) - f(y))
    bb = 200 * (f(y) - f(z))
    return light, math.hypot(a, bb), math.degrees(math.atan2(bb, a)) % 360


def describe(rgb):
    light, chroma, hue = lab_lch(rgb)
    code = "#%02X%02X%02X" % tuple(round(min(max(c, 0), 1) * 255) for c in rgb)
    return "%s  L* %5.1f  C* %5.1f  h %5.1f" % (code, light, chroma, hue)


def read_png(path):
    """PNG de 8 bits RGB o RGBA sin entrelazado: ancho, alto, canales y filas."""
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("no es un PNG: " + path)
    pos, compressed = 8, []
    while pos < len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        kind = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + length]
        if kind == b"IHDR":
            width, height, depth, color, _, _, interlace = struct.unpack(">IIBBBBB", body)
            if depth != 8 or color not in (2, 6) or interlace:
                raise ValueError("solo PNG de 8 bits RGB o RGBA: " + path)
            channels = 3 if color == 2 else 4
        elif kind == b"IDAT":
            compressed.append(body)
        pos += 12 + length
    raw = zlib.decompress(b"".join(compressed))
    stride = width * channels
    rows, previous = [], bytearray(stride)
    for y in range(height):
        start = y * (stride + 1)
        method = raw[start]
        row = bytearray(raw[start + 1:start + 1 + stride])
        for i in range(stride if method else 0):
            left = row[i - channels] if i >= channels else 0
            up = previous[i]
            if method == 1:
                add = left
            elif method == 2:
                add = up
            elif method == 3:
                add = (left + up) // 2
            else:
                corner = previous[i - channels] if i >= channels else 0
                p = left + up - corner
                pa, pb, pc = abs(p - left), abs(p - up), abs(p - corner)
                add = left if pa <= pb and pa <= pc else up if pb <= pc else corner
            row[i] = (row[i] + add) & 255
        rows.append(row)
        previous = row
    return width, height, channels, rows


def disc_pixels(path, radius, step=4):
    """Pixeles (0 a 1) de un circulo centrado; radius es fraccion del alto de la imagen."""
    width, height, channels, rows = read_png(path)
    cx, cy, r = width / 2, height / 2, radius * height
    out = []
    for y in range(max(int(cy - r), 0), min(int(cy + r), height), step):
        for x in range(max(int(cx - r), 0), min(int(cx + r), width), step):
            if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                i = x * channels
                out.append(tuple(rows[y][i + k] / 255 for k in range(3)))
    return out


def mean_color(pixels):
    """Media en luz lineal, devuelta en sRGB."""
    total = [0.0, 0.0, 0.0]
    for p in pixels:
        for k in range(3):
            total[k] += to_linear(p[k])
    return tuple(to_srgb(t / len(pixels)) for t in total)


def dominant(pixels, count=4, rounds=12):
    """Tonos dominantes por k-medias, con el peso de cada uno, del mas oscuro al mas claro."""
    ordered = sorted(pixels, key=sum)
    centers = [ordered[(2 * k + 1) * len(ordered) // (2 * count)] for k in range(count)]
    for _ in range(rounds):
        groups = [[0.0, 0.0, 0.0, 0] for _ in range(count)]
        for p in pixels:
            k = min(range(count), key=lambda j: sum((p[c] - centers[j][c]) ** 2 for c in range(3)))
            g = groups[k]
            g[0] += p[0]
            g[1] += p[1]
            g[2] += p[2]
            g[3] += 1
        centers = [tuple(g[c] / g[3] for c in range(3)) if g[3] else centers[k] for k, g in enumerate(groups)]
    weights = [g[3] / len(pixels) for g in groups]
    return sorted(zip(centers, weights), key=lambda cw: sum(cw[0]))


def references():
    print("Planeta     color a plena luz (el canal mayor = 1)      con su brillo (lineal = albedo x 1,3)")
    for name, (b, v, r) in ALBEDOS.items():
        top = max(r, v, b)
        hue = tuple(to_srgb(c / top) for c in (r, v, b))
        lit = tuple(to_srgb(c * 1.3) for c in (r, v, b))
        print("%-9s %s   %s" % (name, describe(hue), describe(lit)))


def main(argv):
    radius = 0.28  # con `foto 2.6` el disco ocupa 0,37 del alto: se mide el 75 % central
    paths = []
    i = 0
    while i < len(argv):
        if argv[i] == "--referencias":
            references()
        elif argv[i] == "--radio":
            i += 1
            radius = float(argv[i])
        else:
            paths.append(argv[i])
        i += 1
    for path in paths:
        pixels = disc_pixels(path, radius)
        print(path)
        print("  media   " + describe(mean_color(pixels)))
        for color, weight in dominant(pixels):
            print("  %4.0f %%  %s" % (weight * 100, describe(color)))


if __name__ == "__main__":
    main(sys.argv[1:])
