# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Ajusta la cabeza del juego al busto que Tripo3D hizo de una raza y lo guarda como la forma
# "craneo_<raza>" de la pieza `cuerpo` de avatar.blend. El busto es solo un molde: la malla sigue
# siendo la nuestra (mismos vertices, mismas UV, mismas formas de cuerpo), solo se mueve.
#
#   blender --background avatar.blend --python ajustar_craneo_tripo.py -- <raza> <busto.glb> [salida.blend]
#
# Ejemplo:  ... -- felino referencias/felino_busto_v2.glb
#
# Que hace:
#   1. Pone el busto en la escala del juego con tres alturas de referencia (cima del craneo, ojos y
#      barbilla) y dos de profundidad (nariz y nuca). Los numeros de cada raza estan en RAZAS.
#   2. Quita del busto las orejas (el juego las pone como piezas aparte).
#   3. Para cada vertice de la cabeza busca el punto mas cercano del busto y calcula cuanto habria que
#      moverlo. Los ojos y las orejas humanas no cuentan (llevan sus propias piezas) y el cuello se funde
#      con el del cuerpo.
#   4. Suaviza ese movimiento por la malla para que no quede el relieve de pelusa del molde.
#   5. Escribe el resultado en la forma craneo_<raza>.
# Parte de la forma que ya hay, asi que se puede repetir. Hay que mirar el resultado en Blender.
import sys

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

# Referencias del busto de cada raza (coordenadas del GLB de Tripo, de 0 a 1 de alto, mira a -Y).
RAZAS = {
    "felino": dict(
        # alturas del busto -> alturas del juego: cima del craneo, ojos, barbilla
        z_busto=(0.905, 0.600, 0.235),
        # y del busto -> y del juego: punta de la nariz y nuca a la altura de los ojos
        y_busto=(-0.436, 0.300),
        ancho_busto=0.335,  # media anchura de la cara
        # zona de las orejas del busto (elipsoide en coordenadas del busto) que se quita del molde
        oreja=dict(c=(0.26, 0.04, 0.88), r=(0.16, 0.16, 0.20)),
    ),
}

# Lo que mide la cabeza del juego (con la forma de craneo ya puesta): cima, ojos, barbilla, nariz, nuca.
JUEGO = dict(z_cima=1.792, z_ojos=1.679, y_nariz=-0.186, y_nuca=0.050, ancho=0.089)
OJOS_JUEGO = [(-0.030, -0.140, 1.679), (0.030, -0.140, 1.679)]  # centros de las dos esferas de los ojos
ZONA_CABEZA = 1.45  # por debajo de esta altura el cuerpo no se toca
import os
ITER_SUAVIZADO = int(os.environ.get("EPS_ITER", "60"))
RIGIDEZ = float(os.environ.get("EPS_RIG", "3.0"))  # cuanto pesa seguir al molde frente a suavizar (mas alto, mas fiel al molde)
MAX_PASO = 0.03  # m: lo mas que se mueve un vertice (evita saltos hacia las orejas o el cuello del molde)


def paso(x):
    x = min(max(x, 0.0), 1.0)
    return x * x * (3 - 2 * x)


def parametros():
    a = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if len(a) < 2:
        raise SystemExit("Uso: -- <raza> <busto.glb> [salida.blend]")
    return a[0], a[1], (a[2] if len(a) > 2 else None)


def cargar_busto(ruta):
    antes = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=ruta)
    nuevos = [o for o in bpy.data.objects if o not in antes and o.type == "MESH"]
    return nuevos[0]


def colocar(vs, ref, chin_juego):
    """Pasa los vertices del busto a coordenadas del juego."""
    zc, ze, zb = ref["z_busto"]
    z_juego = (JUEGO["z_cima"], JUEGO["z_ojos"], chin_juego)
    sx = JUEGO["ancho"] / ref["ancho_busto"]
    yn, yb = ref["y_busto"]
    sy = (JUEGO["y_nuca"] - JUEGO["y_nariz"]) / (yb - yn)
    out = np.empty_like(vs)
    out[:, 0] = vs[:, 0] * sx
    out[:, 1] = (vs[:, 1] - yn) * sy + JUEGO["y_nariz"]
    # z a trozos: de la cima a los ojos y de los ojos a la barbilla; fuera de ahi sigue la pendiente
    z = vs[:, 2]
    arriba = (z_juego[0] - z_juego[1]) / (zc - ze)
    abajo = (z_juego[1] - z_juego[2]) / (ze - zb)
    out[:, 2] = np.where(z >= ze, z_juego[1] + (z - ze) * arriba, z_juego[1] + (z - ze) * abajo)
    return out


def main():
    raza, ruta, salida = parametros()
    ref = RAZAS[raza]
    nombre = "craneo_" + raza
    cuerpo = bpy.data.objects["cuerpo"]
    claves = cuerpo.data.shape_keys.key_blocks
    clave = claves[nombre]
    base = np.array([v.co[:] for v in claves["Basis"].data])
    actual = np.array([v.co[:] for v in clave.data])
    n = len(base)

    # La cabeza, a la altura de la cabeza del juego (se usa la forma actual como punto de partida).
    en_cabeza = np.where(actual[:, 2] > ZONA_CABEZA)[0]
    # La barbilla del juego: lo mas bajo de la cara por delante de la boca.
    cara = [i for i in en_cabeza if actual[i, 1] < -0.10 and abs(actual[i, 0]) < 0.03 and actual[i, 2] > 1.50]
    chin = min(actual[i, 2] for i in cara)
    print("barbilla del juego z =", round(chin, 4))

    # El busto, ya en coordenadas del juego y sin orejas.
    obj = cargar_busto(ruta)
    me = obj.data
    mw = obj.matrix_world
    vb = np.array([(mw @ v.co)[:] for v in me.vertices])
    vj = colocar(vb, ref, chin)
    c = np.array(ref["oreja"]["c"])
    r = np.array(ref["oreja"]["r"])
    simetrico = np.stack([np.abs(vb[:, 0]), vb[:, 1], vb[:, 2]], 1)  # las dos orejas con una sola elipse
    en_oreja = (((simetrico - c) / r) ** 2).sum(1) < 1.0
    caras = []
    for p in me.polygons:
        if not any(en_oreja[i] for i in p.vertices):
            caras.append([i for i in p.vertices])
    print("busto: vertices", len(vj), "en las orejas", int(en_oreja.sum()), "caras que quedan", len(caras))
    # Triangulos para el BVH (las caras del busto ya son triangulos)
    arbol = BVHTree.FromPolygons([Vector(v) for v in vj], [tuple(c3[:3]) for c3 in caras], all_triangles=True)

    # Lo que NO se mueve a mano: ojos y orejas humanas.
    ocultas = claves["orejas_ocultas"]
    mueve_oreja = np.array([(np.array(ocultas.data[i].co) - base[i]).dot(np.array(ocultas.data[i].co) - base[i]) ** 0.5 for i in range(n)])
    # Desplazamiento bruto hacia el molde y su peso.
    bruto = np.zeros((n, 3))
    peso = np.zeros(n)
    for i in en_cabeza:
        p = Vector(actual[i])
        hit = arbol.find_nearest(p)
        if hit[0] is None:
            continue
        d = np.array(hit[0]) - actual[i]
        longitud = float(np.linalg.norm(d))
        if longitud > MAX_PASO:
            d = d * (MAX_PASO / longitud)
        bruto[i] = d
        w = paso((actual[i, 2] - 1.50) / 0.07)  # el cuello se funde con el del cuerpo
        for oj in OJOS_JUEGO:
            w *= paso((float(np.linalg.norm(actual[i] - np.array(oj))) - 0.012) / 0.03)
        if mueve_oreja[i] > 0.003:
            w = 0.0
        peso[i] = w
    # Suavizado: Jacobi sobre las aristas de la cabeza, con el bruto como ancla ponderada.
    vecinos = [[] for _ in range(n)]
    for e in cuerpo.data.edges:
        a, b = e.vertices
        if actual[a, 2] > ZONA_CABEZA - 0.05 and actual[b, 2] > ZONA_CABEZA - 0.05:
            vecinos[a].append(b)
            vecinos[b].append(a)
    sel = en_cabeza
    S = bruto.copy()
    for _ in range(ITER_SUAVIZADO):
        nuevo = S.copy()
        for i in sel:
            nb = vecinos[i]
            if not nb:
                continue
            nuevo[i] = (RIGIDEZ * peso[i] * bruto[i] + S[nb].sum(0)) / (RIGIDEZ * peso[i] + len(nb))
        S = nuevo
    # El cuello se queda donde estaba: el movimiento se apaga con la altura.
    for i in sel:
        S[i] *= paso((actual[i, 2] - 1.48) / 0.07)
    mueve = np.linalg.norm(S, axis=1)
    print("vertices que se mueven > 1 mm:", int((mueve > 0.001).sum()), " maximo", round(float(mueve.max()) * 1000, 1), "mm")
    for i in sel:
        clave.data[i].co = Vector(actual[i] + S[i])
    clave.value = 0.0
    bpy.data.objects.remove(obj)
    if salida:
        bpy.ops.wm.save_as_mainfile(filepath=salida)
        print("guardado", salida)


main()
