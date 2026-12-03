# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Exporta el puente desde puente.blend tal como este, tambien despues de editarlo a mano en Blender:
#   - la coleccion «puente» (todas sus mallas, con sus modificadores aplicados) -> game/assets/modelos/puente.gltf,
#     con sus imagenes en texturas_puente/ (se copian tambien los mapas _normal y _orm de assets/modelos/puente/texturas);
#   - la coleccion «choques»: cada trozo suelto de sus mallas es una caja de choque (su caja alineada) ->
#     game/src/PuenteChoques.cpp;
#   - la coleccion «sitios»: los vacios «asiento_NNN» son las sillas de puesto que coloca el juego (su posicion es el pie
#     de la silla; su giro en Z, hacia donde mira quien se sienta; la propiedad «tipo», 0 puesto o 1 artillero) y
#     «sitio_silla», «sitio_aparecer», «sitio_pilotaje» y «sitio_armas», los sitios con nombre.
# La coleccion «cortes» guarda los objetos de las booleanas: no se exporta.
#
# Uso: con puente.blend abierto, ejecutar este archivo (pestaña Scripting), o
#      blender --background puente.blend --python exportar_puente.py
# Ejes: los de construir_puente.py (X = x de la cubierta, Y = z de la cubierta, Z arriba).
import math
import os
import shutil

import bpy

AQUI = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() and __file__ else os.path.dirname(bpy.data.filepath)
RAIZ = os.path.normpath(os.path.join(AQUI, "..", "..", ".."))
GLTF = os.path.join(RAIZ, "game", "assets", "modelos", "puente.gltf")
CPP = os.path.join(RAIZ, "game", "src", "PuenteChoques.cpp")
TEXTURAS = os.path.join(AQUI, "texturas")


def cajas_de_choque():
    """Una caja (x0, y0, z0, x1, y1, z1, en ejes de Blender) por cada trozo suelto de las mallas de «choques»."""
    out = []
    coll = bpy.data.collections.get("choques")
    if not coll:
        return out
    for ob in coll.all_objects:
        if ob.type != "MESH":
            continue
        me = ob.data
        mw = ob.matrix_world
        n = len(me.vertices)
        parent = list(range(n))

        def find(a):
            while parent[a] != a:
                parent[a] = parent[parent[a]]
                a = parent[a]
            return a
        for e in me.edges:
            a, b = find(e.vertices[0]), find(e.vertices[1])
            if a != b:
                parent[a] = b
        groups = {}
        for v in me.vertices:
            p = mw @ v.co
            g = groups.setdefault(find(v.index), [p.x, p.y, p.z, p.x, p.y, p.z])
            g[0], g[1], g[2] = min(g[0], p.x), min(g[1], p.y), min(g[2], p.z)
            g[3], g[4], g[5] = max(g[3], p.x), max(g[4], p.y), max(g[5], p.z)
        out += [tuple(g) for g in groups.values() if g[3] - g[0] > 1e-4 and g[4] - g[1] > 1e-4 and g[5] - g[2] > 1e-4]
    return out


def sitios():
    seats, spots = [], {}
    coll = bpy.data.collections.get("sitios")
    if coll:
        for ob in sorted(coll.all_objects, key=lambda o: o.name):
            p = ob.matrix_world.translation
            if ob.name.startswith("asiento_"):
                face = -ob.matrix_world.to_euler().z  # el giro en Z de Blender lleva +Y a (-sen, cos): rumbo = -giro
                seats.append((p.x, p.y, p.z, math.atan2(math.sin(face), math.cos(face)), int(ob.get("tipo", 0))))
            elif ob.name.startswith("sitio_"):
                spots[ob.name[6:]] = (p.x, p.y, p.z)
    return seats, spots


def escribir_cpp(solids, seats, spots, ruta=CPP):
    lines = [
        "// SPDX-License-Identifier: AGPL-3.0-only",
        "// Copyright (C) 2026 Chircoric",
        "// PuenteChoques.cpp - GENERADO por assets/modelos/puente/exportar_puente.py desde puente.blend: no se edita a mano.",
        "// Las cajas de choque de los muebles del puente, sus sillas de puesto y sus sitios con nombre, en los ejes de la",
        "// cubierta (m).",
        '#include "game/PuenteChoques.h"',
        "",
        "#include <array>",
        "",
        "namespace game {",
        "",
        "namespace {",
        "",
        "constexpr std::array<BridgeSolidBox, %d> kSolids{{" % len(solids),
    ]
    for x0, y0, z0, x1, y1, z1 in solids:  # Blender (X, Y, Z) -> cubierta (x, y arriba, z)
        lines.append("    {%.3f, %.3f, %.3f, %.3f, %.3f, %.3f}," % (x0, z0, y0, x1, z1, y1))
    lines += ["}};", "", "constexpr std::array<BridgeSeat, %d> kSeats{{" % len(seats)]
    for x, y, z, face, kind in seats:
        lines.append("    {%.3f, %.3f, %.3f, %.4f, %d}," % (x, z, y, face, kind))
    lines += ["}};", "", "}  // namespace", "",
              "std::span<const BridgeSolidBox> BridgeFurnitureSolids() { return kSolids; }",
              "std::span<const BridgeSeat> BridgeSeats() { return kSeats; }", ""]

    def v(name):
        x, y, z = spots.get(name, (0.0, 0.0, 0.0))
        return "{%.3f, %.3f, %.3f}" % (x, z, y)
    lines += ["const BridgeFurnitureSpots& BridgeSpots() {",
              "    static const BridgeFurnitureSpots spots{%s, %s, %s, %s};" % (v("silla"), v("aparecer"), v("pilotaje"), v("armas")),
              "    return spots;", "}", "", "}  // namespace game", ""]
    with open(ruta, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))


def exportar_gltf(ruta=GLTF):
    coll = bpy.data.collections.get("puente")
    bpy.ops.object.select_all(action="DESELECT")
    for ob in (coll.all_objects if coll else bpy.context.scene.objects):
        if ob.type == "MESH" and not ob.name.startswith("_"):
            ob.hide_set(False)
            ob.select_set(True)
    bpy.ops.export_scene.gltf(filepath=ruta, export_format="GLTF_SEPARATE", export_apply=True, export_yup=True,
                              export_lights=False, export_cameras=False, use_selection=True,
                              export_texture_dir="texturas_puente", export_image_format="AUTO")
    destino = os.path.join(os.path.dirname(ruta), "texturas_puente")
    if os.path.isdir(TEXTURAS):
        for f in os.listdir(TEXTURAS):
            if f.endswith(".png"):
                shutil.copy2(os.path.join(TEXTURAS, f), os.path.join(destino, f))


def exportar(gltf=GLTF, cpp=CPP):
    solids = cajas_de_choque()
    seats, spots = sitios()
    escribir_cpp(solids, seats, spots, cpp)
    exportar_gltf(gltf)
    print("puente exportado: %d cajas de choque, %d sillas, sitios %s" % (len(solids), len(seats), sorted(spots)))


if __name__ in ("__main__", "<run_path>"):
    exportar()
