# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# El puente grande de la nave inicial (estilo humano), modelado en Blender. Es la unica fuente de lo que se ve y de
# lo que choca dentro de la sala: escribe game/assets/modelos/puente.gltf y game/src/PuenteChoques.cpp (las cajas
# de choque de los muebles y los sitios con nombre). Las paredes, el suelo, el ventanal y la esclusa siguen en
# game/src/BridgeDeck.cpp, con las mismas cifras de abajo (HALF, TOP, REAR, la curva del cristal).
#
# Trazado: un anfiteatro hexagonal que baja de popa a proa. Desde la zona de popa (la puerta y la esclusa, a nivel
# del suelo) se suben ocho peldanos hasta la grada mas alta; de ahi, cuatro gradas de puestos bajan en hexagonos
# concentricos hasta el foso del pilotaje, al pie del ventanal. La isla del capitan es una torre hexagonal en medio,
# con una sala de mantenimiento dentro (se entra por la calle central, desde el foso) y la silla arriba.
#
# Estilo: sala de mando industrial. Chapa con relieve, consolas como portatiles gruesos y blindados, cada pantalla
# con una interfaz distinta (atlas de texturas_puente.py), sillas acolchadas, barandillas de celosia, franjas de
# aviso, drenajes y rejillas, boveda de paneles hexagonales con tragaluz y ventanales a los costados.
#
# Ejes: X = x de la cubierta (estribor +X), Y = z de la cubierta (la proa hacia -Y; el ventanal esta en
# Y = -538,6), Z arriba con el suelo del puente en 0. Metros. Los mismos que construir_interior.py.
# Las piezas «lampara...» alumbran en el juego. Los nombres de material deciden la textura (SurfaceOf); los que
# llevan imagen la traen en texturas_puente/.
#
# Uso: blender --background --python construir_puente.py -- <destino.gltf> [<archivo.blend>] [<carpeta de vistas>]
#      (en un Blender abierto: exec del archivo con ARGS = [...]).
import math
import os
import sys

import bpy
import bmesh
from mathutils import Matrix, Vector

AQUI = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else os.path.dirname(os.path.abspath(bpy.data.texts[0].filepath))
RAIZ = os.path.normpath(os.path.join(AQUI, "..", "..", ".."))
TEXTURAS = os.path.join(AQUI, "texturas")

# --- Cifras de la sala (repetidas en BridgeDeck.cpp) -------------------------------------------
HALF, TOP, REAR = 27.1, 11.2, -498.0   # el cristal llega hasta los montantes de x = +-27,1 de la nave
WALL, FLOOR = 0.4, 0.4
PARAPET = 0.9
LOCK_Z, LOCK_HALF, DOOR_H = -505.0, 1.7, 3.4
LOCK_DOOR0, LOCK_DOOR1 = LOCK_Z - 1.5, LOCK_Z + 1.5
BACK_DOOR, BACK_DOOR_H = 2.0, 3.2
MULLIONS = [-17.4, -6.4, 6.4, 17.4]
TRANSOMS = [3.4, 7.4]

# --- Muebles (de aqui sale PuenteChoques.cpp) ---------------------------------------------------
PLATFORM_Z, CHAIR_Z, HELM_Z = -517.0, -516.2, -531.0
RING_R, RING_TOP = 7.0, 3.15            # la isla: radio del hexagono y suelo de los artilleros
CAP_R, CAP_TOP = 3.2, 3.5               # el hexagono de la silla, un escalon mas alto
ROOM_R, ROOM_H = 5.9, 2.5               # la sala de mantenimiento dentro de la isla
ISLAND_DOOR, ISLAND_DOOR_H = 0.7, 2.2   # media anchura y alto de su puerta, en la cara de proa
STAIR_Z0, RISE, RUN, WALK_HALF, STEPS = -502.0, 0.35, 0.4, 1.2, 9
STAIR_END = STAIR_Z0 - RUN * STEPS
WALK_END = -511.5
PODIUM_Z0, PODIUM_Z1, PODIUM_H, PODIUM_HALF = -533.0, -528.2, 0.7, 8.0
GUNNER_ANGLES = [55.0, 95.0, 135.0, -55.0, -95.0, -135.0]
GUNNER_SEAT_R, GUNNER_DESK_R, GUNNER_DESK_TOP = 4.6, 5.4, 0.85
# El anfiteatro: hexagonos de lado plano a popa con centro en (0, CY). La distancia hexagonal (hexdist) de 13 a 29 m
# son cuatro gradas de 4 m (dos peldanos de 0,4 m y una losa), de 0,7 a 2,8 m; de 29 a 31,8, siete peldanos que
# bajan a la zona de popa. Mas cerca de 13 m, el foso del pilotaje; la calle central (|x| < 2) sigue a ras de suelo
# del foso a la puerta de la isla.
CY, A0, BAND, TIERS = -540.0, 13.0, 4.0, 4
AISLE = 2.0
ISLAND_FRONT = PLATFORM_Z - RING_R * 0.8660254
REAR_STEPS = A0 + BAND * TIERS            # 29: empiezan los peldanos de popa
REAR_FLOOR = REAR_STEPS + 7 * RUN          # 31,8: la zona de popa, a nivel del suelo
GLASS_GAP = 0.7                            # m que quedan entre una grada y el cristal, a su altura
# El camino marcado de popa a la sala de la isla, por los dos lados (x espejada): sube los peldanos de popa, baja las
# gradas por el costado de la isla y entra en la calle central por el peldano que la bordea junto a la puerta.
CAMINO = [(4.0, -505.4), (5.2, -509.6), (8.8, -512.2), (8.8, -520.4), (4.6, -524.6), (1.6, -524.6), (0.0, -524.6)]
AISLE_STEP_Y = (-525.3, -523.9)           # el peldano de la grada 1 a la calle, a los dos lados
# La sala en T tras la puerta de popa (BridgeDeck.h kBridgeVestibule): dos pisos, con dos ventanas sobre el puente; de
# ella salen el pasillo de la nave (por popa), una escalera con puerta de autorizacion al piso de arriba y, a los lados,
# dos tuneles con ventanales que llevan a sendas esclusas al exterior, con puertas estancas en cada tramo.
VEST_Y0, VEST_Y1, VEST_X = REAR + WALL, REAR + WALL + 8.0, 12.0   # la barra de la T
VEST_STEM, VEST_LEN = 2.0, 14.4            # media anchura del pasillo que sale por popa; de REAR al primer tramo
VEST_FLOOR2, VEST_SLAB, VEST_TOP = 5.0, 0.4, 9.4   # suelo del piso de arriba, grosor de la losa, techo de arriba
TUN_Y0, TUN_Y1, TUN_H, TUN_X = -495.2, -492.0, 3.4, 30.0   # los tuneles; la esclusa va de TUN_X a LOCK_OUT
LOCK_OUT = 36.0
VEST_WINDOWS = [(-10.5, -5.5), (5.5, 10.5)]   # las ventanas del piso de arriba sobre el puente (x), de 5,6 a 8,4 m
STAIR_X0, STAIR_STEPS, STAIR_RUN = 3.0, 14, 0.3   # la escalera al piso de arriba, contra la pared de popa


def dist_camino(x, y):
    best = 1e9
    for sx in (-1, 1):
        for i in range(len(CAMINO) - 1):
            ax, ay = CAMINO[i][0] * sx, CAMINO[i][1]
            bx, by = CAMINO[i + 1][0] * sx, CAMINO[i + 1][1]
            dx, dy = bx - ax, by - ay
            t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
            best = min(best, math.hypot(x - ax - dx * t, y - ay - dy * t))
    return best


# --- La boveda: la cara de dentro de puente_cupula, 1 m por debajo de la de fuera -----------------
DOME_X0, DOME_Z0, DOME_STEP = 0.0, -528.0, 2.0
DOME = [
    [59.96, 60.01, 59.88, 59.58, 59.33, 58.98, 58.45, 57.78, 56.91, 55.83, 54.41, 51.99, 49.18, 42.84, 0.0, 0.0, 0.0, 0.0],
    [61.07, 61.09, 60.94, 60.61, 60.36, 59.99, 59.44, 58.9, 58.31, 57.3, 55.98, 54.75, 52.11, 48.87, 41.03, 0.0, 0.0, 0.0],
    [62.28, 62.3, 62.14, 61.8, 61.5, 61.05, 60.44, 59.91, 59.29, 58.51, 57.5, 56.25, 54.77, 51.74, 48.39, 0.0, 0.0, 0.0],
    [63.49, 63.5, 63.34, 63.0, 62.7, 62.22, 61.57, 60.97, 60.28, 59.47, 58.65, 57.69, 56.21, 54.47, 51.33, 47.71, 0.0, 0.0],
    [64.7, 64.7, 64.54, 64.2, 63.88, 63.39, 62.73, 62.12, 61.34, 60.42, 59.63, 58.75, 57.61, 55.89, 54.02, 50.57, 45.17, 0.0],
    [65.49, 65.53, 65.43, 65.2, 65.05, 64.55, 63.9, 63.25, 62.45, 61.51, 60.62, 59.69, 58.63, 57.33, 55.68, 53.16, 49.22, 0.0],
    [66.16, 66.19, 66.09, 65.86, 65.7, 65.39, 64.99, 64.38, 63.55, 62.61, 61.68, 60.62, 59.53, 58.47, 57.04, 55.15, 51.81, 47.74],
    [66.83, 66.84, 66.74, 66.53, 66.35, 66.04, 65.64, 65.27, 64.66, 63.71, 62.74, 61.64, 60.45, 59.4, 58.23, 56.45, 54.32, 50.52],
    [67.5, 67.5, 67.39, 67.2, 66.99, 66.67, 66.29, 65.9, 65.37, 64.81, 63.81, 62.67, 61.46, 60.3, 59.11, 57.75, 55.67, 52.99],
    [67.98, 68.0, 67.92, 67.79, 67.64, 67.31, 66.95, 66.53, 65.99, 65.46, 64.87, 63.69, 62.48, 61.24, 59.95, 58.61, 57.01, 54.91],
    [68.4, 68.42, 68.34, 68.21, 68.08, 67.84, 67.6, 67.17, 66.61, 66.09, 65.47, 64.72, 63.51, 62.22, 60.8, 59.47, 58.17, 56.15],
    [68.82, 68.84, 68.75, 68.64, 68.49, 68.24, 68.04, 67.73, 67.24, 66.7, 66.06, 65.32, 64.53, 63.2, 61.73, 60.33, 58.99, 57.4],
    [69.25, 69.26, 69.17, 69.06, 68.91, 68.66, 68.44, 68.12, 67.77, 67.31, 66.65, 65.92, 65.2, 64.14, 62.67, 61.24, 59.79, 58.32],
    [69.73, 69.72, 69.62, 69.49, 69.31, 69.08, 68.84, 68.51, 68.18, 67.81, 67.23, 66.52, 65.77, 64.92, 63.6, 62.14, 60.59, 59.05],
    [70.25, 70.24, 70.14, 70.0, 69.78, 69.51, 69.25, 68.9, 68.58, 68.19, 67.71, 67.12, 66.34, 65.46, 64.54, 63.02, 61.41, 59.79],
    [70.78, 70.76, 70.65, 70.51, 70.28, 70.01, 69.69, 69.31, 68.97, 68.56, 68.1, 67.65, 66.89, 66.0, 65.16, 63.9, 62.24, 60.56],
    [71.3, 71.28, 71.17, 71.02, 70.78, 70.51, 70.17, 69.76, 69.36, 68.93, 68.49, 68.01, 67.43, 66.56, 65.68, 64.72, 63.06, 61.4],
    [71.83, 71.8, 71.69, 71.53, 71.28, 71.0, 70.64, 70.24, 69.8, 69.3, 68.87, 68.37, 67.8, 67.11, 66.2, 65.2, 63.9, 62.23],
]
FLOOR_GLTF = 51.0
SKY_X, SKY_Y0, SKY_Y1 = 17.4, -519.0, -501.0
SKY_XS = [-17.4, -11.9, -6.4, 0.0, 6.4, 11.9, 17.4]
SKY_YS = [-519.0, -516.0, -513.0, -510.0, -507.0, -504.0, -501.0]
RIBS = [-507.0, -501.0]   # cuadernas (mas a proa, el cristal llega a los costados)
SIDE_BAYS = []  # sin ventanales en los costados: detras esta el casco; la vista lateral la da el cristal curvo
SIDE_SILL = 4.0                                    # m: el alfeizar de los ventanales de los costados
# Las tres pantallas de las camaras de la nave, colgadas de la boveda ante el tragaluz (BridgeScreenMark).
CAMERAS = [(-7.0, 9.0, -523.3), (0.0, 9.0, -523.3), (7.0, 9.0, -523.3)]
CAM_W, CAM_H = 2.8, 1.6


def dome(x, y):
    ax = min(abs(x), DOME_X0 + DOME_STEP * 17 - 1e-6)
    yy = min(max(y, DOME_Z0), DOME_Z0 + DOME_STEP * 17 - 1e-6)
    i, j = int(ax / DOME_STEP), int((yy - DOME_Z0) / DOME_STEP)
    fx, fy = ax / DOME_STEP - i, (yy - DOME_Z0) / DOME_STEP - j
    a, b = DOME[j][i] * (1 - fx) + DOME[j][i + 1] * fx, DOME[j + 1][i] * (1 - fx) + DOME[j + 1][i + 1] * fx
    return a * (1 - fy) + b * fy


def roof(x, y):
    return max(TOP, dome(x, y) - FLOOR_GLTF - 1.0)


def glass_y(x, up):
    t = min(max(up / TOP, 0.0), 1.0)
    a, b = 53.0 - 4.5 * t, 95.55 - 13.78 * t
    k = 1.0 - (x / a) ** 2
    return -443.0 - b * math.sqrt(max(k, 0.0))


def hex_poly(cy, r, cx=0.0):
    return [(cx + r * math.cos(i * math.pi / 3), cy + r * math.sin(i * math.pi / 3)) for i in range(6)]


def in_hex(x, y, cy, r):
    dy = abs(y - cy)
    return dy <= r * 0.8660254 and 0.8660254 * abs(x) + 0.5 * dy <= r * 0.8660254


def hexdist(x, y):
    dy = y - CY
    return max(dy, 0.8660254 * abs(x) + 0.5 * dy)


def tier_h(x, y):
    """Altura del suelo de las gradas en (x, y), 0 donde es el suelo de la sala."""
    if abs(x) >= HALF or y >= REAR:
        return 0.0
    if abs(x) < AISLE and y < PLATFORM_Z:  # la calle central, del foso hasta dentro de la isla
        return 0.0
    if AISLE <= abs(x) < AISLE + RUN and AISLE_STEP_Y[0] <= y <= AISLE_STEP_Y[1]:
        return RISE  # el peldano que baja de la grada 1 a la calle, junto a la puerta de la sala
    if in_hex(x, y, PLATFORM_Z, RING_R - 0.31):  # dentro de la isla (su sala) no hay gradas
        return 0.0
    d = hexdist(x, y)
    h = 0.0
    if A0 <= d < REAR_STEPS:
        k = int((d - A0) / BAND)
        h = 0.7 * (k + 1) - (RISE if d - (A0 + k * BAND) < RUN else 0.0)
    elif REAR_STEPS <= d < REAR_FLOOR:
        h = 0.7 * TIERS - RISE * (int((d - REAR_STEPS) / RUN) + 1)
    if h > 0 and y < glass_y(x, h) + GLASS_GAP:
        return 0.0
    return round(h, 4)


def tier_of(h):
    return int(round(h / 0.7)) - 1


# --- Escena y materiales ---------------------------------------------------------------------
if bpy.app.background:
    bpy.ops.wm.read_factory_settings(use_empty=True)
else:
    for coll in (bpy.data.objects, bpy.data.meshes, bpy.data.materials, bpy.data.lights, bpy.data.cameras):
        for item in list(coll):
            coll.remove(item)
scene = bpy.context.scene
MATS = {}
SOLIDS = []      # cajas de choque, en ejes de Blender: (x0, y0, z0, x1, y1, z1)
SPOTS = {}       # sitios con nombre
SEATS = []       # sillas de puesto que coloca el juego: (x, y, z, rumbo, tipo 0 puesto / 1 artillero)


def solido(lo, hi):
    SOLIDS.append((min(lo[0], hi[0]), min(lo[1], hi[1]), min(lo[2], hi[2]), max(lo[0], hi[0]), max(lo[1], hi[1]), max(lo[2], hi[2])))


def imagen(nombre):
    ruta = os.path.join(TEXTURAS, nombre + ".png")
    img = bpy.data.images.get(nombre + ".png") or bpy.data.images.load(ruta, check_existing=True)
    img.name = nombre + ".png"
    if not nombre.endswith("_color"):
        img.colorspace_settings.name = "Non-Color"
    return img


def mat(name, color, emit=0.0, rough=0.5, metal=0.3, tex=None, emit_tex=False, normal=False):
    if name in MATS:
        return MATS[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if tex:
        ti = nt.nodes.new("ShaderNodeTexImage")
        ti.image = imagen(tex + "_color")
        nt.links.new(ti.outputs["Color"], bsdf.inputs["Base Color"])
        if emit_tex:
            nt.links.new(ti.outputs["Color"], bsdf.inputs["Emission Color"])
            bsdf.inputs["Emission Strength"].default_value = emit
        if normal and os.path.exists(os.path.join(TEXTURAS, tex + "_normal.png")):
            tn = nt.nodes.new("ShaderNodeTexImage")
            tn.image = imagen(tex + "_normal")
            nm = nt.nodes.new("ShaderNodeNormalMap")
            nt.links.new(tn.outputs["Color"], nm.inputs["Color"])
            nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    elif emit > 0:
        bsdf.inputs["Emission Color"].default_value = (*color, 1.0)
        bsdf.inputs["Emission Strength"].default_value = emit
    MATS[name] = m
    return m


CASCO = mat("casco", (0.52, 0.55, 0.60), rough=0.42)
PANEL = mat("panel", (0.68, 0.70, 0.74), rough=0.38)
OSCURO = mat("oscuro", (0.17, 0.18, 0.21), rough=0.5)
CARCASA = mat("carcasa", (0.34, 0.36, 0.40), rough=0.6)
METAL = mat("metal", (0.66, 0.68, 0.72), rough=0.3, metal=0.9)
PERNO = mat("perno", (0.50, 0.52, 0.55), rough=0.35, metal=0.9)
REJILLA = mat("rejilla", (0.36, 0.37, 0.40), rough=0.5, metal=0.8)
CHAPA = mat("chapa", (0.44, 0.45, 0.48), rough=0.45, metal=0.7)
NEGRO = mat("negro", (0.07, 0.072, 0.078), rough=0.85, metal=0.0)
TELA = mat("tela", (0.24, 0.28, 0.36), rough=0.85, metal=0.0)
TELA2 = mat("tela_costura", (0.10, 0.11, 0.14), rough=0.9, metal=0.0)
LUZ_AZUL = mat("luz_azul", (0.25, 0.65, 1.0), emit=4.0)
LUZ_AMBAR = mat("luz_ambar", (1.0, 0.72, 0.20), emit=3.0)
LUZ = mat("luz", (0.85, 0.92, 1.0), emit=5.0)
AVISO = mat("aviso", (1.0, 0.68, 0.10), emit=1.2)
PILOTO_V = mat("piloto_verde", (0.3, 1.0, 0.5), emit=4.0)
PILOTO_R = mat("piloto_rojo", (1.0, 0.2, 0.15), emit=4.0)
DATOS = mat("datos", (1.0, 0.30, 0.16), emit=3.0)
# con imagen (texturas_puente.py): UV en metros / escala, o la tesela del atlas en las pantallas
SUELO_T = mat("suelo_puente", (1, 1, 1), rough=0.55, metal=0.75, tex="suelo_puente", normal=True)
REJILLA_T = mat("rejilla_puente", (1, 1, 1), rough=0.45, metal=0.9, tex="rejilla_puente", normal=True)
TECHO_T = mat("techo_puente", (1, 1, 1), rough=0.55, metal=0.25, tex="techo_puente", normal=True)
PARED_T = mat("pared_puente", (1, 1, 1), rough=0.5, metal=0.3, tex="pared_puente", normal=True)
PANTALLA_T = mat("pantalla_atlas", (1, 1, 1), emit=2.2, tex="pantallas_puente", emit_tex=True)
TECLADO_T = mat("teclado_puente", (1, 1, 1), emit=0.8, tex="teclado_puente", emit_tex=True)


def link(ob, mats, bevel=0.0, segments=3, smooth=True):
    if not isinstance(mats, (list, tuple)):
        mats = [mats]
    for m in mats:
        ob.data.materials.append(m)
    if bevel > 0:
        mod = ob.modifiers.new("bisel", "BEVEL")
        mod.width = bevel
        mod.segments = segments if bevel >= 0.02 else 1
        mod.limit_method = "ANGLE"
        mod.angle_limit = math.radians(35)
        mod.harden_normals = True
    for f in ob.data.polygons:
        f.use_smooth = smooth and bevel > 0
    scene.collection.objects.link(ob)
    return ob


class Malla:
    """Junta muchas piezas en un solo objeto: cajas, prismas, barridos y cilindros, con material por cara."""

    def __init__(self):
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.verify()

    def _mark(self, faces, mi):
        for f in faces:
            f.material_index = mi

    def caja(self, lo, hi, mi=0, M=None):
        r = bmesh.ops.create_cube(self.bm, size=1.0)
        c = [(lo[i] + hi[i]) * 0.5 for i in range(3)]
        s = [hi[i] - lo[i] for i in range(3)]
        for v in r["verts"]:
            v.co = Vector((c[0] + v.co.x * s[0], c[1] + v.co.y * s[1], c[2] + v.co.z * s[2]))
        if M is not None:
            bmesh.ops.transform(self.bm, matrix=M, verts=r["verts"])
        fs = {f for v in r["verts"] for f in v.link_faces}
        self._mark(fs, mi)
        return fs

    def caja_c(self, c, s, mi=0, M=None):
        return self.caja([c[i] - s[i] * 0.5 for i in range(3)], [c[i] + s[i] * 0.5 for i in range(3)], mi, M)

    def solido(self, a, b, mi=0):
        bm = self.bm
        va = [bm.verts.new(p) for p in a]
        vb = [bm.verts.new(p) for p in b]
        n = len(a)
        fs = [bm.faces.new(list(reversed(va))), bm.faces.new(vb)]
        fs += [bm.faces.new((va[i], va[(i + 1) % n], vb[(i + 1) % n], vb[i])) for i in range(n)]
        self._mark(fs, mi)
        return fs

    def prisma(self, poly, z0, z1, mi=0, mi_top=None):
        fs = self.solido([(x, y, z0) for x, y in poly], [(x, y, z1) for x, y in poly], mi)
        if mi_top is not None:
            fs[1].material_index = mi_top
        return fs

    def tronco(self, poly0, z0, poly1, z1, mi=0):
        return self.solido([(x, y, z0) for x, y in poly0], [(x, y, z1) for x, y in poly1], mi)

    def cara(self, pts, uvs=None, mi=0):
        f = self.bm.faces.new([self.bm.verts.new(p) for p in pts])
        f.material_index = mi
        if uvs:
            for loop, uv in zip(f.loops, uvs):
                loop[self.uv].uv = uv
        return f

    def barrido(self, path, section, up=(0, 0, 1), mi=0, closed=False, caps=True):
        bm = self.bm
        P = [Vector(p) for p in path]
        N = len(P)
        upv = Vector(up)
        rings = []
        for i in range(N):
            if closed:
                t = (P[(i + 1) % N] - P[i - 1]).normalized()
            elif i == 0:
                t = (P[1] - P[0]).normalized()
            elif i == N - 1:
                t = (P[-1] - P[-2]).normalized()
            else:
                t = ((P[i] - P[i - 1]).normalized() + (P[i + 1] - P[i]).normalized()).normalized()
            k = 1.0
            if 0 < i < N - 1 or closed:
                t2 = (P[(i + 1) % N] - P[i]).normalized()
                k = 1.0 / max(t.dot(t2), 0.4)
            side = upv.cross(t)
            if side.length < 1e-6:
                side = Vector((1, 0, 0))
            side.normalize()
            u = t.cross(side).normalized()
            rings.append([bm.verts.new(P[i] + side * (su * k) + u * sv) for su, sv in section])
        faces = []
        M = len(section)
        for i in range(N if closed else N - 1):
            r0, r1 = rings[i], rings[(i + 1) % N]
            for j in range(M):
                jj = (j + 1) % M
                faces.append(bm.faces.new((r0[j], r0[jj], r1[jj], r1[j])))
        if caps and not closed:
            faces.append(bm.faces.new(list(reversed(rings[0]))))
            faces.append(bm.faces.new(rings[-1]))
        self._mark(faces, mi)
        return faces

    def cilindro(self, p0, p1, r, seg=12, mi=0, r1=None):
        p0, p1 = Vector(p0), Vector(p1)
        d = p1 - p0
        res = bmesh.ops.create_cone(self.bm, cap_ends=True, segments=seg, radius1=r, radius2=r if r1 is None else r1, depth=d.length)
        R = Vector((0, 0, 1)).rotation_difference(d.normalized()).to_matrix().to_4x4()
        bmesh.ops.transform(self.bm, matrix=Matrix.Translation((p0 + p1) * 0.5) @ R, verts=res["verts"])
        self._mark({f for v in res["verts"] for f in v.link_faces}, mi)

    def perno(self, at, n, r=0.025, h=0.015, mi=0):
        nv = Vector(n).normalized()
        res = bmesh.ops.create_cone(self.bm, cap_ends=True, segments=6, radius1=r, radius2=r * 0.6, depth=h)
        R = Vector((0, 0, 1)).rotation_difference(nv).to_matrix().to_4x4()
        bmesh.ops.transform(self.bm, matrix=Matrix.Translation(Vector(at) + nv * (h * 0.5)) @ R, verts=res["verts"])
        self._mark({f for v in res["verts"] for f in v.link_faces}, mi)

    def remaches(self, p0, p1, n, paso=0.3, r=0.025):
        p0, p1 = Vector(p0), Vector(p1)
        k = max(1, int((p1 - p0).length / paso))
        for i in range(k + 1):
            self.perno(p0 + (p1 - p0) * (i / k), n, r)

    def objeto(self, name, mats, bevel=0.0, segments=3, smooth=True, recalc=True, uv=None, liso=False):
        if recalc:
            bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        if uv:
            proyectar_uv(self.bm, self.uv, uv)
        me = bpy.data.meshes.new(name)
        self.bm.normal_update()
        self.bm.to_mesh(me)
        self.bm.free()
        ob = link(bpy.data.objects.new(name, me), mats, bevel, segments, smooth)
        if liso:  # sombreado suave sin bisel: cojines y tapizados
            for f in ob.data.polygons:
                f.use_smooth = True
        return ob


def cojin(m, c, s, M=None, radio=0.05, abombado=0.0, cortes=4, mi=0):
    """Un cojin en la malla m: caja de esquinas redondeadas (radio), abombada por arriba, en el marco M."""
    tmp = bmesh.new()
    r = bmesh.ops.create_cube(tmp, size=2.0)
    bmesh.ops.subdivide_edges(tmp, edges=list(tmp.edges), cuts=cortes, use_grid_fill=True)
    hx, hy, hz = s[0] * 0.5, s[1] * 0.5, s[2] * 0.5
    rr = min(radio, hx * 0.95, hy * 0.95, hz * 0.95)
    ix, iy, iz = hx - rr, hy - rr, hz - rr
    for v in tmp.verts:
        q = Vector((v.co.x * hx, v.co.y * hy, v.co.z * hz))
        qi = Vector((max(-ix, min(ix, q.x)), max(-iy, min(iy, q.y)), max(-iz, min(iz, q.z))))
        d = q - qi
        p = qi + (d.normalized() * rr if d.length > 1e-9 else Vector())
        if abombado and p.z > 0:
            p.z += abombado * max(0.0, 1 - (p.x / hx) ** 2) * max(0.0, 1 - (p.y / hy) ** 2)
        v.co = Vector(c) + p
    if M is not None:
        bmesh.ops.transform(tmp, matrix=M, verts=list(tmp.verts))
    me = bpy.data.meshes.new("_cojin")
    tmp.to_mesh(me)
    tmp.free()
    for p in me.polygons:
        p.material_index = mi
        p.use_smooth = True
    n0 = len(m.bm.faces)
    m.bm.from_mesh(me)
    bpy.data.meshes.remove(me)
    m.bm.faces.ensure_lookup_table()
    for f in list(m.bm.faces)[n0:]:
        f.smooth = True


def proyectar_uv(bm, layer, escala):
    """UV en metros / escala, por el plano al que mas mira cada cara."""
    for f in bm.faces:
        n = f.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for loop in f.loops:
            p = loop.vert.co
            if az >= ax and az >= ay:
                loop[layer].uv = (p.x / escala, p.y / escala)
            elif ax >= ay:
                loop[layer].uv = (p.y / escala, p.z / escala)
            else:
                loop[layer].uv = (p.x / escala, p.z / escala)


def redondea(pts, r, n=6):
    P = [Vector(p) for p in pts]
    out = [P[0]]
    for i in range(1, len(P) - 1):
        a, b, c = P[i - 1], P[i], P[i + 1]
        t = min(r, (a - b).length * 0.5, (c - b).length * 0.5)
        p1, p2 = b + (a - b).normalized() * t, b + (c - b).normalized() * t
        for k in range(n + 1):
            s = k / n
            out.append(p1 * (1 - s) ** 2 + b * (2 * s * (1 - s)) + p2 * (s * s))
    out.append(P[-1])
    return out


def rect(w, h, r=0.0, n=3, cx=0.0, cy=0.0):
    pts = [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)]
    if r <= 0:
        return [(cx + u, cy + v) for u, v in pts]
    out = []
    for i in range(4):
        a, b, c = Vector(pts[i - 1]), Vector(pts[i]), Vector(pts[(i + 1) % 4])
        p1, p2 = b + (a - b).normalized() * r, b + (c - b).normalized() * r
        for k in range(n + 1):
            s = k / n
            q = p1 * (1 - s) ** 2 + b * (2 * s * (1 - s)) + p2 * (s * s)
            out.append((cx + q.x, cy + q.y))
    return out


def chaflan(w, h, c):
    a, b = w / 2, h / 2
    return [(-a + c, -b), (a - c, -b), (a, -b + c), (a, b - c), (a - c, b), (-a + c, b), (-a, b - c), (-a, -b + c)]


def circulo(r, n=10):
    return [(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def curva(up, x0=-HALF, x1=HALF, n=48, inset=0.0):
    return [(x0 + (x1 - x0) * i / n, glass_y(x0 + (x1 - x0) * i / n, up) + inset, up) for i in range(n + 1)]


def linea_techo(p0, p1, baja=0.0, n=16):
    return [(p0[0] + (p1[0] - p0[0]) * i / n, p0[1] + (p1[1] - p0[1]) * i / n,
             roof(p0[0] + (p1[0] - p0[0]) * i / n, p0[1] + (p1[1] - p0[1]) * i / n) - baja) for i in range(n + 1)]


def marco(t, n):
    """Matriz de un marco con X = t, Y = n, Z arriba."""
    t, n = Vector(t).normalized(), Vector(n).normalized()
    return Matrix((t, n, Vector((0, 0, 1)))).transposed().to_4x4()


# --- Cajas de choque de regiones: tiras de 0,25 m en x que siguen cualquier contorno --------------------
def tiras(altura, x0, x1, y0, y1, paso=0.25, dy=0.05, z0=-FLOOR):
    """altura(x, y) -> (z_bajo, z_alto) o None. Cajas alineadas: una por tira de x y tramo de igual altura;
    las tiras vecinas con los mismos tramos se juntan."""
    cols = []
    x = x0
    while x < x1 - 1e-6:
        xb = min(x + paso, x1)
        xc = (x + xb) * 0.5
        runs = []
        y = y0
        cur = None
        while y < y1 + 1e-6:
            h = altura(xc, y + dy * 0.5)
            if h != (cur[2] if cur else None):
                if cur and cur[2] is not None:
                    runs.append((cur[0], y, cur[2]))
                cur = [y, None, h]
            y += dy
        if cur and cur[2] is not None:
            runs.append((cur[0], y1, cur[2]))
        cols.append([x, xb, [(round(a, 3), round(b, 3), h) for a, b, h in runs]])
        x = xb
    merged = []
    for c in cols:
        if merged and merged[-1][2] == c[2] and abs(merged[-1][1] - c[0]) < 1e-6:
            merged[-1][1] = c[1]
        else:
            merged.append(c)
    n = 0
    for xa, xb, runs in merged:
        for ya, yb, h in runs:
            zl, zh = h if isinstance(h, tuple) else (z0, h)
            solido((xa, ya, zl), (xb, yb, zh))
            n += 1
    return n


# =========================================================================================================
# 1. CASCO: suelo, antepecho, ventanal, paredes con ventanales, boveda, drenajes
# =========================================================================================================
def suelo():
    m = Malla()
    area = [(p[0], p[1]) for p in curva(0.0)] + [(HALF, REAR), (-HALF, REAR)]
    m.prisma(area, -FLOOR, 0.0, 0)
    m.objeto("puente_suelo", [SUELO_T], uv=4.0)
    # juntas de planchas con remaches, solo en el foso y la zona de popa (lo demas son gradas)
    j, r = Malla(), Malla()
    for i in range(-10, 11):
        x = i * 2.5
        if abs(x) > HALF - 0.3:
            continue
        for ya, yb in ((glass_y(x, 0.0) + 1.3, -526.0), (-509.0, REAR - 0.2)):
            if yb <= ya:
                continue
            j.caja((x - 0.02, ya, 0.0), (x + 0.02, yb, 0.004))
            for s in (-0.09, 0.09):
                r.remaches((x + s, ya + 0.2, 0.0), (x + s, yb - 0.2, 0.0), (0, 0, 1), paso=0.5, r=0.02)
    j.objeto("puente_suelo_juntas", [OSCURO])
    r.objeto("puente_suelo_remaches", [PERNO], recalc=False)


def drenajes():
    """Sumideros redondos en el foso y la zona de popa, y una canaleta corrida junto a la pared de popa."""
    g, c = Malla(), Malla()
    for x, y in ((-5.0, -535.0), (5.0, -535.0), (0.0, -525.0), (-12.0, -503.0), (12.0, -503.0), (-6.0, -500.5), (6.0, -500.5)):
        c.cilindro((x, y, -0.03), (x, y, 0.006), 0.2, 20)
        g.cilindro((x, y, 0.0), (x, y, 0.012), 0.16, 20)
        for k in range(-3, 4):
            c.caja((x - 0.12, y + k * 0.04 - 0.008, 0.012), (x + 0.12, y + k * 0.04 + 0.008, 0.016))
    for xa, xb in ((-18.5, -3.0), (3.0, 18.5)):
        c.caja((xa - 0.05, -499.35, -0.03), (xb + 0.05, -498.95, 0.008))
        g.caja((xa, -499.3, 0.0), (xb, -499.0, 0.012))
    c.objeto("puente_drenajes_marco", [METAL], 0.004, 1)
    g.objeto("puente_drenajes_rejilla", [REJILLA_T], uv=1.0)


def antepecho():
    a = Malla()
    sec = [(0.02, 0.0), (-1.0, 0.0), (-1.0, 0.10), (-0.88, 0.16), (-0.72, PARAPET - 0.12),
           (-0.62, PARAPET), (0.0, PARAPET), (0.02, PARAPET - 0.05)]
    a.barrido(curva(0.0, n=64), sec, up=(0, 0, 1))
    a.objeto("puente_antepecho", [CARCASA], 0.03)
    luz = [Malla(), Malla()]
    rej, bar = Malla(), Malla()
    c = curva(0.0, n=64)
    for i in range(len(c) - 1):
        p0, p1 = Vector(c[i]), Vector(c[i + 1])
        t = (p1 - p0).normalized()
        side = Vector((0, 0, 1)).cross(t).normalized()
        k = (i // 4) % 2
        luz[k].barrido([p0 + side * 0.66 + Vector((0, 0, PARAPET - 0.03)), p1 + side * 0.66 + Vector((0, 0, PARAPET - 0.03))], rect(0.07, 0.035))
        if i % 2 == 0:
            r0, r1 = p0 + side * 0.95 + Vector((0, 0, 0.12)), p0 + (p1 - p0) * 0.85 + side * 0.95 + Vector((0, 0, 0.12))
            rej.barrido([r0, r1], [(-0.03, 0.0), (0.03, 0.0), (0.03, 0.22), (-0.03, 0.22)])
        if i % 6 == 0:
            q = p0 + side * 0.3
            bar.cilindro(q + Vector((0, 0, PARAPET)), q + Vector((0, 0, PARAPET + 0.25)), 0.03, 8)
    rail = [Vector(p) + Vector((0, 0, PARAPET + 0.25)) for p in c]
    rail = [p + (Vector((0, 0, 1)).cross((Vector(c[min(i + 1, len(c) - 1)]) - Vector(c[max(i - 1, 0)])).normalized())) * 0.3 for i, p in enumerate(rail)]
    bar.barrido(rail, circulo(0.04, 10))
    luz[0].objeto("puente_luz_azul", [LUZ_AZUL])
    luz[1].objeto("puente_luz_ambar", [LUZ_AMBAR])
    rej.objeto("puente_antepecho_rejilla", [OSCURO])
    bar.objeto("puente_antepecho_baranda", [METAL])


def ventanal():
    f, b = Malla(), Malla()
    viga = [(-0.34, -0.05), (0.34, -0.05), (0.34, 0.10), (0.09, 0.14), (0.09, 0.62), (0.30, 0.66), (0.30, 0.82),
            (-0.30, 0.82), (-0.30, 0.66), (-0.09, 0.62), (-0.09, 0.14), (-0.34, 0.10)]
    for x in MULLIONS:
        p0 = Vector((x, glass_y(x, 0.0), 0.0))
        p1 = Vector((x, glass_y(x, TOP), TOP))
        dx = 0.01
        tang = Vector((2 * dx, glass_y(x + dx, 0) - glass_y(x - dx, 0), 0)).normalized()
        inward = Vector((0, 0, 1)).cross(tang).normalized()
        if inward.y < 0:
            inward = -inward
        d = (p1 - p0).normalized()
        f.barrido([p0 - d * 0.2, p1 + d * 0.2], viga, up=tuple(inward))
        side = inward.cross(d).normalized()
        for k in range(1, 7):
            q = p0 + (p1 - p0) * (k / 7.0) + inward * 0.83
            b.caja_c((0, 0, 0), (0.7, 0.5, 0.04), 0, Matrix.Translation(q) @ Matrix((side, d, inward)).transposed().to_4x4())
            for su in (-0.25, 0.25):
                for sv in (-0.17, 0.17):
                    b.perno(q + side * su + d * sv + inward * 0.02, inward, 0.03, 0.02)
    for up in TRANSOMS:
        f.barrido(curva(up, n=64), chaflan(0.44, 0.40, 0.08), up=(0, 0, 1))
    dintel = [(0.2, 0.25), (-1.8, 0.25), (-1.8, -0.55), (-1.4, -0.95), (-0.5, -1.15), (0.2, -1.15)]
    f.barrido(curva(TOP, n=64), dintel, up=(0, 0, 1))
    f.objeto("puente_marco", [METAL], 0.03)
    b.objeto("puente_marco_pernos", [PERNO], recalc=False)
    l = Malla()
    for x0, x1 in ((-HALF + 1.0, -0.6), (0.6, HALF - 1.0)):
        l.barrido([(p[0], p[1] + 1.3, p[2] - 1.0) for p in curva(TOP, x0, x1, n=32)], rect(0.25, 0.04))
    l.objeto("lampara_cornisa", [LUZ])


def paredes():
    """Costados con un ventanal en cada vano entre cuadernas (de SIDE_SILL a la boveda), y la pared de popa."""
    p, fr = Malla(), Malla()
    yf = glass_y(HALF, 0.0)
    for s in (-1, 1):
        xa, xb = min(s * HALF, s * (HALF + WALL)), max(s * HALF, s * (HALF + WALL))
        # perfil vertical en y: tramos de pared llena y tramos con ventana
        cortes = [yf] + [v for bay in SIDE_BAYS for v in bay] + [REAR]
        cortes = sorted(set(round(c, 3) for c in cortes))
        for i in range(len(cortes) - 1):
            ya, yb = cortes[i], cortes[i + 1]
            ventana = any(abs(ya - b0) < 1e-3 and abs(yb - b1) < 1e-3 for b0, b1 in SIDE_BAYS)
            n = max(2, int((yb - ya) / 1.0))
            for k in range(n):
                y0, y1 = ya + (yb - ya) * k / n, ya + (yb - ya) * (k + 1) / n
                top0 = roof(s * HALF, y0) + WALL if y0 > glass_y(HALF, TOP) else TOP + WALL
                top1 = roof(s * HALF, y1) + WALL
                lo = -FLOOR
                sill = SIDE_SILL
                if s > 0 and y1 > LOCK_DOOR0 and y0 < LOCK_DOOR1:
                    lo = DOOR_H
                    sill = max(SIDE_SILL, DOOR_H + 0.8)
                if y0 < glass_y(HALF, TOP):  # el pico de proa, que sube con el cristal
                    zt0 = (y0 - yf) / (glass_y(HALF, TOP) - yf) * TOP
                    zt1 = min(TOP, (y1 - yf) / (glass_y(HALF, TOP) - yf) * TOP)
                    pts = [(y0, -FLOOR), (y1, -FLOOR), (y1, zt1 + WALL), (y0, zt0 + WALL)]
                    p.solido([(xa, y, z) for y, z in pts], [(xb, y, z) for y, z in pts])
                    continue
                if ventana:
                    head = min(top0, top1) - WALL - 1.4
                    for za, zb0, zb1 in ((lo, sill, sill), (head, top0, top1)):
                        pts = [(y0, za), (y1, za), (y1, zb1), (y0, zb0)]
                        p.solido([(xa, y, z) for y, z in pts], [(xb, y, z) for y, z in pts])
                else:
                    pts = [(y0, lo), (y1, lo), (y1, top1), (y0, top0)]
                    p.solido([(xa, y, z) for y, z in pts], [(xb, y, z) for y, z in pts])
        # Marcos de los ventanales: contorno achaflanado, un parteluz y un travesano, con pernos.
        for (b0, b1) in SIDE_BAYS:
            sill = SIDE_SILL
            if s > 0 and b1 > LOCK_DOOR0 and b0 < LOCK_DOOR1:
                sill = max(SIDE_SILL, DOOR_H + 0.8)
            head = min(roof(s * HALF, b0), roof(s * HALF, b1)) - 1.4
            xw = s * (HALF - 0.05)
            pts = [(xw, b0, sill), (xw, b1, sill), (xw, b1, head), (xw, b0, head), (xw, b0, sill)]
            fr.barrido(pts, chaflan(0.36, 0.3, 0.06), up=(-s, 0, 0))
            fr.barrido([(xw, (b0 + b1) * 0.5, sill), (xw, (b0 + b1) * 0.5, head)], chaflan(0.22, 0.24, 0.05), up=(-s, 0, 0))
            fr.barrido([(xw, b0, (sill + head) * 0.5), (xw, b1, (sill + head) * 0.5)], chaflan(0.22, 0.24, 0.05), up=(-s, 0, 0))
            # alfeizar: una repisa con su luz
            fr.caja((min(s * HALF, s * (HALF - 0.45)), b0, sill - 0.12), (max(s * HALF, s * (HALF - 0.45)), b1, sill))
    xs = sorted(set([-HALF - WALL] + [round(-HALF + 2 * HALF * i / 28, 3) for i in range(29)] + [HALF + WALL] + [v for w in VEST_WINDOWS for v in w]))
    for i in range(len(xs) - 1):
        xa, xb = xs[i], xs[i + 1]
        za, zb = roof(xa, REAR) + WALL, roof(xb, REAR) + WALL
        lo = BACK_DOOR_H if (xa >= -BACK_DOOR - 1e-6 and xb <= BACK_DOOR + 1e-6) else -FLOOR
        for w0, w1 in VEST_WINDOWS:  # la ventana de la sala de arriba: se parte el tramo alrededor
            if xa >= w0 - 1e-6 and xb <= w1 + 1e-6:
                p.solido([(x, REAR, z) for x, z in ((xa, lo), (xb, lo), (xb, 5.6), (xa, 5.6))], [(x, REAR + WALL, z) for x, z in ((xa, lo), (xb, lo), (xb, 5.6), (xa, 5.6))])
                lo = 8.4
        pts = [(xa, lo), (xb, lo), (xb, zb), (xa, za)]
        p.solido([(x, REAR, z) for x, z in pts], [(x, REAR + WALL, z) for x, z in pts])
    p.objeto("puente_pared", [PARED_T], uv=2.0)
    if SIDE_BAYS:
        fr.objeto("puente_ventanales_marco", [METAL], 0.02)
    else:
        fr.bm.free()
    l = Malla()
    for s in (-1, 1):
        for (b0, b1) in SIDE_BAYS:
            sill = SIDE_SILL if not (s > 0 and b1 > LOCK_DOOR0 and b0 < LOCK_DOOR1) else max(SIDE_SILL, DOOR_H + 0.8)
            l.caja((min(s * (HALF - 0.44), s * (HALF - 0.46)), b0 + 0.2, sill - 0.1), (max(s * (HALF - 0.44), s * (HALF - 0.46)), b1 - 0.2, sill - 0.04))
    if SIDE_BAYS:
        l.objeto("puente_ventanales_luz", [LUZ_AZUL])
    else:
        l.bm.free()

    # Salida de popa: marco achaflanado, franjas de aviso.
    fm, av = Malla(), Malla()
    pts = [(-BACK_DOOR, REAR - 0.05, 0.0), (-BACK_DOOR, REAR - 0.05, BACK_DOOR_H - 0.6), (-BACK_DOOR + 0.6, REAR - 0.05, BACK_DOOR_H),
           (BACK_DOOR - 0.6, REAR - 0.05, BACK_DOOR_H), (BACK_DOOR, REAR - 0.05, BACK_DOOR_H - 0.6), (BACK_DOOR, REAR - 0.05, 0.0)]
    fm.barrido(pts, [(0.0, -0.1), (0.0, 0.5), (0.4, 0.5), (0.4, -0.1)], up=(0, 1, 0))
    for k in range(6):
        x = -BACK_DOOR + 0.6 + k * 0.5
        av.solido([(x, REAR - 0.56, BACK_DOOR_H + 0.4), (x + 0.25, REAR - 0.56, BACK_DOOR_H + 0.4), (x + 0.45, REAR - 0.56, BACK_DOOR_H + 0.15), (x + 0.2, REAR - 0.56, BACK_DOOR_H + 0.15)],
                  [(x, REAR - 0.58, BACK_DOOR_H + 0.4), (x + 0.25, REAR - 0.58, BACK_DOOR_H + 0.4), (x + 0.45, REAR - 0.58, BACK_DOOR_H + 0.15), (x + 0.2, REAR - 0.58, BACK_DOOR_H + 0.15)])
    fm.objeto("puente_salida_marco", [METAL], 0.03)
    av.objeto("puente_salida_aviso", [AVISO])


def boveda():
    xs = sorted(set([round(-HALF + i, 3) for i in range(int(2 * HALF) + 1)] + [HALF] + SKY_XS))
    ys = sorted(set([-526.0 + i for i in range(29)] + SKY_YS))
    m = Malla()
    bm = m.bm
    V = {}
    for i, x in enumerate(xs):
        yf = glass_y(x, TOP) + 0.6
        for j, y in enumerate(ys):
            yy = max(y, yf)
            V[i, j] = bm.verts.new((x, yy, roof(x, yy)))
    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):
            cx, cy = (xs[i] + xs[i + 1]) * 0.5, (ys[j] + ys[j + 1]) * 0.5
            if -SKY_X < cx < SKY_X and SKY_Y0 < cy < SKY_Y1:
                continue
            q = [V[i, j], V[i + 1, j], V[i + 1, j + 1], V[i, j + 1]]
            if len({v.co.to_tuple(4) for v in q}) < 3:
                continue
            try:
                bm.faces.new(q)
            except ValueError:
                continue
    bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=0.01)
    for f in bm.faces:
        f.normal_update()
        if f.normal.z > 0:
            f.normal_flip()
    ob = m.objeto("puente_boveda", [TECHO_T], recalc=False, uv=2.0)
    sol = ob.modifiers.new("grosor", "SOLIDIFY")
    sol.thickness = 0.3
    sol.offset = -1.0

    k, rv = Malla(), Malla()
    for y in RIBS:
        foot = 0.6
        pts = [Vector((-HALF, y, foot)), Vector((-HALF, y, roof(-HALF, y) - 1.4)), Vector((-HALF + 1.4, y, roof(-HALF + 1.4, y)))]
        pts += [Vector((x, y, roof(x, y))) for x in [-HALF + 2 * HALF * i / 44 for i in range(45)] if abs(x) < HALF - 1.4]
        footr = DOOR_H + 0.3 if LOCK_DOOR0 - 0.6 < y < LOCK_DOOR1 + 0.6 else foot
        pts += [Vector((HALF - 1.4, y, roof(HALF - 1.4, y))), Vector((HALF, y, roof(HALF, y) - 1.4)), Vector((HALF, y, footr))]
        # la linea va 0,22 m por dentro de pared y boveda, y la seccion la rodea: nada queda metido en la chapa
        pts = [Vector((p_.x - (0.22 if p_.x > 0 else -0.22) * (abs(p_.x) > HALF - 0.01), p_.y, p_.z)) for p_ in pts]
        pts = [Vector((p_.x, p_.y, p_.z - 0.22)) if abs(p_.x) < HALF - 0.01 else p_ for p_ in pts]
        k.barrido(pts, [(-0.24, -0.3), (0.24, -0.3), (0.2, 0.3), (-0.2, 0.3)], up=(0, 1, 0))
        for s in (-1, 1):
            for zz in [1.2 + 0.6 * i for i in range(16)]:
                if foot + 0.3 < zz < roof(s * HALF, y) - 1.6:
                    for sy in (-0.18, 0.18):
                        rv.perno((s * (HALF - 0.46), y + sy, zz), (-s, 0, 0), 0.03, 0.02)
    k.objeto("puente_cuadernas", [CASCO], 0.03)
    t = Malla()
    for x in SKY_XS:
        t.barrido(linea_techo((x, SKY_Y0), (x, SKY_Y1), 0.05), chaflan(0.36, 0.5, 0.07), up=(0, 0, 1))
    for y in SKY_YS:
        t.barrido(linea_techo((-SKY_X, y), (SKY_X, y), 0.05, 32), chaflan(0.36, 0.5, 0.07), up=(0, 0, 1))
    t.objeto("puente_tragaluz_marco", [METAL], 0.03)
    rv.objeto("puente_cuadernas_remaches", [PERNO], recalc=False)

    for i, x in enumerate((-15.0, -9.0, -3.0, 3.0, 9.0, 15.0)):
        lp = Malla()
        lp.barrido(linea_techo((x, -500.6), (x, -498.8), 0.35, 2), rect(0.3, 0.06))
        lp.objeto("lampara_techo_popa_%d" % i, [LUZ])
    for s in (-1, 1):
        lp = Malla()
        lp.barrido(linea_techo((s * (SKY_X + 1.0), SKY_Y0 + 1.0), (s * (SKY_X + 1.0), SKY_Y1 - 1.0), 0.3, 12), rect(0.3, 0.06))
        lp.objeto("lampara_techo_%s" % ("b" if s < 0 else "e"), [LUZ])
    lp = Malla()
    lp.barrido(linea_techo((-12.0, SKY_Y0 - 1.6), (12.0, SKY_Y0 - 1.6), 0.3, 16), rect(0.3, 0.06))
    lp.objeto("lampara_techo_proa", [LUZ])
    c = Malla()
    for x in (-15.0, -9.0, -3.0, 3.0, 9.0, 15.0):
        c.barrido(linea_techo((x, -500.8), (x, -498.6), 0.25, 2), rect(0.5, 0.25))
    for s in (-1, 1):
        c.barrido(linea_techo((s * (SKY_X + 1.0), SKY_Y0 + 0.8), (s * (SKY_X + 1.0), SKY_Y1 - 0.8), 0.2, 12), rect(0.5, 0.25))
    c.barrido(linea_techo((-12.2, SKY_Y0 - 1.6), (12.2, SKY_Y0 - 1.6), 0.2, 16), rect(0.5, 0.25))
    c.objeto("puente_techo_lamparas_caja", [OSCURO], 0.03)


# =========================================================================================================
# 2. PANTALLAS: cada una con su tesela del atlas (y un recorte distinto), dentro de un marco
# =========================================================================================================
TILE_COLS, TILE_ROWS = 4, 8
_tile = [0]


def tesela_uv(seed=None):
    """Las cuatro esquinas UV (abajo-izq., abajo-der., arriba-der., arriba-izq.) de una tesela, recortada al azar."""
    i = _tile[0] if seed is None else seed
    _tile[0] += 1
    k = (i * 11 + 3) % (TILE_COLS * TILE_ROWS)
    col, row = k % TILE_COLS, k // TILE_COLS
    s = math.sin(i * 12.9898) * 43758.5453
    r1 = s - math.floor(s)
    s = math.sin(i * 78.233) * 12543.123
    r2 = s - math.floor(s)
    crop = 0.82 + 0.18 * r1
    u0 = (col + (1 - crop) * r2) / TILE_COLS
    u1 = u0 + crop / TILE_COLS
    v_top = 1.0 - (row + (1 - crop) * (1 - r2)) / TILE_ROWS
    v_bot = v_top - crop / TILE_ROWS
    if i % 5 == 2:  # algunas, espejadas
        u0, u1 = u1, u0
    return [(u0, v_bot), (u1, v_bot), (u1, v_top), (u0, v_top)]


class Pantallas:
    def __init__(self):
        self.marco, self.cristal = Malla(), Malla()

    def monitor(self, c, right, up, w, h, depth=0.07, bezel=0.045, pie=True, rugoso=False):
        """Monitor con marco: right y up son los ejes de la cara, que mira hacia up x right."""
        c, right, up = Vector(c), Vector(right).normalized(), Vector(up).normalized()
        n = up.cross(right).normalized()
        M = Matrix.Translation(c) @ Matrix((right, up, n)).transposed().to_4x4()
        self.marco.caja_c((0, 0, -depth * 0.5), (w + 2 * bezel, h + 2 * bezel, depth), 0, M)
        if pie:
            self.marco.caja_c((0, 0, -depth - 0.03), (w * 0.5, h * 0.5, 0.06), 0, M)
        if rugoso:  # cantoneras de goma en las cuatro esquinas
            for sx in (-1, 1):
                for sy in (-1, 1):
                    self.marco.caja_c((sx * (w * 0.5 + bezel - 0.02), sy * (h * 0.5 + bezel - 0.02), -depth * 0.5), (0.09, 0.09, depth + 0.03), 0, M)
        q = [c + n * 0.004 + right * (sx * w * 0.5) + up * (sy * h * 0.5) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        self.cristal.cara([tuple(p) for p in q], tesela_uv())

    def objetos(self, nombre):
        self.marco.objeto(nombre + "_monitores", [OSCURO], 0.015, 2)
        self.cristal.objeto(nombre + "_pantallas", [PANTALLA_T], recalc=False)


# =========================================================================================================
# 3. SILLAS ACOLCHADAS: cojines con costuras, alas, cabezal, brazos tapizados, base de cinco ruedas
# =========================================================================================================
class Sillas:
    """Las sillas del puente: un pie fijo de columna (placa al suelo, carriles hacia el pupitre, columna hidraulica y
    corona de giro), el asiento giratorio acolchado y el arnes de cinco puntos. En los puestos el juego dibuja las
    tres partes por separado (silla_puesto_*): gira el asiento, lo mete bajo el pupitre y pone el arnes."""

    def __init__(self):
        self.tela, self.costura, self.estructura, self.metal, self.mandos = Malla(), Malla(), Malla(), Malla(), Malla()

    def pedestal(self, T, carriles=True):
        st, mt = self.estructura, self.metal
        st.cilindro(T @ Vector((0, 0, 0.0)), T @ Vector((0, 0, 0.035)), 0.33, 24)
        mt.cilindro(T @ Vector((0, 0, 0.035)), T @ Vector((0, 0, 0.05)), 0.26, 24)
        for k in range(8):  # pernos de la placa
            a = k * math.pi / 4
            mt.cilindro(T @ Vector((0.29 * math.cos(a), 0.29 * math.sin(a), 0.035)), T @ Vector((0.29 * math.cos(a), 0.29 * math.sin(a), 0.05)), 0.018, 6)
        if carriles:  # por donde se mete hacia el pupitre (-Y)
            for sx in (-0.12, 0.12):
                st.caja(T @ Vector((sx - 0.03, -0.75, 0.0)), T @ Vector((sx + 0.03, -0.2, 0.04)))
                mt.caja(T @ Vector((sx - 0.012, -0.75, 0.04)), T @ Vector((sx + 0.012, -0.2, 0.055)))
        st.cilindro(T @ Vector((0, 0, 0.05)), T @ Vector((0, 0, 0.18)), 0.11, 20, r1=0.085)
        mt.cilindro(T @ Vector((0, 0, 0.18)), T @ Vector((0, 0, 0.36)), 0.055, 16)
        for k in range(3):
            st.cilindro(T @ Vector((0, 0, 0.2 + k * 0.05)), T @ Vector((0, 0, 0.225 + k * 0.05)), 0.07, 16)
        for sx in (-1, 1):  # amortiguadores laterales
            mt.cilindro(T @ Vector((sx * 0.09, 0.05, 0.08)), T @ Vector((sx * 0.05, 0.02, 0.36)), 0.018, 8)
        st.cilindro(T @ Vector((0, 0, 0.36)), T @ Vector((0, 0, 0.42)), 0.13, 24)

    def asiento(self, T, capitan=False):
        st, mt, tl, cs = self.estructura, self.metal, self.tela, self.costura
        w = 0.58 if not capitan else 0.74
        st.caja_c((0, 0.02, 0.45), (0.34, 0.36, 0.06), 0, T)
        cojin(st, (0, 0.02, 0.5), (w + 0.04, 0.56, 0.06), T, 0.03, 0, 2)
        back = T @ Matrix.Translation((0, 0.30, 0.56)) @ Matrix.Rotation(math.radians(-12), 4, "X")
        cojin(st, (0, 0.06, 0.42), (w * 0.98, 0.07, 0.80), back, 0.03, 0, 2)
        for k, (x0, x1) in enumerate(((-0.5, -0.17), (-0.15, 0.15), (0.17, 0.5))):
            cojin(tl, ((x0 + x1) * 0.5 * w, 0.02, 0.57), ((x1 - x0) * w - 0.01, 0.5, 0.08), T, 0.035, 0.025)
        for sx in (-1, 1):
            cojin(tl, (sx * (w * 0.5 - 0.01), 0.02, 0.6), (0.07, 0.5, 0.11), T, 0.035, 0.0)
        cs.caja_c((0, -0.22, 0.555), (w * 0.95, 0.012, 0.02), 0, T)
        for k in range(4):
            cojin(tl, (0, -0.005, 0.12 + k * 0.17), (w * 0.78, 0.09, 0.155), back, 0.04, 0.0)
        for sx in (-1, 1):
            cojin(tl, (sx * (w * 0.43), -0.02, 0.42), (0.11, 0.12, 0.74), back @ Matrix.Rotation(math.radians(sx * 14), 4, "Z"), 0.045, 0.0)
        cojin(tl, (0, -0.01, 0.98 if not capitan else 1.04), (w * 0.5, 0.11, 0.2), back, 0.05, 0.0)
        for sx in (-0.12, 0.12):
            mt.cilindro(back @ Vector((sx * w, 0.03, 0.8)), back @ Vector((sx * w, 0.03, 0.9)), 0.012, 8)
        cs.caja_c((0, -0.05, 0.42), (0.012, 0.01, 0.62), 0, back)
        # carretes del arnes en lo alto del respaldo
        for sx in (-0.13, 0.13):
            st.caja_c((sx * (w / 0.58), 0.1, 0.86), (0.1, 0.08, 0.08), 0, back)
        for sx in (-1, 1):
            x = sx * (w * 0.5 + 0.06)
            st.caja_c((x, 0.12, 0.62), (0.05, 0.1, 0.24), 0, T)
            st.caja_c((x, 0.0, 0.5), (0.05, 0.3, 0.04), 0, T)
            cojin(tl, (x, 0.0 if not capitan else -0.05, 0.75), (0.1, 0.42 if not capitan else 0.62, 0.06), T, 0.025, 0.012)
            if capitan:
                st.caja_c((x, -0.2, 0.79), (0.14, 0.3, 0.04), 0, T)
                self.mandos.caja_c((x, -0.2, 0.813), (0.11, 0.24, 0.006), 0, T)

    def arnes(self, T):
        """Arnes de cinco puntos, puesto: dos tirantes de los carretes del respaldo sobre los hombros, el cinturon de
        la cadera y la cincha de entre las piernas, todos a la hebilla redonda del pecho."""
        tl, mt = self.costura, self.metal
        hebilla = Vector((0, -0.17, 0.82))
        cinta = rect(0.05, 0.008)
        for sx in (-1, 1):
            hombro = [Vector((sx * 0.13, 0.31, 1.27)), Vector((sx * 0.14, 0.18, 1.33)), Vector((sx * 0.13, -0.02, 1.28)),
                      Vector((sx * 0.1, -0.15, 1.08)), hebilla + Vector((sx * 0.03, 0, 0.03))]
            tl.barrido([tuple(T @ p) for p in redondea(hombro, 0.08, 4)], cinta, up=(0, -1, 0.3))
            cadera = [Vector((sx * 0.3, 0.12, 0.6)), Vector((sx * 0.24, -0.1, 0.66)), hebilla + Vector((sx * 0.04, 0, -0.03))]
            tl.barrido([tuple(T @ p) for p in redondea(cadera, 0.08, 4)], cinta, up=(0, -1, 0.2))
            mt.caja_c((sx * 0.13, 0.06, 1.3), (0.06, 0.02, 0.04), 0, T)  # ajustadores
        tl.barrido([tuple(T @ p) for p in (Vector((0, -0.22, 0.6)), Vector((0, -0.24, 0.7)), hebilla - Vector((0, 0, 0.05)))], cinta, up=(0, -1, 0))
        mt.cilindro(T @ (hebilla + Vector((0, 0.01, 0))), T @ (hebilla - Vector((0, 0.03, 0))), 0.07, 20)
        self.mandos.cilindro(T @ (hebilla - Vector((0, 0.03, 0))), T @ (hebilla - Vector((0, 0.036, 0))), 0.035, 16)

    def silla(self, pos, yaw, escala=1.0, capitan=False):
        T = Matrix.Translation(pos) @ Matrix.Rotation(yaw, 4, "Z") @ Matrix.Scale(escala, 4)
        self.pedestal(T, carriles=not capitan)
        self.asiento(T, capitan)

    def objetos(self, nombre):
        for m, sufijo, mats, kw in ((self.tela, "", [TELA], dict(recalc=False, liso=True)), (self.costura, "_costuras", [TELA2], {}),
                                    (self.estructura, "_estructura", [OSCURO], dict(recalc=False, liso=True)), (self.metal, "_metal", [METAL], {}),
                                    (self.mandos, "_mandos", [DATOS], {})):
            if len(m.bm.faces):
                m.objeto(nombre + sufijo, mats, **kw)
            else:
                m.bm.free()


def plantilla_silla():
    """La silla de puesto en el origen, mirando a -Y: el juego la coloca en cada BridgeSeat (PuenteChoques.cpp)."""
    T = Matrix.Scale(0.95, 4)
    for nombre, fn in (("silla_puesto_base", lambda s_: s_.pedestal(T)), ("silla_puesto_giro", lambda s_: s_.asiento(T)),
                       ):
        s_ = Sillas()
        fn(s_)
        s_.objetos(nombre)


def marco_capitan():
    """Tras la silla del capitan, un marco de acero grueso en arco: los mecanismos de seguridad (amortiguadores, carretes
    del arnes) y los proyectores que lanzan sus hologramas, cada uno apuntado al suyo."""
    fr, pi, pr, lz = Malla(), Malla(), Malla(), Malla()
    T = Matrix.Translation((0, CHAIR_Z, CAP_TOP))
    sc = 1.2
    arco = [(-0.78, 0.62, 0.0), (-0.78, 0.62, 1.55), (-0.62, 0.42, 2.05), (0.62, 0.42, 2.05), (0.78, 0.62, 1.55), (0.78, 0.62, 0.0)]
    pts = redondea([T @ (Vector(p) * sc) for p in arco], 0.32, 6)
    fr.barrido(pts, chaflan(0.2, 0.26, 0.05), up=(0, 1, 0))
    pts2 = redondea([T @ (Vector((p[0] * 0.82, p[1] + 0.16, p[2] * 0.92)) * sc) for p in arco], 0.26, 6)
    fr.barrido(pts2, chaflan(0.12, 0.14, 0.03), up=(0, 1, 0))
    for k in range(1, 5):  # costillas entre los dos arcos
        a, b = pts[k * len(pts) // 5], pts2[k * len(pts2) // 5]
        fr.cilindro(a, b, 0.035, 8)
    fr.caja(T @ Vector((-1.05, 0.2, 0.0)), T @ Vector((1.05, 1.05, 0.07)))
    for sx in (-1, 1):  # amortiguadores del respaldo y carretes del arnes
        pi.cilindro(T @ Vector((sx * 0.55, 0.85, 0.08)), T @ Vector((sx * 0.4, 0.45, 0.85)), 0.045, 10)
        pi.cilindro(T @ Vector((sx * 0.4, 0.45, 0.85)), T @ Vector((sx * 0.36, 0.38, 1.0)), 0.028, 8)
        fr.caja_c((sx * 0.3, 0.62, 2.0 * sc - 0.08), (0.22, 0.18, 0.16), 0, T)
        lz.caja_c((sx * 0.3, 0.52, 2.0 * sc - 0.08), (0.12, 0.01, 0.03), 0, T)
    # proyectores: uno por holograma (los de GetBridgeLayout), apuntados
    arc = [(-1.363, 1.25, -0.496), (-0.932, 1.05, -1.111), (0.0, 0.9, -1.45), (0.932, 1.15, -1.111), (1.363, 1.25, -0.496)]
    for i, (ax, ay, az) in enumerate(arc):
        tgt = Vector((ax, CHAIR_Z + az, CAP_TOP - 0.3 + ay))
        head = pts[int((i + 0.5) / 5 * (len(pts) - 1))]
        d = (tgt - head).normalized()
        pr.cilindro(head, head + d * 0.16, 0.06, 12)
        pr.cilindro(head + d * 0.16, head + d * 0.2, 0.075, 12)
        lz.cilindro(head + d * 0.2, head + d * 0.205, 0.05, 12)
    fr.objeto("puente_silla_capitan_marco", [METAL], 0.03)
    pi.objeto("puente_silla_capitan_amortiguadores", [CHAPA])
    pr.objeto("puente_silla_capitan_proyectores", [OSCURO], 0.01, 1)
    lz.objeto("puente_silla_capitan_proyectores_luz", [DATOS])


# =========================================================================================================
# 4. CONSOLAS COMO PORTATILES GRUESOS: cuerpo blindado, dos tapas con pantalla, teclados, rejillas abajo
# =========================================================================================================
class Consolas:
    def __init__(self):
        self.cuerpo, self.goma, self.rejilla, self.teclado, self.metal, self.luz = Malla(), Malla(), Malla(), Malla(), Malla(), Malla()
        self.pant = Pantallas()

    def consola(self, c, t, n, h, largo=2.6, tapas=2):
        """c: centro en el suelo (z = h); t: a lo largo; n: hacia quien se sienta. La tapa se abre al otro lado."""
        c, t, n = Vector(c), Vector(t).normalized(), Vector(n).normalized()
        M = Matrix.Translation(c + Vector((0, 0, h))) @ marco(t, n)
        cu, go, rj, tk, mt = self.cuerpo, self.goma, self.rejilla, self.teclado, self.metal
        L, D = largo, 0.9
        # pedestal: dos cajoneras, panel trasero con rejilla, zocalo hundido
        for sx in (-1, 1):
            cu.caja_c((sx * (L * 0.5 - 0.25), -0.05, 0.36), (0.46, D - 0.18, 0.66), 0, M)
            rj.caja_c((sx * (L * 0.5 - 0.25), D * 0.5 - 0.135, 0.22), (0.36, 0.01, 0.28), 0, M)
            for k in range(3):
                mt.caja_c((sx * (L * 0.5 - 0.25), D * 0.5 - 0.13, 0.42 + k * 0.08), (0.2, 0.02, 0.012), 0, M)
        cu.caja_c((0, -D * 0.5 + 0.14, 0.38), (L - 0.92, 0.06, 0.6), 0, M)
        rj.caja_c((0, -D * 0.5 + 0.175, 0.2), (L - 1.1, 0.012, 0.26), 0, M)
        go.caja_c((0, -0.05, 0.03), (L - 0.1, D - 0.3, 0.06), 0, M)
        # cuerpo: la base del portatil, gruesa y achaflanada, con cantoneras y asas
        prof = [(-D * 0.5, 0.0), (D * 0.5 - 0.06, 0.0), (D * 0.5, 0.04), (D * 0.5, 0.08), (D * 0.5 - 0.05, 0.11), (-D * 0.5, 0.11)]
        cu.solido([M @ Vector((-L * 0.5, y, 0.66 + z)) for y, z in prof], [M @ Vector((L * 0.5, y, 0.66 + z)) for y, z in prof])
        for sx in (-1, 1):
            for sy in (-1, 1):
                go.caja_c((sx * (L * 0.5 - 0.03), sy * (D * 0.5 - 0.03), 0.715), (0.1, 0.1, 0.13), 0, M)
            a, b = M @ Vector((sx * (L * 0.5 + 0.03), -0.25, 0.72)), M @ Vector((sx * (L * 0.5 + 0.03), 0.25, 0.72))
            mt.barrido([M @ Vector((sx * L * 0.5, -0.25, 0.72)), a, b, M @ Vector((sx * L * 0.5, 0.25, 0.72))], circulo(0.016, 8))
        # tapas: bisagra, tapa gruesa con cantoneras, pantalla, teclado delante
        tw = (L - 0.25) / tapas
        for k in range(tapas):
            xc = -L * 0.5 + 0.125 + tw * (k + 0.5)
            hinge = Vector((xc, -D * 0.5 + 0.1, 0.78))
            mt.cilindro(M @ (hinge + Vector((-tw * 0.4, 0, 0))), M @ (hinge + Vector((tw * 0.4, 0, 0))), 0.03, 12)
            lid_up = Vector((0, -math.sin(math.radians(14)), math.cos(math.radians(14))))  # hacia atras, 14 grados
            lid_c = hinge + lid_up * 0.38 + Vector((0, 0.0, 0))
            right = M.to_3x3() @ Vector((1, 0, 0))
            up = M.to_3x3() @ lid_up
            nrm = (M.to_3x3() @ Vector((0, math.cos(math.radians(14)), math.sin(math.radians(14))))).normalized()  # hacia quien se sienta
            Mc = Matrix.Translation(M @ lid_c) @ Matrix((right, up, nrm)).transposed().to_4x4()
            cu.caja_c((0, 0, -0.04), (tw - 0.06, 0.74, 0.08), 0, Mc)
            for sx in (-1, 1):
                for sy in (-1, 1):
                    go.caja_c((sx * (tw * 0.5 - 0.05), sy * 0.35, -0.04), (0.1, 0.1, 0.1), 0, Mc)
            q = [Mc @ Vector((sx * (tw * 0.5 - 0.1), sy * 0.3, 0.003)) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            self.pant.cristal.cara([tuple(p) for p in q], tesela_uv())
            self.luz.caja_c((0, -0.345, 0.004), (0.05, 0.012, 0.004), 0, Mc)
            # teclado inclinado delante de la tapa
            kq = [M @ Vector((xc + sx * (tw * 0.5 - 0.12), y, 0.775 - 0.012 * (y + 0.2)))
                  for sx, y in ((-1, 0.33), (1, 0.33), (1, -0.18), (-1, -0.18))]
            tk.cara([tuple(p + Vector((0, 0, 0.003))) for p in kq], [(0, 0), (1, 0), (1, 1), (0, 1)])
            # pads tactiles a los dos lados del teclado, sobre una placa algo levantada
            for sx in (-1, 1):
                px = xc + sx * (tw * 0.5 - 0.065)
                pq = [M @ Vector((px + ex, y, 0.775 - 0.012 * (y + 0.2))) for ex, y in ((-0.045, 0.31), (0.045, 0.31), (0.045, -0.16), (-0.045, -0.16))]
                tk.cara([tuple(p + Vector((0, 0, 0.006))) for p in pq], [(0.36, 0.02), (0.64, 0.02), (0.64, 0.13), (0.36, 0.13)])
                self.goma.caja_c((0, 0, 0), (0.11, 0.5, 0.006), 0, M @ Matrix.Translation((px, 0.075, 0.776)))

    def objetos(self, nombre):
        self.cuerpo.objeto(nombre, [CARCASA], 0.015, 2)
        self.goma.objeto(nombre + "_cantoneras", [NEGRO], 0.02, 2)
        self.rejilla.objeto(nombre + "_rejillas", [REJILLA_T], uv=0.5)
        self.teclado.objeto(nombre + "_teclados", [TECLADO_T], recalc=False)
        self.metal.objeto(nombre + "_herrajes", [METAL])
        self.luz.objeto(nombre + "_pilotos", [PILOTO_V])
        self.pant.cristal.objeto(nombre + "_pantallas", [PANTALLA_T], recalc=False)
        self.pant.marco.bm.free()


# --- Barandilla de celosia ----------------------------------------------------------------------------
def barandilla(m, pts, alto=1.05, paso=1.6, cerrada=False, postes_a_suelo=None):
    P = [Vector(p) for p in pts]
    if cerrada:
        P = P + [P[0]]
    top = redondea([p + Vector((0, 0, alto)) for p in P], 0.4, 5)
    m.barrido(top, circulo(0.045, 10), mi=0)
    m.barrido(redondea([p + Vector((0, 0, 0.12)) for p in P], 0.4, 5), rect(0.05, 0.12), mi=1)
    m.barrido(redondea([p + Vector((0, 0, alto - 0.18)) for p in P], 0.4, 5), circulo(0.025, 8), mi=1)
    for i in range(len(P) - 1):
        a, b = P[i], P[i + 1]
        k = max(1, round((b - a).length / paso))
        for j in range(k + 1):
            q = a + (b - a) * (j / k)
            if j < k or i == len(P) - 2:
                m.caja_c((0, 0, 0), (0.07, 0.07, alto), 1, Matrix.Translation(q + Vector((0, 0, alto * 0.5))))
            if j < k:
                q2 = a + (b - a) * ((j + 1) / k)
                lo, hi = 0.18, alto - 0.18
                mid = (q + q2) * 0.5
                m.cilindro(q + Vector((0, 0, lo)), mid + Vector((0, 0, hi)), 0.018, 6, 1)
                m.cilindro(mid + Vector((0, 0, hi)), q2 + Vector((0, 0, lo)), 0.018, 6, 1)


def pasamanos_escalera(m, x, y0, z0, y1, z1, alto=0.9, postes=5):
    """Pasamanos de escalera: tubo continuo paralelo a la pendiente, que sigue 0,3 m en horizontal al principio y
    al final, postes que bajan a la zanca y una barra intermedia."""
    a, b = Vector((x, y0, z0)), Vector((x, y1, z1))
    d = b - a
    flat = Vector((0, 0.3 if y1 > y0 else -0.3, 0))
    top = [a - flat + Vector((0, 0, alto)), a + Vector((0, 0, alto)), b + Vector((0, 0, alto)), b + flat + Vector((0, 0, alto))]
    m.barrido(redondea(top, 0.15, 4), circulo(0.04, 10), mi=0)
    m.barrido([a + Vector((0, 0, alto * 0.5)), b + Vector((0, 0, alto * 0.5))], circulo(0.022, 8), mi=1)
    for k in range(postes + 1):
        p = a + d * (k / postes)
        m.cilindro(p, p + Vector((0, 0, alto)), 0.028, 8, 1)
        m.cilindro(p, p + Vector((0, 0, 0.02)), 0.06, 10, 1)


# =========================================================================================================
# 5. FOSO DEL PILOTAJE
# =========================================================================================================
def pilotaje():
    m = Malla()
    m.caja((-PODIUM_HALF, PODIUM_Z0, -FLOOR), (PODIUM_HALF, PODIUM_Z1, PODIUM_H), 0)
    m.caja((-PODIUM_HALF, PODIUM_Z1, -FLOOR), (PODIUM_HALF, PODIUM_Z1 + 0.4, PODIUM_H - RISE), 0)
    m.objeto("puente_podio", [SUELO_T], 0.02, 2, uv=4.0)
    solido((-PODIUM_HALF, PODIUM_Z0, -FLOOR), (PODIUM_HALF, PODIUM_Z1, PODIUM_H))
    solido((-PODIUM_HALF, PODIUM_Z1, -FLOOR), (PODIUM_HALF, PODIUM_Z1 + 0.4, PODIUM_H - RISE))
    l, av = Malla(), Malla()
    l.caja((-PODIUM_HALF + 0.1, PODIUM_Z1 - 0.06, PODIUM_H - 0.12), (PODIUM_HALF - 0.1, PODIUM_Z1 + 0.005, PODIUM_H - 0.06))
    l.caja((-PODIUM_HALF + 0.1, PODIUM_Z1 + 0.34, PODIUM_H - RISE - 0.12), (PODIUM_HALF - 0.1, PODIUM_Z1 + 0.405, PODIUM_H - RISE - 0.06))
    l.objeto("puente_podio_luz", [LUZ_AZUL])
    for z, y in ((PODIUM_H, PODIUM_Z1), (PODIUM_H - RISE, PODIUM_Z1 + 0.4)):
        av.caja((-PODIUM_HALF + 0.05, y - 0.08, z), (PODIUM_HALF - 0.05, y - 0.01, z + 0.006))
    av.objeto("puente_podio_aviso", [AVISO])

    p, y0 = PODIUM_H, HELM_Z
    prof = [(y0 - 0.6, 0.0), (y0 + 0.35, 0.0), (y0 + 0.35, 0.08), (y0 + 0.18, 0.12), (y0 + 0.18, 0.62),
            (y0 + 0.6, 0.70), (y0 + 0.6, 0.78), (y0 + 0.05, 1.0), (y0 - 0.45, 1.0), (y0 - 0.6, 0.85)]
    c, rj = Malla(), Malla()

    def tramo(x0, x1, ang, pivot):
        fs = c.solido([(x0, y, z + p) for y, z in prof], [(x1, y, z + p) for y, z in prof])
        g = rj.caja((x0 + 0.2, y0 + 0.17, p + 0.15), (x1 - 0.2, y0 + 0.185, p + 0.5))
        if ang:
            M = Matrix.Translation(pivot) @ Matrix.Rotation(ang, 4, "Z") @ Matrix.Translation(-Vector(pivot))
            bmesh.ops.transform(c.bm, matrix=M, verts=list({v for f in fs for v in f.verts}))
            bmesh.ops.transform(rj.bm, matrix=M, verts=list({v for f in g for v in f.verts}))
    tramo(-4.2, 4.2, 0.0, (0, 0, 0))
    tramo(4.25, 7.25, math.radians(-10), (4.25, y0 + 0.35, 0))
    tramo(-7.25, -4.25, math.radians(10), (-4.25, y0 + 0.35, 0))
    c.objeto("puente_pilotaje", [CARCASA], 0.025)
    rj.objeto("puente_pilotaje_rejillas", [REJILLA_T], uv=0.5)
    solido((-7.4, HELM_Z - 0.6, PODIUM_H), (7.4, HELM_Z + 0.6, PODIUM_H + 1.0))

    # Pantallas de cristal holografico (holo_*: el juego las dibuja sumando su luz, sin tapar el ventanal), cada una
    # sobre una barra proyectora; delante, las del tablero, normales.
    s = Pantallas()
    up_slope = Vector((0, -0.55, 0.22)).normalized()
    for xc in (-2.1, 2.1):
        s.monitor((xc, y0 + 0.32, p + 0.89), (1, 0, 0), up_slope, 3.6, 0.36, pie=False)
    s.objetos("puente_pilotaje")
    hol, fil, pro = Malla(), Malla(), Malla()
    tilt = Vector((0, -0.12, 1)).normalized()

    def holo(c, right, up, w, hh):
        c, right, up = Vector(c), Vector(right).normalized(), Vector(up).normalized()
        n = up.cross(right).normalized()
        q = [c + right * (sx * w * 0.5) + up * (sy * hh * 0.5) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        hol.cara([tuple(p_) for p_ in q], tesela_uv())
        fil.barrido([tuple(p_) for p_ in q] + [tuple(q[0])], rect(0.018, 0.012), up=tuple(n))
        b0, b1 = q[0] - up * 0.07, q[1] - up * 0.07
        pro.barrido([tuple(b0), tuple(b1)], chaflan(0.12, 0.07, 0.02), up=tuple(n))
        for k in (0.2, 0.8):
            pie = b0 + (b1 - b0) * k
            pro.cilindro(pie, Vector((pie.x, pie.y, p + 1.0)), 0.03, 8)
    holo((0, y0 - 0.42, p + 2.05), (1, 0, 0), tilt, 5.6, 1.8)
    for sx in (-1, 1):
        ang = math.radians(-12 * sx)
        rr = Vector((math.cos(ang), math.sin(ang), 0))
        holo((sx * 4.75, y0 - 0.3 + 0.3 * abs(sx), p + 1.8), tuple(rr), tilt, 3.0, 1.3)
        holo((sx * 6.0, y0 + 0.25, p + 1.45), tuple(Vector((math.cos(math.radians(-25 * sx)), math.sin(math.radians(-25 * sx)), 0))), tilt, 1.6, 0.8)
    hol.objeto("holo_pilotaje", [PANTALLA_T], recalc=False)
    fil.objeto("holo_pilotaje_filos", [DATOS])
    pro.objeto("puente_pilotaje_proyectores", [OSCURO], 0.01, 1)
    pl = Malla()
    for x0, x1 in ((-2.8, 2.8), (3.3, 6.2), (-6.2, -3.3)):
        pl.caja((x0, y0 - 0.5, p + 1.0), (x1, y0 - 0.44, p + 1.03))
    pl.objeto("puente_pilotaje_proyectores_luz", [LUZ_AZUL])
    SPOTS["pilotaje"] = (0.0, HELM_Z + 1.7, PODIUM_H)
    SPOTS["aparecer"] = (0.0, HELM_Z + 4.5, 0.01)


# =========================================================================================================
# 6. GRADAS HEXAGONALES Y SUS PUESTOS
# =========================================================================================================
def gradas():
    # Lo que se ve: columnas de 0,125 m en x; en cada una, los tramos de igual altura, con sus bordes evaluados en los
    # dos lados de la columna con la funcion exacta del borde (hexagono, cristal o pared). Asi los cantos inclinados
    # salen rectos, sin dientes.
    sl = Malla()
    bm = sl.bm
    heights = sorted({round(0.7 * (k + 1), 4) for k in range(TIERS)} | {round(0.7 * (k + 1) - RISE, 4) for k in range(TIERS)} |
                     {round(0.7 * TIERS - RISE * (j + 1), 4) for j in range(7)})
    bordes_d = [A0 + k * BAND + o for k in range(TIERS) for o in (0.0, RUN)] + [REAR_STEPS + RUN * j for j in range(8)]

    def borde(xc, y):
        """La funcion y(x) del borde que pasa por (xc, y)."""
        for d in bordes_d:
            if abs(hexdist(xc, y) - d) < 0.06:
                return lambda x, d=d: CY + min(d, 2 * (d - 0.8660254 * abs(x)))
        for h in heights:
            if abs(y - (glass_y(xc, h) + GLASS_GAP)) < 0.06:
                return lambda x, h=h: glass_y(x, h) + GLASS_GAP
        return lambda x, y=y: y
    paso = 0.125
    ncol = int(round(2 * HALF / paso))
    for ci in range(ncol):
        xa, xb = -HALF + ci * paso, -HALF + (ci + 1) * paso
        xc = (xa + xb) * 0.5
        y = glass_y(xc, 0.0) - 0.05
        runs, cur, y0 = [], None, None
        while y < REAR + 1e-6:
            h = tier_h(xc, y + 0.01) if y < REAR else 0.0
            if h != cur:
                if cur:
                    runs.append((y0, y, cur))
                cur, y0 = h, y
            y += 0.02
        if cur:
            runs.append((y0, REAR, cur))
        for ya, yb, h in runs:
            fa = borde(xc, ya) if ya > glass_y(xc, 0.0) else (lambda x: glass_y(x, 0.0))
            fb = borde(xc, yb) if yb < REAR - 1e-3 else (lambda x: REAR)
            y_aa, y_ab, y_ba, y_bb = fa(xa), fa(xb), fb(xa), fb(xb)
            top = [bm.verts.new(v) for v in ((xa, y_aa, h), (xb, y_ab, h), (xb, y_bb, h), (xa, y_ba, h))]
            bot = [bm.verts.new(v) for v in ((xa, y_aa, -FLOOR), (xb, y_ab, -FLOOR), (xb, y_bb, -FLOOR), (xa, y_ba, -FLOOR))]
            bm.faces.new(top)
            bm.faces.new((bot[1], bot[0], top[0], top[1]))   # frente (hacia proa)
            bm.faces.new((bot[3], bot[2], top[2], top[3]))   # espalda
            # costados de la columna solo donde la vecina es mas baja (la calle, las paredes)
            for side, (i0, i1), xn in ((0, (0, 3), xa - paso * 0.5), (1, (2, 1), xb + paso * 0.5)):
                ym = (top[i0].co.y + top[i1].co.y) * 0.5
                if abs(xn) >= HALF or tier_h(xn, ym) < h:
                    bm.faces.new((bot[i0], bot[i1], top[i1], top[i0]))
    bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=0.001)
    sl.objeto("puente_gradas", [SUELO_T], uv=4.0)
    # choque: las mismas regiones, en tiras de 0,25 m
    tiras(lambda x, y: tier_h(x, y) or None, -HALF, HALF, -540.0, REAR)

    # Cantos: franja de aviso y luz azul bajo el labio, siguiendo los hexagonos (los de los peldanos tambien).
    av, lz, fa = Malla(), Malla(), Malla()
    edges = [A0 + k * BAND + o for k in range(TIERS) for o in (0.0, RUN)] + [REAR_STEPS + RUN * j for j in range(7)]
    for d in edges:
        r = d / 0.8660254
        poly = [(r, 0.0), (r * 0.5, d), (-r * 0.5, d), (-r, 0.0)]
        pts = []
        for i in range(3):
            a, b = Vector(poly[i]), Vector(poly[i + 1])
            n = max(2, int((b - a).length / 0.25))
            for k in range(n + (1 if i == 2 else 0)):
                q = a + (b - a) * (k / n)
                pts.append((q.x, CY + q.y))
        # tramos continuos donde el canto separa dos alturas distintas
        run = []

        def flush():
            if len(run) >= 2:
                av.barrido([(p[0], p[1], p[2] + 0.004) for p in run], rect(0.08, 0.008), up=(0, 0, 1))
                lz.barrido([(p[0], p[1], p[2] - 0.09) for p in run], rect(0.012, 0.04), up=(0, 0, 1))
        for (px, py) in pts:
            dirv = Vector((px, py - CY)).normalized()
            hi_ = tier_h(px + dirv.x * 0.15, py + dirv.y * 0.15)
            lo_ = tier_h(px - dirv.x * 0.15, py - dirv.y * 0.15)
            if hi_ != lo_ and abs(px) < HALF - 0.1 and dist_camino(px, py) > 0.7:
                run.append((px, py, max(hi_, lo_)))
            else:
                flush()
                run = []
        flush()
    av.objeto("puente_gradas_aviso", [AVISO])
    lz.objeto("puente_gradas_luz", [LUZ_AZUL])

    # Barandillas: a los dos lados de la calle central (de la grada 1 a la isla) y en el borde de las gradas que dan al
    # cristal, donde cae a la ranura de delante.
    b = Malla()
    y_a = CY + A0 + RUN
    for s in (-1, 1):
        x = s * (AISLE + 0.05)
        for ya, yb in ((y_a, AISLE_STEP_Y[0] - 0.1), (AISLE_STEP_Y[1] + 0.1, ISLAND_FRONT - 0.05)):
            barandilla(b, [(x, ya, 0.7), (x, yb, 0.7)], paso=1.2)
            solido((s * AISLE, ya, 0.0), (s * (AISLE + 0.12), yb, 0.7 + 1.05))
    for s in (-1, 1):
        prev = None
        seg = []
        for i in range(161):
            x = s * (2.5 + (HALF - 2.7) * i / 160)
            hs = [h for h in (0.7, 1.4, 2.1, 2.8)]
            # la grada que llega al cristal en esta x: la primera y con altura > 0 desde el cristal
            y = glass_y(x, 0.0)
            while y < REAR and tier_h(x, y) == 0.0 and y < glass_y(x, 0) + 6:
                y += 0.05
            h = tier_h(x, y)
            if h >= 0.7 and y < glass_y(x, h) + GLASS_GAP + 0.1:
                seg.append((x, y + 0.08, h))
            else:
                if len(seg) > 2:
                    barandilla(b, seg[::4] + [seg[-1]], paso=1.4)
                seg = []
        if len(seg) > 2:
            barandilla(b, seg[::4] + [seg[-1]], paso=1.4)
    # su choque: una tira delante de cada grada que da al cristal
    tiras(lambda x, y: (tier_h(x, y + 0.15), tier_h(x, y + 0.15) + 1.05) if (tier_h(x, y + 0.15) >= 0.7 and tier_h(x, y) == 0.0) else None,
          -HALF, HALF, -540.0, -515.0)
    b.objeto("puente_gradas_barandilla", [METAL, REJILLA])

    # Puestos: en la losa de cada grada, a lo largo del hexagono, mirando a proa (hacia el centro).
    con = Consolas()
    puestos = []
    for k in range(TIERS):
        h = round(0.7 * (k + 1), 4)
        m = A0 + k * BAND + 1.55  # centro del pupitre
        r = m / 0.8660254
        poly = [(r, 0.0), (r * 0.5, m), (-r * 0.5, m), (-r, 0.0)]
        for i in range(3):
            a, bb = Vector(poly[i]), Vector(poly[i + 1])
            L = (bb - a).length
            t = (bb - a).normalized()
            nin = Vector((-t.y, t.x))  # hacia el centro
            if nin.dot(-(a + bb) * 0.5) < 0:
                nin = -nin
            nout = -nin
            n = int(L / 3.3)
            for j in range(n):
                q = a + t * ((j + 0.5) * L / n)
                cxy = Vector((q.x, CY + q.y))
                chair = cxy + nout * 1.15
                pts = [cxy + t * e + nout * f for e in (-1.35, 0.0, 1.35) for f in (-0.5, 0.5)] + [chair, chair + nout * 0.4]
                if any(tier_h(p.x, p.y) != h for p in pts):
                    continue
                if any(in_hex(p.x, p.y, PLATFORM_Z, RING_R + 0.9) for p in pts):
                    continue
                if any(abs(p.x) < 3.0 and p.y > WALK_END - 1.0 for p in pts):
                    continue
                if any(dist_camino(p.x, p.y) < 1.1 for p in pts):  # el camino a la sala queda libre
                    continue
                if any(p.y < glass_y(p.x, h + 1.6) + 0.5 for p in pts):  # las tapas no tocan el cristal
                    continue
                if any(abs(p.x) > HALF - 0.6 for p in pts):
                    continue
                puestos.append((k, h, cxy, Vector((t.x, t.y, 0)), Vector((nout.x, nout.y, 0)), chair))
    weapons = None
    best = 1e9
    for idx, (k, h, cxy, t, nout, chair) in enumerate(puestos):
        if k == 0 and cxy.x < 0:
            dd = (cxy - Vector((-6.0, -526.0))).length
            if dd < best:
                best, weapons = dd, idx
    for idx, (k, h, cxy, t, nout, chair) in enumerate(puestos):
        con.consola((cxy.x, cxy.y, 0), t, nout, h)
        for e in (-0.87, 0.0, 0.87):
            q = cxy + Vector((t.x, t.y)) * e
            hx = abs(t.x) * 0.435 + abs(nout.x) * 0.45
            hy = abs(t.y) * 0.435 + abs(nout.y) * 0.45
            solido((q.x - hx, q.y - hy, h), (q.x + hx, q.y + hy, h + 1.0))
        f = -nout
        if idx == weapons:
            SPOTS["armas"] = (chair.x, chair.y, h)
            continue
        SEATS.append((chair.x, chair.y, h, math.atan2(f.x, f.y), 0))
        solido((chair.x - 0.3, chair.y - 0.3, h), (chair.x + 0.3, chair.y + 0.3, h + 0.55))
    con.objetos("puente_puestos")
    cables(puestos)
    print("puestos:", len(puestos))


def cables(puestos):
    """Detras de cada puesto, un manojo de cables baja por el canto de la grada a un conducto que la recorre a lo largo
    del hexagono (uno por fila), apoyado en el peldano. Cada conducto acaba en la torre de la isla, donde entra en la
    sala de servidores por una brida, o en una caja de registro con trampilla que lo lleva bajo el suelo."""
    cb, tubo, caja, br = Malla(), Malla(), Malla(), Malla()
    for (k, h, cxy, t, nout, chair) in puestos:
        nin = Vector((-nout.x, -nout.y))
        tt = Vector((t.x, t.y))
        for side in (-1, 1):
            # la placa de puertos, en la cara de detras del cuerpo, y sus cuatro conectores
            pc = cxy + tt * (side * 0.44) + nin * 0.452
            caja.caja_c((0, 0, 0), (0.42, 0.03, 0.14), 0, Matrix.Translation((pc.x, pc.y, h + 0.6)) @ marco((t.x, t.y, 0), (nin.x, nin.y, 0)))
            for e in (-0.15, -0.05, 0.05, 0.15):
                base = cxy + tt * (side * 0.44 + e)
                cb.cilindro((base.x + nin.x * 0.46, base.y + nin.y * 0.46, h + 0.6), (base.x + nin.x * 0.52, base.y + nin.y * 0.52, h + 0.6), 0.022, 8)
                pts = [(base + nin * 0.5, h + 0.6), (base + nin * 0.6, h + 0.42), (base + nin * 0.7, h + 0.08), (base + nin * 0.78, h + 0.03),
                       (base + nin * 0.86, h - 0.16), (base + nin * 1.16, h - 0.3)]
                cb.barrido(redondea([(q.x, q.y, z) for q, z in pts], 0.1, 3), circulo(0.014, 6))
            # el collarin donde el manojo entra en el conducto
            pe = cxy + tt * (side * 0.44) + nin * 1.27
            br.cilindro((pe.x - tt.x * 0.18, pe.y - tt.y * 0.18, h - RISE + 0.09), (pe.x + tt.x * 0.18, pe.y + tt.y * 0.18, h - RISE + 0.09), 0.115, 14)
    for k in range(TIERS):
        h = round(0.7 * (k + 1), 4)
        m = A0 + k * BAND + 0.26
        r = m / 0.8660254
        poly = [(r, 0.0), (r * 0.5, m), (-r * 0.5, m), (-r, 0.0)]
        pts = []
        for i in range(3):
            a, b = Vector(poly[i]), Vector(poly[i + 1])
            n = max(2, int((b - a).length / 0.25))
            for j in range(n + (1 if i == 2 else 0)):
                q = a + (b - a) * (j / n)
                pts.append(Vector((q.x, CY + q.y)))

        def valido(q):
            return (abs(q.x) < HALF - 0.4 and tier_h(q.x, q.y) == round(h - RISE, 4) and dist_camino(q.x, q.y) > 0.9
                    and not in_hex(q.x, q.y, PLATFORM_Z, RING_R - 0.25))
        runs, cur = [], []
        for q in pts:
            if valido(q):
                cur.append(q)
            else:
                if len(cur) > 3:
                    runs.append(cur)
                cur = []
        if len(cur) > 3:
            runs.append(cur)
        z = h - RISE + 0.09
        for run in runs:
            tubo.barrido([(q.x, q.y, z) for q in run], circulo(0.09, 12))
            for j in range(0, len(run), 6):
                q = run[j]
                tubo.caja_c((q.x, q.y, z - 0.04), (0.2, 0.2, 0.1))
            for end, prev in ((run[0], run[1]), (run[-1], run[-2])):
                d = (end - prev).normalized()
                if in_hex(end.x + d.x * 0.6, end.y + d.y * 0.6, PLATFORM_Z, RING_R + 0.2):
                    br.cilindro((end.x, end.y, z), (end.x + d.x * 0.25, end.y + d.y * 0.25, z), 0.17, 16)
                else:
                    caja.caja_c((end.x + d.x * 0.2, end.y + d.y * 0.2, z + 0.05), (0.45, 0.45, 0.32))
                    caja.caja_c((end.x + d.x * 0.2, end.y + d.y * 0.2, z + 0.215), (0.38, 0.38, 0.012))
    cb.objeto("puente_puestos_cables", [NEGRO])
    tubo.objeto("puente_conductos", [CHAPA], 0.01, 1)
    caja.objeto("puente_conductos_registros", [CARCASA], 0.02, 2)
    br.objeto("puente_conductos_bridas", [METAL])


def camino():
    """El camino a la sala de la isla, marcado en el suelo: rejilla de pletinas con un filo amarillo a cada lado. Cada
    franja (a lo ancho, cada 0,1 m) es una tira larga que solo se parte donde cambia la altura del suelo, y cada trozo va
    sobre su propio peldano: los filos quedan alineados y no se montan unos sobre otros ni sobre los cantos."""
    g, av = Malla(), Malla()
    cortes = [-0.6 + 0.1 * i for i in range(13)]
    tramos = []
    for sx in (-1, 1):
        P = [Vector((x * sx, y)) for x, y in CAMINO]
        tramos += [(P[i], P[i + 1]) for i in range(len(P) - 1)]
    tramos.append((Vector((0.0, -524.6)), Vector((0.0, ISLAND_FRONT + 0.6))))

    def altura(q):
        return tier_h(q.x, q.y)
    for a, b in tramos:
        L = (b - a).length
        t = (b - a) / L
        n = Vector((-t.y, t.x))
        for w0, w1 in zip(cortes[:-1], cortes[1:]):
            wc = (w0 + w1) * 0.5
            filo = w0 < -0.5 or w1 > 0.5
            # los puntos donde cambia la altura a lo largo de esta franja
            cuts = [0.0]
            u = 0.0
            hprev = altura(a + n * wc)
            while u < L:
                u2 = min(L, u + 0.05)
                h2 = altura(a + t * u2 + n * wc)
                if h2 != hprev:
                    lo_, hi_ = u, u2
                    for _ in range(12):
                        mid = (lo_ + hi_) * 0.5
                        if altura(a + t * mid + n * wc) == hprev:
                            lo_ = mid
                        else:
                            hi_ = mid
                    cuts.append((lo_ + hi_) * 0.5)
                    hprev = h2
                u = u2
            cuts.append(L)
            for u0, u1 in zip(cuts[:-1], cuts[1:]):
                if u1 - u0 < 0.02:
                    continue
                um = (u0 + u1) * 0.5
                q = a + t * um + n * wc
                if abs(q.x) < WALK_HALF + 0.15 and q.y > STAIR_END - 0.2:
                    continue
                zz = altura(q) + (0.016 if filo else 0.012)
                cs = [a + t * u0 + n * w0, a + t * u1 + n * w0, a + t * u1 + n * w1, a + t * u0 + n * w1]
                (av if filo else g).cara([(c.x, c.y, zz) for c in cs], None if filo else [(c.x, c.y) for c in cs])
    g.objeto("puente_camino", [REJILLA_T], recalc=False)
    av.objeto("puente_camino_filo", [AVISO], recalc=False)


# =========================================================================================================
# 7. ISLA DEL CAPITAN: torre hexagonal con sala de mantenimiento, losa de artilleros y silla
# =========================================================================================================
def isla():
    ring = hex_poly(PLATFORM_Z, RING_R)
    cap = hex_poly(PLATFORM_Z, CAP_R)
    # La torre: fuste, faldon y canto, con la sala y la puerta restadas (booleana exacta al exportar).
    # Una sola malla cerrada (la booleana necesita un solido limpio): hexagonos apilados de abajo arriba.
    m = Malla()
    bm = m.bm
    anillos = [(RING_R - 0.3, -FLOOR, 0), (RING_R - 0.3, 2.0, 0), (RING_R, 2.7, 1), (RING_R, RING_TOP, 1), (CAP_R, RING_TOP, 2), (CAP_R, CAP_TOP, 1)]
    vs = [[bm.verts.new((x, y, z)) for x, y in hex_poly(PLATFORM_Z, r)] for r, z, _ in anillos]
    bm.faces.new(list(reversed(vs[0]))).material_index = 0
    for k in range(len(vs) - 1):
        for i in range(6):
            f = bm.faces.new((vs[k][i], vs[k][(i + 1) % 6], vs[k + 1][(i + 1) % 6], vs[k + 1][i]))
            f.material_index = anillos[k + 1][2]
    bm.faces.new(vs[-1]).material_index = 2
    torre = m.objeto("puente_plataforma", [CASCO, PANEL, SUELO_T], recalc=True, uv=4.0)
    for nombre, fn in (("_isla_sala", lambda h: h.prisma(hex_poly(PLATFORM_Z, ROOM_R), 0.0, ROOM_H, 0)),
                       ("_isla_puerta", lambda h: h.caja((-ISLAND_DOOR, ISLAND_FRONT - 1.0, 0.0), (ISLAND_DOOR, PLATFORM_Z - ROOM_R * 0.8 + 0.3, ISLAND_DOOR_H)))):
        hueco = Malla()
        fn(hueco)
        hob = hueco.objeto(nombre, [CASCO])
        hob.hide_render = True
        hob.hide_viewport = True
        bo = torre.modifiers.new(nombre, "BOOLEAN")
        bo.operation = "DIFFERENCE"
        bo.object = hob
        bo.solver = "EXACT"
    bev = torre.modifiers.new("bisel", "BEVEL")
    bev.width, bev.segments, bev.limit_method, bev.harden_normals = 0.04, 2, "ANGLE", True
    for f in torre.data.polygons:
        f.use_smooth = True
    # Choque de la torre: paredes huecas, techo de la sala, losa y cupula del capitan.
    tiras(lambda x, y: (-FLOOR, ROOM_H) if (in_hex(x, y, PLATFORM_Z, RING_R) and not in_hex(x, y, PLATFORM_Z, ROOM_R)
                                            and not (abs(x) < ISLAND_DOOR and y < PLATFORM_Z)) else None,
          -RING_R, RING_R, PLATFORM_Z - RING_R, PLATFORM_Z + RING_R)
    solido((-ISLAND_DOOR, ISLAND_FRONT - 0.1, ISLAND_DOOR_H), (ISLAND_DOOR, PLATFORM_Z - ROOM_R * 0.866 + 0.1, ROOM_H))
    tiras(lambda x, y: (ROOM_H, RING_TOP) if in_hex(x, y, PLATFORM_Z, RING_R) else None, -RING_R, RING_R, PLATFORM_Z - RING_R, PLATFORM_Z + RING_R)
    tiras(lambda x, y: (RING_TOP, CAP_TOP) if in_hex(x, y, PLATFORM_Z, CAP_R) else None, -CAP_R, CAP_R, PLATFORM_Z - CAP_R, PLATFORM_Z + CAP_R)

    # Placas remachadas del fuste, con dos registros de mantenimiento (franjas de aviso y asas) en los costados.
    pl, rv, l, av = Malla(), Malla(), Malla(), Malla()
    rr = RING_R - 0.3
    for i in range(6):
        a0, a1 = i * math.pi / 3, (i + 1) * math.pi / 3
        A = Vector((rr * math.cos(a0), PLATFORM_Z + rr * math.sin(a0), 0))
        B = Vector((rr * math.cos(a1), PLATFORM_Z + rr * math.sin(a1), 0))
        t = (B - A).normalized()
        out = ((A + B) * 0.5 - Vector((0, PLATFORM_Z, 0))).normalized()
        Mf = Matrix((t, Vector((0, 0, 1)), out)).transposed().to_4x4()
        L = (B - A).length
        frente = i == 4  # la cara de proa (lado de -y): la puerta
        if i == 1:
            continue
        for za, zb in ((0.25, 0.95), (1.05, 1.85)):
            for k in range(2):
                c = A + (B - A) * ((k + 0.5) / 2) + Vector((0, 0, (za + zb) * 0.5))
                if frente and abs(c.x) < 1.3:
                    continue
                w = L / 2 - 0.35
                registro = (i in (0, 3)) and k == 0 and za < 1.0
                pl.caja_c((0, 0, 0.03), (w, zb - za, 0.06), 0, Matrix.Translation(c) @ Mf)
                for zz in (za + 0.08, zb - 0.08):
                    rv.remaches(c + t * (-w / 2 + 0.1) + Vector((0, 0, zz - (za + zb) * 0.5)) + out * 0.06,
                                c + t * (w / 2 - 0.1) + Vector((0, 0, zz - (za + zb) * 0.5)) + out * 0.06, out, 0.3)
                if registro:
                    for k2 in range(6):
                        av.caja_c((0, 0, 0), (0.12, 0.02, 0.004), 0, Matrix.Translation(c + out * 0.065 + t * (-w / 2 + 0.15 + k2 * 0.18) + Vector((0, 0, (zb - za) * 0.5 - 0.06))) @ Mf @ Matrix.Rotation(0.7, 4, "Y"))
                    rv.barrido([c + out * 0.06 + t * -0.25, c + out * 0.14 + t * -0.25, c + out * 0.14 + t * 0.25, c + out * 0.06 + t * 0.25], circulo(0.015, 6))
        l.cilindro(A + Vector((0, 0, 0.1)), A + Vector((0, 0, 1.95)), 0.05, 6)
    pl.objeto("puente_plataforma_paneles", [PANEL], 0.02, 2)
    rv.objeto("puente_plataforma_remaches", [PERNO], recalc=False)
    av.objeto("puente_plataforma_aviso", [AVISO])
    for poly, z in ((ring, 2.66), (cap, RING_TOP + 0.005)):
        l.barrido([(x, y, z) for x, y in poly], rect(0.07, 0.04), closed=True)
    l.objeto("puente_plataforma_luz", [LUZ_AZUL])

    # Puerta de la sala: marco achaflanado, rayas de aviso en el dintel y piloto verde.
    d, av2, pv = Malla(), Malla(), Malla()
    yfd = PLATFORM_Z - (RING_R - 0.3) * 0.8660254 - 0.03
    pts = [(-ISLAND_DOOR, yfd, 0.0), (-ISLAND_DOOR, yfd, ISLAND_DOOR_H - 0.3), (-ISLAND_DOOR + 0.3, yfd, ISLAND_DOOR_H),
           (ISLAND_DOOR - 0.3, yfd, ISLAND_DOOR_H), (ISLAND_DOOR, yfd, ISLAND_DOOR_H - 0.3), (ISLAND_DOOR, yfd, 0.0)]
    d.barrido(pts, [(0.0, -0.12), (0.0, 0.25), (0.22, 0.25), (0.22, -0.12)], up=(0, -1, 0))
    for k in range(4):
        x = -ISLAND_DOOR + 0.1 + k * 0.33
        av2.caja((x, yfd - 0.06, ISLAND_DOOR_H + 0.08), (x + 0.16, yfd - 0.05, ISLAND_DOOR_H + 0.22))
    pv.caja((ISLAND_DOOR + 0.25, yfd - 0.06, ISLAND_DOOR_H - 0.3), (ISLAND_DOOR + 0.35, yfd - 0.04, ISLAND_DOOR_H - 0.2))
    d.objeto("puente_isla_puerta_marco", [METAL], 0.02)
    av2.objeto("puente_isla_puerta_aviso", [AVISO])
    pv.objeto("puente_isla_puerta_piloto", [PILOTO_V])

    # Dentro: la sala de mantenimiento. Armarios de equipos con pilotos, tuberias por el techo, rejilla en el suelo,
    # una escala hasta la trampilla que da bajo la silla, y su lampara.
    a, ld, tb, rj, esc = Malla(), Malla(), Malla(), Malla(), Malla()
    ri = ROOM_R * 0.8660254 - 0.05
    for i in range(6):
        if i == 4:
            continue  # la cara de la puerta
        ang = (i + 0.5) * math.pi / 3
        out = Vector((math.cos(ang), math.sin(ang), 0))
        t = Vector((-out.y, out.x, 0))
        base = Vector((0, PLATFORM_Z, 0)) + out * (ri - 0.35)
        Mr = Matrix.Translation(base) @ marco(t, -out)
        for k in (-1, 1):
            a.caja_c((k * 0.95, 0, 1.05), (0.8, 0.6, 2.1), 0, Mr)
            for zz in range(10):
                ld.caja_c((k * 0.95 - 0.25 + (zz % 3) * 0.08, 0.305, 0.6 + zz * 0.12), (0.03, 0.01, 0.02), 0, Mr)
            rj.caja_c((k * 0.95, 0.302, 1.6), (0.6, 0.01, 0.5), 0, Mr)
            q = base + t * (k * 0.95)
            hx = abs(t.x) * 0.4 + abs(out.x) * 0.3
            hy = abs(t.y) * 0.4 + abs(out.y) * 0.3
            solido((q.x - hx, q.y - hy, 0.0), (q.x + hx, q.y + hy, 2.1))
        tb.barrido([tuple(Vector((0, PLATFORM_Z, 0)) + out * (ri - 0.1) + t * s_ + Vector((0, 0, ROOM_H - 0.2))) for s_ in (-2.4, 2.4)], circulo(0.07, 10))
        tb.barrido([tuple(Vector((0, PLATFORM_Z, 0)) + out * (ri - 0.28) + t * s_ + Vector((0, 0, ROOM_H - 0.15))) for s_ in (-2.3, 2.3)], circulo(0.045, 10))
    rj.prisma(hex_poly(PLATFORM_Z, ROOM_R - 0.6), 0.0, 0.015, 0)
    # escala de mano hasta la trampilla del techo, bajo la silla
    for sx in (-0.25, 0.25):
        esc.cilindro((sx, CHAIR_Z + 1.4, 0.0), (sx, CHAIR_Z + 1.4, ROOM_H), 0.025, 8)
    for k in range(1, 7):
        esc.cilindro((-0.25, CHAIR_Z + 1.4, k * 0.35), (0.25, CHAIR_Z + 1.4, k * 0.35), 0.018, 8)
    esc.barrido([(-0.45, CHAIR_Z + 0.95, ROOM_H - 0.01), (0.45, CHAIR_Z + 0.95, ROOM_H - 0.01), (0.45, CHAIR_Z + 1.85, ROOM_H - 0.01),
                 (-0.45, CHAIR_Z + 1.85, ROOM_H - 0.01), (-0.45, CHAIR_Z + 0.95, ROOM_H - 0.01)], rect(0.08, 0.05), up=(0, 0, 1))
    solido((-0.3, CHAIR_Z + 1.35, 0.0), (0.3, CHAIR_Z + 1.45, ROOM_H))
    a.objeto("puente_isla_armarios", [CARCASA], 0.015, 2)
    ld.objeto("puente_isla_pilotos", [PILOTO_V])
    tb.objeto("puente_isla_tuberias", [METAL])
    rj.objeto("puente_isla_rejillas", [REJILLA_T], uv=1.0)
    esc.objeto("puente_isla_escala", [AVISO])
    lp = Malla()
    lp.caja((-1.2, PLATFORM_Z - 0.15, ROOM_H - 0.08), (1.2, PLATFORM_Z + 0.15, ROOM_H - 0.02))
    lp.objeto("lampara_isla_sala", [LUZ])
    # Trampillas de mantenimiento en el hexagono del capitan, alrededor de la silla.
    tr = Malla()
    for ang in (30, 150, 270):
        cx, cy = 2.0 * math.cos(math.radians(ang)), PLATFORM_Z + 2.0 * math.sin(math.radians(ang))
        if abs(cy - CHAIR_Z) < 0.3 and abs(cx) < 0.3:
            continue
        tr.barrido([(cx - 0.4, cy - 0.3, CAP_TOP + 0.004), (cx + 0.4, cy - 0.3, CAP_TOP + 0.004), (cx + 0.4, cy + 0.3, CAP_TOP + 0.004),
                    (cx - 0.4, cy + 0.3, CAP_TOP + 0.004), (cx - 0.4, cy - 0.3, CAP_TOP + 0.004)], rect(0.04, 0.01), up=(0, 0, 1))
        tr.caja((cx - 0.12, cy - 0.02, CAP_TOP), (cx + 0.12, cy + 0.02, CAP_TOP + 0.02))
    tr.objeto("puente_isla_trampillas", [AVISO])

    # Barandilla de la losa (todo el borde menos el lado de popa) y su choque.
    b = Malla()
    order = [2, 3, 4, 5, 0, 1]
    rails = [(ring[i][0] * 0.96, PLATFORM_Z + (ring[i][1] - PLATFORM_Z) * 0.96, RING_TOP) for i in order]
    barandilla(b, rails)
    b.objeto("puente_plataforma_barandilla", [METAL, REJILLA])
    tiras(lambda x, y: (RING_TOP, RING_TOP + 1.05) if (in_hex(x, y, PLATFORM_Z, RING_R * 0.98) and not in_hex(x, y, PLATFORM_Z, RING_R * 0.93)
                                                   and not (abs(x) < WALK_HALF + 0.1 and y > PLATFORM_Z)) else None,
          -RING_R, RING_R, PLATFORM_Z - RING_R, PLATFORM_Z + RING_R)

    # Silla del capitan y aro de luz.
    sil = Sillas()
    sil.silla((0, CHAIR_Z, CAP_TOP), 0.0, 1.25, capitan=True)
    marco_capitan()
    solido((-0.95, CHAIR_Z - 0.55, CAP_TOP), (0.95, CHAIR_Z + 1.0, CAP_TOP + 2.4))
    SPOTS["silla"] = (0.0, CHAIR_Z, CAP_TOP)
    SPOTS["pilotaje"] = SPOTS["silla"]  # el pilotaje se toma en la silla del capitan (el juego lo usa asi)
    g2 = Malla()
    g2.barrido([(1.6 * math.cos(a_), CHAIR_Z + 1.6 * math.sin(a_), CAP_TOP + 0.004) for a_ in [2 * math.pi * i / 36 for i in range(36)]],
               rect(0.05, 0.01), closed=True)
    g2.objeto("puente_silla_aro", [LUZ_AZUL])

    # Artilleros: consola de portatil de una tapa, de espaldas a la silla.
    con = Consolas()
    for n, deg in enumerate(GUNNER_ANGLES):
        th = math.radians(90.0 + deg)
        u = Vector((math.cos(th), math.sin(th), 0))
        tv = Vector((-math.sin(th), math.cos(th), 0))
        center = Vector((0, PLATFORM_Z, 0))
        desk = center + u * GUNNER_DESK_R
        con.consola((desk.x, desk.y, 0), tv, -u, RING_TOP, largo=1.6, tapas=1)
        seat = center + u * GUNNER_SEAT_R
        f = u
        SEATS.append((seat.x, seat.y, RING_TOP, math.atan2(f.x, f.y), 1))
        hx, hy = abs(tv.x) * 0.8 + abs(u.x) * 0.45, abs(tv.y) * 0.8 + abs(u.y) * 0.45
        solido((desk.x - hx, desk.y - hy, RING_TOP), (desk.x + hx, desk.y + hy, RING_TOP + GUNNER_DESK_TOP))
        solido((seat.x - 0.3, seat.y - 0.3, RING_TOP), (seat.x + 0.3, seat.y + 0.3, RING_TOP + 0.55))
    con.objetos("puente_artilleros")
    sil.objetos("puente_isla_sillas")

    # Escalera de popa (nueve peldanos de 35 cm, de ancho constante) y pasarela, con zancas y pasamanos.
    st, ed, lz, br, zc = Malla(), Malla(), Malla(), Malla(), Malla()
    for i in range(1, STEPS + 1):
        ya, yb = STAIR_Z0 - RUN * i, STAIR_Z0 - RUN * (i - 1)
        st.caja((-WALK_HALF, ya, -FLOOR), (WALK_HALF, yb, RISE * i), 0)
        solido((-WALK_HALF, ya, -FLOOR), (WALK_HALF, yb, RISE * i))
        ed.caja((-WALK_HALF + 0.05, yb - 0.07, RISE * i - 0.004), (WALK_HALF - 0.05, yb - 0.005, RISE * i + 0.004))
        lz.caja((-WALK_HALF + 0.1, yb - 0.004, RISE * i - 0.1), (WALK_HALF - 0.1, yb + 0.002, RISE * i - 0.06))
    st.caja((-WALK_HALF, WALK_END, -FLOOR), (WALK_HALF, STAIR_END, RING_TOP), 0)
    solido((-WALK_HALF, WALK_END, -FLOOR), (WALK_HALF, STAIR_END, RING_TOP))
    st.objeto("puente_escalera", [SUELO_T], 0.02, 2, uv=4.0)
    ed.objeto("puente_escalera_aviso", [AVISO])
    lz.objeto("puente_escalera_luz", [LUZ_AZUL])
    for s in (-1, 1):
        x0, x1 = s * WALK_HALF, s * (WALK_HALF + 0.12)
        # zanca: una chapa que sigue la pendiente por fuera de los peldanos
        zc.solido([(x0, STAIR_Z0, -0.1), (x0, STAIR_Z0, 0.25), (x0, STAIR_END, RING_TOP + 0.25), (x0, STAIR_END, -0.1)],
                  [(x1, STAIR_Z0, -0.1), (x1, STAIR_Z0, 0.25), (x1, STAIR_END, RING_TOP + 0.25), (x1, STAIR_END, -0.1)])
        zc.caja((min(x0, x1), WALK_END, 0.0), (max(x0, x1), STAIR_END, RING_TOP + 0.25))
        x = s * (WALK_HALF + 0.06)
        pasamanos_escalera(br, x, STAIR_Z0, 0.25, STAIR_END, RING_TOP + 0.25, alto=0.9, postes=5)
        barandilla(br, [(x, STAIR_END, RING_TOP + 0.25), (x, WALK_END + 0.1, RING_TOP + 0.25)], alto=0.85, paso=1.3)
        solido((min(x0, x1), WALK_END, -FLOOR), (max(x0, x1), STAIR_Z0, RING_TOP + 1.1))
    zc.objeto("puente_escalera_zancas", [CASCO], 0.02, 2)
    br.objeto("puente_pasarela_barandilla", [METAL, REJILLA])


# =========================================================================================================
# 8. PANTALLAS SUPERIORES: las de las camaras, colgadas de la boveda; un muro de pantallas en popa y dos grandes
# colgadas sobre las gradas
# =========================================================================================================
def pantallas_altas():
    s = Pantallas()
    fr = Malla()
    for x, z, y in CAMERAS:
        # el juego dibuja la imagen de la camara en el sitio de la marca; aqui va el marco, un poco detras
        fr.caja((x - CAM_W * 0.5 - 0.12, y - 0.14, z - CAM_H * 0.5 - 0.12), (x + CAM_W * 0.5 + 0.12, y - 0.02, z + CAM_H * 0.5 + 0.12))
        top = roof(x, y)
        for sx in (-0.9, 0.9):
            fr.cilindro((x + sx, y - 0.08, z + CAM_H * 0.5 + 0.1), (x + sx, y - 0.08, top), 0.04, 8)
    # muro de pantallas sobre la puerta de popa: 3 x 2
    for i in range(3):
        for j in range(2):
            s.monitor(((i - 1) * 2.7, REAR - 0.12, 5.15 + j * 1.6), (-1, 0, 0), (0, 0, 1), 2.5, 1.4, pie=False, rugoso=True)
    fr.caja((-4.25, REAR - 0.1, 4.3), (4.25, REAR, 6.8))
    # dos grandes, colgadas sobre las gradas y giradas hacia la isla
    for sx in (-1, 1):
        c = Vector((sx * 13.0, -510.5, 8.6))
        aim = (Vector((0.0, -517.0, 8.6)) - c).normalized()
        right = Vector((0, 0, 1)).cross(aim).normalized() * -1
        s.monitor(c, tuple(right), (0, 0, 1), 3.6, 2.0, pie=False, rugoso=True)
        for k in (-1.2, 1.2):
            p = c + right * k - aim * 0.1
            fr.cilindro((p.x, p.y, 8.6 + 1.05), (p.x, p.y, roof(p.x, p.y)), 0.04, 8)
    s.objetos("puente_pantallas_altas")
    fr.objeto("puente_pantallas_altas_soportes", [OSCURO], 0.02, 2)


# =========================================================================================================
# 9. LA SALA EN T TRAS LA PUERTA DE POPA: dos pisos, escalera con puerta de autorizacion, tuneles a las esclusas
# =========================================================================================================
def vestibulo():
    pa, su, te, fr, av, lz, rj = Malla(), Malla(), Malla(), Malla(), Malla(), Malla(), Malla()

    def losa(m, lo, hi):
        """Una pieza que se ve y que choca (suelos, paredes, techos)."""
        m.caja(lo, hi)
        solido(lo, hi)

    def pared_x(x0, x1, y, z0, z1, huecos=()):
        """Pared a lo ancho (en y), con huecos [(xa, xb, za, zb)]."""
        cortes = sorted({x0, x1} | {v for h in huecos for v in h[:2]})
        for xa, xb in zip(cortes[:-1], cortes[1:]):
            tramo = [(z0, z1)]
            for h in huecos:
                if xa >= h[0] - 1e-6 and xb <= h[1] + 1e-6:
                    tramo = [(z0, h[2]), (h[3], z1)]
            for za, zb in tramo:
                if zb - za > 1e-3:
                    losa(pa, (xa, y, za), (xb, y + WALL, zb))

    def pared_y(x, y0, y1, z0, z1, huecos=()):
        """Pared a lo largo (en x fija), con huecos [(ya, yb, za, zb)]."""
        cortes = sorted({y0, y1} | {v for h in huecos for v in h[:2]})
        for ya, yb in zip(cortes[:-1], cortes[1:]):
            tramo = [(z0, z1)]
            for h in huecos:
                if ya >= h[0] - 1e-6 and yb <= h[1] + 1e-6:
                    tramo = [(z0, h[2]), (h[3], z1)]
            for za, zb in tramo:
                if zb - za > 1e-3:
                    losa(pa, (min(x, x + WALL), ya, za), (max(x, x + WALL), yb, zb))

    def marco_puerta(m, centro, eje, ancho, alto, fondo=0.4):
        """Marco achaflanado de una puerta: centro en el suelo, eje = normal de la pared (x o y)."""
        cx, cy, cz = centro
        ax = (1, 0, 0) if eje == "y" else (0, 1, 0)
        pts = [(-ancho / 2, 0.0), (-ancho / 2, alto - 0.3), (-ancho / 2 + 0.3, alto), (ancho / 2 - 0.3, alto), (ancho / 2, alto - 0.3), (ancho / 2, 0.0)]
        path = [(cx + ax[0] * u, cy + ax[1] * u, cz + v) for u, v in pts]
        m.barrido(path, [(-fondo / 2, -0.1), (-fondo / 2, 0.22), (fondo / 2, 0.22), (fondo / 2, -0.1)], up=(0, 1, 0) if eje == "y" else (1, 0, 0))

    y0, y1 = VEST_Y0, VEST_Y1
    top = VEST_TOP
    # --- suelos y techos: planta baja, losa del piso de arriba (con el hueco de la escalera) y techo
    losa(su, (-VEST_X, y0, -FLOOR), (VEST_X, y1, 0.0))
    sx1 = STAIR_X0 + STAIR_STEPS * STAIR_RUN
    hueco_y0 = y1 - 1.4
    for lo, hi in (((-VEST_X, y0), (VEST_X, hueco_y0)), ((-VEST_X, hueco_y0), (STAIR_X0, y1)), ((sx1, hueco_y0), (VEST_X, y1))):
        su.caja((lo[0], lo[1], VEST_FLOOR2 - VEST_SLAB), (hi[0], hi[1], VEST_FLOOR2))
        solido((lo[0], lo[1], VEST_FLOOR2 - VEST_SLAB), (hi[0], hi[1], VEST_FLOOR2))
    losa(te, (-VEST_X - WALL, y0, top), (VEST_X + WALL, y1 + WALL, top + WALL))
    # --- paredes: popa (con el pasillo de la nave), costados (con los tuneles)
    pared_x(-VEST_X - WALL, VEST_X + WALL, y1, -FLOOR, top, [(-VEST_STEM, VEST_STEM, 0.0, 3.4)])
    for s in (-1, 1):
        pared_y(s * VEST_X if s > 0 else -VEST_X - WALL, y0, y1, -FLOOR, top, [(TUN_Y0, TUN_Y1, 0.0, TUN_H)])
    # --- el pasillo de popa hasta el primer tramo de la nave
    ys0, ys1 = y1 + WALL, REAR + VEST_LEN
    losa(su, (-VEST_STEM, ys0, -FLOOR), (VEST_STEM, ys1, 0.0))
    losa(te, (-VEST_STEM - WALL, ys0, 3.6), (VEST_STEM + WALL, ys1, 4.0))
    for s in (-1, 1):
        losa(pa, (min(s * VEST_STEM, s * (VEST_STEM + WALL)), ys0, 0.0), (max(s * VEST_STEM, s * (VEST_STEM + WALL)), ys1, 3.6))
    marco_puerta(fr, (0, y1 + WALL * 0.5, 0.0), "y", 2 * VEST_STEM, 3.4)

    # --- la escalera al piso de arriba, contra la pared de popa, con su puerta de autorizacion al pie
    rise = VEST_FLOOR2 / STAIR_STEPS
    for i in range(1, STAIR_STEPS + 1):
        xa, xb = STAIR_X0 + STAIR_RUN * (i - 1), STAIR_X0 + STAIR_RUN * i
        losa(su, (xa, y1 - 1.3, -FLOOR), (xb, y1, rise * i))
        av.caja((xa, y1 - 1.25, rise * i - 0.004), (xa + 0.06, y1 - 0.05, rise * i + 0.004))
    b = Malla()
    pts_p = [Vector((STAIR_X0 + 0.15, y1 - 1.35, rise + 0.9)), Vector((sx1, y1 - 1.35, VEST_FLOOR2 + 0.9))]
    b.barrido(pts_p, circulo(0.04, 10), mi=0)
    for k in range(7):
        q = pts_p[0] + (pts_p[1] - pts_p[0]) * (k / 6)
        b.cilindro((q.x, q.y, q.z - 0.9), (q.x, q.y, q.z), 0.028, 8, 1)
    solido((STAIR_X0, y1 - 1.42, 0.0), (sx1, y1 - 1.3, VEST_FLOOR2 + 1.0))
    # barandilla del hueco, arriba
    barandilla(b, [(STAIR_X0 - 0.05, y1 - 0.05, VEST_FLOOR2), (STAIR_X0 - 0.05, hueco_y0 - 0.05, VEST_FLOOR2), (sx1 - 1.0, hueco_y0 - 0.05, VEST_FLOOR2)], paso=1.2)
    solido((STAIR_X0 - 0.12, hueco_y0 - 0.12, VEST_FLOOR2), (STAIR_X0, y1, VEST_FLOOR2 + 1.05))
    solido((STAIR_X0 - 0.12, hueco_y0 - 0.12, VEST_FLOOR2), (sx1 - 1.0, hueco_y0, VEST_FLOOR2 + 1.05))
    b.objeto("puente_sala_barandillas", [METAL, REJILLA])
    marco_puerta(fr, (STAIR_X0 - 0.25, y1 - 0.65, 0.0), "x", 1.3, 2.5, 0.3)
    solido((STAIR_X0 - 0.4, y1 - 1.3, 2.5), (STAIR_X0 - 0.1, y1, 2.9))
    # el lector de la puerta de autorizacion: una placa con pantalla y piloto verde
    fr.caja((STAIR_X0 - 0.45, y1 - 1.55, 1.2), (STAIR_X0 - 0.35, y1 - 1.35, 1.55))
    lz.caja((STAIR_X0 - 0.46, y1 - 1.52, 1.4), (STAIR_X0 - 0.455, y1 - 1.38, 1.52))
    av.caja((STAIR_X0 - 0.46, y1 - 1.5, 1.24), (STAIR_X0 - 0.455, y1 - 1.4, 1.3))

    # --- las ventanas del piso de arriba sobre el puente (la pared es la de popa del puente) y dos puestos ante ellas
    for w0, w1 in VEST_WINDOWS:
        pts = [(w0, REAR + WALL * 0.5, 5.6), (w1, REAR + WALL * 0.5, 5.6), (w1, REAR + WALL * 0.5, 8.4), (w0, REAR + WALL * 0.5, 8.4), (w0, REAR + WALL * 0.5, 5.6)]
        fr.barrido(pts, chaflan(0.3, 0.6, 0.06), up=(0, 1, 0))
        fr.barrido([((w0 + w1) * 0.5, REAR + WALL * 0.5, 5.6), ((w0 + w1) * 0.5, REAR + WALL * 0.5, 8.4)], chaflan(0.18, 0.5, 0.04), up=(0, 1, 0))
        fr.caja((w0, REAR + WALL, VEST_FLOOR2 + 0.55), (w1, REAR + WALL + 0.45, VEST_FLOOR2 + 0.62))
        solido((w0, REAR + WALL, VEST_FLOOR2), (w1, REAR + WALL + 0.45, VEST_FLOOR2 + 0.62))
    con = Consolas()
    for w0, w1 in VEST_WINDOWS:
        c = (w0 + w1) * 0.5
        con.consola((c, REAR + WALL + 1.3, 0), (1, 0, 0), (0, 1, 0), VEST_FLOOR2, largo=2.6, tapas=2)
        solido((c - 1.3, REAR + WALL + 0.85, VEST_FLOOR2), (c + 1.3, REAR + WALL + 1.75, VEST_FLOOR2 + 1.0))
    con.objetos("puente_sala_puestos")

    # --- los tuneles a las esclusas: suelo, techo, paredes; ventanales a popa; puertas estancas en cada tramo
    for s in (-1, 1):
        xa, xb = sorted((s * (VEST_X + WALL), s * LOCK_OUT))
        losa(su, (xa, TUN_Y0, -FLOOR), (xb, TUN_Y1, 0.0))
        losa(te, (xa, TUN_Y0 - WALL, TUN_H), (xb, TUN_Y1 + WALL, TUN_H + WALL))
        losa(pa, (xa, TUN_Y0 - WALL, 0.0), (xb, TUN_Y0, TUN_H))
        # pared de popa con ventanales cada 3 m (de 1,0 a 2,8 m)
        xs = [VEST_X + WALL + 1.0 + 3.0 * k for k in range(int((TUN_X - VEST_X - 2.0) / 3.0))]
        huecos = [(min(s * x, s * (x + 2.0)), max(s * x, s * (x + 2.0)), 1.0, 2.8) for x in xs]
        pared_x(xa, xb, TUN_Y1, 0.0, TUN_H, huecos)
        for h in huecos:
            pts = [(h[0], TUN_Y1 + 0.2, 1.0), (h[1], TUN_Y1 + 0.2, 1.0), (h[1], TUN_Y1 + 0.2, 2.8), (h[0], TUN_Y1 + 0.2, 2.8), (h[0], TUN_Y1 + 0.2, 1.0)]
            fr.barrido(pts, chaflan(0.2, 0.5, 0.04), up=(0, 1, 0))
        # puertas estancas: a la salida de la sala, en medio y antes de la esclusa; la esclusa, con la compuerta de
        # fuera cerrada
        for xd in (VEST_X + WALL + 0.3, (VEST_X + TUN_X) * 0.5, TUN_X - 0.3, LOCK_OUT - 0.3):
            x = s * xd
            marco_puerta(fr, (x, (TUN_Y0 + TUN_Y1) * 0.5, 0.0), "x", TUN_Y1 - TUN_Y0, TUN_H, 0.5)
            for k in range(5):
                zz = TUN_H - 0.08
                av.caja((x - 0.26, TUN_Y0 + 0.4 + k * 0.5, zz), (x + 0.26, TUN_Y0 + 0.6 + k * 0.5, zz + 0.04))
            lz.caja((x - 0.27, (TUN_Y0 + TUN_Y1) * 0.5 - 0.15, TUN_H + 0.02), (x - 0.25, (TUN_Y0 + TUN_Y1) * 0.5 + 0.15, TUN_H + 0.1))
            for yy in (TUN_Y0, TUN_Y1 - 0.35):
                solido((x - 0.25, yy, 0.0), (x + 0.25, yy + 0.35, TUN_H))
        xh = s * (LOCK_OUT - 0.3)
        rj.caja((min(xh, xh + s * 0.25), TUN_Y0 + 0.35, 0.0), (max(xh, xh + s * 0.25), TUN_Y1 - 0.35, TUN_H - 0.3))
        solido((min(xh, xh + s * 0.25), TUN_Y0, 0.0), (max(xh, xh + s * 0.25), TUN_Y1, TUN_H))
        for k in range(6):
            av.caja((min(xh, xh - s * 0.01), TUN_Y0 + 0.5, 0.4 + k * 0.45), (max(xh, xh - s * 0.01), TUN_Y1 - 0.5, 0.6 + k * 0.45))
        losa(pa, (min(s * LOCK_OUT, s * (LOCK_OUT + WALL)), TUN_Y0 - WALL, 0.0), (max(s * LOCK_OUT, s * (LOCK_OUT + WALL)), TUN_Y1 + WALL, TUN_H))
        for i in range(2):
            lp = Malla()
            x = s * (VEST_X + 4.0 + i * 8.0)
            lp.caja((x - 1.2, (TUN_Y0 + TUN_Y1) * 0.5 - 0.15, TUN_H - 0.08), (x + 1.2, (TUN_Y0 + TUN_Y1) * 0.5 + 0.15, TUN_H))
            lp.objeto("lampara_tunel_%s_%d" % ("b" if s < 0 else "e", i), [LUZ])
    # --- luces de la sala, abajo y arriba
    for nombre, z, xs_ in (("lampara_sala_baja", VEST_FLOOR2 - VEST_SLAB - 0.08, (-6.0, 6.0)), ("lampara_sala_alta", top - 0.08, (-6.0, 6.0))):
        for i, x in enumerate(xs_):
            lp = Malla()
            lp.caja((x - 2.0, (y0 + y1) * 0.5 - 0.2, z), (x + 2.0, (y0 + y1) * 0.5 + 0.2, z + 0.08))
            lp.objeto("%s_%d" % (nombre, i), [LUZ])
    pa.objeto("puente_sala_paredes", [PARED_T], uv=2.0)
    su.objeto("puente_sala_suelos", [SUELO_T], uv=4.0)
    te.objeto("puente_sala_techos", [TECHO_T], uv=2.0)
    fr.objeto("puente_sala_marcos", [METAL], 0.02)
    av.objeto("puente_sala_aviso", [AVISO])
    lz.objeto("puente_sala_pilotos", [PILOTO_V])
    rj.objeto("puente_sala_compuertas", [CARCASA], 0.02)


# =========================================================================================================
# Escena editable a mano
# =========================================================================================================
def organizar():
    """Deja la escena lista para editarla a mano: las mallas en «puente», los objetos de las booleanas en «cortes», las
    cajas de choque como una malla en «choques» (cada trozo suelto, una caja) y las sillas y los sitios como vacios en
    «sitios». exportar_puente.py lee estas colecciones."""
    def coleccion(nombre):
        c = bpy.data.collections.get(nombre) or bpy.data.collections.new(nombre)
        if c.name not in scene.collection.children:
            scene.collection.children.link(c)
        return c
    cp, cc, ch, cs = coleccion("puente"), coleccion("cortes"), coleccion("choques"), coleccion("sitios")
    for ob in list(scene.collection.objects):
        destino = cc if ob.name.startswith("_") else cp
        destino.objects.link(ob)
        scene.collection.objects.unlink(ob)
    cc.hide_render = True
    # las cajas de choque, en una sola malla
    bm = bmesh.new()
    for x0, y0, z0, x1, y1, z1 in SOLIDS:
        r = bmesh.ops.create_cube(bm, size=1.0)
        for v in r["verts"]:
            v.co = Vector(((x0 + x1) * 0.5 + v.co.x * (x1 - x0), (y0 + y1) * 0.5 + v.co.y * (y1 - y0), (z0 + z1) * 0.5 + v.co.z * (z1 - z0)))
    me = bpy.data.meshes.new("choques")
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new("choques", me)
    ob.display_type = "WIRE"
    ob.hide_render = True
    ch.objects.link(ob)
    ch.hide_render = True
    # las sillas de puesto y los sitios
    for i, (x, y, z, face, kind) in enumerate(SEATS):
        e = bpy.data.objects.new("asiento_%03d" % i, None)
        e.empty_display_type = "SINGLE_ARROW"
        e.empty_display_size = 0.6
        e.location = (x, y, z)
        e.rotation_euler = (math.radians(-90), 0.0, -face)  # la flecha apunta hacia donde mira quien se sienta
        e["tipo"] = kind
        cs.objects.link(e)
    for nombre, (x, y, z) in SPOTS.items():
        e = bpy.data.objects.new("sitio_" + nombre, None)
        e.empty_display_type = "PLAIN_AXES"
        e.empty_display_size = 0.5
        e.location = (x, y, z)
        cs.objects.link(e)
    cs.hide_render = True


def vistas(carpeta):
    os.makedirs(carpeta, exist_ok=True)
    world = bpy.data.worlds.new("espacio")
    world.use_nodes = True
    bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs["Color"].default_value = (0.02, 0.025, 0.04, 1.0)
    scene.world = world
    luces = []

    def luz(p, e):
        ld = bpy.data.lights.new("v", "POINT")
        ld.energy = e
        ld.use_shadow = False
        ob = bpy.data.objects.new("vista_luz", ld)
        ob.location = p
        scene.collection.objects.link(ob)
        luces.append(ob)
    for x in (-15, -5, 5, 15):
        for y in (-525.0, -516.0, -507.0, -500.0):
            luz((x, y, 9.0), 260)
    luz((0, PLATFORM_Z, 1.8), 60)
    cam_d = bpy.data.cameras.new("cam")
    cam_d.lens = 16
    cam_d.clip_start = 0.05
    cam = bpy.data.objects.new("vista_camara", cam_d)
    scene.collection.objects.link(cam)
    scene.camera = cam
    try:
        scene.render.engine = "BLENDER_EEVEE"
    except TypeError:
        pass
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
    tomas = {
        "popa": ((0.0, -499.5, 1.7), (0.0, -525.0, 4.5)),
        "isla": ((0.0, -527.5, PODIUM_H + 1.7), (0.0, -512.0, 3.0)),
        "silla": ((0.0, CHAIR_Z + 0.2, CAP_TOP + 1.25), (0.0, -540.0, 4.0)),
        "alto": ((14.0, -500.5, 9.0), (-4.0, -522.0, 0.0)),
        "gradas": ((-17.0, -506.0, 3.0 + 1.7), (2.0, -528.0, 1.0)),
        "sala": ((0.0, -521.8, 1.6), (0.0, -514.0, 1.2)),
        "puesto": ((-9.5, -519.5, 2.2), (-8.0, -523.0, 1.4)),
    }
    for name, (eye, at) in tomas.items():
        cam.location = eye
        cam.rotation_euler = (Vector(at) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(carpeta, name + ".png")
        bpy.ops.render.render(write_still=True)
    for ob in luces + [cam]:
        bpy.data.objects.remove(ob)


def construir():
    suelo()
    drenajes()
    antepecho()
    ventanal()
    paredes()
    boveda()
    pilotaje()
    gradas()
    isla()
    pantallas_altas()
    vestibulo()
    camino()
    plantilla_silla()


def main(argv):
    construir()
    organizar()
    if len(argv) > 2 and argv[2]:
        vistas(argv[2])
    if len(argv) > 1 and argv[1]:
        bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(argv[1]))
    if argv and argv[0]:
        exp = {"__file__": os.path.join(AQUI, "exportar_puente.py"), "__name__": "exportar_puente"}
        exec(compile(open(exp["__file__"], encoding="utf-8").read(), exp["__file__"], "exec"), exp)
        exp["exportar"](argv[0], os.path.join(RAIZ, "game", "src", "PuenteChoques.cpp"))


if "ARGS" in globals():
    main(ARGS)
else:
    main(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
