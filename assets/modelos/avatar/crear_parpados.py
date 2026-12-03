# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# crear_parpados.py - La forma «parpados_cerrados» del cuerpo del tripulante, para el parpadeo:
#
#   blender --factory-startup --background avatar.blend --python crear_parpados.py -- [guardar] [render <carpeta>]
#
# El hueco del ojo es un agujero en la malla del cuerpo: su borde es el canto de los parpados. Se parte en
# el de arriba y el de abajo; el de arriba baja hasta una linea de cierre (a un cuarto de la altura, desde
# abajo, como en un parpadeo de verdad) y el de abajo sube un poco hasta ella. La piel de alrededor les sigue
# con una caida suave, y todo lo que se mueve se mantiene fuera del globo del ojo, para que el parpado
# resbale sobre el y no lo atraviese. Simetrico: se hace en el ojo de +x y se refleja.
#
# Sin «guardar» no toca avatar.blend. Con «render», deja en la carpeta abierto.png y cerrado.png (la cara de
# frente, todas las formas a 0) para revisarla.

import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector

NOMBRE = "parpados_cerrados"
CIERRE = 0.15      # donde se juntan, de 0 (canto de abajo) a 1 (canto de arriba): el de arriba hace casi todo
CAIDA_ARRIBA = 0.0035  # m: piel de encima de la placa que la acompana (el pliegue y la ceja no se mueven)
CAIDA_ABAJO = 0.0025
RIGIDO_ARRIBA = 0.0035  # m: placa del parpado de arriba, que baja entera
RIGIDO_ABAJO = 0.0012
SOLAPE = 1.0      # grados que el parpado de arriba monta sobre el de abajo
PASADAS = 4       # alisado del desplazamiento
HOLGURA = 0.0012   # m: lo que queda la piel por fuera del globo

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
cuerpo = bpy.data.objects["cuerpo"]
me = cuerpo.data
M = cuerpo.matrix_world
Mi = M.inverted()

# El globo del ojo de +x, de la pieza «ojos» (el blanco).
ojos = bpy.data.objects["ojos"]
P_ojo = np.array([(ojos.matrix_world @ v.co)[:] for v in ojos.data.vertices])
P_ojo = P_ojo[P_ojo[:, 0] > 0]
lo, hi = P_ojo.min(0), P_ojo.max(0)
radio = 0.5 * max(hi[0] - lo[0], hi[2] - lo[2])
centro = np.array([(lo[0] + hi[0]) / 2, lo[1] + radio, (lo[2] + hi[2]) / 2])
print("globo: centro", centro.round(4), "radio %.4f" % radio)

# Base: la forma Basis, en coordenadas del mundo.
base = me.shape_keys.key_blocks["Basis"] if me.shape_keys else None
co = np.array([(M @ (base.data[i].co if base else v.co))[:] for i, v in enumerate(me.vertices)])

# El canto. La malla no tiene agujero: el borde del parpado se dobla hacia dentro y forma una bolsa detras
# del globo. Se mira desde delante (-y): lo tapado por el ojo o por la propia piel es la bolsa, y el canto son
# los vertices visibles que tocan uno tapado.
from mathutils.bvhtree import BVHTree
tris_c = [tuple(p.vertices) for p in me.polygons]
arbol_c = BVHTree.FromPolygons([Vector(p) for p in co], tris_c)
arbol_o = BVHTree.FromPolygons([Vector(p) for p in P_ojo], [])  # se sustituye abajo
eo = ojos.data
arbol_o = BVHTree.FromPolygons([ojos.matrix_world @ v.co for v in eo.vertices], [tuple(p.vertices) for p in eo.polygons])
cerca = np.where((co[:, 0] > 0) & (np.linalg.norm(co - centro, axis=1) < radio * 1.9))[0]
tapado = set()
for v in cerca:
    ini = Vector(co[v]) + Vector((0, -0.0004, 0))
    if arbol_o.ray_cast(ini, Vector((0, -1, 0)), 0.5)[0] is not None or arbol_c.ray_cast(ini, Vector((0, -1, 0)), 0.5)[0] is not None:
        tapado.add(v)
# Y lo que queda detras del centro del globo (el fondo de la bolsa), aunque el rayo no lo encuentre tapado.
tapado |= {int(v) for v in cerca if co[v, 1] > centro[1] - 0.25 * radio}
bm = bmesh.new()
bm.from_mesh(me)
bm.verts.ensure_lookup_table()
canto = set()
for v in cerca:
    if v in tapado:
        continue
    if any(e.other_vert(bm.verts[v]).index in tapado for e in bm.verts[v].link_edges):
        canto.add(v)
bm.free()
print("tapados (bolsa) %d" % len(tapado))
# Solo dentro del ancho del globo: en el rabillo, un pliegue de la piel tapa a otra y parecia canto.
canto = np.array(sorted(v for v in canto if abs(co[v, 0] - centro[0]) < radio * 1.0))
print("vertices del canto:", len(canto))
assert len(canto) > 8, "no se encuentra el hueco del ojo"

# Arriba y abajo: por encima o por debajo de la cuerda que une los dos lagrimales (los extremos en x).
pc = co[canto]
i_in, i_out = np.argmin(pc[:, 0]), np.argmax(pc[:, 0])
a, b = pc[i_in], pc[i_out]


def cuerda_z(x):
    t = np.clip((x - a[0]) / (b[0] - a[0]), 0, 1)
    return a[2] + t * (b[2] - a[2])


arriba = pc[:, 2] > cuerda_z(pc[:, 0])
sup, inf = canto[arriba], canto[~arriba]
print("canto de arriba %d, de abajo %d" % (len(sup), len(inf)))


def interp(xs, puntos):
    orden = np.argsort(puntos[:, 0])
    p = puntos[orden]
    return np.stack([np.interp(xs, p[:, 0], p[:, k]) for k in range(3)], axis=1)


# El parpado gira alrededor del eje del globo (horizontal, en x): asi resbala sobre el ojo sin atravesarlo.
# Angulo de cada punto visto de lado: 0 mirando al frente, positivo hacia arriba.
def angulo(p):
    return np.arctan2(p[..., 2] - centro[2], -(p[..., 1] - centro[1]))


def girar(p, th):
    r = p - centro
    c, s = np.cos(th), np.sin(th)
    # (frente, arriba) = (-y, z) gira th; th negativo baja.
    f, u = -r[..., 1], r[..., 2]
    f2, u2 = f * c - u * s, f * s + u * c
    out = p.copy()
    out[..., 1] = centro[1] - f2
    out[..., 2] = centro[2] + u2
    return out


# Cuanto gira cada canto, segun x: el de arriba baja hasta la linea de cierre y el de abajo sube hasta ella.
ps, pi = co[sup], co[inf]
xs = np.linspace(a[0], b[0], 64)
ang_s = np.interp(xs, np.sort(ps[:, 0]), angulo(ps)[np.argsort(ps[:, 0])])
ang_i = np.interp(xs, np.sort(pi[:, 0]), angulo(pi)[np.argsort(pi[:, 0])])
# Los cantos de esta malla tienen pocos vertices y van a saltos: la linea de cierre se suaviza a lo largo.
def suavizar(v, r=6):
    k = np.ones(2 * r + 1) / (2 * r + 1)
    return np.convolve(np.pad(v, r, mode="edge"), k, mode="valid")


meta = ang_i + CIERRE * (ang_s - ang_i)
# Un arco liso (parabola ajustada): el canto sube en el rabillo de fuera y, a trozos, la linea hacia pico.
meta = np.polyval(np.polyfit(xs, meta, 2), xs)
# El de arriba pasa un poco por encima del de abajo (SOLAPE): asi no queda rendija oscura en la junta.
giro_s, giro_i = meta - ang_s - np.radians(SOLAPE), meta - ang_i
# La bolsa doblada tras el parpado gira con su vecino del canto: tambien sin saltos (si no, su borde hace picos).
giro_s, giro_i = suavizar(giro_s, 8), suavizar(giro_i, 8)


def giro_en(x, arriba_):
    return np.interp(x, xs, giro_s if arriba_ else giro_i)


# Cada vertice: la bolsa gira entera con su parpado; la piel visible, con una caida segun su distancia al canto.
nuevo = co.copy()
canto_set = set(int(v) for v in canto)
zona = np.where((co[:, 0] > 0) & (np.linalg.norm(co - centro, axis=1) < radio * 2.6))[0]
cs, ci = co[sup], co[inf]
# Cada vertice del canto cae justo en la linea de cierre.
gs = np.array([np.interp(co[v, 0], xs, meta) - angulo(co[v]) - np.radians(SOLAPE) for v in sup])
gi = np.array([np.interp(co[v, 0], xs, meta) - angulo(co[v]) for v in inf])
for v in zona:
    p = co[v]
    es_arriba = p[2] > cuerda_z(p[0])
    if v in tapado:
        w = 1.0
    else:
        dist = np.linalg.norm((cs if es_arriba else ci) - p, axis=1).min()
        # La placa del parpado (del canto al pliegue) se mueve entera; la caida empieza despues.
        rigido = RIGIDO_ARRIBA if es_arriba else RIGIDO_ABAJO
        t = np.clip((dist - rigido) / (CAIDA_ARRIBA if es_arriba else CAIDA_ABAJO), 0, 1)
        w = 1 - t * t * (3 - 2 * t)
    # En los lagrimales el giro se apaga: ahi los parpados ya se tocan.
    # El cierre llega hasta los rabillos y se apaga justo despues, para que no queden rendijas.
    borde = np.clip(1 - max(a[0] - p[0], p[0] - b[0], 0.0) / 0.002, 0, 1)
    borde = borde * borde * (3 - 2 * borde)
    # Y al borde de la zona que se mueve, sin escalon.
    lejos = np.clip((np.linalg.norm(p - centro) / radio - 1.9) / 0.7, 0, 1)
    borde *= 1 - lejos * lejos * (3 - 2 * lejos)
    # El giro de los dos vertices del canto mas cercanos (de su parpado): la piel y la bolsa doblada
    # detras se mueven igual que su trozo de canto, y el borde no hace picos.
    pts, gg = (cs, gs) if es_arriba else (ci, gi)
    dist = np.linalg.norm(pts - p, axis=1)
    j = np.argsort(dist)[:2]
    wj = 1.0 / (dist[j] + 1e-5)
    giro = (gg[j] * wj).sum() / wj.sum()
    nuevo[v] = girar(p, giro * w * borde)

# El desplazamiento se alisa sobre la malla (unas pasadas de promedio con los vecinos que tambien se
# mueven): sin escalones entre vertices y con la piel del parpado redonda sobre el ojo.
delta = nuevo - co
bm = bmesh.new()
bm.from_mesh(me)
bm.verts.ensure_lookup_table()
vecinos = {int(v): [e.other_vert(bm.verts[v]).index for e in bm.verts[v].link_edges] for v in zona}
bm.free()
canto_set = set(int(v) for v in canto)
for _ in range(PASADAS):
    nd = delta.copy()
    for v, vs in vecinos.items():
        if v in canto_set:
            continue
        nd[v] = 0.5 * delta[v] + 0.5 * delta[vs].mean(0)
    delta = nd
nuevo = co + delta
for v in zona:
    r = nuevo[v] - centro
    if np.linalg.norm(r) < radio + HOLGURA and np.linalg.norm(delta[v]) > 1e-7:
        nuevo[v] = centro + r / np.linalg.norm(r) * (radio + HOLGURA)

# Reflejo al ojo de -x: cada vertice de -x copia (con x cambiada de signo) el movimiento de su gemelo.
delta = nuevo - co
mov = np.where(np.linalg.norm(delta, axis=1) > 1e-7)[0]
from mathutils.kdtree import KDTree
kd = KDTree(len(co))
for i, p in enumerate(co):
    kd.insert(p, i)
kd.balance()
for v in mov:
    g = co[v] * np.array([-1, 1, 1])
    _, j, d = kd.find(g)
    if d < 1e-4:
        nuevo[j] = co[j] + delta[v] * np.array([-1, 1, 1])
print("vertices movidos: %d por ojo" % len(mov))

# La forma, relativa a Basis.
if not me.shape_keys:
    cuerpo.shape_key_add(name="Basis")
k = me.shape_keys.key_blocks.get(NOMBRE) or cuerpo.shape_key_add(name=NOMBRE, from_mix=False)
for i in range(len(co)):
    k.data[i].co = Mi @ Vector(nuevo[i])
k.value = 0.0

if "render" in args:
    carpeta = args[args.index("render") + 1]
    escena = bpy.context.scene
    for ob in bpy.data.objects:
        oculto = ob.name not in ("cuerpo", "ojos", "iris") 
        ob.hide_render = oculto
        if ob.type == "MESH" and ob.data.shape_keys:
            for kb in ob.data.shape_keys.key_blocks[1:]:
                kb.value = 0.0
    cam_d = bpy.data.cameras.new("cam")
    cam_d.lens = 420
    cam = bpy.data.objects.new("cam", cam_d)
    escena.collection.objects.link(cam)
    cam.location = (0.031, -0.75, 1.681)
    cam.rotation_euler = (np.pi / 2, 0, 0)
    escena.camera = cam
    luz_d = bpy.data.lights.new("luz", "SUN")
    luz_d.energy = 4
    luz = bpy.data.objects.new("luz", luz_d)
    luz.rotation_euler = (np.radians(70), 0, np.radians(-20))
    escena.collection.objects.link(luz)
    try:
        escena.render.engine = "BLENDER_EEVEE"
    except TypeError:
        escena.render.engine = "BLENDER_WORKBENCH"
    escena.render.resolution_x, escena.render.resolution_y = 900, 600
    for valor, nombre in ((0.0, "abierto.png"), (0.5, "medio.png"), (1.0, "cerrado.png")):
        k.value = valor
        escena.render.filepath = os.path.join(carpeta, nombre)
        bpy.ops.render.render(write_still=True)
    k.value = 0.0

if "guardar" in args:
    bpy.ops.wm.save_mainfile()
    print("guardado avatar.blend con", NOMBRE)
