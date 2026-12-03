# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Pone los ojos a la cabeza que Tripo3D hizo de una raza (construir_cuerpo_raza.py): Tripo esculpe los parpados
# pero no trae globos oculares. Crea tres objetos sin formas, que el exportador saca tal cual:
#   globo_<raza>    el blanco (dos esferas, una por ojo)
#   retina_<raza>   el iris: un casquete sobre el globo, del color de ojos que elige el jugador
#   pupila_<raza>   la pupila: una ranura vertical (gato) sobre el iris
# Los globos van metidos en la cuenca: los parpados esculpidos los tapan por arriba y por abajo.
#
#   blender --background avatar.blend --python construir_ojos_raza.py -- <raza> [salida.blend]
# Es repetible: sustituye los objetos si ya existian.
import math
import sys

import bpy
import bmesh
from mathutils import Vector

# Por raza: centro del ojo derecho (x>0; el izquierdo es su espejo), radio del globo, apertura del iris (grados),
# semiancho y semialto de la pupila (m). Medidos sobre cuerpo_<raza> con sondeo de rayos.
RAZAS = {
    "felino": dict(centro=(0.054, -0.1725, 1.685), radio=0.0170, iris=54.0, pupila=(0.0022, 0.0108)),
}
COLECCION = "rostro"


def parametros():
    a = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if not a:
        raise SystemExit("Uso: -- <raza> [salida.blend]")
    return a[0], (a[1] if len(a) > 1 else None)


def esfera(radio, centro, filtro=None, sub=3):
    """Esfera (icosfera) de `radio` en `centro`; con `filtro(direccion)` solo se conservan las caras que lo cumplen."""
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=radio)
    if filtro:
        malas = [f for f in bm.faces if not filtro(f.calc_center_median().normalized())]
        bmesh.ops.delete(bm, geom=malas, context="FACES")
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bmesh.ops.translate(bm, vec=centro, verts=bm.verts)
    return bm


def casquete(radio, centro, ex, ez, escala=1.0, n=40, m=10):
    """Casquete liso sobre la esfera, hacia delante (-y): elipse de semiejes ex, ez (m) proyectada a su superficie,
    de anillos concentricos (sin dientes en el borde)."""
    bm = bmesh.new()
    frente = bm.verts.new(centro + Vector((0.0, -radio * escala, 0.0)))
    anillos = []
    for k in range(1, m + 1):
        f = k / m
        fila = []
        for i in range(n):
            t = 2 * math.pi * i / n
            d = Vector((ex * f * math.cos(t), -radio, ez * f * math.sin(t))).normalized()
            fila.append(bm.verts.new(centro + d * radio * escala))
        anillos.append(fila)
    for i in range(n):
        bm.faces.new((frente, anillos[0][(i + 1) % n], anillos[0][i]))
    for k in range(m - 1):
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((anillos[k][i], anillos[k][j], anillos[k + 1][j], anillos[k + 1][i]))
    for f in bm.faces:
        f.normal_update()
        if f.normal.y > 0:
            f.normal_flip()
    return bm


def objeto(nombre, bms):
    """Une varios bmesh en una malla/objeto de la coleccion."""
    me = bpy.data.meshes.new(nombre)
    total = bmesh.new()
    for bm in bms:
        m = bpy.data.meshes.new("_t")
        bm.to_mesh(m)
        total.from_mesh(m)
        bpy.data.meshes.remove(m)
        bm.free()
    total.to_mesh(me)
    total.free()
    for p in me.polygons:
        p.use_smooth = True
    ob = bpy.data.objects.new(nombre, me)
    col = bpy.data.collections.get(COLECCION) or bpy.data.collections.new(COLECCION)
    if col.name not in bpy.context.scene.collection.children:
        bpy.context.scene.collection.children.link(col)
    col.objects.link(ob)
    return ob


def main():
    raza, salida = parametros()
    r = RAZAS[raza]
    for o in list(bpy.data.objects):
        if any(o.name == f"{p}_{raza}" or o.name.startswith(f"{p}_{raza}.") for p in ("globo", "retina", "pupila")):
            bpy.data.objects.remove(o)
    cx, cy, cz = r["centro"]
    R = r["radio"]
    globos, iris, pupilas = [], [], []
    for lado in (1, -1):
        c = Vector((cx * lado, cy, cz))
        globos.append(esfera(R, c))
        # El iris es un casquete un pelo mas grande que el globo, hacia delante (-y)
        t = R * math.tan(math.radians(r["iris"]))
        iris.append(casquete(R, c + Vector((0, 0, 0)), t, t, 1.008))
        pupilas.append(casquete(R, c, r["pupila"][0], r["pupila"][1], 1.02, n=24, m=2))
    objeto(f"globo_{raza}", globos)
    objeto(f"retina_{raza}", iris)
    objeto(f"pupila_{raza}", pupilas)
    print("ojos creados para", raza)
    if salida:
        bpy.ops.wm.save_as_mainfile(filepath=salida)
        print("guardado", salida)


main()
