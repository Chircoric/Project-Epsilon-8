# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Crea los mapas de cobertura de una raza, vacios (valores neutros), listos para pintar en Blender o rellenar con
# los patrones. Formato en docs/diseno-herramienta-pelaje.md (§3 y §14). Son DATOS (sin conversion de color).
#
#   blender --background --factory-startup --python mapas.py -- felino carpeta_de_salida
#
# Canales (0 a 1; 8 bits en el PNG):
#   color_a   RGB peso/color base         A patron (0 = color 1, 1 = color 2)
#   color_b   RGB color de la punta       A mascara de manchas
#   forma     R largo (0,5 = el de la zona; 0 sin pelo, 1 el doble)  G densidad  B desorden  A grupo de mechon
#   flujo     R,G direccion en el plano tangente (0,5 = sin desvio)  B libre  A humedad pintada
#   emision   R intensidad  G posicion en el espectro de la paleta  B fase de la onda  A tipo (0 difuso, 1 fotoforo)
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from cobertura_comun import RES, argumentos, guardar_png  # noqa: E402

MAPAS = {
    "color_a": (1.0, 1.0, 1.0, 0.0),
    "color_b": (1.0, 1.0, 1.0, 0.0),
    "forma": (0.5, 1.0, 0.0, 0.0),
    "flujo": (0.5, 0.5, 0.0, 0.0),
    "emision": (0.0, 0.0, 0.0, 0.0),
}


def crear(raza, carpeta, res=RES):
    os.makedirs(carpeta, exist_ok=True)
    for nombre, valor in MAPAS.items():
        rgba = np.empty((res, res, 4), dtype=np.float32)
        rgba[:] = valor
        guardar_png(os.path.join(carpeta, "%s_%s.png" % (raza, nombre)), rgba)
        print("MAPA", nombre, valor)


if __name__ == "__main__":
    a = argumentos()
    if len(a) < 2:
        raise SystemExit("Uso: -- <raza> <carpeta_de_salida>")
    crear(a[0], os.path.abspath(a[1]))
