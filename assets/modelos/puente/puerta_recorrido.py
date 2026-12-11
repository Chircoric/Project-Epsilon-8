# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Abre en puente.blend la puerta del piso de arriba de la sala en T hacia el recorrido residencial
# (assets/modelos/pasillo/recorrido_residencial.py): un vano de 2,2 x 2,8 m en x = 0, en la pared de popa
# (y = -489,6 a -489,2), con el suelo del piso de arriba (z = 5). Corta la malla de las paredes y parte la caja de
# choque de esa pared en tres (a cada lado del vano y encima). Volver a ejecutarlo no hace nada si ya esta abierta.
#
# Uso: blender --background puente.blend --python puerta_recorrido.py   (despues, exportar_puente.py)
import bpy
import bmesh
from mathutils import Vector

Y1, WALL, Z0, HALF, ALTO = -489.6, 0.4, 5.0, 1.1, 2.8

paredes = bpy.data.objects["puente_sala_paredes"]
if paredes.get("puerta_recorrido"):
    print("puerta del recorrido: ya estaba")
else:
    cortador = bpy.data.objects.new("tmp_cortador", bpy.data.meshes.new("tmp_cortador"))
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * 2 * HALF, Y1 + WALL / 2 + v.co.y * (WALL + 0.2), Z0 + ALTO / 2 + v.co.z * ALTO))
    bm.to_mesh(cortador.data)
    bm.free()
    bpy.context.scene.collection.objects.link(cortador)
    cortador.matrix_world = paredes.matrix_world.copy()
    md = paredes.modifiers.new("puerta_recorrido", "BOOLEAN")
    md.operation, md.object, md.solver = "DIFFERENCE", cortador, "EXACT"
    bpy.context.view_layer.objects.active = paredes
    bpy.ops.object.modifier_apply(modifier=md.name)
    bpy.data.objects.remove(cortador)
    paredes["puerta_recorrido"] = 1

    # la caja de choque de la pared: cada trozo suelto de `choques` es una caja
    ch = bpy.data.objects["choques"]
    bm = bmesh.new()
    bm.from_mesh(ch.data)
    mw = ch.matrix_world
    inv = mw.inverted()
    partida = 0
    vistos = set()
    nuevas = []
    for v in list(bm.verts):
        if v in vistos:
            continue
        grupo, pila = set(), [v]
        while pila:
            a = pila.pop()
            if a in grupo:
                continue
            grupo.add(a)
            pila.extend(e.other_vert(a) for e in a.link_edges)
        vistos |= grupo
        pts = [mw @ g.co for g in grupo]
        lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
        hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
        if lo.x < -HALF and hi.x > HALF and lo.y > Y1 - 0.05 and hi.y < Y1 + WALL + 0.05 and lo.z < Z0 + 0.1 and hi.z > Z0 + ALTO:
            bmesh.ops.delete(bm, geom=list(grupo), context="VERTS")
            nuevas += [((lo.x, lo.y, lo.z), (-HALF, hi.y, hi.z)), ((HALF, lo.y, lo.z), (hi.x, hi.y, hi.z)),
                       ((-HALF, lo.y, Z0 + ALTO), (HALF, hi.y, hi.z))]
            if lo.z < Z0 - 0.01:
                nuevas.append(((-HALF, lo.y, lo.z), (HALF, hi.y, Z0)))
            partida += 1
    for lo, hi in nuevas:
        r = bmesh.ops.create_cube(bm, size=1.0)
        c = (Vector(lo) + Vector(hi)) / 2
        s = Vector(hi) - Vector(lo)
        for v in r["verts"]:
            v.co = inv @ Vector((c.x + v.co.x * s.x, c.y + v.co.y * s.y, c.z + v.co.z * s.z))
    bm.to_mesh(ch.data)
    bm.free()
    print("puerta del recorrido: abierta; cajas de pared partidas:", partida, "nuevas:", len(nuevas))
bpy.ops.wm.save_mainfile()
