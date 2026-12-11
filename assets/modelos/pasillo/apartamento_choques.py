# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Las cajas de choque del apartamento A: una caja alineada por pieza de apartamento_a.blend (antes de que el
# exportador las junte por material), en los ejes del apartamento (X fachada, Y desde el ventanal, Z arriba; m).
# Escribe game/assets/modelos/apartamento_choques.txt, con el mismo formato que galeria_anillo_choques.txt.
# Se ejecuta sin ventana:  blender -b apartamento_a.blend --python apartamento_choques.py
# Fuera: lo que brilla (lamparas: van en el techo), los peces, la puerta de entrada (se abre), las hojas y
# las piezas finas de adorno (menos de 2 cm de grueso en los tres ejes no estorban al andar).
import os
import bpy
from mathutils import Vector

AQUI = os.path.dirname(bpy.data.filepath)
DESTINO = os.path.normpath(os.path.join(AQUI, "..", "..", "..", "game", "assets", "modelos", "apartamento_choques.txt"))


def brilla(o):
    m = o.data.materials[0] if o.data.materials else None
    if not m or not m.node_tree:
        return False
    b = next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    return b is not None and b.inputs["Emission Strength"].default_value > 0.05 and max(b.inputs["Emission Color"].default_value[:3]) > 0.05


FUERA = ("puerta_entrada", "rio_pez", "luz", "lampara", "enredadera", "hoja", "cortina", "vista", "blindaje")
lineas = ["# Cajas de choque (apartamento_choques.py): nombre x0 y0 z0 x1 y1 z1, en metros"]
raras = []
for o in bpy.data.objects:
    if o.type != "MESH" or not o.users_collection or o.data.materials and o.data.materials[0] and "enredadera" in o.data.materials[0].name:
        continue
    if any(f in o.name for f in FUERA) or brilla(o):
        continue
    cs = [o.matrix_world @ Vector(c) for c in o.bound_box]
    lo = [min(c[i] for c in cs) for i in range(3)]
    hi = [max(c[i] for c in cs) for i in range(3)]
    if hi[0] < -1 or lo[0] > 11 or hi[1] < -1 or lo[1] > 31:  # fuera del apartamento (camaras, piezas sueltas)
        continue
    if max(hi[i] - lo[i] for i in range(3)) < 0.02:
        continue
    if len(o.data.vertices) > 8:
        raras.append("%s (%d vertices, %.1f x %.1f x %.1f)" % (o.name, len(o.data.vertices), hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]))
    lineas.append("%s %.3f %.3f %.3f %.3f %.3f %.3f" % (o.name.replace(" ", "_"), lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]))
with open(DESTINO, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(lineas) + "\n")
print("CHOQUES", len(lineas) - 1, "cajas ->", DESTINO)
print("RARAS:\n  " + "\n  ".join(raras))
