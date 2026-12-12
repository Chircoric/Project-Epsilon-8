# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Revisa los cuerpos de Tripo sin modificar nada: cifras de cada malla y una hoja de vistas por especie.
import json
import math
import os
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Matrix, Vector
from mathutils.kdtree import KDTree

REF = "C:/Users/Admin/Desktop/PROYECTO EPLSILON-0/EpsilonEngine/assets/modelos/avatar/referencias/"
OUT = os.path.dirname(os.path.abspath(__file__)) + "/"
os.makedirs(OUT, exist_ok=True)

ESPECIES = ["felino", "canino", "vulpino", "leporido", "cervido", "ursido", "aviar", "sauria", "roedor_grande", "tigre", "leon", "cocodrilo"]


def archivos(e):
    if e == "felino":
        return [("M", "felino_Cuerpo_Completo_macho_v1.glb"), ("H", "felino_cuerpo_hembra.glb")]
    if e == "cocodrilo":
        return [("U", "cocodrilo_cuerpo_hembraymacho.glb")]
    return [("M", e + "_cuerpo_macho.glb"), ("H", e + "_cuerpo_hembra.glb")]


def cargar(ruta):
    antes = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=ruta)
    nuevos = [o for o in bpy.data.objects if o not in antes]
    mallas = [o for o in nuevos if o.type == "MESH"]
    bm = bmesh.new()
    for o in mallas:
        tmp = o.data.copy()
        tmp.transform(o.matrix_world)
        bm.from_mesh(tmp)
        bpy.data.meshes.remove(tmp)
    mats = [m for o in mallas for m in o.data.materials if m]
    imagenes = sorted({(n.image.size[0], n.image.size[1]) for m in mats if m.use_nodes for n in m.node_tree.nodes if n.type == "TEX_IMAGE" and n.image})
    for o in nuevos:
        bpy.data.objects.remove(o)
    return bm, len(mallas), imagenes


def medir(bm):
    tris = sum(len(f.verts) - 2 for f in bm.faces)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bm.verts.ensure_lookup_table()
    visto = np.zeros(len(bm.verts), bool)
    islas = []
    for v in bm.verts:
        if visto[v.index]:
            continue
        visto[v.index] = True
        pila, n = [v], 0
        while pila:
            a = pila.pop()
            n += 1
            for ar in a.link_edges:
                b = ar.other_vert(a)
                if not visto[b.index]:
                    visto[b.index] = True
                    pila.append(b)
        islas.append(n)
    bm.verts.index_update()
    abiertas = sum(1 for e in bm.edges if len(e.link_faces) == 1)
    multiples = sum(1 for e in bm.edges if len(e.link_faces) > 2)
    P = np.array([v.co[:] for v in bm.verts])
    mn, mx = P.min(0), P.max(0)
    alto = mx[2] - mn[2]
    # Simetria izquierda-derecha: distancia de cada vertice reflejado al mas cercano, en % de la altura.
    cx = float(np.median(P[:, 0]))
    arbol = KDTree(len(P))
    for i, p in enumerate(P):
        arbol.insert(p, i)
    arbol.balance()
    d = np.array([arbol.find((2 * cx - p[0], p[1], p[2]))[2] for p in P[::23]])
    return dict(tris=tris, verts=len(P), islas=len(islas), islas_chicas=sum(1 for n in islas if n < 100), abiertas=abiertas, multiples=multiples,
                dim=[round(float(x), 3) for x in (mx - mn)], sim_media=round(float(d.mean() / alto * 100), 2), sim_p95=round(float(np.percentile(d, 95) / alto * 100), 2))


def objeto(bm, nombre):
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me)
    for p in me.polygons:
        p.use_smooth = True
    return me


def normalizar(me):
    P = np.array([v.co[:] for v in me.vertices])
    mn, mx = P.min(0), P.max(0)
    alto = mx[2] - mn[2]
    centro = Vector(((mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, mn[2]))
    me.transform(Matrix.Scale(1 / alto, 4) @ Matrix.Translation(-centro))


def poner(me, x, z, giro):
    o = bpy.data.objects.new("v", me)
    bpy.context.scene.collection.objects.link(o)
    o.location = (x, 0, z)
    o.rotation_euler = (0, 0, math.radians(giro))
    return o


def camara(cx, cz, ancho, alto, ruta, px):
    sc = bpy.context.scene
    cam = sc.camera
    cam.location = (cx, -20, cz)
    cam.rotation_euler = (math.radians(90), 0, 0)
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = max(ancho, alto)
    sc.render.resolution_x = px
    sc.render.resolution_y = int(px * alto / ancho)
    if alto > ancho:
        sc.render.resolution_y = px
        sc.render.resolution_x = int(px * ancho / alto)
    sc.render.filepath = ruta
    bpy.ops.render.render(write_still=True)


def main():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.display.shading.light = "STUDIO"
    sc.display.shading.color_type = "SINGLE"
    sc.display.shading.single_color = (0.72, 0.72, 0.72)
    sc.display.shading.show_cavity = True
    sc.render.film_transparent = False
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    datos = {}
    for e in ESPECIES:
        cuerpos, cabezas = [], []
        mallas = []
        for sx, nombre in archivos(e):
            ruta = REF + nombre
            if not os.path.exists(ruta):
                datos[e + "_" + sx] = "FALTA"
                continue
            bm, n, imagenes = cargar(ruta)
            m = medir(bm)
            m.update(mallas=n, texturas=imagenes)
            datos[e + "_" + sx] = m
            print(e, sx, json.dumps(m), flush=True)
            me = objeto(bm, e + sx)
            bm.free()
            normalizar(me)
            mallas.append(me)
        # Hoja de cuerpo: frente, perfil y espalda de cada sexo.
        x = 0.0
        objs = []
        for me in mallas:
            for giro in (0, 90, 180):
                objs.append(poner(me, x, 0, giro))
                x += 0.62 if giro == 90 else 0.85
            x += 0.15
        camara((x - 1.0) / 2, 0.5, x + 0.05, 1.08, OUT + e + "_cuerpo.png", 1800 if len(mallas) > 1 else 1000)
        for o in objs:
            bpy.data.objects.remove(o)
        # Hoja de cabeza: frente, tres cuartos y perfil.
        objs = []
        x = 0.0
        for me in mallas:
            for giro in (0, 40, 90):
                objs.append(poner(me, x, 0, giro))
                x += 0.36
            x += 0.08
        # Solo se ve la franja de la cabeza (el resto queda fuera del encuadre).
        camara((x - 0.44) / 2, 0.88, x, 0.30, OUT + e + "_cabeza.png", 1800 if len(mallas) > 1 else 1000)
        for o in objs:
            bpy.data.objects.remove(o)
    json.dump(datos, open(OUT + "datos.json", "w"), indent=1)


main()
