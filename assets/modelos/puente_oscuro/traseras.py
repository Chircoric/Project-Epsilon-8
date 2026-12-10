# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Traseras de las pantallas del puente oscuro: se inyecta en construir_puente.py (antes de class Pantallas) y las
# clases Pantallas y Consolas llaman a estas funciones tras hacer cada monitor y cada tapa. En coordenadas locales:
# x a lo ancho, y a lo alto, z hacia quien mira (la trasera queda en z negativa).


def trasera_pantalla(cu, go, mt, rj, Mc, w, h, z0):
    """Detalle de la trasera de una pantalla de w x h cuya cara de atras esta en z = z0 (negativa):
    tapa trasera escalonada y achaflanada, juntas, rejillas de ventilacion con lamas, placa de anclaje con tornillos,
    caja de conexiones con su cable, asas laterales y una placa de datos."""
    # tapa escalonada: dos losas achaflanadas, cada una mas pequena y mas atras
    for k, (fw, fh, fd) in enumerate(((0.86, 0.84, 0.022), (0.62, 0.58, 0.02))):
        a, b, c = w * fw * 0.5, h * fh * 0.5, min(0.03, w * 0.04)
        zt = z0 - 0.022 * k
        perfil = [(-a + c, -b), (a - c, -b), (a, -b + c), (a, b - c), (a - c, b), (-a + c, b), (-a, b - c), (-a, -b + c)]
        cu.solido([Mc @ Vector((x, y, zt)) for x, y in perfil], [Mc @ Vector((x * 0.97, y * 0.97, zt - fd)) for x, y in perfil])
    zb = z0 - 0.044 - 0.02                                  # cara de atras de la segunda losa
    # juntas: ranuras finas que parten la tapa grande en paneles
    for sx in (-1, 1):
        go.caja_c((sx * w * 0.35, 0, z0 - 0.023), (0.008, h * 0.8, 0.004), 0, Mc)
    go.caja_c((0, h * 0.3, z0 - 0.023), (w * 0.84, 0.008, 0.004), 0, Mc)
    # rejillas de ventilacion arriba, con fondo negro y lamas
    gw, gh = w * 0.44, min(0.12, h * 0.16)
    gy = h * 0.2
    go.caja_c((0, gy, zb - 0.001), (gw, gh, 0.004), 0, Mc)
    n = max(4, int(gh / 0.018))
    for i in range(n):
        y = gy - gh * 0.5 + gh * (i + 0.5) / n
        rj.caja_c((0, y, zb - 0.004), (gw - 0.02, gh / n * 0.45, 0.006), 0, Mc)
    # placa de anclaje (VESA) y cuatro tornillos
    pw = min(0.22, w * 0.3)
    mt.caja_c((0, -h * 0.08, zb - 0.006), (pw, pw * 0.8, 0.012), 0, Mc)
    for sx in (-1, 1):
        for sy in (-1, 1):
            p = Mc @ Vector((sx * pw * 0.36, -h * 0.08 + sy * pw * 0.28, zb - 0.012))
            q = Mc @ Vector((sx * pw * 0.36, -h * 0.08 + sy * pw * 0.28, zb - 0.02))
            mt.cilindro(p, q, 0.009, 6)
    # caja de conexiones abajo a un lado y su cable que baja
    cx, cy = w * 0.28, -h * 0.32
    go.caja_c((cx, cy, zb - 0.02), (min(0.16, w * 0.2), 0.06, 0.04), 0, Mc)
    for i in range(3):
        mt.caja_c((cx - 0.04 + i * 0.04, cy - 0.005, zb - 0.042), (0.018, 0.018, 0.006), 0, Mc)
    # el cable sale de la caja, baja pegado a la trasera, se curva hacia la bisagra y entra en el cuerpo por un
    # pasacables de goma (en las tapas, el cuerpo queda justo debajo del canto de abajo)
    ruta = [(cx, cy - 0.03, zb - 0.02), (cx, cy - 0.07, zb - 0.035), (cx, -h * 0.5 + 0.02, zb - 0.04),
            (cx, -h * 0.5 - 0.05, z0 - 0.03), (cx, -h * 0.5 - 0.1, z0 + 0.0), (cx, -h * 0.5 - 0.16, z0 + 0.02)]
    mt.barrido([Mc @ Vector(p) for p in ruta], circulo(0.012, 8))
    for p in ruta[2:4]:                                     # abrazaderas
        go.caja_c(p, (0.04, 0.02, 0.03), 0, Mc)
    go.caja_c((cx, -h * 0.5 - 0.11, z0 + 0.0), (0.06, 0.03, 0.06), 0, Mc)   # pasacables donde entra
    # asas laterales
    for sx in (-1, 1):
        a = Mc @ Vector((sx * w * 0.47, h * 0.18, z0 + 0.004))
        b = Mc @ Vector((sx * w * 0.47, h * 0.18, z0 - 0.05))
        c = Mc @ Vector((sx * w * 0.47, -h * 0.18, z0 - 0.05))
        d = Mc @ Vector((sx * w * 0.47, -h * 0.18, z0 + 0.004))
        mt.barrido([a, b, c, d], circulo(0.011, 8))
    # placa de datos
    rj.caja_c((-w * 0.25, -h * 0.3, zb - 0.002), (min(0.12, w * 0.16), 0.05, 0.004), 0, Mc)
