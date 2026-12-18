# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Recorrido del puente al apartamento A, con las piezas del catalogo (se ejecuta con pasillo_prototipo.blend).

Dos extremos, unidos por los elevadores residenciales (del eje al anillo):

- `recorrido_casco` (x = 600): lo que hay en la parte fija del casco. Va en los ejes del puente
  (assets/modelos/puente: X = x de la cubierta, Y = z de la cubierta, Z arriba con el suelo del puente en 0),
  desplazado 600 m en X para verlo junto al catalogo. Sale por una puerta nueva en la pared de popa del piso de
  arriba de la sala en T (y = -489,6, suelo a 5 m): `micro_puerta`, dos modulos del pasillo de referencia y el
  vestibulo de elevadores (`elevadores`, con su tramo de pasillo), parada «Eje».
- `galeria_anillo` (x = 460 al construirla): el vestibulo de llegada en el anillo, copia del de elevadores con la
  parada «Anillo» y puertas de apartamento de bolsillo en los muros de los lados. La del muro de estribor es la
  del apartamento A (abierta, piloto verde); las del muro de babor son de otros jugadores (cerradas por el
  sistema, `estado` = 2). Despues se lleva a los ejes del apartamento A (apartamento_a.py: X a lo largo de la
  fachada, Y desde el ventanal hasta la galeria, Z arriba), con su puerta sobre la puerta de entrada (x 8,85 a
  9,85, y = 30, entreplanta a 3 m).

Exporta game/assets/modelos/recorrido_casco.gltf (ejes del puente, sin el desplazamiento) y galeria_anillo.gltf
(ejes del apartamento), y las cajas de choque de cada uno en recorrido_casco_choques.txt y
galeria_anillo_choques.txt (una caja por linea: nombre x0 y0 z0 x1 y1 z1, en metros y en esos mismos ejes).
"""
import os
import math
import bpy
from mathutils import Vector, Matrix

SOLO_HERRAMIENTAS_ELEV = True
_EL = bpy.path.abspath("//elevadores.py")
exec(compile(open(_EL, encoding="utf-8").read(), _EL, "exec"))
T = Matrix.Translation

AQUI = os.path.dirname(bpy.data.filepath)
MODELOS = os.path.normpath(os.path.join(AQUI, "..", "..", "..", "game", "assets", "modelos"))

# ------------------------------------------------------------------------------------------- cifras del puente
VEST_Y1 = -498.0 + 0.4 + 8.0      # cara de dentro de la pared de popa de la sala en T (construir_puente.py)
VEST_FLOOR2 = 5.0                 # suelo del piso de arriba
WALL = 0.4
VER_X = 600.0                     # desplazamiento para verlo junto al catalogo

# ------------------------------------------------------------------------------------------- puertas del anillo
PUERTA_A = (2.5, 3.5)             # vano del apartamento A en el muro de estribor (y del vestibulo)
PUERTAS_BABOR = ((2.0, 3.0), (6.0, 7.0))
ALTO_PUERTA = 2.1                 # como la puerta de entrada del apartamento
# Del vestibulo (x, y, z) a los ejes del apartamento A: x del vestibulo -> -Y, y -> +X; el centro del muro de
# estribor (x = 7,1) cae en y = 30,16 (la cara de fuera del muro del apartamento) y el centro del vano (y = 3) en
# x = 9,35; el suelo, en la entreplanta (z = 3).
A_GIRO = Matrix(((0, 1, 0, 0), (-1, 0, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)))
A_DESDE = Vector((7.1, 3.0, 0.0))
A_HASTA = Vector((9.35, 30.16, 3.0))


def coleccion(nombre):
    col = bpy.data.collections.get(nombre)
    if col:
        for o in list(col.objects):
            bpy.data.objects.remove(o)
    else:
        col = bpy.data.collections.new(nombre)
        bpy.context.scene.collection.children.link(col)
    return col


def instancia(col, nombre, fuente, m):
    e = bpy.data.objects.new(nombre, None)
    e.instance_type = "COLLECTION"
    e.instance_collection = bpy.data.collections[fuente]
    e.matrix_world = m
    col.objects.link(e)
    return e


# =============================================================================================== el casco
RC_MODULOS = []                   # (nombre, matriz) de cada modulo de pasillo del casco


def recorrido_casco():
    col = coleccion("recorrido_casco")
    base = T((VER_X, 0.0, 0.0))
    y = VEST_Y1 + WALL                                   # cara de fuera de la pared de popa
    instancia(col, "rc_puerta_sala", "micro_puerta", base @ T((0.0, y, VEST_FLOOR2)))
    y += 1.0
    # el modulo 0 del pasillo de referencia, como lo copia pasillo_fuera (hospital.py), con sus modificadores
    mods = [o for o in bpy.data.objects if (o.name.endswith("_0") or o.name.endswith("_0_b")) and o.type == "MESH"
            and o.users_collection and o.users_collection[0].name == "pasillo_prototipo"]
    for k in range(2):
        m = base @ T((0.0, y + 2.0 * k, VEST_FLOOR2))
        RC_MODULOS.append(("rc_modulo_%d" % k, m))
        for src in mods:
            o = bpy.data.objects.new("rc_modulo_%d_%s" % (k, src.name), src.data)
            col.objects.link(o)
            o.matrix_world = m @ src.matrix_world
            o["modulo"] = k
            for md in src.modifiers:
                nm = o.modifiers.new(md.name, md.type)
                for p in ("width", "segments", "limit_method", "angle_limit", "harden_normals", "keep_sharp", "profile"):
                    if hasattr(md, p):
                        try:
                            setattr(nm, p, getattr(md, p))
                        except Exception:
                            pass
    y += 4.0
    # el vestibulo: su boca (y = 0) queda 2,2 m mas alla, tras el tramo de pasillo que trae (de -2,2 a -0,2)
    instancia(col, "rc_elevadores", "elevadores", base @ T((-400.0, y + 2.2, VEST_FLOOR2)))
    return col, y + 2.2


# =============================================================================================== el anillo
def carcasa_puertas(excl_babor, excl_estribor, excl_fondo, fondo):
    """La carcasa del hospital, con puertas de bolsillo en los muros de los lados."""
    vb = [(Y1 - b, Y1 - a, ALTO_PUERTA) for a, b in PUERTAS_BABOR]       # el de babor va de Y1 a Y0
    ve = [(PUERTA_A[0] - Y0, PUERTA_A[1] - Y0, ALTO_PUERTA)]
    MUROS = [
        fondo,
        ("muro_babor", (X0 - G / 2, Y1), (X0 - G / 2, Y0), G, vb, True),
        ("muro_estribor", (X1 + G / 2, Y0), (X1 + G / 2, Y1), G, ve, True),
    ]
    muros(MUROS, (X0 - G, X1 + G, Y0 - G, Y1 + G), MT["suelo"], MT["techo"])
    muro_boca()
    CARAS = [
        ((X0, Y0), X, Y, X1 - X0, [], (-X0, semiancho_aro())),
        ((X1, Y0), Y, -X, Y1 - Y0, list(excl_estribor)),
        ((X0, Y0), Y, X, Y1 - Y0, list(excl_babor)),
        ((X0, Y1), X, -Y, X1 - X0, list(excl_fondo)),
    ]
    cojines(CARAS, MT["cojin"], filas=FILAS)
    cornisa([(X0, X1, Y0, Y1)], MT["mueble"], hueco_boca=semiancho_aro(0.0)(Z_CORNISA))
    luz_area("luz_sala", (0, 3.5), 6.0, 5.0, 380, (1.0, 0.86, 0.72))
    o = luz_area("luz_techo", (0, 3.5), 7.4, 6.4, 220, (1.0, 0.82, 0.62), z=Z_CORNISA + 0.1)
    o.rotation_euler = (math.pi, 0, 0)
    pasillo_fuera()
    for i, (a, b) in enumerate(PUERTAS_BABOR):
        puerta_bolsillo("apto_%d" % (i + 2), (X0 - G / 2, Y1), (X0 - G / 2, Y0), G, Y1 - b, Y1 - a, ALTO_PUERTA)
    puerta_bolsillo("apto_1", (X1 + G / 2, Y0), (X1 + G / 2, Y1), G, PUERTA_A[0] - Y0, PUERTA_A[1] - Y0, ALTO_PUERTA)


def galeria_anillo():
    global X0, X1, Y0, Y1, ALTO, VAR, ELEVADORES, DESTINOS, AP, FONDO_CAB, SEMI_CAB, SEMI_HUECO
    v = VARIANTES["residencial"]
    VAR, ELEVADORES, DESTINOS, AP = "residencial", v["elevadores"], ("Anillo", "Eje"), v["ap"]
    FONDO_CAB, SEMI_CAB, SEMI_HUECO = v["fondo_cab"], v["semi_cab"], v["semi_hueco"]
    X0, X1, Y0, Y1, ALTO = -7.0, 7.0, 0.0, 9.0, 3.6
    modulo("galeria_anillo", "gal_", 460.0)
    vanos = [(xc - AP - X0 + G, xc + AP - X0 + G, HP) for xc in ELEVADORES]
    fondo = ("muro_fondo", (X0 - G, Y1 + G / 2), (X1 + G, Y1 + G / 2), G, vanos, False)
    excl = [(xc - AP - 0.15 - X0, xc + AP + 0.45 - X0) for xc in ELEVADORES]
    # sin cojines delante de las puertas ni de sus lectores (a la derecha del vano, mirando desde la sala)
    excl_e = [(PUERTA_A[0] - 0.12, PUERTA_A[1] + 0.36)]
    excl_b = [(a - 0.36, b + 0.12) for a, b in PUERTAS_BABOR]
    carcasa_puertas(excl_b, excl_e, excl, fondo)
    for x in (-4.6, 4.6):
        luz_area("luz_lado_%d" % (x > 0), (x, 4.5), 4.0, 6.0, 320, (1.0, 0.86, 0.72))
    for n, xc in enumerate(ELEVADORES):
        rellano(n, xc)
        hueco(n, xc)
        cabina(n, xc)
    banco_central()
    techo_acolchado_elev()
    for o in COL.objects:
        if o.type == "LIGHT" and o.parent is None and o.location.z > ALTO - 0.15:
            o.location.z = ALTO - 0.2
    rotulo_vestibulo()
    camara_sala(0.0, 0.8, 0)
    for n in range(len(ELEVADORES)):
        animar(n)
    # la puerta del apartamento A, abierta; las de los demas, cerradas por el sistema
    for o in COL.objects:
        if o.name.startswith("gal_apto_") and o.name.endswith("_piloto"):
            o["estado"] = 0 if o.name.startswith("gal_apto_1_") else 2
    return COL


# =============================================================================================== exportar
def choques_de(prefijo):
    return [o for o in bpy.data.collections["choques"].objects if o.name.startswith("choque_" + prefijo)]


def caja_mundo(o, m):
    pts = [m @ (o.matrix_world @ Vector(c)) for c in o.bound_box]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    return lo, hi


def escribir_choques(ruta, cajas):
    with open(ruta, "w", encoding="utf-8", newline="\n") as f:
        f.write("# Cajas de choque (recorrido_residencial.py): nombre x0 y0 z0 x1 y1 z1, en metros\n")
        for nombre, lo, hi in cajas:
            f.write("%s %.3f %.3f %.3f %.3f %.3f %.3f\n" % (nombre, lo.x, lo.y, lo.z, hi.x, hi.y, hi.z))


def exportar(objs, ruta):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.hide_set(False)
        o.hide_viewport = False
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.gltf(filepath=ruta, export_format="GLTF_SEPARATE", use_selection=True, export_apply=True,
                              export_yup=True, export_lights=False, export_cameras=False, export_animations=False)


def alumbra(nombre):
    """Las piezas que dan luz en el juego: el que lleve «lampara» en el nombre es una luz (BuildInteriorModel)."""
    # una por modulo (la franja del techo de su lado _0) y la cornisa del vestibulo: mas, y el pasillo deslumbra
    return "marco" not in nombre and not nombre.endswith("_b") and any(k in nombre for k in ("luz_techo", "cornisa_luz"))


def realizar(col):
    """Copia real de lo que hay en col (las instancias de coleccion se deshacen), en una coleccion aparte."""
    tmp = coleccion(col.name + "_export")
    for e in col.objects:
        if e.instance_type == "COLLECTION" and e.instance_collection:
            for src in e.instance_collection.all_objects:
                if src.type != "MESH" or src.hide_render:
                    continue
                o = src.copy()
                o.data = src.data
                o.parent = None
                tmp.objects.link(o)
                o.matrix_world = e.matrix_world @ src.matrix_world
                o.name = e.name + ("_lampara_" if alumbra(src.name) else "_") + src.name
        elif e.type == "MESH":
            o = e.copy()
            o.parent = None
            tmp.objects.link(o)
            o.matrix_world = e.matrix_world.copy()
            if alumbra(e.name):
                o.name = "rc_lampara_" + e.name[3:]
    return tmp


def exportar_casco(col):
    tmp = realizar(col)
    vuelta = T((-VER_X, 0.0, 0.0))
    for o in tmp.objects:
        o.matrix_world = vuelta @ o.matrix_world
    exportar(list(tmp.objects), os.path.join(MODELOS, "recorrido_casco.gltf"))
    # choques: los del vestibulo (choque_elev_*) y los del modulo de referencia, en cada sitio donde se pusieron
    cajas = []
    for e in col.objects:
        if e.instance_type != "COLLECTION":
            continue
        m = vuelta @ e.matrix_world
        if e.instance_collection.name == "elevadores":
            for c in choques_de("elev_"):
                lo, hi = caja_mundo(c, m @ T((0.0, 0.0, 0.0)))
                cajas.append((e.name + "_" + c.name[7:], lo, hi))
    for nombre, mm in RC_MODULOS:
        # las cajas del pasillo de referencia (choque_suelo, _pared_*, _techo) cortadas a un modulo de 2 m
        for parte, lo, hi in (("suelo", (-2.0, 0.0, -0.4), (2.0, 2.0, 0.0)), ("pared_estribor", (1.62, 0.0, 0.0), (2.45, 2.0, 3.0)),
                              ("pared_babor", (-2.45, 0.0, 0.0), (-1.62, 2.0, 3.0)), ("techo", (-2.0, 0.0, 3.05), (2.0, 2.0, 3.8))):
            a, b = vuelta @ mm @ Vector(lo), vuelta @ mm @ Vector(hi)
            cajas.append((nombre + "_" + parte, Vector(map(min, a, b)), Vector(map(max, a, b))))
    # la puerta de la sala en T (micro_puerta, de 1 m): suelo, techo y jambas hasta el vano de 2,2 m
    y0 = VEST_Y1 + WALL
    for parte, lo, hi in (("suelo", (-2.0, y0, VEST_FLOOR2 - 0.4), (2.0, y0 + 1.0, VEST_FLOOR2)),
                          ("jamba_b", (-2.45, y0, VEST_FLOOR2), (-1.1, y0 + 1.0, VEST_FLOOR2 + 3.0)),
                          ("jamba_e", (1.1, y0, VEST_FLOOR2), (2.45, y0 + 1.0, VEST_FLOOR2 + 3.0)),
                          ("techo", (-2.0, y0, VEST_FLOOR2 + 2.8), (2.0, y0 + 1.0, VEST_FLOOR2 + 3.8))):
        cajas.append(("rc_puerta_sala_" + parte, Vector(lo), Vector(hi)))
    escribir_choques(os.path.join(MODELOS, "recorrido_casco_choques.txt"), cajas)
    # el mismo juego de cajas para el juego, en los ejes de la cubierta (x, arriba, z), y donde se llama a cada
    # elevador: ante su puerta, a 0,8 m del muro del fondo (y = 9 del vestibulo)
    yv = [e for e in col.objects if e.instance_type == "COLLECTION" and e.instance_collection.name == "elevadores"][0]
    ov = vuelta @ yv.matrix_world @ Vector((400.0, 0.0, 0.0))
    llamadas = [(ov.x + xc, ov.z, ov.y + 9.0 - 0.8) for xc in VARIANTES["residencial"]["elevadores"]]
    cpp = os.path.normpath(os.path.join(AQUI, "..", "..", "..", "game", "src", "RecorridoChoques.cpp"))
    with open(cpp, "w", encoding="utf-8", newline="\n") as f:
        f.write("// SPDX-License-Identifier: AGPL-3.0-only\n// Copyright (C) 2026 Chircoric\n")
        f.write("// RecorridoChoques.cpp - GENERADO por assets/modelos/pasillo/recorrido_residencial.py: no se edita a mano.\n")
        f.write("// Lo que choca del recorrido del casco (puerta de la sala en T, pasillo y vestibulo de elevadores) y donde se\n")
        f.write("// llama a cada elevador, en los ejes de la cubierta (m).\n")
        f.write('#include "game/Recorrido.h"\n\n#include <array>\n\nnamespace game {\n\nnamespace {\n\n')
        f.write("constexpr std::array<BridgeSolidBox, %d> kSolids{{\n" % len(cajas))
        for nombre, lo, hi in cajas:
            f.write("    {%.3f, %.3f, %.3f, %.3f, %.3f, %.3f},  // %s\n" % (lo.x, lo.z, lo.y, hi.x, hi.z, hi.y, nombre))
        f.write("}};\n\nconstexpr std::array<eps::Vec3d, %d> kCalls{{\n" % len(llamadas))
        for x, yy, z in llamadas:
            f.write("    {%.3f, %.3f, %.3f},\n" % (x, yy, z))
        f.write("}};\n\n}  // namespace\n\n")
        f.write("std::span<const BridgeSolidBox> RouteSolids() { return kSolids; }\n\n")
        f.write("std::span<const eps::Vec3d> RouteElevatorCalls() { return kCalls; }\n\n}  // namespace game\n")
    for o in list(tmp.objects):
        bpy.data.objects.remove(o)
    bpy.data.collections.remove(tmp)
    return len(cajas)


def exportar_anillo(col):
    m = T(A_HASTA) @ A_GIRO @ T(-A_DESDE) @ T((-460.0, 0.0, 0.0))
    tmp = coleccion("galeria_anillo_export")
    for src in col.objects:
        if src.type != "MESH" or src.hide_render:
            continue
        o = src.copy()
        o.parent = None
        tmp.objects.link(o)
        o.matrix_world = m @ src.matrix_world
    exportar(list(tmp.objects), os.path.join(MODELOS, "galeria_anillo.gltf"))
    cajas = []
    for c in choques_de("gal_"):
        lo, hi = caja_mundo(c, m)
        cajas.append((c.name[7:], lo, hi))
    escribir_choques(os.path.join(MODELOS, "galeria_anillo_choques.txt"), cajas)
    for o in list(tmp.objects):
        bpy.data.objects.remove(o)
    bpy.data.collections.remove(tmp)
    return len(cajas)


casco, y_boca = recorrido_casco()
anillo = galeria_anillo()
n_casco = exportar_casco(casco)
n_anillo = exportar_anillo(anillo)
print("recorrido: casco con %d choques (boca del vestibulo en y = %.2f), anillo con %d choques" % (n_casco, y_boca, n_anillo))
