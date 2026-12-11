# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# UV unica y sin solapes ("atlas") para pintar la cobertura de una raza: el cuerpo, la cola y las orejas comparten
# el mismo cuadrado 0..1, de modo que cuatro mapas (y el pincel del jugador) cubren a la criatura entera.
# La UV de caja del pelaje (uv_pelaje.py) no sirve para pintar: se repite y se solapa. Esa capa se deja como esta.
#
#   blender --background pelaje_trabajo.blend --python uv_unico.py -- felino [carpeta_de_informes]
#
# Pasos: proyeccion por angulo (smart project) -> misma densidad de texel en todas las islas -> cabeza y
# orejas con mas densidad (DENSIDAD_CABEZA) -> empaquetado conjunto -> comprobacion (solapes, aprovechamiento,
# densidad y deformacion por zona) y un dibujo de la UV con una isla por color.
import math
import os
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from cobertura_comun import CAPA, RES, argumentos, escribir_uv, guardar_png, leer_uv, objetos, triangulos, vertices_mundo  # noqa: E402

ANGULO = float(os.environ.get("EPS_ANGULO", "80"))             # grados: cuanto puede curvarse una isla antes de cortarla
DENSIDAD_CABEZA = 1.5      # veces mas texels por metro en la cabeza y las orejas (la cara se ve de cerca)
MARGEN = 4.0 / RES         # separacion entre islas: 4 px (la dilatacion del horneado cabe)
ZONA_CABEZA = 1.53         # m: de aqui para arriba, cabeza (el mismo valor que construir_cuerpo_raza.py)
BRAZO_X = 0.205            # m: de aqui hacia fuera, brazos
VUELTAS_SUAVE = int(os.environ.get("EPS_SUAVE", "25"))  # pasadas de suavizado de la copia que decide los cortes


def etiquetar_islas(me, uv):
    """Un numero de isla por lazo. Dos lazos son de la misma isla si comparten cara, o vertice y coordenada."""
    n = len(me.loops)
    ini = np.empty(len(me.polygons), dtype=np.int64)
    tot = np.empty(len(me.polygons), dtype=np.int64)
    me.polygons.foreach_get("loop_start", ini)
    me.polygons.foreach_get("loop_total", tot)
    a, b = [], []
    for k in range(int(tot.max())):  # lazo k y k+1 de cada cara que tenga al menos k+2 lazos
        m = tot > k + 1
        a.append(ini[m] + k)
        b.append(ini[m] + k + 1)
    vi = np.empty(n, dtype=np.int64)
    me.loops.foreach_get("vertex_index", vi)
    clave = np.lexsort((np.round(uv[:, 1] * 1e5).astype(np.int64), np.round(uv[:, 0] * 1e5).astype(np.int64), vi))
    mismo = (vi[clave[1:]] == vi[clave[:-1]]) & (np.round(uv[clave[1:]] * 1e5) == np.round(uv[clave[:-1]] * 1e5)).all(axis=1)
    a.append(clave[:-1][mismo])
    b.append(clave[1:][mismo])
    a, b = np.concatenate(a), np.concatenate(b)
    etiqueta = np.arange(n)
    while True:  # componentes conexas por propagacion del minimo y salto de puntero
        m = np.minimum(etiqueta[a], etiqueta[b])
        antes = etiqueta.copy()
        np.minimum.at(etiqueta, a, m)
        np.minimum.at(etiqueta, b, m)
        etiqueta = etiqueta[etiqueta]
        if (etiqueta == antes).all():
            break
    _, etiqueta = np.unique(etiqueta, return_inverse=True)
    return etiqueta


def copia_suave(ob, vueltas=VUELTAS_SUAVE):
    """Copia del objeto con la malla suavizada (Taubin: no encoge): los cortes se deciden sobre ella, no sobre el
    relieve fino de Tripo, que parte la UV en jirones. La topologia es la misma: la UV vale para el original."""
    me = ob.data.copy()
    t = ob.copy()
    t.data = me
    t.name = "_suave_" + ob.name
    bpy.context.scene.collection.objects.link(t)
    P = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", P)
    P = P.reshape(-1, 3).astype(np.float64)
    e = np.empty(len(me.edges) * 2, dtype=np.int64)
    me.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    a, b = np.concatenate([e[:, 0], e[:, 1]]), np.concatenate([e[:, 1], e[:, 0]])
    grado = np.maximum(np.bincount(a, minlength=len(P)), 1).astype(np.float64)[:, None]
    for _ in range(vueltas):
        for k in (0.5, -0.53):
            s = np.zeros_like(P)
            np.add.at(s, a, P[b])
            P = P + (s / grado - P) * k
    me.vertices.foreach_set("co", P.astype(np.float32).ravel())
    me.update()
    return t


def modo_edicion(objs, hacer):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.mode_set(mode="EDIT")
    try:
        bpy.ops.mesh.select_all(action="SELECT")
        hacer()
    finally:
        bpy.ops.object.mode_set(mode="OBJECT")


def proyectar():
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(ANGULO), island_margin=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()


def empaquetar():
    bpy.ops.uv.select_all(action="SELECT")
    intentos = [dict(rotate=True, rotate_method="AXIS_ALIGNED", scale=True, margin_method="FRACTION", margin=MARGEN, shape_method="CONCAVE"),
                dict(rotate=True, scale=True, margin=MARGEN),
                dict(scale=True, margin=MARGEN)]
    for kw in intentos:
        try:
            bpy.ops.uv.pack_islands(**kw)
            print("EMPAQUETADO con", kw)
            return
        except TypeError as e:
            print("EMPAQUETADO sin", sorted(kw), str(e)[:200])
    raise SystemExit("No se pudo empaquetar")


def cabeza_y_orejas(objs):
    """Escala las islas de la cabeza y las orejas respecto a su centro (antes de empaquetar)."""
    for ob in objs:
        me = ob.data
        uv = leer_uv(me)
        isla = etiquetar_islas(me, uv)
        n_isla = isla.max() + 1
        if ob.name.startswith("orejas_"):
            es_cabeza = np.ones(n_isla, dtype=bool)
        elif ob.name.startswith("cuerpo_"):
            vi = np.empty(len(me.loops), dtype=np.int64)
            me.loops.foreach_get("vertex_index", vi)
            z = vertices_mundo(ob)[vi, 2]
            es_cabeza = np.bincount(isla, weights=z, minlength=n_isla) / np.maximum(np.bincount(isla, minlength=n_isla), 1) >= ZONA_CABEZA
        else:
            continue
        cuenta = np.maximum(np.bincount(isla, minlength=n_isla), 1)
        centro = np.stack([np.bincount(isla, weights=uv[:, k], minlength=n_isla) / cuenta for k in (0, 1)], axis=1)
        f = np.where(es_cabeza, DENSIDAD_CABEZA, 1.0)[isla][:, None]
        escribir_uv(me, centro[isla] + (uv - centro[isla]) * f)
        print("DENSIDAD", ob.name, int(es_cabeza.sum()), "islas de", n_isla, "x", DENSIDAD_CABEZA)


def zona(ob, centro):
    if ob.name.startswith("cola_"):
        return "cola"
    if ob.name.startswith("orejas_"):
        return "orejas"
    z, x = centro[:, 2], np.abs(centro[:, 0])
    return np.where(z >= ZONA_CABEZA, "cabeza", np.where(x > BRAZO_X, "brazos", np.where(z < 0.99, "piernas", "torso")))


def rasterizar(uv_tris, ids, res):
    """Rellena una imagen con el numero de isla de cada texel y cuenta los texels disputados por dos islas."""
    img = np.full((res, res), -1, dtype=np.int32)
    disputa = 0
    for t in range(len(ids)):
        p = uv_tris[t] * res
        x0, x1 = max(int(np.floor(p[:, 0].min())), 0), min(int(np.ceil(p[:, 0].max())), res - 1)
        y0, y1 = max(int(np.floor(p[:, 1].min())), 0), min(int(np.ceil(p[:, 1].max())), res - 1)
        if x1 < x0 or y1 < y0:
            continue
        d = (p[1, 1] - p[2, 1]) * (p[0, 0] - p[2, 0]) + (p[2, 0] - p[1, 0]) * (p[0, 1] - p[2, 1])
        if abs(d) < 1e-12:
            continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        a = ((p[1, 1] - p[2, 1]) * (xs - p[2, 0]) + (p[2, 0] - p[1, 0]) * (ys - p[2, 1])) / d
        b = ((p[2, 1] - p[0, 1]) * (xs - p[2, 0]) + (p[0, 0] - p[2, 0]) * (ys - p[2, 1])) / d
        dentro = (a >= 0) & (b >= 0) & (a + b <= 1)
        sub = img[y0:y1 + 1, x0:x1 + 1]
        disputa += int((dentro & (sub >= 0) & (sub != ids[t])).sum())
        sub[dentro & (sub < 0)] = ids[t]
    return img, disputa


def comprobar(objs, carpeta, raza):
    todos_uv, todos_ids, base = [], [], 0
    filas = {}
    for ob in objs:
        me = ob.data
        uv = leer_uv(me)
        isla = etiquetar_islas(me, uv) + base
        base = int(isla.max()) + 1
        v, l = triangulos(ob)
        P = vertices_mundo(ob)[v]                      # (T, 3, 3)
        U = uv[l]                                      # (T, 3, 2)
        todos_uv.append(U)
        todos_ids.append(isla[l[:, 0]])
        e1, e2 = P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]
        a3 = 0.5 * np.linalg.norm(np.cross(e1, e2), axis=1)
        d1, d2 = U[:, 1] - U[:, 0], U[:, 2] - U[:, 0]
        a_uv = 0.5 * (d1[:, 0] * d2[:, 1] - d2[:, 0] * d1[:, 1])
        ok = a3 > 1e-12
        # Jacobiana entre la cara en 3D (en su plano) y en la UV: los valores singulares dan la deformacion.
        l1 = np.maximum(np.linalg.norm(e1, axis=1), 1e-12)
        x2 = (e2 * e1).sum(axis=1) / l1
        y2 = np.maximum(2.0 * a3 / l1, 1e-12)
        inv = np.zeros((len(l1), 2, 2))
        inv[:, 0, 0], inv[:, 0, 1], inv[:, 1, 1] = 1.0 / l1, -x2 / (l1 * y2), 1.0 / y2
        J = np.einsum("tij,tjk->tik", np.stack([np.stack([d1[:, 0], d2[:, 0]], axis=1), np.stack([d1[:, 1], d2[:, 1]], axis=1)], axis=1), inv)
        s1 = (J ** 2).sum(axis=(1, 2))
        s2 = np.sqrt((J[:, 0, 0] ** 2 + J[:, 0, 1] ** 2 - J[:, 1, 0] ** 2 - J[:, 1, 1] ** 2) ** 2 + 4 * (J[:, 0, 0] * J[:, 1, 0] + J[:, 0, 1] * J[:, 1, 1]) ** 2)
        smax, smin = np.sqrt((s1 + s2) / 2), np.sqrt(np.maximum((s1 - s2) / 2, 0))
        deform = smax / np.maximum(smin, 1e-9)
        densidad = np.sqrt(np.abs(a_uv) / np.maximum(a3, 1e-12)) * RES   # texels por metro
        centro = P.mean(axis=1)
        zn = zona(ob, centro)
        voltea = np.sign(a_uv) != np.sign(np.median(a_uv[ok]))
        for z in np.unique(zn):
            m = (zn == z) & ok
            f = filas.setdefault(z, dict(n=0, dens=[], deform=[], volteadas=0))
            f["n"] += int(m.sum())
            f["dens"].append(densidad[m])
            f["deform"].append(deform[m])
            f["volteadas"] += int((voltea & m).sum())
    U = np.concatenate(todos_uv)
    ids = np.concatenate(todos_ids)
    fuera = int(((U < -1e-6) | (U > 1 + 1e-6)).any(axis=(1, 2)).sum())
    img, disputa = rasterizar(U, ids, RES)
    cubierto = float((img >= 0).mean())
    print("COMPROBACION", raza, "triangulos", len(ids), "islas", base, "fuera de 0..1:", fuera)
    print("COMPROBACION aprovechamiento %.1f %%, texels disputados entre islas: %d (%.4f %%)" % (cubierto * 100, disputa, disputa / max(1, (img >= 0).sum()) * 100))
    print("COMPROBACION %-8s %8s %9s %9s %9s %11s %9s" % ("zona", "caras", "px/m med", "p5", "p95", "deform>2 %", "volteadas"))
    for z, f in sorted(filas.items()):
        d, q = np.concatenate(f["dens"]), np.concatenate(f["deform"])
        print("COMPROBACION %-8s %8d %9.0f %9.0f %9.0f %11.1f %9d" % (z, f["n"], np.median(d), np.percentile(d, 5), np.percentile(d, 95), (q > 2).mean() * 100, f["volteadas"]))
    # Dibujo: una isla por color; lo vacio, gris oscuro.
    rng = np.random.default_rng(7)
    paleta = np.concatenate([rng.uniform(0.25, 1.0, (base, 3)), np.ones((base, 1))], axis=1)
    dibujo = np.where((img >= 0)[..., None], paleta[np.maximum(img, 0)], np.array([0.12, 0.12, 0.12, 1.0]))
    os.makedirs(carpeta, exist_ok=True)
    guardar_png(os.path.join(carpeta, raza + "_atlas_islas.png"), dibujo)
    return dict(disputa=disputa, fuera=fuera, cubierto=cubierto)


def main():
    a = argumentos()
    if not a:
        raise SystemExit("Uso: -- <raza> [carpeta_de_informes]")
    raza = a[0]
    carpeta = os.path.abspath(a[1]) if len(a) > 1 else os.path.join(os.path.dirname(bpy.data.filepath), raza)
    objs = objetos(raza)
    for ob in objs:
        me = ob.data
        if CAPA in me.uv_layers:
            me.uv_layers.remove(me.uv_layers[CAPA])  # repetible: se rehace entera
        me.uv_layers.new(name=CAPA)
        me.uv_layers.active = me.uv_layers[CAPA]
    suaves = [copia_suave(o) for o in objs]
    for t in suaves:
        t.data.uv_layers.new(name=CAPA)
        t.data.uv_layers.active = t.data.uv_layers[CAPA]
    modo_edicion(suaves, proyectar)
    for o, t in zip(objs, suaves):
        escribir_uv(o.data, leer_uv(t.data))
        malla = t.data
        bpy.data.objects.remove(t, do_unlink=True)
        bpy.data.meshes.remove(malla)
    cabeza_y_orejas(objs)
    modo_edicion(objs, empaquetar)
    comprobar(objs, carpeta, raza)
    bpy.ops.wm.save_mainfile()
    print("UV_UNICA hecha en", bpy.data.filepath)


main()
