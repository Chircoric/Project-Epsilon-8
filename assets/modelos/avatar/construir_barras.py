# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# construir_barras.py - Las formas que mueven las barras del editor: musculo, grasa, profundidad,
# torso, cadera, piernas y la forma de la columna.
#
#   blender --background avatar.blend --python construir_barras.py
#   blender --background avatar.blend --python construir_base.py     (despues, para la ropa interior)
#
# Cada barra tiene dos formas, "<barra>_mas" y "<barra>_menos" (musculo, grasa y pecho, ademas,
# una por genero: "_f" y "_m"). El juego las mezcla (AvatarMesh.cpp). Salen de las deformaciones del
# sistema de MPFB (CC0, ver LICENCIAS.md), salvo las de la columna, que se calculan aqui. Necesita la
# extension MPFB. Se puede repetir: rehace solo estas formas y no toca las demas ni lo esculpido.
#
# Todo lo que sale de aqui va censurado (censura.py). La primera vez, ademas, pasa el cuerpo de edad
# 0,45 a 0,5 de MPFB (por debajo de 0,5 la mezcla lleva parte de la forma infantil, y los tripulantes
# son siempre adultos) y censura las formas que ya habia.

import os
import sys

import addon_utils
import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from censura import alisado, coords, poner  # noqa: E402

addon_utils.enable("bl_ext.blender_org.mpfb", default_set=True)
from bl_ext.blender_org.mpfb.services.humanservice import HumanService  # noqa: E402
from bl_ext.blender_org.mpfb.services.targetservice import TargetService  # noqa: E402
import bl_ext.blender_org.mpfb as _mpfb  # noqa: E402

DATOS = os.path.join(os.path.dirname(_mpfb.__file__), "data", "targets")
ALTO = 1.80
NEUTRO = {"gender": 0.5, "age": 0.5, "muscle": 0.5, "weight": 0.5, "proportions": 0.6, "height": 0.5, "cupsize": 0.5, "firmness": 0.5,
          "race": {"asian": 0.33, "caucasian": 0.33, "african": 0.33}}

cuerpo = bpy.data.objects["cuerpo"]
claves = cuerpo.data.shape_keys.key_blocks
antes = set(bpy.data.objects.keys())
indices = []  # que vertices del humano completo son el cuerpo


def humano(cambios=None, objetivos=()):
    """Las posiciones (todas) de un humano de MPFB con esos cambios sobre el neutro."""
    d = {k: (dict(v) if isinstance(v, dict) else v) for k, v in NEUTRO.items()}
    d.update(cambios or {})
    h = HumanService.create_human(mask_helpers=False, detailed_helpers=False, extra_vertex_groups=True, feet_on_ground=True, scale=0.1, macro_detail_dict=d)
    for ruta in objetivos:
        TargetService.load_target(h, os.path.join(DATOS, ruta + ".target.gz"), weight=1.0)
    bpy.context.view_layer.update()
    ev = h.evaluated_get(bpy.context.evaluated_depsgraph_get())
    me = bpy.data.meshes.new_from_object(ev)
    P = np.array([h.matrix_world @ v.co for v in me.vertices], dtype=np.float64)
    bpy.data.meshes.remove(me)
    if not indices:
        g = h.vertex_groups["body"].index
        indices.extend(sorted(v.index for v in h.data.vertices if any(e.group == g and e.weight > 0.5 for e in v.groups)))
    datos = h.data
    bpy.data.objects.remove(h, do_unlink=True)
    if datos.users == 0:
        bpy.data.meshes.remove(datos)
    return P


# El mismo encaje que construir_humano.py: 1,80 m y los pies en el suelo, medido sobre el humano
# neutro de entonces (edad 0,45), que es con el que se hizo el cuerpo.
referencia = humano({"age": 0.45})
escala = ALTO / (referencia[:, 2].max() - referencia[:, 2].min())
suelo = referencia[:, 2].min()
altura = referencia[:, 2].max()


def encajar(P):
    """A la altura del neutro (la estatura la pone el juego) y solo los vertices del cuerpo."""
    bajo, alto = P[:, 2].min(), P[:, 2].max()
    k = (altura - suelo) / (alto - bajo)
    Q = P[indices] * k
    Q[:, 2] = (P[indices, 2] - bajo) * k
    return Q * escala


assert len(encajar(referencia)) == len(cuerpo.data.vertices), "la malla de MPFB no coincide con el cuerpo"

def suave(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3 - 2 * t)


# --- Adulto pleno ---------------------------------------------------------------------------------
if not cuerpo.get("adulto"):
    delta = encajar(humano({"age": 0.5})) - encajar(referencia)
    for k in claves:
        poner(k, coords(k) + delta)
    cuerpo["adulto"] = 1
    print("cuerpo pasado a adulto: mayor cambio", round(float(np.linalg.norm(delta, axis=1).max()) * 1000, 1), "mm")

# --- La censura -----------------------------------------------------------------------------------
neutros = {g: encajar(humano({"gender": g})) for g in (0.0, 0.5, 1.0)}
censura = alisado(cuerpo.data, neutros[0.0], neutros[0.5])
if not cuerpo.get("censurado"):
    for k in claves:
        poner(k, censura(coords(k)))
    cuerpo.data.vertices.foreach_set("co", coords(claves["Basis"]).astype(np.float32).ravel())
    cuerpo.data.update()
    cuerpo["censurado"] = 1
    print("formas anteriores censuradas:", len(claves))

base = coords(claves["Basis"])


# --- Que barras hay -------------------------------------------------------------------------------
def lados(ruta):
    """Una deformacion de brazo o pierna, en los dos lados."""
    carpeta, nombre = ruta.split("/")
    return [f"{carpeta}/l-{nombre}", f"{carpeta}/r-{nombre}"]


def musculos(signo):
    t = ["torso/torso-muscle-pectoral", "torso/torso-muscle-dorsi", "torso/torso-vshape", "stomach/stomach-tone"]
    r = [f"{x}-{signo}" for x in t]
    for x in ("arms/upperarm-muscle", "arms/upperarm-shoulder-muscle", "arms/lowerarm-muscle", "legs/upperleg-muscle", "legs/lowerleg-muscle"):
        r += lados(f"{x}-{signo}")
    return r


def par(*rutas):
    """(objetivos de "mas", objetivos de "menos") para deformaciones con -incr y -decr."""
    return [r + "-incr" for r in rutas], [r + "-decr" for r in rutas]


# nombre de la forma -> (cambios macro, objetivos, genero de referencia)
FORMAS = {}
for g, s in ((0.0, "f"), (1.0, "m")):
    FORMAS[f"musculo_mas_{s}"] = ({"gender": g, "muscle": 1.0}, musculos("incr"), g)
    FORMAS[f"musculo_menos_{s}"] = ({"gender": g, "muscle": 0.0}, [], g)
    FORMAS[f"grasa_mas_{s}"] = ({"gender": g, "weight": 1.0}, [], g)
    FORMAS[f"grasa_menos_{s}"] = ({"gender": g, "weight": 0.0}, [], g)
FORMAS["pecho_mas_f"] = ({"gender": 0.0, "cupsize": 1.0}, [], 0.0)
FORMAS["pecho_menos_f"] = ({"gender": 0.0, "cupsize": 0.0}, [], 0.0)
FORMAS["pecho_mas_m"] = ({"gender": 1.0}, ["torso/torso-muscle-pectoral-incr"], 1.0)
FORMAS["pecho_menos_m"] = ({"gender": 1.0}, ["torso/torso-muscle-pectoral-decr"], 1.0)

BARRAS = {
    "profundidad": par("torso/torso-scale-depth", "hip/hip-scale-depth"),
    "hombros": par("torso/measure-shoulder-dist"),
    "espalda": par("torso/torso-vshape", "torso/torso-muscle-dorsi"),
    "brazos": (["arms/measure-upperarm-circ-incr"] + lados("arms/lowerarm-scale-depth-incr") + lados("arms/lowerarm-scale-horiz-incr"),
               ["arms/measure-upperarm-circ-decr"] + lados("arms/lowerarm-scale-depth-decr") + lados("arms/lowerarm-scale-horiz-decr")),
    "cuello": par("neck/measure-neck-circ"),
    "cintura": par("torso/measure-waist-circ"),
    "abdomen": (["stomach/stomach-tone-decr"], ["stomach/stomach-tone-incr"]),  # mas = mas tripa
    "cadera": par("torso/measure-hips-circ", "hip/hip-scale-horiz"),
    "gluteos": par("buttocks/buttocks-volume"),
    "piernas": par("legs/upperlegs-height", "legs/lowerlegs-height"),
    "muslos": par("legs/measure-thigh-circ"),
    "pantorrillas": par("legs/measure-calf-circ"),
}
for nombre, (mas, menos) in BARRAS.items():
    FORMAS[nombre + "_mas"] = ({}, mas, 0.5)
    FORMAS[nombre + "_menos"] = ({}, menos, 0.5)

deltas = {}
for nombre, (macro, objetivos, g) in FORMAS.items():
    deltas[nombre] = encajar(humano(macro, objetivos)) - neutros[g]

# Cuanto de cada deformacion llega al extremo de su barra. La grasa de MPFB se queda corta; otras se
# pasan. La cara no se escala: ojos y pelo van aparte y han de seguir encajando.
FUERZA = {"grasa_mas_f": 1.8, "grasa_mas_m": 1.7, "pecho_mas_f": 0.8, "cadera_mas": 0.7, "cadera_menos": 0.6,
          "espalda_mas": 0.75, "espalda_menos": 0.7, "profundidad_menos": 0.75, "hombros_mas": 1.25}
bajo_cuello = 1 - suave((base[:, 2] - 1.46) / 0.10)
for nombre, f in FUERZA.items():
    deltas[nombre] = deltas[nombre] * (1 + (f - 1) * bajo_cuello)[:, None]

# Al alargar las piernas y volver a la misma altura, la cabeza se achataria: va entera (se mueve toda
# igual) y es el cuello el que absorbe el cambio. Ojos, pelo y cascos dependen de ello.
alta = base[:, 2] > 1.56
for nombre in ("piernas_mas", "piernas_menos"):
    w = suave((base[:, 2] - 1.46) / 0.10)[:, None]
    deltas[nombre] = deltas[nombre] * (1 - w) + deltas[nombre][alta].mean(axis=0) * w

# --- La columna -----------------------------------------------------------------------------------
def bulto(z, centro, medio):
    """1 en centro, 0 a "medio" metros, con las pendientes suaves."""
    return suave(1.0 - np.abs(z - centro) / medio)


def columna(desplaza, reparto=lambda y, z: 1.0):
    """Mueve el cuerpo hacia delante o hacia atras segun la altura (desplaza(z), en metros; -Y es
    delante). reparto(y, z) deja que una cara se mueva menos que la otra. Los brazos no se doblan: van
    enteros con lo que se mueva el hombro."""
    x, z = np.abs(base[:, 0]), base[:, 2]
    limite = np.interp(z, [0.0, 1.20, 1.32, 1.40], [0.21, 0.19, 0.17, 0.15])  # media anchura del tronco
    brazo = suave((x - limite) / 0.07) * (z > 0.70)
    d = np.zeros_like(base)
    d[:, 1] = desplaza(z) * reparto(base[:, 1], z) * (1 - brazo) + desplaza(np.full_like(z, 1.40)) * brazo
    return d


# Por encima de 1,56 la cabeza va entera: ojos, pelo y cascos la siguen sin deformarse.
CURVAS = {
    # Arqueo de la zona baja: la tripa y los rinones delante, los gluteos atras.
    "lumbar": lambda z: -0.045 * bulto(z, 1.12, 0.24) + 0.022 * bulto(z, 0.92, 0.16),
    # Curva de la zona alta (joroba): la espalda hacia atras y la cabeza un poco adelante.
    "dorsal": lambda z: 0.050 * bulto(z, 1.33, 0.24) - 0.025 * suave((z - 1.40) / 0.16),
    # Cuello adelantado: la cabeza entera avanza.
    "cuello_avance": lambda z: -0.065 * suave((z - 1.40) / 0.16),
}


def espalda_sola(y, z):
    """La joroba es de la espalda: a la altura del pecho, la cara de delante se mueve mucho menos."""
    mitad = np.median(base[(np.abs(base[:, 0]) < 0.05) & (np.abs(base[:, 2] - 1.30) < 0.05), 1])
    frente = 1 - suave((y - mitad + 0.06) / 0.12)
    return 1 - 0.7 * frente * bulto(z, 1.28, 0.24)


for nombre, f in CURVAS.items():
    reparto = espalda_sola if nombre == "dorsal" else (lambda y, z: 1.0)
    deltas[nombre + "_mas"] = columna(f, reparto)
    deltas[nombre + "_menos"] = columna(lambda z, f=f: -0.55 * f(z), reparto)

# --- A las formas del cuerpo ----------------------------------------------------------------------
for nombre, d in deltas.items():
    viejo = claves.get(nombre)
    if viejo:
        cuerpo.shape_key_remove(viejo)
    k = cuerpo.shape_key_add(name=nombre, from_mix=False)
    poner(k, base + censura(d))  # la base ya esta censurada
    k.value = 0.0
claves = cuerpo.data.shape_keys.key_blocks

# Lo que MPFB deje suelto.
for ob in list(bpy.data.objects):
    if ob.name not in antes:
        bpy.data.objects.remove(ob, do_unlink=True)

bpy.ops.wm.save_mainfile()
base = coords(claves["Basis"])
for nombre in deltas:
    m = np.linalg.norm(coords(claves[nombre]) - base, axis=1)
    print("FORMA", nombre, "mayor mm", round(float(m.max()) * 1000, 1), "movidos", int((m > 5e-4).sum()))
print("formas del cuerpo:", len(claves))
