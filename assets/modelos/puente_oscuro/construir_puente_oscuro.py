# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Puente OSCURO: la misma sala que assets/modelos/puente (anfiteatro hexagonal de 54,2 m, isla con la silla del
# capitan), pero en grafito y acero pavonado, con desgaste en los cantos, y con la OFICINA DE MANDO en un altillo
# sobre la zona de popa, detras de la silla del capitan.
#
# No toca puente.blend (que se edita a mano): construye todo con construir_puente.py en un Blender sin escena,
# oscurece sus materiales, anade la oficina y guarda puente_oscuro.blend junto a este guion.
#
# La oficina (suelo a OF_Z = 6 m, por encima del pasillo que sube de popa a la isla) tiene tres etapas que se
# suceden de popa a proa, cada una tras una puerta con lector de autorizacion:
#   1. Terminales de bajo nivel (y de -502,4 a -498,4, x +-13): se llega por dos escaleras de 30 peldanos pegadas a
#      la pared de popa, una por banda, con puerta en lo alto.
#   2. Sub-capitanes (y de -506,4 a -502,4, x +-10): cuatro puestos de doble pantalla y paneles de pared.
#   3. Capitan (y de -510 a -506,4, x +-7): escritorio, sofa, armario y la MESA HOLOGRAFICA con el mapa 3D del
#      sistema (estrella, orbitas, planetas) y, por encima, el de los sistemas vecinos. El frente es de cristal sobre
#      el puente, con dos puertas que dan a dos escaleras que bajan a la isla, junto a la silla del capitan.
#
# Uso: blender -b --python construir_puente_oscuro.py -- [--rapido] [--sin-vistas]
#      (vistas en Cycles en vistas/, y puente_oscuro.blend al lado).
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

AQUI = os.path.dirname(os.path.abspath(__file__))
BASE = os.path.normpath(os.path.join(AQUI, "..", "puente", "construir_puente.py"))
ARGV = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
RAPIDO = "--rapido" in ARGV

# --- 1. la sala de siempre ---------------------------------------------------------------------------------------
G = {"__file__": BASE, "__name__": "construir_puente", "ARGS": ["", "", ""]}
_SRC = open(BASE, encoding="utf-8").read()
# los puestos de los artilleros, 0,4 m mas adentro: con 5,4 m el canto de las consolas atravesaba la barandilla de la corona
_A = "GUNNER_SEAT_R, GUNNER_DESK_R, GUNNER_DESK_TOP = 4.6, 5.4, 0.85"
assert _A in _SRC
_SRC = _SRC.replace(_A, "GUNNER_SEAT_R, GUNNER_DESK_R, GUNNER_DESK_TOP = 4.2, 5.0, 0.85")
# ventanales en los costados, entre la proa del cristal curvo (y = -510,8) y la popa: vision angular completa
# cabina ensanchada: de 54,2 a 76 m, para que el cristal curvo (la misma elipse que el ventanal de la nave) envuelva
# hasta los costados
_H = "HALF, TOP, REAR = 27.1, 11.2, -498.0"
assert _H in _SRC
_SRC = _SRC.replace(_H, "HALF, TOP, REAR = 38.0, 11.2, -498.0")
# alas laterales: en las caras diagonales del anfiteatro, pasado un foso, una plataforma a la altura de la grada 4
# que llega al cristal; se cruza por pasarelas (detalles.alas)
_T = "    d = hexdist(x, y)\n    h = 0.0\n"
assert _T in _SRC
_SRC = _SRC.replace(_T, """    d = hexdist(x, y)
    if d >= WING_D0 - WING_GAP and y < WING_Y and abs(x) >= 0.5774 * (y - CY) + 1.0:
        if d < WING_D0:
            return 0.0                                   # el foso que separa el ala de las gradas
        return WING_H if y >= glass_y(x, WING_H) + GLASS_GAP else 0.0
    h = 0.0
""")
_T = "def tier_h(x, y):"
_SRC = _SRC.replace(_T, "WING_D0, WING_GAP, WING_Y, WING_H = 30.4, 1.4, -508.6, 2.8\n"
                    "PASARELAS = [(s * (WING_D0 - WING_GAP * 0.5 - 0.5 * (y - CY)) / 0.8660254, y) for s in (-1, 1) for y in (-517.0, -512.0)]\n\n\n" + _T, 1)
# los cantos con luz de las gradas no pasan por debajo de las pasarelas
_T = "if hi_ != lo_ and abs(px) < HALF - 0.1 and dist_camino(px, py) > 0.7:"
assert _T in _SRC
_SRC = _SRC.replace(_T, "if hi_ != lo_ and abs(px) < HALF - 0.1 and dist_camino(px, py) > 0.7 and all(math.hypot(px - q[0], py - q[1]) > 1.4 for q in PASARELAS):")
_B = "SIDE_BAYS = []"
assert _B in _SRC
_SRC = _SRC.replace(_B, "SIDE_BAYS = [(-510.4, -498.6)]")   # un solo ventanal corrido; montantes en detalles.py
# fuera el parteluz y el travesano de en medio de construir_puente.py: la reticula la pone detalles.ventanales
for _a in ("            fr.barrido([(xw, (b0 + b1) * 0.5, sill), (xw, (b0 + b1) * 0.5, head)], chaflan(0.22, 0.24, 0.05), up=(-s, 0, 0))\n",
           "            fr.barrido([(xw, b0, (sill + head) * 0.5), (xw, b1, (sill + head) * 0.5)], chaflan(0.22, 0.24, 0.05), up=(-s, 0, 0))\n"):
    assert _a in _SRC, _a
    _SRC = _SRC.replace(_a, "")
for _a, _b in (("SIDE_SILL = 4.0 ", "SIDE_SILL = 3.4 "),                     # ventanales mas altos: de 3,3 m
               ("head = min(top0, top1) - WALL - 1.4", "head = min(top0, top1) - WALL - 0.5"),   # a 0,5 m de la boveda
               ("head = min(roof(s * HALF, b0), roof(s * HALF, b1)) - 1.4", "head = min(roof(s * HALF, b0), roof(s * HALF, b1)) - 0.5"),
               # la cuna de proa de los costados (que sube con el cristal curvo) solo llega al alfeizar: encima, cristal
               ("                    pts = [(y0, -FLOOR), (y1, -FLOOR), (y1, zt1 + WALL), (y0, zt0 + WALL)]",
                "                    pts = [(y0, -FLOOR), (y1, -FLOOR), (y1, min(zt1 + WALL, SIDE_SILL)), (y0, min(zt0 + WALL, SIDE_SILL))]")):
    assert _a in _SRC, _a
    _SRC = _SRC.replace(_a, _b)
# traseras de pantallas y tapas con biseles y detalle (traseras.py)
_T = "class Pantallas:"
assert _T in _SRC
_SRC = _SRC.replace(_T, open(os.path.join(AQUI, "traseras.py"), encoding="utf-8").read() + "\n\n" + _T, 1)
_T = "        self.cristal.cara([tuple(p) for p in q], tesela_uv())\n"
assert _T in _SRC
_SRC = _SRC.replace(_T, _T + "        trasera_pantalla(self.marco, self.marco, self.marco, self.marco, M, w + 2 * bezel, h + 2 * bezel, -depth)\n", 1)
_T = "            cu.caja_c((0, 0, -0.04), (tw - 0.06, 0.74, 0.08), 0, Mc)\n"
assert _T in _SRC
_SRC = _SRC.replace(_T, _T + "            trasera_pantalla(cu, go, mt, rj, Mc, tw - 0.06, 0.74, -0.08)\n", 1)
exec(compile(_SRC, BASE, "exec"), G)
Malla, Consolas, Sillas, Pantallas = G["Malla"], G["Consolas"], G["Sillas"], G["Pantallas"]
barandilla, pasamanos_escalera, cojin, circulo, rect, redondea = (G[k] for k in (
    "barandilla", "pasamanos_escalera", "cojin", "circulo", "rect", "redondea"))
mat, tier_h, MATS = G["mat"], G["tier_h"], G["MATS"]
REAR, WALL, RING_TOP, CAP_TOP, CHAIR_Z, PLATFORM_Z = (G[k] for k in ("REAR", "WALL", "RING_TOP", "CAP_TOP", "CHAIR_Z", "PLATFORM_Z"))
scene = bpy.context.scene

OF_Z = 6.0                      # suelo de la oficina
LOSA = 0.4                      # grosor de su losa (por debajo quedan 5,6 m: el pasillo de la isla llega a 3,15)
ALTO = 3.4                      # alto libre de cada sala
YR = REAR - 0.02                # cara de dentro de la pared de popa
ETAPAS = [                      # (nombre, y0 proa, y1 popa, semiancho)
    ("terminales", -502.4, YR, 13.0),
    ("subcapitanes", -506.4, -502.4, 10.0),
    ("capitan", -510.0, -506.4, 7.0),
]
PUERTA = 0.8                    # media anchura de las puertas entre etapas
ESC_X = 0.0                     # la escalera central que baja del frente de la oficina a la isla
ESC_HW = 0.8                    # su media anchura (y la de su puerta)
ESC_Y1 = -513.4                 # donde llegan, sobre la corona de los artilleros (RING_TOP)
LAT_X0, LAT_X1 = 13.2, 21.6     # escaleras de la pared de popa (del rellano a OF_Z al pie, en el suelo)
LAT_Y0, LAT_Y1 = YR - 1.8, YR   # su anchura, pegadas a la pared de popa


# --- 2. materiales oscuros con desgaste en los cantos ----------------------------------------------------------
def desgaste(m, base_rgb, metal_rgb=(0.42, 0.43, 0.45), cantos=0.006, fuerza=1.0):
    """Cantos con el pavonado gastado: el nodo Bevel da la normal redondeada; donde se aparta de la normal real hay
    canto, y ahi la pintura deja ver acero mas claro, mas liso y metalico. La oclusion oscurece las juntas.
    (Cycles; al juego llega horneado, como en pilotos/halo_pasillo.)"""
    nt = m.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    bev = nt.nodes.new("ShaderNodeBevel")
    bev.samples = 6
    bev.inputs["Radius"].default_value = cantos
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    dot = nt.nodes.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    nt.links.new(bev.outputs["Normal"], dot.inputs[0])
    nt.links.new(geo.outputs["Normal"], dot.inputs[1])
    rng = nt.nodes.new("ShaderNodeMapRange")
    rng.inputs["From Min"].default_value = 0.995
    rng.inputs["From Max"].default_value = 0.93
    rng.inputs["To Max"].default_value = fuerza
    nt.links.new(dot.outputs["Value"], rng.inputs["Value"])
    # algo de ruido para que el desgaste no sea una linea perfecta
    tex = nt.nodes.new("ShaderNodeTexNoise")
    tex.inputs["Scale"].default_value = 40.0
    mul = nt.nodes.new("ShaderNodeMath")
    mul.operation = "MULTIPLY"
    mul.use_clamp = True
    nt.links.new(rng.outputs["Result"], mul.inputs[0])
    gan = nt.nodes.new("ShaderNodeMath")
    gan.operation = "MULTIPLY_ADD"
    gan.inputs[1].default_value = 1.6
    gan.inputs[2].default_value = -0.2
    nt.links.new(tex.outputs["Fac"], gan.inputs[0])
    nt.links.new(gan.outputs["Value"], mul.inputs[1])
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.inputs["Distance"].default_value = 0.15
    # color de base: lo que hubiera (textura o color) por el tinte oscuro, mezclado con el acero en los cantos
    col_in = bsdf.inputs["Base Color"]
    tinte = nt.nodes.new("ShaderNodeMix")
    tinte.data_type = "RGBA"
    tinte.blend_type = "MULTIPLY"
    tinte.inputs["Factor"].default_value = 1.0
    if col_in.is_linked:
        nt.links.new(col_in.links[0].from_socket, tinte.inputs["A"])
    else:
        tinte.inputs["A"].default_value = (1, 1, 1, 1)
    tinte.inputs["B"].default_value = (*base_rgb, 1.0)
    occ = nt.nodes.new("ShaderNodeMix")
    occ.data_type = "RGBA"
    occ.blend_type = "MULTIPLY"
    nt.links.new(tinte.outputs["Result"], occ.inputs["A"])
    nt.links.new(ao.outputs["Color"], occ.inputs["B"])
    occ.inputs["Factor"].default_value = 0.6
    canto = nt.nodes.new("ShaderNodeMix")
    canto.data_type = "RGBA"
    nt.links.new(mul.outputs["Value"], canto.inputs["Factor"])
    nt.links.new(occ.outputs["Result"], canto.inputs["A"])
    canto.inputs["B"].default_value = (*metal_rgb, 1.0)
    nt.links.new(canto.outputs["Result"], col_in)
    for nombre, vb in (("Roughness", 0.28), ("Metallic", 1.0)):
        s = bsdf.inputs[nombre]
        mx = nt.nodes.new("ShaderNodeMix")
        mx.inputs["A"].default_value = s.default_value
        mx.inputs["B"].default_value = vb
        nt.links.new(mul.outputs["Value"], mx.inputs["Factor"])
        nt.links.new(mx.outputs["Result"], s)


# tinte que se aplica a cada material de la sala (los que dan luz se quedan como estan)
TINTES = {
    "casco": ((0.07, 0.075, 0.085), 0.45, 0.6), "panel": ((0.10, 0.105, 0.12), 0.42, 0.5),
    "oscuro": ((0.035, 0.037, 0.042), 0.45, 0.4), "carcasa": ((0.06, 0.063, 0.07), 0.5, 0.5),
    "metal": ((0.16, 0.165, 0.175), 0.3, 1.0), "perno": ((0.2, 0.2, 0.21), 0.3, 1.0),
    "rejilla": ((0.06, 0.062, 0.068), 0.45, 0.9), "chapa": ((0.09, 0.092, 0.1), 0.45, 0.8),
    "negro": ((0.02, 0.02, 0.022), 0.85, 0.0),
    "tela": ((0.05, 0.035, 0.03), 0.55, 0.0), "tela_costura": ((0.25, 0.14, 0.05), 0.6, 0.0),   # cuero oscuro
    "suelo_puente": ((0.16, 0.16, 0.17), None, None), "rejilla_puente": ((0.2, 0.2, 0.21), None, None),
    "techo_puente": ((0.13, 0.135, 0.15), None, None), "pared_puente": ((0.15, 0.155, 0.17), None, None),
}


def oscurecer():
    for m in list(bpy.data.materials):
        if not m.use_nodes or m.name not in TINTES:
            continue
        rgb, rough, metal = TINTES[m.name]
        bsdf = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        if rough is not None:
            bsdf.inputs["Roughness"].default_value = rough
            bsdf.inputs["Metallic"].default_value = metal
        if not m.name.startswith("tela"):
            desgaste(m, rgb, fuerza=0.0 if m.name == "negro" else 1.0)
        else:
            bsdf.inputs["Base Color"].default_value = (*rgb, 1.0)
            bsdf.inputs["Sheen Weight"].default_value = 0.3
    # las luces blancas pasan a ambar y cian, mas bajas: la sala vive de sus pantallas
    for nombre, rgb, e in (("luz", (0.55, 0.85, 1.0), 2.5), ("luz_azul", (0.15, 0.7, 1.0), 3.0)):
        if nombre in MATS:
            b = next(n for n in MATS[nombre].node_tree.nodes if n.type == "BSDF_PRINCIPLED")
            b.inputs["Emission Color"].default_value = (*rgb, 1.0)
            b.inputs["Emission Strength"].default_value = e


def nuevo_mat(nombre, rgb, rough=0.4, metal=0.0, emit=0.0, trans=0.0, alfa=1.0):
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*rgb, 1.0)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emit:
        b.inputs["Emission Color"].default_value = (*rgb, 1.0)
        b.inputs["Emission Strength"].default_value = emit
    if trans:
        b.inputs["Transmission Weight"].default_value = trans
    if alfa < 1.0:
        b.inputs["Alpha"].default_value = alfa
    MATS[nombre] = m
    return m


# --- 3. la oficina ---------------------------------------------------------------------------------------------
SOLIDOS = []


def solido(lo, hi):
    SOLIDOS.append((min(lo[0], hi[0]), min(lo[1], hi[1]), min(lo[2], hi[2]), max(lo[0], hi[0]), max(lo[1], hi[1]), max(lo[2], hi[2])))


def oficina():
    P = MATS
    BLIND = nuevo_mat("oficina_blindaje", (0.05, 0.052, 0.058), 0.45, 0.7)
    desgaste(BLIND, (0.05, 0.052, 0.058))
    CRISTAL = nuevo_mat("oficina_cristal", (0.55, 0.65, 0.7), 0.04, 0.0, trans=1.0)
    CUERO = nuevo_mat("oficina_cuero", (0.06, 0.03, 0.02), 0.5)
    MADERA = nuevo_mat("oficina_bambu_oscuro", (0.09, 0.05, 0.025), 0.35)   # bambu barnizado, tostado
    AMBAR = nuevo_mat("oficina_luz_ambar", (1.0, 0.55, 0.15), emit=6.0)
    CIAN = nuevo_mat("oficina_luz_cian", (0.2, 0.8, 1.0), emit=5.0)
    ROJO = nuevo_mat("oficina_luz_roja", (1.0, 0.12, 0.08), emit=5.0)
    HOLO = nuevo_mat("holo_mapa", (0.25, 0.75, 1.0), emit=4.0, alfa=0.35)
    HAZ = nuevo_mat("holo_mapa_haz", (0.2, 0.6, 1.0), emit=0.25, alfa=0.04)
    HAZ.surface_render_method = "BLENDED"
    ESTRELLA = nuevo_mat("holo_mapa_estrella", (1.0, 0.7, 0.3), emit=12.0)
    for m in (HOLO,):
        m.surface_render_method = "BLENDED"

    es, gl, lz, cu, mb, mt, ca = Malla(), Malla(), Malla(), Malla(), Malla(), Malla(), Malla()
    z0 = OF_Z

    # losas, techos y muros de cada etapa
    for i, (nombre, ya, yb, sx) in enumerate(ETAPAS):
        es.caja((-sx, ya, z0 - LOSA), (sx, yb, z0), 0)
        solido((-sx, ya, z0 - LOSA), (sx, yb, z0))
        es.caja((-sx, ya, z0 + ALTO), (sx, yb, z0 + ALTO + 0.3), 0)
        # canto inferior de la losa: viga achaflanada con piloto ambar
        es.caja((-sx - 0.05, ya - 0.05, z0 - LOSA - 0.25), (sx + 0.05, ya + 0.35, z0 - LOSA), 0)
        lz.caja((-sx + 0.2, ya - 0.06, z0 - LOSA - 0.12), (sx - 0.2, ya - 0.05, z0 - LOSA - 0.09), 0)
        # techo: casetones con tira de luz
        for k in range(int(2 * sx / 2.0)):
            xa = -sx + 0.3 + k * 2.0
            if xa + 1.6 > sx:
                break
            es.caja((xa, ya + 0.3, z0 + ALTO - 0.12), (xa + 1.6, yb - 0.3, z0 + ALTO), 0)
            lz.caja((xa + 0.7, ya + 0.5, z0 + ALTO - 0.13), (xa + 0.9, yb - 0.5, z0 + ALTO - 0.12), 1)
        # muros laterales: zocalo, ventana corrida sobre el puente, dintel
        for s in (-1, 1):
            x0, x1 = sorted((s * sx, s * (sx + 0.25)))
            huecos = []
            if nombre == "terminales":
                huecos = [(YR - 1.8, YR - 0.2)]                  # puerta al rellano de la escalera de popa
            cortes = sorted({ya, yb} | {v for h in huecos for v in h})
            for a, b in zip(cortes[:-1], cortes[1:]):
                es.caja((x0, a, z0), (x1, b, z0 + 1.0) if not any(h[0] <= a < h[1] for h in huecos) else (x1, b, z0), 0)
                if any(h[0] <= a < h[1] for h in huecos):
                    es.caja((x0, a, z0 + 2.6), (x1, b, z0 + ALTO), 0)
                    solido((x0, a, z0 + 2.6), (x1, b, z0 + ALTO))
                    continue
                solido((x0, a, z0), (x1, b, z0 + ALTO))
                gl.caja((x0 + 0.1, a, z0 + 1.0), (x1 - 0.1, b, z0 + 2.9), 0)
                es.caja((x0, a, z0 + 2.9), (x1, b, z0 + ALTO), 0)
                for y in [a + (b - a) * q / max(1, round((b - a) / 1.3)) for q in range(round((b - a) / 1.3) + 1)]:
                    es.caja((x0 - 0.03, y - 0.06, z0 + 1.0), (x1 + 0.03, y + 0.06, z0 + 2.9), 0)   # montantes
            lz.caja((x0 - 0.01 if s < 0 else x1, ya + 0.2, z0 + 0.08), (x0 if s < 0 else x1 + 0.01, yb - 0.2, z0 + 0.11), 0)
        # tramos de frente que sobresalen de la etapa de mas a proa
        if i + 1 < len(ETAPAS):
            sx2 = ETAPAS[i + 1][3]
            for s in (-1, 1):
                x0, x1 = sorted((s * sx2, s * sx))
                es.caja((x0, ya - 0.25, z0), (x1, ya, z0 + 1.0), 0)
                gl.caja((x0, ya - 0.18, z0 + 1.0), (x1, ya - 0.07, z0 + 2.9), 0)
                es.caja((x0, ya - 0.25, z0 + 2.9), (x1, ya, z0 + ALTO), 0)
                solido((x0, ya - 0.25, z0), (x1, ya, z0 + ALTO))
            # mampara con puerta de autorizacion hacia la siguiente etapa
            yb2 = ETAPAS[i + 1][2]
            for s in (-1, 1):
                x0, x1 = sorted((s * PUERTA, s * sx2))
                es.caja((x0, yb2 - 0.12, z0), (x1, yb2 + 0.12, z0 + 0.9), 0)
                gl.caja((x0, yb2 - 0.04, z0 + 0.9), (x1, yb2 + 0.04, z0 + 2.7), 0)
                es.caja((x0, yb2 - 0.12, z0 + 2.7), (x1, yb2 + 0.12, z0 + ALTO), 0)
                solido((x0, yb2 - 0.12, z0), (x1, yb2 + 0.12, z0 + ALTO))
            puerta_corredera(es, lz, mt, yb2, z0, 2 if i == 1 else 1, None)
    # frente de la oficina del capitan: cristal inclinado y la puerta central de la escalera de la isla
    ya = ETAPAS[2][1]
    sx = ETAPAS[2][3]
    cortes = [-sx, -ESC_HW, ESC_HW, sx]
    for a, b in zip(cortes[:-1], cortes[1:]):
        if abs((a + b) / 2) < ESC_HW:
            es.caja((a, ya - 0.25, z0 + 2.5), (b, ya, z0 + ALTO), 0)
            continue
        es.caja((a, ya - 0.25, z0), (b, ya, z0 + 0.7), 0)
        gl.solido([(a, ya - 0.12, z0 + 0.7), (b, ya - 0.12, z0 + 0.7), (b, ya - 0.03, z0 + 0.7), (a, ya - 0.03, z0 + 0.7)],
                  [(a, ya + 0.35, z0 + 3.1), (b, ya + 0.35, z0 + 3.1), (b, ya + 0.44, z0 + 3.1), (a, ya + 0.44, z0 + 3.1)])
        es.caja((a, ya - 0.25, z0 + 3.1), (b, ya + 0.5, z0 + ALTO), 0)
        solido((a, ya - 0.25, z0), (b, ya, z0 + ALTO))
    for xp in (-ESC_HW, ESC_HW):                       # jambas de la puerta central
        es.caja((xp - 0.08, ya - 0.3, z0), (xp + 0.08, ya + 0.05, z0 + ALTO), 0)
    for s in (-1, 1):                                  # hojas abiertas, metidas en el muro
        es.caja((s * (ESC_HW + 0.1), ya - 0.2, z0 + 0.02), (s * (ESC_HW + 0.1) + s * 0.6, ya - 0.14, z0 + 2.45), 0)
    lz.caja((-ESC_HW + 0.2, ya - 0.27, z0 + 2.38), (ESC_HW - 0.2, ya - 0.25, z0 + 2.42), 1)

    escaleras_isla(es, lz, mt)
    escaleras_popa(es, lz, mt)
    pilares(es, lz)

    # etapa 1: terminales de bajo nivel, de cara a popa
    co = Consolas()
    si = Sillas()
    na, ya1, yb1, sx1 = ETAPAS[0]
    for x in (-9.5, -5.0, 5.0, 9.5):
        co.consola((x, ya1 + 1.0, 0), (1, 0, 0), (0, 1, 0), z0, largo=1.6, tapas=1)
        si.silla(Vector((x, ya1 + 2.05, z0)), math.pi, 0.95)
    # paneles de pared a popa, entre las ventanas del vestibulo
    pa = Pantallas()
    for x in (-12.0, -3.0, 3.0, 12.0):
        pa.monitor((x, yb1 - 0.12, z0 + 1.7), (-1, 0, 0), (0, 0, 1), 1.3, 0.75, pie=False, rugoso=True)
        mt.caja((x - 0.75, yb1 - 0.1, z0 + 0.9), (x + 0.75, yb1, z0 + 1.15), 0)
    # etapa 2: sub-capitanes, puestos de doble pantalla de cara a proa y paneles de mando en los muros
    na, ya2, yb2, sx2 = ETAPAS[1]
    for x in (-7.0, -3.3, 3.3, 7.0):
        co.consola((x, ya2 + 1.4, 0), (1, 0, 0), (0, 1, 0), z0, largo=2.4, tapas=2)
        si.silla(Vector((x, ya2 + 2.5, z0)), math.pi, 1.0)
    for s in (-1, 1):
        for y in (ya2 + 1.0, ya2 + 2.6):
            pa.monitor((s * (sx2 - 0.15), y, z0 + 2.2), (0, -s, 0), (0, 0, 1), 1.1, 0.6, pie=False)
    # etapa 3: el capitan
    na, ya3, yb3, sx3 = ETAPAS[2]
    mesa_holo(mb, mt, lz, Vector((0.0, (ya3 + yb3) / 2 + 0.2, z0)), HOLO, ESTRELLA, HAZ)
    escritorio(mb, mt, ca, cu, pa, si, Vector((-4.8, (ya3 + yb3) / 2, z0)))
    sofa(cu, mt, Vector((sx3 - 0.75, (ya3 + yb3) / 2 + 0.1, z0)))
    for s in (-1, 1):                                 # armarios bajos de bambu oscuro bajo el cristal
        mb.caja((s * 5.4 - 0.9, ya3 + 0.1, z0), (s * 5.4 + 0.9, ya3 + 0.6, z0 + 0.65), 0)
        mt.caja((s * 5.4 - 0.85, ya3 + 0.55, z0 + 0.3), (s * 5.4 + 0.85, ya3 + 0.62, z0 + 0.33), 0)
    # alfombra de la sala del capitan
    cu.caja((-sx3 + 0.6, ya3 + 0.8, z0), (sx3 - 0.6, yb3 - 0.6, z0 + 0.012), 0)
    # rotulos de cada etapa sobre las puertas (placas con franja luminosa)
    for (na_, ya_, yb_, sx_), color in zip(ETAPAS[1:], (1, 2)):
        lz.caja((-0.9, yb_ - 0.16, z0 + 2.85), (0.9, yb_ - 0.13, z0 + 3.0), color)

    co.objetos("oficina_consolas")
    si.objetos("oficina_sillas")
    pa.objetos("oficina")
    es.objeto("oficina_estructura", [BLIND], 0.045, 4, uv=2.0)   # bordes redondeados
    gl.objeto("oficina_cristal", [CRISTAL])
    lz.objeto("oficina_luces", [AMBAR, CIAN, ROJO])
    cu.objeto("oficina_tapizado", [CUERO], recalc=False, liso=True)
    mb.objeto("oficina_muebles", [MADERA, P["oscuro"]], 0.01, 2)
    mt.objeto("oficina_metal", [P["metal"]], 0.004, 1)
    ca.objeto("oficina_cajones", [P["carcasa"]], 0.006, 1)


def puerta_corredera(es, lz, mt, y, z0, nivel, _):
    """Puerta de dos hojas cerrada en la mampara, marco grueso y lector de tarjeta con piloto (rojo = autorizacion
    de sub-capitan o capitan)."""
    for s in (-1, 1):
        es.caja((s * 0.02, y - 0.05, z0 + 0.01), (s * PUERTA, y + 0.05, z0 + 2.6), 0)
        lz.caja((s * 0.03, y - 0.06, z0 + 1.2), (s * 0.09, y - 0.05, z0 + 1.5), 1)
        es.caja((s * PUERTA, y - 0.2, z0), (s * (PUERTA + 0.16), y + 0.2, z0 + 2.75), 0)
    es.caja((-PUERTA - 0.16, y - 0.2, z0 + 2.6), (PUERTA + 0.16, y + 0.2, z0 + 2.8), 0)
    for sy in (-1, 1):                               # lector a cada lado
        yy = y + sy * 0.22
        mt.caja((PUERTA + 0.25, yy - 0.02, z0 + 1.2), (PUERTA + 0.43, yy + 0.02, z0 + 1.5), 0)
        lz.caja((PUERTA + 0.29, yy + sy * 0.021 - 0.002, z0 + 1.43), (PUERTA + 0.39, yy + sy * 0.021 + 0.002, z0 + 1.46), nivel)


def zanca(es, a, b, grueso, m, bajo=0.38, alto=0.05):
    """Zanca de chapa de a (arriba) a b (abajo), partida en m secciones con una junta de 1,5 cm entre ellas (como
    paneles atornillados), cada una con su bisel, y una pletina de refuerzo algo saliente a lo largo de su canto de
    abajo, partida igual. grueso: vector del espesor (perpendicular al plano de la zanca)."""
    gap = 0.015
    L = (b - a).length
    for j in range(m):
        f0, f1 = j / m + (gap / L if j else 0.0), (j + 1) / m - (gap / L if j < m - 1 else 0.0)
        p, q = a + (b - a) * f0, a + (b - a) * f1
        cara = [p + Vector((0, 0, -bajo)), p + Vector((0, 0, alto)), q + Vector((0, 0, alto)), q + Vector((0, 0, -bajo))]
        es.solido(cara, [c + grueso for c in cara], 0)
        # pletina del canto de abajo, que sobresale del espesor por los dos lados
        pl = [p + Vector((0, 0, -bajo)), p + Vector((0, 0, -bajo + 0.07)), q + Vector((0, 0, -bajo + 0.07)), q + Vector((0, 0, -bajo))]
        e = grueso.normalized() * 0.02
        es.solido([c - e for c in pl], [c + grueso + e for c in pl], 0)


def escaleras_isla(es, lz, mt):
    """Del frente de la oficina (OF_Z) a la corona de los artilleros (RING_TOP), detras de la silla del capitan: una
    escalera central de 15 peldanos, zancas de chapa, peldanos de rejilla con filo luminoso y pasamanos."""
    ya = ETAPAS[2][1]
    n = 15
    rise = (OF_Z - RING_TOP) / n
    run = (ya - 0.25 - ESC_Y1) / n
    for s in (1,):
        x0, x1 = ESC_X - ESC_HW + 0.05, ESC_X + ESC_HW - 0.05
        es.caja((x0, ya - 1.0, OF_Z - 0.2), (x1, ya - 0.25, OF_Z), 0)          # descansillo ante la puerta
        solido((x0, ya - 1.0, OF_Z - 0.2), (x1, ya - 0.25, OF_Z))
        for k in range(n):
            yb = ya - 1.0 - run * k
            z = OF_Z - rise * (k + 1)
            es.caja((x0 + 0.06, yb - run - 0.03, z - 0.05), (x1 - 0.06, yb, z), 0)
            lz.caja((x0 + 0.1, yb - run - 0.035, z - 0.012), (x1 - 0.1, yb - run - 0.03, z - 0.004), 0)
            solido((x0, yb - run, z - 0.05), (x1, yb, z))
        y_fin = ya - 1.0 - run * n
        for xz in (x0, x1 - 0.06):                                             # zancas
            zanca(es, Vector((xz, ya - 1.0, OF_Z)), Vector((xz, y_fin, RING_TOP)), Vector((0.06, 0, 0)), 6)
            pasamanos_escalera(mt, xz + 0.03, ya - 1.0, OF_Z, y_fin, RING_TOP, alto=0.95, postes=5)
        # pie de la escalera sobre la corona: zapata
        es.caja((x0 - 0.05, y_fin - 0.2, RING_TOP - 0.02), (x1 + 0.05, y_fin + 0.4, RING_TOP + 0.01), 0)


def escaleras_popa(es, lz, mt):
    """Del suelo de la zona de popa al rellano de la oficina, pegadas a la pared de popa: 30 peldanos de 0,2 m."""
    n = 30
    rise = OF_Z / n
    run = (LAT_X1 - LAT_X0) / n
    for s in (-1, 1):
        # rellano de llegada, ante la puerta lateral de la etapa 1
        xa, xb = sorted((s * ETAPAS[0][3], s * LAT_X0))
        es.caja((xa, LAT_Y0, OF_Z - LOSA), (xb, LAT_Y1, OF_Z), 0)
        solido((xa, LAT_Y0, OF_Z - LOSA), (xb, LAT_Y1, OF_Z))
        for k in range(n):
            xk0 = LAT_X0 + run * k
            z = OF_Z - rise * k
            xa, xb = sorted((s * xk0, s * (xk0 + run + 0.03)))
            es.caja((xa, LAT_Y0 + 0.05, z - 0.06), (xb, LAT_Y1 - 0.05, z), 0)
            lz.caja((xa if s > 0 else xb - 0.005, LAT_Y0 + 0.1, z - 0.015), (xa + 0.005 if s > 0 else xb, LAT_Y1 - 0.1, z - 0.005), 0)
            solido((xa, LAT_Y0, z - 0.06), (xb, LAT_Y1, z))
        # zanca exterior y pasamanos del lado del puente
        p0 = Vector((s * LAT_X0, LAT_Y0, OF_Z))
        p1 = Vector((s * LAT_X1, LAT_Y0, 0.0))
        zanca(es, Vector((p0.x, LAT_Y0, OF_Z)), Vector((p1.x, LAT_Y0, 0.0)), Vector((0, 0.06, 0)), 10)
        barandilla(mt, [(s * ETAPAS[0][3] + s * 0.25, LAT_Y0 - 0.02, OF_Z), (s * LAT_X0, LAT_Y0 - 0.02, OF_Z)], alto=1.05, paso=1.0)
        # pasamanos inclinado: a lo largo de x
        n_p = 6
        a, b = Vector((s * LAT_X0, LAT_Y0 + 0.03, OF_Z)), Vector((s * LAT_X1, LAT_Y0 + 0.03, 0.0))
        top = [a + Vector((0, 0, 0.95)), b + Vector((0, 0, 0.95))]
        mt.barrido(top, circulo(0.04, 10))
        mt.barrido([a + Vector((0, 0, 0.5)), b + Vector((0, 0, 0.5))], circulo(0.022, 8))
        for k in range(n_p + 1):
            p = a + (b - a) * (k / n_p)
            mt.cilindro(p, p + Vector((0, 0, 0.95)), 0.028, 8)
        # pared de popa iluminada a lo largo de la escalera
        lz.solido([(s * LAT_X0, YR - 0.01, OF_Z + 0.3), (s * LAT_X0, YR - 0.01, OF_Z + 0.34), (s * LAT_X1, YR - 0.01, 0.34), (s * LAT_X1, YR - 0.01, 0.3)],
                  [(s * LAT_X0, YR, OF_Z + 0.3), (s * LAT_X0, YR, OF_Z + 0.34), (s * LAT_X1, YR, 0.34), (s * LAT_X1, YR, 0.3)], 1)


def pilares(es, lz):
    """Pilares bajo el altillo: de las gradas o del suelo a la losa, fuera del pasillo de la isla y del camino."""
    sitios = [(3.6, -509.6), (6.6, -509.6), (6.6, -506.4), (10.0, -506.4), (10.0, -502.4), (12.8, -502.4), (12.8, -499.2)]   # esquinas rectas bajo los cantos de las losas
    for s in (-1, 1):
        for x, y in sitios:
            x *= s
            h = tier_h(x, y)
            es.cilindro((x, y, h), (x, y, OF_Z - LOSA - 0.25), 0.22, 12)
            es.cilindro((x, y, h), (x, y, h + 0.15), 0.34, 12)
            es.cilindro((x, y, OF_Z - LOSA - 0.45), (x, y, OF_Z - LOSA - 0.25), 0.34, 12, r1=0.42)
            lz.cilindro((x, y, h + 1.6), (x, y, h + 1.66), 0.225, 12, 0)
            solido((x - 0.25, y - 0.25, h), (x + 0.25, y + 0.25, OF_Z - LOSA))


def mesa_holo(mb, mt, lz, c, HOLO, ESTRELLA, HAZ):
    """Mesa holografica del capitan: pie hexagonal, tablero de cristal negro con anillo de proyectores y, encima, el
    mapa 3D del sistema (estrella, orbitas inclinadas, planetas con su marca) y una nube de sistemas vecinos con sus
    rutas. Las piezas holo_* las dibuja el juego sumando luz, como los hologramas del pilotaje."""
    r = 1.15
    hexa = lambda rr, z: [(c.x + rr * math.cos(i * math.pi / 3 + math.pi / 6), c.y + rr * math.sin(i * math.pi / 3 + math.pi / 6)) for i in range(6)]
    mb.prisma(hexa(0.55, 0), c.z, c.z + 0.12, 1)
    mb.tronco(hexa(0.45, 0), c.z + 0.12, hexa(0.75, 0), c.z + 0.85, 1)
    mb.prisma(hexa(r + 0.12, 0), c.z + 0.85, c.z + 0.95, 1)
    mt.cilindro(c + Vector((0, 0, 0.95)), c + Vector((0, 0, 0.97)), r, 48)
    lz.barrido([c + Vector(((r - 0.1) * math.cos(t), (r - 0.1) * math.sin(t), 0.972)) for t in [2 * math.pi * i / 64 for i in range(64)]], rect(0.03, 0.006), closed=True, mi=1)
    for k in range(12):                              # proyectores alrededor del tablero
        a = 2 * math.pi * k / 12
        p = c + Vector((math.cos(a) * (r - 0.06), math.sin(a) * (r - 0.06), 0.97))
        mt.cilindro(p, p + Vector((0, 0, 0.04)), 0.03, 8)
        lz.cilindro(p + Vector((0, 0, 0.04)), p + Vector((0, 0, 0.045)), 0.022, 8, 1)
    ho, st = Malla(), Malla()
    zc = c.z + 1.55
    centro = Vector((c.x, c.y, zc))
    # estrella y su corona
    bmesh.ops.create_icosphere(st.bm, subdivisions=3, radius=0.09, matrix=Matrix.Translation(centro))
    # plano de la ecliptica: rejilla circular
    for rr in (0.2, 0.4, 0.6, 0.8, 1.0):
        ho.barrido([centro + Vector((rr * math.cos(t), rr * math.sin(t), -0.002)) for t in [2 * math.pi * i / 64 for i in range(64)]],
                   circulo(0.0025, 4), closed=True)
    for k in range(12):
        a = 2 * math.pi * k / 12
        ho.barrido([centro + Vector((0.12 * math.cos(a), 0.12 * math.sin(a), -0.002)), centro + Vector((1.02 * math.cos(a), 1.02 * math.sin(a), -0.002))], circulo(0.0015, 4))
    # orbitas inclinadas con su planeta y una marca vertical hasta la ecliptica
    orbitas = [(0.24, 3.0, 0.0, 0.025), (0.36, 7.0, 1.2, 0.03), (0.52, 2.0, 2.6, 0.045), (0.7, 11.0, 4.0, 0.04), (0.92, 5.0, 5.3, 0.06)]
    for rr, inc, fase, rp in orbitas:
        R = Matrix.Rotation(math.radians(inc), 3, "X")
        pts = [centro + R @ Vector((rr * math.cos(t), rr * math.sin(t), 0)) for t in [2 * math.pi * i / 72 for i in range(72)]]
        ho.barrido(pts, circulo(0.004, 4), closed=True)
        pp = centro + R @ Vector((rr * math.cos(fase), rr * math.sin(fase), 0))
        bmesh.ops.create_icosphere(ho.bm, subdivisions=2, radius=rp, matrix=Matrix.Translation(pp))
        ho.cilindro(pp, Vector((pp.x, pp.y, zc)), 0.002, 4)
        ho.barrido([pp + Vector((rp * 1.8 * math.cos(t), rp * 1.8 * math.sin(t), 0)) for t in [2 * math.pi * i / 16 for i in range(16)]], circulo(0.002, 4), closed=True)
    # haz de los proyectores: cono hueco muy tenue del tablero al mapa
    hz = Malla()
    hz.barrido([c + Vector((0, 0, 0.98)), c + Vector((0, 0, 1.52))], circulo(1.0, 48), caps=False)
    hz.objeto("holo_mapa_haz", [HAZ], recalc=False)
    # sistemas vecinos por encima: puntos con rutas
    import random
    rnd = random.Random(11)
    vecinos = [centro + Vector((rnd.uniform(-0.9, 0.9), rnd.uniform(-0.9, 0.9), rnd.uniform(0.45, 0.85))) for _ in range(18)]
    for v in vecinos:
        bmesh.ops.create_icosphere(ho.bm, subdivisions=1, radius=0.018, matrix=Matrix.Translation(v))
    for a, b in zip(vecinos, vecinos[1:]):
        if (a - b).length < 0.8:
            ho.cilindro(a, b, 0.0018, 4)
    ho.objeto("holo_mapa_sistema", [HOLO], recalc=False)
    st.objeto("holo_mapa_estrella", [ESTRELLA], smooth=True)
    for p in bpy.data.objects["holo_mapa_estrella"].data.polygons:
        p.use_smooth = True


def escritorio(mb, mt, ca, cu, pa, si, c):
    """Escritorio del capitan junto al muro de babor, de cara a estribor: tablero de bambu oscuro con canto de acero,
    dos cajoneras, tres pantallas y su silla de capitan."""
    w, d = 2.6, 1.0
    mb.caja((c.x - d / 2, c.y - w / 2, c.z + 0.72), (c.x + d / 2, c.y + w / 2, c.z + 0.78), 0)
    mt.caja((c.x + d / 2, c.y - w / 2, c.z + 0.72), (c.x + d / 2 + 0.02, c.y + w / 2, c.z + 0.78), 0)
    for s in (-1, 1):
        ca.caja((c.x - d / 2 + 0.05, c.y + s * (w / 2 - 0.25) - 0.22, c.z), (c.x + d / 2 - 0.05, c.y + s * (w / 2 - 0.25) + 0.22, c.z + 0.72), 0)
        for k in range(3):
            mt.caja((c.x + d / 2 - 0.05, c.y + s * (w / 2 - 0.25) - 0.08, c.z + 0.18 + k * 0.2), (c.x + d / 2 - 0.03, c.y + s * (w / 2 - 0.25) + 0.08, c.z + 0.2 + k * 0.2), 0)
    for k, (dy, giro) in enumerate(((-0.85, 0.35), (0.0, 0.0), (0.85, -0.35))):
        right = Vector((math.sin(giro), -math.cos(giro), 0)) * -1
        pa.monitor((c.x - 0.3 - abs(giro) * 0.25 * 0 , c.y + dy, c.z + 1.15), Vector((-math.sin(giro), math.cos(giro), 0)), (0, 0, 1), 0.75, 0.43)
    si.silla(Vector((c.x + 1.0, c.y, c.z)), -math.pi / 2, 1.0, capitan=True)


def sofa(cu, mt, c):
    """Sofa de cuero contra el muro de estribor, de cara a babor."""
    L = 2.4
    for k in range(3):
        y = c.y - L / 2 + L * (k + 0.5) / 3
        cojin(cu, (c.x - 0.05, y, c.z + 0.38), (0.7, L / 3 - 0.02, 0.16), None, 0.05, 0.03)
        cojin(cu, (c.x + 0.3, y, c.z + 0.72), (0.18, L / 3 - 0.02, 0.6), None, 0.06, 0.0)
    for s in (-1, 1):
        cojin(cu, (c.x, c.y + s * (L / 2 + 0.1), c.z + 0.45), (0.85, 0.18, 0.5), None, 0.06, 0.0)
    cu.caja((c.x - 0.4, c.y - L / 2, c.z + 0.08), (c.x + 0.4, c.y + L / 2, c.z + 0.3), 0)
    for s in (-1, 1):
        for sy in (-1, 1):
            mt.cilindro((c.x + s * 0.35, c.y + sy * (L / 2 - 0.05), c.z), (c.x + s * 0.35, c.y + sy * (L / 2 - 0.05), c.z + 0.08), 0.03, 8)


# --- 4. escena, choques y vistas ------------------------------------------------------------------------------
def a_coleccion():
    cp = bpy.data.collections["puente"]
    for ob in list(scene.collection.objects):
        cp.objects.link(ob)
        scene.collection.objects.unlink(ob)
    ch = bpy.data.objects["choques"].data
    bm = bmesh.new()
    bm.from_mesh(ch)
    for x0, y0, z0, x1, y1, z1 in SOLIDOS:
        r = bmesh.ops.create_cube(bm, size=1.0)
        for v in r["verts"]:
            v.co = Vector(((x0 + x1) * 0.5 + v.co.x * (x1 - x0), (y0 + y1) * 0.5 + v.co.y * (y1 - y0), (z0 + z1) * 0.5 + v.co.z * (z1 - z0)))
    bm.to_mesh(ch)
    bm.free()
    for nombre, p in (("oficina", (0.0, -504.4, OF_Z)), ("oficina_capitan", (0.0, -508.2, OF_Z))):
        e = bpy.data.objects.new("sitio_" + nombre, None)
        e.location = p
        bpy.data.collections["sitios"].objects.link(e)


def quitar_pasarela():
    """Quita la escalera y la pasarela de construir_puente.py que subian de la zona de popa a la corona por detras de la
    silla del capitan (ahora se sube a la oficina y de ella se baja a la isla), con sus cajas de choque."""
    for nombre in ("puente_escalera", "puente_escalera_aviso", "puente_escalera_luz", "puente_escalera_zancas",
                   "puente_pasarela_barandilla"):
        ob = bpy.data.objects.get(nombre)
        if ob:
            bpy.data.objects.remove(ob)
    me = bpy.data.objects["choques"].data
    bm = bmesh.new()
    bm.from_mesh(me)
    wh = G["WALK_HALF"]
    vistos, borrar = set(), []
    for v in bm.verts:
        if v in vistos:
            continue
        isla, pila = [], [v]
        while pila:
            a = pila.pop()
            if a in vistos:
                continue
            vistos.add(a)
            isla.append(a)
            pila += [e.other_vert(a) for e in a.link_edges]
        xs = [p.co.x for p in isla]
        ys = [p.co.y for p in isla]
        x0, x1 = min(xs), max(xs)
        enx = (abs(x0 + wh) < 0.01 and abs(x1 - wh) < 0.01) or any(abs(abs(x0) - wh) < 0.01 and abs(abs(x1) - wh - 0.12) < 0.01 for _ in (0,)) \
            or (abs(abs(x1) - wh) < 0.01 and abs(abs(x0) - wh - 0.12) < 0.01)
        if enx and min(ys) > G["WALK_END"] - 0.3 and max(ys) < G["STAIR_Z0"] + 0.3:
            borrar += isla
    bmesh.ops.delete(bm, geom=borrar, context="VERTS")
    bm.to_mesh(me)
    bm.free()
    print("pasarela: cajas de choque quitadas", len(borrar) // 8)


def gpu():
    try:
        p = bpy.context.preferences.addons["cycles"].preferences
        for tipo in ("HIP", "OPTIX", "CUDA"):
            try:
                p.compute_device_type = tipo
            except TypeError:
                continue
            p.get_devices()
            if any(d.type == tipo for d in p.devices):
                for d in p.devices:
                    d.use = d.type == tipo
                scene.cycles.device = "GPU"
                print("DISPOSITIVO:", tipo)
                return
    except Exception as e:
        print("sin GPU:", e)


def vistas(carpeta, solo=None):
    os.makedirs(carpeta, exist_ok=True)
    world = bpy.data.worlds.new("espacio")
    world.use_nodes = True
    bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs["Color"].default_value = (0.004, 0.006, 0.012, 1.0)
    scene.world = world
    scene.render.engine = "CYCLES"
    gpu()
    scene.cycles.samples = 48 if RAPIDO else 96
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    scene.render.resolution_x, scene.render.resolution_y = (960, 540) if RAPIDO else (1280, 720)
    luces = []
    for x, y, z, e, col in [(-12, -526, 9.5, 900, (0.6, 0.8, 1.0)), (12, -526, 9.5, 900, (0.6, 0.8, 1.0)), (0, -535, 6, 700, (0.5, 0.75, 1.0)),
                            (0, -516, 7.5, 250, (1.0, 0.7, 0.4)), (-15, -504, 4.5, 350, (1.0, 0.6, 0.3)), (15, -504, 4.5, 350, (1.0, 0.6, 0.3)),
                            (0, -500.5, OF_Z + 2.8, 120, (1.0, 0.75, 0.5)), (0, -504.4, OF_Z + 2.8, 120, (1.0, 0.75, 0.5)),
                            (0, -508.2, OF_Z + 3.0, 90, (0.7, 0.85, 1.0))]:
        ld = bpy.data.lights.new("v", "POINT")
        ld.energy, ld.color, ld.shadow_soft_size = e, col, 0.08
        ob = bpy.data.objects.new("vista_luz", ld)
        ob.location = (x, y, z)
        scene.collection.objects.link(ob)
        luces.append(ob)
    cam_d = bpy.data.cameras.new("cam")
    cam_d.lens = 18
    cam_d.clip_start = 0.05
    cam = bpy.data.objects.new("vista_camara", cam_d)
    scene.collection.objects.link(cam)
    scene.camera = cam
    tomas = {
        "general": ((0.0, -536.0, 4.0), (0.0, -505.0, 5.0)),
        "isla_oficina": ((7.0, -523.0, 5.0), (0.0, -508.0, 6.5)),
        "silla": ((0.0, CHAIR_Z - 1.5, CAP_TOP + 1.7), (0.0, -505.0, 7.5)),
        "capitan": ((6.0, -507.0, OF_Z + 1.8), (-4.0, -508.8, OF_Z + 0.9)),
        "mesa": ((1.8, -510.0, OF_Z + 2.0), (0.0, -508.2, OF_Z + 1.3)),
        "subcapitanes": ((0.0, -506.0, OF_Z + 1.7), (0.0, -501.0, OF_Z + 1.0)),
        "terminales": ((-11.5, -502.0, OF_Z + 1.7), (6.0, -499.5, OF_Z + 1.0)),
        "popa": ((-20.0, -508.0, 1.7), (14.0, -500.0, 3.5)),
        "arcos": ((9.0, -516.0, 2.6), (0.0, -507.0, 4.4)),
    "camino": ((6.0, -527.5, 4.5), (3.0, -517.0, 0.5)),
    "porticos": ((-6.0, -503.0, 1.7), (4.0, -510.0, 3.6)),
    "fachada": ((4.0, -521.0, 6.0), (2.0, -506.0, 6.5)),
    "lateral": ((-12.0, -520.0, 5.0), (-27.0, -505.0, 6.0)),
    "ventanal_estribor": ((14.0, -504.0, 5.5), (27.0, -516.0, 5.5)),
    "ventanal_frente": ((-16.0, -507.0, 5.0), (-27.0, -507.0, 6.0)),
    "ventanal_cerca": ((-23.5, -512.0, 4.6), (-27.0, -505.0, 6.0)),
    "ventanal_alto": ((-10.0, -514.0, 9.5), (-27.0, -508.0, 4.5)),
    "ventanal_proa": ((-20.0, -500.0, 5.0), (-26.0, -522.0, 5.0)),
    "costado": ((-14.0, -504.0, 5.5), (-27.0, -518.0, 5.5)),
    "envolvente": ((-4.0, -522.0, 4.5), (-38.0, -510.0, 5.0)),
    "planta": ((0.0, -516.0, 60.0), (0.0, -515.0, 0.0)),
    "envolvente_e": ((4.0, -522.0, 4.5), (30.0, -512.0, 4.0)),
    "ala": ((-17.0, -523.0, 5.0), (-32.0, -513.0, 3.0)),
    "planta_ala": ((-25.0, -514.0, 60.0), (-25.0, -513.0, 0.0)),
    "foso": ((-15.5, -521.0, 4.3), (-21.0, -513.0, 1.8)),
    "esquina_ala": ((-12.0, -514.0, 5.0), (-24.0, -508.0, 1.5)),
    "traseras": ((-8.4, -528.6, 1.95), (-9.4, -526.0, 1.55)),
    "traseras_2": ((-7.0, -530.0, 2.6), (-10.5, -524.0, 1.8)),
    "foso_2": ((-26.0, -515.5, 4.3), (-17.0, -511.0, 1.8)),
    "pasarela": ((-15.0, -521.5, 7.5), (-21.0, -517.0, 2.6)),
    "pasarela_2": ((-23.0, -507.5, 7.0), (-18.1, -512.0, 2.6)),
    "desde_ala": ((-31.0, -512.0, 4.6), (-10.0, -525.0, 2.5)),
    "tras_silla": ((3.0, -519.5, 5.0), (0.0, -509.0, 5.0)),
    "portal": ((6.5, -515.5, 3.6), (5.0, -509.6, 3.0)),
    "desde_oficina": ((0.0, -507.2, OF_Z + 1.7), (0.0, -530.0, 2.0)),
    }
    for nombre, (eye, at) in tomas.items():
        if solo and nombre not in solo:
            continue
        cam.location = eye
        cam.rotation_euler = (Vector(at) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
        # planta: sin techo (lo que pasa de 9 m de alto), para ver la forma del cristal y la sala
        cam_d.clip_start, cam_d.clip_end = 0.05, 1000.0
        for ob in scene.objects:
            ob.hide_render = False
        cam_d.type, cam_d.ortho_scale = ("ORTHO", 90.0 if nombre == "planta" else 22.0) if nombre.startswith("planta") else ("PERSP", cam_d.ortho_scale)
        if nombre.startswith("planta"):
            cam.rotation_euler = (0, 0, 0)
            cam_d.clip_start, cam_d.clip_end = 50.0, 200.0
            for ob in scene.objects:
                if ob.type == "MESH" and ob.bound_box and (ob.matrix_world @ Vector(ob.bound_box[0])).z > 8.5:
                    ob.hide_render = True
        scene.render.filepath = os.path.join(carpeta, nombre + ".png")
        bpy.ops.render.render(write_still=True)
    for ob in scene.objects:
        ob.hide_render = False
    for ob in luces + [cam]:
        bpy.data.objects.remove(ob)
    scene.camera = None


oscurecer()
_D = os.path.join(AQUI, "detalles.py")
exec(compile(open(_D, encoding="utf-8").read(), _D, "exec"))
oficina()
detalles()
quitar_pasarela()
a_coleccion()
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(AQUI, "puente_oscuro.blend"))
if "--sin-vistas" not in ARGV:
    solo = [a[6:] for a in ARGV if a.startswith("--toma")] or None
    solo = solo and sum((s.lstrip("=").split(",") for s in solo), [])
    vistas(os.path.join(AQUI, "vistas"), solo)
print("LISTO")
