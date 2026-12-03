# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# construir_pelo.py - Pone en avatar.blend diez peinados del sistema de MakeHuman, publicados como
# CC0 (ver LICENCIAS.md), y deja sus texturas en gris para que el juego las tina del color elegido.
#
#   blender --background avatar.blend --python construir_pelo.py
#
# Va despues de construir_base.py y antes de exportar_avatar.py. Necesita la extension MPFB, que trae
# los peinados en su carpeta de datos. Se puede repetir: sustituye las piezas que ya estuvieran.
#
# Cada peinado viene atado a la malla hm08 (su .mhclo): cada vertice es una mezcla de tres vertices
# de la malla, de la piel o de las ayudas, mas un desplazamiento. Con el humano neutro queda puesto en
# nuestro cuerpo; despues cada forma del cuerpo se le pasa desde la piel que tiene mas cerca, para que
# siga a las barras, a la cara y al craneo de cada raza. Ademas lleva la forma "bajo_sombrero", que
# aplasta la coronilla contra la cabeza para que no asome por la gorra ni por el sombrero de ala.

import os
import sys

import addon_utils
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

addon_utils.enable("bl_ext.blender_org.mpfb", default_set=True)
from bl_ext.blender_org.mpfb.services.humanservice import HumanService  # noqa: E402

AQUI = os.path.dirname(os.path.abspath(bpy.data.filepath or __file__))
IMAGENES = os.path.normpath(os.path.join(AQUI, "..", "..", "..", "game", "assets", "modelos", "pelo"))
DATOS = bpy.utils.extension_path_user("bl_ext.blender_org.mpfb", path="data/hair")

# Nuestra pieza y el peinado de MakeHuman del que sale.
PEINADOS = {
    "pelo_corto": "short01",
    "pelo_melena": "bob01",
    "pelo_coleta": "ponytail01",
    "pelo_largo": "long01",
    "pelo_trenzas": "braid01",
    "pelo_revuelto": "short02",
    "pelo_flequillo": "short03",
    "pelo_atras": "short04",
    "pelo_recto": "bob02",
    "pelo_afro": "afro01",
}

ALTO = 1.80
NEUTRO = {"gender": 0.5, "age": 0.5, "muscle": 0.5, "weight": 0.5, "proportions": 0.6, "height": 0.5, "cupsize": 0.5, "firmness": 0.5,
          "race": {"asian": 0.33, "caucasian": 0.33, "african": 0.33}}
# Formas que no se le pasan al pelo: las que ya no se usan, y las orejas recogidas, que lo hundirian.
SIN_FORMA = {"esbelta", "robusta", "atletica", "corpulenta", "orejas_ocultas"}
VECINOS = 24
LADO = 1024  # lado de las texturas, en pixeles


def humano(edad):
    """Las posiciones (todas, ayudas incluidas) del humano neutro de MPFB con esa edad."""
    d = dict(NEUTRO, age=edad)
    h = HumanService.create_human(mask_helpers=False, detailed_helpers=False, extra_vertex_groups=True, feet_on_ground=True, scale=0.1, macro_detail_dict=d)
    bpy.context.view_layer.update()
    ev = h.evaluated_get(bpy.context.evaluated_depsgraph_get())
    me = bpy.data.meshes.new_from_object(ev)
    P = np.array([h.matrix_world @ v.co for v in me.vertices], dtype=np.float64)
    bpy.data.meshes.remove(me)
    datos = h.data
    bpy.data.objects.remove(h, do_unlink=True)
    if datos.users == 0:
        bpy.data.meshes.remove(datos)
    return P


def leer_mhclo(ruta):
    """Las escalas por eje de MakeHuman y una atadura (tres vertices, tres pesos, desplazamiento) por
    vertice del peinado."""
    escalas, ataduras, dentro = {}, [], False
    with open(ruta, encoding="utf-8") as f:
        for linea in f:
            p = linea.split()
            if not p or p[0].startswith("#"):
                continue
            if p[0] in ("x_scale", "y_scale", "z_scale"):
                escalas[p[0][0]] = (int(p[1]), int(p[2]), float(p[3]))
            elif p[0] == "verts":
                dentro = True
            elif dentro and p[0].isdigit():
                if len(p) == 1:
                    ataduras.append(((int(p[0]),) * 3, (1.0, 0.0, 0.0), (0.0, 0.0, 0.0)))
                else:
                    ataduras.append((tuple(int(v) for v in p[:3]), tuple(float(v) for v in p[3:6]), tuple(float(v) for v in p[6:9])))
            elif dentro and p[0] == "delete_verts":
                break
    return escalas, ataduras


def leer_obj(ruta):
    uv, caras = [], []
    n = 0
    with open(ruta, encoding="utf-8") as f:
        for linea in f:
            p = linea.split()
            if not p:
                continue
            if p[0] == "v":
                n += 1
            elif p[0] == "vt":
                uv.append((float(p[1]), float(p[2])))
            elif p[0] == "f":
                caras.append([(int(c.split("/")[0]) - 1, int(c.split("/")[1]) - 1) for c in p[1:]])
    return n, uv, caras


def imagen_del_material(carpeta):
    for nombre in os.listdir(carpeta):
        if nombre.endswith(".mhmat"):
            with open(os.path.join(carpeta, nombre), encoding="utf-8") as f:
                for linea in f:
                    p = linea.split()
                    if p and p[0] == "diffuseTexture":
                        return os.path.join(carpeta, p[1])
    raise RuntimeError("sin textura en " + carpeta)


def textura(origen, destino):
    """La imagen del peinado, reducida, en gris claro (el color lo pone el juego) y con la opacidad
    algo subida, para que las puntas no desaparezcan al verlas de lejos."""
    img = bpy.data.images.load(origen)
    w, h = img.size
    a = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(a)
    bpy.data.images.remove(img)
    a = a.reshape(h, w, 4)
    f = max(1, w // LADO)
    if f > 1:
        # Media por bloques en la que cada pixel pesa lo que tiene de opaco.
        b = a[: h // f * f, : w // f * f].reshape(h // f, f, w // f, f, 4)
        alfa = b[..., 3:].mean(axis=(1, 3))
        color = (b[..., :3] * b[..., 3:]).sum(axis=(1, 3)) / np.maximum(b[..., 3:].sum(axis=(1, 3)), 1e-6)
        a = np.concatenate((color, alfa), axis=2).astype(np.float32)
    gris = a[..., :3] @ np.array((0.2126, 0.7152, 0.0722), dtype=np.float32)
    opaco = a[..., 3] > 0.5
    claro = max(float(np.quantile(gris[opaco], 0.95)), 0.02)
    gris = np.clip(gris / claro, 0.0, 1.0) ** 0.8
    # El gris se extiende sobre lo transparente: al reducir la imagen no se cuelan bordes oscuros.
    lleno = a[..., 3] > 0.05
    gris = np.where(lleno, gris, 0.0)
    for _ in range(24):
        suma, cuantos = np.zeros_like(gris), np.zeros_like(gris)
        for eje, paso in ((0, 1), (0, -1), (1, 1), (1, -1)):
            m = np.roll(lleno, paso, axis=eje)
            suma += np.where(m, np.roll(gris, paso, axis=eje), 0.0)
            cuantos += m
        nuevo = ~lleno & (cuantos > 0)
        gris = np.where(nuevo, suma / np.maximum(cuantos, 1), gris)
        lleno |= nuevo
    gris = np.where(lleno, gris, float(gris[opaco].mean()))
    sale = np.empty_like(a)
    sale[..., :3] = gris[..., None]
    sale[..., 3] = np.clip(a[..., 3] * 1.25, 0.0, 1.0)
    out = bpy.data.images.new("_pelo", a.shape[1], a.shape[0], alpha=True)
    out.pixels.foreach_set(sale.ravel())
    out.filepath_raw = destino
    out.file_format = "PNG"
    out.save()
    bpy.data.images.remove(out)
    return float(opaco.mean())


cuerpo = bpy.data.objects["cuerpo"]
claves = cuerpo.data.shape_keys.key_blocks


def coords(clave):
    a = np.empty(len(clave.data) * 3, dtype=np.float32)
    clave.data.foreach_get("co", a)
    return a.reshape(-1, 3).astype(np.float64)


# --- El humano neutro entero, encajado como el cuerpo (construir_barras.py) -----------------------
referencia = humano(0.45)
escala = ALTO / (referencia[:, 2].max() - referencia[:, 2].min())
suelo, altura = referencia[:, 2].min(), referencia[:, 2].max()
P = humano(0.5)
bajo, alto = P[:, 2].min(), P[:, 2].max()
Q = P * ((altura - suelo) / (alto - bajo))
Q[:, 2] -= bajo * ((altura - suelo) / (alto - bajo))
Q *= escala

base = coords(claves[0])
cabeza = base[:, 2] > 0.875 * ALTO
error = np.linalg.norm(Q[: len(base)][cabeza] - base[cabeza], axis=1)
print(f"cabeza del humano contra la del cuerpo: separacion media {error.mean() * 1000:.2f} mm, mayor {error.max() * 1000:.2f} mm")
assert error.mean() < 0.002, "la malla de MPFB no coincide con la cabeza del cuerpo"

arbol = KDTree(len(base))
for i, p in enumerate(base):
    arbol.insert(p, i)
arbol.balance()
piel = BVHTree.FromPolygons([tuple(p) for p in base], [list(p.vertices) for p in cuerpo.data.polygons])
caras_piel = [list(p.vertices) for p in cuerpo.data.polygons]
# Cada forma: cuanto mueve la piel y la piel ya movida, para no dejar pelo por debajo.
formas = []
for clave in claves[1:]:
    if clave.name not in SIN_FORMA:
        movida = coords(clave)
        formas.append((clave.name, movida - base, BVHTree.FromPolygons([tuple(p) for p in movida], caras_piel)))


def sobre(arbol_piel, punto):
    """Cuanto queda un punto por fuera de la piel (negativo, por dentro), la normal alli y la distancia."""
    cerca, normal, _, distancia = arbol_piel.find_nearest(tuple(punto))
    return (punto[0] - cerca.x) * normal.x + (punto[1] - cerca.y) * normal.y + (punto[2] - cerca.z) * normal.z, normal, distancia

os.makedirs(IMAGENES, exist_ok=True)
coleccion = bpy.data.collections.get("equipo") or bpy.context.scene.collection
for pieza, origen in PEINADOS.items():
    carpeta = os.path.join(DATOS, origen)
    escalas, ataduras = leer_mhclo(os.path.join(carpeta, origen + ".mhclo"))
    n, uv, caras = leer_obj(os.path.join(carpeta, origen + ".obj"))
    assert len(ataduras) == n, f"{origen}: {len(ataduras)} ataduras para {n} vertices"
    # MakeHuman: x ancho, y alto, z fondo hacia delante. Blender: (x, -z, y). La escala de cada eje
    # pasa el desplazamiento, en sus unidades, a metros del cuerpo.
    k = {}
    for eje, blender in (("x", 0), ("y", 2), ("z", 1)):
        a, b, divisor = escalas[eje]
        k[eje] = abs(Q[a, blender] - Q[b, blender]) / divisor
    indices = np.array([a[0] for a in ataduras])
    pesos = np.array([a[1] for a in ataduras])
    mueve = np.array([a[2] for a in ataduras])
    verts = (Q[indices] * pesos[..., None]).sum(axis=1)
    verts += np.stack((mueve[:, 0] * k["x"], -mueve[:, 2] * k["z"], mueve[:, 1] * k["y"]), axis=1)

    viejo = bpy.data.objects.get(pieza)
    if viejo:
        datos = viejo.data
        bpy.data.objects.remove(viejo, do_unlink=True)
        if datos.users == 0:
            bpy.data.meshes.remove(datos)
    me = bpy.data.meshes.new(pieza)
    me.from_pydata([tuple(v) for v in verts], [], [[v for v, _ in c] for c in caras])
    capa = me.uv_layers.new(name="UVMap")
    for poligono, cara in zip(me.polygons, caras):
        poligono.use_smooth = True
        for lazo, (_, t) in zip(poligono.loop_indices, cara):
            capa.data[lazo].uv = uv[t]
    if "equipo" in bpy.data.materials:
        me.materials.append(bpy.data.materials["equipo"])
    ob = bpy.data.objects.new(pieza, me)
    coleccion.objects.link(ob)
    ob["textura"] = f"pelo/{pieza}.png"
    ob["origen"] = origen

    cerca = [arbol.find_n(v, VECINOS) for v in verts]
    cuales = np.array([[i for _, i, _ in c] for c in cerca])
    # Lo pegado a la piel sigue a la que toca; lo que cuelga lejos, a un trozo amplio.
    cuanto = 1.0 / (np.array([[d for _, _, d in c] for c in cerca]) + 0.004) ** 4
    cuanto /= cuanto.sum(axis=1, keepdims=True)
    ob.shape_key_add(name="Basis")
    puestas = 0
    antes = [sobre(piel, v) for v in verts]
    # Los pegados a la cabeza que van por fuera: cada forma los deja al menos igual de fuera (de 2,5 a 5 mm).
    # Tambien se mira el centro de cada cara: en las grandes la piel asoma entre los vertices.
    pegados = [(i, min(max(s, 0.0025), 0.005)) for i, (s, _, d) in enumerate(antes) if d < 0.03 and s > -0.002]
    junto = {i for i, _ in pegados}
    planos = []
    for cara in caras:
        vs = [v for v, _ in cara]
        if all(v in junto for v in vs):
            s = sobre(piel, verts[vs].mean(axis=0))[0]
            if s > -0.001:
                planos.append((vs, min(max(s, 0.002), 0.004)))
    for nombre, delta, movida in formas:
        sigue = (delta[cuales] * cuanto[..., None]).sum(axis=1)
        mueve = np.linalg.norm(sigue, axis=1)
        for i, meta in pegados:
            if mueve[i] > 5e-4:
                s, normal, distancia = sobre(movida, verts[i] + sigue[i])
                if s < meta and distancia < 0.04:
                    sigue[i] += np.array(normal) * (meta - s)
        for vs, meta in planos:
            if mueve[vs].max() > 5e-4:
                s, normal, distancia = sobre(movida, (verts[vs] + sigue[vs]).mean(axis=0))
                if s < meta and distancia < 0.04:
                    sigue[vs] += np.array(normal) * (meta - s)
        if np.linalg.norm(sigue, axis=1).max() < 0.001:
            continue  # menos de un milimetro: no se ve y ocupa
        clave = ob.shape_key_add(name=nombre, from_mix=False)
        clave.data.foreach_set("co", (verts + sigue).astype(np.float32).ravel())
        clave.value = 0.0
        puestas += 1

    # La coronilla aplastada bajo la gorra: de 1,70 a 1,735 m va entrando, y mas arriba queda a 2 mm.
    aplasta = np.zeros_like(verts)
    for i, v in enumerate(verts):
        peso = min(max((v[2] - 1.700) / 0.035, 0.0), 1.0)
        if peso > 0:
            cerca_piel, normal, _, _ = piel.find_nearest(tuple(v))
            if sobre(piel, v)[0] > 0.002:
                aplasta[i] = (np.array(cerca_piel) + np.array(normal) * 0.002 - v) * peso
    clave = ob.shape_key_add(name="bajo_sombrero", from_mix=False)
    clave.data.foreach_set("co", (verts + aplasta).astype(np.float32).ravel())
    clave.value = 0.0

    # Cuanto pelo queda bajo la piel (lo que mas se hunde se veria como una calva).
    hundidos = sum(1 for s, _, distancia in antes if distancia > 0.003 and s < 0)
    cubierto = textura(imagen_del_material(carpeta), os.path.join(IMAGENES, pieza + ".png"))
    triangulos = sum(len(c) - 2 for c in caras)
    ayudas = int((indices >= len(base)).any(axis=1).sum())
    print(f"PELO {pieza:14s} {origen:11s} {n:5d} v {triangulos:5d} t  {puestas:2d} formas  atados a ayudas {ayudas:4d}  "
          f"bajo la piel {hundidos:4d}  alto {verts[:, 2].min():.3f}-{verts[:, 2].max():.3f} m  imagen opaca {cubierto:.0%}")

sys.stdout.flush()
bpy.ops.wm.save_mainfile()
print("Peinados puestos en", bpy.data.filepath)
