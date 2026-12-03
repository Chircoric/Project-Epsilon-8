# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Detalle del hospital modular: lo carga hospital.py (no se ejecuta solo).

- Textura `texturas/etiquetas_hospital.png`: etiquetas de farmacos con nombres inventados al azar, etiquetas de cajas
  de almacen y rotulos, dibujados con la fuente propia Epsilon Basics. Se rehace si falta o con REHACER_ETIQUETAS.
- Frascos de torno (bote de pastillas, vial, jarabe, tarro) con etiqueta envolvente mapeada a la textura.
- Tabiques interiores con vanos, puertas de quirofano de doble hoja, cajas de plastico apilables con etiqueta.
- Tomografo con camilla de carro movil (accion `tac_camilla_entra`), sala de rayos X, robot quirurgico articulado y
  su consola, mesas y herramientas de quirofano, almacen con sujeciones contra la inercia, maquina expendedora...
"""
import bpy, bmesh, math, random, os
from mathutils import Vector, Matrix

ATLAS = 2048
TEX_DIR = bpy.path.abspath("//texturas")
TEX_RUTA = os.path.join(TEX_DIR, "etiquetas_hospital.png")
FUENTE = os.path.normpath(bpy.path.abspath("//../../../game/assets/fonts/EpsilonBasics-Regular.ttf"))

# celdas del atlas en pixeles (x, y, ancho, alto), origen abajo a la izquierda
CELDAS_FARMACO = [(c * 512, 2048 - 256 * (f + 1), 512, 256) for f in range(6) for c in range(4)]
CELDAS_CAJA = [(c * 512, 512 - 128 * (f + 1), 512, 128) for f in range(3) for c in range(4)]
ROTULOS = {"RAYOS X": (0, 0, 512, 128), "QUIRÓFANO": (512, 0, 512, 128), "ENFERMERÍA": (1024, 0, 512, 128), "TRIAJE": (1536, 0, 512, 128)}
CAJAS_TXT = ["JERINGAS 5 ml", "JERINGAS 10 ml", "GASAS ESTÉRILES", "GUANTES T-M", "VENDAS 10 cm", "SUERO FISIOL.",
             "AGUJAS 21G", "CATÉTERES IV", "APÓSITOS", "MASCARILLAS", "SONDAS", "ELECTRODOS"]


def nombres_farmacos(n, semilla=7):
    r = random.Random(semilla)
    pre = ["Ama", "Bro", "Cefa", "Dexa", "Elo", "Fena", "Glu", "Hidro", "Ibe", "Keto", "Lora", "Meto", "Nebu", "Oxa",
           "Pira", "Quino", "Rena", "Sulfa", "Tera", "Vala", "Xeno", "Zota", "Epsi", "Orano", "Cori", "Neo"]
    mid = ["", "ri", "lo", "xi", "me", "ta", "no", "zi", "pra", "ve"]
    suf = ["dol", "zina", "cilina", "xeno", "mab", "pram", "statina", "prazol", "micina", "fenac", "olol", "tasona",
           "vir", "dipino", "lida", "sartán"]
    dosis = ["5 mg", "10 mg", "25 mg", "50 mg", "100 mg", "250 mg", "500 mg", "1 g", "2 mg/ml", "10 mg/ml", "0,5 %"]
    forma = ["comprimidos", "cápsulas", "solución oral", "inyectable", "jarabe", "gotas"]
    out, vistos = [], set()
    while len(out) < n:
        nm = r.choice(pre) + r.choice(mid) + r.choice(suf)
        if nm in vistos:
            continue
        vistos.add(nm)
        out.append((nm, r.choice(dosis), r.choice(forma), "Lote E-%04d  ·  Cad %02d/21%02d" % (r.randint(100, 9999), r.randint(1, 12), r.randint(80, 99))))
    return out


def dibujar_atlas():
    import gpu, blf
    from gpu_extras.batch import batch_for_shader
    W = H = ATLAS
    P = Matrix(((2 / W, 0, 0, -1), (0, 2 / H, 0, -1), (0, 0, 1, 0), (0, 0, 0, 1)))
    fid = blf.load(FUENTE) if os.path.exists(FUENTE) else 0
    sh = gpu.shader.from_builtin("UNIFORM_COLOR")
    r = random.Random(3)

    def rect(x, y, w, h, col):
        b = batch_for_shader(sh, "TRIS", {"pos": [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]}, indices=[(0, 1, 2), (0, 2, 3)])
        sh.uniform_float("color", col)
        b.draw(sh)

    def texto(s, x, y, tam, col, ancho=None):
        blf.size(fid, tam)
        if ancho:
            w = blf.dimensions(fid, s)[0]
            if w > ancho:
                blf.size(fid, tam * ancho / w)
        blf.color(fid, *col)
        blf.position(fid, x, y, 0)
        blf.draw(fid, s)

    off = gpu.types.GPUOffScreen(W, H)
    with off.bind():
        fb = gpu.state.active_framebuffer_get()
        fb.clear(color=(0.95, 0.94, 0.9, 1))
        with gpu.matrix.push_pop():
            gpu.matrix.load_matrix(Matrix.Identity(4))
            with gpu.matrix.push_pop_projection():
                gpu.matrix.load_projection_matrix(P)
                gpu.state.blend_set("ALPHA")
                colores = [(0.78, 0.2, 0.18, 1), (0.15, 0.4, 0.72, 1), (0.2, 0.55, 0.3, 1), (0.85, 0.55, 0.1, 1),
                           (0.5, 0.25, 0.6, 1), (0.1, 0.55, 0.6, 1)]
                for (x, y, w, h), (nm, dosis, forma, lote) in zip(CELDAS_FARMACO, nombres_farmacos(len(CELDAS_FARMACO))):
                    c = r.choice(colores)
                    rect(x + 4, y + 4, w - 8, h - 8, (0.97, 0.96, 0.93, 1))
                    rect(x + 4, y + h - 52, w - 8, 48, c)                          # franja de color arriba
                    rect(x + 4, y + 4, 26, h - 8, c)                               # y a la izquierda
                    texto("EPSILON FARMA", x + 44, y + h - 38, 24, (1, 1, 1, 1))
                    texto(nm, x + 44, y + h - 120, 64, (0.08, 0.08, 0.1, 1), ancho=w - 70)
                    texto(dosis + "  ·  " + forma, x + 44, y + 76, 30, (0.15, 0.15, 0.18, 1), ancho=w - 70)
                    texto(lote, x + 44, y + 40, 20, (0.3, 0.3, 0.32, 1), ancho=w - 200)
                    bx = x + w - 150                                                 # codigo de barras
                    k = 0
                    while k < 130:
                        g = r.choice((2, 2, 3, 5))
                        rect(bx + k, y + 18, g, 46, (0.05, 0.05, 0.05, 1))
                        k += g + r.choice((2, 3, 4))
                for (x, y, w, h), s in zip(CELDAS_CAJA, CAJAS_TXT):
                    c = r.choice(colores)
                    rect(x + 4, y + 4, w - 8, h - 8, (0.98, 0.98, 0.96, 1))
                    rect(x + 4, y + 4, 18, h - 8, c)
                    texto(s, x + 36, y + 52, 52, (0.06, 0.06, 0.08, 1), ancho=w - 60)
                    texto("ALM-%s%02d  ·  ENFERMERÍA" % ("ABCDEF"[r.randint(0, 5)], r.randint(1, 40)), x + 36, y + 16, 22, (0.3, 0.3, 0.3, 1))
                for s, (x, y, w, h) in ROTULOS.items():
                    fondo = (0.75, 0.08, 0.06, 1) if s == "RAYOS X" else (0.12, 0.42, 0.3, 1)
                    rect(x + 4, y + 4, w - 8, h - 8, fondo)
                    rect(x + 12, y + 12, w - 24, 4, (1, 1, 1, 1))
                    rect(x + 12, y + h - 16, w - 24, 4, (1, 1, 1, 1))
                    blf.size(fid, 64)
                    tw = blf.dimensions(fid, s)[0]
                    texto(s, x + (w - min(tw, w - 40)) / 2, y + 40, 64, (1, 1, 1, 1), ancho=w - 40)
        buf = fb.read_color(0, 0, W, H, 4, 0, "FLOAT")
    off.free()
    buf.dimensions = W * H * 4
    img = bpy.data.images.get("etiquetas_hospital") or bpy.data.images.new("etiquetas_hospital", W, H, alpha=False)
    if img.size[0] != W:
        img.scale(W, H)
    img.pixels.foreach_set(buf)
    os.makedirs(TEX_DIR, exist_ok=True)
    img.filepath_raw = TEX_RUTA
    img.file_format = "PNG"
    img.save()
    img.filepath = "//texturas/etiquetas_hospital.png"
    return img


def atlas():
    img = bpy.data.images.get("etiquetas_hospital")
    if globals().get("REHACER_ETIQUETAS") or not os.path.exists(TEX_RUTA) or img is None:
        img = dibujar_atlas()
    return img


def mat_etiqueta():
    m = bpy.data.materials.get("etiqueta_hospital")
    if m:
        return m
    m = bpy.data.materials.new("etiqueta_hospital")
    m.use_nodes = True
    nt = m.node_tree
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Roughness"].default_value = 0.45
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = atlas()
    nt.links.new(t.outputs["Color"], b.inputs["Base Color"])
    return m


def mat_rotulo():
    m = bpy.data.materials.get("rotulo_hospital")
    if m:
        return m
    m = bpy.data.materials.new("rotulo_hospital")
    m.use_nodes = True
    nt = m.node_tree
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = atlas()
    nt.links.new(t.outputs["Color"], b.inputs["Base Color"])
    nt.links.new(t.outputs["Color"], b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = 1.5
    return m


def uv_celda(celda, u, v):
    x, y, w, h = celda
    return ((x + 6 + (w - 12) * u) / ATLAS, (y + 6 + (h - 12) * v) / ATLAS)


# ============================================================================================ frascos
def torno(bm, perfil, c, seg=24, mi=0):
    """Solido de revolucion: perfil [(r, z)] de abajo arriba alrededor del eje vertical en c. Tapa los extremos."""
    rings = []
    for r, z in perfil:
        rings.append([bm.verts.new((c[0] + r * math.cos(2 * math.pi * k / seg), c[1] + r * math.sin(2 * math.pi * k / seg), c[2] + z)) for k in range(seg)])
    for i in range(len(rings) - 1):
        for k in range(seg):
            j = (k + 1) % seg
            f = bm.faces.new((rings[i][k], rings[i][j], rings[i + 1][j], rings[i + 1][k]))
            f.material_index = mi
            f.smooth = True
    for ring, inv in ((rings[0], True), (rings[-1], False)):
        f = bm.faces.new(list(reversed(ring)) if inv else ring)
        f.material_index = mi
    return rings


def banda(bm, c, r, z0, z1, celda, seg=28, arco_=1.7 * math.pi, a0=None):
    """Etiqueta envolvente: tira de cilindro con UV a una celda del atlas. a0: donde empieza (mira a -a0)."""
    uvl = bm.loops.layers.uv.verify()
    a0 = (random.uniform(0, 2 * math.pi) if a0 is None else a0)
    vs = []
    for k in range(seg + 1):
        a = a0 + arco_ * k / seg
        vs.append((bm.verts.new((c[0] + r * math.cos(a), c[1] + r * math.sin(a), c[2] + z0)), bm.verts.new((c[0] + r * math.cos(a), c[1] + r * math.sin(a), c[2] + z1))))
    for k in range(seg):
        f = bm.faces.new((vs[k][0], vs[k + 1][0], vs[k + 1][1], vs[k][1]))
        f.smooth = True
        for lp in f.loops:
            kk = k if lp.vert in vs[k] else k + 1
            lp[uvl].uv = uv_celda(celda, 1.0 - kk / seg, 0.0 if lp.vert is vs[kk][0] else 1.0)


def frasco(bv, bt, be, tipo, c, mira=None):
    """Un frasco en c (base en c.z). bv: cuerpo (vidrio/plastico), bt: tapa, be: etiqueta. Devuelve su radio."""
    cel = random.choice(CELDAS_FARMACO)
    a0 = None if mira is None else mira + 0.85 * math.pi
    if tipo == "pastillas":
        r = 0.028
        torno(bv, [(0.0, 0.0), (r - 0.004, 0.0), (r, 0.004), (r, 0.075), (r - 0.003, 0.08), (0.0, 0.08)], c)
        torno(bt, [(0.0, 0.08), (r + 0.002, 0.08), (r + 0.003, 0.083), (r + 0.003, 0.1), (r, 0.104), (0.0, 0.104)], c)
        banda(be, c, r + 0.0008, 0.012, 0.07, cel, a0=a0)
    elif tipo == "vial":
        r = 0.013
        torno(bv, [(0.0, 0.0), (r - 0.002, 0.0), (r, 0.003), (r, 0.032), (0.007, 0.038), (0.006, 0.042), (0.0, 0.042)], c)
        torno(bt, [(0.0, 0.042), (0.008, 0.042), (0.008, 0.05), (0.0072, 0.052), (0.0, 0.052)], c, seg=16)
        banda(be, c, r + 0.0006, 0.006, 0.028, cel, a0=a0)
    elif tipo == "jarabe":
        r = 0.032
        torno(bv, [(0.0, 0.0), (r - 0.005, 0.0), (r, 0.006), (r, 0.085), (r - 0.006, 0.1), (0.013, 0.112), (0.012, 0.125), (0.0, 0.125)], c)
        torno(bt, [(0.0, 0.124), (0.0145, 0.124), (0.0145, 0.148), (0.013, 0.151), (0.0, 0.151)], c, seg=20)
        banda(be, c, r + 0.0008, 0.016, 0.078, cel, a0=a0)
    else:  # tarro
        r = 0.045
        torno(bv, [(0.0, 0.0), (r - 0.006, 0.0), (r, 0.006), (r, 0.09), (r - 0.008, 0.095), (0.0, 0.095)], c, seg=28)
        torno(bt, [(0.0, 0.095), (r - 0.002, 0.095), (r - 0.002, 0.12), (r - 0.005, 0.123), (0.0, 0.123)], c, seg=28)
        banda(be, c, r + 0.0008, 0.015, 0.082, cel, a0=a0)
    return r


TIPOS = ("pastillas", "vial", "jarabe", "tarro")
H_FRASCO = {"pastillas": 0.104, "vial": 0.052, "jarabe": 0.151, "tarro": 0.123}


def fila_frascos(bv, bt, be, bfix, x0, x1, y_barra, lado, z, mira, tipos=TIPOS):
    """Frascos en fila a lo largo de x sobre una balda en z, sujetos: una pletina a lo largo (y_barra) y un collarin
    alrededor de cada frasco, soldado a ella. lado: -1 si los frascos quedan en y menor que la pletina."""
    caja(bfix, (x0, y_barra - 0.004, z + 0.026), (x1, y_barra + 0.004, z + 0.046))
    x = x0 + 0.04
    while True:
        tipo = random.choice(tipos)
        r = {"pastillas": 0.028, "vial": 0.013, "jarabe": 0.032, "tarro": 0.045}[tipo]
        if x + 2 * r + 0.03 > x1:
            break
        cx = x + r + 0.008
        cy = y_barra + lado * (0.004 + r + 0.008)
        frasco(bv, bt, be, tipo, (cx, cy, z), mira)
        anillo(bfix, Vector((cx, cy, z + 0.036)), Vector((0, 0, 1)), r + 0.001, r + 0.008, 0.012, 24)
        x = cx + r + 0.03
    return x


def mats_frascos():
    return [mat("vidrio_ambar", (0.55, 0.25, 0.06), 0.08, alfa=0.75), mat("plastico_frasco", (0.94, 0.93, 0.9), 0.35)], \
           [mat("tapa_blanca", (0.95, 0.95, 0.94), 0.4), mat("tapa_color", (0.75, 0.2, 0.15), 0.4)]


def piezas_frascos(nombre, bv, bt, be, bfix=None):
    pieza(nombre + "_frascos", bv, mat("vidrio_ambar", (0.55, 0.25, 0.06), 0.08, alfa=0.75))
    pieza(nombre + "_tapas", bt, mat("tapa_blanca", (0.95, 0.95, 0.94), 0.4))
    pieza(nombre + "_etiquetas", be, mat_etiqueta())
    if bfix is not None:
        pieza(nombre + "_sujecion", bfix, MT["metal"], bisel=0.002, seg=1)


# ============================================================================================ tabiques y puertas
def tabique(nombre, A2, B2, g, vanos, alto, bolsillo=False):
    """Muro interior: como los de sala_lib.muros, sin suelo ni techo y con su propio alto."""
    global ALTO
    viejo = ALTO
    ALTO = alto
    try:
        bm, bmarco, bpie, bcep = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
        A, U, Nw, L = mapa_muro(A2, B2)
        f = lambda s, z, t: A + U * s + Nw * t + Z * z
        if bolsillo:
            piel = (g - 0.06) / 2
            prisma(bm, contorno_muro(L, vanos), f, -g / 2, -g / 2 + piel)
            prisma(bm, contorno_muro(L, vanos), f, g / 2 - piel, g / 2)
            prisma(bm, [(L - 0.0, 0.0), (L, alto), (L - 0.03, alto), (L - 0.03, 0.0)], f, -g / 2 + piel, g / 2 - piel)
            for s0, s1, h in vanos:
                prisma(bm, [(s0 - 0.03, 0.0), (s0, 0.0), (s0, h - R_VANO), (s0 - 0.03, h - R_VANO)], f, -g / 2 + piel, g / 2 - piel)
                for t in (-0.03 + 0.004, 0.03 - 0.004):
                    pts = [(s1, 0.02), (s1, h - R_VANO)] + arco((s1 - R_VANO, h - R_VANO), R_VANO, 0, 90, 8)
                    tubo_camino(bcep, [f(s, z, t) for s, z in pts], 0.004, False, 6, 0, 0)
        else:
            prisma(bm, contorno_muro(L, vanos), f, -g / 2, g / 2)
        cortes = [0.0] + [v for s0, s1, h in sorted(vanos) for v in (s0, s1)] + [L]
        for k in range(0, len(cortes), 2):
            p, q = A + U * cortes[k] - Nw * g / 2, A + U * cortes[k + 1] + Nw * g / 2
            choque("%s_%d" % (nombre, k // 2), (min(p.x, q.x), min(p.y, q.y), 0), (max(p.x, q.x), max(p.y, q.y), alto))
        for i, (s0, s1, h) in enumerate(vanos):
            p, q = A + U * s0 - Nw * g / 2, A + U * s1 + Nw * g / 2
            choque("%s_dintel%d" % (nombre, i), (min(p.x, q.x), min(p.y, q.y), h), (max(p.x, q.x), max(p.y, q.y), alto))
            rt = 0.05
            for sg in (-1, 1):
                camino = [(s0, rt + 0.01)] + arco((s0 + R_VANO, h - R_VANO), R_VANO, 180, 90, 10) + arco((s1 - R_VANO, h - R_VANO), R_VANO, 90, 0, 10) + [(s1, rt + 0.01)]
                tubo_camino(bmarco, [A + U * s + Nw * (sg * (g / 2 + rt)) + Z * z for s, z in limpia(camino, False)], rt, cerrado=False, seg=14, pasadas=0)
                for s in (s0, s1):
                    c = A + U * s + Nw * (sg * (g / 2 + rt))
                    caja(bpie, (c.x - 0.06, c.y - 0.06, 0.0), (c.x + 0.06, c.y + 0.06, rt + 0.01))
        pieza(nombre, bm, M_("estructura_calida"), bisel=0.015, seg=2)
        if bmarco.verts:
            pieza(nombre + "_marco", bmarco, M_("vivo_cuero"))
            pieza(nombre + "_zapatas", bpie, M_("metal_calido"), bisel=0.012, seg=2)
        if bcep.verts:
            pieza(nombre + "_cepillos", bcep, M_("goma_calida"))
    finally:
        ALTO = viejo


def puertas_dobles(nombre, xc, y, ancho, h, g):
    """Puertas de quirofano de doble hoja (vaiven) en un vano centrado en xc, en el muro y: ojo de buey, placa de
    empuje y zocalo de acero en las dos caras. Cada hoja tiene el origen en su eje de bisagras y `gira` (grados)."""
    INOX = mat("acero_inox", (0.75, 0.75, 0.74), 0.25, metal=1.0)
    r = R_VANO - 0.02
    for lado in (-1, 1):
        xb = xc + lado * (ancho / 2 - 0.012)          # eje de bisagras
        xm = xc + lado * 0.006                         # canto del centro
        a, b = sorted((xb, xm))
        if lado < 0:
            perfil = [(a, 0.015), (b, 0.015), (b, h - 0.012)] + arco((a + r, h - 0.012 - r), r, 90, 180)
        else:
            perfil = [(a, 0.015), (b, 0.015)] + arco((b - r, h - 0.012 - r), r, 0, 90) + [(a, h - 0.012)]
        bh, bv, bi = bmesh.new(), bmesh.new(), bmesh.new()
        prisma(bh, perfil, lambda x, z, t: (x, y + t, z), -0.025, 0.025)
        cxv = (a + b) / 2
        for sg in (-1, 1):
            yf = y + sg * 0.025
            disco_v = [(cxv + 0.15 * math.cos(2 * math.pi * k / 32), 1.5 + 0.15 * math.sin(2 * math.pi * k / 32)) for k in range(32)]
            prisma(bv, disco_v, lambda x, z, t: (x, t, z), yf, yf + sg * 0.004)
            anillo(bi, Vector((cxv, yf + sg * 0.008, 1.5)), Vector((0, 1, 0)), 0.15, 0.18, 0.016, 32)
            prisma(bi, rect_redondo(a + 0.05, b - 0.05, 0.05, 0.35, 0.03), lambda x, z, t: (x, t, z), yf, yf + sg * 0.003)
            prisma(bi, rect_redondo(min(xm, xm - lado * 0.22), max(xm, xm - lado * 0.22), 1.0, 1.28, 0.03), lambda x, z, t: (x, t, z), yf, yf + sg * 0.004)
        for zz in (0.3, 1.1, 1.9):                     # bisagras
            tubo(bi, (xb, y, zz - 0.06), (xb, y, zz + 0.06), 0.018, 12)
        o = pieza("%s_hoja_%s" % (nombre, "b" if lado < 0 else "e"), bh, MT["blanco"], bisel=0.012, seg=3)
        ov = pieza("%s_ojo_%s" % (nombre, "b" if lado < 0 else "e"), bv, MT["cristal"], suave=False)
        oi = pieza("%s_herrajes_%s" % (nombre, "b" if lado < 0 else "e"), bi, INOX, bisel=0.003, seg=1)
        piv = Vector((xb, y, 0.0))
        for ob in (o, ov, oi):
            ob.data.transform(T(-piv))
            ob.matrix_world = T(ORIGEN) @ T(piv)
        for ob in (ov, oi):
            ob.parent = o
            ob.matrix_parent_inverse = o.matrix_world.inverted()
        o["gira"] = 100.0 * (-lado)
        o.id_properties_ui("gira").update(description="Grados que gira al abrir (vaiven: el signo cambia el sentido)")
    choque(nombre + "_hojas", (xc - ancho / 2, y - 0.03, 0.0), (xc + ancho / 2, y + 0.03, h))


def rotulo(nombre, texto, centro, eje_u, normal, ancho=0.5, alto=0.125):
    """Rotulo luminoso con su caja: texto del atlas en la cara de delante."""
    c, U, N = Vector(centro), Vector(eje_u), Vector(normal)
    V = N.cross(U).normalized() * -1 if N.cross(U).z < 0 else N.cross(U).normalized()
    bc, bt = bmesh.new(), bmesh.new()
    pts = [c + U * (su * (ancho / 2 + 0.02)) + V * (sv * (alto / 2 + 0.02)) for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    vs0 = [bc.verts.new(p) for p in pts]
    vs1 = [bc.verts.new(p + N * 0.04) for p in pts]
    bc.faces.new(list(reversed(vs0)))
    bc.faces.new(vs1)
    for i in range(4):
        j = (i + 1) % 4
        bc.faces.new((vs0[i], vs0[j], vs1[j], vs1[i]))
    uvl = bt.loops.layers.uv.verify()
    q = [bt.verts.new(c + U * (su * ancho / 2) + V * (sv * alto / 2) + N * 0.0405) for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    f = bt.faces.new(q)
    cel = ROTULOS[texto]
    for lp, (u, v) in zip(f.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
        lp[uvl].uv = uv_celda(cel, u, v)
    pieza(nombre + "_caja", bc, MT["estructura"], bisel=0.008, seg=2)
    pieza(nombre, bt, mat_rotulo(), suave=False)


# ============================================================================================ cajas apilables
def pila_cajas(bc, bta, bet, x0, y0, ancho, fondo, n, giro=False, cara=-1):
    """n cajas de plastico de 28 cm con tapa, apiladas en (x0, y0). Etiqueta en la cara que mira a -y (cara = -1) o
    a -x si giro. Devuelve el alto de la pila."""
    uvl = bet.loops.layers.uv.verify()
    z = 0.0
    for k in range(n):
        losa(bc, x0, x0 + ancho, y0, y0 + fondo, z, z + 0.26, 0.035, mi=k % 3)
        losa(bta, x0 - 0.008, x0 + ancho + 0.008, y0 - 0.008, y0 + fondo + 0.008, z + 0.26, z + 0.28, 0.04)
        cel = random.choice(CELDAS_CAJA)
        if not giro:
            xa, xb, yy = x0 + ancho * 0.82, x0 + ancho * 0.18, y0 + fondo + 0.001     # cara +y, la de la sala
            q = [bet.verts.new(p) for p in ((xa, yy, z + 0.07), (xb, yy, z + 0.07), (xb, yy, z + 0.17), (xa, yy, z + 0.17))]
        else:
            ya, yb, xx = y0 + fondo * 0.82, y0 + fondo * 0.18, x0 - 0.001
            q = [bet.verts.new(p) for p in ((xx, ya, z + 0.07), (xx, yb, z + 0.07), (xx, yb, z + 0.17), (xx, ya, z + 0.17))]
        f = bet.faces.new(q)
        for lp, (u, v) in zip(f.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
            lp[uvl].uv = uv_celda(cel, u, v)
        z += 0.28
    return z


def mats_cajas():
    return [mat("caja_plastico_azul", (0.25, 0.45, 0.7), 0.45), mat("caja_plastico_gris", (0.55, 0.56, 0.58), 0.45),
            mat("caja_plastico_verde", (0.3, 0.55, 0.38), 0.45)]


# ============================================================================================ almacen (farmacia)
def almacen():
    """Estanterias con sujeciones contra la inercia: barandilla delante de cada balda, cintas elasticas sobre las
    cajas y frascos en collarines atornillados a una pletina; pilas de cajas de plastico etiquetadas, atadas a un
    bastidor."""
    random.seed(21)
    bst, bk, bcin, bfix, bv, bt, be = (bmesh.new() for _ in range(7))
    cajas_mat = [MT["blanco"], mat("caja_suministro_azul", (0.45, 0.6, 0.7), 0.5), mat("caja_suministro_ambar", (0.85, 0.6, 0.3), 0.5)]
    for (x0, x1, y0, y1, doble) in ((-2.6, -0.4, 2.6, 3.2, True), (-2.6, -0.4, 4.4, 5.0, True), (-3.6, 1.6, 6.45, 7.0, False)):
        for x in (x0, x1 - 0.04):
            caja(bst, (x, y0, 0.0), (x + 0.04, y1, 2.4))
        caras = [(y0, -1)] + ([(y1, 1)] if doble else [])
        for i, z in enumerate((0.12, 0.62, 1.12, 1.62, 2.12)):
            caja(bst, (x0 + 0.04, y0, z - 0.02), (x1 - 0.04, y1, z))
            # barandilla de cada cara: tubo de lado a lado a 12 cm de la balda
            for yf, sg in caras:
                tubo(bfix, (x0 + 0.04, yf - sg * 0.02, z + 0.12), (x1 - 0.04, yf - sg * 0.02, z + 0.12), 0.008, 10)
            if i % 2 == 0:
                # cajas, con una cinta elastica por delante (y otra por detras en las dobles) de lado a lado
                for j in range(int((x1 - x0 - 0.08) / 0.3)):
                    xa = x0 + 0.08 + j * 0.3
                    h = 0.14 + 0.06 * ((j * 7 + i) % 3)
                    caja(bk, (xa, y0 + 0.045, z), (xa + 0.24, y1 - 0.045, z + h), mi=(j + i) % 3)
                for yf, sg in caras:
                    ya = yf - sg * 0.045
                    caja(bcin, (x0 + 0.04, min(ya, ya + sg * 0.004), z + 0.05), (x1 - 0.04, max(ya, ya + sg * 0.004), z + 0.08))
                    for x in (x0 + 0.04, x1 - 0.08):
                        caja(bfix, (x, min(ya, ya + sg * 0.012), z + 0.04), (x + 0.04, max(ya, ya + sg * 0.012), z + 0.09))
            else:
                # frascos: una fila por cara, con su pletina y collarines
                if doble:
                    fila_frascos(bv, bt, be, bfix, x0 + 0.04, x1 - 0.04, (y0 + y1) / 2 - 0.06, -1, z, -math.pi / 2)
                    fila_frascos(bv, bt, be, bfix, x0 + 0.04, x1 - 0.04, (y0 + y1) / 2 + 0.06, 1, z, math.pi / 2)
                else:
                    fila_frascos(bv, bt, be, bfix, x0 + 0.04, x1 - 0.04, y0 + 0.2, -1, z, -math.pi / 2)
                    fila_frascos(bv, bt, be, bfix, x0 + 0.04, x1 - 0.04, y0 + 0.36, 1, z, math.pi / 2)
        choque("estante_%d" % int(y0 * 10), (x0, y0, 0), (x1, y1, 2.4))
    pieza("estanterias", bst, MT["metal"], bisel=0.004, seg=2)
    pieza("cajas", bk, cajas_mat, bisel=0.01, seg=2)
    pieza("cintas", bcin, mat("cinta_roja", (0.7, 0.15, 0.1), 0.8), bisel=0.002, seg=1)
    piezas_frascos("almacen", bv, bt, be, bfix)
    # pilas de cajas de plastico junto al muro de la entrada y a estribor, con su bastidor de sujecion
    bc, bta, bet, bb = (bmesh.new() for _ in range(4))
    zmax = 0.0
    for x0 in (2.3, 2.92):
        zmax = max(zmax, pila_cajas(bc, bta, bet, x0, 0.3, 0.58, 0.4, 4))
    pila_cajas(bc, bta, bet, 3.52, 0.32, 0.4, 0.58, 3, giro=True)
    for x0 in (2.3, 2.92):
        pila_cajas(bc, bta, bet, x0, 0.85, 0.58, 0.4, 3)
    # bastidor: dos postes atornillados al suelo con dos barras delante de las pilas
    for x in (2.24, 3.52):
        tubo(bb, (x, 1.29, 0.0), (x, 1.29, 1.2), 0.02, 12)
        caja(bb, (x - 0.06, 1.23, 0.0), (x + 0.06, 1.35, 0.012))
    for zz in (0.45, 0.95):
        tubo(bb, (2.24, 1.29, zz), (3.52, 1.29, zz), 0.016, 12)
    tubo(bb, (2.24, 0.25, 1.06), (2.24, 1.29, 1.06), 0.016, 12)
    tubo(bb, (2.24, 0.0, 1.06), (2.24, 0.25, 1.06), 0.016, 12)
    caja(bb, (2.18, 0.0, 1.0), (2.30, 0.012, 1.12))
    pieza("cajas_plastico", bc, mats_cajas(), bisel=0.012, seg=2)
    pieza("cajas_plastico_tapas", bta, MT["blanco"], bisel=0.008, seg=2)
    pieza("cajas_plastico_etiquetas", bet, mat_etiqueta(), suave=False)
    pieza("cajas_bastidor", bb, MT["metal"], bisel=0.003, seg=1)
    choque("pilas_cajas", (2.24, 0.3, 0.0), (3.92, 1.3, 1.12))


# ============================================================================================ tomografo
def tac():
    """Tomografo: gantry redondeado con tunel de 0,40 m de radio, mandos y pantalla en la cara, laser de centrado;
    camilla con columna de fuelle, cuna con rieles y tablero que se desliza hacia el tunel (accion de 1,3 m)."""
    cx, cy, cz, rt = 2.6, 4.9, 1.10, 0.40
    bc, bl, bb, bp, bbt = (bmesh.new() for _ in range(5))
    prf = rect_redondo(-0.95, 0.95, 0.06, 2.0, 0.42)
    nf = 112
    C = Vector((0.0, cz))
    fil = []
    for x in (cx - 0.3, cx + 0.3):
        fh, fr = [], []
        for j in range(nf):
            a = 2 * math.pi * j / nf
            dd = Vector((math.cos(a), math.sin(a)))
            ph, pr = C + dd * rt, C + dd * rayo2d(prf, C, dd)
            fh.append(bc.verts.new((x, cy + ph.x, ph.y)))
            fr.append(bc.verts.new((x, cy + pr.x, pr.y)))
        fil.append((fh, fr))
    (h0, r0), (h1, r1) = fil
    for j in range(nf):
        j2 = (j + 1) % nf
        bc.faces.new((h0[j], r0[j], r0[j2], h0[j2]))
        bc.faces.new((h1[j], h1[j2], r1[j2], r1[j]))
        bc.faces.new((h0[j], h0[j2], h1[j2], h1[j]))
        bc.faces.new((r0[j], r1[j], r1[j2], r0[j2]))
    bmesh.ops.recalc_face_normals(bc, faces=bc.faces)
    # zocalo hundido bajo el gantry, cubos de inclinacion a los lados
    losa(bb, cx - 0.26, cx + 0.26, cy - 0.85, cy + 0.85, 0.0, 0.06, 0.06)
    for sg in (-1, 1):
        tubo(bb, (cx, cy + sg * 0.95, cz), (cx, cy + sg * 0.99, cz), 0.22, 40)
    # cara de delante (-x): aro de luz, junta del tunel, dos paneles de mandos y una pantalla arriba
    xf = cx - 0.3
    anillo(bl, Vector((xf - 0.002, cy, cz)), Vector((1, 0, 0)), rt + 0.05, rt + 0.075, 0.004, 64)
    anillo(bb, Vector((cx, cy, cz)), Vector((1, 0, 0)), rt - 0.006, rt + 0.0, 0.62, 64)
    for sg in (-1, 1):
        yc = cy + sg * 0.68
        prisma(bp, rect_redondo(yc - 0.1, yc + 0.1, 0.95, 1.3, 0.03), lambda yy, zz, t: (t, yy, zz), xf, xf - 0.02)
        for k in range(3):
            for m in range(2):
                bmesh.ops.create_cone(bp, cap_ends=True, segments=12, radius1=0.014, radius2=0.012, depth=0.008,
                                      matrix=T((xf - 0.024, yc - 0.04 + 0.08 * m, 1.02 + 0.09 * k)) @ Matrix.Rotation(math.radians(90), 4, "Y"))
    prisma(bp, rect_redondo(cy - 0.22, cy + 0.22, 1.62, 1.84, 0.03), lambda yy, zz, t: (t, yy, zz), xf, xf - 0.02)
    bs = bmesh.new()
    v = [bs.verts.new((xf - 0.021, a, b)) for (a, b) in ((cy + 0.2, 1.64), (cy - 0.2, 1.64), (cy - 0.2, 1.82), (cy + 0.2, 1.82))]
    bs.faces.new(v)
    blas = bmesh.new()
    caja(blas, (xf - 0.004, cy - 0.003, cz + rt + 0.02), (xf - 0.001, cy + 0.003, cz + rt + 0.06))
    caja(blas, (xf - 0.004, cy - 0.03, cz + rt + 0.037), (xf - 0.001, cy + 0.03, cz + rt + 0.043))
    pieza("tac_gantry", bc, MT["blanco"], bisel=0.03, seg=4)
    pieza("tac_luz", bl, MT["luz_fria"], suave=False)
    pieza("tac_bancada", bb, MT["estructura"], bisel=0.01, seg=2)
    pieza("tac_mandos", bp, MT["estructura"], bisel=0.004, seg=2)
    o = pieza("tac_pantalla", bs, MT["pantalla"], suave=False)
    uv_plano(o, Vector((0, -1, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, "hospital_tac")
    pieza("tac_laser", blas, mat("laser_rojo", (1.0, 0.1, 0.05), 0.3, emit=(1.0, 0.1, 0.05), fuerza=8.0), suave=False)
    # camilla: pie, columna con fuelle, cuna con dos rieles
    bpie, bfu, bcu, bri = (bmesh.new() for _ in range(4))
    losa(bpie, 0.7, 1.75, cy - 0.32, cy + 0.32, 0.0, 0.08, 0.08)
    losa(bpie, 0.95, 1.5, cy - 0.2, cy + 0.2, 0.52, 0.62, 0.05)
    z = 0.08
    while z < 0.52 - 0.001:
        losa(bfu, 0.98, 1.47, cy - 0.17, cy + 0.17, z, z + 0.022, 0.04)
        losa(bfu, 1.0, 1.45, cy - 0.15, cy + 0.15, z + 0.022, z + 0.044, 0.03)
        z += 0.044
    losa(bcu, 0.3, 2.22, cy - 0.21, cy + 0.21, 0.62, 0.735, 0.05)
    for sg in (-1, 1):
        tubo(bri, (0.32, cy + sg * 0.15, 0.742), (2.2, cy + sg * 0.15, 0.742), 0.007, 10)
        for x in (0.4, 1.2, 2.1):
            caja(bri, (x - 0.015, cy + sg * 0.15 - 0.01, 0.735), (x + 0.015, cy + sg * 0.15 + 0.01, 0.738))
    pieza("tac_camilla_pie", bpie, MT["blanco"], bisel=0.015, seg=3)
    pieza("tac_camilla_fuelle", bfu, MT["goma"], bisel=0.006, seg=2)
    pieza("tac_camilla_cuna", bcu, MT["blanco"], bisel=0.02, seg=3)
    pieza("tac_camilla_rieles", bri, MT["metal"], bisel=0.002, seg=1)
    # tablero movil (fibra oscura), colchon, reposacabezas y dos cinchas: el tablero lleva la animacion
    btb, bmc, bci = bmesh.new(), bmesh.new(), bmesh.new()
    losa(btb, 0.2, 2.2, cy - 0.2, cy + 0.2, 0.749, 0.8, 0.05)
    losa(bmc, 0.24, 2.0, cy - 0.18, cy + 0.18, 0.8, 0.86, 0.05)
    losa(bmc, 2.02, 2.18, cy - 0.12, cy + 0.12, 0.8, 0.85, 0.04)
    for x in (0.8, 1.45):
        caja(bci, (x, cy - 0.205, 0.78), (x + 0.07, cy - 0.18, 0.865))
        caja(bci, (x, cy - 0.18, 0.86), (x + 0.07, cy + 0.18, 0.866))
        caja(bci, (x, cy + 0.18, 0.78), (x + 0.07, cy + 0.205, 0.865))
    tab = pieza("tac_tablero", btb, mat("fibra_carbono", (0.08, 0.08, 0.09), 0.35), bisel=0.015, seg=3)
    hijos = [pieza("tac_colchon", bmc, MT["cojin"], bisel=0.025, seg=3), pieza("tac_cinchas", bci, MT["goma"], bisel=0.003, seg=1)]
    c0 = Vector((1.2, cy, 0.8))
    for ob in [tab] + hijos:
        ob.data.transform(T(-c0))
        ob.matrix_world = T(ORIGEN) @ T(c0)
    for ob in hijos:
        ob.parent = tab
        ob.matrix_parent_inverse = tab.matrix_world.inverted()
    tab["desliza"] = 1.3
    tab["anima"] = "tac_camilla_entra"
    tab.id_properties_ui("desliza").update(description="Metros que entra el tablero en el tunel cuando hay alguien tumbado")
    tab.animation_data_create()
    act = bpy.data.actions.get("tac_camilla_entra")
    if act:
        bpy.data.actions.remove(act)
    p0 = tab.location.copy()
    for fr, dx in ((1, 0.0), (20, 0.0), (110, 1.3), (170, 1.3), (260, 0.0)):
        tab.location = p0 + Vector((dx, 0, 0))
        tab.keyframe_insert("location", index=0, frame=fr)
    tab.location = p0
    tab.animation_data.action.name = "tac_camilla_entra"
    tab.animation_data.action.use_fake_user = True
    choque("tac", (cx - 0.3, cy - 0.99, 0), (cx + 0.3, cy + 0.99, 2.0))
    choque("tac_camilla", (0.2, cy - 0.32, 0), (2.22, cy + 0.32, 0.86))


# ============================================================================================ rayos X
def sala_rayos(propia=False, centro=(0.0, 3.6)):
    """Sala de rayos X en la esquina de delante a estribor (x de 2,16 a 4, y de 0 a 3,51), con tabiques, falso techo,
    puerta de bolsillo, rotulo luminoso, mesa, tubo en rieles de techo, bucky de pared y percha de delantales.
    propia: la sala ocupa su propio modulo; sin tabiques ni falso techo, los rieles cuelgan del techo de la sala, el
    bucky se pone de pie sobre su base y todo se lleva para que la mesa quede en `centro`."""
    antes = set(COL.objects) | set(bpy.data.collections["choques"].objects)
    if propia:
        sala_rayos_equipo(globals()["ALTO"], True)
        d = Vector((centro[0] - 3.15, centro[1] - 1.8, 0.0))
        for o in (set(COL.objects) | set(bpy.data.collections["choques"].objects)) - antes:
            if o.type == "MESH" and o.parent is None:
                o.data.transform(T(d))
            elif o.parent is None:
                o.location += d
        return
    HX = 3.28
    tabique("rx_tabique_a", (2.22, 0.0), (2.22, 3.51), 0.12, [(1.2, 2.2, 2.15)], HX, bolsillo=True)
    tabique("rx_tabique_b", (2.28, 3.45), (4.0, 3.45), 0.12, [], HX)
    global ALTO
    viejo = ALTO
    ALTO = HX
    puerta_bolsillo("rx_puerta", (2.22, 0.0), (2.22, 3.51), 0.12, 1.2, 2.2, 2.15)
    ALTO = viejo
    bft = bmesh.new()
    caja(bft, (2.16, 0.0, HX), (4.0, 3.51, HX + 0.02))
    pieza("rx_falso_techo", bft, MT["techo"], bisel=0.004, seg=1)
    rotulo("rx_rotulo", "RAYOS X", (2.16, 1.7, 2.45), (0, -1, 0), (-1, 0, 0))
    sala_rayos_equipo(HX, False)


def sala_rayos_equipo(HX, propia):
    """Mesa, tubo en rieles bajo el techo (a HX), bucky, delantales y mando de la sala de rayos X."""
    # mesa: pie, columna y tablero flotante con bandeja del chasis
    bm_, bt, bco = bmesh.new(), bmesh.new(), bmesh.new()
    losa(bm_, 2.95, 3.35, 1.3, 2.2, 0.0, 0.06, 0.06)
    losa(bm_, 3.02, 3.28, 1.45, 2.05, 0.06, 0.62, 0.05)
    losa(bm_, 2.92, 3.38, 1.0, 2.5, 0.62, 0.7, 0.04)
    losa(bt, 2.85, 3.45, 0.75, 2.85, 0.7, 0.75, 0.05)
    losa(bco, 2.9, 3.4, 0.76, 2.83, 0.75, 0.8, 0.04)
    pieza("rx_mesa", bm_, MT["blanco"], bisel=0.015, seg=3)
    pieza("rx_tablero", bt, mat("fibra_carbono", (0.08, 0.08, 0.09), 0.35), bisel=0.012, seg=3)
    pieza("rx_colchon", bco, MT["cojin"], bisel=0.02, seg=3)
    choque("rx_mesa", (2.85, 0.75, 0), (3.45, 2.85, 0.8))
    # tubo: dos rieles bajo el falso techo, carro, columna telescopica, cabezal y colimador con su luz
    bri, bcar, bcol, bcab, bluz = (bmesh.new() for _ in range(5))
    for x in (2.85, 3.45):
        losa(bri, x - 0.04, x + 0.04, 0.35, 3.2, HX - 0.06, HX, 0.015)
    losa(bcar, 2.8, 3.5, 1.5, 1.95, HX - 0.16, HX - 0.06, 0.04)
    for k, (r, z0) in enumerate(((0.07, HX - 0.16), (0.055, HX - 0.66), (0.042, HX - 1.06))):
        tubo(bcol, (3.15, 1.72, z0), (3.15, 1.72, z0 - 0.5 if k < 2 else 1.98), r, 24)
    tubo(bcab, (2.9, 1.72, 1.88), (3.4, 1.72, 1.88), 0.12, 32)
    losa(bcab, 2.98, 3.32, 1.56, 1.88, 1.6, 1.76, 0.03)
    for y in (1.53, 1.91):
        tubo(bcab, (3.0, y, 1.66), (3.3, y, 1.66), 0.012, 10)
    losa(bluz, 3.05, 3.25, 1.63, 1.81, 1.595, 1.6, 0.01)
    pieza("rx_rieles", bri, MT["metal"], bisel=0.004, seg=1)
    pieza("rx_carro", bcar, MT["blanco"], bisel=0.015, seg=3)
    pieza("rx_columna", bcol, MT["blanco"], bisel=0.004, seg=1)
    pieza("rx_cabezal", bcab, MT["blanco"], bisel=0.02, seg=3)
    pieza("rx_colimador_luz", bluz, MT["luz_fria"], suave=False)
    # bucky de pared contra el tabique b (cara y = 3,39): carril atornillado y detector; en sala propia, de pie
    bbk = bmesh.new()
    if propia:
        losa(bbk, 2.36, 2.96, 3.05, 3.55, 0.0, 0.06, 0.03)
        losa(bbk, 2.58, 2.74, 3.31, 3.39, 0.06, 2.3, 0.02)
        choque("rx_bucky", (2.36, 3.05, 0), (2.96, 3.55, 2.3))
    else:
        losa(bbk, 2.58, 2.74, 3.31, 3.39, 0.1, 2.3, 0.02)
    losa(bbk, 2.4, 2.92, 3.15, 3.31, 1.0, 1.5, 0.04)
    pieza("rx_bucky", bbk, MT["blanco"], bisel=0.01, seg=2)
    luz_area("rx_luz", (3.1, 1.75), 1.2, 2.4, 400, (1.0, 0.92, 0.82), z=HX - 0.02)
    if propia:
        return
    # percha con dos delantales plomados en el tabique a (cara x = 2,28)
    bpe, bde = bmesh.new(), bmesh.new()
    caja(bpe, (2.28, 0.45, 1.62), (2.3, 1.05, 1.66))
    for y in (0.6, 0.9):
        tubo(bpe, (2.3, y, 1.64), (2.36, y, 1.64), 0.008, 8)
        prisma(bde, rect_redondo(y - 0.2, y + 0.2, 0.75, 1.62, 0.08), lambda yy, zz, t: (2.33 + t, yy, zz), 0.0, 0.02)
    pieza("rx_percha", bpe, MT["metal"], bisel=0.003, seg=1)
    pieza("rx_delantales", bde, mat("delantal_plomo", (0.25, 0.35, 0.55), 0.7), bisel=0.008, seg=2)
    # mando de disparo en la cara de fuera del tabique a, junto a la puerta
    bmd, bms = bmesh.new(), bmesh.new()
    prisma(bmd, rect_redondo(2.4, 2.75, 1.1, 1.45, 0.03), lambda yy, zz, t: (2.16 - t, yy, zz), 0.0, 0.06)
    v = [bms.verts.new((2.099, a, b)) for (a, b) in ((2.73, 1.22), (2.42, 1.22), (2.42, 1.43), (2.73, 1.43))]
    bms.faces.new(v)
    pieza("rx_mando", bmd, MT["estructura"], bisel=0.008, seg=2)
    o = pieza("rx_mando_pantalla", bms, MT["pantalla"], suave=False)
    uv_plano(o, Vector((0, -1, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, "hospital_rayos")


# ============================================================================================ quirofano
def herramientas(bh, x0, y0, x1, y1, z, semilla):
    """Instrumental sobre una bandeja: bisturis, pinzas, tijeras y mosquitos con sus anillas, separadores."""
    r = random.Random(semilla)
    y = y0 + 0.03
    while y < y1 - 0.03:
        x = x0 + 0.02
        tipo = r.choice(("bisturi", "pinza", "tijera", "separador"))
        L = r.uniform(0.12, 0.17)
        if x + L > x1:
            break
        if tipo == "bisturi":
            caja(bh, (x, y - 0.005, z), (x + L * 0.7, y + 0.005, z + 0.004))
            caja(bh, (x + L * 0.7, y - 0.003, z), (x + L, y + 0.002, z + 0.002))
        elif tipo == "pinza":
            for sg in (-1, 1):
                tubo_camino(bh, [Vector((x, y, z + 0.003)), Vector((x + L * 0.5, y + sg * 0.008, z + 0.003)), Vector((x + L, y + sg * 0.002, z + 0.003))], 0.0025, False, 6, 0, 1)
        elif tipo == "tijera":
            for sg in (-1, 1):
                anillo(bh, Vector((x + 0.015, y + sg * 0.013, z + 0.003)), Vector((0, 0, 1)), 0.008, 0.012, 0.004, 12)
                tubo_camino(bh, [Vector((x + 0.027, y + sg * 0.013, z + 0.003)), Vector((x + L * 0.45, y, z + 0.003)), Vector((x + L, y - sg * 0.004, z + 0.003))], 0.0025, False, 6, 0, 1)
        else:
            tubo_camino(bh, [Vector((x, y, z + 0.004)), Vector((x + L * 0.8, y, z + 0.004)), Vector((x + L * 0.85, y, z + 0.02)), Vector((x + L * 0.95, y, z + 0.02))], 0.004, False, 8, 0, 1)
        y += 0.035


def mesa_inox(bm_, bh, x0, x1, y0, y1, z, semilla, ruedas=True):
    losa(bm_, x0, x1, y0, y1, z - 0.03, z, 0.03)
    losa(bm_, x0 + 0.04, x1 - 0.04, y0 + 0.04, y1 - 0.04, 0.35, 0.37, 0.03)
    for x in (x0 + 0.04, x1 - 0.04):
        for y in (y0 + 0.04, y1 - 0.04):
            tubo(bm_, (x, y, 0.07 if ruedas else 0.0), (x, y, z - 0.03), 0.014, 10)
            if ruedas:
                bmesh.ops.create_uvsphere(bm_, u_segments=10, v_segments=5, radius=0.035, matrix=T((x, y, 0.035)))
    losa(bm_, x0 + 0.05, x1 - 0.05, y0 + 0.05, y1 - 0.05, z, z + 0.012, 0.02)
    herramientas(bh, x0 + 0.06, y0 + 0.06, x1 - 0.06, y1 - 0.06, z + 0.012, semilla)


def robot(cx, cy):
    """Brazo robotico quirurgico de seis ejes sobre un pie atornillado al suelo. Cada tramo es un objeto con el origen
    en su articulacion y es hijo del anterior: base (gira en z), hombro, codo, muneca y herramienta."""
    B = mat("robot_blanco", (0.92, 0.9, 0.86), 0.3)
    J = mat("robot_junta", (0.25, 0.26, 0.28), 0.5, metal=0.3)
    partes = []

    def parte(nombre, bm, m, piv, bisel=0.02):
        o = pieza("robot_" + nombre, bm, m, bisel=bisel, seg=3)
        o.data.transform(T(-Vector(piv)))
        o.matrix_world = T(ORIGEN) @ T(piv)
        if partes:
            o.parent = partes[-1]
            o.matrix_parent_inverse = partes[-1].matrix_world.inverted()
        partes.append(o)
        return o

    b = bmesh.new()
    disco(b, (cx, cy), 0.32, 0.0, 0.05, 48)
    for k in range(8):
        a = 2 * math.pi * k / 8
        perno(b, (cx + 0.27 * math.cos(a), cy + 0.27 * math.sin(a), 0.05), (0, 0, 1), r=0.014, h=0.01)
    torno(b, [(0.24, 0.05), (0.2, 0.3), (0.17, 0.75), (0.19, 0.8), (0.0, 0.8)], (cx, cy, 0.0), seg=40)
    o = parte("pie", b, B, (cx, cy, 0.0))
    o["eje"] = "fijo"
    # base giratoria con el hombro (eje horizontal y)
    b = bmesh.new()
    torno(b, [(0.0, 0.8), (0.19, 0.8), (0.19, 0.95), (0.0, 0.95)], (cx, cy, 0.0), seg=40)
    tubo(b, (cx, cy - 0.17, 1.05), (cx, cy + 0.17, 1.05), 0.13, 32)
    losa(b, cx - 0.13, cx + 0.13, cy - 0.12, cy + 0.12, 0.95, 1.05, 0.06)
    o = parte("base", b, B, (cx, cy, 0.8))
    o["eje"] = "z"
    # brazo: del hombro al codo (hacia -x, la mesa), cubierta abombada
    sh, el = Vector((cx, cy, 1.05)), Vector((cx - 0.55, cy, 1.6))
    b = bmesh.new()
    tubo(b, sh + Vector((0, 0.18, 0)), el + Vector((0, 0.18, 0)), 0.085, 28)
    tubo(b, el + Vector((0, 0.1, 0)), el + Vector((0, 0.26, 0)), 0.1, 28)
    tubo(b, sh + Vector((0, 0.17, 0)), sh + Vector((0, 0.27, 0)), 0.12, 28)
    o = parte("brazo", b, B, sh)
    o["eje"] = "y"
    bj = bmesh.new()
    anillo(bj, sh + Vector((0, 0.175, 0)), Vector((0, 1, 0)), 0.12, 0.135, 0.02, 32)
    anillo(bj, el + Vector((0, 0.1, 0)), Vector((0, 1, 0)), 0.1, 0.112, 0.02, 32)
    oj = pieza("robot_juntas", bj, J)
    oj.parent = o
    oj.matrix_parent_inverse = o.matrix_world.inverted()
    # antebrazo: del codo a la muneca, bajando hacia la mesa
    wr = Vector((cx - 1.05, cy + 0.18, 1.45))
    b = bmesh.new()
    tubo(b, el + Vector((0, 0.18, 0)), wr, 0.065, 24)
    tubo(b, wr + Vector((0.05, 0, 0)), wr - Vector((0.05, 0, 0)), 0.07, 24)
    o = parte("antebrazo", b, B, el + Vector((0, 0.18, 0)))
    o["eje"] = "y"
    # muneca y herramienta: canula fina con pinza en la punta
    b = bmesh.new()
    tubo(b, wr, wr + Vector((-0.08, 0, -0.08)), 0.05, 24)
    tubo(b, wr + Vector((-0.08, 0, -0.08)), wr + Vector((-0.12, 0, -0.42)), 0.012, 16)
    for sg in (-1, 1):
        caja(b, (wr.x - 0.125, wr.y + sg * 0.004 - 0.002, wr.z - 0.47), (wr.x - 0.115, wr.y + sg * 0.004 + 0.002, wr.z - 0.42))
    o = parte("herramienta", b, J, wr, bisel=0.004)
    o["eje"] = "x"
    choque("robot", (cx - 0.32, cy - 0.32, 0), (cx + 0.32, cy + 0.32, 1.2))


def consola_robot(x0, y0):
    """Consola del cirujano: cuerpo redondeado con visor estereo bajo una capucha, apoyabrazos acolchado, dos mandos
    de mano, pedales, pantalla tactil lateral y asiento. El cirujano mira hacia +x."""
    bc, bcp, bm_, bs, bv = (bmesh.new() for _ in range(5))
    losa(bc, x0 + 0.35, x0 + 1.0, y0, y0 + 1.0, 0.0, 1.05, 0.12)                    # cuerpo
    losa(bc, x0 + 0.2, x0 + 0.95, y0 + 0.1, y0 + 0.9, 1.05, 1.55, 0.12)             # cabeza con el visor
    losa(bcp, x0 + 0.05, x0 + 0.3, y0 + 0.2, y0 + 0.8, 1.38, 1.5, 0.06)             # capucha
    losa(bcp, x0 + 0.0, x0 + 0.35, y0 + 0.05, y0 + 0.95, 0.88, 0.94, 0.05)          # apoyabrazos
    for y in (y0 + 0.3, y0 + 0.7):
        tubo(bm_, (x0 + 0.3, y, 1.05), (x0 + 0.22, y, 1.12), 0.012, 10)
        bmesh.ops.create_uvsphere(bm_, u_segments=12, v_segments=6, radius=0.03, matrix=T((x0 + 0.21, y, 1.13)))
        tubo(bm_, (x0 + 0.24, y, 1.38), (x0 + 0.2, y, 1.38), 0.025, 16)             # oculares
    losa(bm_, x0 + 0.05, x0 + 0.35, y0 + 0.15, y0 + 0.85, 0.0, 0.03, 0.03)         # bandeja de pedales
    for k in range(4):
        losa(bm_, x0 + 0.1, x0 + 0.3, y0 + 0.2 + 0.16 * k, y0 + 0.32 + 0.16 * k, 0.03, 0.06, 0.02)
    losa(bs, x0 - 0.75, x0 - 0.3, y0 + 0.28, y0 + 0.72, 0.42, 0.5, 0.1)             # asiento sobre columna y pie
    disco(bm_, (x0 - 0.52, y0 + 0.5), 0.03, 0.06, 0.42, 16)
    disco(bm_, (x0 - 0.52, y0 + 0.5), 0.25, 0.0, 0.06, 32)
    prisma(bc, rect_redondo(y0 + 0.2, y0 + 0.8, 0.05, 0.4, 0.03), lambda yy, zz, t: (x0 + 1.0 + t, yy, 1.05 + zz), 0.0, 0.03)
    v = [bv.verts.new((x0 + 1.031, a, 1.05 + b)) for (a, b) in ((y0 + 0.23, 0.08), (y0 + 0.77, 0.08), (y0 + 0.77, 0.37), (y0 + 0.23, 0.37))]
    bv.faces.new(v)
    pieza("consola", bc, mat("robot_blanco", (0.92, 0.9, 0.86), 0.3), bisel=0.03, seg=4)
    pieza("consola_acolchado", bcp, MT["cojin"], bisel=0.03, seg=4)
    pieza("consola_mandos", bm_, mat("robot_junta", (0.25, 0.26, 0.28), 0.5, metal=0.3), bisel=0.004, seg=2)
    pieza("consola_asiento", bs, MT["cojin"], bisel=0.04, seg=4)
    o = pieza("consola_pantalla", bv, MT["pantalla"], suave=False)
    uv_plano(o, Vector((0, 1, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, "quirofano_robot")
    choque("consola", (x0 - 0.75, y0, 0), (x0 + 1.03, y0 + 1.0, 1.55))


def armario_inox(nombre, x0, x1, y0, y1, frente, semilla):
    """Armario alto de acero con puertas de cristal, baldas con bandejas y frascos sujetos. frente: '-x' o '-y' etc."""
    INOX = mat("acero_inox", (0.75, 0.75, 0.74), 0.25, metal=1.0)
    random.seed(semilla)
    bc, bcr, bv, bt, be, bfix, bba = (bmesh.new() for _ in range(7))
    caja(bc, (x0, y0, 0.0), (x1, y1, 0.1))
    caja(bc, (x0, y0, 2.18), (x1, y1, 2.2))
    if frente == "-x":
        caja(bc, (x1 - 0.02, y0, 0.1), (x1, y1, 2.18))
        for y in (y0, y1 - 0.02):
            caja(bc, (x0, y, 0.1), (x1 - 0.02, y + 0.02, 2.18))
        for z in (0.5, 0.95, 1.4, 1.85):
            caja(bc, (x0 + 0.02, y0 + 0.02, z - 0.015), (x1 - 0.02, y1 - 0.02, z))
            if z < 1.0:
                losa(bba, x0 + 0.06, x1 - 0.08, y0 + 0.06, y1 - 0.06, z, z + 0.04, 0.02)
            else:
                yy = y0 + 0.08
                while yy < y1 - 0.12:
                    tipo = random.choice(TIPOS)
                    r = frasco(bv, bt, be, tipo, ((x0 + x1) / 2 - 0.02, yy + 0.05, z), mira=math.pi)
                    anillo(bfix, Vector(((x0 + x1) / 2 - 0.02, yy + 0.05, z + 0.036)), Vector((0, 0, 1)), r + 0.001, r + 0.008, 0.012, 24)
                    yy += 2 * r + 0.06
                caja(bfix, ((x0 + x1) / 2 + 0.035, y0 + 0.02, z + 0.026), ((x0 + x1) / 2 + 0.045, y1 - 0.02, z + 0.046))
                tubo(bfix, (x0 + 0.03, y0 + 0.02, z + 0.12), (x0 + 0.03, y1 - 0.02, z + 0.12), 0.007, 10)
        for (ya, yb) in ((y0 + 0.02, (y0 + y1) / 2 - 0.003), ((y0 + y1) / 2 + 0.003, y1 - 0.02)):
            caja(bcr, (x0 - 0.012, ya, 0.11), (x0 - 0.004, yb, 2.17))
            yt = yb - 0.05 if ya < (y0 + y1) / 2 else ya + 0.05
            tubo(bfix, (x0 - 0.04, yt, 0.9), (x0 - 0.04, yt, 1.3), 0.009, 10)
            for zz in (0.9, 1.3):
                tubo(bfix, (x0 - 0.012, yt, zz), (x0 - 0.04, yt, zz), 0.006, 8)
    else:  # frente -y
        caja(bc, (x0, y1 - 0.02, 0.1), (x1, y1, 2.18))
        for x in (x0, x1 - 0.02):
            caja(bc, (x, y0, 0.1), (x + 0.02, y1 - 0.02, 2.18))
        for z in (0.5, 0.95, 1.4, 1.85):
            caja(bc, (x0 + 0.02, y0 + 0.02, z - 0.015), (x1 - 0.02, y1 - 0.02, z))
            if z < 1.0:
                losa(bba, x0 + 0.06, x1 - 0.06, y0 + 0.08, y1 - 0.06, z, z + 0.04, 0.02)
            else:
                fila_frascos(bv, bt, be, bfix, x0 + 0.02, x1 - 0.02, (y0 + y1) / 2 + 0.06, -1, z, -math.pi / 2)
                tubo(bfix, (x0 + 0.02, y0 + 0.03, z + 0.12), (x1 - 0.02, y0 + 0.03, z + 0.12), 0.007, 10)
        for (xa, xb) in ((x0 + 0.02, (x0 + x1) / 2 - 0.003), ((x0 + x1) / 2 + 0.003, x1 - 0.02)):
            caja(bcr, (xa, y0 - 0.012, 0.11), (xb, y0 - 0.004, 2.17))
            xt = xb - 0.05 if xa < (x0 + x1) / 2 else xa + 0.05
            tubo(bfix, (xt, y0 - 0.04, 0.9), (xt, y0 - 0.04, 1.3), 0.009, 10)
            for zz in (0.9, 1.3):
                tubo(bfix, (xt, y0 - 0.012, zz), (xt, y0 - 0.04, zz), 0.006, 8)
    pieza(nombre, bc, INOX, bisel=0.006, seg=2)
    pieza(nombre + "_cristal", bcr, MT["cristal"], suave=False)
    pieza(nombre + "_bandejas", bba, INOX, bisel=0.004, seg=1)
    piezas_frascos(nombre, bv, bt, be, bfix)
    choque(nombre, (min(x0, x0 - 0.05), min(y0, y0 - 0.05), 0), (x1, y1, 2.2))


def quirofano_detalle():
    """Lo que se anade al quirofano: tabique con puertas dobles (antequirofano de lavado delante), robot y consola,
    mesa de Mayo sobre la mesa, mesa auxiliar grande, armarios de acero, autoclave y herramientas en las bandejas."""
    INOX = mat("acero_inox", (0.75, 0.75, 0.74), 0.25, metal=1.0)
    tabique("tabique_quirofano", (X0, 2.0), (X1, 2.0), 0.14, [(3.2, 4.8, 2.3)], ALTO)
    puertas_dobles("puertas", 0.0, 2.0, 1.6, 2.3, 0.14)
    rotulo("rotulo_quirofano", "QUIRÓFANO", (0.0, 1.93, 2.62), (1, 0, 0), (0, -1, 0))
    luz_area("luz_ante", (0.0, 0.97), 6.5, 1.4, 260, (1.0, 0.88, 0.75))
    robot(1.35, 3.95)
    consola_robot(-3.0, 5.7)
    # mesa de Mayo: pie en el suelo, columna y bandeja volada sobre las piernas del paciente
    bmy, bh = bmesh.new(), bmesh.new()
    cy = 4.6
    losa(bmy, -1.1, -0.7, cy - 1.45, cy - 1.05, 0.0, 0.04, 0.06)
    tubo(bmy, (-0.9, cy - 1.25, 0.04), (-0.9, cy - 1.25, 1.12), 0.02, 12)
    caja(bmy, (-0.9, cy - 1.28, 1.1), (-0.3, cy - 1.22, 1.12))
    losa(bmy, -0.45, 0.15, cy - 1.42, cy - 1.08, 1.12, 1.14, 0.02)
    herramientas(bh, -0.42, cy - 1.39, 0.12, cy - 1.11, 1.14, 5)
    # mesa auxiliar grande para el instrumental, junto al tabique
    mesa_inox(bmy, bh, -3.0, -1.8, 2.45, 3.15, 0.9, 9)
    for (mx, my) in ((1.6, 3.2), (1.6, 4.8)):           # las dos mesas de hospital.py
        herramientas(bh, mx - 0.3, my - 0.16, mx + 0.3, my + 0.16, 0.935, int(my * 10))
    # antequirofano: autoclave sobre su mueble y carro de lavado de instrumental
    bau, bpu = bmesh.new(), bmesh.new()
    losa(bau, 2.3, 3.35, 0.0, 0.62, 0.0, 0.85, 0.04)
    losa(bau, 2.28, 3.37, 0.0, 0.66, 0.85, 0.9, 0.04)
    losa(bau, 2.4, 3.25, 0.05, 0.6, 0.9, 1.45, 0.08)
    prisma(bpu, [(2.82 + 0.2 * math.cos(2 * math.pi * k / 40), 1.17 + 0.2 * math.sin(2 * math.pi * k / 40)) for k in range(40)], lambda x, z, t: (x, 0.6 + t, z), 0.0, 0.025)
    tubo(bpu, (3.0, 0.63, 1.17), (3.1, 0.63, 1.17), 0.012, 10)
    pieza("autoclave", bau, INOX, bisel=0.012, seg=3)
    pieza("autoclave_puerta", bpu, MT["blanco"], bisel=0.008, seg=2)
    choque("autoclave", (2.28, 0.0, 0.0), (3.37, 0.66, 1.45))
    mesa_inox(bmy, bh, -1.6, -0.6, 0.4, 1.0, 0.9, 13)
    pieza("mesas_aux", bmy, INOX, bisel=0.004, seg=2)
    pieza("herramientas", bh, INOX, bisel=0.0)
    choque("mayo", (-1.1, cy - 1.45, 0), (0.15, cy - 1.05, 1.14))
    choque("mesa_aux", (-3.0, 2.45, 0), (-1.8, 3.15, 0.92))
    choque("mesa_lavado", (-1.6, 0.4, 0), (-0.6, 1.0, 0.92))
    armario_inox("armario_ante", 3.42, 3.95, 0.25, 1.75, "-x", 31)
    armario_inox("armario_fondo", 1.0, 2.6, 6.42, 6.97, "-y", 37)


# ============================================================================================ sala de espera
def espera_detalle():
    """Sala de espera partida: espera publica delante (y < 4,33) y triaje detras, con una puerta de bolsillo entre
    las dos y una boca de pasillo en el fondo para llevar al paciente a la enfermeria. Expendedora, papeleras y mas plantas."""
    random.seed(17)
    tabique("tabique_triaje", (X0, 4.4), (X1, 4.4), 0.14, [(3.4, 4.6, 2.2)], ALTO, bolsillo=True)
    puerta_bolsillo("puerta_triaje", (X0, 4.4), (X1, 4.4), 0.14, 3.4, 4.6, 2.2)
    rotulo("rotulo_triaje", "TRIAJE", (1.25, 4.33, 2.5), (1, 0, 0), (0, -1, 0))
    rotulo("rotulo_enfermeria", "ENFERMERÍA", (2.6, 7.0, 2.6), (1, 0, 0), (0, -1, 0))
    luz_area("luz_triaje", (0.0, 5.73), 7.0, 2.0, 320, (1.0, 0.9, 0.8))
    bs, bb, bmos, bmac, bti, bh = (bmesh.new() for _ in range(6))
    # asientos: dos filas de cinco, como antes, mas cerca de la entrada
    for y0 in (1.3, 2.6):
        x0 = -3.4
        for k in range(5):
            x = x0 + k * 0.62
            losa(bs, x, x + 0.56, y0, y0 + 0.52, 0.42, 0.52, 0.1)
            prisma(bs, rect_redondo(x, x + 0.56, 0.58, 1.05, 0.1), lambda a, b, t, y0=y0: (a, y0 + 0.52 + t, b), 0.0, 0.08)
            caja(bb, (x + 0.24, y0 + 0.36, 0.35), (x + 0.32, y0 + 0.62, 0.42))
        caja(bb, (x0, y0 + 0.30, 0.30), (x0 + 5 * 0.62 - 0.06, y0 + 0.42, 0.36))
        for x in (x0 + 0.3, x0 + 5 * 0.62 - 0.36):
            caja(bb, (x - 0.04, y0 + 0.30, 0.0), (x + 0.04, y0 + 0.42, 0.30))
            caja(bb, (x - 0.12, y0 + 0.16, 0.0), (x + 0.12, y0 + 0.56, 0.02))
        choque("asientos_%d" % int(y0 * 10), (x0, y0, 0), (x0 + 3.1, y0 + 0.62, 1.05))
    # recepcion recta con los cantos redondos, delante del tabique
    losa(bmos, 1.4, 3.3, 3.0, 3.55, 0.0, 1.05, 0.2)
    losa(bmos, 1.35, 3.35, 2.95, 3.6, 1.05, 1.1, 0.22)
    losa(bmos, 1.5, 3.2, 3.55, 3.9, 0.7, 0.74, 0.08)
    viv = cojin_plano(bs, (0, 3.0, 0), X, -Y, 1.6, 3.1, 0.2, 0.95, grosor=0.06, borde=0.05)
    choque("recepcion", (1.35, 2.95, 0), (3.35, 3.9, 1.1))
    # jardineras: las de las esquinas y cuatro mas, y macetas redondas altas en el triaje
    for (px, py) in ((-3.45, 0.55), (3.45, 0.55), (-3.45, 3.8), (0.4, 3.9), (3.45, 6.45), (-0.3, 6.5)):
        losa(bmac, px - 0.35, px + 0.35, py - 0.35, py + 0.35, 0.0, 0.62, 0.14)
        losa(bti, px - 0.29, px + 0.29, py - 0.29, py + 0.29, 0.62, 0.64, 0.1)
        for k in range(3):
            planta_maceta(bh, None, Vector((px + 0.1 * math.cos(2 * k), py + 0.1 * math.sin(2 * k), 0.64)), 1.4, 12)
        choque("maceta_%d_%d" % (int(px * 10), int(py * 10)), (px - 0.35, py - 0.35, 0), (px + 0.35, py + 0.35, 0.64))
    for (px, py) in ((-0.8, 3.95), (2.8, 4.85)):
        torno(bmac, [(0.0, 0.0), (0.16, 0.0), (0.2, 0.05), (0.22, 0.55), (0.2, 0.58), (0.0, 0.58)], (px, py, 0.0), seg=32)
        disco(bti, (px, py), 0.18, 0.58, 0.6, 24)
        for k in range(2):
            planta_maceta(bh, None, Vector((px + 0.06 * math.cos(3 * k), py + 0.06 * math.sin(3 * k), 0.6)), 1.6, 10)
        choque("maceta_r_%d" % int(px * 10), (px - 0.22, py - 0.22, 0), (px + 0.22, py + 0.22, 0.6))
    pieza("recepcion", bmos, MT["mueble"], bisel=0.015, seg=3)
    pieza("asientos", bs, MT["cojin"], bisel=0.03, seg=4)
    pieza("asientos_bastidor", bb, MT["metal"], bisel=0.006, seg=2)
    pieza("macetas", bmac, MT["mueble"], bisel=0.02, seg=3)
    pieza("macetas_tierra", bti, mat("tierra_jardin", (0.16, 0.1, 0.06), 0.95), suave=False)
    pieza("plantas", bh, [mat("hoja_verde", (0.12, 0.36, 0.12), 0.55), mat("hoja_verde_clara", (0.3, 0.52, 0.18), 0.55)])
    # pantalla de turnos en el muro de babor
    bp, bv = bmesh.new(), bmesh.new()
    prisma(bp, rect_redondo(2.6, 4.0, 1.6, 2.4, 0.06), lambda a, b, t: (X0 + t, a, b), 0.0, 0.05)
    v = [bv.verts.new((X0 + 0.052, a, b)) for (a, b) in ((2.66, 1.66), (3.94, 1.66), (3.94, 2.34), (2.66, 2.34))]
    bv.faces.new(v)
    pieza("pantalla_marco", bp, MT["estructura"], bisel=0.01, seg=2)
    o = pieza("pantalla", bv, MT["pantalla"], suave=False)
    uv_plano(o, Vector((0, 1, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, "hospital_turnos")
    expendedora(3.22, 1.0)
    papeleras(3.55, 2.25)
    triaje()


def expendedora(x0, y0):
    """Maquina expendedora contra el muro de estribor, frente hacia -x: cuerpo, cristal, cinco baldas de espirales con
    productos, cabecera luminosa, panel de teclas, ranura y bandeja de recogida. Patas niveladoras."""
    x1, y1 = 3.88, y0 + 0.95
    bc, bcr, bp, bes, bl, bk = (bmesh.new() for _ in range(6))
    # mueble hueco: trasera, costados, zocalo con la bandeja, cabecera y columna de mandos; el escaparate queda
    # abierto detras del cristal
    caja(bc, (x1 - 0.04, y0, 0.06), (x1, y1, 1.85))
    caja(bc, (x0, y0, 0.06), (x1 - 0.04, y0 + 0.04, 1.85))
    caja(bc, (x0, y1 - 0.04, 0.06), (x1 - 0.04, y1, 1.85))
    caja(bc, (x0, y0 + 0.04, 0.06), (x1 - 0.04, y1 - 0.04, 0.55))
    caja(bc, (x0, y0 + 0.04, 1.62), (x1 - 0.04, y1 - 0.04, 1.85))
    caja(bc, (x0, y0 + 0.66, 0.55), (x1 - 0.04, y1 - 0.04, 1.62))
    for x in (x0 + 0.08, x1 - 0.08):
        for y in (y0 + 0.08, y1 - 0.08):
            disco(bk, (x, y), 0.03, 0.0, 0.06, 16)
    caja(bcr, (x0 - 0.01, y0 + 0.04, 0.55), (x0 + 0.0, y0 + 0.66, 1.62))
    colores = [mat("producto_%d" % i, c, 0.4) for i, c in enumerate(((0.8, 0.15, 0.1), (0.15, 0.4, 0.75), (0.95, 0.75, 0.1), (0.2, 0.6, 0.25)))]
    for i, z in enumerate((0.62, 0.82, 1.02, 1.22, 1.42)):
        caja(bc, (x0 + 0.02, y0 + 0.06, z - 0.01), (x1 - 0.05, y0 + 0.66, z))
        for j in range(5):
            yc = y0 + 0.12 + j * 0.115
            pts = [Vector((x0 + 0.05 + 0.02 * k, yc + 0.035 * math.cos(k * 1.3), z + 0.04 + 0.035 * math.sin(k * 1.3))) for k in range(26)]
            tubo_camino(bes, pts, 0.003, False, 6, 0, 0)
            for k in range(3):
                caja(bp, (x0 + 0.08 + 0.15 * k, yc - 0.035, z + 0.004), (x0 + 0.2 + 0.15 * k, yc + 0.035, z + 0.13), mi=(i + j) % 4)
    losa(bl, x0 - 0.012, x0, y0 + 0.05, y1 - 0.05, 1.68, 1.8, 0.03)
    prisma(bk, rect_redondo(y0 + 0.7, y0 + 0.9, 0.95, 1.5, 0.02), lambda yy, zz, t: (x0 - t, yy, zz), 0.0, 0.015)
    for k in range(4):
        for m in range(3):
            caja(bk, (x0 - 0.022, y0 + 0.72 + 0.055 * m, 1.05 + 0.06 * k), (x0 - 0.015, y0 + 0.765 + 0.055 * m, 1.095 + 0.06 * k))
    caja(bk, (x0 - 0.02, y0 + 0.76, 1.32), (x0 - 0.015, y0 + 0.84, 1.33))
    prisma(bk, rect_redondo(y0 + 0.1, y0 + 0.62, 0.2, 0.42, 0.04), lambda yy, zz, t: (x0 - t, yy, zz), 0.0, 0.02)
    pieza("expendedora", bc, mat("expendedora_roja", (0.6, 0.12, 0.1), 0.35), bisel=0.02, seg=3)
    pieza("expendedora_cristal", bcr, MT["cristal"], suave=False)
    pieza("expendedora_productos", bp, colores, bisel=0.008, seg=2)
    pieza("expendedora_espirales", bes, MT["metal"])
    pieza("expendedora_cabecera", bl, MT["luz_fria"], bisel=0.006, seg=1)
    pieza("expendedora_mandos", bk, MT["estructura"], bisel=0.004, seg=1)
    luz_area("luz_expendedora", (x0 + 0.3, y0 + 0.36), 0.3, 0.55, 12, (0.85, 0.93, 1.0), z=1.6)
    choque("expendedora", (x0 - 0.02, y0, 0), (x1, y1, 1.85))


def papeleras(x, y):
    """Dos papeleras de pedal (restos y envases) contra la pared: cuerpo redondeado, tapa con bisagra y pedal."""
    bc, bt, bp = bmesh.new(), bmesh.new(), bmesh.new()
    for k, m in enumerate(("restos", "envases")):
        cy = y + k * 0.42
        torno(bc, [(0.0, 0.0), (0.15, 0.0), (0.17, 0.03), (0.18, 0.66), (0.0, 0.66)], (x, cy, 0.0), seg=32, mi=k)
        torno(bt, [(0.0, 0.66), (0.185, 0.66), (0.185, 0.69), (0.15, 0.72), (0.0, 0.73)], (x, cy, 0.0), seg=32)
        caja(bp, (x - 0.26, cy - 0.06, 0.02), (x - 0.15, cy + 0.06, 0.05))
        tubo(bp, (x + 0.17, cy - 0.05, 0.69), (x + 0.17, cy + 0.05, 0.69), 0.012, 10)
        choque("papelera_%s" % m, (x - 0.26, cy - 0.19, 0), (x + 0.19, cy + 0.19, 0.73))
    pieza("papeleras", bc, [mat("papelera_gris", (0.35, 0.36, 0.38), 0.4), mat("papelera_amarilla", (0.9, 0.72, 0.15), 0.4)], bisel=0.006, seg=2)
    pieza("papeleras_tapa", bt, MT["metal"], bisel=0.006, seg=2)
    pieza("papeleras_pedal", bp, MT["estructura"], bisel=0.004, seg=1)


def triaje():
    """Triaje: camilla de exploracion contra babor, escritorio con silla, silla del paciente y un lavabo."""
    bb, bm_, bh, bd, bs = (bmesh.new() for _ in range(5))
    # camilla de exploracion: dos pies de chapa, tablero y respaldo inclinado, rollo de papel
    for x in (-3.55, -2.25):
        losa(bb, x - 0.15, x + 0.15, 5.0, 5.7, 0.0, 0.62, 0.05)
    losa(bm_, -3.7, -2.0, 5.0, 5.7, 0.62, 0.72, 0.06)
    pts = [(-3.7, 0.72), (-3.18, 0.72), (-3.18, 0.8), (-3.55, 1.05), (-3.72, 1.05)]
    prisma(bm_, pts, lambda a, b, t: (a, 5.0 + t, b), 0.02, 0.68)
    tubo(bh, (-1.98, 5.05, 0.66), (-1.98, 5.65, 0.66), 0.05, 24)
    for y in (5.02, 5.68):
        caja(bh, (-2.0, y - 0.01, 0.6), (-1.96, y + 0.01, 0.7))
    # escritorio contra el fondo a estribor y silla
    losa(bd, 1.6, 3.6, 6.35, 6.98, 0.72, 0.76, 0.06)
    for x0 in (1.65, 3.05):
        losa(bd, x0, x0 + 0.5, 6.4, 6.98, 0.0, 0.72, 0.04)
    losa(bs, 2.35, 2.85, 5.6, 6.1, 0.45, 0.53, 0.12)
    prisma(bs, rect_redondo(2.38, 2.82, 0.58, 0.98, 0.1), lambda a, b, t: (a, 5.57 + t, b), 0.0, 0.07)
    disco(bh, (2.6, 5.85), 0.03, 0.08, 0.45, 16)
    caja(bh, (2.58, 5.55, 0.47), (2.62, 5.6, 0.8))
    for k in range(5):
        a = 2 * math.pi * k / 5
        p = Vector((2.6 + 0.28 * math.cos(a), 5.85 + 0.28 * math.sin(a), 0.07))
        tubo(bh, (2.6, 5.85, 0.08), p, 0.015, 8)
        bmesh.ops.create_uvsphere(bh, u_segments=10, v_segments=5, radius=0.025, matrix=T(p - Vector((0, 0, 0.045))))
    pieza("triaje_camilla_pies", bb, MT["blanco"], bisel=0.015, seg=3)
    pieza("triaje_camilla", bm_, MT["cojin"], bisel=0.03, seg=4)
    pieza("triaje_herrajes", bh, MT["metal"], bisel=0.002, seg=1)
    pieza("triaje_escritorio", bd, MT["mueble"], bisel=0.012, seg=3)
    pieza("triaje_silla", bs, MT["cojin"], bisel=0.03, seg=3)
    choque("triaje_camilla", (-3.72, 5.0, 0), (-1.93, 5.7, 1.05))
    choque("triaje_escritorio", (1.6, 6.35, 0), (3.6, 7.0, 0.76))
