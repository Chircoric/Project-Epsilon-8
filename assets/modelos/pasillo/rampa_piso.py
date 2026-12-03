# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Rampa que sube un piso entero (de una cubierta a la de arriba), con escalera y rampa libre.

Es la rampa de rampa.py con otras cifras: se ejecuta dentro de Blender con pasillo_prototipo.blend abierto y crea la
coleccion `rampa_piso`, en x = 42, con sus cajas `choque_rampa_piso_*`.

- Sube ALTURA_PISO = 4 m: los 3,45 m del pasillo mas 0,55 m de estructura entre cubiertas.
- La subida mide 20 m en planta (mas 2 m de llano a cada lado): la pendiente llega como mucho a
  pi/2 * 4 / 20 = 0,31 (17 grados) en el centro.
- 22 peldanos de 18 cm; las huellas miden unos 57 cm en el centro y se alargan hacia los extremos.
"""
import bpy

ALTURA_PISO = 4.0
PARAMS_RAMPA = {"nombre": "rampa_piso", "origen": (42.0, 0.0, 0.0), "subida": ALTURA_PISO, "largo": 20.0,
                "peldanos": 22}

RAMPA = bpy.path.abspath("//rampa.py")
exec(compile(open(RAMPA, encoding="utf-8").read(), RAMPA, "exec"), {"__name__": "__main__", "PARAMS_RAMPA": PARAMS_RAMPA})
