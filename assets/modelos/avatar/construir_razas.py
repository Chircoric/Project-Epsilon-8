# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# construir_razas.py - Los rasgos de cada raza sobre el humano de MPFB de avatar.blend.
#
#   blender --background avatar.blend --python construir_razas.py
#
# Va despues de construir_humano.py. Lo que cambia la cara es una forma del propio cuerpo, para que
# se funda con la piel: los hocicos (felino, canido, saurio, cervido, leporido) y "orejas_ocultas",
# que recoge las orejas humanas hacia su raiz cuando la raza lleva otras. Lo que sale de la cabeza o
# de la espalda es una pieza aparte, medida sobre el cuerpo: orejas de animal, colas, cuernas, cresta
# de plumas y pico.

import math
import os

import addon_utils
import bmesh
import bpy
from mathutils import Matrix, Vector

addon_utils.enable("bl_ext.blender_org.mpfb", default_set=True)
from bl_ext.blender_org.mpfb.services.humanservice import HumanService  # noqa: E402

cuerpo = bpy.data.objects["cuerpo"]
me = cuerpo.data
P = [v.co.copy() for v in me.vertices]
ALTO = max(p.z for p in P)

# --- Que vertices son orejas: se sacan de un humano nuevo de MPFB (misma malla, mismo orden) ------
h = HumanService.create_human(mask_helpers=False, detailed_helpers=False, extra_vertex_groups=True, feet_on_ground=True, scale=0.1)
gi = {g.name: g.index for g in h.vertex_groups}
dentro = sorted(v.index for v in h.data.vertices if any(g.group == gi["body"] and g.weight > 0.5 for g in v.groups))
nuevo = {viejo: i for i, viejo in enumerate(dentro)}
orejas = [nuevo[v.index] for v in h.data.vertices if v.index in nuevo and any(g.group == gi["ears"] and g.weight > 0.5 for g in v.groups)]
datos = h.data
bpy.data.objects.remove(h, do_unlink=True)
if datos.users == 0:
    bpy.data.meshes.remove(datos)
for ob in list(bpy.data.objects):
    if ob.name.startswith("Human"):
        bpy.data.objects.remove(ob, do_unlink=True)
print("vertices de oreja:", len(orejas))

# --- Medidas de la cabeza ---------------------------------------------------------------------
cab = [p for p in P if p.z > 0.875 * ALTO]
tope = max(p.z for p in cab)
nariz = min((p for p in cab if abs(p.x) < 0.01), key=lambda p: p.y)  # la punta: lo mas adelantado del centro
craneo_x = max(abs(p.x) for p in cab if tope - 0.08 < p.z < tope - 0.03)  # media anchura del craneo, por encima de las sienes
nuca = max(p.y for p in cab)
centro_y = (nariz.y + nuca) / 2 + 0.01
espalda = max(p.y for p in P if abs(p.x) < 0.04 and abs(p.z - 0.53 * ALTO) < 0.03)
sacro = Vector((0, espalda - 0.01, 0.53 * ALTO))


def superficie(x, y):
    """La altura del cuero cabelludo en (x, y): el vertice mas alto de la cabeza cerca de ahi."""
    cerca = [p.z for p in cab if abs(p.x - x) < 0.012 and abs(p.y - y) < 0.02]
    return max(cerca) if cerca else tope


def sobre_craneo(fx, dy=0.0, hundir=0.012):
    def f(lado):
        x = lado * craneo_x * fx
        return Vector((x, centro_y + dy, superficie(x, centro_y + dy) - hundir))
    return f


# Las cuencas de los ojos: los dos agujeros de la cara (bordes abiertos) a la altura de los ojos.
bm0 = bmesh.new()
bm0.from_mesh(me)
borde = [e for e in bm0.edges if e.is_boundary]
ojos_c = {}
for lado in (1, -1):
    vs = {v.index for e in borde for v in e.verts if v.co.x * lado > 0.01 and nariz.z < v.co.z < nariz.z + 0.08 and v.co.y < nariz.y + 0.09}
    if vs:
        pts = [P[i] for i in vs]
        c = sum(pts, Vector()) / len(pts)
        r = max((q - c).length for q in pts)
        ojos_c[lado] = (c, r)
bm0.free()
if not ojos_c:
    # Sin agujeros (MPFB cierra la cuenca con el parpado): el ojo va donde la cara se hunde, a cada
    # lado de la nariz y un poco por encima.
    for lado in (1, -1):
        zona = [p for p in cab if 0.018 < p.x * lado < 0.05 and nariz.z + 0.015 < p.z < nariz.z + 0.06 and p.y < nariz.y + 0.07]
        frente = {}
        for p in zona:  # la superficie de delante en cada celda de 4 mm
            k = (round(p.x / 0.004), round(p.z / 0.004))
            if k not in frente or p.y < frente[k].y:
                frente[k] = p
        hondo = max(frente.values(), key=lambda p: p.y)  # la celda mas hundida: el centro del ojo
        ojos_c[lado] = (Vector((hondo.x, hondo.y - 0.004, hondo.z)), 0.0125)
print("tope", tope, "nariz", nariz, "craneo_x", craneo_x, "sacro", sacro, "ojos", ojos_c)


def forma(nombre, f):
    k = cuerpo.data.shape_keys.key_blocks.get(nombre) or cuerpo.shape_key_add(name=nombre, from_mix=False)
    for i, p in enumerate(P):
        k.data[i].co = f(i, p.copy())


# Orejas humanas recogidas hacia su raiz (la union con la cabeza): asi no asoman bajo las de animal.
raices = {}
for lado in (-1, 1):
    ids = [i for i in orejas if P[i].x * lado > 0]
    if ids:
        dentro_x = min(abs(P[i].x) for i in ids)
        raiz = [P[i] for i in ids if abs(P[i].x) < dentro_x + 0.006]
        raices[lado] = sum(raiz, Vector()) / len(raiz)
conjunto = set(orejas)


def recoger(i, p):
    if i not in conjunto:
        return p
    r = raices[1 if p.x > 0 else -1]
    return r + (p - r) * 0.12


forma("orejas_ocultas", recoger)


def hocico(largo, ancho=1.0, bajar=0.0, aplanar=0.0):
    """Estira hacia delante toda la parte baja de la cara (nariz, boca y mandibula), mas cuanto mas
    adelante esta cada punto: asi se alarga en hocico en lugar de desplazarse entero."""
    m = Vector((0, nariz.y + 0.03, nariz.z - 0.03))
    atras = nariz.y + 0.10

    def f(i, p):
        if p.z < 0.835 * ALTO:
            return p
        d = math.sqrt((p.x / (0.06 * ancho)) ** 2 + ((p.y - m.y) / 0.09) ** 2 + ((p.z - m.z) / 0.065) ** 2)
        w = max(0.0, 1.0 - d)
        w = w * w * (3 - 2 * w)  # suave en el borde
        delante = max(0.0, min(1.0, (atras - p.y) / (atras - nariz.y)))
        if w <= 0 or delante <= 0:
            return p
        e = w * delante ** 0.8
        q = p.copy()
        q.y -= largo * e
        q.z -= bajar * e
        q.z += (m.z - q.z) * aplanar * e
        q.x *= 1.0 - 0.18 * e * (1.0 / ancho)  # el hocico, algo mas estrecho que la cara
        return q
    return f


forma("hocico_felino", hocico(0.018, 1.0))
forma("hocico_canido", hocico(0.045, 0.9, 0.004))
forma("hocico_saurio", hocico(0.055, 1.1, 0.0, 0.3))
forma("hocico_cervido", hocico(0.035, 0.85, 0.006))
forma("hocico_leporido", hocico(0.015, 1.1))

# --- Piezas: fuera las de antes ---------------------------------------------------------------
VIEJAS = ("orejas_", "aletas_", "cresta_aviar", "cuernas_", "cuernos_", "hocico_", "pico_", "cola_", "pluma_", "pc_")
for ob in list(bpy.data.objects):
    if ob.type == "MESH" and ob.name.startswith(VIEJAS):
        d = ob.data
        bpy.data.objects.remove(ob, do_unlink=True)
        if d.users == 0:
            bpy.data.meshes.remove(d)

col_orejas = bpy.data.collections.get("orejas") or bpy.data.collections.new("orejas")
col_colas = bpy.data.collections.get("colas") or bpy.data.collections.new("colas")
col_rostro = bpy.data.collections.get("rostro") or bpy.data.collections.new("rostro")
mat = {n: bpy.data.materials.get(n) for n in ("pelaje", "cuerno", "pico", "equipo")}


def enlazar(ob, col, m):
    for c in list(ob.users_collection):
        c.objects.unlink(ob)
    col.objects.link(ob)
    ob.data.materials.clear()
    ob.data.materials.append(m)
    for p in ob.data.polygons:
        p.use_smooth = True
    ob.hide_set(True)
    ob.hide_render = True
    return ob


def oreja(nombre, alto, ancho, copa, punta=1.0, grosor=0.006, inclina=12, abre=18, sitio=None, col=col_orejas):
    """Una oreja de animal: una hoja curvada (como una teja) con grosor, la base sobre el craneo."""
    piezas = []
    for lado in (1, -1):
        bm = bmesh.new()
        filas, cols = 10, 8
        vs = []
        for r in range(filas + 1):
            t = r / filas
            w = ancho * (1 - t ** (1.0 / max(punta, 0.2))) * 0.5 + 0.0015
            fila = []
            for c in range(cols + 1):
                s = c / cols * 2 - 1
                x = s * w
                y = copa * (1 - s * s) * (1 - t) * ancho  # la concavidad, que mira hacia delante
                fila.append(bm.verts.new((x, y, t * alto)))
            vs.append(fila)
        for r in range(filas):
            for c in range(cols):
                bm.faces.new((vs[r][c], vs[r][c + 1], vs[r + 1][c + 1], vs[r + 1][c]))
        me2 = bpy.data.meshes.new(f"{nombre}_{lado}")
        bm.to_mesh(me2)
        bm.free()
        ob = bpy.data.objects.new(f"{nombre}_{lado}", me2)
        bpy.context.scene.collection.objects.link(ob)
        sol = ob.modifiers.new("grosor", "SOLIDIFY")
        sol.thickness, sol.offset = grosor, 0
        sub = ob.modifiers.new("suave", "SUBSURF")
        sub.levels = 1
        bpy.context.view_layer.objects.active = ob
        for mm in list(ob.modifiers):
            bpy.ops.object.modifier_apply(modifier=mm.name)
        # Base sobre el craneo, inclinada hacia fuera y algo hacia atras.
        base = sitio(lado) if sitio else sobre_craneo(0.62)(lado)
        rot = Matrix.Rotation(math.radians(lado * abre), 4, "Y") @ Matrix.Rotation(math.radians(inclina), 4, "X") @ Matrix.Rotation(math.radians(lado * 15), 4, "Z")
        ob.data.transform(Matrix.Translation(base) @ rot)
        piezas.append(ob)
    bpy.ops.object.select_all(action="DESELECT")
    for o in piezas:
        o.select_set(True)
    bpy.context.view_layer.objects.active = piezas[0]
    bpy.ops.object.join()
    piezas[0].name = nombre
    piezas[0].data.name = nombre
    return enlazar(piezas[0], col, mat["pelaje"])


oreja("orejas_felina", 0.075, 0.065, 0.35, punta=1.3)
oreja("orejas_lupina", 0.095, 0.055, 0.4, punta=1.6, abre=14, sitio=sobre_craneo(0.74))
oreja("orejas_vulpina", 0.11, 0.065, 0.45, punta=1.4, abre=24, sitio=sobre_craneo(0.8))
oreja("orejas_leporida", 0.20, 0.05, 0.5, punta=0.6, inclina=6, abre=8,
      sitio=sobre_craneo(0.42, 0.005))
oreja("aletas_sauria", 0.06, 0.05, 0.1, punta=1.2, grosor=0.004, inclina=70, abre=75,
      sitio=lambda l: Vector((l * craneo_x * 1.02, centro_y + 0.02, tope - 0.085)))
oreja("orejas_cervida", 0.07, 0.04, 0.4, punta=1.0, inclina=40, abre=70,
      sitio=lambda l: Vector((l * craneo_x * 0.98, centro_y + 0.01, tope - 0.06)))


def piel(nombre, puntos, aristas, raiz, col, m, sub=2):
    nombres = list(puntos)
    me2 = bpy.data.meshes.new(nombre)
    me2.from_pydata([puntos[n][0] for n in nombres], [(nombres.index(a), nombres.index(b)) for a, b in aristas], [])
    ob = bpy.data.objects.new(nombre, me2)
    bpy.context.scene.collection.objects.link(ob)
    sk = ob.modifiers.new("piel", "SKIN")
    for i, n in enumerate(nombres):
        r = puntos[n][1]
        me2.skin_vertices[0].data[i].radius = r if isinstance(r, tuple) else (r, r)
        me2.skin_vertices[0].data[i].use_root = n == raiz
    ob.modifiers.new("suave", "SUBSURF").levels = sub
    bpy.context.view_layer.objects.active = ob
    for mm in list(ob.modifiers):
        bpy.ops.object.modifier_apply(modifier=mm.name)
    return enlazar(ob, col, m)


def cola(nombre, pts, m=None):
    """pts: (desplazamiento desde el sacro, radio). La primera esta metida en el cuerpo."""
    puntos = {f"p{i}": (tuple(sacro + Vector(d)), r) for i, (d, r) in enumerate(pts)}
    ks = list(puntos)
    return piel(nombre, puntos, list(zip(ks, ks[1:])), ks[0], col_colas, m or mat["pelaje"])


cola("cola_felina", [((0, -0.03, 0), 0.022), ((0, 0.10, -0.08), 0.022), ((0.03, 0.26, -0.12), 0.02), ((0.07, 0.40, -0.02), 0.018), ((0.08, 0.44, 0.16), 0.015), ((0.05, 0.40, 0.30), 0.01)])
cola("cola_lupina", [((0, -0.03, 0), 0.03), ((0, 0.10, -0.08), 0.055), ((0.01, 0.22, -0.24), 0.065), ((0.02, 0.28, -0.42), 0.05), ((0.02, 0.29, -0.52), 0.015)])
cola("cola_vulpina", [((0, -0.03, 0), 0.03), ((0, 0.12, -0.06), 0.07), ((0.03, 0.27, -0.20), 0.10), ((0.05, 0.34, -0.40), 0.09), ((0.06, 0.34, -0.55), 0.02)])
cola("cola_leporida", [((0, -0.02, -0.02), 0.04), ((0, 0.05, -0.03), 0.045)])
cola("cola_sauria", [((0, -0.05, 0.02), 0.10), ((0, 0.12, -0.18), 0.085), ((0, 0.32, -0.42), 0.055), ((0, 0.55, -0.62), 0.025), ((0, 0.75, -0.70), 0.006)])
cola("cola_cervida", [((0, -0.02, 0), 0.035), ((0, 0.06, -0.05), 0.03)])
# Cola de ave: plumas en abanico.
plumas = [oreja(f"cola_aviar_{i}", 0.30, 0.06, 0.05, punta=1.0, grosor=0.004, inclina=-120 + abs(i) * 6, abre=i * 12,
                sitio=lambda l: sacro + Vector((0, 0.0, 0)), col=col_colas) for i in (-2, -1, 0, 1, 2)]
bpy.ops.object.select_all(action="DESELECT")
for o in plumas:
    o.hide_set(False)
    o.select_set(True)
bpy.context.view_layer.objects.active = plumas[0]
bpy.ops.object.join()
plumas[0].name = "cola_aviar"
enlazar(plumas[0], col_colas, mat["pelaje"])

# Cresta de plumas, cuernas, cuernos y pico.
cr = [oreja(f"cresta_aviar_{i}", 0.13 - abs(i) * 0.02, 0.03, 0.1, punta=1.0, grosor=0.004, inclina=-25 + i * 10, abre=0,
            sitio=lambda l, i=i: Vector((0, centro_y - 0.03 + i * 0.03, superficie(0, centro_y - 0.03 + i * 0.03) - 0.01))) for i in (-1, 0, 1)]
bpy.ops.object.select_all(action="DESELECT")
for o in cr:
    o.hide_set(False)
    o.select_set(True)
bpy.context.view_layer.objects.active = cr[0]
bpy.ops.object.join()
cr[0].name = "cresta_aviar"
enlazar(cr[0], col_orejas, mat["pelaje"])

astas = []
for lado in (1, -1):
    b = sobre_craneo(0.5, -0.015, 0.01)(lado)
    pts = {"a": (tuple(b), 0.012), "b": (tuple(b + Vector((lado * 0.05, 0.02, 0.10))), 0.01), "c": (tuple(b + Vector((lado * 0.09, 0.05, 0.22))), 0.006),
           "d": (tuple(b + Vector((lado * 0.13, 0.0, 0.14))), 0.005), "e": (tuple(b + Vector((lado * 0.05, 0.03, 0.27))), 0.005), "f": (tuple(b + Vector((lado * 0.04, -0.04, 0.15))), 0.005)}
    astas.append(piel(f"cuernas_{lado}", pts, [("a", "b"), ("b", "c"), ("b", "d"), ("c", "e"), ("b", "f")], "a", col_orejas, mat["cuerno"], 1))
bpy.ops.object.select_all(action="DESELECT")
for o in astas:
    o.hide_set(False)
    o.select_set(True)
bpy.context.view_layer.objects.active = astas[0]
bpy.ops.object.join()
astas[0].name = "cuernas_cervida"
enlazar(astas[0], col_orejas, mat["cuerno"])

cuernos = []
for lado in (1, -1):
    b = Vector((lado * craneo_x * 0.5, nariz.y + 0.06, superficie(lado * craneo_x * 0.5, nariz.y + 0.06) - 0.008))
    cuernos.append(piel(f"cuerno_{lado}", {"a": (tuple(b), 0.011), "b": (tuple(b + Vector((lado * 0.01, 0.02, 0.04))), 0.007), "c": (tuple(b + Vector((lado * 0.0, 0.05, 0.06))), 0.002)},
                        [("a", "b"), ("b", "c")], "a", col_orejas, mat["cuerno"], 1))
bpy.ops.object.select_all(action="DESELECT")
for o in cuernos:
    o.hide_set(False)
    o.select_set(True)
bpy.context.view_layer.objects.active = cuernos[0]
bpy.ops.object.join()
cuernos[0].name = "cuernos_pequenos"
enlazar(cuernos[0], col_orejas, mat["cuerno"])

pico_base = Vector((0, nariz.y + 0.012, nariz.z - 0.02))
piel("pico_aviar", {"a": (tuple(pico_base), (0.022, 0.016)), "b": (tuple(pico_base + Vector((0, -0.04, -0.008))), (0.012, 0.009)), "c": (tuple(pico_base + Vector((0, -0.065, -0.02))), 0.002)},
     [("a", "b"), ("b", "c")], "a", col_rostro, mat["pico"], 2)

# Los ojos: una esfera en cada cuenca, algo hundida (el color lo pone el juego).
viejo = bpy.data.objects.get("ojos")
col_eq = viejo.users_collection[0] if viejo else bpy.context.scene.collection
mat_ojo = viejo.data.materials[0] if viejo and viejo.data.materials else mat["equipo"]
if viejo:
    d = viejo.data
    bpy.data.objects.remove(viejo, do_unlink=True)
    bpy.data.meshes.remove(d)
globos = []
for lado, (c, r) in ojos_c.items():
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=14, radius=r * 0.95, location=c + Vector((0, r * 0.55, 0)))
    globos.append(bpy.context.active_object)
bpy.ops.object.select_all(action="DESELECT")
for o in globos:
    o.select_set(True)
bpy.context.view_layer.objects.active = globos[0]
bpy.ops.object.join()
o = globos[0]
o.name = o.data.name = "ojos"
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
enlazar(o, col_eq, mat_ojo)

bpy.ops.wm.save_mainfile()
print("Razas listas:", [k.name for k in cuerpo.data.shape_keys.key_blocks])
