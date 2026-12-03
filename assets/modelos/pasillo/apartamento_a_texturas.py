# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Texturas y relieve del apartamento A, sintetizadas aqui con numpy (sin fotos ni recursos de terceros):
# para cada material, un color (albedo) y un mapa de normales, ambos repetibles sin costuras (ruido filtrado
# por FFT). Se guardan en texturas/apto_*.png (CC BY-SA 4.0, como los modelos) y se proyectan con UV de caja
# en metros reales. Lo ejecuta apartamento_a.py al final, antes de guardar.
import os
import numpy as np
import bpy
import bmesh

N = 512
DIR = os.path.join(AQUI, "texturas")
os.makedirs(DIR, exist_ok=True)
rng = np.random.default_rng(5)
_k = np.fft.fftfreq(N) * N                       # frecuencia en ciclos por tesela
KX, KY = np.meshgrid(_k, _k)                     # KX recorre U (columnas), KY recorre V (filas)


def ruido(corte_u, corte_v=None):
    """Ruido repetible: blanco filtrado en frecuencia con un corte gaussiano (anisotropo si corte_u != corte_v)."""
    corte_v = corte_u if corte_v is None else corte_v
    f = np.fft.fft2(rng.standard_normal((N, N)))
    f *= np.exp(-((KX / corte_u) ** 2 + (KY / corte_v) ** 2))
    r = np.real(np.fft.ifft2(f))
    return (r - r.mean()) / (r.std() + 1e-9)


def guardar(nombre, rgb, alto, fuerza):
    """rgb y alto (N x N); el mapa de normales sale de las pendientes del alto (envolviendo los bordes)."""
    dx = (np.roll(alto, -1, 1) - np.roll(alto, 1, 1)) * 0.5
    dy = (np.roll(alto, -1, 0) - np.roll(alto, 1, 0)) * 0.5
    n = np.dstack((-dx * fuerza, -dy * fuerza, np.ones_like(alto)))
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    rutas = []
    for sufijo, datos, lineal in (("color", np.clip(rgb, 0, 1), False), ("normal", n * 0.5 + 0.5, True)):
        nombre_img = "apto_%s_%s" % (nombre, sufijo)
        img = bpy.data.images.get(nombre_img) or bpy.data.images.new(nombre_img, N, N, alpha=False)
        rgba = np.dstack((datos, np.ones((N, N)))).astype(np.float32)
        img.pixels.foreach_set(rgba.ravel())
        ruta = os.path.join(DIR, nombre_img + ".png")
        img.filepath_raw = ruta
        img.file_format = "PNG"
        img.save()
        if lineal:
            img.colorspace_settings.name = "Non-Color"
        rutas.append(img)
    return rutas


def color(base, var):
    return np.dstack([np.clip(base[i] * (1.0 + var), 0, 1) for i in range(3)])


V, U = np.meshgrid(np.arange(N) / N, np.arange(N) / N, indexing="ij")    # V filas, U columnas


def madera_bambu(base):
    """Tarima de bambu prensado barnizado: tablas de 1/6 de tesela a lo largo de U, fibra muy estirada,
    nudos (lineas transversales claras) y juntas oscuras entre tablas y en las testas, a tresbolillo."""
    fibra = ruido(3, 90) * 0.6 + ruido(10, 160) * 0.25
    tabla = np.floor(V * 6)
    desfase = (tabla * 0.37) % 1.0
    u2 = (U + desfase) % 1.0
    nudo = np.exp(-(((u2 * 3) % 1.0 - 0.5) / 0.012) ** 2) * 0.5
    tono = ((tabla * 0.61) % 1.0 - 0.5) * 0.18                   # cada tabla, un tono algo distinto
    junta_l = np.exp(-(((V * 6) % 1.0) / 0.012) ** 2) + np.exp(-((1 - (V * 6) % 1.0) / 0.012) ** 2)
    junta_t = np.exp(-((u2 % 0.5) / 0.004) ** 2)
    junta = np.clip(junta_l + junta_t, 0, 1)
    var = fibra * 0.12 + nudo * 0.2 + tono - junta * 0.3
    alto = fibra * 0.15 + nudo * 0.25 - junta * 0.5
    return color(base, var), alto, 1.5


def tela(base):
    """Tejido de sofa: trama y urdimbre finas con un poco de irregularidad."""
    t = np.sin(U * 2 * np.pi * 96) * np.sin(V * 2 * np.pi * 96)
    irreg = ruido(40) * 0.35 + ruido(6) * 0.25
    alto = t * 0.6 + irreg * 0.3
    return color(base, t * 0.06 + irreg * 0.06), alto, 2.5


def piel(base):
    """Acolchado: polipiel con poro fino y leves arrugas."""
    poro = ruido(160) * 0.5
    arruga = ruido(30, 40) * 0.5
    alto = poro * 0.5 + arruga * 0.8
    return color(base, poro * 0.012 + arruga * 0.015), alto, 1.0


def yeso(base):
    alto = ruido(60) * 0.25 + ruido(8) * 0.4
    return color(base, alto * 0.01), alto, 0.5


def piedra(base):
    """Encimera de cuarzo: motas claras y oscuras sobre fondo uniforme."""
    m = ruido(150)
    motas = np.where(m > 1.9, 0.18, 0.0) - np.where(m < -2.1, 0.25, 0.0)
    nube = ruido(5) * 0.04
    return color(base, motas + nube), motas * 0.4, 0.6


def metal(base):
    """Acero cepillado: rayas muy largas a lo largo de U."""
    raya = ruido(2, 200) * 0.7 + ruido(30) * 0.15
    return color(base, raya * 0.08), raya * 0.4, 1.2


def alfombra(base):
    fibra = ruido(180) * 0.7 + ruido(12) * 0.3
    return color(base, fibra * 0.12), fibra, 3.0


def sillares(base):
    """Cauce del rio: sillares de piedra tallada como los de un puente, a soga en 5 hiladas por tesela (2 o 3
    piezas por hilada, desfasadas), con junta de mortero hundida, aristas gastadas y la cara picada a cincel.
    El juego solo usa el color: el relieve va tambien horneado en el (juntas en sombra, aristas con luz)."""
    filas = 5
    fila = np.floor(V * filas)
    fv = (V * filas) % 1.0
    piezas = 2 + (np.floor(fila * 7.3) % 2)                      # 2 o 3 sillares por hilada
    desfase = (fila * 0.383 + 0.17) % 1.0
    su = ((U + desfase) % 1.0) * piezas
    pieza = np.floor(su)
    fu = su % 1.0
    # distancia al borde del sillar, en fraccion de alto de hilada (los sillares son mas largos que altos)
    largo = filas / piezas
    borde = np.minimum(np.minimum(fu, 1 - fu) * largo, np.minimum(fv, 1 - fv))
    borde = borde + ruido(30) * 0.012 + ruido(90) * 0.006       # aristas irregulares, no de regla
    junta = np.clip(1 - borde / 0.045, 0, 1)                     # mortero
    arista = np.clip(1 - (borde - 0.045) / 0.12, 0, 1) * (1 - junta)   # biselado gastado junto a la junta
    sello = (fila * 13.1 + pieza * 5.7) % 1.0                    # cada sillar, su tono
    tono = (sello - 0.5) * 0.55
    picado = ruido(140) * 0.6 + ruido(45) * 0.4
    vetas = np.abs(ruido(4, 12)) * 0.25
    luz = np.clip((fu - 0.5) * 0.0 + (0.5 - fv), -0.5, 0.5)      # la cara de arriba de cada pieza, algo mas clara
    var = tono + picado * 0.10 - vetas * 0.2 - arista * 0.35 + luz * arista * 0.4
    rgb = color(base, var)
    mortero = np.dstack([np.full((N, N), c) for c in (0.30, 0.29, 0.26)]) * (1 + ruido(120)[..., None] * 0.08)
    rgb = rgb * (1 - junta[..., None]) + mortero * junta[..., None] * 0.3
    alto = -junta * 1.0 - arista * 0.4 + picado * 0.08
    return rgb, alto, 2.0


def canto(base):
    """Canto rodado de rio: granito pulido por el agua, con moteado fino claro y oscuro, manchas y alguna veta."""
    m = ruido(170)
    motas = np.where(m > 1.6, 0.22, 0.0) - np.where(m < -1.5, 0.30, 0.0)
    grano = ruido(70) * 0.06
    mancha = ruido(5) * 0.10 + ruido(14) * 0.06
    veta = np.exp(-(ruido(3, 3) / 0.06) ** 2) * 0.35
    rgb = color(base, motas + grano + mancha + veta)
    calido = ruido(4)[..., None] * np.array((0.025, 0.012, -0.01))     # algunos mas ocres, otros mas frios
    return np.clip(rgb + calido, 0, 1), motas * 0.3 + grano, 0.8


def hoja_nenufar(base):
    """Hoja de nenufar vista desde arriba (no se repite: va con UV de disco, centro en 0,5). Nervios que salen del
    centro y se abren hacia el borde, ceroso con manchas, borde algo rojizo y mas claro, y el ombligo del peciolo."""
    x, y = U - 0.5, V - 0.5
    r = np.sqrt(x * x + y * y) * 2.0
    ang = np.arctan2(y, x)
    nervio = np.exp(-((np.sin(ang * 13 + r * 0.6) ) / (0.05 + 0.03 * r)) ** 2) * np.clip(r * 3, 0, 1) * np.clip(1.1 - r, 0, 1)
    fino = np.exp(-((np.sin(ang * 52 + ruido(20) * 0.2)) / 0.12) ** 2) * 0.35
    mancha = ruido(10) * 0.12 + ruido(40) * 0.05
    var = mancha * 1.3 + nervio * 0.75 + fino * 0.3 - np.clip(r - 0.8, 0, 0.2) * 0.6
    rgb = color(base, var)
    rojo = np.clip((r - 0.84) / 0.12, 0, 1)[..., None] * np.array((0.22, -0.05, -0.02))
    amarillo = (nervio * 0.9 + fino * 0.25)[..., None] * np.array((0.10, 0.08, -0.02))   # nervios claros y amarillentos
    ombligo = np.exp(-(r / 0.05) ** 2)[..., None] * np.array((0.25, 0.25, 0.08))
    return np.clip(rgb + rojo + ombligo + amarillo, 0, 1), nervio * 0.5 + mancha, 1.0


# material -> (generador, metros por tesela)
TABLA = {
    "apto_madera_barnizada": (madera_bambu, 1.2),
    "apto_tela_sofa": (tela, 0.5),
    "apto_cojin": (piel, 0.6),
    "apto_acolchado_plano": (piel, 0.8),
    "apto_pared": (yeso, 2.0),
    "apto_forjado": (yeso, 2.0),
    "apto_fachada": (metal, 2.0),
    "apto_metal_oscuro": (metal, 1.0),
    "apto_encimera": (piedra, 1.0),
    "apto_frente_cocina": (yeso, 1.5),
    "apto_alfombra": (alfombra, 0.8),
    "apto_piedra": (sillares, 0.9),
    "apto_canto": (canto, 0.25),
    "apto_nenufar": (hoja_nenufar, None),     # None: no lleva UV de caja, la hoja trae la suya (disco)
    "apto_bambu": (madera_bambu, 0.6),
    "apto_acero_blindaje": (metal, 1.0),
}

ESCALA = {}
for nombre, (gen, metros) in TABLA.items():
    m = bpy.data.materials.get(nombre)
    if not m:
        continue
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    base = tuple(b.inputs["Base Color"].default_value)[:3]
    rgb, alto, fuerza = gen(base)
    col_img, nor_img = guardar(nombre.replace("apto_", ""), rgb, alto, fuerza)
    nt = m.node_tree
    tc = nt.nodes.new("ShaderNodeTexImage")
    tc.image = col_img
    nt.links.new(tc.outputs["Color"], b.inputs["Base Color"])
    tn = nt.nodes.new("ShaderNodeTexImage")
    tn.image = nor_img
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(tn.outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    if metros:
        ESCALA[nombre] = metros

# UV de caja en metros: cada cara se proyecta sobre el plano de su eje dominante
for o in list(col.all_objects) + list(techo_col.all_objects):
    if o.type != "MESH" or not o.data.materials:
        continue
    metros = ESCALA.get(o.data.materials[0].name)
    if not metros:
        continue
    bm = bmesh.new()
    bm.from_mesh(o.data)
    uv = bm.loops.layers.uv.verify()
    for f in bm.faces:
        ax = max(range(3), key=lambda i: abs(f.normal[i]))
        for lp in f.loops:
            c = lp.vert.co
            a, b2 = ((c.y, c.z), (c.x, c.z), (c.x, c.y))[ax]
            lp[uv].uv = (a / metros, b2 / metros)
    bm.to_mesh(o.data)
    bm.free()
print("texturas del apartamento listas:", len(ESCALA))
