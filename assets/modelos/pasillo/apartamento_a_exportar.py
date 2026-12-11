# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Exporta el apartamento A al juego: game/assets/modelos/apartamento.gltf, con sus texturas en modelos/texturas.
# Lo ejecuta apartamento_a.py al final, despues de las vistas (junta las piezas, asi que va lo ultimo).
# - Las piezas se juntan por material (menos llamadas de dibujo); las que brillan (lamparas, el rio) y el
#   ventanal quedan sueltas: el juego pone una luz en cada lampara y la imagen de la camara en el ventanal.
# - Cada pez (rio_pez_*) va suelto: el juego lo hace nadar por el cauce.
# - La puerta de entrada (puerta_entrada) va suelta: el juego la abre cuando se llega por la galeria.
# - El ventanal lleva UV de 0 a 1 sobre su cara: u a lo largo de la fachada, v de abajo arriba.
# - Sin el blindaje exterior (eso es de la nave) ni las camaras y luces de las vistas.
import os
import bpy
import bmesh

DESTINO = os.path.normpath(os.path.join(AQUI, "..", "..", "..", "game", "assets", "modelos", "apartamento.gltf"))

techo_col.hide_render = False
objs = [o for o in list(col.all_objects) + list(techo_col.all_objects) if o.type == "MESH"]


def brilla(o):
    if not o.data.materials or not o.data.materials[0] or not o.data.materials[0].node_tree:
        return False
    b = next((n for n in o.data.materials[0].node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    return b is not None and b.inputs["Emission Strength"].default_value > 0.05 and max(b.inputs["Emission Color"].default_value[:3]) > 0.05


# UV del ventanal: la caja va de x 0,8 a 9,2 y de z 0,1 a 4,0.
v = bpy.data.objects.get("ventanal")
if v:
    bm = bmesh.new()
    bm.from_mesh(v.data)
    uv = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for lp in f.loops:
            c = v.matrix_world @ lp.vert.co
            lp[uv].uv = ((c.x - 0.8) / 8.4, (c.z - 0.1) / 3.9)
    bm.to_mesh(v.data)
    bm.free()

bpy.ops.object.select_all(action="DESELECT")
grupos = {}
for o in objs:
    o.hide_set(False)
    if o.name in ("ventanal", "puerta_entrada") or o.name.startswith("rio_pez") or brilla(o) or not o.data.materials:
        continue
    grupos.setdefault(o.data.materials[0].name, []).append(o)
for nombre, lista in grupos.items():
    if len(lista) < 2:
        continue
    bpy.ops.object.select_all(action="DESELECT")
    for o in lista:
        o.select_set(True)
    bpy.context.view_layer.objects.active = lista[0]
    bpy.ops.object.join()
    lista[0].name = nombre.replace("apto_", "")

bpy.ops.object.select_all(action="DESELECT")
for o in list(col.all_objects) + list(techo_col.all_objects):
    if o.type == "MESH":
        o.select_set(True)
bpy.ops.export_scene.gltf(filepath=DESTINO, export_format="GLTF_SEPARATE", use_selection=True, export_apply=True,
                          export_yup=True, export_texture_dir="texturas")
print("apartamento exportado:", DESTINO, len(bpy.context.selected_objects), "piezas")
