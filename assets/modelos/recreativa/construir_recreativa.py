# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Zona recreativa de la nave (estilo humano): nave de 72 x 42 m con un jardin y una cascada sintetica en el centro y
# dos huecos de cancha, uno a cada lado. Las canchas son piezas intercambiables y las variantes dicen cual va en cada
# hueco. Se conecta a los pasillos por cuatro bocas con el micromodulo de puerta.
#
#   blender -b --python construir_recreativa.py -- [--rapido] [--sin-vistas] [--toma=a,b]
#
# Escribe recreativa.blend y vistas/*.png. Ejes: X a lo ancho (canchas en +-X), Y de boca a boca, Z arriba; metros.
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector, noise

AQUI = os.path.dirname(os.path.abspath(__file__))
ARGV = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
RAPIDO = "--rapido" in ARGV
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

# la clase Malla y sus ayudas salen del guion del puente (solo ese trozo del texto)
_src = open(os.path.join(AQUI, "..", "puente", "construir_puente.py"), encoding="utf-8").read()
exec(compile(_src[_src.index("def link("):_src.index("def circulo(")], "puente_malla", "exec"))
exec(compile(open(os.path.join(AQUI, "plantas.py"), encoding="utf-8").read(), "plantas.py", "exec"))
_malla_barrido = Malla.barrido
R = random.Random(2026)

HX, HY = 48.0, 27.0            # media planta
CX = 27.0                      # centro de cada hueco de cancha (20 x 38 m), rodeado de jardin
SLOT_X, SLOT_Y = 10.0, 19.0    # su media planta
ANILLO = (14.4, 42.9, 21.6)    # paseo alrededor de cada cancha: x de dentro, x de fuera (gradas), y
ESTANQUE = (6.0, 9.5)          # semiejes del estanque
PASEO = (9.4, 13.4)            # borde de fuera del paseo
AGUA_Z = -0.12
BOCA_W, BOCA_H = 2.15, 3.5     # hueco de las bocas (la seccion del pasillo es de 3,9 x 3,45)
VARIANTES = {"A": ("futbol", "baloncesto"), "B": ("tenis", "voley"), "C": ("piscina", "gimnasio"), "D": ("multi", "multi")}


def circulo(r, n=10):
    return [(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def techo_z(x):
    return 8.5 + 5.0 * (1 - (x / HX) ** 2)


# === colecciones ===============================================================================================
COLS = {}


def a_col(nombre):
    """Desde aqui, lo que se cree va a esta coleccion."""
    if nombre not in COLS:
        COLS[nombre] = bpy.data.collections.new(nombre)
        scene.collection.children.link(COLS[nombre])
    return COLS[nombre]


class en:
    """with en("coleccion"): mete en ella los objetos que se creen dentro."""

    def __init__(self, nombre):
        self.col = a_col(nombre)

    def __enter__(self):
        self.antes = set(scene.collection.objects)

    def __exit__(self, *e):
        for ob in set(scene.collection.objects) - self.antes:
            scene.collection.objects.unlink(ob)
            self.col.objects.link(ob)


SOLIDOS = []


def solido(lo, hi, col="sala"):
    SOLIDOS.append((col, lo, hi))


# === materiales ================================================================================================
def mat(nombre, rgb, rough=0.5, metal=0.0, emit=0.0, alfa=1.0):
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    b = bsdf(m)
    b.inputs["Base Color"].default_value = (*rgb, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["Alpha"].default_value = alfa
    if emit:
        b.inputs["Emission Color"].default_value = (*rgb, 1)
        b.inputs["Emission Strength"].default_value = emit
    return m


def bsdf(m):
    return next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")


class N:
    """Atajos para montar nodos en un material."""

    def __init__(self, m):
        self.t = m.node_tree
        self.b = bsdf(m)

    def nodo(self, tipo, **k):
        n = self.t.nodes.new(tipo)
        for a, v in k.items():
            setattr(n, a, v)
        return n

    def une(self, a, b):
        self.t.links.new(a, b)

    def coord(self, sal="Object", escala=(1, 1, 1)):
        c = self.nodo("ShaderNodeTexCoord")
        mp = self.nodo("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = escala
        self.une(c.outputs[sal], mp.inputs["Vector"])
        return mp.outputs["Vector"]

    def ruido(self, escala, vec=None, det=6.0):
        n = self.nodo("ShaderNodeTexNoise")
        n.inputs["Scale"].default_value = escala
        n.inputs["Detail"].default_value = det
        if vec:
            self.une(vec, n.inputs["Vector"])
        return n.outputs["Fac"]

    def tiempo(self):
        """Segundos desde el fotograma 1 (driver frame / fps): mueve el agua en la animacion."""
        v = self.nodo("ShaderNodeValue")
        d = v.outputs[0].driver_add("default_value").driver
        d.type = "SCRIPTED"
        d.expression = "(frame - 1) / 24"
        return v.outputs[0]

    def ruido4(self, escala, vec, w, det=5.0, rugosidad=0.5):
        n = self.nodo("ShaderNodeTexNoise", noise_dimensions="4D")
        n.inputs["Scale"].default_value = escala
        n.inputs["Detail"].default_value = det
        n.inputs["Roughness"].default_value = rugosidad
        self.une(vec, n.inputs["Vector"])
        self.une(w, n.inputs["W"])
        return n.outputs["Fac"]

    def vec(self, op, a, b):
        n = self.nodo("ShaderNodeVectorMath", operation=op)
        for i, v in enumerate((a, b)):
            if isinstance(v, tuple):
                n.inputs[i].default_value = v
            else:
                self.une(v, n.inputs[i])
        return n.outputs["Vector"]

    def xyz(self, x=0.0, y=0.0, z=0.0):
        n = self.nodo("ShaderNodeCombineXYZ")
        for i, v in enumerate((x, y, z)):
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                self.une(v, n.inputs[i])
        return n.outputs["Vector"]

    def rampa(self, fac, *pasos):
        n = self.nodo("ShaderNodeValToRGB")
        e = n.color_ramp.elements
        while len(e) < len(pasos):
            e.new(0.5)
        for el, (p, c) in zip(e, pasos):
            el.position, el.color = p, (*c, 1)
        self.une(fac, n.inputs["Fac"])
        return n.outputs["Color"]

    def mezcla(self, fac, a, b):
        n = self.nodo("ShaderNodeMix", data_type="RGBA")
        for nom, v in (("A", a), ("B", b)):
            s = next(i for i in n.inputs if i.name == nom and i.type == "RGBA")
            if isinstance(v, tuple):
                s.default_value = (*v, 1)
            else:
                self.une(v, s)
        f = next(i for i in n.inputs if i.name == "Factor" and i.type == "VALUE")
        if isinstance(fac, float):
            f.default_value = fac
        else:
            self.une(fac, f)
        return next(o for o in n.outputs if o.type == "RGBA")

    def mates(self, op, a, b=0.0, tope=False):
        n = self.nodo("ShaderNodeMath", operation=op, use_clamp=tope)
        for i, v in enumerate((a, b)):
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                self.une(v, n.inputs[i])
        return n.outputs["Value"]

    def relieve(self, h, fuerza, dist=0.02):
        n = self.nodo("ShaderNodeBump")
        n.inputs["Strength"].default_value = fuerza
        n.inputs["Distance"].default_value = dist
        self.une(h, n.inputs["Height"])
        self.une(n.outputs["Normal"], self.b.inputs["Normal"])

    def nodo_sal(self, color):
        """Color -> numero (su luminancia), para usar una rampa como mascara."""
        n = self.nodo("ShaderNodeRGBToBW")
        self.une(color, n.inputs[0])
        return n.outputs[0]

    def color(self, c):
        self.une(c, self.b.inputs["Base Color"])


COJIN = mat("cojin_carne", (0.62, 0.42, 0.31), 0.62)
COJIN2 = mat("trampilla_terracota", (0.42, 0.17, 0.09), 0.6)
VIVO = mat("vivo_cuero", (0.25, 0.14, 0.09), 0.5)
ESTR = mat("estructura_calida", (0.2, 0.18, 0.165), 0.42, 0.5)
METAL = mat("metal_calido", (0.62, 0.58, 0.52), 0.3, 1.0)
CREMA = mat("techo_plaza", (0.4, 0.32, 0.245), 0.6)
TECHO_COJIN = mat("techo_acolchado", (0.5, 0.39, 0.29), 0.7)
GOMA = mat("goma_calida", (0.05, 0.045, 0.04), 0.85)
NEGRO = mat("negro", (0.012, 0.012, 0.013), 0.8)
LUZ = mat("luz_calida", (1.0, 0.7, 0.42), emit=5.0)
LUZ_SOL = mat("luz_sol", (1.0, 0.86, 0.68), emit=3.5)
LUZ_AGUA = mat("luz_agua", (0.35, 0.85, 1.0), emit=14.0)
BLANCO = mat("linea_blanca", (0.85, 0.85, 0.82), 0.5)
AMAR = mat("linea_amarilla", (0.85, 0.55, 0.05), 0.5)
ROJO = mat("linea_roja", (0.6, 0.06, 0.03), 0.5)
AZUL_L = mat("linea_azul", (0.05, 0.2, 0.6), 0.5)
RED = mat("red_blanca", (0.8, 0.8, 0.77), 0.8)
RED_OSC = mat("red_oscura", (0.06, 0.07, 0.07), 0.8)
VIDRIO = mat("cristal", (0.85, 0.95, 0.95), 0.03, alfa=0.14)
NARANJA = mat("naranja", (0.9, 0.2, 0.02), 0.45)
TELA_R = mat("lona_azul", (0.03, 0.12, 0.28), 0.8)
DATOS = mat("marcador_led", (1.0, 0.35, 0.08), emit=5.0)
TIERRA = mat("tierra_jardin", (0.07, 0.04, 0.022), 0.95)
n_ = N(TIERRA)
n_.color(n_.rampa(n_.ruido(5, n_.coord()), (0.3, (0.025, 0.014, 0.008)), (0.55, (0.075, 0.045, 0.022)), (0.75, (0.045, 0.075, 0.016))))
_vt = n_.nodo("ShaderNodeTexVoronoi")
_vt.inputs["Scale"].default_value = 9.0
n_.une(n_.coord(), _vt.inputs["Vector"])
n_.relieve(n_.mates("ADD", n_.mates("MULTIPLY", _vt.outputs["Distance"], 0.8), n_.mates("ADD", n_.ruido(28, n_.coord()), n_.mates("MULTIPLY", n_.ruido(90, n_.coord(), 3), 0.4))), 1.0, 0.04)


def m_pista(nombre, rgb):
    m = mat(nombre, rgb, 0.55)
    n = N(m)
    f = n.ruido(220, n.coord(), 2)
    n.color(n.mezcla(f, tuple(c * 0.86 for c in rgb), tuple(min(1, c * 1.14) for c in rgb)))
    n.relieve(f, 0.12, 0.003)
    return m


VERDE_P, AZUL_P, TERRA_P, OCRE_P, GRIS_P = (m_pista(*a) for a in (
    ("pista_verde", (0.045, 0.2, 0.1)), ("pista_azul", (0.03, 0.12, 0.3)), ("pista_terracota", (0.42, 0.12, 0.05)),
    ("pista_ocre", (0.55, 0.3, 0.1)), ("pista_gris", (0.16, 0.16, 0.16))))


def m_bambu(nombre, tabla=True, brillo=0.28):
    m = mat(nombre, (0.5, 0.3, 0.12), brillo)
    n = N(m)
    br = n.nodo("ShaderNodeTexBrick", offset=0.37)
    br.inputs["Scale"].default_value = 1.0
    br.inputs["Brick Width"].default_value = 2.2
    br.inputs["Row Height"].default_value = 0.11
    br.inputs["Mortar Size"].default_value = 0.0025 if tabla else 0.0
    br.inputs["Color1"].default_value = (0.47, 0.26, 0.09, 1)
    br.inputs["Color2"].default_value = (0.6, 0.37, 0.15, 1)
    br.inputs["Mortar"].default_value = (0.12, 0.06, 0.02, 1)
    c = n.nodo("ShaderNodeTexCoord")
    mp = n.nodo("ShaderNodeMapping")
    mp.inputs["Rotation"].default_value = (0, 0, math.pi / 2)
    n.une(c.outputs["Object"], mp.inputs["Vector"])
    n.une(mp.outputs["Vector"], br.inputs["Vector"])
    veta = n.ruido(6, n.coord("Object", (14, 0.6, 14)))
    n.color(n.mezcla(n.mates("MULTIPLY", veta, 0.45), br.outputs["Color"], (0.25, 0.12, 0.04)))
    return m


PARQUE = m_bambu("bambu_parque")
BAMBU = m_bambu("bambu_barnizado", False, 0.35)


def m_losas():
    """Losas de piedra irregulares del paseo."""
    m = mat("losa_piedra", (0.3, 0.27, 0.23), 0.7)
    n = N(m)
    v = n.nodo("ShaderNodeTexVoronoi", feature="DISTANCE_TO_EDGE")
    v.inputs["Scale"].default_value = 1.5
    n.une(n.coord(), v.inputs["Vector"])
    v2 = n.nodo("ShaderNodeTexVoronoi")
    v2.inputs["Scale"].default_value = 1.5
    n.une(n.coord(), v2.inputs["Vector"])
    p = n.coord()
    roto = n.mates("MULTIPLY", n.mates("SUBTRACT", n.ruido(26, p, 6), 0.5), 0.032)       # desportillado del canto
    d = n.mates("ADD", v.outputs["Distance"], roto)

    def suave(x, a, b):
        r = n.nodo("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP", clamp=True)
        r.inputs["From Min"].default_value, r.inputs["From Max"].default_value = a, b
        n.une(x, r.inputs["Value"])
        return r.outputs["Result"]
    junta = suave(d, 0.022, 0.034)                       # 0 en la junta, 1 en la piedra
    canto = suave(d, 0.03, 0.13)                         # el borde baja redondeado hacia la junta
    sep = n.nodo("ShaderNodeSeparateColor")
    n.une(v2.outputs["Color"], sep.inputs["Color"])
    tono = n.rampa(sep.outputs["Red"], (0.0, (0.2, 0.17, 0.14)), (0.5, (0.3, 0.26, 0.21)), (1.0, (0.38, 0.34, 0.29)))
    manc = n.mezcla(n.ruido(14, p), tono, (0.16, 0.14, 0.12))
    gastado = n.mezcla(n.mates("MULTIPLY", n.mates("SUBTRACT", 1.0, canto), 0.5), manc, (0.42, 0.38, 0.33))   # canto mas claro, pulido
    sucio = n.mezcla(n.mates("MULTIPLY", n.mates("SUBTRACT", 1.0, suave(d, 0.03, 0.06)), 0.6), gastado, (0.09, 0.08, 0.06))
    n.color(n.mezcla(junta, (0.04, 0.06, 0.018), sucio))
    alto = n.mates("MULTIPLY", sep.outputs["Green"], 0.25)                               # cada piedra a su altura
    h = n.mates("ADD", n.mates("MULTIPLY", canto, n.mates("ADD", 0.75, alto)), n.mates("MULTIPLY", n.ruido(40, p, 8), 0.12))
    h = n.mates("ADD", h, n.mates("MULTIPLY", n.ruido(140, p, 3), 0.04))
    n.relieve(h, 1.0, 0.03)
    return m


LOSA = m_losas()


def m_bordillo():
    m = mat("bordillo_gastado", (0.25, 0.14, 0.09), 0.55)
    n = N(m)
    gn = n.nodo("ShaderNodeNewGeometry")
    nz = n.nodo("ShaderNodeSeparateXYZ")
    n.une(gn.outputs["Normal"], nz.inputs["Vector"])
    z = n.mates("ABSOLUTE", nz.outputs["Z"])

    def suave(x, a, b):
        r = n.nodo("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP", clamp=True)
        r.inputs["From Min"].default_value, r.inputs["From Max"].default_value = a, b
        n.une(x, r.inputs["Value"])
        return r.outputs["Result"]
    canto = n.mates("MULTIPLY", suave(z, 0.08, 0.3), n.mates("SUBTRACT", 1.0, suave(z, 0.88, 0.99)))   # la curva del canto
    p = n.coord()
    # el ruido de Blender se queda casi siempre entre 0,35 y 0,65: se estira antes de usarlo
    trozos = suave(n.ruido(7, p, 8), 0.4, 0.62)
    corte = suave(n.mates("ADD", n.mates("MULTIPLY", canto, 0.7), n.mates("MULTIPLY", trozos, 0.6)), 0.85, 0.93)   # desconchones en el canto
    picado = suave(n.ruido(30, p, 4), 0.66, 0.7)                                              # golpecitos sueltos en las caras
    corte = n.mates("MAXIMUM", corte, n.mates("MULTIPLY", picado, 0.8))
    roce = suave(n.ruido(2.5, p, 6), 0.45, 0.65)                                               # zonas rozadas en las caras                       # el canto siempre algo gastado
    base = n.mezcla(n.mates("MULTIPLY", n.ruido(6, p, 5), 0.5), (0.25, 0.14, 0.09), (0.2, 0.11, 0.07))
    rayas = suave(n.ruido(1.0, n.coord("Object", (60, 2, 60)), 2), 0.56, 0.66)
    base = n.mezcla(n.mates("MULTIPLY", rayas, 0.6), base, (0.36, 0.24, 0.16))
    base = n.mezcla(n.mates("MULTIPLY", roce, 0.35), base, (0.33, 0.21, 0.14))
    col = n.mezcla(corte, base, (0.55, 0.43, 0.31))                                            # se ve el material de debajo
    geo = n.nodo("ShaderNodeNewGeometry")
    sz = n.nodo("ShaderNodeSeparateXYZ")
    n.une(geo.outputs["Position"], sz.inputs["Vector"])
    suelo = n.mates("SUBTRACT", 1.0, n.mates("MULTIPLY", n.mates("SUBTRACT", sz.outputs["Z"], 0.03), 8.0, True))
    suelo = n.mates("MULTIPLY", suelo, n.mates("ADD", 0.4, n.mates("MULTIPLY", n.ruido(9, p, 6), 0.8)))
    col = n.mezcla(n.mates("MINIMUM", suelo, 0.85), col, (0.07, 0.045, 0.025))               # tierra pegada abajo
    n.color(col)
    n.une(n.mates("ADD", 0.5, n.mates("MULTIPLY", corte, 0.3)), n.b.inputs["Roughness"])
    n.relieve(n.mates("ADD", n.mates("MULTIPLY", corte, -0.6), n.mates("MULTIPLY", n.ruido(50, p, 4), 0.2)), 0.7, 0.01)
    return m


BORDE = m_bordillo()


def suave(n, x, a, b):
    r = n.nodo("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP", clamp=True)
    r.inputs["From Min"].default_value, r.inputs["From Max"].default_value = a, b
    n.une(x, r.inputs["Value"])
    return r.outputs["Result"]


def m_roca():
    """Roca con vetas, musgo en lo que mira hacia arriba y pie humedo."""
    m = mat("roca_musgo", (0.2, 0.18, 0.16), 0.8)
    n = N(m)
    o = n.coord("Object", (1, 1, 1))
    g = n.nodo("ShaderNodeNewGeometry")
    mundo = g.outputs["Position"]
    base = n.rampa(n.ruido(2.2, o, 10), (0.25, (0.05, 0.046, 0.042)), (0.5, (0.16, 0.142, 0.12)), (0.75, (0.3, 0.27, 0.23)))
    grano = n.mezcla(n.mates("MULTIPLY", n.ruido(30, mundo), 0.5), base, (0.06, 0.055, 0.05))
    sep = n.nodo("ShaderNodeSeparateXYZ")
    n.une(g.outputs["Normal"], sep.inputs["Vector"])
    ms = n.mates("ADD", n.mates("MULTIPLY", sep.outputs["Z"], 1.1), n.mates("MULTIPLY", n.ruido(2.4, mundo), 2.6))
    ms = n.mates("MULTIPLY", n.mates("SUBTRACT", ms, 1.95), 4.0, True)
    musgo = n.rampa(n.ruido(18, mundo), (0.3, (0.02, 0.045, 0.006)), (0.7, (0.085, 0.14, 0.02)))
    pos = n.nodo("ShaderNodeSeparateXYZ")
    n.une(mundo, pos.inputs["Vector"])
    moja = n.mates("SUBTRACT", 1.0, n.mates("MULTIPLY", n.mates("ADD", pos.outputs["Z"], 0.05), 2.0), True)  # junto al agua
    # y en el cauce de la cascada, que va por el centro
    eje = n.mates("SUBTRACT", 1.0, n.mates("MULTIPLY", n.mates("ABSOLUTE", pos.outputs["X"]), 0.5), True)
    moja = n.mates("MAXIMUM", moja, eje)
    seco = n.mezcla(n.mates("MULTIPLY", ms, n.mates("SUBTRACT", 1.0, suave(n, moja, 0.15, 0.5))), grano, musgo)   # musgo solo en lo seco
    col = n.mezcla(n.mates("MULTIPLY", moja, 0.6), seco, (0.02, 0.02, 0.018))
    # escorrentia: regueros oscuros verticales bajo el agua y a sus lados
    lado = n.mates("SUBTRACT", 1.0, n.mates("MULTIPLY", n.mates("ABSOLUTE", pos.outputs["X"]), 0.3), True)
    regu = n.mates("MULTIPLY", suave(n, n.ruido(1.0, n.vec("MULTIPLY", mundo, (6, 6, 0.35)), 4), 0.53, 0.64), lado)
    col = n.mezcla(n.mates("MULTIPLY", regu, 0.55), col, (0.028, 0.026, 0.022))
    # algas: verde oscuro y resbaladizo, a manchas, donde siempre esta mojado
    algas = n.mates("MULTIPLY", suave(n, n.ruido(3.5, mundo, 6), 0.45, 0.62), suave(n, moja, 0.45, 0.85))
    col = n.mezcla(n.mates("MULTIPLY", algas, 0.85), col, (0.02, 0.042, 0.012))
    n.color(col)
    n.une(n.mates("SUBTRACT", n.mates("SUBTRACT", 0.82, n.mates("MULTIPLY", moja, 0.55)), n.mates("MULTIPLY", algas, 0.12)), n.b.inputs["Roughness"])
    n.relieve(n.mates("ADD", n.ruido(9, o, 12), n.mates("MULTIPLY", n.ruido(60, mundo, 4), 0.3)), 0.8, 0.06)
    return m


ROCA = m_roca()
GRAVA = mat("grava", (0.2, 0.18, 0.15), 0.8)


def m_hoja(nombre, c0, c1, rough=0.45, tipo="pinnada", venas=8, sesgo=1.0, vena=(0.32, 0.45, 0.1), raya=None, brillo=None):
    """Hoja con la UV de plantas.hoja: nervio central, nervios (pinnados, paralelos o en raya), manchas de clorofila,
    borde mas oscuro, base amarillenta, envés mas claro, brillo de cera y, en la monstera, agujeros."""
    m = mat(nombre, c0, rough if brillo is None else brillo)
    n = N(m)
    uv = n.nodo("ShaderNodeTexCoord").outputs["UV"]
    sep = n.nodo("ShaderNodeSeparateXYZ")
    n.une(uv, sep.inputs["Vector"])
    u, v = sep.outputs["X"], sep.outputs["Y"]
    du = n.mates("MULTIPLY", n.mates("ABSOLUTE", n.mates("SUBTRACT", u, 0.5)), 2.0)        # 0 en el nervio, 1 en el canto

    def suave(x, a, b):
        r = n.nodo("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP", clamp=True)
        r.inputs["From Min"].default_value, r.inputs["From Max"].default_value = a, b
        n.une(x, r.inputs["Value"])
        return r.outputs["Result"]

    def linea(fase, ancho):
        """1 sobre cada entero de fase, 0 entre medias."""
        tri = n.mates("MULTIPLY", n.mates("ABSOLUTE", n.mates("SUBTRACT", n.mates("FRACT", fase), 0.5)), 2.0)
        return suave(tri, 1.0 - ancho, 1.0)
    ancho_nervio = n.mates("MULTIPLY", n.mates("SUBTRACT", 1.0, n.mates("MULTIPLY", v, 0.75)), 0.07)
    nervio = n.mates("SUBTRACT", 1.0, suave(n.mates("DIVIDE", du, ancho_nervio), 0.4, 1.0))
    if tipo == "paralela":
        fase = n.mates("MULTIPLY", du, venas)
    else:
        fase = n.mates("SUBTRACT", n.mates("MULTIPLY", v, venas), n.mates("MULTIPLY", du, venas * 0.08 * sesgo))
    laterales = n.mates("MULTIPLY", linea(fase, 0.16), n.mates("MULTIPLY", suave(du, 0.05, 0.14), n.mates("SUBTRACT", 1.0, suave(du, 0.86, 1.0))))
    venas_m = n.mates("MAXIMUM", nervio, n.mates("MULTIPLY", laterales, 0.7))
    # clorofila: manchas grandes y poro fino, cada planta un poco distinta
    inf = n.nodo("ShaderNodeObjectInfo")
    obj = n.nodo("ShaderNodeTexCoord").outputs["Object"]
    manchas = n.ruido(4.5, obj, 4)
    f = n.mates("ADD", n.mates("MULTIPLY", inf.outputs["Random"], 0.45), n.mates("MULTIPLY", manchas, 0.55))
    col = n.mezcla(f, c0, c1)
    col = n.mezcla(n.mates("MULTIPLY", n.mates("POWER", du, 3.0), 0.45), col, tuple(c * 0.55 for c in c0))       # canto mas oscuro
    col = n.mezcla(n.mates("MULTIPLY", n.mates("SUBTRACT", 1.0, suave(v, 0.0, 0.22)), 0.4), col, (0.16, 0.2, 0.03))  # base amarillenta
    if raya:
        franja = n.mates("MULTIPLY", linea(fase, 0.55), suave(du, 0.1, 0.25))
        franja = n.mates("MULTIPLY", franja, n.mates("SUBTRACT", 1.0, suave(du, 0.7, 0.8)))
        col = n.mezcla(n.mates("MULTIPLY", franja, 0.85), col, raya)
    col = n.mezcla(venas_m, col, vena)
    geo = n.nodo("ShaderNodeNewGeometry")
    col = n.mezcla(n.mates("MULTIPLY", geo.outputs["Backfacing"], 0.35), col, (0.07, 0.15, 0.03))                 # envés
    n.color(col)
    n.b.inputs["Coat Weight"].default_value = 0.1
    n.b.inputs["Coat Roughness"].default_value = 0.3
    n.b.inputs["Specular IOR Level"].default_value = 0.32
    n.relieve(n.mates("SUBTRACT", n.mates("MULTIPLY", n.ruido(60, obj, 2), 0.15), venas_m), 0.6, 0.006)
    tr = n.nodo("ShaderNodeBsdfTranslucent")
    n.une(n.mezcla(0.5, col, (0.25, 0.45, 0.05)), tr.inputs["Color"])
    mx = n.nodo("ShaderNodeMixShader")
    mx.inputs[0].default_value = 0.3
    n.une(n.b.outputs[0], mx.inputs[1])
    n.une(tr.outputs[0], mx.inputs[2])
    sal = next(x for x in n.t.nodes if x.type == "OUTPUT_MATERIAL")
    final = mx.outputs[0]
    if tipo == "monstera":
        # agujeros alargados entre nervio y nervio, a media distancia del nervio central
        hueco = n.mates("SUBTRACT", 1.0, linea(n.mates("ADD", fase, 0.5), 0.5))
        hueco = n.mates("SUBTRACT", 1.0, suave(hueco, 0.0, 0.5))
        banda = n.mates("MULTIPLY", suave(du, 0.3, 0.36), n.mates("SUBTRACT", 1.0, suave(du, 0.52, 0.58)))
        banda = n.mates("MULTIPLY", banda, suave(v, 0.12, 0.25))
        agujero = n.mates("MULTIPLY", hueco, banda)
        ts = n.nodo("ShaderNodeBsdfTransparent")
        mz = n.nodo("ShaderNodeMixShader")
        n.une(agujero, mz.inputs[0])
        n.une(final, mz.inputs[1])
        n.une(ts.outputs[0], mz.inputs[2])
        final = mz.outputs[0]
    n.une(final, sal.inputs["Surface"])
    return m


H_OSC = m_hoja("hoja_verde", (0.012, 0.055, 0.012), (0.035, 0.12, 0.02), tipo="pinnada", venas=9, sesgo=1.4, vena=(0.1, 0.2, 0.04), brillo=0.35)
H_MED = m_hoja("hoja_media", (0.03, 0.1, 0.012), (0.085, 0.2, 0.025), tipo="pinnada", venas=7, sesgo=1.2)
H_CLARA = m_hoja("hoja_verde_clara", (0.09, 0.2, 0.02), (0.2, 0.32, 0.05), tipo="paralela", venas=5, vena=(0.35, 0.45, 0.12))
H_HIERBA = m_hoja("hoja_hierba", (0.04, 0.11, 0.012), (0.12, 0.22, 0.03), 0.6, tipo="paralela", venas=3)
H_MONSTERA = m_hoja("hoja_monstera", (0.008, 0.045, 0.01), (0.025, 0.1, 0.018), tipo="monstera", venas=7, sesgo=0.9, vena=(0.07, 0.16, 0.03), brillo=0.22)
H_PALMA = m_hoja("hoja_palma", (0.04, 0.12, 0.015), (0.11, 0.22, 0.035), tipo="paralela", venas=6, vena=(0.2, 0.32, 0.06))
H_PLATANO = m_hoja("hoja_platano", (0.025, 0.1, 0.012), (0.07, 0.19, 0.02), tipo="pinnada", venas=38, sesgo=0.25, vena=(0.14, 0.26, 0.04), brillo=0.3)
H_RAYADA = m_hoja("hoja_rayada", (0.02, 0.07, 0.012), (0.04, 0.12, 0.02), tipo="pinnada", venas=13, sesgo=1.1, vena=(0.3, 0.42, 0.12), raya=(0.32, 0.45, 0.14), brillo=0.3)
TALLO = mat("tallo_planta", (0.07, 0.1, 0.025), 0.6)
CORTEZA = mat("corteza", (0.13, 0.085, 0.05), 0.9)
n_ = N(CORTEZA)
n_.color(n_.rampa(n_.ruido(10, n_.coord("Object", (3, 3, 0.8))), (0.3, (0.04, 0.026, 0.016)), (0.7, (0.2, 0.14, 0.09))))
n_.relieve(n_.ruido(14, n_.coord("Object", (4, 4, 0.8))), 1.0, 0.04)
CORTE_PALMA = mat("corte_palma", (0.42, 0.3, 0.17), 0.85)
n_ = N(CORTE_PALMA)
n_.color(n_.rampa(n_.ruido(40, n_.coord("Object", (1, 1, 1)), 6), (0.3, (0.25, 0.16, 0.08)), (0.7, (0.5, 0.37, 0.22))))
n_.relieve(n_.ruido(90, n_.coord("Object", (1, 1, 1)), 3), 0.8, 0.01)
CANA = mat("cana_bambu", (0.2, 0.26, 0.05), 0.35)
PETALOS = [mat("petalo_" + k, c, 0.5) for k, c in (("rosa", (0.75, 0.1, 0.25)), ("blanco", (0.85, 0.83, 0.75)), ("violeta", (0.3, 0.08, 0.55)),
                                                  ("naranja", (0.9, 0.28, 0.03)))]
CENTRO = mat("centro_flor", (0.8, 0.5, 0.05), 0.7)


# x del chorro principal en cada cara (y > 0 es la cara 1): la cascada no esta centrada, y cada cara es distinta
PRINCIPAL = {1: -0.2, -1: 0.25}


def m_agua(nombre, color, escala, fuerza, rough=0.04, anillos=()):
    m = mat(nombre, color, rough)
    b = bsdf(m)
    b.inputs["Transmission Weight"].default_value = 0.95
    b.inputs["IOR"].default_value = 1.33
    n = N(m)
    t = n.tiempo()
    p = n.coord()
    g = n.ruido4(escala, n.vec("ADD", p, n.xyz(n.mates("MULTIPLY", t, 0.05), n.mates("MULTIPLY", t, 0.03))), n.mates("MULTIPLY", t, 0.35), 3)
    f = n.ruido4(escala * 3.1, n.vec("SUBTRACT", p, n.xyz(0, n.mates("MULTIPLY", t, 0.09))), n.mates("MULTIPLY", t, 0.9), 2)
    h = n.mates("ADD", g, n.mates("MULTIPLY", f, 0.35))
    pos = n.nodo("ShaderNodeNewGeometry").outputs["Position"]
    for cx, cy in anillos:                      # ondas que salen de donde rompe el chorro y se apagan al alejarse
        lg = n.nodo("ShaderNodeVectorMath", operation="LENGTH")
        n.une(n.vec("MULTIPLY", n.vec("SUBTRACT", pos, (cx, cy, 0)), (0.8, 1.0, 0)), lg.inputs[0])
        d = lg.outputs["Value"]
        ola = n.mates("SINE", n.mates("SUBTRACT", n.mates("MULTIPLY", d, 9.0), n.mates("MULTIPLY", t, 6.5)))
        ola = n.mates("ADD", ola, n.mates("MULTIPLY", n.ruido4(3, pos, t, 3), 1.2))
        apaga = n.mates("POWER", n.mates("SUBTRACT", 1.0, n.mates("MULTIPLY", d, 0.3), True), 2.0)
        h = n.mates("ADD", h, n.mates("MULTIPLY", ola, n.mates("MULTIPLY", apaga, 0.45)))
    n.relieve(h, fuerza, 0.06)
    return m


AGUA = m_agua("agua_estanque", (0.62, 0.88, 0.84), 2.6, 0.35, anillos=((PRINCIPAL[1], 4.45), (PRINCIPAL[-1], -4.45)))
AGUA_P = m_agua("agua_piscina", (0.6, 0.92, 1.0), 2.2, 0.3)


def m_cascada():
    """Agua que cae, por tramos. La UV va a lo ancho (U) y a lo largo de la caida (V); la segunda UV («caida»)
    lleva en X la velocidad: 0 en el borde del salto, 1 tras metro y medio de caida.
    - En el borde el agua es una lamina lisa y transparente que solo refleja.
    - Al coger velocidad, las vetas se alargan, aparecen grumos de espuma blanca y luego huecos.
    - Los cantos se deshilachan en chorros sueltos."""
    m = mat("agua_cascada", (0.86, 0.92, 0.93), 0.45)
    n = N(m)
    t = n.tiempo()
    uv = n.nodo("ShaderNodeTexCoord").outputs["UV"]
    sep = n.nodo("ShaderNodeSeparateXYZ")
    n.une(uv, sep.inputs["Vector"])
    u = sep.outputs["X"]
    ca = n.nodo("ShaderNodeUVMap")
    ca.uv_map = "caida"
    sr = n.nodo("ShaderNodeSeparateXYZ")
    n.une(ca.outputs["UV"], sr.inputs["Vector"])
    r = sr.outputs["X"]
    corre = n.vec("SUBTRACT", uv, n.xyz(0, n.mates("MULTIPLY", t, 2.8)))
    # dos capas de vetas que corren a la vez: cortas donde el agua va lenta, largas donde va rapida (sin deformarse)
    corta = n.ruido4(1.0, n.vec("MULTIPLY", corre, (24, 3.4, 1)), n.mates("MULTIPLY", t, 0.5), 4)
    larga = n.ruido4(1.0, n.vec("MULTIPLY", corre, (16, 0.8, 1)), n.mates("MULTIPLY", t, 0.35), 5)
    veta = n.mates("ADD", corta, n.mates("MULTIPLY", n.mates("SUBTRACT", larga, corta), r))
    fino = n.ruido4(1.0, n.vec("MULTIPLY", corre, (55, 2.2, 1)), n.mates("MULTIPLY", t, 0.9), 3)
    f = n.mates("ADD", n.mates("MULTIPLY", veta, 0.7), n.mates("MULTIPLY", fino, 0.3))
    grumo = n.ruido4(1.0, n.vec("MULTIPLY", corre, (6, 1.4, 1)), n.mates("MULTIPLY", t, 0.8), 6)
    # aire: casi nada en el borde, mucho abajo, siempre a manchas
    puntua = n.mates("ADD", n.mates("MULTIPLY", r, 0.55), n.mates("MULTIPLY", n.mates("SUBTRACT", grumo, 0.5), 2.0))
    puntua = n.mates("ADD", puntua, n.mates("MULTIPLY", n.mates("SUBTRACT", f, 0.5), 0.7))
    aire = suave(n, puntua, 0.28, 0.62)
    aire = n.mates("MULTIPLY", aire, n.mates("ADD", 0.08, n.mates("MULTIPLY", suave(n, r, 0.08, 0.45), 0.92)))  # agua lenta: casi sin espuma
    # huecos: el agua rapida se abre y deja ver la roca
    hueco = n.mates("MULTIPLY", suave(n, r, 0.35, 0.85), n.mates("SUBTRACT", 1.0, suave(n, grumo, 0.38, 0.47)))
    borde = n.mates("MULTIPLY", n.mates("MINIMUM", u, n.mates("SUBTRACT", 1.0, u)), 2.0)
    borde = n.mates("SUBTRACT", borde, n.mates("MULTIPLY", n.ruido4(1.0, n.vec("MULTIPLY", corre, (9, 1.2, 1)), t, 4),
                                             n.mates("ADD", 0.3, n.mates("MULTIPLY", r, 0.3))))
    borde = n.mates("MULTIPLY", borde, 4.0, True)
    alfa = n.mates("MULTIPLY", borde, n.mates("SUBTRACT", 1.0, hueco))
    # agua clara: transparente con reflejo; el relieve de las vetas tuerce los reflejos
    bump = n.nodo("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.35
    bump.inputs["Distance"].default_value = 0.02
    n.une(f, bump.inputs["Height"])
    tr = n.nodo("ShaderNodeBsdfTransparent")
    tr.inputs["Color"].default_value = (0.74, 0.84, 0.82, 1)
    gl = n.nodo("ShaderNodeBsdfGlossy")
    gl.inputs["Roughness"].default_value = 0.1
    n.une(bump.outputs["Normal"], gl.inputs["Normal"])
    lw = n.nodo("ShaderNodeLayerWeight")
    lw.inputs["Blend"].default_value = 0.12
    n.une(bump.outputs["Normal"], lw.inputs["Normal"])
    clara = n.nodo("ShaderNodeMixShader")
    n.une(n.mates("ADD", n.mates("MULTIPLY", lw.outputs["Fresnel"], n.mates("ADD", 0.15, n.mates("MULTIPLY", f, 0.5))), 0.04), clara.inputs[0])   # reflejo a trozos
    n.une(tr.outputs[0], clara.inputs[1])
    n.une(gl.outputs[0], clara.inputs[2])
    # espuma: el principled del material, blanco roto y algo traslucido
    n.b.inputs["Subsurface Weight"].default_value = 0.25
    n.b.inputs["Subsurface Radius"].default_value = (0.02, 0.03, 0.04)
    n.une(bump.outputs["Normal"], n.b.inputs["Normal"])
    mz = n.nodo("ShaderNodeMixShader")
    n.une(aire, mz.inputs[0])
    n.une(clara.outputs[0], mz.inputs[1])
    n.une(n.b.outputs[0], mz.inputs[2])
    tr2 = n.nodo("ShaderNodeBsdfTransparent")
    fin = n.nodo("ShaderNodeMixShader")
    n.une(alfa, fin.inputs[0])
    n.une(tr2.outputs[0], fin.inputs[1])
    n.une(mz.outputs[0], fin.inputs[2])
    sal = next(x for x in n.t.nodes if x.type == "OUTPUT_MATERIAL")
    n.une(fin.outputs[0], sal.inputs["Surface"])
    return m


def m_niebla():
    """Neblina donde rompe el agua: volumen con ruido que se mueve, apagado hacia los bordes del cubo."""
    m = mat("niebla_cascada", (0.85, 0.92, 0.95), 0.5)
    n = N(m)
    t_ = m.node_tree
    t_.nodes.remove(n.b)                                # solo volumen, sin superficie
    t = n.tiempo()
    o = n.nodo("ShaderNodeTexCoord").outputs["Object"]
    sube = n.vec("SUBTRACT", o, n.xyz(0, 0, n.mates("MULTIPLY", t, 0.25)))
    ru = n.ruido4(2.2, sube, n.mates("MULTIPLY", t, 0.3), 5)
    lg = n.nodo("ShaderNodeVectorMath", operation="LENGTH")
    n.une(o, lg.inputs[0])
    cae = n.mates("POWER", n.mates("SUBTRACT", 1.0, lg.outputs["Value"], True), 1.6)
    dens = n.mates("MULTIPLY", n.mates("MULTIPLY", suave(n, ru, 0.32, 0.68), cae), 3.0)
    vol = n.nodo("ShaderNodeVolumePrincipled")
    vol.inputs["Color"].default_value = (0.85, 0.92, 0.95, 1)
    n.une(dens, vol.inputs["Density"])
    sal = next(x for x in t_.nodes if x.type == "OUTPUT_MATERIAL")
    n.une(vol.outputs[0], sal.inputs["Volume"])
    return m


CASCADA = m_cascada()
NIEBLA = m_niebla()


def m_espuma():
    m = mat("espuma", (0.92, 0.96, 0.97), 0.6)
    n = N(m)
    at = n.nodo("ShaderNodeVertexColor", layer_name="densidad")
    t = n.tiempo()
    bulle = n.ruido4(7, n.coord(), n.mates("MULTIPLY", t, 1.3), 8)
    grande = n.ruido4(2.2, n.coord(), n.mates("MULTIPLY", t, 0.5), 3)
    f = n.mates("ADD", n.mates("MULTIPLY", bulle, 0.75), n.mates("MULTIPLY", grande, 0.25))
    f = n.mates("MULTIPLY", n.mates("SUBTRACT", n.mates("ADD", f, at.outputs["Color"]), 0.95), 4.0, True)
    n.une(n.mates("MULTIPLY", f, 0.85), n.b.inputs["Alpha"])
    return m


ESPUMA = m_espuma()
AZULEJO = mat("azulejo", (0.2, 0.5, 0.6), 0.25)
n_ = N(AZULEJO)
_b = n_.nodo("ShaderNodeTexBrick", offset=0.0)
_b.inputs["Scale"].default_value = 1.0
_b.inputs["Brick Width"].default_value = 0.25
_b.inputs["Row Height"].default_value = 0.25
_b.inputs["Mortar Size"].default_value = 0.008
_b.inputs["Color1"].default_value = (0.16, 0.48, 0.58, 1)
_b.inputs["Color2"].default_value = (0.22, 0.56, 0.64, 1)
_b.inputs["Mortar"].default_value = (0.6, 0.65, 0.65, 1)
n_.une(n_.coord("UV"), _b.inputs["Vector"])
n_.color(_b.outputs["Color"])


# === sala ======================================================================================================
def hueco_boca(u):
    return abs(u) < BOCA_W


PERFIL_COJIN = ((0.0, 0.0), (0.004, 0.05), (0.022, 0.105), (0.055, 0.15), (0.11, 0.182), (0.22, 0.207), (0.42, 0.226), (0.75, 0.238))


def anillo_redondo(hx, hy, r, n=7):
    """Rectangulo de esquinas redondas (semilados hx, hy, radio r), en sentido antihorario."""
    pts = []
    for cx, cy, a0 in ((hx - r, hy - r, 0), (-hx + r, hy - r, 90), (-hx + r, -hy + r, 180), (hx - r, -hy + r, 270)):
        for k in range(n):
            a = math.radians(a0 + 90 * k / (n - 1))
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def cojin_techo(m, M, hx, hy, r=0.3):
    """Cojin de techo: canto bien redondo pegado al techo (z = 0) y panza hacia abajo; marco M."""
    filas = []
    for ins, dz in PERFIL_COJIN:
        filas.append([m.bm.verts.new(M @ Vector((x, y, -dz))) for x, y in anillo_redondo(hx - ins, hy - ins, max(0.03, r - ins * 0.8))])
    for f0, f1 in zip(filas[:-1], filas[1:]):
        n = len(f0)
        for k in range(n):
            f = m.bm.faces.new((f0[k], f0[(k + 1) % n], f1[(k + 1) % n], f1[k]))
            f.smooth = True
    c = m.bm.verts.new(M @ Vector((0, 0, -0.245)))
    u = filas[-1]
    for k in range(len(u)):
        m.bm.faces.new((u[k], u[(k + 1) % len(u)], c)).smooth = True


def sala():
    # boveda: paneles entre cuadernas, con su junta
    te, jt = Malla(), Malla()
    K = 32
    xs = [-HX + 2 * HX * i / K for i in range(K + 1)]
    for j in range(int(2 * HY / 6)):
        for k in range(2):
            yc = -HY + 6 * j + 1.5 + 3 * k + (0.18 if k == 0 else -0.18)
            for a, b in zip(xs[:-1], xs[1:]):
                xm = (a + b) / 2
                ang = math.atan2(techo_z(b) - techo_z(a), b - a)
                M = Matrix.Translation((xm, yc, techo_z(xm) + 0.12)) @ Matrix.Rotation(-ang, 4, "Y")
                cojin_techo(te, M, (b - a - 0.07) / 2, 1.28)
    for a, b in zip(xs[:-1], xs[1:]):
        jt.solido([(a, -HY, techo_z(a) + 0.12), (b, -HY, techo_z(b) + 0.12), (b, -HY, techo_z(b) + 0.4), (a, -HY, techo_z(a) + 0.4)],
                  [(a, HY, techo_z(a) + 0.12), (b, HY, techo_z(b) + 0.12), (b, HY, techo_z(b) + 0.4), (a, HY, techo_z(a) + 0.4)])
    te.objeto("rec_techo", [TECHO_COJIN], liso=True)
    jt.objeto("rec_techo_fondo", [NEGRO])
    # cuadernas: arco escalonado de pared a pared, con su parachoques acolchado y pilar recto
    cu, pa, lz, mt, fu = Malla(), Malla(), Malla(), Malla(), Malla()
    for j in range(int(2 * HY / 6) + 1):
        y = max(-HY + 0.35, min(HY - 0.35, -HY + 6 * j))
        arco = [(x, y, techo_z(x)) for x in [-HX + 2 * HX * i / 36 for i in range(37)]]
        cu.barrido(arco, rect(0.5, 0.7, 0.14, 5), up=(0, 0, 1))
        fino = [(x, y, techo_z(x)) for x in [-HX + 2 * HX * i / 1200 for i in range(1201)]]
        tramo, largo = [], 0.0
        for p, q in zip(fino[:-1], fino[1:]):
            tramo.append((p[0], p[1], p[2] - 0.47))
            largo += math.dist(p, q)
            if largo > 1.6:
                tramo.append((q[0], q[1], q[2] - 0.47))
                if len(tramo) > 2:
                    fu.barrido(tramo[:-1], rect(0.62, 0.3, 0.14, 6), up=(0, 0, 1))      # deja una junta entre tramos
                tramo, largo = [], 0.0
        for dy in (-0.27, 0.27):
            lz.barrido([(x, y + dy, z - 0.1) for x, yy, z in arco[2:-2]], rect(0.03, 0.1), up=(0, 0, 1))
        for s in (-1, 1):
            x0, x1 = sorted((s * HX, s * (HX - 0.55)))
            cu.barrido([(s * (HX - 0.27), y, 0), (s * (HX - 0.27), y, techo_z(HX))], rect(0.55, 0.6, 0.16, 5), up=(1, 0, 0))
            cojin(pa, (s * (HX - 0.6), y, 1.5), (0.5, 0.75, 2.9), radio=0.2)
            for z in (3.4, 4.4, 5.4, 6.4):
                mt.caja_c((s * (HX - 0.57), y, z), (0.05, 0.5, 0.5))
                for dy in (-0.19, 0.19):
                    for dz in (-0.19, 0.19):
                        mt.perno((s * (HX - 0.6), y + dy, z + dz), (-s, 0, 0), 0.03, 0.02)
            solido((x0, y - 0.35, 0), (x1, y + 0.35, 8))
    # correas a lo largo, con tubos y cables sujetos
    for x in [v for v in range(-42, 43, 6) if abs(v) >= 12]:
        for j in range(int(2 * HY / 6)):                        # correa acolchada, en tres tramos entre cuadernas
            y0 = -HY + 6 * j + 0.32
            for k in range(3):
                ya, yb = y0 + 5.36 * k / 3 + 0.03, y0 + 5.36 * (k + 1) / 3 - 0.03
                fu.barrido([(x, ya + (yb - ya) * i / 12, techo_z(x) - 0.2) for i in range(13)], rect(0.27, 0.32, 0.12, 6), up=(0, 0, 1))
        for dx in (-0.22, 0.22):
            zt = techo_z(x + dx) - 0.2
            mt.cilindro((x + dx, -HY, zt), (x + dx, HY, zt), 0.05, 10)
            for j in range(int(2 * HY / 6)):                    # funda acolchada en tres tramos entre cuaderna y cuaderna
                y0 = -HY + 6 * j + 0.4
                for k in range(3):
                    ya, yb = y0 + 5.2 * k / 3 + 0.03, y0 + 5.2 * (k + 1) / 3 - 0.03
                    fu.barrido([(x + dx, ya + 0.06 * i / 4, zt) for i in range(5)] + [(x + dx, yb - 0.06 * (4 - i) / 4, zt) for i in range(5)],
                               rect(0.19, 0.19, 0.09, 6), up=(0, 0, 1))
    cu.objeto("rec_cuadernas", [ESTR], 0.04, 3)
    pa.objeto("rec_parachoques", [COJIN2], liso=True)
    fu.objeto("rec_cuadernas_funda", [COJIN2], liso=True)
    lz.objeto("rec_cuadernas_luz", [LUZ])
    mt.objeto("rec_techo_metal", [METAL], 0.008, 2)
    # focos alargados de las canchas: carcasa, lamas y luz
    fo, fl, la, fp = Malla(), Malla(), Malla(), Malla()
    sitios = [(s * x, -18 + 6 * j) for s in (-1, 1) for x in (CX - 5.5, CX, CX + 5.5) for j in range(7)]      # canchas
    sitios += [(s * x, -24 + 6 * j) for s in (-1, 1) for x in (15.6, 45.2) for j in range(9)]                  # jardin
    sitios += [(s * x, t * 24.3) for s in (-1, 1) for t in (-1, 1) for x in (20.5, CX, 33.5)]
    if True:
        for x, y in sitios:
            if True:
                z = techo_z(x) - 0.75
                cojin(fp, (x, y, z + 0.2), (0.98, 3.68, 0.1), radio=0.05, cortes=6)      # tapa acolchada
                marco = [Vector((x + u, y + v, z + 0.03)) for u, v in anillo_redondo(0.41, 1.76, 0.12, 6)]
                fp.barrido(marco, rect(0.15, 0.28, 0.07, 6), up=(0, 0, 1), closed=True)  # marco acolchado alrededor
                fl.caja_c((x, y, z + 0.135), (0.72, 3.42, 0.03))                    # difusor, dentro del marco
                for i in range(1, 17):                                              # lamas de lado a lado
                    la.caja_c((x, y - 1.69 + 3.38 * i / 17, z - 0.02), (0.69, 0.014, 0.11))
                for sx in (-1, 1):                                                  # dos largueros que las cruzan
                    la.caja_c((x + sx * 0.12, y, z - 0.02), (0.014, 3.39, 0.11))
                for dy in (-1.4, 1.4):
                    fo.cilindro((x, y + dy, z + 0.25), (x, y + dy, techo_z(x) + 0.05), 0.012, 8)
                    fo.cilindro((x, y + dy, z + 0.24), (x, y + dy, z + 0.28), 0.035, 12)
    fo.objeto("rec_focos", [ESTR], 0.012, 2)
    la.objeto("rec_focos_lamas", [METAL], 0.003, 1)
    fp.objeto("rec_focos_cojin", [TECHO_COJIN], liso=True)
    fl.objeto("rec_focos_luz", [LUZ_SOL])
    # sol artificial sobre el jardin: difusor oval con celosia y dos anillos
    so, sl = Malla(), Malla()
    pts = [(6.2 * math.cos(a), 9.5 * math.sin(a)) for a in (2 * math.pi * i / 64 for i in range(64))]
    sl.prisma(pts, 12.3, 12.35)
    for k, r_ in ((1.0, 0.35), (0.62, 0.16)):
        so.barrido([(x * k, y * k, 12.2) for x, y in pts], rect(r_, 0.35, 0.1, 5), closed=True)
    for i in range(16):
        a = 2 * math.pi * i / 16
        so.barrido([(6.2 * 0.1 * math.cos(a), 9.5 * 0.1 * math.sin(a), 12.2), (6.2 * math.cos(a), 9.5 * math.sin(a), 12.2)], rect(0.08, 0.25, 0.035, 4))
        so.cilindro((6.2 * math.cos(a), 9.5 * math.sin(a), 12.3), (6.2 * math.cos(a), 9.5 * math.sin(a), techo_z(6.2 * math.cos(a))), 0.04, 8)
    so.objeto("rec_sol_marco", [ESTR], 0.03, 2)
    sl.objeto("rec_sol_luz", [LUZ_SOL])
    muros()


def muros():
    """Los cuatro muros: casco, zocalo, dos filas de cojines, franja de luz, panal de goma y boca con aro acolchado."""
    global COST
    COST = Malla()
    ca, co, vi, hx, lz, zo, ar = (Malla() for _ in range(7))
    for eje, s, L in (("x", -1, HY), ("x", 1, HY), ("y", -1, HX), ("y", 1, HX)):
        # marco local: u a lo largo, z arriba, w hacia dentro de la sala
        if eje == "x":
            F = Matrix(((0, 0, -s, s * HX), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))
        else:
            F = Matrix(((1, 0, 0, 0), (0, 0, -s, s * HY), (0, 1, 0, 0), (0, 0, 0, 1)))

        def P(u, z, w):
            return F @ Vector((u, z, w))

        def alto(u):
            return techo_z(u) + 0.1 if eje == "y" else techo_z(HX) + 0.1

        us = sorted({-L, L, -BOCA_W, BOCA_W} | {-L + 2 * L * i / 24 for i in range(25)})
        for a, b in zip(us[:-1], us[1:]):
            z0 = BOCA_H if hueco_boca((a + b) / 2) else -0.2
            q = [(a, z0), (b, z0), (b, alto(b)), (a, alto(a))]
            ca.solido([P(u, z, 0.0) for u, z in q], [P(u, z, -0.4) for u, z in q])
        for a, b in ((-L, -BOCA_W - 0.35), (BOCA_W + 0.35, L)):
            zo.barrido([P(a, 0.12, 0.05), P(b, 0.12, 0.05)], rect(0.24, 0.24, 0.05), up=F.to_3x3() @ Vector((0, 0, 1)))
            lz.barrido([P(a, 3.12, 0.05), P(b, 3.12, 0.05)], rect(0.06, 0.06), up=F.to_3x3() @ Vector((0, 0, 1)))
            vi.barrido([P(a, 3.0, 0.1), P(b, 3.0, 0.1)], circulo(0.05, 8), up=F.to_3x3() @ Vector((0, 0, 1)))
            vi.barrido([P(a, 3.24, 0.1), P(b, 3.24, 0.1)], circulo(0.05, 8), up=F.to_3x3() @ Vector((0, 0, 1)))
            n = int((b - a) / 1.45)
            for i in range(n):
                u = a + (b - a) * (i + 0.5) / n
                w = (b - a) / n
                for z in (0.95, 2.25):
                    cojin(co, (u, z, 0.06), (w - 0.03, 1.26, 0.32), M=F, radio=0.13, abombado=0.05, mi=1 if (i * 7 + int(z)) % 23 == 0 else 0)
            lo, hi = P(a, 0, 0), P(b, 6, 0.25)
            solido([min(lo[i], hi[i]) for i in range(3)], [max(lo[i], hi[i]) for i in range(3)])
        # panal de goma-espuma por encima
        rr = 0.3
        px, pz = rr * 1.5 + 0.02, rr * math.sqrt(3) + 0.02
        for i in range(int(2 * (L - 0.6) / px)):
            u = -L + 0.8 + i * px
            for k in range(6):
                z = 4.05 + k * pz + (pz / 2 if i % 2 else 0)
                if hueco_boca(u) and z < BOCA_H + 1.0 or z > 7.2 - 1.0 * noise.noise(Vector((u * 0.2, s, 3))) or abs(u) > L - 0.5:
                    continue
                if eje == "y" and abs(abs(u) - CX) < 4.6:          # ahi va el marcador
                    continue
                gr = 0.1 + 0.06 * noise.noise(Vector((u * 0.7, z * 0.7, 1)))
                a6 = [(u + rr * f * math.cos(math.pi / 3 * t), z + rr * f * math.sin(math.pi / 3 * t), w)
                      for f, w in ((1, 0), (1, gr), (0.82, gr + 0.06)) for t in range(6)]
                vs = [hx.bm.verts.new(P(*p)) for p in a6]
                mi = 1 if noise.noise(Vector((u * 0.35, z * 0.35, 9))) > 0.33 else 0
                for f0 in (0, 6):
                    for t in range(6):
                        hx.bm.faces.new((vs[f0 + t], vs[f0 + (t + 1) % 6], vs[f0 + 6 + (t + 1) % 6], vs[f0 + 6 + t])).material_index = mi
                hx.bm.faces.new(vs[12:18]).material_index = mi
        # relleno de las esquinas de la boca, hasta la curva del micromodulo
        def dentro(u, z):
            # sin asomar por fuera del aro, que tiene las esquinas redondas
            sg_, u, z = math.copysign(1, u), min(abs(u), 2.4), min(z, 3.75)
            if u > 1.35 and z > 2.7:
                d = math.hypot(u - 1.35, z - 2.7)
                k = min(1.0, 1.1 / d)
                u, z = 1.35 + (u - 1.35) * k, 2.7 + (z - 2.7) * k
            return sg_ * u, z
        for sg in (-1, 1):
            for k in range(16):
                t0, t1 = math.pi / 2 * k / 16, math.pi / 2 * (k + 1) / 16
                q = [(sg * 2.1 * math.cos(t0), 1.5 + 1.88 * math.sin(t0)), (sg * 2.6, 1.5 + 2.2 * math.sin(t0)),
                     (sg * 2.6, 1.5 + 2.2 * math.sin(t1)), (sg * 2.1 * math.cos(t1), 1.5 + 1.88 * math.sin(t1))]
                if k == 15:
                    q[2] = (0, 3.9)
                ca.solido([P(*dentro(u, z), 0.02) for u, z in q], [P(*dentro(u, z), -0.2) for u, z in q])
            ca.solido([P(*dentro(u, z), 0.02) for u, z in ((sg * 2.1, 0), (sg * 2.6, 0), (sg * 2.6, 3.9), (sg * 2.1, 1.5))],
                      [P(*dentro(u, z), -0.2) for u, z in ((sg * 2.1, 0), (sg * 2.6, 0), (sg * 2.6, 3.9), (sg * 2.1, 1.5))])
            for u0, u1, z0, z1 in ((0, 2.6, 3.36, 3.9),):
                q = [(sg * u0, z0), (sg * u1, 3.6), (sg * u1, z1), (sg * u0, z1)]
                ca.solido([P(*dentro(u, z), 0.03) for u, z in q], [P(*dentro(u, z), -0.2) for u, z in q])
        # aro de la boca: dos jambas y dintel, gruesos y acolchados, con luz por dentro
        cam = redondea([(-BOCA_W - 0.1, 0), (-BOCA_W - 0.1, BOCA_H + 0.1), (BOCA_W + 0.1, BOCA_H + 0.1), (BOCA_W + 0.1, 0)], 0.9, 10)
        ar.barrido([P(p.x, p.y, 0.1) for p in cam], rect(0.5, 0.55, 0.2, 5), up=F.to_3x3() @ Vector((0, 0, 1)))
        lz.barrido([P(p.x * 0.935, p.y - 0.12 * (p.y > 1), 0.3) for p in cam], rect(0.04, 0.04), up=F.to_3x3() @ Vector((0, 0, 1)))
        # costillas y franjas en lo alto de los muros cortos, siguiendo las correas del techo
        if eje == "y":
            for u in [v for v in range(-42, 43, 6) if v]:
                ca_costilla(F, u, alto(u) - 0.3)
            for zf in (7.5, 9.6, 11.6):
                lim = L - 0.3 if zf < 8.5 else HX * math.sqrt(max(0.0, 1 - (zf + 0.3 - 8.5) / 5.0))
                COST.barrido([P(-lim, zf, 0.06), P(lim, zf, 0.06)], rect(0.3, 0.2, 0.08, 5), up=F.to_3x3() @ Vector((0, 0, 1)))
        # marcador en los muros cortos
        if eje == "y":
            for u0 in (-CX, CX):
                _marcador(F, u0)
    ca.objeto("rec_muros", [CREMA])
    COST.objeto("rec_costillas", [ESTR], 0.03, 3)
    co.objeto("rec_cojines", [COJIN, COJIN2], liso=True)
    vi.objeto("rec_vivos", [VIVO], liso=True)
    hx.objeto("rec_panal", [GOMA, COJIN2])
    lz.objeto("rec_muros_luz", [LUZ])
    zo.objeto("rec_zocalo", [VIVO], 0.02, 2)
    ar.objeto("rec_bocas", [COJIN2], liso=True)


def ca_costilla(F, u, z1):
    COST.barrido([F @ Vector((u, 7.3, 0.14)), F @ Vector((u, z1, 0.14))], rect(0.46, 0.28, 0.11, 5), up=F.to_3x3() @ Vector((0, 0, 1)))


SEG = {"0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd", "7": "abc", "8": "abcdefg"}


def _marcador(F, u0):
    cu, dt = Malla(), Malla()
    cu.caja_c((u0, 6.1, 0.25), (6.4, 1.9, 0.4), 0, F)

    def digito(u, z, t, d):
        for sg in SEG[d]:
            ox, oz, hz = {"a": (0, 1, 1), "g": (0, 0, 1), "d": (0, -1, 1), "b": (1, 0.5, 0), "c": (1, -0.5, 0), "f": (-1, 0.5, 0), "e": (-1, -0.5, 0)}[sg]
            dt.caja_c((u + ox * t * 0.5, z + oz * t, 0.46), (t * 0.9, 0.09, 0.02) if hz else (0.09, t * 0.9, 0.02), 0, F)
    for k, (du, d) in enumerate(((-2.5, "0"), (-1.7, "2"), (1.7, "1"), (2.5, "4"), (-0.65, "1"), (-0.2, "2"), (0.25, "3"), (0.7, "7"))):
        digito(u0 + du, 6.2, 0.5 if k < 4 else 0.26, d)
    cu.objeto("rec_marcador", [NEGRO], 0.06, 3)
    dt.objeto("rec_marcador_led", [DATOS])


def puertas():
    """El micromodulo de puerta del pasillo, en las cuatro bocas (se trae de pasillo_prototipo.blend)."""
    ruta = os.path.join(AQUI, "..", "pasillo", "pasillo_prototipo.blend")
    with bpy.data.libraries.load(ruta, link=False) as (src, dst):
        dst.collections = ["micro_puerta"]
    mp = dst.collections[0]
    # en el original, algunas piezas (mamparo, marco, neon, junta) tienen la malla desplazada a lo largo del pasillo:
    # en esta copia se devuelven a su sitio, alrededor del centro de las hojas
    for o in mp.all_objects:
        if o.type != "MESH" or o.name.startswith("choque"):
            continue
        for v in o.data.vertices:
            if v.co.y < -20:
                v.co.y += 33.69
            elif v.co.y < -6:
                v.co.y += 12.25 if "mamparo" in o.name else 12.4
            elif v.co.y > 6:
                v.co.y -= 12.4
    for o in list(mp.all_objects):
        if o.type == "LIGHT":
            mp.objects.unlink(o)
    for k, (x, y, a) in enumerate(((0, HY, 0), (0, -HY, math.pi), (HX, 0, -math.pi / 2), (-HX, 0, math.pi / 2))):
        e = bpy.data.objects.new("rec_puerta_%d" % k, None)
        e.instance_type = "COLLECTION"
        e.instance_collection = mp
        e.location = (x, y, 0)
        e.rotation_euler = (0, 0, a)
        a_col("puertas").objects.link(e)


# === jardin ====================================================================================================
def elip(x, y, e):
    return math.hypot(x / e[0], y / e[1])


def _norm(x0, x1, y0, y1, z=0.037):
    return (min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1), z)


def _caminos():
    """Paseos rectos: (x0, x1, y0, y1, z de arriba). El del estanque es eliptico y va aparte."""
    X0, X1, Y = ANILLO
    R = []
    for s in (-1, 1):
        R += [_norm(-2, 2, s * 12.9, s * HY),                    # del estanque a las bocas de proa y popa
              _norm(s * 9.2, s * X0, -1.7, 1.7),                 # del estanque al paseo de la cancha
              _norm(-X0, X0, s * 15.0, s * 17.0, 0.034),         # cruce de lado a lado del jardin central
              _norm(s * X0, s * 17, -Y, Y), _norm(s * 37, s * X1, -Y, Y),      # paseo de la cancha, lados largos
              _norm(s * X1, s * HX, -1.7, 1.7)]                  # a las bocas de los costados
        for t in (-1, 1):
            R += [_norm(s * 17, s * 37, t * 19, t * Y),          # paseo de la cancha, fondos
                  _norm(s * (CX - 1.5), s * (CX + 1.5), t * Y, t * HY)]       # del fondo de la cancha al muro
    return R


CAMINOS = _caminos()
HUECOS = [(-CX - SLOT_X, -CX + SLOT_X, -SLOT_Y, SLOT_Y), (CX - SLOT_X, CX + SLOT_X, -SLOT_Y, SLOT_Y)]


def en_rect(x, y, r):
    return r[0] <= x <= r[1] and r[2] <= y <= r[3]


def d_rect(x, y, r):
    return math.hypot(max(r[0] - x, 0.0, x - r[1]), max(r[2] - y, 0.0, y - r[3]))


def en_cancha(x, y):
    return abs(abs(x) - CX) < SLOT_X and abs(y) < SLOT_Y


def es_paseo(x, y):
    if any(en_rect(x, y, r) for r in CAMINOS):
        return True
    return elip(x, y, ESTANQUE) > 1.16 and elip(x, y, PASEO) < 1.0


def cama(x, y):
    """Tierra de jardin: ni paseo, ni cancha, ni estanque."""
    return abs(x) < HX and abs(y) < HY and elip(x, y, PASEO) > 1.0 and not en_cancha(x, y) and not any(en_rect(x, y, r) for r in CAMINOS)


def dist_borde(x, y):
    return min([(elip(x, y, PASEO) - 1.0) * 9] + [d_rect(x, y, r) for r in CAMINOS] + [d_rect(x, y, r) for r in HUECOS])


def altura(x, y):
    """Relieve del jardin."""
    e = elip(x, y, ESTANQUE)
    if e < 1.0:
        return -0.75 * (1 - e ** 4) - 0.1
    if e < 1.16:
        return -0.1 + (e - 1.0) * 1.2
    if es_paseo(x, y) or en_cancha(x, y):
        return 0.0
    # cerca del paseo, suave; luego, lomas
    d = min(dist_borde(x, y), 3.0)
    terron = min(1.0, d / 0.3) * (0.04 * noise.noise(Vector((x * 1.7, y * 1.7, 7))) + 0.022 * noise.noise(Vector((x * 3.4, y * 3.4, 9))))
    return 0.14 + min(1.0, d / 1.5) * (0.22 + 0.25 * noise.noise(Vector((x * 0.3, y * 0.3, 0)))) + 0.03 * noise.noise(Vector((x * 2, y * 2, 4))) + terron


def copia(nombre, me, pos, giro=0.0, esc=1.0, inc=(0, 0)):
    ob = bpy.data.objects.new(nombre, me)
    ob.location = pos
    ob.rotation_euler = (inc[0], inc[1], giro)
    ob.scale = (esc, esc, esc) if isinstance(esc, (int, float)) else esc
    a_col("jardin").objects.link(ob)
    return ob


# la cascada: (y, z) del agua en una cara; se repite espejada en la otra
CAIDA = [(-0.35, 6.25), (-1.15, 6.22), (-1.75, 4.35), (-2.5, 4.28), (-3.0, 2.45), (-3.75, 2.38), (-4.2, AGUA_Z + 0.02)]
ANCHOS = [1.5, 1.5, 1.9, 2.1, 2.5, 2.8, 3.2]


def jardin():
    with en("jardin"):
        terreno()
        cascada()
        mobiliario_jardin()
    vegetacion()


def terreno():
    paso = 0.2
    nx, ny = int(2 * HX / paso), int(2 * HY / paso)
    bm = bmesh.new()
    V = {}
    for i in range(nx + 1):
        for j in range(ny + 1):
            x, y = -HX + i * paso, -HY + j * paso
            V[i, j] = bm.verts.new((x, y, altura(x, y)))
    for i in range(nx):
        for j in range(ny):
            if en_cancha(-HX + (i + 0.5) * paso, -HY + (j + 0.5) * paso):
                continue
            f = bm.faces.new((V[i, j], V[i + 1, j], V[i + 1, j + 1], V[i, j + 1]))
            c = f.calc_center_median()
            f.material_index = 1 if elip(c.x, c.y, ESTANQUE) < 1.03 else 0
            f.smooth = True
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    ob = bpy.data.objects.new("jar_terreno", bpy.data.meshes.new("jar_terreno"))
    bm.to_mesh(ob.data)
    bm.free()
    ob.data.materials.append(TIERRA)
    ob.data.materials.append(GRAVA)
    scene.collection.objects.link(ob)
    # paseo de losas (poligono exacto, para que el canto salga limpio) con bordillo
    lo, bo = Malla(), Malla()
    n = 160
    A = [(ESTANQUE[0] * 1.16 * math.cos(2 * math.pi * k / n), ESTANQUE[1] * 1.16 * math.sin(2 * math.pi * k / n)) for k in range(n)]
    B = [(PASEO[0] * math.cos(2 * math.pi * k / n), PASEO[1] * math.sin(2 * math.pi * k / n)) for k in range(n)]
    for k in range(n):
        q = [A[k], B[k], B[(k + 1) % n], A[(k + 1) % n]]
        lo.solido([(x, y, -0.05) for x, y in q], [(x, y, 0.04) for x, y in q])
    for x0, x1, y0, y1, z in CAMINOS:
        lo.caja((x0, y0, -0.05), (x1, y1, z))
    # bordillo de los paseos rectos: en cada canto que da a tierra, un poco por el lado de la tierra
    for x0, x1, y0, y1, _z in CAMINOS:
        for (ax, ay), (bx, by), (nx_, ny_) in (((x0, y0), (x1, y0), (0, -1)), ((x1, y0), (x1, y1), (1, 0)), ((x1, y1), (x0, y1), (0, 1)), ((x0, y1), (x0, y0), (-1, 0))):
            m = max(1, int(math.hypot(bx - ax, by - ay) / 0.1))
            tramo = []
            for i in range(m + 1):
                px, py = ax + (bx - ax) * i / m, ay + (by - ay) * i / m
                ok = cama(px + nx_ * 0.12, py + ny_ * 0.12)
                if ok:
                    tramo.append((px + nx_ * 0.08, py + ny_ * 0.08, 0.1))
                if (not ok or i == m) and len(tramo) > 1:
                    bo.barrido([tramo[0], tramo[-1]], rect(0.16, 0.24, 0.05, 4))
                if not ok:
                    tramo = []
    for lado in ([p for p in A if p[1] > -5.35], [p for p in A if p[1] < -7.45]):      # cortado donde apoya el puente
        k0 = max(range(len(lado)), key=lambda k: math.dist(lado[k], lado[k - 1]))      # que el corte quede en los extremos
        bo.barrido([(x, y, 0.07) for x, y in lado[k0:] + lado[:k0]], rect(0.16, 0.16, 0.05, 4))

    def fuera(x, y):
        return not any(en_rect(x, y, r) for r in CAMINOS)
    tramo = []
    k0 = next(k for k in range(n) if not fuera(*B[k]) and fuera(*B[(k + 1) % n]))
    for k in range(k0 + 1, k0 + 1 + n):
        p = B[k % n]
        if fuera(*p):
            tramo.append((p[0], p[1], 0.1))
        elif tramo:
            bo.barrido(tramo, rect(0.16, 0.24, 0.05, 4))
            tramo = []
    lo.objeto("jar_paseo", [LOSA])
    bo.objeto("jar_bordillo", [BORDE], 0.008, 2)
    # agua
    ag = Malla()
    ag.prisma([(x / 1.16 * 1.03, y / 1.16 * 1.03) for x, y in A], AGUA_Z - 0.02, AGUA_Z)
    ag.objeto("jar_agua", [AGUA])
    solido((-HX, -HY, -0.3), (HX, HY, 0.0))
    for i in range(12):                                 # el estanque, en tiras
        y0, y1 = -9.5 + 19 * i / 12, -9.5 + 19 * (i + 1) / 12
        w = ESTANQUE[0] * math.sqrt(max(0.0, 1 - (max(abs(y0), abs(y1)) / 9.5) ** 2)) + 0.4
        if not -7.6 < (y0 + y1) / 2 < -5.2:             # por ahi cruza el puente
            solido((-w, y0, 0), (w, y1, 0.5), "jardin")


def suave_y(t):
    return t * t * (3 - 2 * t)


def lamina_agua(nombre, s, ancho_k, dz, sem, u0=0.0, desde=0, hasta=None, deriva=0.0):
    """Un chorro por el perfil CAIDA, de un punto (desde) a otro (hasta): rueda por los rellanos y cae en parabola.
    Al caer se ensancha, ondula mas y lleva su velocidad en la UV «caida»; deriva lo aparta de lado (los dedos)."""
    hasta = len(CAIDA) - 1 if hasta is None else hasta
    rn = random.Random(sem)
    linea, rel = [], 0.0
    for idx in range(desde, hasta):
        (y0, z0), (y1, z1) = CAIDA[idx], CAIDA[idx + 1]
        a0, a1 = ANCHOS[idx], ANCHOS[idx + 1]
        cae = z0 - z1 > 0.5
        m = 34 if cae else 10
        for k in range(m):
            t = k / m
            if cae:
                y, z = y0 + (y1 - y0) * t ** 0.6, z0 + (z1 - z0) * t ** 1.7
                r = min(1.0, math.sqrt(max(0.0, z0 - z) / 1.5))
            else:
                y, z = y0 + (y1 - y0) * t, z0 + (z1 - z0) * t
                r = rel * max(0.0, 1 - t * 4.0) * 0.3       # al caer al rellano bulle y luego se calma
            linea.append((y, z, a0 + (a1 - a0) * t, cae, r))
        if cae:
            rel = min(1.0, math.sqrt((z0 - z1) / 1.5))
    linea.append((*CAIDA[hasta], ANCHOS[hasta], True, 1.0))
    bm = bmesh.new()
    uv = bm.loops.layers.uv.verify()
    uv2 = bm.loops.layers.uv.new("caida")
    nu = max(6, int(40 * min(1.0, ancho_k * 1.4)))
    filas, v, prev = [], 0.0, None
    tira = rn.uniform(0.6, 1.4)                          # cada chorro abre su lamina a su manera
    for j, (y, z, a, cae, r) in enumerate(linea):
        if prev:
            v += math.hypot(y - prev[0], z - prev[1])
        prev = (y, z)
        dx = deriva * (j / (len(linea) - 1)) ** 1.4
        fila = []
        for i in range(nu + 1):
            u = i / nu * 2 - 1
            borde = 1 + (0.12 + 0.2 * r) * noise.noise(Vector((v * 1.6 * tira, sem, 5 * (u > 0))))
            x = u0 + dx + u * a * 0.5 * ancho_k * (1 + 0.32 * r) * borde
            on = noise.noise(Vector((x * 2.2, v * 0.6, sem))) * (0.08 + 0.16 * r) + noise.noise(Vector((x * 7, v * 1.4, sem + 3))) * (0.02 + 0.05 * r)
            labio = noise.noise(Vector((x * 1.4, 7.7, s))) * 0.16 + noise.noise(Vector((x * 4.5, 3.1, s))) * 0.04   # el borde no es recto
            yy = y - dz - (on if cae else on * 0.2) - labio
            zz = z + dz * 0.5 + (0 if cae else on * 0.35) - 0.05 * u * u + labio * (0.25 if cae else 0.9)
            fila.append((bm.verts.new((x, yy * s, zz)), (i / nu, v), (r, 0.0)))
        filas.append(fila)
    for f0, f1 in zip(filas[:-1], filas[1:]):
        for i in range(nu):
            q = (f0[i], f0[i + 1], f1[i + 1], f1[i])
            f = bm.faces.new([p[0] for p in q])
            f.smooth = True
            for lp, p in zip(f.loops, q):
                lp[uv].uv = p[1]
                lp[uv2].uv = p[2]
    ob = bpy.data.objects.new(nombre, bpy.data.meshes.new(nombre))
    bm.to_mesh(ob.data)
    bm.free()
    ob.data.uv_layers.active_index = 0
    ob.data.uv_layers[0].active_render = True
    ob.data.materials.append(CASCADA)
    scene.collection.objects.link(ob)


def mancha_espuma(c, rx, ry, z, alto=0.0, sem=0):
    bm = bmesh.new()
    col = bm.loops.layers.float_color.new("densidad")
    g = 24
    V, D = {}, {}
    for i in range(g + 1):
        for k in range(48):
            r_, a = i / g, 2 * math.pi * k / 48
            px, py = c[0] + rx * r_ * math.cos(a), c[1] + ry * r_ * math.sin(a)
            bulto = alto * (1 - r_) ** 1.5 * (0.55 + 0.9 * max(0.0, noise.noise(Vector((px * 2.5, py * 2.5, sem)))))
            V[i, k] = bm.verts.new((px, py, z + bulto))
            D[V[i, k]] = 0.78 * (1 - r_) ** 0.8
    for i in range(g):
        for k in range(48):
            q = [V[i, k], V[i + 1, k], V[i + 1, (k + 1) % 48], V[i, (k + 1) % 48]]
            f = bm.faces.new(q)
            for lp in f.loops:
                d = D[lp.vert]
                lp[col] = (d, d, d, 1)
    ob = bpy.data.objects.new("cas_espuma", bpy.data.meshes.new("cas_espuma"))
    bm.to_mesh(ob.data)
    bm.free()
    ob.data.materials.append(ESPUMA)
    scene.collection.objects.link(ob)


def cascada():
    piedras = [piedra([ROCA], k + 1, 5 if k < 3 else 4, 9 + k % 4, 0.75) for k in range(8)]
    lajas = [piedra([ROCA], k + 20, 5, 7, 0.45) for k in range(3)]
    r = random.Random(5)

    def pon(x, y, z, e, me=None, giro=None):
        copia("cas_piedra", me or r.choice(piedras), (x, y, z), r.uniform(0, 6.28) if giro is None else giro,
              e if isinstance(e, tuple) else (e * r.uniform(0.75, 1.3), e * r.uniform(0.75, 1.3), e * r.uniform(0.6, 1.2)),
              (r.uniform(-0.25, 0.25), r.uniform(-0.25, 0.25)))
    # nucleo: lo que se ve entre piedra y piedra
    for z, e in ((0.4, 2.7), (2.2, 2.2), (3.9, 1.6), (5.2, 1.0)):
        pon(0, 0, z, (e * 1.05, e * (0.95 if z < 3 else 0.8), 1.5), piedras[0], 0.0)
    # faldas: anillos de piedras que se estrechan hacia arriba, abiertos por el cauce
    for z, rx, ry, n, e in ((-0.15, 4.0, 3.9, 17, 1.0), (0.8, 3.5, 3.1, 14, 1.05), (1.9, 3.0, 2.6, 12, 1.0), (3.0, 2.5, 2.1, 10, 0.95),
                            (4.1, 2.0, 1.6, 9, 0.85), (5.2, 1.6, 1.15, 8, 0.75), (6.0, 1.25, 0.8, 7, 0.55)):
        for k in range(n):
            a = 2 * math.pi * (k + r.uniform(-0.25, 0.25)) / n
            x, y = rx * math.cos(a), ry * math.sin(a)
            lim = 1.15 + 0.17 * max(0.0, 5.5 - z) + e * 0.45
            if abs(x) < lim and abs(y) > 0.4:
                x = math.copysign(lim + r.uniform(0, 0.2), x)
            pon(x, y, z, e * r.choice((0.6, 0.8, 1.0, 1.0, 1.25, 1.45)))
    # rellanos del cauce: lajas bajo el agua, y pared de roca detras de cada salto
    for s in (-1, 1):
        for (y0, z0), (y1, z1), a, L in ((CAIDA[0], CAIDA[1], 1.5, 0), (CAIDA[2], CAIDA[3], 2.1, 1), (CAIDA[4], CAIDA[5], 2.8, 2)):
            for dx in (-0.36, 0.0, 0.38):
                pon(dx * a, -s * ((y0 + y1) / 2 + 0.05 + abs(dx) * 0.3), z0 - 0.34, (a * 0.36, 0.62, 0.8), lajas[L], r.uniform(-0.3, 0.3))
        for y, z, a in ((-1.1, 5.2, 1.4), (-2.3, 3.3, 1.9), (-3.2, 1.3, 2.6), (-3.1, 0.2, 3.0)):
            for dx in (-0.4, 0.0, 0.4):
                pon(dx * a, -s * (y + 0.42), z, (a * 0.34, 0.55, 1.1))
        # cantos sueltos donde rompe el agua
        for _ in range(9):
            pon(r.uniform(-2.6, 2.6), -s * r.uniform(-5.6, -4.5), AGUA_Z - 0.12, r.uniform(0.16, 0.42))
    # agua: cada cara con sus chorros, nada centrado ni repetido
    #   (ancho, separacion de la roca, x, desde, hasta): principal, capa de detras, hilillo y chorro secundario
    CHORROS = {1: ((0.72, 0.0, PRINCIPAL[1], 0, None), (0.5, 0.07, PRINCIPAL[1] + 0.12, 0, None), (0.12, 0.02, 0.62, 0, None),
                   (0.3, 0.03, 0.98, 2, None)),
               -1: ((0.64, 0.0, PRINCIPAL[-1], 0, None), (0.46, 0.07, PRINCIPAL[-1] - 0.1, 0, None), (0.1, 0.02, -0.6, 0, None),
                    (0.3, 0.03, -1.0, 4, None))}
    for s in (1, -1):
        for k, (an, dz, u0, de, ha) in enumerate(CHORROS[s]):
            lamina_agua("cas_lamina", s, an, dz, 11.0 * k + 3 * s, u0, de, ha)
        # dedos: hilos sueltos que se escapan por los cantos del chorro principal en cada caida
        an, _dz, u0, _de, _ha = CHORROS[s][0]
        for idx in (1, 3, 5):
            mitad = ANCHOS[idx] * 0.5 * an
            for lado in (-1, 1):
                for _ in range(r.randint(1, 3)):
                    lamina_agua("cas_dedo", s, r.uniform(0.03, 0.08), r.uniform(0.0, 0.05), r.uniform(0, 99),
                                u0 + lado * (mitad - r.uniform(0.0, 0.15)), idx, idx + 1, lado * r.uniform(0.08, 0.3))
        px = PRINCIPAL[s]
        mancha_espuma((px, -4.45 * s), 2.4, 1.6, AGUA_Z + 0.012, 0.22, 1 + s)
        mancha_espuma((px + 0.1, -2.0 * s), 0.75, 0.3, 4.36, 0.06, 2 + s)     # en el rellano, sin asomar por el borde
        mancha_espuma((px - 0.1, -3.25 * s), 1.0, 0.3, 2.48, 0.07, 3 + s)
        for (cx, cy, cz), esc in (((px, -4.5 * s, AGUA_Z + 0.5), (2.6, 1.5, 0.9)), ((px, -3.45 * s, 2.8), (1.6, 0.8, 0.6)),
                                  ((px, -2.2 * s, 4.6), (1.2, 0.6, 0.5))):
            bpy.ops.mesh.primitive_cube_add(location=(cx, cy, cz))
            ni = bpy.context.active_object
            ni.name = "cas_niebla"
            ni.scale = esc
            ni.data.materials.append(NIEBLA)
            ni.visible_shadow = False
    # gotas: trazos finos (la gota se ve estirada por su velocidad), muchos y pequenos; tres tandas que se alternan
    for tanda in range(3):
        go = bmesh.new()
        for s in (1, -1):
            px = PRINCIPAL[s]
            for (yb, zb, w, n) in ((-4.3, AGUA_Z, 1.5, 900), (-3.1, 2.42, 1.1, 340), (-1.85, 4.32, 0.8, 260)):
                for _ in range(n):
                    d = abs(r.gauss(0, 0.32))
                    rad = r.uniform(0.002, 0.007)
                    largo = r.uniform(3.0, 9.0)
                    gira = Matrix.Rotation(r.uniform(-0.5, 0.5), 4, "X") @ Matrix.Rotation(r.uniform(-0.5, 0.5), 4, "Y")
                    bmesh.ops.create_icosphere(go, subdivisions=1, radius=rad, matrix=Matrix.Translation(
                        (px + r.gauss(0, w * 0.5), s * (yb + r.gauss(-0.05, 0.25)), zb + d)) @ gira @ Matrix.Diagonal((1, 1, largo, 1)))
        me = bpy.data.meshes.new("cas_gotas_%d" % tanda)
        go.to_mesh(me)
        go.free()
        me.materials.append(ESPUMA_GOTA)
        ob = bpy.data.objects.new("cas_gotas_%d" % tanda, me)
        scene.collection.objects.link(ob)
        for fr in range(1, 241):
            ob.hide_render = ob.hide_viewport = (fr % 3) != tanda
            ob.keyframe_insert("hide_render", frame=fr)
            ob.keyframe_insert("hide_viewport", frame=fr)
    # burbujas bajo el agua donde rompe el chorro
    bu = bmesh.new()
    for s in (1, -1):
        for _ in range(500):
            a, q = r.uniform(0, 6.28), abs(r.gauss(0, 0.8))
            bmesh.ops.create_icosphere(bu, subdivisions=1, radius=r.uniform(0.004, 0.018), matrix=Matrix.Translation(
                (PRINCIPAL[s] + q * 1.4 * math.cos(a), s * (-4.45 + q * 0.8 * math.sin(a)), AGUA_Z - r.uniform(0.02, 0.35))))
    me = bpy.data.meshes.new("cas_burbujas")
    bu.to_mesh(me)
    bu.free()
    me.materials.append(ESPUMA_GOTA)
    ob = bpy.data.objects.new("cas_burbujas", me)
    scene.collection.objects.link(ob)
    # lo sintetico: canal de acero con vertedero y luz en lo alto, tubos con abrazaderas y focos bajo el agua
    mt, lz, ng = Malla(), Malla(), Malla()
    mt.caja_c((0, 0, 6.05), (1.7, 0.95, 0.2))
    for sx in (-1, 1):
        mt.caja_c((sx * 0.88, 0, 6.25), (0.1, 1.0, 0.5))
        mt.cilindro((sx * 1.15, 0.0, 0.0), (sx * 1.15, 0.0, 6.35), 0.11, 16)
        mt.barrido(redondea([(sx * 1.15, 0, 6.2), (sx * 1.15, 0, 6.75), (sx * 0.4, 0, 6.75), (sx * 0.4, 0, 6.35)], 0.22, 8), circulo(0.11, 16), up=(0, 1, 0))
        for z in (5.9, 6.5):
            mt.cilindro((sx * 1.15, 0, z - 0.04), (sx * 1.15, 0, z + 0.04), 0.15, 16)
    for s in (-1, 1):
        mt.barrido([(-0.85, s * 0.5, 6.42), (0.85, s * 0.5, 6.42)], rect(0.12, 0.16))
        lz.caja_c((0, s * 0.57, 6.34), (1.5, 0.025, 0.03))
        for x in (-2.2, -1.1, 1.1, 2.2):
            mt.cilindro((x, s * 5.6, -0.62), (x, s * 5.5, -0.5), 0.14, 14)
            lz.cilindro((x, s * 5.5, -0.5), (x, s * 5.485, -0.485), 0.11, 14)
    for k in range(16):                                 # focos del borde del estanque, en la pared de dentro
        a = 2 * math.pi * (k + 0.5) / 16
        lz.caja_c((5.75 * math.cos(a), 9.1 * math.sin(a), AGUA_Z - 0.14), (0.22, 0.22, 0.04))
    mt.objeto("cas_metal", [METAL], 0.02, 3)
    lz.objeto("cas_luces", [LUZ_AGUA])
    solido((-3.6, -3.8, 0), (3.6, 3.8, 6.5), "jardin")
    # piedras del borde y del jardin
    for k in range(74):
        a = 2 * math.pi * k / 74 + r.uniform(-0.03, 0.03)
        x, y = ESTANQUE[0] * 0.985 * math.cos(a), ESTANQUE[1] * 0.985 * math.sin(a)
        if abs(y + 6.4) < 1.25:
            continue
        pon(x, y, -0.02, r.uniform(0.22, 0.36))
    for _ in range(150):
        for _t in range(40):
            x, y = r.uniform(-HX, HX), r.uniform(-HY, HY)
            e = r.choice((0.2, 0.3, 0.45, 0.7))
            if cama(x, y) and dist_borde(x, y) > e * 1.45 + 0.25 and abs(x) < HX - e * 1.5 - 0.6 and abs(y) < HY - e * 1.5 - 0.6:
                pon(x, y, altura(x, y) + 0.02, e)
                break
    for _ in range(110):                                # cantos del fondo
        a, q = r.uniform(0, 6.28), math.sqrt(r.uniform(0.25, 0.9))
        x, y = 6 * q * math.cos(a), 9.5 * q * math.sin(a)
        pon(x, y, altura(x, y), r.uniform(0.08, 0.22), piedras[r.randint(3, 7)])


ESPUMA_GOTA = mat("gotas", (0.82, 0.9, 0.94), 0.1, alfa=0.45)


def mobiliario_jardin():
    ba, mt, lz = Malla(), Malla(), Malla()
    # puente curvo de bambu sobre el estanque, delante de la cascada (y = -6,4)
    yc, W, n = -6.4, 6.0, 44

    def zp(x):
        return 0.05 + 0.75 * (1 - (x / W) ** 2)
    for i in range(n):
        x = -W + 2 * W * (i + 0.5) / n
        ang = math.atan(-1.5 * x / W ** 2)
        ba.caja_c((0, 0, 0), (2 * W / n - 0.025, 1.9, 0.06), 0, Matrix.Translation((x, yc, zp(x))) @ Matrix.Rotation(-ang, 4, "Y"))
        solido((x - 0.15, yc - 0.95, zp(x) - 0.2), (x + 0.15, yc + 0.95, zp(x) + 0.03), "jardin")
    for sy in (-1, 1):
        linea = [(-W + 2 * W * i / 30, yc + sy * 0.9, 0) for i in range(31)]
        ba.barrido([(x, y, zp(x) - 0.14) for x, y, _ in linea], rect(0.12, 0.22), up=(0, 0, 1))
        ba.barrido([(x, y, zp(x) + 1.0) for x, y, _ in linea], circulo(0.045, 10), up=(0, 0, 1))
        ba.barrido([(x, y, zp(x) + 0.55) for x, y, _ in linea], circulo(0.025, 8), up=(0, 0, 1))
        lz.barrido([(x, yc + sy * 0.82, zp(x) + 0.04) for x, y, _ in linea], rect(0.03, 0.02), up=(0, 0, 1))
        for i in range(0, 31, 3):
            x, y, _ = linea[i]
            ba.cilindro((x, y, zp(x) - 0.2), (x, y, zp(x) + 1.0), 0.04, 10)
            mt.cilindro((x, y, zp(x) + 0.96), (x, y, zp(x) + 1.04), 0.055, 10)
    # bancos curvos contra los parterres, mirando al agua
    for a0 in (28, 58, 122, 152, 208, 238, 302, 332):
        arco = [math.radians(a0 + d) for d in range(-6, 7, 1)]

        def pt(a, k, z):
            return ((PASEO[0] - k) * math.cos(a), (PASEO[1] - k) * math.sin(a), z)
        for j in range(4):
            ba.barrido([pt(a, 0.3 + 0.13 * j, 0.46) for a in arco], rect(0.11, 0.05), up=(0, 0, 1))
        for j in range(3):
            ba.barrido([pt(a, 0.2 - 0.03 * j, 0.62 + 0.13 * j) for a in arco], rect(0.04, 0.1), up=(0, 0, 1))
        for a in (arco[1], arco[6], arco[-2]):
            mt.barrido([pt(a, 0.14, 0.95), pt(a, 0.26, 0.43), pt(a, 0.72, 0.43)], rect(0.06, 0.05), up=(-math.sin(a), math.cos(a), 0))
            mt.cilindro(pt(a, 0.28, 0.0), pt(a, 0.28, 0.45), 0.035, 10)
            mt.cilindro(pt(a, 0.66, 0.0), pt(a, 0.66, 0.45), 0.035, 10)
        p = [pt(a, k, 0) for a in arco for k in (0.15, 0.75)]
        solido((min(q[0] for q in p), min(q[1] for q in p), 0), (max(q[0] for q in p), max(q[1] for q in p), 0.5), "jardin")
    # balizas de luz
    for k in range(24):
        a = 2 * math.pi * (k + 0.5) / 24
        x, y = (PASEO[0] + 0.28) * math.cos(a), (PASEO[1] + 0.28) * math.sin(a)
        if abs(y) < 2.1 or abs(x) < 2.3:
            continue
        mt.cilindro((x, y, 0), (x, y, 0.7), 0.06, 14)
        lz.cilindro((x, y, 0.7), (x, y, 0.82), 0.055, 14)
        mt.cilindro((x, y, 0.82), (x, y, 0.87), 0.085, 14)
    for s in (-1, 1):
        for y in (13.9, 18.4, 21.8, 25.2):
            for t in (-1, 1):
                x, yy = t * 2.4, s * y
                mt.cilindro((x, yy, 0), (x, yy, 0.7), 0.06, 14)
                lz.cilindro((x, yy, 0.7), (x, yy, 0.82), 0.055, 14)
                mt.cilindro((x, yy, 0.82), (x, yy, 0.87), 0.085, 14)
    ba.objeto("jar_bambu", [BAMBU], 0.012, 2)
    mt.objeto("jar_metal", [METAL], 0.008, 2)
    lz.objeto("jar_luces", [LUZ])


def vegetacion():
    r = random.Random(11)
    P = {
        "palma": [palmera([H_PALMA, CORTEZA, TALLO, CORTE_PALMA], s, a) for s, a in ((1, 4.6), (2, 5.8))],
        "arbol": [arbol([H_OSC, CORTEZA], s, a) for s, a in ((3, 5.2), (8, 6.0))],
        "bambu": [bambu([H_CLARA, CANA], s) for s in (1, 2)],
        "platanera": [platanera([H_PLATANO, TALLO], 1, 1.5), platanera([H_RAYADA, TALLO], 2, 1.0)],
        "monstera": [monstera([H_MONSTERA, TALLO], s) for s in (1, 2)],
        "helecho": [helecho([H_MED, TALLO], s) for s in (1, 2)] + [helecho([H_CLARA, TALLO], 3)],
        "flores": [flores([H_MED, TALLO, p, CENTRO], s) for s, p in enumerate(PETALOS)],
        "hierba": [hierba([H_HIERBA], s) for s in (1, 2, 3)],
        "enredadera": [enredadera([H_MED, TALLO], s) for s in (1, 2)] + [enredadera([H_CLARA, TALLO], 3, 1.6)],
    }
    nen = [nenufar([H_MED, TALLO, p], s) for s, p in ((1, PETALOS[0]), (2, PETALOS[1]))]
    rejilla = {}

    def libre(x, y, margen=0.35):
        return cama(x, y) and abs(x) < HX - 0.6 and abs(y) < HY - 0.6 and dist_borde(x, y) > max(0.35, margen)

    def cerca(x, y, sep):
        cx, cy = int(x // 3.5), int(y // 3.5)
        return any((x - a) ** 2 + (y - b) ** 2 < max(sep, c) ** 2 for i in (-1, 0, 1) for j in (-1, 0, 1) for a, b, c in rejilla.get((cx + i, cy + j), ()))

    def reparte(tipo, n, sep, e0, e1, margen=0.0):
        for _ in range(n):
            for _t in range(80):
                x, y = r.uniform(-HX, HX), r.uniform(-HY, HY)
                if not libre(x, y, margen) or cerca(x, y, sep):
                    continue
                rejilla.setdefault((int(x // 3.5), int(y // 3.5)), []).append((x, y, sep))
                copia("veg_" + tipo, r.choice(P[tipo]), (x, y, altura(x, y) - 0.04), r.uniform(0, 6.28), r.uniform(e0, e1))
                if sep > 1.3:
                    solido((x - 0.25, y - 0.25, 0), (x + 0.25, y + 0.25, 3), "jardin")
                break
    reparte("arbol", 30, 3.4, 0.85, 1.1, 1.7)
    reparte("palma", 34, 2.4, 0.85, 1.15, 1.0)
    reparte("bambu", 46, 1.5, 0.75, 1.05, 0.8)
    for k in rejilla:
        rejilla[k] = [(a, b, 0.75) for a, b, c in rejilla[k]]
    reparte("platanera", 170, 0.8, 0.8, 1.3, 0.4)
    reparte("monstera", 250, 0.65, 0.8, 1.35, 0.3)
    reparte("helecho", 520, 0.5, 0.6, 1.1, 0.25)
    reparte("flores", 450, 0.4, 0.8, 1.3, 0.15)
    rejilla.clear()
    reparte("hierba", 7000, 0.12, 0.7, 1.4)
    # orla entre el estanque y el paseo
    for k in range(190):
        a = r.uniform(0, 6.28)
        q = r.uniform(1.07, 1.12)
        x, y = 6 * q * math.cos(a), 9.5 * q * math.sin(a)
        if abs(y + 6.4) < 1.25:
            continue
        t = r.choices(("hierba", "helecho", "flores"), (6, 2, 2))[0]
        copia("veg_orla", r.choice(P[t]), (x, y, 0.02), r.uniform(0, 6.28), r.uniform(0.5, 0.8))
    for _ in range(26):
        for _t in range(30):
            a, q = r.uniform(0, 6.28), r.uniform(0.72, 0.93)
            x, y = 6 * q * math.cos(a), 9.5 * q * math.sin(a)
            if abs(x) > 2.6 and abs(y + 6.4) > 1.6:
                copia("veg_nenufar", r.choice(nen), (x, y, AGUA_Z + 0.005), r.uniform(0, 6.28), r.uniform(0.8, 1.4))
                break
    # la roca de la cascada, tapizada: se lanza un rayo para apoyar cada planta en la piedra
    bpy.context.view_layer.update()
    dep = bpy.context.evaluated_depsgraph_get()
    hechas = 0
    for _ in range(1500):
        x, y = r.uniform(-4.4, 4.4), r.uniform(-4.2, 4.2)
        if abs(x) < 1.75 and abs(y) > 0.3 or abs(x) < 1.35:
            continue
        ok, p, n, _i, ob, _m = scene.ray_cast(dep, Vector((x, y, 9)), Vector((0, 0, -1)))
        if not ok or not ob.name.startswith("cas_piedra") or n.z < 0.45 or p.z < 0.2:
            continue
        t = r.choices(("helecho", "monstera", "flores", "hierba", "platanera"), (8, 3, 3, 7, 0.7))[0]
        copia("veg_roca", r.choice(P[t]), p - Vector((0, 0, 0.04)), r.uniform(0, 6.28), r.uniform(0.45, 0.85))
        if r.random() < 0.28 and p.z > 1.5:
            a = math.atan2(y, x)
            copia("veg_cuelga", r.choice(P["enredadera"]), p + Vector((0.25 * math.cos(a), 0.25 * math.sin(a), 0.05)), a + 1.57, r.uniform(0.6, 0.95))
        hechas += 1
        if hechas > 130:
            break
    # jardineras colgadas del anillo del sol y de las cuadernas
    for k in range(14):
        a = 2 * math.pi * (k + 0.5) / 14
        for _ in range(2):
            copia("veg_colgante", r.choice(P["enredadera"]), (6.2 * math.cos(a), 9.5 * math.sin(a), 12.1), r.uniform(0, 6.28), r.uniform(1.0, 1.5))


# === canchas: en coordenadas de su hueco (x +-10, y +-19), con x = +10 hacia el muro de fuera ==================
class Pista:
    """Suelo, lineas y enseres de un hueco, llevado a su sitio con T."""

    def __init__(self, nombre, lado):
        self.n, self.lado = nombre + ("_i" if lado < 0 else "_d"), lado
        self.s, self.l, self.b, self.m, self.r, self.x = (Malla() for _ in range(6))
        self.T = Matrix.Translation((lado * CX, 0, 0)) @ Matrix.Rotation(0 if lado > 0 else math.pi, 4, "Z")

    def suelo(self, x, y, mi, z=0.0, cx=0.0, cy=0.0):
        self.s.caja((cx - x, cy - y, -0.2), (cx + x, cy + y, z), mi)

    def linea(self, pts, mi=0, w=0.05, cerrada=False):
        self.l.barrido([(x, y, 0.016 + 0.0008 * mi) for x, y in pts], rect(w, 0.006), closed=cerrada, mi=mi)

    def rectangulo(self, x, y, mi=0, w=0.05):
        self.linea([(-x, -y), (x, -y), (x, y), (-x, y)], mi, w, True)

    def arco(self, cx, cy, r, a0, a1, mi=0, w=0.05, n=40):
        self.linea([(cx + r * math.cos(math.radians(a0 + (a1 - a0) * k / n)), cy + r * math.sin(math.radians(a0 + (a1 - a0) * k / n))) for k in range(n + 1)], mi, w)

    def red(self, o, u, v, nu, nv, mat_red=None, r=0.006):
        """Red de hilos: del punto o, con los lados u y v."""
        o, u, v = Vector(o), Vector(u), Vector(v)
        bm = bmesh.new()
        V = [[bm.verts.new(o + u * (i / nu) + v * (j / nv)) for j in range(nv + 1)] for i in range(nu + 1)]
        for i in range(nu):
            for j in range(nv):
                bm.faces.new((V[i][j], V[i + 1][j], V[i + 1][j + 1], V[i][j + 1]))
        me = bpy.data.meshes.new("red")
        bm.to_mesh(me)
        bm.free()
        ob = bpy.data.objects.new("can_%s_red" % self.n, me)
        me.materials.append(mat_red or RED)
        md = ob.modifiers.new("hilos", "WIREFRAME")
        md.thickness = r * 2
        md.use_even_offset = False
        ob.matrix_world = self.T
        scene.collection.objects.link(ob)

    def choque(self, lo, hi):
        a, b = self.T @ Vector(lo), self.T @ Vector(hi)
        solido([min(a[i], b[i]) for i in range(3)], [max(a[i], b[i]) for i in range(3)], "cancha_" + self.n)

    def cerrar(self, suelos, extra=(METAL, GOMA, BLANCO, NARANJA, TELA_R)):
        bmesh.ops.remove_doubles(self.l.bm, verts=self.l.bm.verts, dist=1e-5)
        for nom, m, mats, bis in (("suelo", self.s, suelos, 0), ("lineas", self.l, [BLANCO, AMAR, ROJO, AZUL_L], 0), ("bambu", self.b, [BAMBU], 0.015),
                                  ("enseres", self.m, list(extra), 0.012), ("vidrio", self.r, [VIDRIO], 0), ("cojines", self.x, [COJIN2, TELA_R, NARANJA, AMAR], 0)):
            if not m.bm.faces:
                m.bm.free()
                continue
            ob = m.objeto("can_%s_%s" % (self.n, nom), mats, bis, 2, liso=nom == "cojines")
            ob.matrix_world = self.T

    # --- enseres -------------------------------------------------------------------------------------------
    def porteria(self, y, sg):
        for x in (-1.5, 1.5):
            self.m.cilindro((x, y, 0), (x, y, 2.04), 0.05, 14, 2)
            self.m.barrido([(x, y, 2.0), (x, y + sg * 0.8, 2.0), (x, y + sg * 1.1, 0.04), (x, y, 0.04)], circulo(0.025, 8), up=(1, 0, 0), mi=2)
        self.m.cilindro((-1.55, y, 2.0), (1.55, y, 2.0), 0.05, 14, 2)
        for a, b in (((-1.5, y + sg * 1.1, 0.04), (0, -sg * 0.3, 1.96)),):
            self.red(a, (3, 0, 0), b, 26, 18)
        self.red((-1.5, y, 2.0), (3, 0, 0), (0, sg * 0.8, 0), 26, 7)
        for x in (-1.5, 1.5):
            self.red((x, y, 0.04), (0, sg * 0.95, 0), (0, 0, 1.96), 8, 18)

    def canasta(self, y, sg, atras=0.9):
        """Poste acolchado fuera de la linea, brazo, tablero de cristal y aro. y: la linea de fondo."""
        yb = y - sg * 1.2                                  # plano del tablero
        yp = y + sg * atras
        self.x_caja((0, yp, 1.0), (0.6, 0.6, 2.0), 1)
        self.m.caja_c((0, yp, 1.6), (0.26, 0.26, 3.2))
        for dz in (0.0, 0.5):
            self.m.barrido([(0, yp, 2.8 + dz), (0, yb + sg * 0.08, 3.15 + dz)], rect(0.12, 0.12))
        self.r.caja_c((0, yb, 3.425), (1.8, 0.04, 1.05))
        for a, b in ((1.84, 1.09), (0.61, 0.47)):
            z0 = 3.425 if a > 1 else 3.3
            self.m.barrido([(-a / 2, yb, z0 - b / 2), (a / 2, yb, z0 - b / 2), (a / 2, yb, z0 + b / 2), (-a / 2, yb, z0 + b / 2)], rect(0.05, 0.05), up=(0, 1, 0),
                           mi=2, closed=True)
        cy = yb - sg * 0.375
        self.m.barrido([(0.23 * math.cos(a), cy + 0.23 * math.sin(a), 3.05) for a in (2 * math.pi * k / 28 for k in range(28))], circulo(0.014, 8), closed=True, mi=3)
        self.m.caja_c((0, yb - sg * 0.09, 3.05), (0.16, 0.16, 0.06), 3)
        bm = bmesh.new()
        vs = [[bm.verts.new((rr * math.cos(2 * math.pi * k / 14), cy + rr * math.sin(2 * math.pi * k / 14), 3.04 - 0.09 * j)) for k in range(14)]
              for j, rr in enumerate((0.225, 0.2, 0.175, 0.155, 0.145))]
        for j in range(4):
            for k in range(14):
                bm.faces.new((vs[j][k], vs[j][(k + 1) % 14], vs[j + 1][(k + 1) % 14], vs[j + 1][k]))
        me = bpy.data.meshes.new("aro_red")
        bm.to_mesh(me)
        bm.free()
        me.materials.append(RED)
        ob = bpy.data.objects.new("can_%s_aro" % self.n, me)
        md = ob.modifiers.new("hilos", "WIREFRAME")
        md.thickness = 0.01
        ob.matrix_world = self.T
        scene.collection.objects.link(ob)
        self.choque((-0.3, yp - 0.3, 0), (0.3, yp + 0.3, 3.2))

    def x_caja(self, c, s, mi=0):
        cojin(self.x, c, s, radio=0.08, mi=mi)

    def red_central(self, medio, alto, bajo, centro=None):
        """Red a lo ancho, en y = 0: postes, cinta y malla."""
        for x in (-medio, medio):
            self.m.cilindro((x, 0, 0), (x, 0, alto + 0.06), 0.05, 16)
            if bajo > 0.5:
                self.x_caja((x, 0, 1.0), (0.26, 0.26, 1.9), 1)
            self.m.cilindro((x, 0, 0), (x, 0, 0.04), 0.16, 16)
            self.choque((x - 0.15, -0.15, 0), (x + 0.15, 0.15, alto))
        c = centro or alto
        pts = [(-medio + 2 * medio * k / 24, 0, c + (alto - c) * abs(k / 12 - 1) ** 1.6) for k in range(25)]
        self.m.barrido(pts, rect(0.03, 0.07), mi=2)
        self.red((-medio, 0, bajo), (2 * medio, 0, 0), (0, 0, c - bajo), int(medio * 20), max(6, int((c - bajo) * 10)), RED_OSC if bajo < 0.5 else RED)
        if bajo > 0.5:
            self.m.barrido([(-medio, 0, bajo), (medio, 0, bajo)], rect(0.03, 0.05), mi=2)
        elif centro:
            self.m.caja_c((0, 0, c / 2), (0.05, 0.02, c), 2)
        self.choque((-medio, -0.05, 0), (medio, 0.05, alto))

    def silla_juez(self, x):
        for dx in (-0.35, 0.35):
            for dy in (-0.35, 0.35):
                self.m.cilindro((x + dx * 1.3, dy * 1.3, 0), (x + dx * 0.8, dy * 0.8, 1.8), 0.03, 10)
        for k in range(5):
            z = 0.3 * (k + 1)
            q = 0.35 * (1.3 - 0.5 * z / 1.8)
            self.m.cilindro((x - q, -q, z), (x - q, q, z), 0.022, 8)
        self.b.caja_c((x, 0, 1.82), (0.6, 0.6, 0.05))
        self.x_caja((x, 0, 1.9), (0.5, 0.5, 0.1))
        self.x_caja((x + 0.26, 0, 2.2), (0.1, 0.5, 0.5))
        self.choque((x - 0.5, -0.5, 0), (x + 0.5, 0.5, 1.8))

    def balones(self, x, y, mi, r_=0.12):
        """Carro de balones."""
        for dx in (-0.35, 0.35):
            for dy in (-0.6, 0.6):
                self.m.cilindro((x + dx, y + dy, 0.05), (x + dx, y + dy, 0.95), 0.02, 8)
        for z in (0.2, 0.55, 0.9):
            self.m.barrido([(x - 0.35, y - 0.6, z), (x + 0.35, y - 0.6, z), (x + 0.35, y + 0.6, z), (x - 0.35, y + 0.6, z)], circulo(0.014, 8), closed=True)
            for i in range(4):
                for j in (-1, 1):
                    bmesh.ops.create_icosphere(self.x.bm, subdivisions=3, radius=r_, matrix=Matrix.Translation((x + j * 0.17, y - 0.42 + 0.28 * i, z + r_ - 0.02)))
        self.x.bm.faces.ensure_lookup_table()
        for f in self.x.bm.faces:
            if (f.calc_center_median() - Vector((x, y, 0.6))).length < 0.95:
                f.material_index = mi
        self.choque((x - 0.4, y - 0.65, 0), (x + 0.4, y + 0.65, 1))


def futbol(p):
    p.suelo(10, 19, 1)
    p.suelo(8.5, 16, 0, 0.012)
    p.rectangulo(8.5, 16, 0, 0.08)
    p.linea([(-8.5, 0), (8.5, 0)], 0, 0.08)
    p.arco(0, 0, 3, 0, 360, 0, 0.08, 64)
    for sg in (-1, 1):
        y = sg * 16
        p.arco(-1.5, y, 6, 180, 180 - sg * -90 if sg < 0 else 270, 0, 0.08)
        p.arco(1.5, y, 6, 0 if sg < 0 else 360, 90 if sg < 0 else 270, 0, 0.08)
        p.linea([(-1.5, y - sg * 6), (1.5, y - sg * 6)], 0, 0.08)
        for d in (6, 10):
            p.arco(0, y - sg * d, 0.05, 0, 360, 0, 0.1, 12)
        for x in (-8.5, 8.5):
            p.arco(x, y, 0.25, 0, 360, 0, 0.06, 16)
        p.porteria(y, sg)
        p.red((-9.9, sg * 18.6, 0.1), (19.8, 0, 0), (0, 0, 5.0), 130, 34, RED_OSC, 0.008)
        for x in (-9.9, -3.3, 3.3, 9.9):
            p.m.cilindro((x, sg * 18.6, 0), (x, sg * 18.6, 5.15), 0.05, 12)
        p.m.cilindro((-9.9, sg * 18.6, 5.1), (9.9, sg * 18.6, 5.1), 0.04, 10)
    p.balones(9.5, 8, 0)
    p.cerrar([VERDE_P, GRIS_P])


def lineas_basket(p, mi=0):
    X, Y = 7.5, 14.0
    p.rectangulo(X, Y, mi)
    p.linea([(-X, 0), (X, 0)], mi)
    p.arco(0, 0, 1.8, 0, 360, mi, n=48)
    for sg in (-1, 1):
        yb, cy = sg * Y, sg * (Y - 1.575)
        p.linea([(-2.45, yb), (-2.45, yb - sg * 5.8), (2.45, yb - sg * 5.8), (2.45, yb)], mi)
        p.arco(0, yb - sg * 5.8, 1.8, 0, 360, mi)
        a = math.degrees(math.asin(6.6 / 6.75))
        ya = cy - sg * 6.75 * math.cos(math.radians(a))
        pts = [(-6.6, yb), (-6.6, ya)] + [(6.75 * math.sin(math.radians(t)), cy - sg * 6.75 * math.cos(math.radians(t))) for t in
                                         [-a + 2 * a * k / 48 for k in range(1, 48)]] + [(6.6, ya), (6.6, yb)]
        p.linea(pts, mi)


def baloncesto(p):
    p.suelo(10, 19, 1)
    p.suelo(7.5, 14, 0, 0.012)
    for sg in (-1, 1):
        p.s.caja((-2.45, min(sg * 14, sg * 8.2), 0), (2.45, max(sg * 14, sg * 8.2), 0.0135), 1)
        p.canasta(sg * 14, sg)
    p.s.prisma([(1.8 * math.cos(2 * math.pi * k / 48), 1.8 * math.sin(2 * math.pi * k / 48)) for k in range(48)], 0, 0.0135, 1)
    lineas_basket(p)
    p.balones(9.2, 9, 2)
    banquillos(p)
    p.cerrar([PARQUE, TERRA_P])


def banquillos(p):
    for sg in (-1, 1):
        for k in range(5):
            y = sg * (3 + 0.6 * k)
            p.x_caja((9.2, y, 0.45), (0.5, 0.54, 0.14), 0)
            p.x_caja((9.48, y, 0.78), (0.12, 0.54, 0.5), 0)
        p.m.barrido([(9.25, sg * 2.7, 0.35), (9.25, sg * 5.7, 0.35)], rect(0.1, 0.06))
        for y in (3, 4.2, 5.4):
            p.m.cilindro((9.25, sg * y, 0), (9.25, sg * y, 0.36), 0.04, 10)
        p.choque((8.95, min(sg * 2.7, sg * 5.7), 0), (9.55, max(sg * 2.7, sg * 5.7), 0.9))


def tenis(p):
    p.suelo(10, 19, 1)
    p.suelo(5.485, 11.885, 0, 0.012)
    p.rectangulo(5.485, 11.885)
    for x in (-4.115, 4.115):
        p.linea([(x, -11.885), (x, 11.885)])
    for y in (-6.4, 6.4):
        p.linea([(-4.115, y), (4.115, y)])
    p.linea([(0, -6.4), (0, 6.4)])
    for sg in (-1, 1):
        p.linea([(0, sg * 11.885), (0, sg * 11.6)])
    p.red_central(6.4, 1.07, 0.05, 0.914)
    p.silla_juez(7.3)
    banquillos(p)
    p.balones(9.4, -9, 3, 0.05)
    p.cerrar([AZUL_P, VERDE_P])


def lineas_voley(p, mi=0):
    p.rectangulo(4.5, 9, mi)
    p.linea([(-4.5, 0), (4.5, 0)], mi)
    for y in (-3, 3):
        p.linea([(-4.5, y), (4.5, y)], mi)


def voley(p):
    p.suelo(10, 19, 1)
    p.suelo(4.5, 9, 0, 0.012)
    lineas_voley(p)
    p.red_central(5.2, 2.43, 1.43)
    for x in (-4.5, 4.5):                                  # antenas
        for k in range(9):
            p.m.cilindro((x, 0, 1.43 + 0.2 * k), (x, 0, 1.63 + 0.2 * k), 0.012, 8, 2 if k % 2 else 3)
    p.silla_juez(6.2)
    banquillos(p)
    p.balones(9.4, -9, 3, 0.105)
    p.cerrar([OCRE_P, AZUL_P])


def multi(p):
    p.suelo(10, 19, 1)
    p.suelo(8.2, 16, 0, 0.012)
    lineas_basket(p, 0)
    lineas_voley(p, 1)
    p.rectangulo(8.2, 16, 2, 0.07)                           # futbol sala
    p.rectangulo(5.485, 11.885, 3)                           # tenis
    for x in (-4.115, 4.115):
        p.linea([(x, -11.885), (x, 11.885)], 3)
    for y in (-6.4, 6.4):
        p.linea([(-4.115, y), (4.115, y)], 3)
    for sg in (-1, 1):
        p.canasta(sg * 14, sg, 3.6)                          # el poste, detras de la porteria
        p.porteria(sg * 16, sg)
    p.red_central(5.6, 1.55, 0.79)
    p.balones(9.3, 8, 2)
    p.balones(9.3, -8, 3)
    banquillos(p)
    p.cerrar([PARQUE, TERRA_P if p.lado > 0 else VERDE_P])


def piscina(p):
    X, Y, H = 5.5, 12.5, 1.7
    for a, b in (((-10, -19), (-X, 19)), ((X, -19), (10, 19)), ((-X, -19), (X, -Y)), ((-X, Y), (X, 19))):
        p.s.caja((a[0], a[1], -0.2), (b[0], b[1], 0.0), 0)
    pv = Malla()
    for lo, hi in (((-X, -Y, -H - 0.2), (X, Y, -H)), ((-X - 0.2, -Y, -H), (-X, Y, 0.02)), ((X, -Y, -H), (X + 0.2, Y, 0.02)), ((-X, -Y - 0.2, -H), (X, -Y, 0.02)),
                   ((-X, Y, -H), (X, Y + 0.2, 0.02))):
        pv.caja(lo, hi, 0)
    for x in (-4.4, -2.2, 0, 2.2, 4.4):
        pv.caja_c((x, 0, -H + 0.004), (0.22, 2 * Y - 4, 0.008), 1)
        for sg in (-1, 1):
            pv.caja_c((x, sg * (Y - 2), -H + 0.004), (0.8, 0.22, 0.008), 1)
    ob = pv.objeto("can_%s_vaso" % p.n, [AZULEJO, AZUL_L], uv=1.0)
    ob.matrix_world = p.T
    ag, lz = Malla(), Malla()
    ag.caja((-X, -Y, -0.13), (X, Y, -0.1))
    for y in range(-11, 12, 2):
        for sx in (-1, 1):
            lz.cilindro((sx * (X - 0.001), y, -0.8), (sx * (X - 0.03), y, -0.8), 0.13, 16)
    for m, nom, mt_ in ((ag, "agua", AGUA_P), (lz, "focos", LUZ_AGUA)):
        o = m.objeto("can_%s_%s" % (p.n, nom), [mt_])
        o.matrix_world = p.T
    # corcheras: boyas ensartadas
    for x in (-3.3, -1.1, 1.1, 3.3):
        for k in range(120):
            y = -Y + 0.1 + 24.8 * k / 119
            p.m.cilindro((x, y - 0.06, -0.1), (x, y + 0.06, -0.1), 0.065, 8, (2 if (k // 6) % 2 else 4) if 14 < k < 105 else 3)
    for x in (-4.4, -2.2, 0, 2.2, 4.4):                      # poyetes
        for sg in (-1, 1):
            p.m.caja_c((x, sg * (Y + 0.65), 0.3), (0.4, 0.5, 0.6), 4)
            p.m.caja_c((x, sg * (Y + 0.5), 0.63), (0.55, 0.75, 0.06), 1)
            p.choque((x - 0.3, sg * (Y + 0.65) - 0.4, 0), (x + 0.3, sg * (Y + 0.65) + 0.4, 0.65))
    # rebosadero y escalerillas
    p.m.barrido([(-X - 0.35, -Y - 0.35, 0.005), (X + 0.35, -Y - 0.35, 0.005), (X + 0.35, Y + 0.35, 0.005), (-X - 0.35, Y + 0.35, 0.005)], rect(0.25, 0.02), closed=True, mi=1)
    for sx in (-1, 1):
        for y in (-9, 9):
            for dy in (-0.3, 0.3):
                p.m.barrido(redondea([(sx * (X - 0.12), y + dy, -1.3), (sx * (X - 0.12), y + dy, 0.9), (sx * (X + 0.6), y + dy, 0.9), (sx * (X + 0.6), y + dy, 0)], 0.35, 8),
                            circulo(0.025, 10), up=(0, 1, 0))
            for z in (-1.1, -0.8, -0.5, -0.2):
                p.m.caja_c((sx * (X - 0.12), y, z), (0.08, 0.6, 0.03))
        # tumbonas
        for y in (-5.5, -3.2, -0.9, 1.4, 3.7, 6.0):
            x = sx * 8.0
            p.b.caja_c((x, y, 0.3), (1.9, 0.75, 0.05))
            for dx in (-0.8, 0.8):
                for dy in (-0.3, 0.3):
                    p.b.cilindro((x + dx, y + dy, 0), (x + dx, y + dy, 0.3), 0.03, 8)
            p.x_caja((x - sx * 0.2, y, 0.38), (1.4, 0.7, 0.12), 0)
            cojin(p.x, (0, 0, 0), (0.75, 0.7, 0.12), M=Matrix.Translation((x + sx * 0.75, y, 0.62)) @ Matrix.Rotation(-sx * 0.85, 4, "Y"), radio=0.05)
            p.choque((x - 1, y - 0.4, 0), (x + 1, y + 0.4, 0.5))
    p.cerrar([LOSA])


def gimnasio(p):
    p.suelo(10, 19, 0)
    p.s.caja((-9, -18, 0), (9, -8.5, 0.02), 1)              # ping-pong
    p.s.caja((-9, 8.0, 0), (9, 18, 0.25), 2)                # colchoneta del rocodromo
    # rocodromo: pared quebrada con presas de colores
    r = random.Random(3)
    yb = 18.4
    cols, rows = 12, 6
    roc = Malla()
    g = [[(-8.5 + 17 * i / cols, yb - 0.5 - 1.0 * max(0.0, noise.noise(Vector((i * 0.5, j * 0.6, 2)))) - 0.22 * j * (0.4 + 0.6 * abs(math.sin(i * 0.8))), 4.9 * j / rows)
          for j in range(rows + 1)] for i in range(cols + 1)]
    for i in range(cols):
        for j in range(rows):
            q = [g[i][j], g[i + 1][j], g[i + 1][j + 1], g[i][j + 1]]
            f = roc.cara([p.T @ Vector(v) for v in q], mi=0)
            n = (Vector(q[2]) - Vector(q[0])).cross(Vector(q[3]) - Vector(q[1]))
            for _ in range(3):
                a, b = r.random(), r.random()
                c = Vector(q[0]).lerp(Vector(q[1]), a).lerp(Vector(q[3]).lerp(Vector(q[2]), a), b)
                bm2 = bmesh.ops.create_icosphere(roc.bm, subdivisions=2, radius=1.0, matrix=p.T @ Matrix.Translation(c) @ Matrix.Diagonal(
                    (r.uniform(0.07, 0.16), r.uniform(0.08, 0.14), r.uniform(0.06, 0.11), 1)))
                mi = r.randint(1, 5)
                for f2 in {f2 for v in bm2["verts"] for f2 in v.link_faces}:
                    f2.material_index = mi
    for x0 in (-8.5, 8.5):
        i = 0 if x0 < 0 else cols
        for j in range(rows):
            roc.cara([p.T @ Vector(v) for v in (g[i][j], g[i][j + 1], (x0, yb + 0.4, g[i][j + 1][2]), (x0, yb + 0.4, g[i][j][2]))], mi=0)
    for i in range(cols):
        roc.cara([p.T @ Vector(v) for v in (g[i][rows], g[i + 1][rows], (g[i + 1][rows][0], yb + 0.4, 4.9), (g[i][rows][0], yb + 0.4, 4.9))], mi=0)
    roc.objeto("can_%s_rocodromo" % p.n, [CREMA, ROJO, AMAR, AZUL_L, NARANJA, H_PRESA], recalc=False)
    p.choque((-8.5, yb - 1.2, 0), (8.5, yb + 0.6, 5.6))
    # mesas de ping-pong
    for x in (-6, 0, 6):
        for y in (-15.5, -11):
            p.m.caja_c((x, y, 0.745), (1.525, 2.74, 0.03), 4)
            for a, b, sx, sy in ((0.75, 0, 0.02, 2.74), (-0.75, 0, 0.02, 2.74), (0, 1.36, 1.525, 0.02), (0, -1.36, 1.525, 0.02), (0, 0, 0.004, 2.74)):
                p.m.caja_c((x + a, y + b, 0.7615), (sx, sy, 0.003), 2)
            for dx in (-0.55, 0.55):
                for dy in (-1.0, 1.0):
                    p.m.cilindro((x + dx, y + dy, 0), (x + dx, y + dy, 0.74), 0.035, 10)
            p.red((x - 0.9, y, 0.765), (1.8, 0, 0), (0, 0, 0.15), 60, 6, None, 0.002)
            p.m.caja_c((x, y, 0.92), (1.83, 0.012, 0.015), 2)
            p.choque((x - 0.8, y - 1.4, 0), (x + 0.8, y + 1.4, 0.8))
    # jaula de calistenia
    for x in (-7.5, -5, -2.5):
        for y in (-5.5, -2.5):
            p.m.caja_c((x, y, 1.4), (0.12, 0.12, 2.8), 1)
    for y in (-5.5, -2.5):
        p.m.caja_c((-5, y, 2.75), (5.1, 0.1, 0.1), 1)
        p.m.cilindro((-7.5, y, 2.35), (-5, y, 2.35), 0.022, 12)
    for k in range(11):
        p.m.cilindro((-4.8 + 0.22 * k, -5.5, 2.75), (-4.8 + 0.22 * k, -2.5, 2.75), 0.02, 10)
    for k in range(9):
        p.m.cilindro((-7.5, -5.5, 0.3 + 0.28 * k), (-7.5, -2.5, 0.3 + 0.28 * k), 0.025, 10)
    p.choque((-7.6, -5.6, 0), (-7.4, -2.4, 2.8))
    # bancos de pesas con barra y discos
    for k in range(4):
        y = -5.5 + 2.4 * k
        x = 6.5
        p.x_caja((x, y, 0.45), (1.3, 0.34, 0.12), 0)
        for dx in (-0.4, 0.4):
            p.m.caja_c((x + dx, y, 0.2), (0.08, 0.3, 0.4))
        for dy in (-0.55, 0.55):
            p.m.caja_c((x + 0.75, y + dy, 0.55), (0.08, 0.08, 1.1))
        p.m.cilindro((x + 0.7, y - 1.0, 1.1), (x + 0.7, y + 1.0, 1.1), 0.016, 10)
        for dy in (-0.9, -0.83, 0.83, 0.9):
            p.m.cilindro((x + 0.7, y + dy - 0.025, 1.1), (x + 0.7, y + dy + 0.025, 1.1), 0.22, 24, 1)
        p.choque((x - 0.7, y - 1, 0), (x + 0.9, y + 1, 1.2))
    # cintas de correr, mirando al jardin
    for k in range(6):
        y = 0.4 + 1.2 * k
        x = -7.5
        p.m.caja_c((x, y, 0.12), (1.9, 0.75, 0.2), 1)
        p.m.caja_c((x + 0.15, y, 0.225), (1.5, 0.5, 0.012), 1)
        for dy in (-0.36, 0.36):
            p.m.barrido(redondea([(x - 0.8, y + dy, 0.2), (x - 0.85, y + dy, 1.2), (x - 0.2, y + dy, 1.0)], 0.15, 6), circulo(0.03, 10), up=(0, 1, 0))
        p.m.caja_c((x - 0.88, y, 1.3), (0.08, 0.8, 0.4), 1)
        p.l.caja_c((x - 0.835, y, 1.3), (0.006, 0.6, 0.24), 3)
        p.choque((x - 1, y - 0.4, 0), (x + 1, y + 0.4, 1.3))
    for k in range(3):                                      # sacos
        x, y = 0.5 + 1.8 * k, -1.5
        p.m.cilindro((x, y, 2.0), (x, y, 2.6), 0.015, 6)
        p.x_caja((x, y, 1.4), (0.42, 0.42, 1.25), 0)
    p.m.caja_c((2.3, -1.5, 2.65), (5.4, 0.14, 0.14), 1)
    for x in (-0.4, 5.0):
        p.m.caja_c((x, -1.5, 1.35), (0.14, 0.14, 2.7), 1)
    p.cerrar([GRIS_P, VERDE_P, TELA_R])


H_PRESA = mat("presa_verde", (0.05, 0.4, 0.08), 0.6)
TIPOS = dict(futbol=futbol, baloncesto=baloncesto, tenis=tenis, voley=voley, multi=multi, piscina=piscina, gimnasio=gimnasio)


def red_recta(mt, a, b, sin_poste=(False, False)):
    """Red alta de 4,6 m de a a b (puntos en planta), con postes cada 3 m y dos largueros."""
    a, b = Vector((*a, 0)), Vector((*b, 0))
    L = (b - a).length
    m = max(1, round(L / 3.1))
    for i in range(m + 1):
        if (i == 0 and sin_poste[0]) or (i == m and sin_poste[1]):
            continue
        p = a.lerp(b, i / m)
        mt.cilindro(p, p + Vector((0, 0, 4.6)), 0.055, 14)
        mt.cilindro(p, p + Vector((0, 0, 0.05)), 0.14, 14)
    for z in (0.12, 4.55):
        mt.cilindro(a + Vector((0, 0, z)), b + Vector((0, 0, z)), 0.04, 10)
    bm = bmesh.new()
    nu, nv = max(2, int(L / 0.14)), 31
    V = [[bm.verts.new(a.lerp(b, i / nu) + Vector((0, 0, 0.12 + 4.43 * j / nv))) for j in range(nv + 1)] for i in range(nu + 1)]
    for i in range(nu):
        for j in range(nv):
            bm.faces.new((V[i][j], V[i + 1][j], V[i + 1][j + 1], V[i][j + 1]))
    me = bpy.data.meshes.new("rec_red")
    bm.to_mesh(me)
    bm.free()
    me.materials.append(RED_OSC)
    ob = bpy.data.objects.new("rec_red", me)
    md = ob.modifiers.new("hilos", "WIREFRAME")
    md.thickness = 0.01
    md.use_even_offset = False
    scene.collection.objects.link(ob)
    solido((min(a.x, b.x) - 0.06, min(a.y, b.y) - 0.06, 0), (max(a.x, b.x) + 0.06, max(a.y, b.y) + 0.06, 4.6))


def gradas_y_vallas():
    """Cada cancha, cercada por una red con cuatro pasos de 4 m; las gradas, fuera de la red, en el paseo de fuera."""
    with en("sala"):
        ba, mt, co = Malla(), Malla(), Malla()
        for s in (-1, 1):
            xi, xo = s * (CX - SLOT_X), s * (CX + SLOT_X)
            for y0, y1 in ((-12.4, -7.2), (7.2, 12.4)):
                for k in range(3):
                    x0 = s * (xo * s + 0.4 + 1.0 * k)
                    z = 0.45 * (k + 1)
                    a, b = sorted((x0, s * (abs(xo) + 3.4)))
                    ba.caja((a, y0, z - 0.06), (b, y1, z))
                    c, d = sorted((x0 + s * 0.04, x0 + s * 0.1))
                    mt.caja((c, y0, 0), (d, y1, z - 0.06))
                    solido((a, y0, 0), (b, y1, z))
                    n = 7
                    for i in range(n):
                        cojin(co, (x0 + s * 0.3, y0 + (y1 - y0) * (i + 0.5) / n, z + 0.05), (0.5, (y1 - y0) / n - 0.1, 0.1), radio=0.04)
                a, b = sorted((s * (abs(xo) + 3.4), s * (abs(xo) + 3.5)))     # respaldo de la grada, hacia el paseo
                ba.caja((a, y0, 0), (b, y1, 1.75))
            for x in (xi, xo):                                       # lados largos, con un paso en medio
                for y0, y1 in ((-SLOT_Y, -2.0), (2.0, SLOT_Y)):
                    red_recta(mt, (x, y0), (x, y1))
            for t in (-1, 1):                                        # fondos, con un paso hacia el muro
                red_recta(mt, (xi, t * SLOT_Y), (s * (CX - 2.0), t * SLOT_Y), (True, False))
                red_recta(mt, (s * (CX + 2.0), t * SLOT_Y), (xo, t * SLOT_Y), (False, True))
            # fuente de agua junto al paso del lado del jardin central
            for y in (-3.0, 3.0):
                x = s * (CX - SLOT_X - 0.75)
                mt.cilindro((x, y, 0), (x, y, 0.85), 0.16, 20, r1=0.12)
                mt.cilindro((x, y, 0.85), (x, y, 0.95), 0.28, 24, r1=0.32)
                mt.cilindro((x, y, 0.95), (x + 0.1 * s, y, 1.08), 0.02, 8)
        ba.objeto("rec_gradas", [BAMBU], 0.015, 2)
        mt.objeto("rec_vallas", [METAL], 0.006, 2)
        co.objeto("rec_gradas_cojines", [COJIN2], liso=True)


def canchas():
    for izq, der in VARIANTES.values():
        for tipo, lado in ((izq, -1), (der, 1)):
            nombre = "cancha_%s_%s" % (tipo, "i" if lado < 0 else "d")
            if nombre in COLS:
                continue
            with en(nombre):
                TIPOS[tipo](Pista(tipo, lado))


def poner_variante(v):
    visibles = {"cancha_%s_i" % VARIANTES[v][0], "cancha_%s_d" % VARIANTES[v][1]}
    for c in COLS.values():
        if c.name.startswith("cancha_"):
            c.hide_render = c.hide_viewport = c.name not in visibles
    scene["variante"] = v


def choques_y_sitios():
    bm = {}
    for col, lo, hi in SOLIDOS:
        b = bm.setdefault(col, bmesh.new())
        r_ = bmesh.ops.create_cube(b, size=1)
        for v in r_["verts"]:
            v.co = Vector([(lo[i] + hi[i]) / 2 + v.co[i] * (hi[i] - lo[i]) for i in range(3)])
    for col, b in bm.items():
        me = bpy.data.meshes.new("choque_" + col)
        b.to_mesh(me)
        b.free()
        ob = bpy.data.objects.new("choque_" + col, me)
        ob.display_type = "WIRE"
        ob.hide_render = True
        a_col("choques").objects.link(ob)
    for nom, p, a in (("boca_popa", (0, HY, 0), 0), ("boca_proa", (0, -HY, 0), 180), ("boca_estribor", (HX, 0, 0), -90), ("boca_babor", (-HX, 0, 0), 90),
                      ("cancha_izquierda", (-CX, 0, 0), 180), ("cancha_derecha", (CX, 0, 0), 0), ("cascada", (0, 0, 0), 0)):
        e = bpy.data.objects.new("sitio_" + nom, None)
        e.location, e.rotation_euler = p, (0, 0, math.radians(a))
        a_col("sitios").objects.link(e)


# === vistas ====================================================================================================
TOMAS = {   # nombre: (variante, ojo, mira, lente)
    "planta_A": ("A", None, None, 0), "planta_B": ("B", None, None, 0), "planta_C": ("C", None, None, 0), "planta_D": ("D", None, None, 0),
    "general": ("A", (46.4, -25.4, 6.6), (4, 2, 0.5), 16), "aerea": ("A", (0, -26.3, 12.4), (0, -3, 0), 15),
    "cascada": ("A", (0.6, -15.2, 1.75), (0, 0, 2.7), 24), "cascada_cerca": ("A", (3.4, -7.0, 2.3), (-0.3, -1.5, 2.6), 24), "cascada_base": ("A", (2.6, -9.6, 0.9), (0.0, -4.4, 0.6), 28),
    "entrada": ("A", (-0.4, -26.2, 1.7), (0, 0, 3.0), 18), "paseo": ("A", (8.1, -5.2, 1.7), (3.0, 7.5, 1.6), 20),
    "puente": ("A", (-8.0, -9.6, 2.0), (1.5, -3.0, 1.7), 20), "cruce": ("A", (-9.0, 16.0, 1.7), (24, 9, 1.2), 18),
    "anillo_fuera": ("A", (41.6, -20.7, 1.7), (41.6, 8, 1.2), 18), "anillo_dentro": ("A", (-15.7, -20.9, 1.7), (-15.7, 8, 1.2), 18),
    "fondo": ("A", (27.0, -26.3, 1.8), (27, 0, 1.2), 18), "boca": ("A", (3.0, 18.6, 1.8), (0, 27, 1.8), 22),
    "futbol": ("A", (-36.3, -17.5, 4.2), (-24.5, 3, 0.6), 18), "baloncesto": ("A", (36.1, -17.6, 3.6), (24.5, 3, 1.2), 18),
    "tenis": ("B", (-36.3, -17.5, 4.2), (-24.5, 3, 0.4), 18), "voley": ("B", (36.1, -14.5, 3.6), (24.5, 1, 1.0), 18),
    "piscina": ("C", (-36.3, -17.5, 4.0), (-24.5, 3, 0.2), 18), "gimnasio": ("C", (35.9, -17.2, 4.0), (24.5, 4, 1.2), 18),
    "lampara": ("A", (21.0, -14.6, 7.2), (21.4, -12.0, 9.6), 30), "sol": ("A", (2.0, -14.0, 6.5), (0.5, -5.0, 12.6), 30), "losas": ("A", (-0.9, -22.6, 1.0), (1.3, -20.3, 0.0), 32), "bordillo": ("A", (-1.3, -23.2, 0.55), (2.4, -21.6, 0.1), 40), "techo": ("A", (-5, -22, 5.5), (-20, -8, 10.5), 20),
    "hojas": ("A", (-11.9, -21.7, 1.1), (-12.6, -19.6, 0.55), 30), "hoja_cerca": ("A", None, None, 45), "hojas2": ("A", (-9.3, 16.0, 1.2), (-10.6, 18.0, 0.6), 30),
    "palmera": ("A", (-4.0, -24.6, 1.5), (-6.5, -19.5, 4.2), 24),
    "multi": ("D", (36.1, -17.6, 4.6), (24.5, 3, 0.6), 18),
}


def vistas(solo, dejar=False):
    carpeta = os.path.join(AQUI, "vistas")
    os.makedirs(carpeta, exist_ok=True)
    w = bpy.data.worlds.new("w")
    w.use_nodes = True
    next(n for n in w.node_tree.nodes if n.type == "BACKGROUND").inputs["Color"].default_value = (0.02, 0.022, 0.026, 1)
    scene.world = w
    scene.render.engine = "CYCLES"
    pr = bpy.context.preferences.addons["cycles"].preferences
    try:
        pr.compute_device_type = "HIP"
        pr.get_devices()
        for d in pr.devices:
            d.use = d.type == "HIP"
        scene.cycles.device = "GPU"
    except Exception as ex:
        print("sin GPU:", ex)
    scene.view_settings.exposure = 0.3
    cy = scene.cycles
    cy.samples = 40 if RAPIDO else (56 if "--animacion" in ARGV else 96)
    scene.render.use_motion_blur = True
    scene.render.motion_blur_shutter = 0.5
    cy.volume_step_rate = 2.0
    cy.use_denoising = True
    cy.transparent_max_bounces = 16
    cy.max_bounces = 8
    cy.sample_clamp_indirect = 6
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = next((l for l in ("AgX - Medium High Contrast", "Medium High Contrast") if l in
                                     [i.identifier for i in type(scene.view_settings).bl_rna.properties["look"].enum_items]), "None")
    scene.render.resolution_x, scene.render.resolution_y = (960, 540) if RAPIDO else (1280, 720)
    extra = []
    luces = [(0, 0, 12.0, 9, 15, 3300, (1.0, 0.86, 0.68))]
    luces += [(s * x, y, techo_z(x) - 1.6, 1.5, 10, 420, (1.0, 0.9, 0.78)) for s in (-1, 1) for x in (CX - 5.5, CX + 5.5) for y in (-12, 0, 12)]
    luces += [(s * x, y, techo_z(x) - 1.0, 1.5, 8, 300, (1.0, 0.88, 0.72)) for s in (-1, 1) for x in (15.6, 45.0) for y in (-20, -10, 0, 10, 20)]
    luces += [(s * x, t * 24.3, techo_z(x) - 1.0, 8, 1.5, 300, (1.0, 0.88, 0.72)) for s in (-1, 1) for t in (-1, 1) for x in (21, 33)]
    for x, y, z, sx, sy, e, c in luces:
        ld = bpy.data.lights.new("v", "AREA")
        ld.shape, ld.size, ld.size_y, ld.energy, ld.color = "RECTANGLE", sx, sy, e, c
        ob = bpy.data.objects.new("vista_luz", ld)
        ob.location = (x, y, z)
        ob.visible_camera = False
        scene.collection.objects.link(ob)
        extra.append(ob)
    cam_d = bpy.data.cameras.new("cam")
    cam = bpy.data.objects.new("vista_cam", cam_d)
    scene.collection.objects.link(cam)
    scene.camera = cam
    for nom, (v, ojo, mira, lente) in TOMAS.items():
        if solo and nom not in solo:
            continue
        poner_variante(v)
        techo = [o for o in scene.objects if o.name.startswith(("rec_techo", "rec_focos", "rec_focos_lamas", "rec_sol", "rec_cuadernas", "veg_colgante"))]
        planta = nom.startswith("planta")
        for o in techo:
            o.hide_render = planta
        if planta:
            cam_d.type, cam_d.ortho_scale = "ORTHO", 100
            cam.location, cam.rotation_euler = (0, 0, 60), (0, 0, 0)
        else:
            cam_d.type, cam_d.lens, cam_d.clip_start = "PERSP", lente, 0.05
            if nom == "hoja_cerca":                  # una platanera de cerca, para ver nervios y color
                pl = min((o for o in scene.objects if o.name.startswith("veg_platanera")), key=lambda o: (o.location - Vector((-3, -22, 0))).length)
                ojo, mira = pl.location + Vector((1.3, -1.3, 1.5)), pl.location + Vector((0, 0, 1.0))
            if nom == "palmera":                     # la palmera mas cercana al paseo de proa, vista desde su pie
                pa = min((o for o in scene.objects if o.name.startswith("veg_palma")), key=lambda o: (o.location - Vector((-3, -22, 0))).length)
                ojo, mira = pa.location + Vector((2.6, -2.8, 1.5)), pa.location + Vector((0.0, 0.0, 3.4))
                for o in scene.objects:                 # despeja lo que se cruza entre la camara y la palmera
                    if o.name.startswith("veg_") and o is not pa and (o.location.xy - pa.location.xy).length < 3.6:
                        o.hide_render = True
                        techo.append(o)
            cam.location = ojo
            cam.rotation_euler = (Vector(mira) - Vector(ojo)).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(carpeta, nom + ".png")
        bpy.ops.render.render(write_still=True)
        for o in techo:
            o.hide_render = False
    if dejar:
        return
    for o in extra + [cam]:
        bpy.data.objects.remove(o)


with en("sala"):
    sala()
gradas_y_vallas()
puertas()
jardin()
canchas()
choques_y_sitios()
poner_variante("A")
print("objetos", len(scene.objects), "caras", sum(len(m.polygons) for m in bpy.data.meshes))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(AQUI, "recreativa.blend"), compress=True)
def animacion():
    """Video de 5 s: acercamiento lento a la cascada, con el agua, la espuma y el estanque en movimiento."""
    vistas(["__ninguna__"], dejar=True)
    scene.frame_start, scene.frame_end = 1, 120
    if RAPIDO:                                  # prueba: tres fotogramas sueltos
        scene.frame_step = 59
    scene.render.fps = 24
    cam = scene.camera
    cam.data.type, cam.data.lens, cam.data.clip_start = "PERSP", 26, 0.05
    poner_variante("A")
    for fr, ojo, mira in ((1, (3.6, -13.2, 1.7), (0.0, -1.5, 2.9)), (120, (2.0, -9.6, 2.75), (-0.2, -1.4, 3.2))):
        cam.location = ojo
        cam.rotation_euler = (Vector(mira) - Vector(ojo)).to_track_quat("-Z", "Y").to_euler()
        cam.keyframe_insert("location", frame=fr)
        cam.keyframe_insert("rotation_euler", frame=fr)
    for fc in cam.animation_data.action.fcurves if hasattr(cam.animation_data.action, "fcurves") else []:
        for k in fc.keyframe_points:
            k.interpolation = "SINE"
    carpeta = os.path.join(AQUI, "vistas", "anim")
    os.makedirs(carpeta, exist_ok=True)
    scene.render.image_settings.file_format = "PNG"
    scene.render.filepath = os.path.join(carpeta, "f_")
    bpy.ops.render.render(animation=True)


if "--animacion" in ARGV:
    animacion()
elif "--sin-vistas" not in ARGV:
    solo = [t for a in ARGV if a.startswith("--toma=") for t in a[7:].split(",")]
    vistas(solo)
print("LISTO")
