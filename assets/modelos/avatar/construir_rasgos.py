# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# construir_rasgos.py - Las formas de los rasgos de la cara que mueven las barras de la pestana Cara del
# editor: frente, cejas, pomulos, nariz, boca, barbilla y orejas.
#
#   blender --background avatar.blend --python construir_rasgos.py
#   blender --background avatar.blend --python exportar_avatar.py
#
# Cada barra tiene dos formas, "rasgo_<barra>_mas" y "rasgo_<barra>_menos", que salen de las deformaciones
# de MPFB (CC0, ver LICENCIAS.md) sobre el humano neutro. Solo se quedan en la cabeza: lo que MPFB mueva
# por debajo del cuello se descarta. Se puede repetir: rehace solo estas formas.

import os
import sys

import addon_utils
import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from censura import coords, poner  # noqa: E402

addon_utils.enable("bl_ext.blender_org.mpfb", default_set=True)
from bl_ext.blender_org.mpfb.services.humanservice import HumanService  # noqa: E402
from bl_ext.blender_org.mpfb.services.targetservice import TargetService  # noqa: E402
import bl_ext.blender_org.mpfb as _mpfb  # noqa: E402

DATOS = os.path.join(os.path.dirname(_mpfb.__file__), "data", "targets")
ALTO = 1.80
NEUTRO = {"gender": 0.5, "age": 0.5, "muscle": 0.5, "weight": 0.5, "proportions": 0.6, "height": 0.5, "cupsize": 0.5, "firmness": 0.5,
          "race": {"asian": 0.33, "caucasian": 0.33, "african": 0.33}}

cuerpo = bpy.data.objects["cuerpo"]
antes = set(bpy.data.objects.keys())
indices = []


def humano(objetivos=(), pesos=None):
    d = {k: (dict(v) if isinstance(v, dict) else v) for k, v in NEUTRO.items()}
    h = HumanService.create_human(mask_helpers=False, detailed_helpers=False, extra_vertex_groups=True, feet_on_ground=True, scale=0.1, macro_detail_dict=d)
    for i, ruta in enumerate(objetivos):
        TargetService.load_target(h, os.path.join(DATOS, ruta + ".target.gz"), weight=(pesos[i] if pesos else 1.0))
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


neutro = humano()
# Sin reencajar la altura (los rasgos no la cambian): solo los vertices del cuerpo y la misma escala.
escala = ALTO / (neutro[:, 2].max() - neutro[:, 2].min())
assert len(indices) == len(cuerpo.data.vertices), "la malla de MPFB no coincide con el cuerpo"


def suave(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3 - 2 * t)


def dos(ruta):
    carpeta, nombre = ruta.split("/")
    return [f"{carpeta}/l-{nombre}", f"{carpeta}/r-{nombre}"]


# barra -> (objetivos de "mas", objetivos de "menos", fuerza)
RASGOS = {
    "frente_alto": (["forehead/forehead-scale-vert-incr"], ["forehead/forehead-scale-vert-decr"], 0.3),
    "frente_inclinada": (["forehead/forehead-trans-backward"], ["forehead/forehead-trans-forward"], 0.7),
    "sienes": (["forehead/forehead-temple-incr"], ["forehead/forehead-temple-decr"], 0.6),
    "cejas_altura": (["eyebrows/eyebrows-trans-up"], ["eyebrows/eyebrows-trans-down"], 0.8),
    "cejas_angulo": (["eyebrows/eyebrows-angle-up"], ["eyebrows/eyebrows-angle-down"], 0.8),
    "cejas_arco": (["eyebrows/eyebrows-trans-forward"], ["eyebrows/eyebrows-trans-backward"], 0.45),
    "pomulos": (dos("cheek/cheek-bones-incr"), dos("cheek/cheek-bones-decr"), 1.0),
    "mejillas": (dos("cheek/cheek-volume-incr"), dos("cheek/cheek-volume-decr"), 1.0),
    "nariz_ancho": (["nose/nose-scale-horiz-incr"], ["nose/nose-scale-horiz-decr"], 1.0),
    "nariz_largo": (["nose/nose-scale-vert-incr"], ["nose/nose-scale-vert-decr"], 1.0),
    "nariz_puente": (["nose/nose-hump-incr"], ["nose/nose-hump-decr"], 1.0),
    "nariz_punta": (["nose/nose-point-up"], ["nose/nose-point-down"], 0.6),
    "nariz_aletas": (["nose/nose-flaring-incr"], ["nose/nose-flaring-decr"], 1.0),
    "mandibula": (["chin/chin-width-incr"], ["chin/chin-width-decr"], 1.0),
    "barbilla": (["chin/chin-prominent-incr"], ["chin/chin-prominent-decr"], 1.0),
    "barbilla_alto": (["chin/chin-height-incr"], ["chin/chin-height-decr"], 0.6),
    "labios": (["mouth/mouth-upperlip-volume-incr", "mouth/mouth-lowerlip-volume-incr"], ["mouth/mouth-upperlip-volume-decr", "mouth/mouth-lowerlip-volume-decr"], 1.0),
    "boca_ancho": (["mouth/mouth-scale-horiz-incr"], ["mouth/mouth-scale-horiz-decr"], 1.0),
    "orejas_tamano": (dos("ears/ear-scale-incr"), dos("ears/ear-scale-decr"), 1.0),
    "orejas_separadas": (dos("ears/ear-wing-incr"), dos("ears/ear-wing-decr"), 1.0),
    "orejas_punta": (dos("ears/ear-shape-pointed"), dos("ears/ear-shape-round"), 1.0),
}

base = coords(cuerpo.data.shape_keys.key_blocks["Basis"])
cabeza = suave((base[:, 2] - 1.42) / 0.08)[:, None]  # solo la cabeza y lo alto del cuello
N = neutro[indices]
hechas = {}
for barra, (mas, menos, fuerza) in RASGOS.items():
    for lado, objetivos in (("mas", mas), ("menos", menos)):
        d = (humano(objetivos)[indices] - N) * escala * fuerza * cabeza
        hechas[f"rasgo_{barra}_{lado}"] = d

claves = cuerpo.data.shape_keys.key_blocks
for nombre, d in hechas.items():
    viejo = claves.get(nombre)
    if viejo:
        cuerpo.shape_key_remove(viejo)
    k = cuerpo.shape_key_add(name=nombre, from_mix=False)
    poner(k, base + d)
    k.value = 0.0
    claves = cuerpo.data.shape_keys.key_blocks

for ob in list(bpy.data.objects):
    if ob.name not in antes:
        bpy.data.objects.remove(ob, do_unlink=True)

bpy.ops.wm.save_mainfile()
for nombre, d in hechas.items():
    m = np.linalg.norm(d, axis=1)
    print("FORMA", nombre, "mayor mm", round(float(m.max()) * 1000, 1), "movidos", int((m > 5e-4).sum()))
