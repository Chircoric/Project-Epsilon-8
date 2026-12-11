# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# pulir_pesos.py - Ultimo paso de los pesos de piel (lo llaman transferir_pesos.py y transferir_pesos_razas.py, despues de
# suavizar_pesos.py). La mezcla lineal de huesos (LBS) solo se porta bien si:
#  - dentro de un miembro (brazo, antebrazo, muslo...) la piel pertenece a SU hueso al 100 %, sin peso del torso (si no, al
#    alzar el brazo arrastra el pecho: pliegues en la axila y el cuello);
#  - en cada articulacion el peso pasa de un hueso al siguiente con una rampa suave a lo largo del eje (si no, banda en el
#    antebrazo, codo colapsado);
#  - el hombro mezcla brazo, clavicula y columna solo en una zona pequena alrededor de la articulacion.
# Los pesos transferidos por cercania y alisados traen justo lo contrario (a mitad de brazo, un 40 % de torso). Aqui se
# rehace: brazos() reconstruye el tubo de cada brazo con pesos analiticos (radio medido en la propia malla) y deja el
# resto como estaba; piernas() solo reparte con rampas el peso que ya tienen muslo, pierna y pie.

import numpy as np

# articulacion: semiancho (m) de la rampa
RAMPA = {"elbow": 0.075, "wrist": 0.035, "knee": 0.10, "ankle": 0.045}
CADENAS = {"brazo": ("upperarm", "lowerarm", "hand", "elbow", "wrist"), "pierna": ("thigh", "calf", "foot", "knee", "ankle")}
BANDA_TUBO = 0.035      # m: el brazo deja de ser brazo en una banda de este ancho fuera de su radio
CAPA_HOMBRO = (0.02, 0.08)   # m desde la articulacion: el brazo entra del 0 al 100 % entre estas distancias
MAX_HUESOS = 4
ROTULA_NITIDA = 0.8    # 0: muslo, rotula y pierna se funden los tres a la vez (redondea mas); 1: muslo->rotula y luego rotula->pierna (guarda mas volumen)
CAPA_AXILA = 0.0       # m de transicion extra hacia el pecho y abajo (axila)
RADIO_ALISADO_HOMBRO = 0.0   # m: alrededor de la articulacion del hombro se alisan mas los pesos (0 = no)
VUELTAS_FINAL = 6
VUELTAS_BORDE = 8      # vueltas de alisado de la pertenencia al brazo (borde de axila y hombro)


def _suave(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def _rampa(s, centro, semi):
    """0 antes de la articulacion, 1 despues, con subida suave de ancho 2*semi."""
    return _suave((s - (centro - semi)) / (2 * semi))


def _distancia_polilinea(P, H0, H1, H2):
    """Distancia de cada punto a la polilinea H0-H1-H2 y su posicion u (0..2: 0 en H0, 1 en H1, 2 en H2)."""
    mejor = np.full(len(P), 1e9)
    u = np.zeros(len(P))
    for k, (a, b) in enumerate(((H0, H1), (H1, H2))):
        ab = b - a
        t = np.clip((P - a) @ ab / (ab @ ab), 0, 1)
        d = np.linalg.norm(P - (a + np.outer(t, ab)), axis=1)
        m = d < mejor
        mejor[m] = d[m]
        u[m] = k + t[m]
    return mejor, u


def _rampas_cadena(P, H, j1, j2):
    """Reparto analitico (n, 3) entre los tres huesos de una cadena: rampa suave en la articulacion 1 (codo, rodilla) y en la
    2 (muneca, tobillo), medida a lo largo del eje."""
    u01 = (H[1] - H[0]) / np.linalg.norm(H[1] - H[0])
    u12 = (H[2] - H[1]) / np.linalg.norm(H[2] - H[1])
    bis = (u01 + u12) / np.linalg.norm(u01 + u12)
    m1 = _rampa((P - H[1]) @ bis, 0.0, RAMPA[j1])
    m2 = _rampa((P - H[2]) @ u12, 0.0, RAMPA[j2])
    nuevo = np.zeros((len(P), 3))
    nuevo[:, 2] = m2 * m1
    nuevo[:, 1] = m1 - nuevo[:, 2]
    nuevo[:, 0] = 1 - m1
    return nuevo


def _cabezas(arm, lado, nombres):
    return [np.array(arm.data.bones[f"{b}_{lado}"].head_local) for b in nombres]


def piernas(W, P, huesos, arm):
    """Reparte con rampas suaves el peso que ya tienen muslo, pierna y pie (no toca pelvis ni dedos del pie)."""
    ind = {n: i for i, n in enumerate(huesos)}
    W = W.copy()
    b0, b1, b2, j1, j2 = CADENAS["pierna"]
    for lado in ("l", "r"):
        ids = [ind.get(f"{b}_{lado}") for b in (b0, b1, b2)]
        if None in ids:
            continue
        H = _cabezas(arm, lado, (b0, b1, b2))
        reparto = _rampas_cadena(P, H, j1, j2)
        ir = ind.get(f"patella_{lado}")
        total = W[:, ids].sum(1) + (W[:, ir] if ir is not None else 0)
        if ir is not None:
            # hueso auxiliar de rotula: gira la mitad que la pierna sobre el mismo eje, asi que el doblez se reparte en dos pasos
            # y la rodilla conserva el volumen. f es la fraccion de doblez que le toca a cada vertice.
            f = 1 - reparto[:, 0]
            k = ROTULA_NITIDA
            muslo = k * np.maximum(0, 1 - 2 * f) + (1 - k) * (1 - f) ** 2
            pierna = k * np.maximum(0, 2 * f - 1) + (1 - k) * f ** 2
            pie = reparto[:, 2].copy()
            W[:, ir] = total * (1 - muslo - pierna)
            reparto = np.stack([muslo, pierna - np.minimum(pie, pierna), np.minimum(pie, pierna)], axis=1)
        W[:, ids] = total[:, None] * reparto
    return W


def brazos(W, P, aristas, huesos, arm, log=None):
    """Reconstruye el tubo de cada brazo con pesos analiticos; fuera del tubo (torso, cuello, clavicula) quedan los pesos
    que habia, sin la parte del brazo. Cerca del hombro la entrada del brazo es gradual."""
    ind = {n: i for i, n in enumerate(huesos)}
    b0, b1, b2, j1, j2 = CADENAS["brazo"]
    W = W.copy()
    info = {}
    for lado in ("l", "r"):
        ids = [ind.get(f"{b}_{lado}") for b in (b0, b1, b2)]
        if None in ids:
            continue
        H = _cabezas(arm, lado, (b0, b1, b2))
        W1 = W.copy()
        W1[:, ids] = W[:, ids].sum(1)[:, None] * _rampas_cadena(P, H, j1, j2)    # rampas en el peso que ya habia
        # pertenencia al brazo: el hueso dominante es del miembro (la segmentacion de Tripo era buena; lo que estropeaba el
        # brazo era el alisado, no la segmentacion). Se suaviza por las aristas para que el borde (axila, hombro, cuello)
        # sea una rampa y no un escalon.
        dominante = np.argmax(W, axis=1)
        a = np.isin(dominante, ids).astype(float)
        cuenta = np.zeros(len(W))
        np.add.at(cuenta, aristas[:, 0], 1)
        np.add.at(cuenta, aristas[:, 1], 1)
        cuenta = np.maximum(cuenta, 1)
        for _ in range(VUELTAS_BORDE):
            suma = np.zeros(len(W))
            np.add.at(suma, aristas[:, 0], a[aristas[:, 1]])
            np.add.at(suma, aristas[:, 1], a[aristas[:, 0]])
            a = 0.5 * a + 0.5 * suma / cuenta
        a = _suave((a - 0.15) / 0.7)
        dS = np.linalg.norm(P - H[0], axis=1)
        # hacia el pecho y hacia abajo (la axila) la zona de transicion es mas ancha: ahi la piel une el brazo con el torso
        hacia = np.array([-H[0][0], 0.0, -0.12])
        hacia = hacia / np.linalg.norm(hacia)
        dirs = (P - H[0]) / np.maximum(dS, 1e-6)[:, None]
        radio_capa = CAPA_HOMBRO[1] + CAPA_AXILA * np.clip(dirs @ hacia, 0, 1)
        capa = _suave((dS - CAPA_HOMBRO[0]) / (radio_capa - CAPA_HOMBRO[0]))
        # pasada la muneca el brazo deja de mandar: la mano y los dedos conservan sus pesos
        u12 = (H[2] - H[1]) / np.linalg.norm(H[2] - H[1])
        sw = (P - H[2]) @ u12
        fin = 1 - _suave((sw - RAMPA[j2]) / 0.03)
        a = a * capa * fin
        A = np.zeros_like(W)
        A[:, ids] = _rampas_cadena(P, H, j1, j2)
        Wn = W1.copy()
        Wn[:, ids] = 0
        sn = Wn.sum(1)
        a = np.where(sn < 1e-6, np.maximum(a, 1.0 * (np.isin(dominante, ids))), a)   # sin resto, todo era del brazo
        Wn = Wn / np.maximum(sn, 1e-9)[:, None]
        a = a[:, None]
        W = a * A + (1 - a) * Wn
        info[lado] = int((a > 0.02).sum())
    if log:
        log("brazos: vertices que reciben peso del brazo:", info)
    return W


def limitar(W, aristas, region=None, vueltas=6, fuerza=0.5):
    """Alisa ligeramente los pesos en `region` (mascara) y vuelve a dejar 4 huesos por vertice."""
    if region is not None and vueltas:
        cuenta = np.zeros(len(W))
        np.add.at(cuenta, aristas[:, 0], 1)
        np.add.at(cuenta, aristas[:, 1], 1)
        cuenta = np.maximum(cuenta, 1)[:, None]
        f = (fuerza * region)[:, None]
        for _ in range(vueltas):
            suma = np.zeros_like(W)
            np.add.at(suma, aristas[:, 0], W[aristas[:, 1]])
            np.add.at(suma, aristas[:, 1], W[aristas[:, 0]])
            W = (1 - f) * W + f * suma / cuenta
    orden = np.argsort(-W, axis=1)[:, MAX_HUESOS:]
    W = W.copy()
    np.put_along_axis(W, orden, 0, axis=1)
    W[W < 0.02] = 0
    return W / np.maximum(W.sum(1), 1e-9)[:, None]


COLUMNA = ("pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01")   # neck_02 y head conservan sus pesos (la cara no se estira)
RADIO_COLUMNA = 0.07    # m: semiancho de la rampa entre vertebras (el giro del torso se reparte en ~14 cm)
RADIO_CUELLO = 0.04     # m: idem en el cuello y la cabeza


def columna(W, P, huesos, arm):
    """Reparte con rampas suaves en altura el peso que ya tienen pelvis, columna, cuello y cabeza. Un giro o una flexion del
    torso o del cuello se reparte asi entre varios huesos, en vez de concentrarse en el salto de un hueso al siguiente (pliegues
    en la cintura, el esternon y la base del cuello). Lo que no es de la columna (clavicula, brazos, piernas) no se toca."""
    ind = {n: i for i, n in enumerate(huesos)}
    ids = [ind.get(n) for n in COLUMNA]
    if None in ids:
        return W
    zs = [np.array(arm.data.bones[n].head_local)[2] for n in COLUMNA]
    m = [np.ones(len(P))]
    for k in range(1, len(COLUMNA)):
        r = RADIO_CUELLO if COLUMNA[k] in ("neck_02", "head") else (0.05 if COLUMNA[k] == "neck_01" else RADIO_COLUMNA)
        m.append(_rampa(P[:, 2], zs[k], r))
    for k in range(len(m) - 2, 0, -1):      # monotona: cada articulacion no pasa antes que la anterior
        m[k] = np.maximum(m[k], m[k + 1])
    m.append(np.zeros(len(P)))
    nuevo = np.stack([m[k] - m[k + 1] for k in range(len(COLUMNA))], axis=1)
    W = W.copy()
    W[:, ids] = W[:, ids].sum(1)[:, None] * nuevo
    return W


def pulir(W, P, aristas, huesos, arm, log=None):
    """Paso completo: brazos (tubo analitico), piernas (rampas), alisado ligero de las transiciones y 4 huesos."""
    W0 = W
    W = columna(W, P, huesos, arm)
    W = brazos(W, P, aristas, huesos, arm, log)
    W = piernas(W, P, huesos, arm)
    cambio = np.abs(W - W0).sum(1) > 0.05
    # las transiciones (donde han cambiado los pesos y sus vecinos) se alisan un poco
    region = cambio.astype(float)
    r2 = region.copy()
    np.maximum.at(r2, aristas[:, 0], region[aristas[:, 1]])
    np.maximum.at(r2, aristas[:, 1], region[aristas[:, 0]])
    if RADIO_ALISADO_HOMBRO > 0:
        ind = {n: i for i, n in enumerate(huesos)}
        for lado in ("l", "r"):
            S = np.array(arm.data.bones[f"upperarm_{lado}"].head_local)
            k = 1 - _suave((np.linalg.norm(P - S, axis=1) - 0.5 * RADIO_ALISADO_HOMBRO) / (0.5 * RADIO_ALISADO_HOMBRO))
            r2 = np.maximum(r2, k)
    # muslo y rodilla: el relieve del frente del muslo al doblar se alisa del todo (zona del tercio inferior del muslo y la rodilla)
    for lado in ("l", "r"):
        H = _cabezas(arm, lado, ("thigh", "calf", "foot"))
        u = (H[1] - H[0]) / np.linalg.norm(H[1] - H[0])
        t = (P - H[0]) @ u / np.linalg.norm(H[1] - H[0])
        k = _suave((t - 0.35) / 0.25) * (1 - _suave((t - 1.1) / 0.2))
        k = k * (np.linalg.norm((P - H[0]) - np.outer((P - H[0]) @ u, u), axis=1) < 0.2)
        r2 = np.maximum(r2, k)
    return limitar(W, aristas, r2, VUELTAS_FINAL)
