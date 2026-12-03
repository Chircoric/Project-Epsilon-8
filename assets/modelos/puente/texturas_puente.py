# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Texturas del puente, generadas con numpy dentro de Blender (no hay imagenes de terceros):
#   pantallas_puente_color.png  atlas de 4 x 8 interfaces distintas (512 x 256 cada una) para las pantallas
#   teclado_puente_color.png    teclado retroiluminado de las consolas
#   suelo_puente_*              chapa del suelo con relieve antideslizante y desgaste
#   rejilla_puente_*            rejilla de pletinas para calles y drenajes
#   techo_puente_*              paneles hexagonales perforados de la boveda
#   pared_puente_*              placas de pared con junta, remaches, rejilla de ventilacion y relieve hexagonal
# Cada material lleva _color (sRGB), _normal (tipo OpenGL) y _orm (oclusion, rugosidad, metal) donde hace falta.
#
# Uso: dentro de Blender, exec(open(ruta).read()) con CARPETA definida, o
#      blender --background --python texturas_puente.py -- <carpeta>
import math
import os
import sys

import bpy
import numpy as np

if "CARPETA" not in globals():
    CARPETA = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.join(os.path.dirname(os.path.abspath(__file__)), "texturas")
os.makedirs(CARPETA, exist_ok=True)
RNG = np.random.default_rng(7)


def guardar(nombre, rgb, datos=False):
    """rgb: (alto, ancho, 3) de 0 a 1, fila 0 arriba. Blender guarda la fila 0 abajo: se da la vuelta."""
    h, w, _ = rgb.shape
    img = bpy.data.images.get(nombre) or bpy.data.images.new(nombre, w, h, alpha=True)
    if img.size[0] != w or img.size[1] != h:
        img.scale(w, h)
    img.colorspace_settings.name = "Non-Color" if datos else "sRGB"
    rgba = np.ones((h, w, 4), dtype=np.float32)
    rgba[..., :3] = np.clip(rgb[::-1], 0.0, 1.0)
    img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw = os.path.join(CARPETA, nombre + ".png")
    img.file_format = "PNG"
    img.save()
    return img


def borroso(a, k):
    """Desenfoque de caja separable, k pixeles de radio, repetido dos veces (casi gaussiano)."""
    for _ in range(2):
        for ax in (0, 1):
            c = np.cumsum(np.pad(a, [(k + 1, k) if i == ax else (0, 0) for i in range(a.ndim)], mode="wrap"), axis=ax)
            n = a.shape[ax]
            sl_hi = [slice(None)] * a.ndim
            sl_lo = [slice(None)] * a.ndim
            sl_hi[ax] = slice(2 * k + 1, 2 * k + 1 + n)
            sl_lo[ax] = slice(0, n)
            a = (c[tuple(sl_hi)] - c[tuple(sl_lo)]) / (2 * k + 1)
    return a


def ruido(h, w, escala, octavas=4, semilla=0):
    """Ruido fractal que se repite sin costura (suma de rejillas aleatorias suavizadas)."""
    rng = np.random.default_rng(semilla)
    out = np.zeros((h, w), np.float32)
    amp, tot = 1.0, 0.0
    for o in range(octavas):
        cells = max(2, int(escala * 2 ** o))
        g = rng.random((cells, cells)).astype(np.float32)
        ys = (np.arange(h) * cells / h)
        xs = (np.arange(w) * cells / w)
        y0, x0 = ys.astype(int) % cells, xs.astype(int) % cells
        y1, x1 = (y0 + 1) % cells, (x0 + 1) % cells
        fy, fx = ys - np.floor(ys), xs - np.floor(xs)
        fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
        a = g[y0][:, x0] * (1 - fx) + g[y0][:, x1] * fx
        b = g[y1][:, x0] * (1 - fx) + g[y1][:, x1] * fx
        out += amp * (a * (1 - fy[:, None]) + b * fy[:, None])
        tot += amp
        amp *= 0.5
    return out / tot


def normal_de(altura, fuerza):
    """Mapa de normales (OpenGL: verde hacia arriba de la imagen) desde un mapa de alturas en pixeles."""
    dx = (np.roll(altura, -1, 1) - np.roll(altura, 1, 1)) * 0.5 * fuerza
    dy = (np.roll(altura, 1, 0) - np.roll(altura, -1, 0)) * 0.5 * fuerza  # fila 0 arriba: hacia arriba es -fila
    n = np.stack([-dx, -dy, np.ones_like(altura)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return n * 0.5 + 0.5


def orm(oclusion, rugosidad, metal):
    return np.stack([oclusion, rugosidad, metal], -1)


# =====================================================================================================
# Pantallas: cada tesela es una interfaz distinta, en tonos de la interfaz del juego (ambar, naranja, rojo)
# y algunas en cian para ingenieria y sensores.
# =====================================================================================================
TW, TH, COLS, ROWS = 512, 256, 4, 8
PALETAS = [(1.0, 0.45, 0.15), (1.0, 0.62, 0.22), (1.0, 0.28, 0.14), (0.35, 0.85, 1.0), (1.0, 0.75, 0.35)]


def tesela(tipo, semilla, color, t=0.0):
    """t, de 0 a 1: el momento de la animacion (Ultra cicla FRAMES de ellas). Los numeros al azar se sacan siempre en
    el mismo orden, asi que cada fotograma es la misma pantalla un poco despues."""
    w2 = 2 * math.pi * t
    rng = np.random.default_rng(semilla)
    yy, xx = np.mgrid[0:TH, 0:TW].astype(np.float32)
    c = np.zeros((TH, TW), np.float32)   # trazo principal
    d = np.zeros((TH, TW), np.float32)   # trazo tenue
    line = lambda dist, w: np.clip(1.0 - np.abs(dist) / w, 0, 1)

    def texto(x0, y0, x1, y1, fila=10, densidad=0.8):
        for y in range(int(y0), int(y1) - 6, fila):
            x = x0
            while x < x1 - 8:
                ln = int(rng.integers(4, 40))
                if rng.random() < densidad:
                    c[y:y + 5, int(x):int(min(x + ln, x1))] = 0.75 if rng.random() < 0.8 else 1.0
                x += ln + int(rng.integers(4, 12))

    # marco y cabecera comunes
    d[:, :] += 0.0
    c[4:6, 6:TW - 6] = 0.9
    c[TH - 6:TH - 4, 6:TW - 6] = 0.6
    texto(10, 10, TW * 0.45, 22, fila=12, densidad=1.0)
    for k in range(int(rng.integers(2, 5))):
        x = TW - 20 - 26 * k
        c[10:18, x:x + 18] = 0.5 + 0.5 * rng.random()
    if tipo == 0:  # radar
        cx, cy, R = TW * 0.32, TH * 0.56, TH * 0.4
        r = np.hypot(xx - cx, yy - cy)
        for k in range(1, 5):
            d += line(r - R * k / 4, 1.2)
        d += line(xx - cx, 0.8) * (r < R) + line(yy - cy, 0.8) * (r < R)
        ang = (np.arctan2(yy - cy, xx - cx) - rng.random() * 6.28 - w2) % 6.2832
        c += np.clip(1 - ang / 1.2, 0, 1) * (r < R) * 0.55
        for _ in range(9):
            a, rr = rng.random() * 6.28, rng.random() * R
            c += np.clip(1 - np.hypot(xx - cx - rr * math.cos(a), yy - cy - rr * math.sin(a)) / 4, 0, 1)
        texto(TW * 0.62, 40, TW - 12, TH - 14)
    elif tipo == 1:  # graficas de linea
        for k in range(0, TW, 32):
            d += line(xx - k, 0.6) * 0.5
        for k in range(30, TH, 28):
            d += line(yy - k, 0.6) * 0.5
        for s in range(3):
            f = rng.random() * 0.05 + 0.01
            ph = rng.random() * 6 + w2 * (1 + s)
            amp = 20 + 30 * rng.random()
            base = TH * (0.35 + 0.2 * s)
            curve = base + amp * np.sin(xx * f + ph) * np.cos(xx * f * 0.37 + ph * 2)
            c += line(yy - curve, 1.6) * (1.0 - 0.25 * s)
    elif tipo == 2:  # barras
        n = int(rng.integers(10, 24))
        w = (TW - 40) / n
        for k in range(n):
            r_ = rng.random()
            hgt = (TH - 70) * (0.15 + 0.85 * (0.5 + 0.5 * math.sin(r_ * 6.28 + w2)))
            x0 = 20 + k * w
            c[int(TH - 20 - hgt):TH - 20, int(x0 + 2):int(x0 + w - 3)] = 0.55 + 0.4 * (k % 3 == 0)
        d[TH - 20:TH - 19, 16:TW - 16] = 1
        texto(14, 30, TW - 14, 60)
    elif tipo == 3:  # esquema de la nave, por zonas
        cx, cy = TW * 0.36, TH * 0.55
        ell = ((xx - cx) / 120) ** 2 + ((yy - cy) / 42) ** 2
        d += line(np.sqrt(ell) - 1.0, 0.012) * 1.5
        c += (np.abs(yy - cy) < 7) * (xx > cx) * (xx < cx + 150) * 0.6
        ring = np.hypot((xx - cx - 95) / 1.0, (yy - cy) / 2.6)
        d += line(ring - 30, 1.4)
        for k in range(6):
            bx = cx + 30 + k * 18
            c[int(cy - 30):int(cy - 20), int(bx):int(bx + 12)] = 0.4 + 0.6 * (0.5 + 0.5 * math.sin(rng.random() * 6.28 + w2))
            c[int(cy + 20):int(cy + 30), int(bx):int(bx + 12)] = 0.4 + 0.6 * (0.5 + 0.5 * math.sin(rng.random() * 6.28 - w2))
        texto(TW * 0.7, 40, TW - 12, TH - 14)
    elif tipo == 4:  # columnas de texto, que se desplazan hacia arriba
        texto(12, 34, TW * 0.5 - 6, TH - 12)
        texto(TW * 0.5 + 6, 34, TW - 12, TH - 12, densidad=0.6)
        c[34:TH - 12] = np.roll(c[34:TH - 12], -int(t * (TH - 46)), axis=0)
        d[30:TH - 10, int(TW * 0.5)] = 1
    elif tipo == 5:  # mapa estelar
        for _ in range(140):
            x, y = rng.random() * TW, 30 + rng.random() * (TH - 40)
            d += np.clip(1 - np.hypot(xx - x, yy - y) / (1 + 2 * rng.random()), 0, 1)
        for k in range(3):
            a, b = 60 + 50 * k, 26 + 20 * k
            e = np.sqrt(((xx - TW * 0.45) / a) ** 2 + ((yy - TH * 0.58) / b) ** 2)
            c += line(e - 1, 0.02) * 0.7
        tx, ty = TW * (0.3 + 0.4 * rng.random()) + 18 * math.sin(w2), TH * (0.4 + 0.3 * rng.random()) + 8 * math.cos(w2)
        box = (np.abs(xx - tx) < 14) & (np.abs(yy - ty) < 14) & ~((np.abs(xx - tx) < 8) | (np.abs(yy - ty) < 8))
        box &= ~((np.abs(xx - tx) < 12) & (np.abs(yy - ty) < 12))
        c += box * 1.0
    elif tipo == 6:  # espectro
        n = 96
        w = (TW - 30) / n
        for k in range(n):
            hgt = (TH - 60) * (0.1 + 0.9 * abs(math.sin(k * 0.21 + semilla + w2)) * rng.random() ** 0.4)
            x0 = 15 + k * w
            c[int(TH * 0.55 - hgt * 0.5):int(TH * 0.55 + hgt * 0.5), int(x0):int(x0 + w * 0.6)] = 0.7
        d[int(TH * 0.55), 10:TW - 10] = 1
    elif tipo == 7:  # rejilla hexagonal de estado
        s = 22.0
        q = (xx * 0.57735 * 2 / s)
        r = (yy / s - xx * 0.57735 / s)
        # coordenadas axiales redondeadas
        cx_ = np.round(q)
        cz_ = np.round(r - 0)
        cell = (cx_ * 7 + cz_ * 13 + semilla + int(t * 5)) % 5
        px = cx_ * s * 0.866
        py = (cz_ + cx_ * 0.5) * s
        dist = np.hypot(xx - px, yy - py)
        c += (dist < s * 0.4) * (cell > 1) * (0.3 + 0.15 * cell) * (yy > 30)
        d += line(dist - s * 0.42, 0.9) * (yy > 30)
    elif tipo == 8:  # relojes de aguja
        for k in range(3):
            cx, cy, R = 80 + k * 150, TH * 0.6, 55
            r = np.hypot(xx - cx, yy - cy)
            ang = np.arctan2(yy - cy, xx - cx)
            arc = (ang > -3.0) & (ang < 0.2 + 0.0)
            d += line(r - R, 1.5) * arc
            fill = -3.0 + 3.2 * (0.5 + 0.5 * math.sin(rng.random() * 6.28 + w2))
            c += (np.abs(r - R + 6) < 5) * (ang > -3.0) * (ang < fill)
            texto(cx - 30, cy + 10, cx + 30, cy + 26, densidad=1.0)
    elif tipo == 9:  # mapa de curvas de nivel
        f = (np.sin(xx * 0.021 + semilla + w2) + np.cos(yy * 0.034 - semilla * 0.7) + np.sin((xx + yy) * 0.013 - w2) * 1.4)
        c += line((f * 4) % 1.0 - 0.5, 0.06) * 0.6 * (yy > 28)
        d += line(xx % 64 - 32, 0.6) * 0.4 + line(yy % 64 - 32, 0.6) * 0.4
    elif tipo == 10:  # bloques de cifras
        for by in range(34, TH - 30, 36):
            for bx in range(12, TW - 60, 84):
                if rng.random() < 0.85:
                    d[by:by + 28, bx:bx + 76] = 0.25 + 0.5 * (((bx // 84) * 3 + (by // 36) + int(t * 8)) % 7 == 0)
                    texto(bx + 4, by + 4, bx + 72, by + 26, fila=9, densidad=1.0)
    else:  # retícula de punteria
        cx, cy = TW * 0.5, TH * 0.55
        r = np.hypot(xx - cx, yy - cy)
        for k in (30, 60, 95):
            d += line(r - k, 1.2) * ((np.abs(xx - cx) > 12) | (np.abs(yy - cy) > 12))
        c += line(xx - cx, 1.0) * (np.abs(yy - cy) > 18) * (r < 110)
        c += line(yy - cy, 1.0) * (np.abs(xx - cx) > 18) * (r < 110)
        for _ in range(4):
            a = rng.random() * 6.28 + w2 * 0.5
            px, py = cx + 70 * math.cos(a), cy + 50 * math.sin(a)
            c += (np.abs(xx - px) < 6) * (np.abs(yy - py) < 6) * ~((np.abs(xx - px) < 4) & (np.abs(yy - py) < 4))
        texto(14, 30, 150, TH - 12)
    luz = np.clip(c, 0, 1) + np.clip(d, 0, 1) * 0.35
    glow = borroso(luz, 3)
    v = np.clip(luz + glow * 0.8, 0, 1.4)
    scan = 0.86 + 0.14 * ((np.arange(TH) // 2) % 2)[:, None]
    fondo = 0.035 + 0.03 * (1 - (np.hypot(xx / TW - 0.5, yy / TH - 0.5)))
    col = np.array(color, np.float32)
    return (fondo[..., None] * col * 0.6 + v[..., None] * col) * scan[..., None]


FRAMES = 8  # en Ultra las pantallas ciclan estos fotogramas (pantallas_puente_anim_N.png); el 0 es la imagen fija


def atlas():
    for f in range(FRAMES):
        out = np.zeros((TH * ROWS, TW * COLS, 3), np.float32)
        for i in range(COLS * ROWS):
            tipo = i % 12
            pal = PALETAS[3] if i % 7 == 3 else PALETAS[(i * 5 + 1) % 3]
            if i % 11 == 6:
                pal = PALETAS[4]
            r, cl = i // COLS, i % COLS
            out[r * TH:(r + 1) * TH, cl * TW:(cl + 1) * TW] = tesela(tipo, 100 + i * 17, pal, f / FRAMES)
        guardar("pantallas_puente_color" if f == 0 else "pantallas_puente_anim_%d" % f, np.clip(out, 0, 1))


def teclado():
    W, H = 512, 256
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    col = np.full((H, W, 3), 0.05, np.float32)
    kw, kh = 30, 30
    tecla = ((xx % kw) > 3) & ((xx % kw) < kw - 3) & ((yy % kh) > 3) & ((yy % kh) < kh - 3) & (yy > 12) & (yy < H - 40)
    col[tecla] = 0.13
    borde = ((xx % kw) > 2) & ((xx % kw) < kw - 2) & ((yy % kh) > 2) & ((yy % kh) < kh - 2) & ~tecla & (yy > 12) & (yy < H - 40)
    col[borde] = np.array([1.0, 0.45, 0.15]) * 0.7
    marca = ((xx % kw) > 11) & ((xx % kw) < 19) & ((yy % kh) > 12) & ((yy % kh) < 16) & tecla
    col[marca] = np.array([1.0, 0.6, 0.3])
    pad = (np.abs(xx - W * 0.5) < 70) & (yy > H - 34) & (yy < H - 6)
    col[pad] = 0.1
    col[(np.abs(xx - W * 0.5) < 71) & (np.abs(xx - W * 0.5) > 68) & (yy > H - 35) & (yy < H - 5)] = np.array([1.0, 0.45, 0.15]) * 0.6
    guardar("teclado_puente_color", col)


# =====================================================================================================
# Materiales con relieve
# =====================================================================================================
def suelo():
    N = 1024  # 4 m: 4 mm por pixel
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    org = ruido(N, N, 3, 5, 11)
    # botones antideslizantes en tresbolillo, cada 4 cm, bajos y redondeados
    p = 10.0
    gx = (xx % p) - p / 2
    gy = ((yy + (np.floor(xx / p) % 2) * p / 2) % p) - p / 2
    boton = np.clip(1 - np.hypot(gx, gy) / 3.2, 0, 1) ** 0.6
    ray = ruido(N, N, 40, 2, 5)
    rayas = np.clip((np.abs(np.sin(xx * 0.9 + ray * 30)) > 0.995) * 1.0, 0, 1) * (ruido(N, N, 6, 2, 9) > 0.55)
    gasto = np.clip((org - 0.45) * 3, 0, 1)
    altura = boton * (0.8 - 0.5 * gasto) - rayas * 0.3 + org * 2.0
    base = 0.36 + 0.08 * org - 0.05 * borroso(rayas, 1)
    col = np.stack([base * 0.95, base, base * 1.06], -1)
    col *= (1 + 0.25 * boton * (1 - gasto))[..., None]
    col = col * (1 - 0.15 * gasto[..., None]) + gasto[..., None] * np.array([0.46, 0.45, 0.43]) * 0.2
    guardar("suelo_puente_color", col)
    guardar("suelo_puente_normal", normal_de(altura, 2.2), True)
    guardar("suelo_puente_orm", orm(1 - 0.35 * (1 - boton) * 0.4, 0.55 - 0.2 * gasto + 0.1 * rayas, 0.75 + 0.2 * gasto), True)


def rejilla():
    N = 512  # 1 m
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    plet = (xx % 16) < 4
    var = (yy % 64) < 5
    alto = np.where(plet, 1.0, 0.0)
    alto = np.maximum(alto, np.where(var, 0.85, 0.0))
    # muescas de las pletinas
    alto -= plet * ((yy % 8) < 1.5) * 0.15
    hueco = alto < 0.1
    base = 0.42 + 0.06 * ruido(N, N, 4, 3, 3)
    col = np.stack([base, base, base * 1.04], -1)
    col[hueco] = 0.06
    guardar("rejilla_puente_color", col)
    guardar("rejilla_puente_normal", normal_de(borroso(alto, 1) * 6, 1.5), True)
    guardar("rejilla_puente_orm", orm(np.where(hueco, 0.2, 1.0), np.full((N, N), 0.45), np.where(hueco, 0.0, 0.9)), True)


def hexagonos(N, filas):
    """Distancia al centro de la celda hexagonal (0 en el centro, 1 en el borde) para una rejilla que se repite sin
    costura: filas (par) de hexagonos en vertical y las columnas que quepan, apenas estirados para que encajen."""
    cols = max(1, round(N / (N / filas / 1.5 * math.sqrt(3))))
    w, h = N / cols, N / filas
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    # a una rejilla regular de lado 1 (ancho raiz de 3, paso vertical 1,5)
    u, v = xx * (math.sqrt(3) / w), yy * (1.5 / h)
    best = np.full((N, N), 1e9, np.float32)
    for oy in range(-1, filas + 2):
        for ox in range(-1, cols + 2):
            cx = (ox + (oy % 2) * 0.5) * math.sqrt(3)
            cy = oy * 1.5
            dx, dy = np.abs(u - cx), np.abs(v - cy)
            best = np.minimum(best, np.maximum(dx / 0.866, dx * 0.5 / 0.866 + dy))
    return best


def techo():
    N = 1024  # 2 m
    hx = hexagonos(N, 8)  # 8 filas de hexagonos de unos 25 cm
    panel = np.clip((0.92 - hx) * 12, 0, 1)
    agujeros = (hx < 0.18) * 1.0
    altura = panel * 1.0 - agujeros * 1.2 + ruido(N, N, 8, 3, 4) * 0.15
    base = 0.66 + 0.05 * ruido(N, N, 5, 3, 6)
    col = np.stack([base, base * 1.01, base * 1.04], -1) * (0.85 + 0.15 * panel)[..., None]
    col[agujeros > 0] = 0.05
    guardar("techo_puente_color", col)
    guardar("techo_puente_normal", normal_de(borroso(altura, 1) * 4, 1.6), True)
    guardar("techo_puente_orm", orm(np.where(agujeros > 0, 0.3, 0.6 + 0.4 * panel), np.full((N, N), 0.55), np.full((N, N), 0.25)), True)


def pared():
    N = 1024  # 2 m
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    junta = ((xx % N) < 6) | ((yy % N) < 6) | (np.abs(yy - N * 0.5) < 3)
    hx = hexagonos(N, 12)
    hexrelieve = np.clip((0.9 - hx) * 6, 0, 1) * 0.35
    zona_hex = (yy > N * 0.55) & (yy < N * 0.95)
    rejilla_v = (yy > N * 0.12) & (yy < N * 0.38) & (xx > N * 0.15) & (xx < N * 0.85) & ((yy % 18) < 9)
    remaches = np.zeros((N, N), np.float32)
    for y in (24, N // 2 - 22, N // 2 + 22, N - 24):
        for x in range(32, N, 64):
            remaches += np.clip(1 - np.hypot(xx - x, yy - y) / 7, 0, 1) ** 0.5
    altura = 1.0 - junta * 1.0 + np.where(zona_hex, hexrelieve, 0) - rejilla_v * 0.6 + remaches * 0.6 + ruido(N, N, 6, 3, 8) * 0.12
    base = 0.62 + 0.06 * ruido(N, N, 3, 4, 10)
    col = np.stack([base, base * 1.02, base * 1.07], -1)
    col[junta] *= 0.5
    col[rejilla_v] *= 0.45
    guardar("pared_puente_color", col)
    guardar("pared_puente_normal", normal_de(borroso(altura, 1) * 5, 1.4), True)
    guardar("pared_puente_orm", orm(np.where(junta | rejilla_v, 0.35, 1.0), np.full((N, N), 0.5) - remaches * 0.2, np.full((N, N), 0.3) + remaches * 0.5), True)


atlas()
teclado()
suelo()
rejilla()
techo()
pared()
print("texturas en", CARPETA)
