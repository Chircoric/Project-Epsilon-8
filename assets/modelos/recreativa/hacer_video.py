# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Junta los fotogramas de vistas/anim/ en un video MP4 (H.264) con el secuenciador de Blender:
#   blender -b --python hacer_video.py
import os

import bpy

AQUI = os.path.dirname(os.path.abspath(__file__))
CARPETA = os.path.join(AQUI, "vistas", "anim")
fotos = sorted(f for f in os.listdir(CARPETA) if f.endswith(".png"))
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
se = scene.sequence_editor_create()
coleccion = se.strips if hasattr(se, "strips") else se.sequences
tira = coleccion.new_image("anim", os.path.join(CARPETA, fotos[0]), 1, 1)
for f in fotos[1:]:
    tira.elements.append(f)
scene.frame_start, scene.frame_end = 1, len(fotos)
scene.render.fps = 24
scene.render.resolution_x, scene.render.resolution_y = 1280, 720
scene.render.resolution_percentage = 100
im = scene.render.image_settings
if hasattr(im, "media_type"):
    im.media_type = "VIDEO"
im.file_format = "FFMPEG"
ff = scene.render.ffmpeg
ff.format = "MPEG4"
ff.codec = "H264"
ff.constant_rate_factor = "HIGH"
scene.render.filepath = os.path.join(AQUI, "vistas", "cascada_animada.mp4")
bpy.ops.render.render(animation=True)
print("VIDEO LISTO", len(fotos))
