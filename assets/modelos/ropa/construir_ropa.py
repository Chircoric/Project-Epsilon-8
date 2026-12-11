# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# construir_ropa.py - Lote de prendas modernas sacadas de la superficie del cuerpo, en Blender.
#
#   blender --background --factory-startup ..\avatar\avatar.blend --python construir_ropa.py -- ropa.blend [hoja]
#
# NO guarda avatar.blend: solo lo lee. Escribe en la ruta dada (por defecto ropa.blend, junto al guion)
# unicamente las prendas, con las mismas formas (shape keys) que el cuerpo, para que el juego las mezcle
# igual que la ropa interior. Con "hoja" saca ademas dos hojas de capturas (frente/espalda y con otra
# complexion) en esta carpeta.
#
# Cada prenda es un conjunto de campos escalares sobre la posicion neutra del cuerpo (>= 0 se queda):
# se recortan los triangulos del cuerpo con ellos, se separan de la piel a lo largo de la normal
# (con relieves: cuello, puños, bolsillos) y se repiten para cada forma del cuerpo. La falda y el
# vestido llevan ademas una pieza de anillos que se abre alrededor de las piernas, calculada para
# cada forma del cuerpo con la envolvente de cada altura.
#
# Es repetible: no depende de ninguna escena anterior.

import math
import os
import sys

import bpy
import numpy as np

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
sys.dont_write_bytecode = True
import captura  # noqa: E402
import holgura as hg  # noqa: E402

cuerpo = bpy.data.objects["cuerpo"]
me = cuerpo.data
claves = me.shape_keys.key_blocks
N = len(me.vertices)


def coords(clave):
    a = np.empty(N * 3, dtype=np.float32)
    clave.data.foreach_get("co", a)
    return a.reshape(-1, 3).astype(np.float64)


base = coords(claves["Basis"])
me.calc_loop_triangles()
T = np.array([tuple(t.vertices) for t in me.loop_triangles])


# --- Campos escalares -------------------------------------------------------------------------
def suave(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3 - 2 * t)


# Brazo izquierdo (+x) como linea quebrada hombro -> codo -> muñeca, medida en el cuerpo neutro.
BRAZO = np.array([[0.18, -0.012, 1.385], [0.40, -0.08, 1.20], [0.50, -0.24, 1.08], [0.57, -0.33, 0.93]])  # el ultimo tramo es la mano
YUGO = 1.40  # altura (cuerpo neutro) donde acaba el canesu y empieza la caida de la tela
BRAZO_LARGO = float(sum(np.linalg.norm(BRAZO[i + 1] - BRAZO[i]) for i in range(len(BRAZO) - 1)))


def brazo(P):
    """(u, radio): distancia recorrida a lo largo del brazo y distancia al eje (espejado en x)."""
    q = P.copy()
    q[:, 0] = np.abs(q[:, 0])
    mejor_r = np.full(len(q), 1e9)
    mejor_u = np.zeros(len(q))
    antes = 0.0
    for i in range(len(BRAZO) - 1):
        a, b = BRAZO[i], BRAZO[i + 1]
        ab = b - a
        L = np.linalg.norm(ab)
        t = np.clip(((q - a) @ ab) / (L * L), 0.0, 1.0)
        r = np.linalg.norm(q - (a + t[:, None] * ab), axis=1)
        mas = r < mejor_r
        mejor_r = np.where(mas, r, mejor_r)
        mejor_u = np.where(mas, antes + t * L, mejor_u)
        antes += L
    return mejor_u, mejor_r


def manga(u_fin, radio=0.115):
    """>= 0 fuera del brazo o antes de u_fin: la manga acaba ahi."""
    def f(P):
        u, r = brazo(P)
        return np.maximum(u_fin - u, r - radio)
    return f


def escote(delante):
    """>= 0 fuera del hueco del cuello; delante = altura del borde por delante (por detras siempre 1,455)."""
    def f(P):
        atras = suave((P[:, 1] + 0.06) / 0.08)
        desde = delante + (1.455 - delante) * atras
        ancho = 0.074 * np.sqrt(np.clip((P[:, 2] - desde) / 0.055, 0.0, 1.0))
        return np.abs(P[:, 0]) - ancho + 1e-5
    return f


def sisa(P):
    z = P[:, 2]
    ancho = np.interp(z, [1.17, 1.30, 1.35, 1.43, 1.56], [0.20, 0.19, 0.158, 0.122, 0.118])
    return ancho - np.abs(P[:, 0])


def desde_z(z):
    return lambda P: P[:, 2] - z


def hasta_z(z):
    return lambda P: z - P[:, 2]


def caja(P, x0, x1, z0, z1, s=0.012):
    """1 dentro del rectangulo (|x| entre x0 y x1, z entre z0 y z1), con borde suave."""
    x = np.abs(P[:, 0])
    z = P[:, 2]
    return suave((x - x0) / s) * suave((x1 - x) / s) * suave((z - z0) / s) * suave((z1 - z) / s)


def delante(P, y=-0.05):
    return suave((y - P[:, 1]) / 0.04)


def detras(P, y=-0.02):
    return suave((P[:, 1] - y) / 0.04)


# --- Superficies sacadas del cuerpo -----------------------------------------------------------
def normales(P):
    nf = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    nv = np.zeros_like(P)
    for c in range(3):
        np.add.at(nv, T[:, c], nf)
    return nv / np.maximum(np.linalg.norm(nv, axis=1, keepdims=True), 1e-12)


class Superficie:
    def __init__(self, campos, relieve, corte=None):
        """corte: dict con holgura (m), torso/brazo/pierna (estrechamiento por metro al caer; None = sin
        esa region), elastico (funcion 0..1 de la posicion neutra) y lisura (pasadas de alisado)."""
        self.campos = campos
        self.corte = corte
        F = np.stack([c(base) for c in campos], axis=1)
        FT = F[T]
        completo = (FT >= 0).all(axis=(1, 2))
        fuera = (FT < 0).all(axis=1).any(axis=1)
        mapa, self.verts, self.caras = {}, [], []

        def indice(v):
            k = tuple((i, round(w, 6)) for i, w in v if w > 1e-6)
            if k not in mapa:
                mapa[k] = len(self.verts)
                self.verts.append(v)
            return mapa[k]

        cache = {}

        def valor(v, fi):
            if len(v) == 1:
                return F[v[0][0], fi]
            k = (v, fi)
            if k not in cache:
                p = sum(base[i] * w for i, w in v)
                cache[k] = float(campos[fi](p[None])[0])
            return cache[k]

        def recortar(poli, fi):
            out = []
            vals = [valor(v, fi) for v in poli]
            n = len(poli)
            for i, a in enumerate(poli):
                b = poli[(i + 1) % n]
                fa, fb = vals[i], vals[(i + 1) % n]
                if fa >= 0:
                    out.append(a)
                if (fa >= 0) != (fb >= 0):
                    # Siempre en el mismo orden: los dos triangulos de una arista dan el mismo punto.
                    p, q, fp, fq = (a, b, fa, fb) if a <= b else (b, a, fb, fa)
                    t = fp / (fp - fq)
                    suma = {}
                    for i2, w in p:
                        suma[i2] = suma.get(i2, 0.0) + w * (1 - t)
                    for i2, w in q:
                        suma[i2] = suma.get(i2, 0.0) + w * t
                    out.append(tuple(sorted(suma.items())))
            return out

        for ti, t in enumerate(T):
            if fuera[ti]:
                continue
            if completo[ti]:
                self.caras.append(tuple(indice(((int(i), 1.0),)) for i in t))
                continue
            poli = [((int(i), 1.0),) for i in t]
            for fi in range(len(campos)):
                poli = recortar(poli, fi)
                if len(poli) < 3:
                    break
            if len(poli) < 3:
                continue
            ids = [indice(v) for v in poli]
            for j in range(1, len(ids) - 1):
                if len({ids[0], ids[j], ids[j + 1]}) == 3:
                    self.caras.append((ids[0], ids[j], ids[j + 1]))

        self.n = len(self.verts)
        self.idx = np.zeros((self.n, 3), dtype=np.int64)
        self.w = np.zeros((self.n, 3))
        for j, v in enumerate(self.verts):
            for k, (i, w) in enumerate(v[:3]):
                self.idx[j, k] = i
                self.w[j, k] = w
        self.w /= np.maximum(self.w.sum(axis=1, keepdims=True), 1e-12)
        mb = self.mezcla(base)
        self.sep = relieve(mb)
        a = set()
        for x, y, z in self.caras:
            a |= {(min(x, y), max(x, y)), (min(y, z), max(y, z)), (min(x, z), max(x, z))}
        self.aristas = np.array(sorted(a), dtype=np.int64).reshape(-1, 2)
        if corte:
            c = corte
            con_t, con_p = c.get("torso") is not None, c.get("pierna") is not None
            self.W = hg.pesos_region(mb, BRAZO, con_t, con_p)
            self.etiqueta = hg.pesos_region(base, BRAZO, con_t, con_p).argmax(axis=1)
            self.elastico = c["elastico"](mb) if c.get("elastico") else np.zeros(self.n)
            # Canesu: de los hombros al pecho la prenda apoya en la piel; la caida empieza en las axilas.
            self.yugo = hg.suave((YUGO - mb[:, 2]) / 0.08)

    def mezcla(self, P):
        return (P[self.idx] * self.w[..., None]).sum(axis=1)

    def pos(self, P, nrm):
        n = self.mezcla(nrm)
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        b = self.mezcla(P)
        c = self.corte
        if not c:
            return b + n * self.sep[:, None]
        D = np.zeros_like(b)
        h, el = c["holgura"], self.elastico
        # Los cortes horizontales no valen donde la piel mira arriba o abajo (hombros, entrepierna):
        # ahi la tela solo se separa a lo largo de la normal.
        lateral = hg.suave((np.hypot(n[:, 0], n[:, 1]) - 0.35) / 0.4)
        for k, nombre in enumerate(("torso", "brazo", "pierna")):
            w = self.W[:, k]
            sel = w > 1e-4
            if c.get(nombre) is None or not sel.any():
                continue
            Pb = P[self.etiqueta == k]
            if nombre == "brazo":
                obj = hg.region_brazo(Pb, b[sel], BRAZO, h, c[nombre], el[sel])
                f = np.ones(sel.sum())
            else:
                obj = hg.region_vertical(Pb, b[sel], h, c[nombre], el[sel], espejo=(nombre == "pierna"),
                                         techo=YUGO if nombre == "torso" else None)
                f = lateral[sel] * (self.yugo[sel] if nombre == "torso" else 1.0)
            hn = (h * (1 - el[sel]) + hg.MINIMO)[:, None] * n[sel]
            D[sel] += w[sel, None] * (f[:, None] * (obj - b[sel]) + (1 - f)[:, None] * hn)
        D = hg.alisar(D, self.aristas, self.n, 4)
        p = hg.alisar(b + D, self.aristas, self.n, c.get("lisura", 6))   # la tela, lisa
        dn = ((p - b) * n).sum(1)
        p += np.maximum(hg.MINIMO - dn, 0.0)[:, None] * n               # nunca dentro de la piel
        return p + n * self.sep[:, None]


class Falda:
    """Anillos horizontales cuya envolvente sigue al cuerpo (caderas y muslos) y se abre hacia abajo."""

    def __init__(self, z_arriba, z_bajo, vuelo, holgura=0.006, anillos=14, segmentos=56):
        self.zs = np.linspace(z_arriba, z_bajo, anillos)
        self.vuelo = vuelo
        self.holgura = holgura
        self.na = segmentos
        self.nz = anillos
        self.n = anillos * segmentos
        self.ang = np.linspace(0, 2 * math.pi, segmentos, endpoint=False)
        self.caras = []
        for i in range(anillos - 1):
            for j in range(segmentos):
                j2 = (j + 1) % segmentos
                a, b = i * segmentos + j, i * segmentos + j2
                c, d = (i + 1) * segmentos + j, (i + 1) * segmentos + j2
                self.caras += [(a, c, d), (a, d, b)]

    def pos(self, P, nrm):
        out = np.empty((self.nz, self.na, 3))
        d = np.stack([np.cos(self.ang), np.sin(self.ang)], axis=1)
        enganche = None
        for i, z in enumerate(self.zs):
            m = (np.abs(P[:, 2] - z) < 0.03) & (np.abs(P[:, 0]) < 0.30)
            q = P[m][:, :2]
            c = np.array([0.0, (q[:, 1].min() + q[:, 1].max()) / 2])
            r = ((q - c) @ d.T).max(axis=0)
            r = (np.roll(r, 1) + 2 * r + np.roll(r, -1)) / 4  # quita picos
            frac = (self.zs[0] - z) / max(self.zs[0] - self.zs[-1], 1e-9)
            r = r + self.holgura + self.vuelo * frac ** 1.3
            out[i, :, 0] = c[0] + r * d[:, 0]
            out[i, :, 1] = c[1] + r * d[:, 1]
            out[i, :, 2] = z
        return out.reshape(-1, 3)


# --- Prendas ----------------------------------------------------------------------------------
# Relieves: solo detalle sobre la tela ya holgada (cuello, bolsillos, capucha). La holgura y la caida
# van en el "corte" de cada prenda (ver holgura.py).
def cero(P):
    return np.zeros(len(P))


def puno(P, desde=0.41):
    u, r = brazo(P)
    return suave((u - desde) / 0.03) * (r < 0.115)


def bajo(z_fin, ancho=0.025):
    return lambda P: suave((z_fin + ancho - P[:, 2]) / 0.012)


def anillo_cuello(P):
    return suave((0.10 - np.abs(P[:, 0])) / 0.03)


def rel_camisa(P):
    z = P[:, 2]
    return 0.010 * suave((z - 1.465) / 0.035) * anillo_cuello(P)   # cuello levantado


def rel_sudadera(P):
    z = P[:, 2]
    capucha = 0.040 * suave((z - 1.36) / 0.06) * suave((1.50 - z) / 0.04) * detras(P, -0.02) * suave((0.13 - np.abs(P[:, 0])) / 0.05)  # capucha caida en la nuca
    cuello = 0.014 * suave((z - 1.47) / 0.04) * anillo_cuello(P)
    canguro = 0.010 * caja(P, 0.0, 0.14, 0.98, 1.14, 0.02) * delante(P)
    return capucha + cuello + canguro


def rel_cargo(P):
    return 0.016 * caja(P, 0.17, 0.30, 0.50, 0.72, 0.02)            # bolsillos de los muslos


def rel_mono(P):
    z = P[:, 2]
    return 0.006 * caja(P, 0.0, 0.40, 0.99, 1.04, 0.01) + 0.010 * suave((z - 1.47) / 0.04) * anillo_cuello(P)


def el_sudadera(P):
    return np.maximum(0.65 * bajo(0.88)(P), puno(P))


def el_camisa(P):
    return 0.7 * puno(P, 0.43)


def el_cargo(P):
    return suave((0.15 - P[:, 2]) / 0.03)


def el_mono(P):
    cintura = caja(P, 0.0, 0.40, 0.985, 1.045, 0.012)
    return np.maximum.reduce([puno(P, 0.42), suave((0.14 - P[:, 2]) / 0.03), 0.6 * cintura])


def el_vaqueros(P):
    return 0.5 * suave((P[:, 2] - 0.95) / 0.04)                    # cinturilla: puentea la espalda


def el_pantalon(P):
    return suave((P[:, 2] - 0.95) / 0.03)                         # cinturilla


PIERNAS = lambda P: 0.30 - np.abs(P[:, 0])  # noqa: E731

PRENDAS = [
    ("camiseta", (0.78, 0.13, 0.10),
     lambda: [Superficie([desde_z(0.93), hasta_z(1.56), escote(1.43), manga(0.19)], cero,
                         dict(holgura=0.012, torso=0.18, brazo=0.10, lisura=14))]),
    ("camisa", (0.55, 0.72, 0.90),
     lambda: [Superficie([desde_z(0.90), hasta_z(1.58), escote(1.47), manga(0.47)], rel_camisa,
                         dict(holgura=0.016, torso=0.10, brazo=0.12, elastico=el_camisa, lisura=10))]),
    ("sudadera", (0.45, 0.46, 0.50),
     lambda: [Superficie([desde_z(0.88), hasta_z(1.60), escote(1.46), manga(0.47)], rel_sudadera,
                         dict(holgura=0.022, torso=0.10, brazo=0.05, elastico=el_sudadera, lisura=30))]),
    ("vaqueros", (0.13, 0.22, 0.45),
     lambda: [Superficie([desde_z(0.115), hasta_z(1.01), PIERNAS], cero,
                         dict(holgura=0.015, pierna=0.09, elastico=el_vaqueros, lisura=10))]),
    ("cargo", (0.33, 0.37, 0.18),
     lambda: [Superficie([desde_z(0.085), hasta_z(1.00), PIERNAS], rel_cargo,
                         dict(holgura=0.024, pierna=0.04, elastico=lambda P: np.maximum(el_cargo(P), el_pantalon(P)),
                              lisura=10))]),
    ("shorts", (0.80, 0.70, 0.50),
     lambda: [Superficie([desde_z(0.55), hasta_z(1.00), PIERNAS], cero,
                         dict(holgura=0.020, pierna=0.02, elastico=el_pantalon, lisura=8))]),
    ("falda", (0.25, 0.12, 0.38),
     lambda: [Falda(1.00, 0.62, 0.11)]),
    ("vestido", (0.55, 0.10, 0.22),
     lambda: [Superficie([desde_z(0.99), hasta_z(1.56), escote(1.42), sisa], cero,
                         dict(holgura=0.006, torso=0.45, lisura=6)),
              Falda(1.02, 0.52, 0.13)]),
    ("mono", (0.90, 0.45, 0.05),
     lambda: [Superficie([desde_z(0.085), hasta_z(1.58), escote(1.46), manga(0.47)], rel_mono,
                         dict(holgura=0.020, torso=0.12, brazo=0.08, pierna=0.05, elastico=el_mono, lisura=20))]),
]


def material(nombre, color):
    m = bpy.data.materials.get(nombre) or bpy.data.materials.new(nombre)
    m.use_nodes = True
    nodo = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    nodo.inputs["Base Color"].default_value = (*color, 1.0)
    nodo.inputs["Roughness"].default_value = 0.85
    m.diffuse_color = (*color, 1.0)
    return m


def crear(ident, color, partes):
    desfase, verts_idx, caras = 0, [], []
    for p in partes:
        caras += [(a + desfase, b + desfase, c + desfase) for a, b, c in p.caras]
        desfase += p.n
    nrm0 = normales(base)
    pos0 = np.concatenate([p.pos(base, nrm0) for p in partes])
    malla = bpy.data.meshes.new("ropa_" + ident)
    malla.from_pydata([tuple(v) for v in pos0], [], caras)
    malla.update()
    for poly in malla.polygons:
        poly.use_smooth = True
    malla.materials.append(material("ropa_" + ident, color))
    obj = bpy.data.objects.new("ropa_" + ident, malla)
    bpy.context.scene.collection.objects.link(obj)
    obj.shape_key_add(name="Basis")
    puestas = 0
    for k in list(claves)[1:]:
        P = coords(k)
        pos = np.concatenate([p.pos(P, normales(P)) for p in partes])
        if np.abs(pos - pos0).max() < 2e-4:
            continue
        nueva = obj.shape_key_add(name=k.name, from_mix=False)
        nueva.value = 0.0
        nueva.data.foreach_set("co", pos.astype(np.float32).ravel())
        puestas += 1
    print(f"ropa_{ident}: {len(pos0)} vertices, {len(caras)} triangulos, {puestas} formas")
    return obj


def hoja(objs, ruta, vista, valores=None, titulo=""):
    """Una imagen con un maniqui por prenda (copias enlazadas del cuerpo y de la prenda)."""
    escena = captura.preparar()
    for o in bpy.data.objects:
        if o.type == "MESH":
            o.hide_render = True
            o.hide_viewport = True
    cols = 5
    filas = (len(objs) + cols - 1) // cols
    paso_x, paso_z = 1.35, 1.95
    piel = bpy.data.materials.get("piel")
    if piel:
        piel.diffuse_color = (0.76, 0.62, 0.52, 1.0)
    nuevos = []
    for i, prenda in enumerate(objs):
        cx = (i % cols) * paso_x
        cz = -(i // cols) * paso_z
        for src in (cuerpo, prenda):
            o = bpy.data.objects.new(src.name + "_hoja", src.data)
            o.location = (cx, 0, cz)
            o.rotation_euler = (0, 0, {"atras": math.pi, "lado": math.pi / 2}.get(vista, 0))
            escena.collection.objects.link(o)
            nuevos.append(o)
    # El archivo guarda todas las formas a 1: se parte de la forma neutra y se mezcla solo lo pedido.
    todas = [c for c in list(claves)[1:]] + [k for p in objs for k in list(p.data.shape_keys.key_blocks)[1:]]
    for k in todas:
        k.value = 0.0
    for nombre, v in (valores or {}).items():
        if nombre in claves:
            claves[nombre].value = v
        for prenda in objs:
            kb = prenda.data.shape_keys.key_blocks.get(nombre)
            if kb:
                kb.value = v
    cam =bpy.data.objects.get("cam_ropa") or bpy.data.objects.new("cam_ropa", bpy.data.cameras.new("cam_ropa"))
    if cam.name not in escena.collection.objects:
        escena.collection.objects.link(cam)
    cam.data.type = "ORTHO"
    ancho = cols * paso_x + 0.1
    alto = filas * paso_z
    cam.data.ortho_scale = ancho
    cam.location = ((cols - 1) * paso_x / 2, -8, 0.95 - (filas - 1) * paso_z / 2 + 0.0)
    cam.rotation_euler = (math.pi / 2, 0, 0)
    escena.camera = cam
    escena.render.resolution_x = 1800
    escena.render.resolution_y = int(1800 * alto / ancho)
    escena.render.filepath = ruta
    bpy.ops.render.render(write_still=True)
    for o in nuevos:
        bpy.data.objects.remove(o, do_unlink=True)
    if valores:
        for nombre in valores:
            if nombre in claves:
                claves[nombre].value = 0.0
            for prenda in objs:
                kb = prenda.data.shape_keys.key_blocks.get(nombre) if prenda.data.shape_keys else None
                if kb:
                    kb.value = 0.0


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    salida = os.path.abspath(args[0]) if args else os.path.join(AQUI, "ropa.blend")
    sacar_hoja = "hoja" in args
    objs = []
    for ident, color, partes in PRENDAS:
        objs.append(crear(ident, color, partes()))
    if sacar_hoja:
        hoja(objs, os.path.join(AQUI, "hoja_frente.png"), "frente")
        hoja(objs, os.path.join(AQUI, "hoja_atras.png"), "atras")
        hoja(objs, os.path.join(AQUI, "hoja_lado.png"), "lado")
        hoja(objs, os.path.join(AQUI, "hoja_complexion.png"), "frente",
             {"femenino": 1.0, "pecho_mas_f": 0.8, "cadera_mas": 0.8, "robusta": 0.6, "cintura_menos": 0.5})
    bpy.data.libraries.write(salida, set(objs), fake_user=True)
    print("escrito", salida)


main()
