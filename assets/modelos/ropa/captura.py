# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# captura.py - Capturas de prueba de la ropa con Workbench (sin ventana). Lo usa construir_ropa.py.
import math

import bpy
from mathutils import Vector


def _material(nombre, color):
    m = bpy.data.materials.get(nombre) or bpy.data.materials.new(nombre)
    m.diffuse_color = color
    return m


def preparar(escena=None):
    escena = escena or bpy.context.scene
    escena.render.engine = "BLENDER_WORKBENCH"
    sh = escena.display.shading
    sh.light = "STUDIO"
    sh.color_type = "MATERIAL"
    sh.show_cavity = True
    escena.render.film_transparent = False
    escena.world = escena.world or bpy.data.worlds.new("m")
    escena.world.color = (0.16, 0.17, 0.19)
    return escena


def vistas(ruta, vistas=(("frente", (0, -1, 0)), ("lado", (1, 0, 0)), ("atras", (0, 1, 0))), centro=(0, -0.05, 0.9), alto=1.9, px=700):
    """Una imagen por vista (ruta con {v}); la camara ortografica mira desde la direccion dada."""
    escena = preparar()
    cam = bpy.data.objects.get("cam_ropa")
    if cam is None:
        cam = bpy.data.objects.new("cam_ropa", bpy.data.cameras.new("cam_ropa"))
        escena.collection.objects.link(cam)
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = alto
    escena.camera = cam
    escena.render.resolution_x = px
    escena.render.resolution_y = int(px * 1.3)
    for nombre, d in vistas:
        d = Vector(d).normalized()
        cam.location = Vector(centro) + d * 6
        cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
        escena.render.filepath = ruta.format(v=nombre)
        bpy.ops.render.render(write_still=True)
