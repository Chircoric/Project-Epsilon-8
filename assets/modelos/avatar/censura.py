# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# censura.py - La censura del tripulante, en dos partes:
#   - alisado(): la base no marca anatomia (alisa pezones y entrepierna). Lo usa construir_barras.py.
#     No anade ni borra vertices y no toca la cabeza.
#   - pesos_desenfoque(): que vertices se ven muy borrosos en el juego cuando la piel esta a la vista
#     (entrepierna y gluteos siempre; el pecho aparte, que el juego no aplica a "Masculino"). Lo usa
#     exportar_avatar.py.
#
# El alisado es lineal y el mismo para todas las formas: que vertices toca y con que pesos se decide
# una sola vez, sobre un humano de referencia. Asi, al mezclar formas en el juego (que suma sus
# diferencias), el resultado esta tan alisado como cada forma por separado. Si cada forma se alisara
# a su manera, al sumarlas volverian a asomar marcas.

import numpy as np

# La punta de cada pecho en la malla hm08 (el vertice mas adelantado de la forma femenina). Es fija.
PUNTAS = (8454, 1782)


def _dentro(v, desde, hasta, borde):
    """1 entre desde y hasta, y baja suave a 0 a lo largo de borde por cada lado."""
    t = np.clip(1.0 - np.maximum(np.maximum(desde - v, v - hasta), 0.0) / borde, 0.0, 1.0)
    return t * t * (3 - 2 * t)


def pesos_desenfoque(P):
    """El peso (0 nitido, 1 borroso del todo) de cada vertice del cuerpo, segun su sitio en la forma
    base (de pie, 1,80 m, mirando a -Y). Va por vertice, asi que sigue a todas las formas y barras.
    Devuelve dos juegos: (cadera, pecho). El de la cadera vale para cualquier genero: toda la franja, de
    medio muslo alto a la cintura baja, por delante, por detras y por los lados. El del pecho, por
    delante hasta los costados, va aparte porque el juego decide a quien se lo pone."""
    ancho, fondo, alto = np.abs(P[:, 0]), P[:, 1], P[:, 2]
    pecho = _dentro(ancho, 0.0, 0.150, 0.035) * _dentro(alto, 1.200, 1.385, 0.045) * _dentro(fondo, -1.0, -0.055, 0.035)
    cadera = _dentro(ancho, 0.0, 0.215, 0.030) * _dentro(alto, 0.795, 0.990, 0.045)
    # Por detras, el arranque del pliegue de los gluteos asoma un poco por encima de la franja.
    # Con bordes anchos, para que el paso a la piel nitida no dibuje un escalon.
    sacro = _dentro(ancho, 0.0, 0.080, 0.110) * _dentro(alto, 0.990, 1.040, 0.080) * _dentro(fondo, 0.020, 1.0, 0.060)
    return np.maximum(cadera, sacro), pecho


def coords(k):
    n = len(k.data)
    co = np.empty(n * 3, dtype=np.float32)
    k.data.foreach_get("co", co)
    return co.astype(np.float64).reshape(n, 3)


def poner(k, P):
    k.data.foreach_set("co", P.astype(np.float32).ravel())


def _vecinos(me):
    v = [set() for _ in range(len(me.vertices))]
    for e in me.edges:
        a, b = e.vertices
        v[a].add(b)
        v[b].add(a)
    return v


def _pecho(fem, punta):
    """El pezon (con su peso, 1 en el centro y 0 en el borde) se lleva a una superficie suave (de
    segundo grado) ajustada a la piel que lo rodea. Devuelve (vertices, pesos, aro, matriz): la
    posicion suave de los vertices es matriz @ posiciones del aro."""
    d = np.linalg.norm(fem - fem[punta], axis=1)
    dentro = np.where(d < 0.050)[0]
    t = np.clip((0.050 - d[dentro]) / (0.050 - 0.030), 0.0, 1.0)
    aro = np.where((d > 0.038) & (d < 0.070) & (fem[:, 1] < fem[punta, 1] + 0.055))[0]
    c = fem[aro].mean(axis=0)
    eje = np.linalg.svd(fem[aro] - c, full_matrices=False)[2][2]  # la normal del aro
    if eje[1] > 0:
        eje = -eje  # hacia delante
    u = np.cross(eje, (0.0, 0.0, 1.0))
    u /= np.linalg.norm(u)
    v = np.cross(eje, u)

    def terminos(Q):
        a, b = (Q - c) @ u / 0.05, (Q - c) @ v / 0.05
        return np.stack([np.ones_like(a), a, b, a * a, a * b, b * b], axis=1)

    matriz = terminos(fem[dentro]) @ np.linalg.pinv(terminos(fem[aro]))
    return dentro, t * t * (3 - 2 * t), aro, matriz


def _entrepierna(neutro, vecinos):
    """La zona se sustituye por una superficie lisa que enlaza con lo de alrededor: a medias entre la
    mas suave en el borde (biarmonica: minimiza el laplaciano al cuadrado) y la mas tirante
    (armonica: cada vertice en la media de sus vecinos, que nunca abulta mas que su borde, ni con las
    formas mas extremas). Devuelve (vertices, matriz): la posicion lisa es matriz @ posiciones."""
    d = (neutro - np.array((0.0, -0.072, 0.882))) / np.array((0.056, 0.090, 0.072))
    libres = [int(i) for i in np.where(np.linalg.norm(d, axis=1) < 1.0)[0]]
    col = {v: j for j, v in enumerate(libres)}

    def relleno(filas):
        A = np.zeros((len(filas), len(libres)))
        B = np.zeros((len(filas), len(neutro)))
        for r, v in enumerate(filas):
            peso = 1.0 / len(vecinos[v])
            for u, w in [(v, 1.0)] + [(u, -peso) for u in vecinos[v]]:
                if u in col:
                    A[r, col[u]] += w
                else:
                    B[r, u] -= w
        return np.linalg.pinv(A) @ B

    con_borde = sorted(set(libres).union(*(vecinos[v] for v in libres)))
    return np.array(libres), 0.4 * relleno(con_borde) + 0.6 * relleno(libres)


def alisado(me, fem, neutro):
    """La operacion de censura: una funcion que alisa un juego de posiciones (o de diferencias) de los
    vertices del cuerpo. fem y neutro son las posiciones del humano de referencia, femenino e
    intermedio, con las que se eligen las zonas."""
    pechos = [_pecho(fem, p) for p in PUNTAS]
    libres, relleno = _entrepierna(neutro, _vecinos(me))
    print("censura: pezon", [len(p[0]) for p in pechos], "aro", [len(p[2]) for p in pechos], "entrepierna", len(libres))

    def aplicar(P):
        Q = P.copy()
        for dentro, peso, aro, matriz in pechos:
            Q[dentro] += (matriz @ P[aro] - P[dentro]) * peso[:, None]
        Q[libres] = relleno @ P
        return Q

    return aplicar
