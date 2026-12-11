# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# holgura.py - La tela que no se pega a la piel. Lo usa construir_ropa.py.
#
# El cuerpo se parte en tres regiones con su eje: torso (vertical), brazo (hombro -> mano) y pierna
# (vertical, por pierna; brazos y piernas se calculan espejados en x). En cada region, por cortes a lo
# largo del eje, se mide la envolvente convexa del cuerpo en coordenadas polares: la tela puentea los
# huecos (entre los pechos, la columna, entre los gluteos). Despues "cae": cada corte es al menos tan
# ancho como el anterior menos un estrechamiento por metro, asi que la camiseta cuelga del pecho y de
# los hombros, y el pantalon ancho, del muslo. Los elasticos (puños, bajos, cinturillas) vuelven a la piel.
import math

import numpy as np

SEC = 72
ANG = np.linspace(-math.pi, math.pi, SEC, endpoint=False)
PASO = 0.012       # metros entre cortes
MINIMO = 0.004     # separacion minima de la piel


def suave(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3 - 2 * t)


# --- Ejes -------------------------------------------------------------------------------------
def eje_brazo(P, brazo):
    """Brazo espejado en +x: u (recorrido), radio, punto del eje, marco (e1, e2) y signo de x."""
    signo = np.where(P[:, 0] < 0, -1.0, 1.0)
    q = P.copy()
    q[:, 0] = np.abs(q[:, 0])
    n = len(q)
    mejor_r = np.full(n, 1e9)
    u = np.zeros(n)
    c = np.zeros((n, 3))
    tang = np.zeros((n, 3))
    antes = 0.0
    for i in range(len(brazo) - 1):
        a, b = brazo[i], brazo[i + 1]
        ab = b - a
        L = np.linalg.norm(ab)
        t = np.clip(((q - a) @ ab) / (L * L), 0.0, 1.0)
        ci = a + t[:, None] * ab
        r = np.linalg.norm(q - ci, axis=1)
        m = r < mejor_r
        mejor_r = np.where(m, r, mejor_r)
        u = np.where(m, antes + t * L, u)
        c[m] = ci[m]
        tang[m] = ab / L
        antes += L
    arriba = np.array([0.0, 0.0, 1.0])
    e1 = arriba - (tang @ arriba)[:, None] * tang
    e1 /= np.maximum(np.linalg.norm(e1, axis=1, keepdims=True), 1e-9)
    e2 = np.cross(tang, e1)
    v = q - c
    th = np.arctan2((v * e2).sum(1), (v * e1).sum(1))
    return u, mejor_r, c, e1, e2, th, signo


def pesos_region(P, brazo, con_torso, con_piernas):
    """(torso, brazo, pierna) por punto, sumando 1."""
    u, r, *_ = eje_brazo(P, brazo)
    wa = suave((u - 0.04) / 0.08) * suave((0.16 - r) / 0.03)
    z = P[:, 2]
    if not con_piernas:
        wl = np.zeros(len(P))
    elif not con_torso:
        wl = 1.0 - wa
    else:
        wl = suave((0.98 - z) / 0.06) * (1.0 - wa)
    wt = np.clip(1.0 - wa - wl, 0.0, 1.0)
    return np.stack([wt, wa, wl], axis=1)


# --- Perfiles ---------------------------------------------------------------------------------
def soporte(th, r):
    if len(r) == 0:
        return np.zeros(SEC)
    return np.maximum((np.cos(ANG[None, :] - th[:, None]) * r[:, None]).max(axis=0), 0.0)


def perfil(s, th, r, cortes, estrecha):
    orden = np.argsort(s)
    s, th, r = s[orden], th[orden], r[orden]
    R = np.zeros((len(cortes), SEC))
    for i, sc in enumerate(cortes):
        a, b = np.searchsorted(s, [sc - PASO, sc + PASO])
        R[i] = soporte(th[a:b], r[a:b])
    # Alisado a lo largo del eje (la tela no marca pectorales ni abdominales), sin bajar del cuerpo.
    k = np.array([1, 2, 3, 4, 5, 4, 3, 2, 1], float)
    k /= k.sum()
    R = np.stack([np.convolve(np.pad(R[:, j], 4, mode="edge"), k, "valid") for j in range(SEC)], axis=1)
    for i in range(1, len(cortes)):  # la tela cae: no se estrecha mas deprisa que "estrecha" por metro
        R[i] = np.maximum(R[i], R[i - 1] - estrecha * PASO)
    return R


def muestrear(R, cortes, s, th):
    f = np.clip((s - cortes[0]) / PASO, 0, len(cortes) - 1.0001)
    i0 = f.astype(int)
    fi = f - i0
    g = (th + math.pi) / (2 * math.pi) * SEC
    j0 = np.floor(g).astype(int) % SEC
    fj = g - np.floor(g)
    j1 = (j0 + 1) % SEC
    a = R[i0, j0] * (1 - fj) + R[i0, j1] * fj
    b = R[i0 + 1, j0] * (1 - fj) + R[i0 + 1, j1] * fj
    return a * (1 - fi) + b * fi


def _cortes(sg):
    return np.arange(sg.min() - 2 * PASO, sg.max() + 2 * PASO, PASO)


def _cerca(s, cortes):
    return (s > cortes[0] - PASO) & (s < cortes[-1] + PASO)


def region_vertical(Pb, Pg, holgura, estrecha, elastico, espejo, techo=None):
    """Torso (espejo=False, eje en x=0) o pierna (espejo=True, eje en el centro de cada pierna)."""
    signo = np.where(Pg[:, 0] < 0, -1.0, 1.0)
    if espejo:
        Pb = Pb.copy()
        Pg = Pg.copy()
        Pb[:, 0] = np.abs(Pb[:, 0])
        Pg[:, 0] = np.abs(Pg[:, 0])
    sb, sg = -Pb[:, 2], -Pg[:, 2]
    cortes = _cortes(sg)
    m = _cerca(sb, cortes)
    if techo is not None:
        m &= Pb[:, 2] < techo   # la caida empieza ahi: los hombros no ensanchan la tela
    Pb, sb = Pb[m], sb[m]
    cx = np.zeros(len(cortes))
    cy = np.zeros(len(cortes))
    hay = np.zeros(len(cortes), bool)
    orden = np.argsort(sb)
    so = sb[orden]
    for i, sc in enumerate(cortes):
        a, b = np.searchsorted(so, [sc - PASO, sc + PASO])
        q = Pb[orden[a:b]]
        if len(q):
            hay[i] = True
            cy[i] = (q[:, 1].min() + q[:, 1].max()) / 2
            cx[i] = (q[:, 0].min() + q[:, 0].max()) / 2 if espejo else 0.0
    if hay.any():
        idx = np.arange(len(cortes))
        cx = np.interp(idx, idx[hay], cx[hay])
        cy = np.interp(idx, idx[hay], cy[hay])
    k = np.ones(5) / 5
    cx = np.convolve(np.pad(cx, 2, mode="edge"), k, "valid")
    cy = np.convolve(np.pad(cy, 2, mode="edge"), k, "valid")

    def polar(P, s):
        x0 = np.interp(s, cortes, cx)
        y0 = np.interp(s, cortes, cy)
        dx, dy = P[:, 0] - x0, P[:, 1] - y0
        return np.arctan2(dy, dx), np.hypot(dx, dy), x0, y0

    thb, rb, _, _ = polar(Pb, sb)
    R = perfil(sb, thb, rb, cortes, estrecha)
    th, r, x0, y0 = polar(Pg, sg)
    rn = np.maximum(r + MINIMO, muestrear(R, cortes, sg, th) + holgura)
    rn = rn * (1 - elastico) + (r + MINIMO) * elastico
    out = np.stack([x0 + rn * np.cos(th), y0 + rn * np.sin(th), Pg[:, 2]], axis=1)
    if espejo:
        out[:, 0] *= signo
    return out


def region_brazo(Pb, Pg, brazo, holgura, estrecha, elastico):
    ub, _, _, _, _, thb, _ = eje_brazo(Pb, brazo)
    ug, rg, c, e1, e2, th, signo = eje_brazo(Pg, brazo)
    cortes = _cortes(ug)
    m = _cerca(ub, cortes)
    _, rb, *_ = eje_brazo(Pb[m], brazo)
    R = perfil(ub[m], thb[m], rb, cortes, estrecha)
    rn = np.maximum(rg + MINIMO, muestrear(R, cortes, ug, th) + holgura)
    rn = rn * (1 - elastico) + (rg + MINIMO) * elastico
    out = c + rn[:, None] * (np.cos(th)[:, None] * e1 + np.sin(th)[:, None] * e2)
    out[:, 0] *= signo
    return out


def alisar(D, aristas, n, veces, fuerza=0.5):
    if veces <= 0 or len(aristas) == 0:
        return D
    cuenta = np.zeros(n)
    np.add.at(cuenta, aristas[:, 0], 1)
    np.add.at(cuenta, aristas[:, 1], 1)
    cuenta = np.maximum(cuenta, 1)[:, None]
    for _ in range(veces):
        suma = np.zeros_like(D)
        np.add.at(suma, aristas[:, 0], D[aristas[:, 1]])
        np.add.at(suma, aristas[:, 1], D[aristas[:, 0]])
        D = D + fuerza * (suma / cuenta - D)
    return D
