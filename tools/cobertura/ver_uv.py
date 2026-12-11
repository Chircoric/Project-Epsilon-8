# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Dibuja la criatura con una rejilla de comprobacion sobre la UV "atlas": si la rejilla se ve cuadrada y del mismo
# tamano en todo el cuerpo, la UV es buena (misma densidad, sin estiramientos).
#
#   blender --background pelaje_trabajo.blend --python ver_uv.py -- felino carpeta_de_salida
import math
import os
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from cobertura_comun import CAPA, RES, argumentos, objetos  # noqa: E402

VISTAS = {
    "frente": ((0.0, -3.6, 0.95), (90, 0, 0), 50),
    "espalda": ((0.0, 3.6, 0.95), (90, 0, 180), 50),
    "cabeza": ((0.0, -0.9, 1.62), (90, 0, 0), 50),
    "perfil": ((-3.0, 0.0, 0.95), (90, 0, -90), 50),
}


def main():
    a = argumentos()
    if len(a) < 2:
        raise SystemExit("Uso: -- <raza> <carpeta_de_salida>")
    raza, carpeta = a[0], os.path.abspath(a[1])
    os.makedirs(carpeta, exist_ok=True)
    objs = objetos(raza)
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.render.resolution_x, sc.render.resolution_y = 640, 800
    sc.render.film_transparent = False
    sc.display.shading.light = "FLAT"
    sc.display.shading.color_type = "TEXTURE"
    sc.display.shading.show_object_outline = False
    sc.view_settings.view_transform = "Standard"
    sc.world = sc.world or bpy.data.worlds.new("w")
    sc.world.color = (0.05, 0.05, 0.06)
    img = bpy.data.images.new("rejilla", 1024, 1024)
    img.generated_type = "COLOR_GRID"
    mat = bpy.data.materials.new("rejilla")
    mat.use_nodes = True
    nt = mat.node_tree
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    uv = nt.nodes.new("ShaderNodeUVMap")
    uv.uv_map = CAPA
    nt.links.new(uv.outputs["UV"], tex.inputs["Vector"])
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    nt.nodes.active = tex
    for o in objs:
        o.data.materials.clear()
        o.data.materials.append(mat)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    for nombre, (pos, rot, lente) in VISTAS.items():
        cam.location = pos
        cam.rotation_euler = [math.radians(r) for r in rot]
        cam.data.lens = lente
        sc.render.filepath = os.path.join(carpeta, "%s_rejilla_%s.png" % (raza, nombre))
        bpy.ops.render.render(write_still=True)
        print("VISTA", sc.render.filepath)


main()
