# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# construir_humano.py - Cambia el maniqui de avatar.blend por un humano realista de MakeHuman (MPFB).
#
#   blender --background avatar.blend --python construir_humano.py
#
# Necesita la extension MPFB instalada (extensions.blender.org). Usa solo la malla base hm08 y sus
# deformaciones del sistema, publicadas como CC0 (ver LICENCIAS.md); ni sus texturas ni sus pesos.
#
# Hace un humano neutro, de 1,80 m, y hornea en el una forma por cada genero aparente, complexion y
# cara: el juego las mezcla (AvatarMesh.cpp). Despues recoloca las piezas del maniqui (orejas, colas,
# pelo, cascos, armaduras...) sobre el cuerpo nuevo, midiendo su cabeza, su tronco y su espalda.

import os

import addon_utils
import bpy
from mathutils import Matrix, Vector

addon_utils.enable("bl_ext.blender_org.mpfb", default_set=True)
from bl_ext.blender_org.mpfb.services.humanservice import HumanService  # noqa: E402
from bl_ext.blender_org.mpfb.services.targetservice import TargetService  # noqa: E402

ALTO = 1.80
import bl_ext.blender_org.mpfb as _mpfb  # noqa: E402

DATOS = os.path.join(os.path.dirname(_mpfb.__file__), "data", "targets")

NEUTRO = {"gender": 0.5, "age": 0.5, "muscle": 0.5, "weight": 0.5, "proportions": 0.6, "height": 0.5, "cupsize": 0.5, "firmness": 0.5,
          "race": {"asian": 0.33, "caucasian": 0.33, "african": 0.33}}
# Forma del juego: cambios sobre el neutro, o una deformacion de cabeza.
FORMAS = {
    "femenino": {"gender": 0.0},
    "masculino": {"gender": 1.0},
    "esbelta": {"weight": 0.2, "muscle": 0.4},
    "robusta": {"weight": 0.75, "muscle": 0.7},
    "atletica": {"muscle": 1.0, "weight": 0.45},
    "corpulenta": {"weight": 1.0, "muscle": 0.35},
    "redonda": "head/head-round",
    "alargada": "head/head-oval",
    "angulosa": "head/head-diamond",
    "cuadrada": "head/head-square",
    "corazon": "head/head-invertedtriangular",
}


def humano(cambios=None, objetivo=None):
    d = {k: (dict(v) if isinstance(v, dict) else v) for k, v in NEUTRO.items()}
    d.update(cambios or {})
    h = HumanService.create_human(mask_helpers=False, detailed_helpers=False, extra_vertex_groups=True, feet_on_ground=True, scale=0.1, macro_detail_dict=d)
    if objetivo:
        TargetService.load_target(h, os.path.join(DATOS, objetivo + ".target.gz"), weight=1.0)
    bpy.context.view_layer.update()
    ev = h.evaluated_get(bpy.context.evaluated_depsgraph_get())
    me = bpy.data.meshes.new_from_object(ev)
    coords = [h.matrix_world @ v.co for v in me.vertices]
    bpy.data.meshes.remove(me)
    return h, coords


def borrar(ob):
    datos = ob.data if ob.type == "MESH" else None
    bpy.data.objects.remove(ob, do_unlink=True)
    if datos and datos.users == 0:
        bpy.data.meshes.remove(datos)


# --- Lo de antes: medidas del maniqui para recolocar las piezas ---------------------------------
CABEZA0 = (Vector((0, -0.01, 1.64)), Vector((0.11, 0.11, 0.1265)))  # centro y radios del maniqui
TRONCO0 = (0.84, 1.47)   # cadera y hombros del maniqui (z)
ANCHO0 = 0.17            # media anchura de su pecho
COLA0 = Vector((0, 0.12, 0.92))
RODILLA0 = 0.50

viejos = [bpy.data.objects.get(n) for n in ("cuerpo", "cabeza", "orejas_humana", "esqueleto")]
col_base = bpy.data.collections.get("base")

# --- El humano neutro y sus formas horneadas ----------------------------------------------------
base, coords0 = humano()
escala = ALTO / (max(c.z for c in coords0) - min(c.z for c in coords0))
suelo = min(c.z for c in coords0)
cuerpo_vg = base.vertex_groups["body"].index
dentro = [v.index for v in base.data.vertices if any(g.group == cuerpo_vg and g.weight > 0.5 for g in v.groups)]


def ajustar(c):
    return Vector((c.x * escala, c.y * escala, (c.z - suelo) * escala))


formas = {}
for nombre, que in FORMAS.items():
    h, cs = humano(que if isinstance(que, dict) else None, que if isinstance(que, str) else None)
    # Misma altura que el neutro: la altura la pone el juego aparte, y lo que va en la cabeza no flota.
    bajo, alto_f = min(c.z for c in cs), max(c.z for c in cs)
    k = (max(c.z for c in coords0) - suelo) / (alto_f - bajo)
    formas[nombre] = [ajustar(Vector((c.x * k, c.y * k, suelo + (c.z - bajo) * k))) for c in cs]
    borrar(h)

# Una malla limpia solo con el cuerpo: sin ayudas, sin los modificadores ni formas de MPFB.
neutro = [ajustar(c) for c in coords0]
for k in list(base.data.shape_keys.key_blocks)[::-1] if base.data.shape_keys else []:
    base.shape_key_remove(k)
for m in list(base.modifiers):
    base.modifiers.remove(m)
base.matrix_world = Matrix.Identity(4)
for v in base.data.vertices:
    v.co = neutro[v.index]
import bmesh  # noqa: E402

bm = bmesh.new()
bm.from_mesh(base.data)
bm.verts.ensure_lookup_table()
sobra = set(range(len(bm.verts))) - set(dentro)
# Antes de borrar, guardar que vertice viejo es cada nuevo para copiar las formas.
orden = sorted(dentro)
bmesh.ops.delete(bm, geom=[bm.verts[i] for i in sobra], context="VERTS")
bm.to_mesh(base.data)
bm.free()
# El maniqui fuera antes de poner nombre: si no, el nuevo se llamaria cuerpo.001.
for ob in viejos:
    if ob:
        borrar(ob)
viejos = []
base.name = "cuerpo"
base.data.name = "cuerpo"
base.shape_key_add(name="Basis")
for nombre, cs in formas.items():
    k = base.shape_key_add(name=nombre)
    for nuevo, viejo in enumerate(orden):
        k.data[nuevo].co = cs[viejo]
for p in base.data.polygons:
    p.use_smooth = True
base.vertex_groups.clear()
if not base.data.materials:
    base.data.materials.append(bpy.data.materials.get("piel"))
else:
    base.data.materials[0] = bpy.data.materials.get("piel")
for c in list(base.users_collection):
    c.objects.unlink(base)
col_base.objects.link(base)
for ob in viejos:
    if ob:
        borrar(ob)
# Lo que MPFB deja suelto (su esqueleto o ayudas, si hay).
for ob in list(bpy.data.objects):
    if ob.name.startswith("Human") or (ob.type == "EMPTY" and not ob.users_collection):
        borrar(ob)

# --- Medidas del cuerpo nuevo -------------------------------------------------------------------
P = [v.co.copy() for v in base.data.vertices]
cab = [p for p in P if p.z > 0.875 * ALTO]
lo = Vector((min(p.x for p in cab), min(p.y for p in cab), min(p.z for p in cab)))
hi = Vector((max(p.x for p in cab), max(p.y for p in cab), max(p.z for p in cab)))
centro1 = (lo + hi) / 2
radios1 = (hi - lo) / 2
# El hocico y la nariz alargan la caja por delante: la cabeza se toma algo mas corta en Y.
radios1.y *= 0.92
centro1.y += radios1.y * 0.06
tronco = [p for p in P if 0.55 * ALTO < p.z < 0.78 * ALTO and abs(p.x) < 0.16]
ancho1 = max(abs(p.x) for p in [q for q in P if 0.68 * ALTO < q.z < 0.74 * ALTO and abs(q.x) < 0.24])
fondo1 = sum(p.y for p in tronco) / len(tronco)
cadera1 = 0.47 * ALTO
hombros1 = 0.815 * ALTO
espalda = max(p.y for p in P if abs(p.x) < 0.05 and abs(p.z - 0.53 * ALTO) < 0.03)
COLA1 = Vector((0, espalda, 0.53 * ALTO))
rodilla1 = 0.28 * ALTO
print("cabeza", centro1, radios1, "ancho", ancho1, "espalda", espalda)

# Zonas del cuerpo para el exportador (alturas en m).
base["zona_cabeza"] = 0.875 * ALTO
base["zona_cuello"] = 0.835 * ALTO
base["zona_cinturon"] = (0.53 * ALTO, 0.575 * ALTO)
base["zona_piernas"] = 0.55 * ALTO
base["zona_botas"] = 0.075 * ALTO
base["zona_brazo_x"] = ancho1 * 0.86
base["zona_munecas_z"] = 0.51 * ALTO


# --- Recolocar las piezas -----------------------------------------------------------------------
def de_cabeza(p):
    c0, r0 = CABEZA0
    return Vector((centro1.x + (p.x - c0.x) * radios1.x / r0.x, centro1.y + (p.y - c0.y) * radios1.y / r0.y, centro1.z + (p.z - c0.z) * radios1.z / r0.z))


def de_tronco(p):
    t = (p.z - TRONCO0[0]) / (TRONCO0[1] - TRONCO0[0])
    k = ancho1 / ANCHO0
    return Vector((p.x * k, fondo1 + p.y * k, cadera1 + t * (hombros1 - cadera1)))


def de_cola(p):
    return COLA1 + (p - COLA0) * (ALTO / 1.80)


def de_piernas(p):
    return Vector((p.x * ancho1 / ANCHO0, p.y, p.z * rodilla1 / RODILLA0))


CABEZA = ("ojos", "casco", "visor", "aro_casco", "cresta_casco", "pelo_", "sombrero_", "orejas_", "aletas_", "cresta_aviar", "cuernas_", "cuernos_", "hocico_", "pico_", "rasgo_")
for ob in list(bpy.data.objects):
    if ob.type != "MESH" or ob.name == "cuerpo":
        continue
    # Las piezas estaban atadas al esqueleto viejo: fuera el modificador, y a coordenadas del mundo.
    for m in list(ob.modifiers):
        if m.type == "ARMATURE":
            ob.modifiers.remove(m)
    mw = ob.matrix_world.copy()
    ob.parent = None
    ob.data.transform(mw)
    ob.matrix_world = Matrix.Identity(4)
    n = ob.name
    if n.startswith("cola_"):
        f = de_cola
    elif n.startswith(CABEZA):
        f = de_cabeza
    elif n.startswith(("armadura_", "mochila", "tanques", "ropa_")):
        f = de_tronco
    else:
        continue
    for v in ob.data.vertices:
        v.co = f(v.co)
    # Las rodilleras de asalto y las botas del vacio van con las piernas, no con el tronco.
    if n in ("armadura_asalto", "armadura_vacio", "armadura_exo"):
        pass

bpy.ops.wm.save_mainfile()
print("Humano MPFB en", bpy.data.filepath, "vertices", len(base.data.vertices), "formas", [k.name for k in base.data.shape_keys.key_blocks])
