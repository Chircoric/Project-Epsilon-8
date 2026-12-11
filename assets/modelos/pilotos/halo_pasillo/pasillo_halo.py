# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# PILOTO de modelado "de consola" (Xbox 360 / One): un modulo de pasillo de 2 m hecho con el metodo de los juegos de
# esa epoca, en un archivo APARTE (no toca el pasillo aprobado ni el juego):
#
#   1. Se modela una malla ALTA (paneles con juntas, bandejas, tornillos, rejillas, estrias, biseles finos).
#   2. Se modela la malla BAJA (la silueta, con pocos triangulos y biseles gruesos con normales ponderadas).
#   3. Se hornean de alta a baja un mapa de normales, la oclusion ambiental, el color y la rugosidad/metal
#      (con desgaste de pintura en los cantos, medido con el nodo Bevel), en UN atlas de 2048 x 2048.
#   4. Se empaqueta color / normal / ORM (oclusion, rugosidad, metal), como el resto de texturas del juego.
#   5. Se anaden decales (rotulos dibujados aqui con una fuente de puntos propia) y luces emisivas, aparte.
#   6. Se exporta glTF y se renderizan vistas de la baja y de la alta para compararlas.
#
# Se ejecuta SIN abrir Blender (no toca la escena que tengas abierta):
#   blender.exe -b --python pasillo_halo.py -- [--rapido] [--cpu]
#
# Ejes: X a lo ancho, Y a lo largo (modulo de Y = 0 a Y = 2), Z arriba con el suelo en 0. Metros.
import math
import os
import random
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(AQUI, "..", "..", "pasillo")))
import pasillo_lib as L  # noqa: E402  (redondea, chapa, caja, tubo, anillo, perno, objeto)

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
RAPIDO = "--rapido" in ARGS
SIN_GPU = "--cpu" in ARGS

RES = 1024 if RAPIDO else 2048        # lado del atlas
MUESTRAS_AO = 12 if RAPIDO else 48
MUESTRAS_RENDER = 24 if RAPIDO else 128
SALIDA = AQUI
TEXTURAS = os.path.join(AQUI, "texturas")
os.makedirs(TEXTURAS, exist_ok=True)

W = 1.5           # semianchura (cara de dentro de la pared)
H = 3.1           # altura del techo
PASO = 2.0        # largo del modulo
MARCO = 0.4       # fondo de la cuaderna (arco)
REL = 0.025       # cuanto sobresale el relieve de paneles: la malla baja se pone a esa altura
REL_SUELO = 0.014


# --- utilidades ---------------------------------------------------------------------------------------------------
def cx(bm, x0, x1, y0, y1, z0, z1, mi=0, s=1):
    """Caja con x dado para el lado s (+1 estribor, -1 babor)."""
    a, b = x0 * s, x1 * s
    L.caja(bm, (min(a, b), y0, z0), (max(a, b), y1, z1), mi)


def borra_todo():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def activar_gpu():
    if SIN_GPU:
        return None
    try:
        p = bpy.context.preferences.addons["cycles"].preferences
        for tipo in ("HIP", "OPTIX", "CUDA"):
            try:
                p.compute_device_type = tipo
                p.get_devices()
                devs = [d for d in p.devices if d.type == tipo]
                if devs:
                    for d in p.devices:
                        d.use = d.type == tipo
                    bpy.context.scene.cycles.device = "GPU"
                    return tipo
            except Exception:
                continue
    except Exception:
        pass
    return None


# --- materiales de la malla ALTA (solo para hornear: pintura con desgaste en los cantos) ----------------------------
def mat_alta(nombre, pintura, metal_desnudo, rug_pintura=0.55, rug_canto=0.3, suciedad=0.35):
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    nt = m.node_tree
    N, K = nt.nodes, nt.links
    b = next(n for n in N if n.type == "BSDF_PRINCIPLED")
    # mascara de cantos: el nodo Bevel inclina la normal en las aristas; cuanto menos se parece a la normal real, mas canto.
    bev = N.new("ShaderNodeBevel")
    bev.samples = 8
    bev.inputs["Radius"].default_value = 0.010
    geo = N.new("ShaderNodeNewGeometry")
    dot = N.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    K.new(bev.outputs["Normal"], dot.inputs[0])
    K.new(geo.outputs["Normal"], dot.inputs[1])
    canto = N.new("ShaderNodeMapRange")
    canto.inputs["From Min"].default_value = 1.0
    canto.inputs["From Max"].default_value = 0.94
    canto.inputs["To Min"].default_value = 0.0
    canto.inputs["To Max"].default_value = 1.0
    K.new(dot.outputs["Value"], canto.inputs["Value"])
    # suciedad: ruido de dos escalas que oscurece la pintura y sube la rugosidad
    tc = N.new("ShaderNodeTexCoord")
    ru = N.new("ShaderNodeTexNoise")
    ru.inputs["Scale"].default_value = 7.0
    ru.inputs["Detail"].default_value = 9.0
    K.new(tc.outputs["Object"], ru.inputs["Vector"])
    sucio = N.new("ShaderNodeMapRange")
    sucio.inputs["From Min"].default_value = 0.35
    sucio.inputs["From Max"].default_value = 0.75
    K.new(ru.outputs["Fac"], sucio.inputs["Value"])
    # color: pintura -> pintura sucia -> metal pelado en los cantos
    mez1 = N.new("ShaderNodeMix")
    mez1.data_type = "RGBA"
    mez1.inputs["A"].default_value = (*pintura, 1.0)
    mez1.inputs["B"].default_value = (pintura[0] * 0.42, pintura[1] * 0.42, pintura[2] * 0.42, 1.0)
    esc = N.new("ShaderNodeMath")
    esc.operation = "MULTIPLY"
    esc.inputs[1].default_value = suciedad
    K.new(sucio.outputs["Result"], esc.inputs[0])
    K.new(esc.outputs["Value"], mez1.inputs["Factor"])
    mez2 = N.new("ShaderNodeMix")
    mez2.data_type = "RGBA"
    mez2.inputs["B"].default_value = (*metal_desnudo, 1.0)
    K.new(mez1.outputs["Result"], mez2.inputs["A"])
    K.new(canto.outputs["Result"], mez2.inputs["Factor"])
    K.new(mez2.outputs["Result"], b.inputs["Base Color"])
    K.new(canto.outputs["Result"], b.inputs["Metallic"])
    # rugosidad: pintura (con el ruido) -> mas lisa en el canto pelado
    r1 = N.new("ShaderNodeMath")
    r1.operation = "MULTIPLY_ADD"
    r1.inputs[1].default_value = rug_canto - rug_pintura
    r1.inputs[2].default_value = rug_pintura
    K.new(canto.outputs["Result"], r1.inputs[0])
    r2 = N.new("ShaderNodeMath")
    r2.operation = "MULTIPLY_ADD"
    r2.inputs[1].default_value = 0.3
    r2.inputs[2].default_value = -0.15
    K.new(ru.outputs["Fac"], r2.inputs[0])
    r3 = N.new("ShaderNodeMath")
    r3.operation = "ADD"
    K.new(r1.outputs["Value"], r3.inputs[0])
    K.new(r2.outputs["Value"], r3.inputs[1])
    K.new(r3.outputs["Value"], b.inputs["Roughness"])
    return m


def materiales_alta():
    return [
        mat_alta("alta_casco", (0.62, 0.65, 0.68), (0.55, 0.56, 0.58)),         # 0 pintura gris azulada clara
        mat_alta("alta_oscuro", (0.10, 0.11, 0.12), (0.45, 0.46, 0.48), 0.5),   # 1 metal oscuro
        mat_alta("alta_acento", (0.85, 0.38, 0.08), (0.5, 0.5, 0.5), 0.5),      # 2 naranja de aviso
        mat_alta("alta_tubo_rojo", (0.42, 0.12, 0.07), (0.5, 0.45, 0.4), 0.5, 0.35, 0.5),   # 3 tubo oxido
        mat_alta("alta_tubo_blanco", (0.78, 0.78, 0.76), (0.55, 0.55, 0.55), 0.45, 0.3, 0.45),  # 4 tubo blanco
    ]


# --- geometria: las mismas funciones hacen la ALTA (alto=True) y la BAJA (alto=False) -----------------------------------
def f_marco(bm, alto):
    """La cuaderna: un arco con perfil escalonado, de suelo a suelo por el techo."""
    n = 12 if alto else 3
    linea = L.redondea([(W, 0.0), (W, H), (-W, H), (-W, 0.0)], 0.6, n)
    L.chapa(bm, linea, 0.28, 0.0, MARCO, 0)
    L.chapa(bm, L.desplaza(linea, 0.28), 0.05, 0.0, MARCO * 0.5, 1)         # labio interior oscuro
    if alto:
        L.chapa(bm, L.desplaza(linea, 0.06), 0.035, MARCO, MARCO + 0.008, 2)  # franja naranja en la cara de atras
        med = L.desplaza(linea, 0.14)
        for i in range(0, len(med), 2):
            x, z = med[i]
            if z < 0.15:
                continue
            L.perno(bm, (x, 0.0, z), (0, -1, 0), 0.016, 0.010)
            L.perno(bm, (x, MARCO, z), (0, 1, 0), 0.016, 0.010)


def f_pared(bm, alto, s):
    cara = W if alto else W - REL
    cx(bm, cara, W + 0.25, MARCO, PASO, 0.0, H + 0.2, 0, s)                 # losa
    cx(bm, W - 0.06, W, MARCO, PASO, 0.0, 0.18, 1, s)                        # zocalo (igual en alta y baja)
    if not alto:
        return
    rnd = random.Random(11 if s > 0 else 23)
    ny, nz = 3, 5
    py = (PASO - MARCO) / ny
    z0 = 0.2
    pz = (H - 0.12 - z0) / nz
    g = 0.005
    for iy in range(ny):
        for iz in range(nz):
            ya, yb = MARCO + iy * py, MARCO + (iy + 1) * py
            za, zb = z0 + iz * pz, z0 + (iz + 1) * pz
            d = rnd.uniform(0.004, 0.014)
            mi = 2 if rnd.random() < 0.08 else (1 if rnd.random() < 0.15 else 0)
            cx(bm, W - d, W, ya + g, yb - g, za + g, zb - g, mi, s)                       # panel
            cx(bm, W - d - 0.007, W - d, ya + 0.045, yb - 0.045, za + 0.045, zb - 0.045, mi, s)  # bandeja
            for yy, zz in ((ya + 0.03, za + 0.03), (yb - 0.03, za + 0.03), (ya + 0.03, zb - 0.03), (yb - 0.03, zb - 0.03)):
                L.perno(bm, (s * (W - d), yy, zz), (-s, 0, 0), 0.011, 0.007)
            if rnd.random() < 0.18:                                                         # rejilla de ventilacion
                for k in range(5):
                    cx(bm, W - d - 0.018, W - d - 0.007, ya + 0.1, yb - 0.1, za + 0.09 + k * 0.07, za + 0.115 + k * 0.07, 1, s)


def f_techo(bm, alto):
    cara = H if alto else H - REL
    L.caja(bm, (-W - 0.25, MARCO, cara), (W + 0.25, PASO, H + 0.2), 0)
    if not alto:
        return
    rnd = random.Random(5)
    nx, ny = 5, 3
    px = 2 * W / nx
    py = (PASO - MARCO) / ny
    g = 0.005
    for ix in range(nx):
        for iy in range(ny):
            xa, xb = -W + ix * px, -W + (ix + 1) * px
            ya, yb = MARCO + iy * py, MARCO + (iy + 1) * py
            d = rnd.uniform(0.004, 0.012)
            L.caja(bm, (xa + g, ya + g, H - d), (xb - g, yb - g, H), 0)
            L.caja(bm, (xa + 0.045, ya + 0.045, H - d - 0.007), (xb - 0.045, yb - 0.045, H - d), 0)
            for xx, yy in ((xa + 0.03, ya + 0.03), (xb - 0.03, ya + 0.03), (xa + 0.03, yb - 0.03), (xb - 0.03, yb - 0.03)):
                L.perno(bm, (xx, yy, H - d), (0, 0, -1), 0.011, 0.007)


def f_tubos(bm, alto):
    """Tuberias y bandeja de cables del techo, con abrazaderas: el 'desorden' que da densidad."""
    cara = H if alto else H - REL
    seg = 20 if alto else 8
    for x, z, r, mi in ((-0.95, H - 0.16, 0.085, 3), (-0.72, H - 0.12, 0.05, 4), (0.85, H - 0.18, 0.07, 4), (1.05, H - 0.10, 0.045, 3)):
        L.tubo(bm, (x, 0.0, z), (x, PASO, z), r, seg, mi)
        for y in (0.8, 1.6):
            L.anillo(bm, (x, y, z), (0, 1, 0), r + 0.001, r + 0.014, 0.05, 20 if alto else 8, 1)
            L.caja(bm, (x - 0.02, y - 0.03, z), (x + 0.02, y + 0.03, cara + 0.01), 1)
            if alto:
                L.perno(bm, (x + r + 0.014, y, z), (1, 0, 0), 0.012, 0.008)
                L.perno(bm, (x - r - 0.014, y, z), (-1, 0, 0), 0.012, 0.008)
    xt0, xt1, zt = 0.15, 0.55, H - 0.14
    L.caja(bm, (xt0, 0.0, zt), (xt1, PASO, zt + 0.015), 1)
    L.caja(bm, (xt0, 0.0, zt), (xt0 + 0.015, PASO, zt + 0.07), 1)
    L.caja(bm, (xt1 - 0.015, 0.0, zt), (xt1, PASO, zt + 0.07), 1)
    for y in (0.8, 1.6):
        L.caja(bm, (xt0 + 0.005, y, zt), (xt0 + 0.02, y + 0.03, cara + 0.01), 1)
        L.caja(bm, (xt1 - 0.02, y, zt), (xt1 - 0.005, y + 0.03, cara + 0.01), 1)
    for x in (0.25, 0.35, 0.45):
        L.tubo(bm, (x, 0.0, zt + 0.03), (x, PASO, zt + 0.03), 0.012, 10 if alto else 6, 1)
    if alto:
        for k in range(20):
            L.caja(bm, (xt0, k * 0.1, zt - 0.012), (xt1, k * 0.1 + 0.02, zt), 1)


def f_suelo(bm, alto):
    L.caja(bm, (-W - 0.25, 0.0, -0.3), (W + 0.25, PASO, 0.0 if alto else REL_SUELO), 1)
    if not alto:
        return
    for iy in range(4):
        ya, yb = iy * 0.5, iy * 0.5 + 0.5
        mi = 0 if iy % 2 else 1
        L.caja(bm, (-0.75 + 0.005, ya + 0.005, 0.0), (0.75 - 0.005, yb - 0.005, 0.006), mi)
        L.caja(bm, (-0.75 + 0.05, ya + 0.04, 0.006), (0.75 - 0.05, yb - 0.04, 0.012), mi)
        for xx in (-0.7, 0.7):
            for yy in (ya + 0.025, yb - 0.025):
                L.perno(bm, (xx, yy, 0.006), (0, 0, 1), 0.011, 0.007)
    for s in (1, -1):
        for k in range(int(PASO / 0.05)):
            cx(bm, 0.80, 1.30, k * 0.05 + 0.005, k * 0.05 + 0.035, 0.0, 0.012, 1, s)


def f_lampara(bm, alto, s):
    cx(bm, W - 0.15, W - 0.02, 1.0, 1.4, 2.55, 2.75, 1, s)
    if alto:
        for yy, zz in ((1.03, 2.58), (1.37, 2.58), (1.03, 2.72), (1.37, 2.72)):
            L.perno(bm, (s * (W - 0.15), yy, zz), (-s, 0, 0), 0.009, 0.006)


def modelo(alto, coll, mats, pref):
    objs = []

    def nuevo(nombre, rellena, bisel, seg, *a):
        bm = bmesh.new()
        rellena(bm, alto, *a)
        objs.append(L.objeto(f"{pref}_{nombre}", bm, mats, coll, bisel, seg))

    b = 0.006 if alto else 0.02       # biseles: finos y muchos en la alta; gordos y pocos en la baja
    sg = 2 if alto else 2
    nuevo("marco", f_marco, b, sg)
    nuevo("pared_e", f_pared, b, sg, 1)
    nuevo("pared_b", f_pared, b, sg, -1)
    nuevo("techo", f_techo, b, sg)
    nuevo("tubos", f_tubos, b * 0.6, sg)
    nuevo("suelo", f_suelo, b, sg)
    nuevo("lampara_e", f_lampara, b, sg, 1)
    nuevo("lampara_b", f_lampara, b, sg, -1)
    return objs


# --- luces emisivas y decales (sin hornear: van aparte) ----------------------------------------------------------------
def mat_emisivo(nombre, color, fuerza):
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1.0)
    b.inputs["Emission Color"].default_value = (*color, 1.0)
    b.inputs["Emission Strength"].default_value = fuerza
    return m


def luces_emisivas(coll):
    bm = bmesh.new()
    for s in (1, -1):
        cx(bm, W - 0.156, W - 0.149, 1.05, 1.35, 2.60, 2.70, 0, s)           # tira de la lampara
        cx(bm, 1.30, 1.38, 0.0, PASO, REL_SUELO + 0.002, REL_SUELO + 0.005, 0, s)  # guia luminosa del suelo
    L.caja(bm, (-0.25, 1.1, H - REL - 0.006), (0.25, 1.9, H - REL), 0)       # panel difusor del techo
    return L.objeto("pasillo_halo_luces", bm, mat_emisivo("halo_luz", (0.80, 0.90, 1.0), 9.0), coll, 0.0, 1, False)


FUENTE = {
    "A": ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    "C": ["01110", "10001", "10000", "10000", "10000", "10001", "01110"],
    "D": ["11110", "10001", "10001", "10001", "10001", "10001", "11110"],
    "E": ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    "G": ["01110", "10001", "10000", "10111", "10001", "10001", "01111"],
    "L": ["10000", "10000", "10000", "10000", "10000", "10000", "11111"],
    "N": ["10001", "11001", "10101", "10011", "10001", "10001", "10001"],
    "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    "V": ["10001", "10001", "10001", "10001", "10001", "01010", "00100"],
    "9": ["01110", "10001", "10001", "01111", "00001", "10001", "01110"],
    "-": ["00000", "00000", "00000", "11111", "00000", "00000", "00000"],
    " ": ["00000"] * 7,
}


def texto(A, txt, x0, y0, esc, color):
    """Dibuja txt en el array A (alto, ancho, 4), con la esquina de arriba a la izquierda en (x0, y0) (y desde arriba)."""
    x = x0
    for ch in txt:
        g = FUENTE[ch]
        for r, fila in enumerate(g):
            for c, bit in enumerate(fila):
                if bit == "1":
                    A[y0 + r * esc:y0 + (r + 1) * esc, x + c * esc:x + (c + 1) * esc] = color
        x += 6 * esc


def ancho_texto(txt, esc):
    return len(txt) * 6 * esc - esc


def imagen_decales():
    ancho, alto = 1024, 256
    A = np.zeros((alto, ancho, 4), np.float32)
    # placa "LEVEL C-9" (mitad izquierda): fondo rojo oscuro con borde claro
    A[0:alto, 0:512] = (0.20, 0.06, 0.05, 1.0)
    A[6:10, 6:506] = A[alto - 10:alto - 6, 6:506] = (0.55, 0.50, 0.45, 1.0)
    A[6:alto - 6, 6:10] = A[6:alto - 6, 502:506] = (0.55, 0.50, 0.45, 1.0)
    clara = (0.86, 0.82, 0.78, 1.0)
    texto(A, "LEVEL", (512 - ancho_texto("LEVEL", 6)) // 2, 26, 6, clara)
    texto(A, "C-9", (512 - ancho_texto("C-9", 14)) // 2, 96, 14, clara)
    # etiqueta "DANGER" (mitad derecha): amarillo con franjas diagonales negras abajo
    A[0:alto, 512:1024] = (0.92, 0.66, 0.05, 1.0)
    yy, xx = np.mgrid[0:alto, 0:512]
    franja = (((xx + yy) // 26) % 2 == 0) & (yy > alto - 78)
    A[:, 512:1024][franja] = (0.04, 0.04, 0.04, 1.0)
    A[6:10, 518:1018] = (0.04, 0.04, 0.04, 1.0)
    texto(A, "DANGER", 512 + (512 - ancho_texto("DANGER", 9)) // 2, 50, 9, (0.04, 0.04, 0.04, 1.0))
    A = A[::-1]                       # las imagenes de Blender empiezan por abajo
    img = bpy.data.images.new("halo_decales", ancho, alto, alpha=True)
    img.pixels.foreach_set(A.ravel())
    img.filepath_raw = os.path.join(TEXTURAS, "halo_decales.png")
    img.file_format = "PNG"
    img.save()
    return img


def decales(coll):
    img = imagen_decales()
    m = bpy.data.materials.new("halo_decales")
    m.use_nodes = True
    nt = m.node_tree
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = img
    nt.links.new(t.outputs["Color"], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.55
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")

    def quad(centro_y, centro_z, ancho_y, alto_z, x, u0, u1, s):
        n = Vector((-s, 0, 0))
        pts = [(centro_y - ancho_y / 2, centro_z - alto_z / 2), (centro_y + ancho_y / 2, centro_z - alto_z / 2),
               (centro_y + ancho_y / 2, centro_z + alto_z / 2), (centro_y - ancho_y / 2, centro_z + alto_z / 2)]
        vs = [bm.verts.new((x, y, z)) for y, z in pts]
        if s > 0:
            vs = [vs[1], vs[0], vs[3], vs[2]]
        f = bm.faces.new(vs)
        # estribor se ve de frente mirando a +X, donde la derecha es -Y: el vertice de y menor lleva la u mayor, y como la
        # cara se ha girado (v1, v0, v3, v2), los uv salen sin voltear
        uvs = [(u0, 0.0), (u1, 0.0), (u1, 1.0), (u0, 1.0)]
        for lp, uvp in zip(f.loops, uvs):
            lp[uv].uv = uvp
        return n

    x_pared = W - REL - 0.004
    quad(1.20, 1.62, 0.56, 0.28, x_pared, 0.0, 0.5, 1)          # LEVEL C-9, estribor
    quad(1.15, 1.45, 0.62, 0.31, -x_pared, 0.5, 1.0, -1)        # DANGER, babor
    quad(1.20, 0.55, 0.40, 0.20, -x_pared, 0.5, 1.0, -1)        # otro DANGER, mas abajo
    bm.normal_update()
    me = bpy.data.meshes.new("pasillo_halo_decales")
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new("pasillo_halo_decales", me)
    me.materials.append(m)
    coll.objects.link(ob)
    return ob


# --- horneado --------------------------------------------------------------------------------------------------------
def imagen_vacia(nombre, datos, srgb=False):
    img = bpy.data.images.new(nombre, RES, RES, alpha=False, float_buffer=False, is_data=datos)
    if srgb:
        img.colorspace_settings.name = "sRGB"
    return img


def pixeles(img):
    a = np.empty(len(img.pixels), np.float32)
    img.pixels.foreach_get(a)
    return a.reshape(-1, 4)


def desplegar_uv(ob):
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.003, area_weight=0.0)
    bpy.ops.object.mode_set(mode="OBJECT")


def hornea(tipo, img, nodo, bajo, altos, muestras, **kw):
    nodo.image = img
    nodo.select = True
    nodo.id_data.nodes.active = nodo
    bpy.context.scene.cycles.samples = muestras
    bpy.ops.object.select_all(action="DESELECT")
    for o in altos:
        o.select_set(True)
    bajo.select_set(True)
    bpy.context.view_layer.objects.active = bajo
    bpy.ops.object.bake(type=tipo, use_selected_to_active=True, cage_extrusion=0.04, max_ray_distance=0.10,
                        margin=8, margin_type="EXTEND", **kw)


def metal_a_emision(altos, restaurar):
    """Para hornear el metal (no hay pase propio): cada material alto emite su 'Metallic'."""
    guardado = []
    for m in {mt for o in altos for mt in o.data.materials}:
        nt = m.node_tree
        b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
        sal = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
        if restaurar:
            continue
        e = nt.nodes.new("ShaderNodeEmission")
        if b.inputs["Metallic"].links:
            nt.links.new(b.inputs["Metallic"].links[0].from_socket, e.inputs["Color"])
        else:
            v = b.inputs["Metallic"].default_value
            e.inputs["Color"].default_value = (v, v, v, 1.0)
        guardado.append((nt, sal, b, e))
        nt.links.new(e.outputs["Emission"], sal.inputs["Surface"])
    return guardado


def restaura_metal(guardado):
    for nt, sal, b, e in guardado:
        nt.links.new(b.outputs["BSDF"], sal.inputs["Surface"])
        nt.nodes.remove(e)


def luz_area(nombre, loc, rot, tam, energia, color=(1, 1, 1)):
    d = bpy.data.lights.new(nombre, "AREA")
    d.shape = "RECTANGLE"
    d.size, d.size_y = tam
    d.energy = energia
    d.color = color
    o = bpy.data.objects.new(nombre, d)
    o.location = loc
    o.rotation_euler = rot
    bpy.context.scene.collection.objects.link(o)
    return o


def main():
    borra_todo()
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    gpu = activar_gpu()
    print("DISPOSITIVO:", gpu or "CPU")
    col_alta = L.coleccion("alto")
    col_baja = L.coleccion("bajo")
    altos = modelo(True, col_alta, materiales_alta(), "alto")
    mat_baja = bpy.data.materials.new("halo_baja")
    mat_baja.use_nodes = True
    bajos = modelo(False, col_baja, [mat_baja] * 5, "bajo")

    # la baja se funde en UN objeto, con los modificadores aplicados (biseles y normales)
    for o in bajos:
        bpy.context.view_layer.objects.active = o
        for md in list(o.modifiers):
            bpy.ops.object.modifier_apply(modifier=md.name)
    bpy.ops.object.select_all(action="DESELECT")
    for o in bajos:
        o.select_set(True)
    bpy.context.view_layer.objects.active = bajos[0]
    bpy.ops.object.join()
    bajo = bpy.context.view_layer.objects.active
    bajo.name = "pasillo_halo_bajo"
    bajo.data.name = "pasillo_halo_bajo"
    desplegar_uv(bajo)
    tris = sum(len(p.vertices) - 2 for p in bajo.data.polygons)
    tris_alta = 0
    dg = bpy.context.evaluated_depsgraph_get()
    for o in altos:
        ev = o.evaluated_get(dg)
        me = ev.to_mesh()
        tris_alta += sum(len(p.vertices) - 2 for p in me.polygons)
        ev.to_mesh_clear()
    print(f"TRIANGULOS baja={tris} alta={tris_alta}")

    # nodo de destino del horneado en el material de la baja
    nt = mat_baja.node_tree
    nodo = nt.nodes.new("ShaderNodeTexImage")
    im_nor = imagen_vacia("halo_normal", True)
    im_ao = imagen_vacia("halo_ao", True)
    im_col = imagen_vacia("halo_color", False, srgb=True)
    im_rug = imagen_vacia("halo_rug", True)
    im_met = imagen_vacia("halo_met", True)
    m_pase = 8 if RAPIDO else 32          # el nodo Bevel y el ruido piden muestras, o el color sale granulado
    hornea("NORMAL", im_nor, nodo, bajo, altos, 8 if RAPIDO else 16, normal_space="TANGENT")
    hornea("AO", im_ao, nodo, bajo, altos, MUESTRAS_AO)
    hornea("DIFFUSE", im_col, nodo, bajo, altos, m_pase, pass_filter={"COLOR"})
    hornea("ROUGHNESS", im_rug, nodo, bajo, altos, m_pase)
    g = metal_a_emision(altos, False)
    hornea("EMIT", im_met, nodo, bajo, altos, m_pase)
    restaura_metal(g)

    # empaquetado: color (con la oclusion mezclada al 45 %), normal, ORM = oclusion / rugosidad / metal
    ao, rug, met, col = pixeles(im_ao), pixeles(im_rug), pixeles(im_met), pixeles(im_col)
    f = 0.55 + 0.45 * ao[:, 0:1]
    col[:, 0:3] *= f
    orm = np.ones_like(col)
    orm[:, 0], orm[:, 1], orm[:, 2] = ao[:, 0], rug[:, 0], met[:, 0]
    rutas = {}
    for nombre, datos, datos_img, srgb in (("color", col, None, True), ("orm", orm, None, False), ("normal", None, im_nor, False)):
        img = bpy.data.images.new("halo_pasillo_" + nombre, RES, RES, alpha=False, float_buffer=False, is_data=not srgb)
        if srgb:
            img.colorspace_settings.name = "sRGB"
        if datos is not None:
            img.pixels.foreach_set(datos.ravel())
        else:
            img.pixels.foreach_set(pixeles(datos_img).ravel())
        img.filepath_raw = os.path.join(TEXTURAS, f"halo_pasillo_{nombre}.png")
        img.file_format = "PNG"
        img.save()
        rutas[nombre] = img

    # material final de la baja: color / normal / ORM + la oclusion para el exportador glTF
    nt.nodes.remove(nodo)
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    t_col = nt.nodes.new("ShaderNodeTexImage")
    t_col.image = rutas["color"]
    t_orm = nt.nodes.new("ShaderNodeTexImage")
    t_orm.image = rutas["orm"]
    t_nor = nt.nodes.new("ShaderNodeTexImage")
    t_nor.image = rutas["normal"]
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(t_col.outputs["Color"], b.inputs["Base Color"])
    nt.links.new(t_orm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], b.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], b.inputs["Metallic"])
    nt.links.new(t_nor.outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    grp = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
    grp.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    gn = nt.nodes.new("ShaderNodeGroup")
    gn.node_tree = grp
    nt.links.new(sep.outputs["Red"], gn.inputs["Occlusion"])

    luces = luces_emisivas(col_baja)
    dec = decales(col_baja)

    # exportar glTF (solo el modulo: baja + luces + decales)
    bpy.ops.object.select_all(action="DESELECT")
    for o in (bajo, luces, dec):
        o.select_set(True)
    bpy.context.view_layer.objects.active = bajo
    bpy.ops.export_scene.gltf(filepath=os.path.join(SALIDA, "pasillo_halo_piloto.gltf"), export_format="GLTF_SEPARATE",
                              use_selection=True, export_texture_dir="texturas", export_apply=True)

    # --- escena de vista previa: 3 modulos seguidos, un fondo y luces ------------------------------------------------
    for nombre, coll in (("modulo_alto", col_alta), ("modulo_bajo", col_baja)):
        for i in range(3):
            e = bpy.data.objects.new(f"{nombre}_{i}", None)
            e.instance_type = "COLLECTION"
            e.instance_collection = coll
            e.location = (0, i * PASO, 0)
            sc.collection.objects.link(e)
    for nombre in ("alto", "bajo"):
        sc.view_layers[0].layer_collection.children[nombre].exclude = True
    # el fondo del pasillo: un mamparo liso con una puerta y un piloto
    bm = bmesh.new()
    L.caja(bm, (-W - 0.25, 3 * PASO, -0.3), (W + 0.25, 3 * PASO + 0.3, H + 0.2), 0)
    L.caja(bm, (-0.7, 3 * PASO - 0.04, 0.0), (0.7, 3 * PASO, 2.4), 1)
    L.caja(bm, (-0.7, 3 * PASO - 0.045, 2.45), (0.7, 3 * PASO - 0.04, 2.5), 2)
    mats = materiales_alta()
    ob = L.objeto("fondo", bm, mats[:3], sc.collection, 0.02, 2)
    fm = ob.data.materials
    for m in fm:
        m.node_tree.nodes  # (materiales de la alta: valen tal cual para el fondo)
    for i in range(3):
        y = i * PASO
        luz_area(f"techo_{i}", (0.0, y + 1.5, H - 0.05), (0, 0, 0), (0.5, 0.8), 120, (1.0, 0.97, 0.92))
        luz_area(f"lampara_e_{i}", (W - 0.17, y + 1.2, 2.65), (0, math.radians(90), 0), (0.3, 0.1), 28, (0.8, 0.9, 1.0))
        luz_area(f"lampara_b_{i}", (-W + 0.17, y + 1.2, 2.65), (0, math.radians(-90), 0), (0.3, 0.1), 28, (0.8, 0.9, 1.0))
    wd = bpy.data.worlds.new("mundo")
    wd.use_nodes = True
    wd.node_tree.nodes["Background"].inputs["Color"].default_value = (0.012, 0.014, 0.018, 1.0)
    sc.world = wd
    sc.render.resolution_x, sc.render.resolution_y = (960, 540) if RAPIDO else (1600, 900)
    sc.cycles.samples = MUESTRAS_RENDER
    sc.cycles.use_denoising = True
    sc.view_settings.view_transform = "Filmic" if "Filmic" in [i.identifier for i in bpy.types.ColorManagedViewSettings.bl_rna.properties["view_transform"].enum_items] else "AgX"

    cam = bpy.data.cameras.new("cam")
    cam.lens = 18
    co = bpy.data.objects.new("cam", cam)
    sc.collection.objects.link(co)
    sc.camera = co
    objetivo = bpy.data.objects.new("objetivo", None)
    sc.collection.objects.link(objetivo)
    tr = co.constraints.new("TRACK_TO")
    tr.target = objetivo
    tr.track_axis = "TRACK_NEGATIVE_Z"
    tr.up_axis = "UP_Y"

    def vista(nombre, mostrar, pos, mira):
        for i in range(3):
            bpy.data.objects[f"modulo_alto_{i}"].hide_render = mostrar != "alto"
            bpy.data.objects[f"modulo_bajo_{i}"].hide_render = mostrar != "bajo"
        co.location = pos
        objetivo.location = mira
        sc.render.filepath = os.path.join(SALIDA, nombre + ".png")
        bpy.ops.render.render(write_still=True)

    vista("render_bajo_1", "bajo", (0.1, 0.65, 1.55), (0.0, 6.0, 1.5))
    vista("render_bajo_2", "bajo", (-1.15, 0.7, 1.35), (1.2, 3.3, 1.7))
    vista("render_alto_1", "alto", (0.1, 0.65, 1.55), (0.0, 6.0, 1.5))
    vista("render_alto_2", "alto", (-1.15, 0.7, 1.35), (1.2, 3.3, 1.7))
    bpy.ops.file.make_paths_relative()
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(SALIDA, "pasillo_halo_piloto.blend"))
    print(f"LISTO baja={tris} alta={tris_alta}")


main()
