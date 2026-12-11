# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Junta las cajas de choque del apartamento A (apartamento_choques.txt, de apartamento_choques.py) y las del
# vestibulo del anillo (galeria_anillo_choques.txt, de recorrido_residencial.py) en game/src/AnilloChoques.cpp,
# con los sitios donde se llama a los elevadores de vuelta. Python normal, sin Blender:
#   python anillo_choques.py
# Los .txt van en los ejes del apartamento (X fachada, Y desde el ventanal, Z arriba); el .cpp, en los del
# cuerpo a pie (Humanoid.h): x = X, y = Z (arriba), z = Y.
import os

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.normpath(os.path.join(AQUI, "..", "..", ".."))
MODELOS = os.path.join(RAIZ, "game", "assets", "modelos")
# La hoja de la puerta del apartamento A se abre al llegar: no choca.
FUERA = ("gal_apto_1_hoja",)


def leer(nombre):
    cajas = []
    with open(os.path.join(MODELOS, nombre), encoding="utf-8") as f:
        for linea in f:
            p = linea.split()
            if not p or p[0].startswith("#") or any(p[0].startswith(x) for x in FUERA):
                continue
            cajas.append((p[0], [float(v) for v in p[1:7]]))
    return cajas


cajas = leer("apartamento_choques.txt") + leer("galeria_anillo_choques.txt")
porNombre = dict(cajas)
# La boca del vestibulo da al pasillo del anillo, que aun no esta hecho: se cierra con una caja.
jb, je = porNombre["gal_boca_jamba_b"], porNombre["gal_boca_jamba_e"]
cajas.append(("boca_cerrada", [jb[0] - 0.3, je[4], jb[2], jb[0], jb[1], jb[5]]))
suelo = porNombre["gal_suelo"]
cx, cy = (suelo[0] + suelo[3]) / 2, (suelo[1] + suelo[4]) / 2
llamadas = []
n = 0
while "gal_elevador_%d_hoja_b" % n in porNombre:
    b, e = porNombre["gal_elevador_%d_hoja_b" % n], porNombre["gal_elevador_%d_hoja_e" % n]
    x0, y0, x1, y1 = min(b[0], e[0]), min(b[1], e[1]), max(b[3], e[3]), max(b[4], e[4])
    mx, my = (x0 + x1) / 2, (y0 + y1) / 2
    # delante de la puerta, 0,8 m hacia el centro del vestibulo, por el eje fino de las hojas
    if x1 - x0 < y1 - y0:
        mx += 0.8 if cx > mx else -0.8
    else:
        my += 0.8 if cy > my else -0.8
    llamadas.append((mx, suelo[5], my))
    n += 1

L = ["// SPDX-License-Identifier: AGPL-3.0-only",
     "// Copyright (C) 2026 Chircoric",
     "// AnilloChoques.cpp - Lo escribe assets/modelos/pasillo/anillo_choques.py: no lo toques a mano.",
     "// Las cajas de choque del apartamento A y del vestibulo del anillo, en los ejes del cuerpo a pie (x = X del",
     "// apartamento, y arriba, z desde el ventanal; m), y donde se llama a cada elevador del vestibulo.",
     '#include "game/Recorrido.h"',
     "",
     "namespace game {",
     "",
     "namespace {",
     "",
     "constexpr BridgeSolidBox kSolids[] = {"]
for nombre, c in cajas:
    L.append("    {%.3f, %.3f, %.3f, %.3f, %.3f, %.3f},  // %s" % (c[0], c[2], c[1], c[3], c[5], c[4], nombre))
L += ["};", "", "const eps::Vec3d kCalls[] = {"]
for x, y, z in llamadas:
    L.append("    {%.3f, %.3f, %.3f}," % (x, y, z))
L += ["};", "", "}  // namespace", "",
      "std::span<const BridgeSolidBox> RingSolids() { return kSolids; }",
      "std::span<const eps::Vec3d> RingElevatorCalls() { return kCalls; }", "",
      "}  // namespace game", ""]
destino = os.path.join(RAIZ, "game", "src", "AnilloChoques.cpp")
with open(destino, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(L))
print("anillo: %d cajas, %d elevadores -> %s" % (len(cajas), len(llamadas), destino))
for l in llamadas:
    print("  llamada", l)
