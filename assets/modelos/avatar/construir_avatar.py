# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# construir_avatar.py - Crea avatar.blend: la base modular del tripulante.
#
#   blender --background --factory-startup --python construir_avatar.py
#
# Hace un cuerpo humano neutro (1,80 m, de pie en el origen, mirando a -Y, Z arriba) con un
# esqueleto comun y piezas sueltas que se cambian: cabeza, orejas y colas de cada raza, hocico,
# pico y cuernas. El genero aparente y la complexion son deformaciones (shape keys) del cuerpo,
# y la forma de la cara, de la cabeza. Es un punto de partida para pulir a mano: despues se edita
# avatar.blend y este script ya no se vuelve a ejecutar (lo machacaria).

import math
import os

import bpy
from mathutils import Vector

AQUI = os.path.dirname(os.path.abspath(__file__))
SALIDA = os.path.join(AQUI, "avatar.blend")

bpy.ops.wm.read_factory_settings(use_empty=True)
escena = bpy.context.scene
escena.name = "Avatar"
escena.unit_settings.system = "METRIC"
escena.unit_settings.scale_length = 1.0


def coleccion(nombre, padre=None):
    c = bpy.data.collections.new(nombre)
    (padre or escena.collection).children.link(c)
    return c


def material(nombre, color, rugosidad=0.6):
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    bsdf = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Roughness"].default_value = rugosidad
    m.diffuse_color = (*color, 1.0)
    return m


MAT_PIEL = material("piel", (0.80, 0.56, 0.42))
MAT_PELAJE = material("pelaje", (0.55, 0.32, 0.14), 0.85)
MAT_INTERIOR = material("oreja_interior", (0.85, 0.55, 0.55))
MAT_CUERNO = material("cuerno", (0.45, 0.33, 0.22), 0.5)
MAT_PICO = material("pico", (0.90, 0.60, 0.15), 0.4)


def simetrico(puntos):
    """Duplica en -X los puntos con X > 0 que lleven sufijo _L."""
    salida = dict(puntos)
    for nombre, (pos, r) in puntos.items():
        if nombre.endswith("_L"):
            salida[nombre[:-2] + "_R"] = ((-pos[0], pos[1], pos[2]), r)
    return salida


def malla_piel(nombre, puntos, aristas, raiz, col, mat, sub=2):
    """Malla por modificador de piel (Skin): una cadena de puntos con su radio, ya aplicada."""
    nombres = list(puntos)
    me = bpy.data.meshes.new(nombre)
    me.from_pydata([puntos[n][0] for n in nombres], [(nombres.index(a), nombres.index(b)) for a, b in aristas], [])
    ob = bpy.data.objects.new(nombre, me)
    col.objects.link(ob)
    skin = ob.modifiers.new("piel", "SKIN")
    skin.use_smooth_shade = True
    for i, n in enumerate(nombres):
        r = puntos[n][1]
        rx, ry = (r, r) if not isinstance(r, tuple) else r
        me.skin_vertices[0].data[i].radius = (rx, ry)
        me.skin_vertices[0].data[i].use_root = n == raiz
    ob.modifiers.new("suave", "SUBSURF").levels = sub
    bpy.context.view_layer.objects.active = ob
    for m in list(ob.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)
    ob.data.materials.append(mat)
    for p in ob.data.polygons:
        p.use_smooth = True
    return ob


raiz = coleccion("avatar")
c_base = coleccion("base", raiz)
c_cabezas = coleccion("cabeza", raiz)
c_orejas = coleccion("orejas", raiz)
c_colas = coleccion("colas", raiz)
c_rostro = coleccion("rostro", raiz)

# --- Cuerpo neutro, en pose A ---------------------------------------------------------------
P = simetrico({
    "pelvis": ((0, 0, 0.95), (0.15, 0.11)),
    "vientre": ((0, 0, 1.10), (0.135, 0.10)),
    "pecho": ((0, 0, 1.30), (0.165, 0.11)),
    "hombros": ((0, 0, 1.43), (0.12, 0.09)),
    "cuello": ((0, 0, 1.52), 0.055),
    "cadera_L": ((0.10, 0, 0.90), 0.085),
    "rodilla_L": ((0.105, -0.01, 0.50), 0.06),
    "tobillo_L": ((0.11, 0.0, 0.08), 0.045),
    "pie_L": ((0.115, -0.15, 0.035), (0.045, 0.03)),
    "hombro_L": ((0.20, 0, 1.42), 0.058),
    "codo_L": ((0.31, 0.01, 1.16), 0.045),
    "muneca_L": ((0.40, -0.01, 0.93), 0.035),
    "mano_L": ((0.44, -0.02, 0.84), (0.035, 0.018)),
})
A = [("pelvis", "vientre"), ("vientre", "pecho"), ("pecho", "hombros"), ("hombros", "cuello")]
for s in ("L", "R"):
    A += [("pelvis", f"cadera_{s}"), (f"cadera_{s}", f"rodilla_{s}"), (f"rodilla_{s}", f"tobillo_{s}"), (f"tobillo_{s}", f"pie_{s}"),
          ("hombros", f"hombro_{s}"), (f"hombro_{s}", f"codo_{s}"), (f"codo_{s}", f"muneca_{s}"), (f"muneca_{s}", f"mano_{s}")]
cuerpo = malla_piel("cuerpo", P, A, "pelvis", c_base, MAT_PIEL)


def zona(z0, z1, z):
    """1 dentro de [z0, z1], cayendo suave a 0 en 6 cm a cada lado."""
    if z < z0 - 0.06 or z > z1 + 0.06:
        return 0.0
    if z < z0:
        return (z - z0 + 0.06) / 0.06
    if z > z1:
        return (z1 + 0.06 - z) / 0.06
    return 1.0


def forma(ob, nombre, f):
    if not ob.data.shape_keys:
        ob.shape_key_add(name="Basis")
    k = ob.shape_key_add(name=nombre)
    for i, v in enumerate(ob.data.vertices):
        k.data[i].co = f(v.co.copy())
    return k


def es_tronco(co):
    return abs(co.x) < 0.19 and 0.80 < co.z < 1.50


def femenino(co):
    if es_tronco(co):
        co.x *= 1 + 0.12 * zona(0.84, 0.98, co.z) - 0.10 * zona(1.06, 1.16, co.z) - 0.08 * zona(1.38, 1.46, co.z)
        if co.y < 0:
            co.y *= 1 + 0.35 * zona(1.24, 1.32, co.z) * max(0.0, 1 - abs(abs(co.x) - 0.08) / 0.08)
    elif abs(co.x) > 0.19 and co.z > 0.8:  # brazos algo mas finos y mas cerca del cuerpo
        co.x *= 0.96
    return co


def masculino(co):
    if es_tronco(co):
        co.x *= 1 + 0.10 * zona(1.30, 1.46, co.z) - 0.05 * zona(0.86, 0.98, co.z)
        co.y *= 1 + 0.06 * zona(1.22, 1.38, co.z)
    elif abs(co.x) > 0.19 and co.z > 0.8:
        co.x *= 1.05
    return co


def escala_ancho(factor):
    def f(co):
        if co.z < 1.55:
            co.x *= factor
            co.y *= factor
        return co
    return f


def corpulenta(co):
    if es_tronco(co):
        co.x *= 1 + 0.22 * zona(0.92, 1.25, co.z)
        if co.y < 0:
            co.y *= 1 + 0.6 * zona(0.95, 1.20, co.z)
    elif co.z < 1.55:
        co.x *= 1.08
        co.y *= 1.12
    return co


def atletica(co):
    if es_tronco(co):
        co.x *= 1 + 0.08 * zona(1.30, 1.46, co.z) - 0.06 * zona(1.0, 1.12, co.z)
    elif co.z < 1.55:  # brazos y piernas con mas musculo: hacia fuera de su eje
        eje_x = math.copysign(0.10 if co.z < 0.9 else (0.20 + (1.42 - co.z) * 0.45), co.x)
        co.x = eje_x + (co.x - eje_x) * 1.15
        co.y *= 1.15
    return co


forma(cuerpo, "femenino", femenino)
forma(cuerpo, "masculino", masculino)
forma(cuerpo, "esbelta", escala_ancho(0.88))
forma(cuerpo, "robusta", escala_ancho(1.18))
forma(cuerpo, "atletica", atletica)
forma(cuerpo, "corpulenta", corpulenta)

# --- Cabeza con formas de cara ----------------------------------------------------------------
CABEZA = Vector((0, -0.01, 1.64))
bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=20, radius=0.11, location=CABEZA)
cabeza = bpy.context.active_object
cabeza.name = "cabeza"
for v in cabeza.data.vertices:
    v.co.z *= 1.15
    if v.co.z < 0:  # la mandibula, algo mas estrecha
        v.co.x *= 1 + v.co.z * 1.2
        v.co.y *= 1 + v.co.z * 0.6
for c in cabeza.users_collection:
    c.objects.unlink(cabeza)
c_cabezas.objects.link(cabeza)
cabeza.data.materials.append(MAT_PIEL)
for p in cabeza.data.polygons:
    p.use_smooth = True


def cara(nombre, f):
    forma(cabeza, nombre, lambda co: f(co))


cara("redonda", lambda co: Vector((co.x * 1.12, co.y * 1.05, co.z * 0.95)))
cara("alargada", lambda co: Vector((co.x * 0.92, co.y, co.z * 1.12)))
cara("angulosa", lambda co: Vector((co.x * (1.08 if co.z < -0.02 else 1.0), co.y * (1.06 if co.z < -0.04 else 1.0), co.z)))
cara("cuadrada", lambda co: Vector((math.copysign(min(abs(co.x) * 1.25, 0.11), co.x) if abs(co.z) < 0.09 else co.x, co.y, co.z)))
cara("corazon", lambda co: Vector((co.x * (1.10 if co.z > 0.02 else 0.85), co.y, co.z)))

# --- Piezas de raza: orejas, colas, hocico, pico, cuernas --------------------------------------


def cono(nombre, base, punta, r, col, mat, aplanar=0.45):
    """Una oreja: cono de base base, punta en punta, aplanado de delante a atras."""
    pts = {"b": (base, (r, r * aplanar)), "m": (tuple((b * 0.45 + p * 0.55) for b, p in zip(base, punta)), (r * 0.7, r * 0.7 * aplanar)), "p": (punta, 0.004)}
    return malla_piel(nombre, pts, [("b", "m"), ("m", "p")], "b", col, mat, sub=1)


def par(nombre, base, punta, r, col, mat, aplanar=0.45):
    izq = cono(nombre + "_L", base, punta, r, col, mat, aplanar)
    der = cono(nombre + "_R", (-base[0], base[1], base[2]), (-punta[0], punta[1], punta[2]), r, col, mat, aplanar)
    bpy.ops.object.select_all(action="DESELECT")
    izq.select_set(True)
    der.select_set(True)
    bpy.context.view_layer.objects.active = izq
    bpy.ops.object.join()
    izq.name = nombre
    return izq


par("orejas_humana", (0.112, 0.0, 1.64), (0.122, 0.02, 1.66), 0.028, c_orejas, MAT_PIEL, 0.35)
par("orejas_felina", (0.07, 0.0, 1.74), (0.10, 0.0, 1.86), 0.040, c_orejas, MAT_PELAJE)
par("orejas_lupina", (0.065, 0.0, 1.74), (0.085, 0.0, 1.91), 0.038, c_orejas, MAT_PELAJE)
par("orejas_vulpina", (0.07, 0.0, 1.73), (0.12, 0.0, 1.94), 0.050, c_orejas, MAT_PELAJE)
par("orejas_leporida", (0.05, 0.0, 1.75), (0.07, 0.03, 2.02), 0.032, c_orejas, MAT_PELAJE, 0.35)
par("aletas_sauria", (0.10, 0.02, 1.66), (0.19, 0.04, 1.68), 0.035, c_orejas, MAT_PELAJE, 0.25)
par("cuernos_pequenos", (0.045, -0.06, 1.74), (0.06, -0.04, 1.82), 0.018, c_orejas, MAT_CUERNO, 1.0)

# Cresta aviar: tres plumas.
plumas = [cono(f"pluma_{i}", (i * 0.03, 0.01, 1.74), (i * 0.05, 0.05, 1.90), 0.018, c_orejas, MAT_PELAJE, 0.3) for i in (-1, 0, 1)]
bpy.ops.object.select_all(action="DESELECT")
for o in plumas:
    o.select_set(True)
bpy.context.view_layer.objects.active = plumas[0]
bpy.ops.object.join()
plumas[0].name = "cresta_aviar"

# Cuernas de ciervo: un tronco y dos puntas por lado.
cuernas = {}
for sd, s in ((1, "L"), (-1, "R")):
    cuernas.update({
        f"base_{s}": ((sd * 0.05, 0.0, 1.73), 0.014), f"t1_{s}": ((sd * 0.10, 0.02, 1.85), 0.011),
        f"t2_{s}": ((sd * 0.13, 0.04, 1.98), 0.007), f"p1_{s}": ((sd * 0.18, -0.01, 1.89), 0.006), f"p2_{s}": ((sd * 0.08, 0.0, 1.99), 0.006),
    })
aristas_cuernas = []
for s in ("L", "R"):
    aristas_cuernas += [(f"base_{s}", f"t1_{s}"), (f"t1_{s}", f"t2_{s}"), (f"t1_{s}", f"p1_{s}"), (f"t2_{s}", f"p2_{s}")]
# Dos cadenas sueltas: el modificador necesita una raiz por trozo, se hacen por separado y se unen.
izq = malla_piel("cuernas_L", {k: v for k, v in cuernas.items() if k.endswith("_L")}, [a for a in aristas_cuernas if a[0].endswith("_L")], "base_L", c_orejas, MAT_CUERNO, 1)
der = malla_piel("cuernas_R", {k: v for k, v in cuernas.items() if k.endswith("_R")}, [a for a in aristas_cuernas if a[0].endswith("_R")], "base_R", c_orejas, MAT_CUERNO, 1)
bpy.ops.object.select_all(action="DESELECT")
izq.select_set(True)
der.select_set(True)
bpy.context.view_layer.objects.active = izq
bpy.ops.object.join()
izq.name = "cuernas_cervida"


def cola(nombre, puntos, mat=MAT_PELAJE):
    nombres = list(puntos)
    return malla_piel(nombre, puntos, list(zip(nombres, nombres[1:])), nombres[0], c_colas, mat)


cola("cola_felina", {"a": ((0, 0.12, 0.92), 0.028), "b": ((0, 0.30, 0.80), 0.026), "c": ((0.05, 0.48, 0.90), 0.024), "d": ((0.08, 0.55, 1.15), 0.02), "e": ((0.05, 0.50, 1.30), 0.012)})
cola("cola_lupina", {"a": ((0, 0.12, 0.92), 0.04), "b": ((0, 0.28, 0.80), 0.07), "c": ((0.02, 0.38, 0.58), 0.065), "d": ((0.03, 0.40, 0.42), 0.02)})
cola("cola_vulpina", {"a": ((0, 0.12, 0.92), 0.045), "b": ((0, 0.32, 0.85), 0.10), "c": ((0.04, 0.48, 0.62), 0.11), "d": ((0.06, 0.50, 0.40), 0.025)})
cola("cola_leporida", {"a": ((0, 0.12, 0.90), 0.05), "b": ((0, 0.17, 0.90), 0.045)})
cola("cola_sauria", {"a": ((0, 0.10, 0.92), 0.11), "b": ((0, 0.35, 0.65), 0.08), "c": ((0, 0.60, 0.30), 0.05), "d": ((0, 0.85, 0.06), 0.01)})
cola("cola_cervida", {"a": ((0, 0.12, 0.92), 0.04), "b": ((0, 0.18, 0.86), 0.03)})
plumas_cola = [cono(f"pc_{i}", (i * 0.03, 0.12, 0.92), (i * 0.12, 0.30, 0.55), 0.035, c_colas, MAT_PELAJE, 0.2) for i in (-2, -1, 0, 1, 2)]
bpy.ops.object.select_all(action="DESELECT")
for o in plumas_cola:
    o.select_set(True)
bpy.context.view_layer.objects.active = plumas_cola[0]
bpy.ops.object.join()
plumas_cola[0].name = "cola_aviar"

malla_piel("hocico_canido", {"a": ((0, -0.08, 1.60), (0.05, 0.04)), "b": ((0, -0.15, 1.585), (0.035, 0.028))}, [("a", "b")], "a", c_rostro, MAT_PELAJE)
malla_piel("hocico_saurio", {"a": ((0, -0.08, 1.60), (0.06, 0.04)), "b": ((0, -0.17, 1.58), (0.04, 0.025))}, [("a", "b")], "a", c_rostro, MAT_PELAJE)
cono("pico_aviar", (0, -0.095, 1.61), (0, -0.17, 1.585), 0.03, c_rostro, MAT_PICO, 0.7)

# --- Equipo: ojos, cascos, espalda, pelo, sombreros, armaduras y prendas --------------------------
# Cada pieza es un objeto suelto con nombre fijo: el juego las busca por nombre (AvatarMesh.cpp).
c_equipo = coleccion("equipo", raiz)
MAT_EQUIPO = material("equipo", (0.6, 0.6, 0.62), 0.5)


def mover_a(ob, col):
    for c in list(ob.users_collection):
        c.objects.unlink(ob)
    col.objects.link(ob)
    ob.data.materials.append(MAT_EQUIPO)
    for p in ob.data.polygons:
        p.use_smooth = True
    return ob


def esfera(nombre, centro, radios, seg=24, anillos=14):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=anillos, radius=1.0, location=centro)
    ob = bpy.context.active_object
    ob.name = nombre
    ob.scale = radios
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return mover_a(ob, c_equipo)


def caja(nombre, centro, medidas, bisel=0.02):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=centro)
    ob = bpy.context.active_object
    ob.name = nombre
    ob.scale = medidas
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    m = ob.modifiers.new("bisel", "BEVEL")
    m.width, m.segments = bisel, 3
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_apply(modifier=m.name)
    return mover_a(ob, c_equipo)


def cilindro(nombre, centro, r, alto, r2=None, rot=(0, 0, 0), seg=24):
    bpy.ops.mesh.primitive_cone_add(vertices=seg, radius1=r, radius2=r if r2 is None else r2, depth=alto, location=centro, rotation=rot)
    ob = bpy.context.active_object
    ob.name = nombre
    return mover_a(ob, c_equipo)


def aro(nombre, centro, mayor, menor, escala=(1, 1, 1)):
    bpy.ops.mesh.primitive_torus_add(major_radius=mayor, minor_radius=menor, major_segments=32, minor_segments=10, location=centro)
    ob = bpy.context.active_object
    ob.name = nombre
    ob.scale = escala
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return mover_a(ob, c_equipo)


def casquete(nombre, radio, corte, quitar_frente=None, centro=(0, 0.005, 1.665), escala_z=1.0):
    """Media esfera sobre la cabeza: se borra lo que queda por debajo de z = corte (y la cara, si se pide)."""
    import bmesh
    ob = esfera(nombre, centro, (radio, radio * 1.02, radio * 1.05 * escala_z), 32, 18)
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    # Los vertices estan en coordenadas del objeto, con el origen en centro.
    fuera = [v for v in bm.verts if v.co.z + centro[2] < corte or (quitar_frente is not None and v.co.y + centro[1] < -0.06 and v.co.z + centro[2] < quitar_frente)]
    bmesh.ops.delete(bm, geom=fuera, context="VERTS")
    bm.to_mesh(ob.data)
    bm.free()
    return ob


def juntar(nombre, objetos):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objetos:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objetos[0]
    bpy.ops.object.join()
    objetos[0].name = nombre
    return objetos[0]


def cadena(nombre, puntos):
    nombres = list(puntos)
    return mover_a(malla_piel(nombre, puntos, list(zip(nombres, nombres[1:])), nombres[0], c_equipo, MAT_EQUIPO, 1), c_equipo)


# Ojos (el color lo pone el juego).
juntar("ojos", [esfera("ojo_L", (0.042, -0.103, 1.655), (0.016, 0.010, 0.012)), esfera("ojo_R", (-0.042, -0.103, 1.655), (0.016, 0.010, 0.012))])

# Cascos.
esfera("casco_cerrado", (0, -0.005, 1.645), (0.158, 0.162, 0.17), 32, 18)
esfera("visor_cerrado", (0, -0.13, 1.655), (0.115, 0.055, 0.05))
aro("aro_casco", (0, 0, 1.50), 0.12, 0.024)
caja("cresta_casco", (0, 0.02, 1.80), (0.03, 0.28, 0.08), 0.012)
juntar("visor", [aro("visor_aro", (0, 0, 1.66), 0.118, 0.012, (1.0, 1.02, 1.0)), esfera("visor_cristal", (0, -0.112, 1.655), (0.095, 0.022, 0.026))])

# Espalda.
caja("mochila", (0, 0.17, 1.15), (0.34, 0.13, 0.42), 0.035)
juntar("tanques", [cilindro("tanque_L", (0.085, 0.19, 1.15), 0.062, 0.46), cilindro("tanque_R", (-0.085, 0.19, 1.15), 0.062, 0.46),
                   esfera("valvula_L", (0.085, 0.19, 1.40), (0.03, 0.03, 0.03)), esfera("valvula_R", (-0.085, 0.19, 1.40), (0.03, 0.03, 0.03))])

# Peinados.
casquete("pelo_rapado", 0.113, 1.65)
casquete("pelo_corto", 0.12, 1.64)
casquete("pelo_melena", 0.125, 1.55, quitar_frente=1.70)
juntar("pelo_largo", [casquete("pl_a", 0.125, 1.55, quitar_frente=1.70), cadena("pl_b", {"a": ((0, 0.07, 1.64), (0.11, 0.035)), "b": ((0, 0.09, 1.30), (0.10, 0.025))})])
juntar("pelo_coleta", [casquete("pc_a", 0.12, 1.64), cadena("pc_b", {"a": ((0, 0.115, 1.68), 0.035), "b": ((0, 0.17, 1.56), 0.03), "c": ((0, 0.15, 1.38), 0.016)})])
juntar("pelo_cresta", [casquete("pr_a", 0.113, 1.66), cadena("pr_b", {"a": ((0, -0.08, 1.74), (0.012, 0.03)), "b": ((0, 0.0, 1.81), (0.016, 0.05)), "c": ((0, 0.09, 1.74), (0.012, 0.03))})])
juntar("pelo_rastas", [casquete("pd_a", 0.12, 1.62)] + [cadena(f"pd_{i}", {"a": ((0.11 * math.sin(a), 0.11 * math.cos(a), 1.64), 0.014), "b": ((0.13 * math.sin(a), 0.13 * math.cos(a), 1.34), 0.010)})
                                                     for i, a in enumerate([math.radians(d) for d in (-110, -80, -50, -20, 20, 50, 80, 110, 180, 150, -150)])])
juntar("pelo_mono", [casquete("pm_a", 0.12, 1.64), esfera("pm_b", (0, 0.05, 1.79), (0.05, 0.05, 0.045))])
juntar("pelo_trenzas", [casquete("pt_a", 0.12, 1.62), cadena("pt_L", {"a": ((0.11, 0.02, 1.62), 0.026), "b": ((0.13, 0.0, 1.30), 0.016)}),
                        cadena("pt_R", {"a": ((-0.11, 0.02, 1.62), 0.026), "b": ((-0.13, 0.0, 1.30), 0.016)})])

# Sombreros.
juntar("sombrero_gorra", [casquete("sg_a", 0.127, 1.67), cilindro("sg_b", (0, -0.12, 1.69), 0.085, 0.012, rot=(math.radians(-8), 0, 0))])
esfera("sombrero_boina", (0.02, 0.01, 1.755), (0.145, 0.14, 0.04))
juntar("sombrero_ala", [cilindro("sa_a", (0, 0, 1.715), 0.24, 0.014, seg=40), cilindro("sa_b", (0, 0, 1.775), 0.115, 0.11, r2=0.10)])
juntar("sombrero_lana", [casquete("sl_a", 0.13, 1.64, escala_z=1.2), aro("sl_b", (0, 0.005, 1.665), 0.128, 0.018)])
aro("sombrero_panuelo", (0, 0.005, 1.70), 0.118, 0.018)
casquete("sombrero_capucha", 0.165, 1.48, quitar_frente=1.76, centro=(0, 0.02, 1.63))

# Armaduras (el juego las ensancha con la complexion).
caja("armadura_chaleco", (0, 0.0, 1.17), (0.36, 0.25, 0.40), 0.04)
juntar("armadura_asalto", [caja("aa_pecho", (0, -0.005, 1.22), (0.40, 0.28, 0.34), 0.05), esfera("aa_hL", (0.22, 0, 1.42), (0.09, 0.08, 0.06)), esfera("aa_hR", (-0.22, 0, 1.42), (0.09, 0.08, 0.06)),
                            caja("aa_rL", (0.105, -0.05, 0.50), (0.11, 0.05, 0.10), 0.02), caja("aa_rR", (-0.105, -0.05, 0.50), (0.11, 0.05, 0.10), 0.02)])
juntar("armadura_exo", [cadena("ae_pL", {"a": ((0.10, 0.06, 0.12), 0.012), "b": ((0.105, 0.06, 0.50), 0.014), "c": ((0.10, 0.07, 0.88), 0.012)}),
                        cadena("ae_pR", {"a": ((-0.10, 0.06, 0.12), 0.012), "b": ((-0.105, 0.06, 0.50), 0.014), "c": ((-0.10, 0.07, 0.88), 0.012)}),
                        cadena("ae_bL", {"a": ((0.20, 0.05, 1.42), 0.012), "b": ((0.31, 0.06, 1.16), 0.012), "c": ((0.40, 0.04, 0.93), 0.01)}),
                        cadena("ae_bR", {"a": ((-0.20, 0.05, 1.42), 0.012), "b": ((-0.31, 0.06, 1.16), 0.012), "c": ((-0.40, 0.04, 0.93), 0.01)}),
                        cadena("ae_c", {"a": ((0, 0.13, 0.90), 0.02), "b": ((0, 0.14, 1.45), 0.02)})])
juntar("armadura_vacio", [caja("av_t", (0, 0, 1.15), (0.46, 0.32, 0.62), 0.08), caja("av_bL", (0.11, -0.02, 0.09), (0.15, 0.30, 0.18), 0.04), caja("av_bR", (-0.11, -0.02, 0.09), (0.15, 0.30, 0.18), 0.04),
                          esfera("av_mL", (0.42, -0.02, 0.88), (0.06, 0.06, 0.07)), esfera("av_mR", (-0.42, -0.02, 0.88), (0.06, 0.06, 0.07))])
juntar("armadura_alien", [esfera("al_p", (0, -0.01, 1.18), (0.21, 0.15, 0.27), 32, 18), esfera("al_hL", (0.22, 0, 1.43), (0.10, 0.08, 0.05)), esfera("al_hR", (-0.22, 0, 1.43), (0.10, 0.08, 0.05))])
juntar("armadura_alien_brillo", [aro("ab_a", (0, -0.03, 1.24), 0.16, 0.008, (1.0, 0.85, 1.0)), aro("ab_b", (0, -0.03, 1.08), 0.15, 0.008, (1.0, 0.85, 1.0))])

# Prendas que no son solo color.
cilindro("ropa_bata", (0, 0.0, 0.70), 0.20, 0.56, r2=0.235)
for o in [bpy.data.objects["ropa_bata"]]:
    o.scale = (1.0, 0.75, 1.0)
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
aro("ropa_cuello", (0, 0, 1.47), 0.085, 0.03, (1.0, 0.9, 1.0))
juntar("ropa_charreteras", [caja("rc_L", (0.21, 0, 1.445), (0.12, 0.10, 0.025), 0.008), caja("rc_R", (-0.21, 0, 1.445), (0.12, 0.10, 0.025), 0.008)])
juntar("ropa_cinto", [aro("ri_a", (0, 0, 0.86), 0.165, 0.022, (1.0, 0.72, 1.0))] + [caja(f"ri_{i}", (x, -0.12, 0.84), (0.05, 0.03, 0.06), 0.01) for i, x in enumerate((-0.12, -0.04, 0.04, 0.12))])

# Rasgos con forma (los de color, como pecas o cicatrices, necesitaran textura).
juntar("rasgo_bigotes", [cilindro(f"rb_{i}", (sd * 0.09, -0.10, 1.60 - k * 0.012), 0.0015, 0.12, rot=(0, math.radians(90), sd * math.radians(8 * (k - 1))), seg=6) for i, (sd, k) in enumerate([(s, k) for s in (1, -1) for k in range(3)])])
juntar("rasgo_pendientes", [aro("rp_L", (0.12, -0.005, 1.60), 0.012, 0.003), aro("rp_R", (-0.12, -0.005, 1.60), 0.012, 0.003)])
juntar("rasgo_colmillos", [cilindro("rk_L", (0.018, -0.108, 1.565), 0.006, 0.02, r2=0.0, rot=(math.radians(180), 0, 0), seg=8),
                           cilindro("rk_R", (-0.018, -0.108, 1.565), 0.006, 0.02, r2=0.0, rot=(math.radians(180), 0, 0), seg=8)])

for o in c_equipo.objects:
    o.hide_set(True)
    o.hide_render = True

# --- Esqueleto comun --------------------------------------------------------------------------
arm_data = bpy.data.armatures.new("esqueleto")
esqueleto = bpy.data.objects.new("esqueleto", arm_data)
c_base.objects.link(esqueleto)
bpy.context.view_layer.objects.active = esqueleto
bpy.ops.object.mode_set(mode="EDIT")
huesos = {}


def hueso(nombre, cabeza_pos, cola_pos, padre=None, deforma=True):
    b = arm_data.edit_bones.new(nombre)
    b.head, b.tail = Vector(cabeza_pos), Vector(cola_pos)
    b.use_deform = deforma
    if padre:
        b.parent = huesos[padre]
        b.use_connect = (b.head - huesos[padre].tail).length < 1e-4
    huesos[nombre] = b
    return b


def p(n):
    return P[n][0]


hueso("raiz", (0, 0, 0), (0, 0.2, 0), deforma=False)
hueso("pelvis", p("pelvis"), p("vientre"), "raiz")
hueso("columna", p("vientre"), p("pecho"), "pelvis")
hueso("pecho", p("pecho"), p("hombros"), "columna")
hueso("cuello", p("hombros"), (0, 0, 1.55), "pecho")
hueso("cabeza", (0, 0, 1.55), (0, 0, 1.80), "cuello")
for s in ("L", "R"):
    hueso(f"clavicula.{s}", p("hombros"), p(f"hombro_{s}"), "pecho")
    hueso(f"brazo.{s}", p(f"hombro_{s}"), p(f"codo_{s}"), f"clavicula.{s}")
    hueso(f"antebrazo.{s}", p(f"codo_{s}"), p(f"muneca_{s}"), f"brazo.{s}")
    hueso(f"mano.{s}", p(f"muneca_{s}"), p(f"mano_{s}"), f"antebrazo.{s}")
    hueso(f"muslo.{s}", p(f"cadera_{s}"), p(f"rodilla_{s}"), "pelvis")
    hueso(f"pierna.{s}", p(f"rodilla_{s}"), p(f"tobillo_{s}"), f"muslo.{s}")
    hueso(f"pie.{s}", p(f"tobillo_{s}"), p(f"pie_{s}"), f"pierna.{s}")
    sd = 1 if s == "L" else -1
    hueso(f"oreja.{s}", (sd * 0.07, 0, 1.74), (sd * 0.09, 0, 1.88), "cabeza")
# La cola: cuatro huesos, los use la raza que los use.
cola_pts = [(0, 0.12, 0.92), (0, 0.28, 0.82), (0, 0.42, 0.68), (0, 0.52, 0.50), (0, 0.58, 0.30)]
for i in range(4):
    hueso(f"cola.{i + 1}", cola_pts[i], cola_pts[i + 1], "pelvis" if i == 0 else f"cola.{i}")
bpy.ops.object.mode_set(mode="OBJECT")


def atar(ob, grupos=None):
    """Lo pega al esqueleto: con pesos automaticos, o todo a un hueso si grupos es su nombre."""
    ob.parent = esqueleto
    mod = ob.modifiers.new("esqueleto", "ARMATURE")
    mod.object = esqueleto
    if grupos:
        g = ob.vertex_groups.new(name=grupos)
        g.add(list(range(len(ob.data.vertices))), 1.0, "REPLACE")


# El cuerpo: pesos automaticos (se activan con el esqueleto seleccionado el ultimo).
bpy.ops.object.select_all(action="DESELECT")
cuerpo.select_set(True)
esqueleto.select_set(True)
bpy.context.view_layer.objects.active = esqueleto
bpy.ops.object.parent_set(type="ARMATURE_AUTO")

atar(cabeza, "cabeza")
for o in c_orejas.objects:
    atar(o, "cabeza")
for o in c_rostro.objects:
    atar(o, "cabeza")
for o in c_colas.objects:
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    esqueleto.select_set(True)
    bpy.context.view_layer.objects.active = esqueleto
    bpy.ops.object.parent_set(type="ARMATURE_AUTO")

# Solo lo humano a la vista; las piezas de raza, ocultas hasta que se elijan.
for c in (c_orejas, c_colas, c_rostro):
    for o in c.objects:
        if o.name != "orejas_humana":
            o.hide_set(True)
            o.hide_render = True

# Luz y camara para mirarlo.
cam = bpy.data.objects.new("camara", bpy.data.cameras.new("camara"))
escena.collection.objects.link(cam)
cam.location = (2.6, -3.6, 1.35)
cam.rotation_euler = (math.radians(88), 0, math.radians(36))
escena.camera = cam
sol = bpy.data.objects.new("sol", bpy.data.lights.new("sol", "SUN"))
sol.data.energy = 3.0
sol.rotation_euler = (math.radians(50), math.radians(10), math.radians(30))
escena.collection.objects.link(sol)

bpy.ops.wm.save_as_mainfile(filepath=SALIDA)
print("Guardado", SALIDA)
for o in bpy.data.objects:
    if o.type == "MESH":
        print(f"  {o.name:22s} {len(o.data.vertices):6d} vertices  formas: {[k.name for k in o.data.shape_keys.key_blocks] if o.data.shape_keys else '-'}")
