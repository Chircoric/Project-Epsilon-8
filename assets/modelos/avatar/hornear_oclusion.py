# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# hornear_oclusion.py - La oclusion ambiental de la piel y de los ojos del tripulante humano:
#
#   blender --factory-startup --background avatar.blend --python hornear_oclusion.py
#
# Hornea con Cycles, en la UV de cada pieza, cuanto cielo ve cada punto del cuerpo base (todas las formas a
# 0, sin pelo ni ropa) con los ojos puestos: asi se oscurecen las cuencas, el pliegue de la nariz a la
# boca, las comisuras, detras de la oreja, las axilas... y el blanco del ojo bajo el parpado. Escribe
# oclusion_piel.png y oclusion_ojo.png junto a este guion; generar_piel_mh.py y construir_ojos.py las
# meten en el canal R de piel_orm.png y ojo_orm.png (mesh.hlsl lo usa como oclusion). No guarda avatar.blend.

import os

import bpy

AQUI = os.path.dirname(os.path.abspath(bpy.data.filepath or __file__))
LADO_PIEL, LADO_OJO = 2048, 1024
DISTANCIA = 0.06  # m: lo que tapa mas lejos que esto no cuenta (si no, los brazos oscurecen el torso)
MUESTRAS = 96

escena = bpy.context.scene
try:
    escena.render.engine = "CYCLES"
except TypeError as e:
    raise SystemExit("Hace falta Cycles: %s" % e)
escena.cycles.samples = MUESTRAS
escena.cycles.device = "CPU"
escena.world = escena.world or bpy.data.worlds.new("mundo")
escena.world.light_settings.distance = DISTANCIA

cuerpo = bpy.data.objects["cuerpo"]
ojos = [bpy.data.objects[n] for n in ("ojos", "iris")]
quedan = {cuerpo, *ojos}
for ob in bpy.data.objects:
    oculto = ob not in quedan
    ob.hide_render = oculto
    ob.hide_set(oculto)
    if ob.type == "MESH" and ob.data.shape_keys:
        for k in ob.data.shape_keys.key_blocks[1:]:
            k.value = 0.0


def hornear(objetos, nombre, lado):
    img = bpy.data.images.new(nombre, lado, lado, alpha=False, float_buffer=True)
    mat = bpy.data.materials.new("_horneo_" + nombre)
    mat.use_nodes = True
    nodo = mat.node_tree.nodes.new("ShaderNodeTexImage")
    nodo.image = img
    mat.node_tree.nodes.active = nodo
    antes = {}
    for ob in objetos:
        antes[ob.name] = [s.material for s in ob.material_slots]
        if not ob.material_slots:
            ob.data.materials.append(mat)
        for s in ob.material_slots:
            s.material = mat
    bpy.ops.object.select_all(action="DESELECT")
    for ob in objetos:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = objetos[0]
    bpy.ops.object.bake(type="AO", margin=8, use_clear=True)
    for ob in objetos:
        for s, m in zip(ob.material_slots, antes[ob.name]):
            s.material = m
    img.filepath_raw = os.path.join(AQUI, nombre)
    img.file_format = "PNG"
    img.save()
    print("escrito", nombre)


hornear([cuerpo], "oclusion_piel.png", LADO_PIEL)
hornear(ojos, "oclusion_ojo.png", LADO_OJO)
