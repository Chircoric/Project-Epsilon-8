# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Modulos del interior de la nave para Nebulosa, estilo humano: puente, tramo de pasillo, el tramo de
# la esclusa, ingenieria y las salas junto al pasillo. MakeShipDeck (game/src/OnFoot.cpp) los coloca
# uno tras otro segun la clase de nave.
#
# Este guion es la unica fuente del interior: lo que se ve (el glTF) y lo que choca. Cada pieza que
# estorba apunta su caja de choque con solido(), junto a la geometria que se ve, y los sitios con
# nombre (puestos, silla, aparicion, esclusa, pantallas) se apuntan con marca(). Al exportar se
# escribe game/src/InteriorModulos.cpp con esas tablas: no se edita a mano.
#
# Ejes: X = x de la cubierta (babor -X), Y = z de la cubierta (la proa hacia -Y), Z arriba. Metros.
# Cada modulo empieza en Y = 0 (el puente acaba en Y = 0 y va de -18 a 0). Altura de referencia 4 m:
# el juego estira lo que queda por encima de 3 m hasta la altura de cada clase (tambien las cajas).
# El prefijo del nombre del objeto dice el modulo: puente_, tramo_, esclusa_, ingenieria_, camarote_...
# Las piezas con «lampara» en el nombre alumbran (luces puntuales del juego). Las que llevan «rompible»
# son objetos sueltos que pueden saltar cuando la nave revienta (planchas altas, ventilas, tuberias,
# puertas de registro), y las marcas «explosion_<tipo>_<n>» dicen donde revienta: chispa, vapor, fuego
# o cortocircuito. Por ahora el juego junta las rompibles con las demas: las usara la huida en capsulas.
#
# Uso: blender --background --python construir_interior.py -- <destino.gltf> [<archivo.blend>]
import math
import sys

import bpy
import bmesh

H = 4.0          # altura de referencia
W = 10.0         # media manga
T = 0.4          # grosor de chapa
HALL = 2.0       # medio ancho del pasillo
GAP = 2.2        # ancho de puerta
SEG = 12.0
BRIDGE = 18.0
ENGINE = 16.0

ESTILO = "humano"  # cada faccion tendra su juego de modulos

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
MATS = {}

# Lo que choca y los sitios con nombre de cada modulo, en los ejes de Blender de este guion.
SOLIDS = {}   # modulo -> [(x0, y0, z0, x1, y1, z1)]
MARKS = {}    # modulo -> [(nombre, x, y, z, yaw, ancho, alto)]


def kind_of(p):
    return p.rstrip("_")


def solido(p, c, s):
    """Caja de choque del modulo p (centro c, tamano s): por ella no se pasa. Solo cajas alineadas."""
    SOLIDS.setdefault(kind_of(p), []).append((c[0] - s[0] * 0.5, c[1] - s[1] * 0.5, c[2] - s[2] * 0.5,
                                              c[0] + s[0] * 0.5, c[1] + s[1] * 0.5, c[2] + s[2] * 0.5))


def marca(p, name, at, yaw=0.0, w=0.0, h=0.0):
    """Un sitio con nombre: «puesto_<asiento>_<Nombre>» (donde se pulsa E, en el suelo), «silla»,
    «aparecer», «esclusa», «camara_<k>» y «holograma_<i>» (centro de la pantalla; yaw como DeckScreen)."""
    MARKS.setdefault(kind_of(p), []).append((name, at[0], at[1], at[2], yaw, w, h))


def mat(name, color, emit=0.0, rough=0.5, metal=0.3):
    if name in MATS:
        return MATS[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if emit > 0:
        bsdf.inputs["Emission Color"].default_value = (*color, 1.0)
        bsdf.inputs["Emission Strength"].default_value = emit
    MATS[name] = m
    return m


CASCO = mat("casco", (0.30, 0.33, 0.38))
PANEL = mat("panel", (0.62, 0.64, 0.68), rough=0.35)
OSCURO = mat("oscuro", (0.12, 0.13, 0.15), rough=0.6)
SUELO = mat("suelo", (0.18, 0.19, 0.22), rough=0.7)
ACENTO = mat("acento", (1.0, 0.55, 0.16), emit=2.2)
PANTALLA = mat("pantalla", (0.12, 0.34, 0.42), emit=3.0)
LUZ = mat("luz", (0.62, 0.57, 0.48), emit=4.0)
CRISTAL = mat("cristal", (0.04, 0.06, 0.12), emit=1.0, rough=0.05)
ESTRELLA = mat("estrella", (1.0, 0.95, 0.85), emit=12.0)
REACTOR = mat("reactor", (0.55, 0.35, 1.0), emit=10.0)
TELA = mat("tela", (0.28, 0.36, 0.50), rough=0.9, metal=0.0)
AVISO = mat("aviso", (1.0, 0.75, 0.10), emit=2.0)
ESCLUSA = mat("esclusa", (0.35, 0.85, 1.0), emit=5.0)


def link(ob, m, bevel):
    """Cuelga el objeto en la escena. Con bisel, los cantos se redondean (3 segmentos desde 2 cm) y las
    normales se endurecen: las caras grandes quedan planas y el canto recoge la luz, sin filos."""
    ob.data.materials.append(m)
    if bevel > 0:
        mod = ob.modifiers.new("bisel", "BEVEL")
        mod.width = bevel
        mod.segments = 3 if bevel >= 0.02 else 1
        mod.limit_method = "ANGLE"
        mod.harden_normals = True
    for f in ob.data.polygons:
        f.use_smooth = bevel > 0
    scene.collection.objects.link(ob)
    return ob


def box(name, c, s, m, bevel=0.03):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co.x = c[0] + v.co.x * s[0]
        v.co.y = c[1] + v.co.y * s[1]
        v.co.z = c[2] + v.co.z * s[2]
    bm.to_mesh(me)
    bm.free()
    return link(bpy.data.objects.new(name, me), m, min(bevel, min(s) * 0.45))


def cyl(name, c, r, h, m, axis="Z", seg=24, bevel=0.02):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r, radius2=r, depth=h)
    rot = {"Z": None, "X": ("Y", math.pi / 2), "Y": ("X", math.pi / 2)}[axis]
    if rot:
        from mathutils import Matrix
        bmesh.ops.rotate(bm, verts=bm.verts, matrix=Matrix.Rotation(rot[1], 3, rot[0]))
    bmesh.ops.translate(bm, verts=bm.verts, vec=c)
    bm.to_mesh(me)
    bm.free()
    ob = link(bpy.data.objects.new(name, me), m, bevel)
    for f in ob.data.polygons:
        f.use_smooth = len(f.vertices) == 4  # el costado redondo; las tapas, planas
    return ob


def profile(name, x0, x1, pts, m, bevel=0.03):
    """Un perfil en (Y, Z) extruido de x0 a x1: escritorios inclinados, sillas, marcos."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    a = [bm.verts.new((x0, y, z)) for y, z in pts]
    b = [bm.verts.new((x1, y, z)) for y, z in pts]
    n = len(pts)
    bm.faces.new(list(reversed(a)))
    bm.faces.new(b)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((a[i], a[j], b[j], b[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    return link(bpy.data.objects.new(name, me), m, bevel)


# --- Piezas de una sola malla ---------------------------------------------------
# Lo que en una nave de verdad es una pieza (un marco de puerta, una cuaderna, el enrejado del
# parabrisas) se hace aqui de una sola malla, con las esquinas redondeadas: nada de vigas sueltas que
# no acaban de empalmar.

PLATE = 0.03   # alto de las planchas del suelo: lo que se pone sobre el suelo empieza aqui
CHAPA = mat("chapa", (0.30, 0.31, 0.34), rough=0.55, metal=0.6)


class Malla:
    """Junta muchas piezas pequenas (planchas, estrias, pernos) en un solo objeto."""

    def __init__(self):
        self.bm = bmesh.new()

    def caja(self, c, s, M=None):
        vs = bmesh.ops.create_cube(self.bm, size=1.0)["verts"]
        for v in vs:
            v.co = (c[0] + v.co.x * s[0], c[1] + v.co.y * s[1], c[2] + v.co.z * s[2])
        if M is not None:
            bmesh.ops.transform(self.bm, matrix=M, verts=vs)

    def perno(self, at, r, h, n=(0.0, 0.0, 1.0), seg=4):
        """Cabeza de perno apoyada en at, saliendo hacia n. Sin tapa de abajo (no se ve) y de cuatro
        caras: a 1,5 cm, una cabeza hexagonal no se distingue y cuesta el doble."""
        from mathutils import Matrix, Vector
        vs = bmesh.ops.create_cone(self.bm, cap_ends=True, segments=seg, radius1=r, radius2=r * 0.75, depth=h)["verts"]
        bottom = [f for f in {f for v in vs for f in v.link_faces} if all(v.co.z < 0 for v in f.verts)]
        bmesh.ops.delete(self.bm, geom=bottom, context="FACES_ONLY")
        vs = [v for v in vs if v.is_valid]
        nv = Vector(n).normalized()
        R = Vector((0, 0, 1)).rotation_difference(nv).to_matrix().to_4x4()
        bmesh.ops.transform(self.bm, matrix=Matrix.Translation(Vector(at) + nv * (h * 0.5)) @ R, verts=vs)

    def lomo(self, M, largo, ancho, alto):
        """Una estria de chapa: un lomo de largo por ancho y alto, sin base, en el marco M."""
        bm = self.bm
        a = [bm.verts.new(M @ __import__("mathutils").Vector(p)) for p in (
            (-largo * 0.5, -ancho * 0.5, 0), (largo * 0.5, -ancho * 0.5, 0), (largo * 0.5, ancho * 0.5, 0), (-largo * 0.5, ancho * 0.5, 0),
            (-largo * 0.5, 0, alto), (largo * 0.5, 0, alto))]
        for f in ((a[0], a[1], a[5], a[4]), (a[2], a[3], a[4], a[5]), (a[0], a[4], a[3]), (a[1], a[2], a[5])):
            bm.faces.new(f)

    def objeto(self, name, m, bevel=0.0):
        me = bpy.data.meshes.new(name)
        self.bm.to_mesh(me)
        self.bm.free()
        return link(bpy.data.objects.new(name, me), m, bevel)


def _redondea(pts, r, n):
    """La polilinea pts (u, v) con cada esquina cambiada por una curva que empieza a r de ella."""
    from mathutils import Vector
    P = [Vector(p) for p in pts]
    out = [P[0]]
    for i in range(1, len(P) - 1):
        a, b, c = P[i - 1], P[i], P[i + 1]
        t = min(r, (a - b).length * 0.5, (c - b).length * 0.5)
        if t <= 1e-4:
            out.append(b)
            continue
        p1, p2 = b + (a - b).normalized() * t, b + (c - b).normalized() * t
        for k in range(n + 1):
            s = k / n
            out.append(p1 * (1 - s) ** 2 + b * (2 * s * (1 - s)) + p2 * (s * s))
    out.append(P[-1])
    clean = [out[0]]
    for q in out[1:]:
        if (q - clean[-1]).length > 1e-4:
            clean.append(q)
    return clean


def tira(name, pts, ancho, d0, d1, to3d, m, r=0.0, bevel=0.03, n=10):
    """Una pieza sin juntas que sigue la polilinea pts (u, v) del plano de to3d(u, v, d): seccion de
    ancho (en el plano, centrada en la linea) y de d0 a d1 fuera de el. Las esquinas se redondean con r.
    Marcos de puerta, cuadernas, arcos y artesonados."""
    from mathutils import Vector
    P = _redondea(pts, r, n)
    N = len(P)
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    rings = []
    for i in range(N):
        k = 1.0
        if i == 0:
            t = (P[1] - P[0]).normalized()
        elif i == N - 1:
            t = (P[-1] - P[-2]).normalized()
        else:
            t1, t2 = (P[i] - P[i - 1]).normalized(), (P[i + 1] - P[i]).normalized()
            t = (t1 + t2).normalized()
            k = 1.0 / max(t.dot(t2), 0.35)  # inglete: el ancho se mantiene en los quiebros
        o = Vector((-t.y, t.x)) * (ancho * 0.5 * k)
        a, b = P[i] + o, P[i] - o
        rings.append([bm.verts.new(to3d(a.x, a.y, d0)), bm.verts.new(to3d(a.x, a.y, d1)),
                      bm.verts.new(to3d(b.x, b.y, d1)), bm.verts.new(to3d(b.x, b.y, d0))])
    for i in range(N - 1):
        for j in range(4):
            jj = (j + 1) % 4
            bm.faces.new((rings[i][j], rings[i][jj], rings[i + 1][jj], rings[i + 1][j]))
    bm.faces.new(rings[0])
    bm.faces.new(list(reversed(rings[-1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    return link(bpy.data.objects.new(name, me), m, bevel)


def enrejado(name, faces, grosor, m, bevel=0.03):
    """Marcos de una sola malla a partir de una rejilla de caras (cada cara, un hueco o un cristal): el
    modificador de alambre cambia cada arista por un larguero, y en los nudos se unen limpios."""
    bm = bmesh.new()
    seen = {}

    def vert(p):
        key = tuple(round(c, 4) for c in p)
        if key not in seen:
            seen[key] = bm.verts.new(p)
        return seen[key]

    for f in faces:
        vs = []
        for p in f:
            v = vert(p)
            if not vs or vs[-1] is not v:
                vs.append(v)
        if len(vs) > 1 and vs[0] is vs[-1]:
            vs.pop()
        if len(vs) >= 3:
            try:
                bm.faces.new(vs)
            except ValueError:
                pass
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    wf = ob.modifiers.new("alambre", "WIREFRAME")
    wf.thickness = grosor
    wf.offset = 0.0
    wf.use_even_offset = True
    wf.use_relative_offset = False
    wf.use_boundary = True
    wf.use_replace = True
    return link(ob, m, bevel)


def deck_plates(p, x0, x1, y0, y1, z, pisada=lambda x, y: False, size=1.2):
    """Planchas del suelo en relieve: losas de chapa de PLATE de alto con el canto biselado y la junta
    hundida (se ve el suelo oscuro), cuatro pernos en las de siempre y chapa estriada en espiga donde
    mas se pisa (pisada(x, y): pasillos y escaleras)."""
    from mathutils import Matrix
    planchas, estrias, pernos = Malla(), Malla(), Malla()
    # Columnas de ancho fijo y, en cada una, planchas de largo variable que empiezan desfasadas: las
    # juntas no forman una cuadricula y la textura no se repite igual en cada losa.
    nx = max(1, int(round((x1 - x0) / size)))
    dx = (x1 - x0) / nx
    largos = (1.0, 1.6, 1.25, 0.8, 1.45, 1.1, 1.8, 0.95)
    def filas(i):
        ys, y, k = [y0], y0 + largos[(i * 3) % len(largos)] * size * 0.5, i * 5
        while y < y1 - 0.5 * size:
            ys.append(y)
            y += largos[k % len(largos)] * size
            k += 1
        ys.append(y1)
        return ys
    for i in range(nx):
        ys = filas(i)
        for j in range(len(ys) - 1):
            dy = ys[j + 1] - ys[j]
            cx, cy = x0 + (i + 0.5) * dx, (ys[j] + ys[j + 1]) * 0.5
            planchas.caja((cx, cy, z + PLATE * 0.5), (dx - 0.035, dy - 0.035, PLATE))
            if pisada(cx, cy):
                for a in range(3):
                    for b in range(3):
                        ang = math.pi / 4 if (a + b) % 2 else -math.pi / 4
                        M = Matrix.Translation((cx - dx / 3 + a * dx / 3, cy - dy / 3 + b * dy / 3, z + PLATE)) @ Matrix.Rotation(ang, 4, "Z")
                        estrias.lomo(M, 0.24, 0.05, 0.008)
            else:
                for du in (-1, 1):
                    for dv in (-1, 1):
                        pernos.perno((cx + du * (dx * 0.5 - 0.08), cy + dv * (dy * 0.5 - 0.08), z + PLATE), 0.016, 0.008)
    planchas.objeto(p + "plancha", CHAPA, 0.012)
    estrias.objeto(p + "estria", CHAPA, 0.0)
    pernos.objeto(p + "pernos_suelo", METAL_PERNO, 0.0)


def explosion(p, tipo, at, yaw=0.0):
    """Sitio donde la nave revienta cuando se hunde: tipo chispa, vapor, fuego o cortocircuito. El chorro
    sale hacia (sin yaw, cos yaw) en (X, Y) de Blender; vapor y chispas de techo caen hacia abajo."""
    n = sum(1 for k in MARKS.get(kind_of(p), []) if k[0].startswith("explosion_"))
    marca(p, "explosion_%s_%d" % (tipo, n), at, yaw)


def hacia(fx, fy):
    """yaw de una explosion que sale hacia (fx, fy)."""
    return math.atan2(fx, fy)


METAL_PERNO = mat("perno", (0.50, 0.52, 0.55), rough=0.35, metal=0.9)


# --- Piezas comunes -------------------------------------------------------------

PORT_Z, PORT_R, PORT_RIM = 1.8, 0.42, 0.62   # ojo de buey: centro, hueco y aro


def tube_x(name, cx, cy, cz, r_in, r_out, x0, x1, m, seg=32):
    """Un tubo a lo largo de X (de x0 a x1): el aro de un ojo de buey."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    rings = []
    for x in (x0, x1):
        for r in (r_out, r_in):
            rings.append([bm.verts.new((x, cy + r * math.cos(2 * math.pi * i / seg), cz + r * math.sin(2 * math.pi * i / seg))) for i in range(seg)])
    o0, i0, o1, i1 = rings
    for i in range(seg):
        j = (i + 1) % seg
        bm.faces.new((o0[i], o0[j], o1[j], o1[i]))  # cara de fuera
        bm.faces.new((i0[j], i0[i], i1[i], i1[j]))  # cara del hueco
        bm.faces.new((o0[j], o0[i], i0[i], i0[j]))  # tapa en x0
        bm.faces.new((o1[i], o1[j], i1[j], i1[i]))  # tapa en x1
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    ob = link(bpy.data.objects.new(name, me), m, 0.0)
    for f in ob.data.polygons:
        f.use_smooth = f.index % 4 < 2  # las caras de fuera y del hueco; las tapas, planas
    return ob


def anillo(name, c, r_in, r_out, w, m, axis="Z", seg=16, M=None, bevel=0.003):
    """Aro de w de ancho alrededor del eje axis, centrado en c: abrazaderas, bridas, biseles de piloto.
    Con M, en ese marco local."""
    from mathutils import Matrix
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    rings = []
    for z in (-w * 0.5, w * 0.5):
        for r in (r_out, r_in):
            rings.append([bm.verts.new((r * math.cos(2 * math.pi * i / seg), r * math.sin(2 * math.pi * i / seg), z)) for i in range(seg)])
    o0, i0, o1, i1 = rings
    for i in range(seg):
        j = (i + 1) % seg
        bm.faces.new((o0[i], o0[j], o1[j], o1[i]))
        bm.faces.new((i0[j], i0[i], i1[i], i1[j]))
        bm.faces.new((o0[j], o0[i], i0[i], i0[j]))
        bm.faces.new((o1[i], o1[j], i1[j], i1[i]))
    rot = {"Z": None, "X": ("Y", math.pi / 2), "Y": ("X", math.pi / 2)}[axis]
    if rot:
        bmesh.ops.rotate(bm, verts=bm.verts, matrix=Matrix.Rotation(rot[1], 3, rot[0]))
    bmesh.ops.translate(bm, verts=bm.verts, vec=c)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    if M is not None:
        me.transform(M)
    ob = link(bpy.data.objects.new(name, me), m, bevel)
    for f in ob.data.polygons:
        f.use_smooth = f.index % 4 < 2  # por fuera y por dentro, redondo; los cantos los redondea el bisel
    return ob


def tuerca(M, name, c, r, h, axis="Y"):
    """Cabeza de perno hexagonal, en el marco M."""
    ob = cyl(name, c, r, h, METAL_PERNO, axis=axis, seg=6, bevel=0.0)
    ob.data.transform(M)
    for f in ob.data.polygons:
        f.use_smooth = False  # seis caras planas: que se vea hexagonal
    return ob


def abrazadera(p, M, r, dist, m=None):
    """Abrazadera de tubo partida, en el marco M: el tubo va por el eje Z local y la superficie donde se
    fija queda a dist hacia -v. Aro de chapa con dos orejas apretadas por pernos, varilla de separacion y
    placa atornillada."""
    m = m or CARCASA
    ro = r + 0.016
    anillo(p + "abrazadera", (0, 0, 0), r + 0.002, ro, 0.04, m, M=M)
    for su in (-1, 1):
        lbox(M, p + "abrazadera", (su * (ro + 0.012), 0, 0), (0.026, 0.01, 0.04), m, 0.003)
        tuerca(M, p + "perno_abrazadera", (su * (ro + 0.014), 0.009, 0), 0.007, 0.008)
    rod = dist - ro - 0.01
    if rod > 0.002:
        lcyl(M, p + "soporte_tubo", (0, -ro - rod * 0.5, 0), 0.011, rod, m, axis="Y", seg=12)
    lbox(M, p + "placa_soporte", (0, -dist + 0.005, 0), (0.05, 0.01, 0.08), m, 0.004)
    for sz in (-1, 1):
        tuerca(M, p + "perno_soporte", (0, -dist + 0.013, sz * 0.027), 0.007, 0.007)


def brida(p, M, r, bolts=6):
    """Union de dos tramos de tubo: dos platos con su junta y un corro de pernos, en el marco M (tubo
    por Z local)."""
    ro = r + 0.045
    for sz in (-1, 1):
        cyl_ob = cyl(p + "brida", (0, 0, sz * 0.016), ro, 0.026, CARCASA, seg=16, bevel=0.004)
        cyl_ob.data.transform(M)
    anillo(p + "junta_brida", (0, 0, 0), r, ro - 0.006, 0.008, NEGRO, M=M, bevel=0.0)
    for k in range(bolts):
        a = 2 * math.pi * (k + 0.5) / bolts
        for sz in (-1, 1):
            tuerca(M, p + "perno_brida", (math.cos(a) * (ro - 0.017), math.sin(a) * (ro - 0.017), sz * 0.033), 0.008, 0.008, axis="Z")


def triangulo(M, name, c, lado, grosor, m):
    """Triangulo equilatero con un vertice arriba, en el plano v = c[1] de M: las señales de aviso."""
    from mathutils import Vector
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    rr = lado / math.sqrt(3)
    pts = [(c[0] + rr * math.sin(2 * math.pi * k / 3), c[2] + rr * math.cos(2 * math.pi * k / 3)) for k in range(3)]
    a = [bm.verts.new((u, c[1] - grosor * 0.5, z)) for u, z in pts]
    b = [bm.verts.new((u, c[1] + grosor * 0.5, z)) for u, z in pts]
    bm.faces.new(a)
    bm.faces.new(list(reversed(b)))
    for i in range(3):
        j = (i + 1) % 3
        bm.faces.new((a[i], a[j], b[j], b[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    me.transform(M)
    return link(bpy.data.objects.new(name, me), m, 0.0)


def porthole(p, sx, y):
    """Ojo de buey en el costado sx, en y: absurdamente grueso (el aro sobresale 0,3 m y el cristal
    queda al fondo de un tunel de 0,7 m), con pernos y abierto: por el hueco se ve el espacio de verdad."""
    import random
    rnd = random.Random(int(y * 7 + sx * 3 + len(p)))
    inner = sx * (W - 0.3)       # cara del aro, dentro
    outer = sx * (W + T - 0.02)  # el cristal, al fondo del hueco
    tube_x(p + "aro", 0, y, PORT_Z, PORT_R, PORT_RIM, inner, sx * W, OSCURO)
    tube_x(p + "forro", 0, y, PORT_Z, PORT_R - 0.02, PORT_R, sx * W, outer, CASCO)
    tube_x(p + "junta_cristal", 0, y, PORT_Z, PORT_R - 0.06, PORT_R - 0.01, outer - sx * 0.06, outer, NEGRO)
    for k in range(10):
        a = 2 * math.pi * k / 10
        ob = cyl(p + "perno", (inner - sx * 0.02, y + (PORT_R + 0.1) * math.cos(a), PORT_Z + (PORT_R + 0.1) * math.sin(a)), 0.03, 0.04, TECLA, axis="X", seg=8, bevel=0.0)
    solido(p, (sx * (W - 0.15), y, PORT_Z), (0.3, 1.24, 1.24))  # el aro que sobresale
    # El hueco que se recorta del costado.
    cutter = cyl("cortador", (sx * (W + T * 0.5), y, PORT_Z), PORT_R, T * 3, CASCO, axis="X", seg=32, bevel=0.0)
    CUTTERS.setdefault((p, sx), []).append(cutter)


CUTTERS = {}


def outer_wall(p, sx, y0, y1, holes=()):
    """El costado sx de y0 a y1, con sus ojos de buey recortados."""
    wall = box(p + "costado", (sx * (W + T * 0.5), (y0 + y1) * 0.5, H * 0.5), (T, y1 - y0, H), CASCO, 0.0)
    solido(p, (sx * (W + T * 0.5), (y0 + y1) * 0.5, H * 0.5), (T, y1 - y0, H))
    for y in holes:
        porthole(p, sx, y)
    cutters = CUTTERS.pop((p, sx), [])
    if cutters:
        for c in cutters:
            mod = wall.modifiers.new("hueco", "BOOLEAN")
            mod.operation = "DIFFERENCE"
            mod.object = c
            mod.solver = "EXACT"
        dg = bpy.context.evaluated_depsgraph_get()
        mesh = bpy.data.meshes.new_from_object(wall.evaluated_get(dg))
        wall.modifiers.clear()
        wall.data = mesh
        for c in cutters:
            bpy.data.objects.remove(c)


def shell(p, y0, y1, walls=(-1, 1), holes=()):
    """Suelo, techo y costados, con cuadernas, zocalo y canal de luz. holes: y de los ojos de buey,
    en los dos costados."""
    L = y1 - y0
    mid = (y0 + y1) * 0.5
    box(p + "suelo", (0, mid, -T * 0.5), (2 * W + 2 * T, L, T), SUELO, 0.0)
    box(p + "techo", (0, mid, H + T * 0.5), (2 * W + 2 * T, L, T), CASCO, 0.0)
    solido(p, (0, mid, -T * 0.5), (2 * W + 2 * T, L, T))
    solido(p, (0, mid, H + T * 0.5), (2 * W + 2 * T, L, T))
    for sx in walls:
        outer_wall(p, sx, y0, y1, holes)
    for sx in (-1, 1):
        # Zocalo inclinado y pasamanos: el costado deja de ser una caja lisa.
        box(p + "zocalo", (sx * (W - 0.15), mid, 0.35), (0.3, L, 0.7), PANEL, 0.06)
        box(p + "cornisa", (sx * (W - 0.35), mid, H - 0.3), (0.7, L, 0.25), PANEL, 0.06)
        box(p + "lampara_canal", (sx * (W - 0.62), mid, H - 0.44), (0.08, L - 0.6, 0.04), LUZ, 0.0)
    # Cuadernas cada 2 m: cada una, una sola pieza que sube por un costado, cruza el techo y baja por el
    # otro, con las esquinas redondeadas.
    n = int(round(L / 2.0))
    for i in range(n + 1):
        y = y0 + i * L / n
        y = min(max(y, y0 + 0.15), y1 - 0.15)
        rib(p, y, W - 0.12, 0.7, 0.24)
    # El suelo: planchas en relieve, estriadas por el pasillo.
    deck_plates(p, -W + 0.3, W - 0.3, y0, y1, 0.0, lambda x, y: abs(x) < HALL)


def rib(p, y, half, low, t):
    """Cuaderna de una pieza en y: de low por el costado hasta el techo, a lo ancho y abajo por el otro
    costado, a half del centro y de t de grueso."""
    path = [(-half, low), (-half, H - t * 0.5), (half, H - t * 0.5), (half, low)]
    tira(p + "cuaderna", path, t, -0.15, 0.15, lambda u, v, d: (u, y + d, v), CASCO, r=0.7, bevel=0.04)


def dress(p, axis, fixed, a0, a1):
    """Viste las dos caras de un tramo de mampara con planchas atornilladas en relieve: una fila baja
    oscura y otra alta, con la junta hundida entre ellas, cuatro pernos por plancha y un listel. Las
    altas son piezas sueltas («rompible»): saltan cuando la nave revienta."""
    L = a1 - a0
    if L < 0.3:
        return
    mid = (a0 + a1) * 0.5
    n = max(1, int(round(L / 1.3)))
    step = L / n
    bajas, pernos = Malla(), Malla()

    def at(along, off, z):
        return (along, fixed + off, z) if axis == "Y" else (fixed + off, along, z)

    def size(along, off, z):
        return (along, off, z) if axis == "Y" else (off, along, z)

    for s in (-1, 1):
        face = s * T * 0.5
        box(p + "fondo_planchas", at(mid, face + s * 0.002, 1.5), size(L, 0.004, 2.9), NEGRO, 0.0)  # se ve en las juntas
        box(p + "listel", at(mid, face + s * 0.04, 1.05), size(L, 0.03, 0.07), CASCO, 0.01)
        nrm = (0, s, 0) if axis == "Y" else (s, 0, 0)
        for i in range(n):
            c = a0 + (i + 0.5) * step
            w = step - 0.05
            for z0, z1, alta in ((0.08, 1.0, False), (1.1, 2.95, True)):
                zc, hz = (z0 + z1) * 0.5, z1 - z0
                if alta:
                    box(p + "rompible_plancha", at(c, face + s * 0.0125, zc), size(w, 0.025, hz), PANEL, 0.012)
                else:
                    bajas.caja(at(c, face + s * 0.0125, zc), size(w, 0.025, hz))
                for du in (-1, 1):
                    for dz in (-1, 1):
                        pernos.perno(at(c + du * (w * 0.5 - 0.06), face + s * 0.025, zc + dz * (hz * 0.5 - 0.06)), 0.012, 0.008, nrm)
    bajas.objeto(p + "plancha_baja", OSCURO, 0.012)
    pernos.objeto(p + "pernos", METAL_PERNO, 0.0)


def wall_across(p, y, x0, x1, gap_x):
    """Mampara a lo ancho (Y fija) con una puerta de marco redondeado."""
    g0, g1 = gap_x - GAP * 0.5, gap_x + GAP * 0.5
    if g0 > x0:
        box(p + "mampara", ((x0 + g0) * 0.5, y, H * 0.5), (g0 - x0, T, H), PANEL, 0.04)
        solido(p, ((x0 + g0) * 0.5, y, H * 0.5), (g0 - x0, T, H))
        dress(p, "Y", y, x0 + 0.3, g0 - 0.3)
    if x1 > g1:
        box(p + "mampara", ((g1 + x1) * 0.5, y, H * 0.5), (x1 - g1, T, H), PANEL, 0.04)
        solido(p, ((g1 + x1) * 0.5, y, H * 0.5), (x1 - g1, T, H))
        dress(p, "Y", y, g1 + 0.3, x1 - 0.3)
    door_frame(p, (gap_x, y), "Y")


def wall_along(p, x, y0, y1, gap_y):
    g0, g1 = gap_y - GAP * 0.5, gap_y + GAP * 0.5
    if g0 > y0:
        box(p + "mampara", (x, (y0 + g0) * 0.5, H * 0.5), (T, g0 - y0, H), PANEL, 0.04)
        solido(p, (x, (y0 + g0) * 0.5, H * 0.5), (T, g0 - y0, H))
        dress(p, "X", x, y0 + 0.2, g0 - 0.3)
    if y1 > g1:
        box(p + "mampara", (x, (g1 + y1) * 0.5, H * 0.5), (T, y1 - g1, H), PANEL, 0.04)
        solido(p, (x, (g1 + y1) * 0.5, H * 0.5), (T, y1 - g1, H))
        dress(p, "X", x, g1 + 0.3, y1 - 0.2)
    door_frame(p, (x, gap_y), "X")


def door_frame(p, at, normal):
    """Marco de puerta de una sola pieza, con las esquinas de arriba redondeadas y una luz naranja que
    sigue la curva por las dos caras."""
    x, y = at
    top = 2.6
    half, dd = GAP * 0.5 + 0.12, T * 0.5 + 0.1
    if normal == "Y":
        to3d = lambda u, v, d: (x + u, y + d, v)
    else:
        to3d = lambda u, v, d: (x + d, y + u, v)
    tira(p + "marco_puerta", [(-half, 0.0), (-half, top + 0.12), (half, top + 0.12), (half, 0.0)], 0.24, -dd, dd, to3d, OSCURO, r=0.5, bevel=0.05)
    edge = GAP * 0.5 + 0.06
    for f in (-1, 1):
        tira(p + "acento_marco", [(-edge, 0.3), (-edge, top + 0.06), (edge, top + 0.06), (edge, 0.3)], 0.045, f * dd, f * (dd + 0.008), to3d, ACENTO, r=0.42, bevel=0.0)
    # Lo que queda de mampara sobre el marco.
    if normal == "Y":
        box(p + "sobre_puerta", (x, y, (top + 0.24 + H) * 0.5), (GAP, T, H - top - 0.24), PANEL, 0.0)
    else:
        box(p + "sobre_puerta", (x, y, (top + 0.24 + H) * 0.5), (T, GAP, H - top - 0.24), PANEL, 0.0)


TECLA = mat("tecla", (0.70, 0.71, 0.72), rough=0.4, metal=0.1)
NEGRO = mat("negro", (0.04, 0.04, 0.05), rough=0.5)
PILOTOS = [mat("piloto_verde", (0.25, 1.0, 0.35), emit=4.0), mat("piloto_ambar", (1.0, 0.65, 0.10), emit=4.0),
           mat("piloto_rojo", (1.0, 0.15, 0.10), emit=4.0), mat("piloto_blanco", (0.9, 0.95, 1.0), emit=3.0)]
GRAFICA = mat("grafica", (0.25, 1.0, 0.45), emit=3.5)


def in_plane(M, name, u, s, h, su, ss, sh, m, bevel=0.0):
    """Una caja en el plano de M: u a lo ancho, s a lo largo de la pendiente, h hacia fuera de ella."""
    ob = box(name, (u, s, h), (su, ss, sh), m, bevel)
    ob.data.transform(M)
    return ob


def knob_in_plane(M, name, u, s, r, h, m):
    ob = cyl(name, (u, s, h * 0.5), r, h, m, seg=10, bevel=0.0)
    ob.data.transform(M)
    return ob


def plane(ox, oy, oz, b, n, d):
    from mathutils import Matrix
    return Matrix(((-d, 0, 0, ox), (0, b[0], n[0], oy), (0, b[1], n[1], oz), (0, 0, 0, 1)))


CARCASA = mat("carcasa", (0.20, 0.21, 0.23), rough=0.45, metal=0.2)
REJILLA = mat("rejilla", (0.42, 0.44, 0.46), rough=0.4, metal=0.8)
VALVULA = mat("valvula", (0.65, 0.10, 0.08), rough=0.5, metal=0.3)
METAL = mat("metal", (0.55, 0.57, 0.60), rough=0.3, metal=0.9)


def mfd(p, M, u, s, w, h, seed):
    """Pantalla multifuncion con carcasa de portatil: marco gris grueso, bisel negro fino, camara,
    botones en el marco y una grafica en la pantalla."""
    import random
    rnd = random.Random(seed)
    in_plane(M, p + "carcasa", u, s, 0.025, w + 0.2, h + 0.14, 0.05, CARCASA, 0.014)
    in_plane(M, p + "bisel", u, s, 0.051, w + 0.03, h + 0.03, 0.003, NEGRO)
    in_plane(M, p + "pantalla", u, s, 0.0535, w, h, 0.002, PANTALLA)
    for k in range(8):
        bar = rnd.uniform(0.15, 0.9) * h * 0.4
        in_plane(M, p + "grafica", u - w * 0.42 + k * w * 0.05, s - h * 0.42 + bar * 0.5, 0.0555, w * 0.03, bar, 0.001, GRAFICA)
    for k in range(10):
        in_plane(M, p + "grafica", u + w * 0.05 + k * w * 0.04, s + h * 0.15 + 0.06 * math.sin(k * 0.9 + seed), 0.0555, w * 0.035, 0.008, 0.001, GRAFICA)
    in_plane(M, p + "grafica", u, s + h * 0.42, 0.0555, w * 0.9, 0.006, 0.001, GRAFICA)
    in_plane(M, p + "camara", u, s + h * 0.5 + 0.035, 0.051, 0.012, 0.012, 0.004, NEGRO)
    in_plane(M, p + "piloto", u + w * 0.5 - 0.02, s - h * 0.5 - 0.035, 0.051, 0.014, 0.008, 0.003, PILOTOS[0])
    for side in (-1, 1):  # botones en el marco
        for k in range(5):
            in_plane(M, p + "tecla", u + side * (w * 0.5 + 0.06), s - h * 0.4 + k * h * 0.2, 0.055, 0.035, 0.03, 0.012, TECLA, 0.004)


# --- Marcos locales: u a la derecha, v hacia quien mira, z arriba -----------------

def basis(ox, oy, oz, fx, fy):
    """Marco con origen en (ox, oy, oz) y el frente hacia (fx, fy)."""
    from mathutils import Matrix
    return Matrix(((fy, fx, 0, ox), (-fx, fy, 0, oy), (0, 0, 1, oz), (0, 0, 0, 1)))


def tilt(M, v, z, angle):
    """Un plano inclinado hacia atras angle radianes, girando sobre la recta (v, z) del marco M."""
    from mathutils import Matrix
    return M @ Matrix.Translation((0, v, z)) @ Matrix.Rotation(angle, 4, "X")


def lbox(M, name, c, s, m, bevel=0.0):
    ob = box(name, c, s, m, bevel)
    ob.data.transform(M)
    return ob


def lcyl(M, name, c, r, h, m, axis="Z", seg=12):
    ob = cyl(name, c, r, h, m, axis=axis, seg=seg, bevel=0.0)
    ob.data.transform(M)
    return ob


def framed(p, M, w, h, seed=0, screen=None):
    """Pantalla vertical con carcasa de portatil, en el plano v = 0 de M y mirando a +v."""
    import random
    rnd = random.Random(seed)
    screen = screen or PANTALLA
    lbox(M, p + "carcasa", (0, -0.025, 0), (w + 0.12, 0.05, h + 0.12), CARCASA, 0.012)
    lbox(M, p + "bisel", (0, 0.0015, 0), (w + 0.025, 0.003, h + 0.025), NEGRO)
    lbox(M, p + "pantalla", (0, 0.004, 0), (w, 0.002, h), screen)
    for k in range(6):
        bar = rnd.uniform(0.2, 0.9) * h * 0.45
        lbox(M, p + "grafica", (-w * 0.4 + k * w * 0.07, 0.0055, -h * 0.42 + bar * 0.5), (w * 0.04, 0.001, bar), GRAFICA)
    lbox(M, p + "grafica", (w * 0.15, 0.0055, h * 0.3), (w * 0.5, 0.001, 0.008), GRAFICA)
    lbox(M, p + "camara", (0, 0.001, h * 0.5 + 0.03), (0.012, 0.004, 0.012), NEGRO)


def laptop(p, x, y, z, fx, fy, seed=0):
    """Un portatil abierto sobre una mesa, con la pantalla hacia (fx, fy)."""
    M = basis(x, y, z, fx, fy)
    lbox(M, p + "carcasa", (0, 0, 0.01), (0.34, 0.24, 0.02), CARCASA, 0.006)
    lbox(M, p + "teclado", (0, -0.03, 0.0205), (0.30, 0.12, 0.002), NEGRO)
    lbox(M, p + "panel_tactil", (0, 0.075, 0.0205), (0.09, 0.05, 0.002), OSCURO)
    lid = tilt(M, -0.12, 0.02, 0.26)
    lbox(lid, p + "carcasa", (0, -0.006, 0.11), (0.34, 0.012, 0.22), CARCASA, 0.004)
    lbox(lid, p + "pantalla", (0, 0.001, 0.115), (0.30, 0.002, 0.17), PANTALLA)
    for k in range(5):
        lbox(lid, p + "grafica", (-0.1 + k * 0.05, 0.0025, 0.07 + 0.02 * ((seed + k) % 3)), (0.03, 0.001, 0.04 + 0.02 * ((seed + k) % 3)), GRAFICA)


def louvers(p, M, w, h):
    """Rejilla de ventilacion en el plano v = 0 de M: fondo negro, marco y lamas."""
    lbox(M, p + "ventila_fondo", (0, -0.002, 0), (w, 0.004, h), NEGRO)
    for side in (-1, 1):
        lbox(M, p + "rompible_ventila_marco", (side * (w * 0.5 + 0.02), 0.015, 0), (0.04, 0.03, h + 0.08), CARCASA, 0.005)
        lbox(M, p + "rompible_ventila_marco", (0, 0.015, side * (h * 0.5 + 0.02)), (w, 0.03, 0.04), CARCASA, 0.005)
    n = max(int(h / 0.06), 2)
    for k in range(n):
        lbox(M, p + "rompible_lama", (0, 0.012, -h * 0.5 + (k + 0.5) * h / n), (w, 0.02, 0.018), REJILLA)


def floor_grate(p, x, y, sx, sy):
    """Rendija de desague en el suelo: pozo negro, marco y barrotes."""
    box(p + "rejilla_fondo", (x, y, PLATE + 0.004), (sx, sy, 0.004), NEGRO, 0.0)
    for side in (-1, 1):
        box(p + "rejilla_marco", (x + side * (sx * 0.5 - 0.025), y, PLATE + 0.014), (0.05, sy, 0.024), CARCASA, 0.0)
        box(p + "rejilla_marco", (x, y + side * (sy * 0.5 - 0.025), PLATE + 0.014), (sx, 0.05, 0.024), CARCASA, 0.0)
    n = int((sx - 0.1) / 0.06)
    for k in range(n):
        box(p + "barrote", (x - sx * 0.5 + 0.05 + (k + 0.5) * (sx - 0.1) / n, y, PLATE + 0.016), (0.025, sy - 0.1, 0.02), REJILLA, 0.0)


def ceiling_vent(p, x, y, s):
    box(p + "ventila_fondo", (x, y, H - 0.005), (s, s, 0.01), NEGRO, 0.0)
    box(p + "ventila_marco", (x, y, H - 0.02), (s + 0.1, s + 0.1, 0.02), CARCASA, 0.0)
    for k in range(int(s / 0.07)):
        box(p + "rompible_lama", (x - s * 0.5 + 0.035 + k * 0.07, y, H - 0.035), (0.02, s, 0.03), REJILLA, 0.0)


ARMARIO = mat("armario", (0.56, 0.58, 0.57), rough=0.55, metal=0.2)       # chapa con pintura en polvo
PLACA = mat("placa", (0.86, 0.87, 0.85), rough=0.4, metal=0.0)            # placa de identificacion
ETIQUETA = mat("etiqueta", (0.95, 0.72, 0.08), rough=0.45, metal=0.0)     # aviso impreso: no brilla
MAGNETO = mat("magneto", (0.85, 0.86, 0.88), rough=0.35, metal=0.0)       # plastico de los magnetotermicos
MAGNETO_VERDE = mat("magneto_verde", (0.15, 0.55, 0.25), rough=0.4, metal=0.0)  # testigo de conectado


def tech_panel(p, M, seed=0):
    """Cuadro electrico de mantenimiento en la pared, con M a 1,3 m del suelo. Cuerpo de chapa con
    pintura en polvo, sujeto a la mampara por cuatro pestañas atornilladas. La puerta lleva junta, dos
    bisagras, maneta de cuarto de vuelta con cerradura, y una ventana por la que asoman los
    magnetotermicos. Encima, pilotos con bisel cromado, placa de identificacion y aviso de riesgo
    electrico. Abajo, prensaestopas con los cables hasta el suelo, y arriba el conducto al techo con
    sus abrazaderas."""
    import random
    rnd = random.Random(seed)
    w, d, h = 0.50, 0.16, 0.70
    lbox(M, p + "caja_tecnica", (0, d * 0.5, 0), (w, d, h), ARMARIO, 0.025)
    for sz in (-1, 1):
        for su in (-1, 1):
            lbox(M, p + "pestana", (su * 0.17, 0.004, sz * (h * 0.5 + 0.022)), (0.06, 0.008, 0.05), ARMARIO, 0.003)
            tuerca(M, p + "perno_pestana", (su * 0.17, 0.011, sz * (h * 0.5 + 0.028)), 0.009, 0.007)
        # Rejilla de ventilacion en los costados.
        for k in range(5):
            lbox(M, p + "ranura", (sz * (w * 0.5 + 0.0005), d * 0.55, 0.12 + k * 0.03), (0.002, 0.08, 0.012), NEGRO)
    # Puerta: un poco mas pequeña que el frente, con la junta asomando alrededor.
    lbox(M, p + "junta", (0, d + 0.002, 0), (w - 0.03, 0.004, h - 0.03), NEGRO)
    dw, dh, df = w - 0.045, h - 0.045, d + 0.02  # df: cara de la puerta
    lbox(M, p + "rompible_puerta_tecnica", (0, d + 0.012, 0), (dw, 0.016, dh), ARMARIO, 0.007)
    for z in (-0.22, 0.22):
        lcyl(M, p + "bisagra", (-dw * 0.5 - 0.004, d + 0.012, z), 0.011, 0.07, METAL, seg=12)
        lcyl(M, p + "bisagra", (-dw * 0.5 - 0.004, d + 0.012, z), 0.005, 0.09, METAL, seg=8)
    # Maneta de cuarto de vuelta y cerradura.
    hx = dw * 0.5 - 0.05
    lcyl(M, p + "roseta_maneta", (hx, df + 0.004, 0.0), 0.024, 0.008, METAL, axis="Y", seg=20)
    lbox(M, p + "maneta", (hx, df + 0.016, -0.032), (0.024, 0.016, 0.085), NEGRO, 0.007)
    lcyl(M, p + "cerradura", (hx, df + 0.005, -0.13), 0.013, 0.01, METAL, axis="Y", seg=16)
    lbox(M, p + "bocallave", (hx, df + 0.0105, -0.13), (0.003, 0.002, 0.013), NEGRO)
    # Ventana de maniobra: marco, fondo hundido y una fila de magnetotermicos en su carril.
    wu, wz, ww, wh = -0.04, 0.03, 0.30, 0.13
    lbox(M, p + "fondo_mirilla", (wu, df + 0.001, wz), (ww, 0.002, wh), OSCURO)
    lbox(M, p + "carril", (wu, df + 0.003, wz), (ww - 0.01, 0.003, 0.035), METAL)
    for k in range(6):
        u = wu - ww * 0.5 + 0.03 + k * 0.048
        lbox(M, p + "magnetotermico", (u, df + 0.012, wz), (0.04, 0.02, 0.1), MAGNETO, 0.004)
        down = rnd.random() < 0.2
        # Las palancas no brillan: una saltada (abajo) se nota por la posicion y su testigo rojo.
        lbox(M, p + "palanca_magneto", (u, df + 0.026, wz + (-0.012 if down else 0.012)), (0.012, 0.01, 0.022), NEGRO, 0.003)
        lbox(M, p + "testigo_magneto", (u, df + 0.0225, wz + 0.038), (0.014, 0.001, 0.008), VALVULA if down else MAGNETO_VERDE)
    for su in (-1, 1):
        lbox(M, p + "marco_mirilla", (wu + su * (ww * 0.5 + 0.008), df + 0.006, wz), (0.016, 0.012, wh + 0.032), NEGRO, 0.004)
    for sz in (-1, 1):
        lbox(M, p + "marco_mirilla", (wu, df + 0.006, wz + sz * (wh * 0.5 + 0.008)), (ww, 0.012, 0.016), NEGRO, 0.004)
    # Pilotos con bisel cromado.
    for k in range(3):
        u = -0.16 + k * 0.06
        anillo(p + "bisel_piloto", (u, df + 0.004, 0.25), 0.007, 0.013, 0.008, METAL, axis="Y", seg=16, M=M, bevel=0.0)
        lcyl(M, p + "piloto", (u, df + 0.004, 0.25), 0.0075, 0.007, PILOTOS[(seed + k) % 3], axis="Y", seg=12)
    # Placa de identificacion con su texto (rayas) y aviso de riesgo electrico.
    lbox(M, p + "placa", (0.04, df + 0.001, 0.25), (0.14, 0.002, 0.05), PLACA)
    for k in range(3):
        lbox(M, p + "texto_placa", (0.025 + 0.01 * k, df + 0.0022, 0.262 - k * 0.012), (0.09 - 0.02 * k, 0.0004, 0.005), NEGRO)
    triangulo(M, p + "aviso_borde", (0.17, df + 0.001, 0.25), 0.085, 0.002, NEGRO)
    triangulo(M, p + "etiqueta", (0.17, df + 0.0022, 0.247), 0.064, 0.002, ETIQUETA)
    lbox(M, p + "rayo_aviso", (0.17, df + 0.0034, 0.243), (0.006, 0.0006, 0.026), NEGRO)
    # Prensaestopas abajo, con los cables hasta el zocalo.
    bottom = -h * 0.5
    for k, u in enumerate((-0.13, 0.0, 0.13)):
        lcyl(M, p + "prensaestopas", (u, 0.07, bottom - 0.012), 0.02, 0.024, NEGRO, seg=12)
        tuerca(M, p + "tuerca_prensa", (u, 0.07, bottom - 0.002), 0.023, 0.008, axis="Z")
        length = 1.3 + bottom - 0.024 - PLATE  # hasta el suelo
        lcyl(M, p + "cable", (u, 0.07, bottom - 0.024 - length * 0.5), 0.01, length, NEGRO, seg=10)
    # El conducto que sube al techo, con su prensaestopas y dos abrazaderas a la mampara.
    lcyl(M, p + "prensaestopas", (0.15, 0.07, h * 0.5 + 0.012), 0.045, 0.024, NEGRO, seg=14)
    lcyl(M, p + "conducto_cables", (0.15, 0.07, h * 0.5 + 1.15), 0.035, 2.3, METAL, seg=16)
    from mathutils import Matrix
    for z in (0.9, 1.9):
        abrazadera(p, M @ Matrix.Translation((0.15, 0.07, z)), 0.035, 0.07)
    pasamuros(p, M @ Matrix.Translation((0, 0, -1.3)), 0.15, 0.07, 0.035)  # M va a 1,3 m del suelo


def pasamuros(p, M, u, v, r):
    """Collarin donde un tubo vertical de la pared del pasillo atraviesa el chaflan del techo: un aro
    inclinado como el chaflan. M es el marco de la pared (v hacia el pasillo)."""
    from mathutils import Matrix
    (xa, za), (xb, zb) = CHAMFER
    slope = (zb - za) / (xa - xb)
    z = za + slope * (v - 0.005)
    tilt_ = math.atan2(zb - za, xa - xb)  # el eje del aro, perpendicular al chaflan
    anillo(p + "pasamuros", (0, 0, 0), r + 0.002, r + 0.04, 0.018, CARCASA, M=M @ Matrix.Translation((u, v, z)) @ Matrix.Rotation(tilt_, 4, "X"), bevel=0.004)


def pipe_riser(p, M, seed=0):
    """Dos tuberias del suelo al techo, sujetas a la mampara con abrazaderas, unidas por una brida
    atornillada y con una valvula de volante."""
    from mathutils import Matrix
    (xa, za), (xb, zb) = CHAMFER
    top = za + (zb - za) / (xa - xb) * (0.12 + 0.07) + 0.03  # se mete unos cm en el chaflan y no sale por el
    for k, (u, r, m) in enumerate(((-0.1, 0.06, mat("cobre", (0.72, 0.45, 0.25), rough=0.35, metal=0.9)), (0.1, 0.045, METAL))):
        lcyl(M, p + "tubo_mantenimiento", (u, 0.12, top * 0.5), r, top, m, seg=16)
        for z in (0.5, 2.6):
            abrazadera(p, M @ Matrix.Translation((u, 0.12, z + 0.03 * k)), r, 0.12)
        brida(p, M @ Matrix.Translation((u, 0.12, 1.6 + 0.1 * k)), r)
        pasamuros(p, M, u, 0.12, r)
    lcyl(M, p + "eje_valvula", (-0.1, 0.22, 1.1), 0.015, 0.16, METAL, axis="Y", seg=12)
    anillo(p + "valvula", (-0.1, 0.3, 1.1), 0.095, 0.12, 0.022, VALVULA, axis="Y", seg=32, M=M, bevel=0.006)
    for k in range(3):  # radios del volante
        a = 2 * math.pi * k / 3
        ob = box(p + "valvula", (0, 0, 0), (0.19, 0.012, 0.014), VALVULA, 0.004)
        ob.data.transform(M @ Matrix.Translation((-0.1, 0.3, 1.1)) @ Matrix.Rotation(a, 4, "Y"))
    lcyl(M, p + "valvula_centro", (-0.1, 0.31, 1.1), 0.028, 0.03, CARCASA, axis="Y", seg=16)
    tuerca(M, p + "tuerca_valvula", (-0.1, 0.327, 1.1), 0.014, 0.01)


def arcade(p, x, y, fx, fy, body, seed=0):
    """Maquina de juegos para el descanso de la tripulacion."""
    M = basis(x, y, 0, fx, fy)
    lbox(M, p + "maquina", (0, -0.1, 0.9), (0.75, 0.6, 1.8), body, 0.03)
    lbox(M, p + "mando", (0, 0.27, 0.98), (0.75, 0.34, 0.07), OSCURO, 0.015)
    lbox(M, p + "frente_bajo", (0, 0.25, 0.47), (0.73, 0.3, 0.94), body, 0.02)
    for side in (-1, 1):
        lbox(M, p + "franja", (side * 0.38, 0.0, 1.0), (0.01, 0.75, 0.05), ACENTO)
    lbox(M, p + "rotulo", (0, 0.205, 1.72), (0.68, 0.01, 0.14), mat("rotulo", (1.0, 0.45, 0.65), emit=3.0))
    framed(p, tilt(M, 0.22, 1.33, 0.22), 0.5, 0.36, seed, mat("juego", (0.15, 0.30, 0.55), emit=3.0))
    lcyl(M, p + "palanca", (-0.18, 0.3, 1.05), 0.01, 0.08, METAL, seg=8)
    lcyl(M, p + "bola", (-0.18, 0.3, 1.1), 0.028, 0.04, PILOTOS[2], seg=10)
    for k in range(4):
        lcyl(M, p + "boton", (0.0 + k * 0.07, 0.3 - 0.02 * (k % 2), 1.02), 0.022, 0.015, PILOTOS[k], seg=10)
    lbox(M, p + "ranura", (0.0, 0.401, 0.6), (0.12, 0.004, 0.05), NEGRO)


def vending(p, x, y, fx, fy):
    """Maquina de bebidas y comida: escaparate iluminado, teclado con pantalla y la boca abajo."""
    import random
    rnd = random.Random(5)
    M = basis(x, y, 0, fx, fy)
    lbox(M, p + "maquina", (0, 0, 0.98), (1.1, 0.75, 1.95), CASCO, 0.03)
    lbox(M, p + "escaparate", (-0.12, 0.376, 1.2), (0.75, 0.004, 1.3), mat("escaparate", (0.30, 0.35, 0.40), emit=1.2))
    for r in range(5):
        lbox(M, p + "balda", (-0.12, 0.38, 0.6 + r * 0.27), (0.72, 0.01, 0.015), METAL)
        for c in range(6):
            m = [PILOTOS[0], PILOTOS[1], PILOTOS[2], mat("lata_azul", (0.2, 0.4, 1.0), emit=2.0)][rnd.randrange(4)]
            lbox(M, p + "producto", (-0.42 + c * 0.12, 0.383, 0.68 + r * 0.27), (0.07, 0.006, 0.12), m)
    framed(p, M @ __import__("mathutils").Matrix.Translation((0.4, 0.375, 1.45)), 0.14, 0.1, 9)
    for r in range(4):
        for c in range(3):
            lbox(M, p + "tecla", (0.36 + c * 0.04, 0.38, 1.25 - r * 0.045), (0.03, 0.01, 0.03), TECLA, 0.003)
    lbox(M, p + "boca", (-0.12, 0.377, 0.3), (0.6, 0.006, 0.2), NEGRO)


def planning_table(p, x, y, seed=0):
    """Mesa de planificacion: tablero con un plano en pantalla y dos portatiles."""
    box(p + "mesa", (x, y, 0.9), (2.4, 1.6, 0.06), PANEL, 0.02)
    box(p + "pie_mesa", (x, y, 0.44), (1.6, 0.9, 0.82), OSCURO, 0.04)
    box(p + "carcasa", (x - 0.4, y, 0.945), (1.5, 1.1, 0.03), CARCASA, 0.01)
    box(p + "pantalla", (x - 0.4, y, 0.961), (1.36, 0.96, 0.002), mat("plano", (0.10, 0.30, 0.40), emit=2.5))
    for k in range(7):
        box(p + "grafica", (x - 1.0 + k * 0.2, y, 0.9625), (0.006, 0.9, 0.001), GRAFICA)
        box(p + "grafica", (x - 0.4, y - 0.42 + k * 0.14, 0.9625), (1.3, 0.006, 0.001), GRAFICA)
    box(p + "holo", (x - 0.55, y + 0.1, 0.9627), (0.4, 0.25, 0.001), mat("holo", (1.0, 0.70, 0.30), emit=5.0))
    laptop(p, x + 0.75, y - 0.38, 0.93, 1, 0, seed)
    laptop(p, x + 0.75, y + 0.38, 0.93, 1, 0, seed + 1)


def console(p, x, y, width, facing=1, seed=1):
    """Consola de pie con pupitre inclinado, a lo cabina de la NASA; el operador queda en y + facing * 1.4."""
    import random
    rnd = random.Random(seed)
    d = facing
    pts = [(y - 0.45 * d, 0), (y + 0.35 * d, 0), (y + 0.35 * d, 0.75), (y + 0.5 * d, 0.95), (y - 0.25 * d, 1.25), (y - 0.45 * d, 1.25)]
    profile(p + "consola", x - width * 0.5, x + width * 0.5, pts, PANEL, 0.05)
    box(p + "zocalo_consola", (x, y - 0.05 * d, 0.06), (width + 0.1, 0.9, 0.12), OSCURO, 0.03)
    solido(p, (x, y, 0.625), (width, 0.9, 1.25))
    # El plano del pupitre: s = 0 en el borde delantero, s = 0,8 al fondo.
    L = math.hypot(0.75, 0.3)
    M = plane(x, y + 0.5 * d, 0.95, (-0.75 * d / L, 0.3 / L), (0.3 * d / L, 0.75 / L), d)
    in_plane(M, p + "chapa_pupitre", 0, 0.4, 0.004, width - 0.08, 0.76, 0.008, OSCURO)
    # Teclado: tres filas de teclas, y unas pocas de color.
    cols = max(int((width * 0.5) / 0.045), 6)
    for r in range(3):
        for c in range(cols):
            m = TECLA if rnd.random() > 0.12 else PILOTOS[rnd.randrange(2)]
            in_plane(M, p + "tecla", -cols * 0.0225 + c * 0.045 + 0.022, 0.07 + r * 0.045, 0.016, 0.036, 0.036, 0.018, m, 0.004)
    # Pantallas multifuncion en fila.
    n = max(1, int(width / 0.75))
    w = (width - 0.2) / n - 0.24
    for k in range(n):
        mfd(p, M, -width * 0.5 + 0.1 + (k + 0.5) * (width - 0.2) / n, 0.36, w, 0.26, seed * 10 + k)
    # Fila de interruptores de palanca con guardas, y pilotos encima.
    for k in range(int((width - 0.2) / 0.07)):
        u = -width * 0.5 + 0.14 + k * 0.07
        in_plane(M, p + "base_interruptor", u, 0.6, 0.012, 0.04, 0.04, 0.02, NEGRO)
        knob_in_plane(M, p + "palanca", u, 0.6, 0.006, 0.05, TECLA)
        if k % 3 == 0:
            in_plane(M, p + "guarda", u, 0.6, 0.03, 0.06, 0.008, 0.06, PILOTOS[2] if k % 6 == 0 else NEGRO)
        in_plane(M, p + "piloto", u, 0.68, 0.012, 0.03, 0.02, 0.012, PILOTOS[rnd.randrange(4)])
    for k in range(int((width - 0.3) / 0.12)):
        knob_in_plane(M, p + "perilla", -width * 0.5 + 0.2 + k * 0.12, 0.75, 0.022, 0.03, NEGRO)
    # El panel alto: pantalla, matriz de disyuntores y una franja de avisos.
    box(p + "monitor", (x, y - 0.38 * d, 1.65), (width * 0.92, 0.08, 0.7), CARCASA, 0.03)
    cyl(p + "bisagra", (x, y - 0.38 * d, 1.29), 0.05, width * 0.8, CARCASA, axis="X", seg=12, bevel=0.0)
    Mu = plane(x, y - 0.33 * d, 1.65, (0, 1), (d, 0), d)  # el plano vertical, mirando al operador
    mw = width * 0.4
    mfd(p, Mu, -width * 0.2, 0.05, mw, 0.42, seed * 31)
    for r in range(5):
        for c in range(int(width * 0.35 / 0.06)):
            knob_in_plane(Mu, p + "disyuntor", width * 0.06 + c * 0.06, -0.2 + r * 0.08, 0.016, 0.03, NEGRO if rnd.random() > 0.1 else PILOTOS[2])
    for c in range(int(width * 0.8 / 0.1)):
        in_plane(Mu, p + "aviso_panel", -width * 0.4 + 0.05 + c * 0.1, 0.3, 0.005, 0.085, 0.04, 0.01, PILOTOS[rnd.randrange(4)] if rnd.random() > 0.5 else NEGRO)


def seat(p, x, y, facing=1):
    d = facing
    cyl(p + "pie_asiento", (x, y, 0.25), 0.08, 0.5, OSCURO, seg=12)
    profile(p + "asiento", x - 0.3, x + 0.3, [(y - 0.3 * d, 0.45), (y + 0.3 * d, 0.45), (y + 0.3 * d, 0.58), (y - 0.3 * d, 0.58)], TELA, 0.05)
    profile(p + "respaldo", x - 0.28, x + 0.28, [(y + 0.25 * d, 0.58), (y + 0.4 * d, 0.58), (y + 0.48 * d, 1.25), (y + 0.33 * d, 1.25)], TELA, 0.05)


# --- Puente ---------------------------------------------------------------------

PIT_END, TIER_END, PIT_TOP, TIER_TOP, UNDER, CHAIR_Y = -12.0, -7.0, -1.2, -0.6, -1.6, -5.0  # como en OnFoot.cpp


def lifted(z0, fn, *args, **kwargs):
    """Llama a fn y sube (o baja) z0 todo lo que cree: muebles en el foso o en la grada, con sus
    cajas de choque y sus marcas."""
    from mathutils import Matrix
    before = set(scene.objects)
    solids = {k: len(v) for k, v in SOLIDS.items()}
    marks = {k: len(v) for k, v in MARKS.items()}
    fn(*args, **kwargs)
    for ob in set(scene.objects) - before:
        ob.data.transform(Matrix.Translation((0, 0, z0)))
    for k, v in SOLIDS.items():
        for i in range(solids.get(k, 0), len(v)):
            a = v[i]
            v[i] = (a[0], a[1], a[2] + z0, a[3], a[4], a[5] + z0)
    for k, v in MARKS.items():
        for i in range(marks.get(k, 0), len(v)):
            a = v[i]
            v[i] = (a[0], a[1], a[2], a[3] + z0, a[4], a[5], a[6])


def captain_chair(p, x, y):
    """La silla del capitan: pie giratorio, asiento ancho, respaldo alto y reposabrazos con mandos."""
    base_z = 0.3
    cyl(p + "pie_capitan", (x, y, base_z + 0.05), 0.45, 0.1, CARCASA, seg=24, bevel=0.0)
    cyl(p + "columna_capitan", (x, y, base_z + 0.3), 0.12, 0.45, METAL, seg=16, bevel=0.0)
    box(p + "asiento_capitan", (x, y, base_z + 0.58), (0.75, 0.7, 0.14), TELA, 0.05)
    profile(p + "respaldo_capitan", x - 0.36, x + 0.36, [(y + 0.28, base_z + 0.62), (y + 0.42, base_z + 0.62), (y + 0.52, base_z + 1.55), (y + 0.36, base_z + 1.55)], TELA, 0.06)
    box(p + "cabecero_capitan", (x, y + 0.47, base_z + 1.62), (0.42, 0.14, 0.2), CARCASA, 0.04)
    for sx in (-1, 1):
        box(p + "brazo_capitan", (x + sx * 0.45, y - 0.05, base_z + 0.82), (0.14, 0.62, 0.08), CARCASA, 0.03)
        box(p + "pata_brazo", (x + sx * 0.45, y + 0.15, base_z + 0.7), (0.1, 0.1, 0.22), METAL, 0.0)
        box(p + "mando_brazo", (x + sx * 0.45, y - 0.2, base_z + 0.865), (0.1, 0.24, 0.01), PANTALLA, 0.0)
        for k in range(3):
            cyl(p + "boton", (x + sx * 0.45, y + 0.02 + k * 0.06, base_z + 0.87), 0.015, 0.012, PILOTOS[k], seg=8, bevel=0.0)


def office(p, sx):
    """Oficina acristalada en la esquina de popa sx: mamparas de cristal con marco, mesa y estanteria."""
    xi, xo, yf = sx * 5.0, sx * W, -4.5
    hgt = H
    # Marco de la mampara a lo largo de y (x = xi), con la puerta entre y -3.3 y -1.3.
    for y in (yf, -3.3, -1.3, -0.05):
        box(p + "poste_oficina", (xi, y, hgt * 0.5), (0.1, 0.1, hgt), CARCASA, 0.01)
    for y0_, y1_ in ((yf, -3.3), (-1.3, 0.0)):
        for z in (0.05, 0.95, 2.4):
            box(p + "travesano", (xi, (y0_ + y1_) * 0.5, z), (0.08, y1_ - y0_, 0.06), CARCASA, 0.0)
        box(p + "filo_cristal", (xi, (y0_ + y1_) * 0.5, 2.0), (0.012, y1_ - y0_, 0.01), mat("filo", (0.5, 0.9, 1.0), emit=2.5), 0.0)
    box(p + "dintel_oficina", (xi, -2.3, 2.4), (0.12, 2.0, 0.1), CARCASA, 0.0)
    # El cristal se ve a traves, pero no se pasa; tampoco por la mesa ni la estanteria.
    solido(p, (xi, -3.9, H * 0.5), (0.1, 1.2, H))
    solido(p, (xi, -0.65, H * 0.5), (0.1, 1.3, H))
    solido(p, (sx * 7.5, yf, H * 0.5), (5.0, 0.1, H))
    solido(p, (sx * 8.2, -1.0, 0.39), (2.0, 0.9, 0.78))
    solido(p, (sx * 9.6, -3.2, 1.0), (0.6, 1.6, 2.0))
    # Marco a lo largo de x (y = -4.5).
    for x in (xi, sx * 7.5, xo - sx * 0.05):
        box(p + "poste_oficina", (x, yf, hgt * 0.5), (0.1, 0.1, hgt), CARCASA, 0.01)
    for z in (0.05, 0.95, 2.4):
        box(p + "travesano", ((xi + xo) * 0.5, yf, z), (5.0, 0.08, 0.06), CARCASA, 0.0)
    box(p + "filo_cristal", ((xi + xo) * 0.5, yf, 2.0), (5.0, 0.012, 0.01), mat("filo", (0.5, 0.9, 1.0), emit=2.5), 0.0)
    # Mesa con monitor y portatil, silla y estanteria con archivadores.
    dx = sx * 8.2
    box(p + "mesa_oficina", (dx, -1.0, 0.75), (2.0, 0.9, 0.05), PANEL, 0.02)
    box(p + "cajonera", (dx + sx * 0.6, -1.0, 0.37), (0.6, 0.8, 0.72), CARCASA, 0.02)
    box(p + "pata_mesa", (dx - sx * 0.9, -1.0, 0.37), (0.06, 0.8, 0.72), METAL, 0.0)
    framed(p, basis(dx, -0.62, 1.15, 0, -1), 0.55, 0.32, int(sx + 7))
    box(p + "pie_monitor", (dx, -0.58, 0.88), (0.08, 0.06, 0.26), CARCASA, 0.0)
    laptop(p, dx - sx * 0.55, -1.15, 0.775, 0, -1, int(sx + 9))
    seat(p, dx, -1.95, facing=-1)
    box(p + "estanteria", (sx * 9.6, -3.2, 1.0), (0.6, 1.6, 2.0), CARCASA, 0.02)
    import random
    rnd = random.Random(int(sx * 5 + 11))
    for z in (0.45, 1.0, 1.55):
        box(p + "balda", (sx * 9.55, -3.2, z - 0.2), (0.5, 1.5, 0.03), METAL, 0.0)
        y = -3.9
        while y < -2.5:
            w = rnd.uniform(0.06, 0.12)
            box(p + "archivador", (sx * 9.5, y + w * 0.5, z), (0.35, w, 0.34), [AVISO, PANEL, TELA, CASCO][rnd.randrange(4)] if rnd.random() > 0.5 else TELA, 0.005)
            y += w + 0.01
    box(p + "lampara", (sx * 7.5, -2.2, H - 0.27), (1.2, 1.2, 0.05), LUZ, 0.0)


# Ventanal lateral inclinado, como las ventanillas de una cabina de avion: la parte de arriba echada
# hacia popa. De abajo (bajo el suelo de la grada) hasta la cornisa.
SIDE_LOW, SIDE_HIGH, SIDE_RAKE = -0.9, 3.5, 1.3
SIDE_POSTS = (-17.7, -15.6, -13.5, -11.4, -9.3)  # pie de cada montante; arriba van SIDE_RAKE mas a popa


def beam(name, a, b, t, m, bevel=0.03):
    """Viga de seccion cuadrada t entre los puntos a y b."""
    from mathutils import Matrix, Vector
    a, b = Vector(a), Vector(b)
    d = b - a
    ob = box(name, (0, 0, 0), (t, t, d.length), m, bevel)
    ob.data.transform(Matrix.Translation((a + b) * 0.5) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4())
    return ob


def bridge_window_wall(p, sx):
    """Costado del puente con el ventanal lateral inclinado recortado."""
    y0, y1 = -BRIDGE, 0.0
    wall = box(p + "costado", (sx * (W + T * 0.5), (y0 + y1) * 0.5, (H + UNDER) * 0.5), (T, y1 - y0, H - UNDER), CASCO, 0.0)
    solido(p, (sx * (W + T * 0.5), (y0 + y1) * 0.5, (H + UNDER) * 0.5), (T, y1 - y0, H - UNDER))  # con el cristal
    # El hueco: un paralelogramo, con los cantos de proa y popa inclinados como los montantes.
    me = bpy.data.meshes.new("cortador")
    bm = bmesh.new()
    ya, yb = SIDE_POSTS[0], SIDE_POSTS[-1]
    quad = [(ya, SIDE_LOW), (yb, SIDE_LOW), (yb + SIDE_RAKE, SIDE_HIGH), (ya + SIDE_RAKE, SIDE_HIGH)]
    xs = (sx * (W - 0.5), sx * (W + T + 0.5))
    vs = [[bm.verts.new((x, y, z)) for (y, z) in quad] for x in xs]
    bm.faces.new(vs[0])
    bm.faces.new(list(reversed(vs[1])))
    for i in range(4):
        j = (i + 1) % 4
        bm.faces.new((vs[0][i], vs[1][i], vs[1][j], vs[0][j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    cutter = bpy.data.objects.new("cortador", me)
    scene.collection.objects.link(cutter)
    mod = wall.modifiers.new("hueco", "BOOLEAN")
    mod.operation = "DIFFERENCE"
    mod.object = cutter
    mod.solver = "EXACT"
    dg = bpy.context.evaluated_depsgraph_get()
    wall.data = bpy.data.meshes.new_from_object(wall.evaluated_get(dg))
    wall.modifiers.clear()
    bpy.data.objects.remove(cutter)
    # Los montantes inclinados, el alfeizar y el dintel: un solo marco, con los nudos limpios.
    x = sx * (W + 0.05)
    panes = [[(x, a, SIDE_LOW), (x, b, SIDE_LOW), (x, b + SIDE_RAKE, SIDE_HIGH), (x, a + SIDE_RAKE, SIDE_HIGH)] for a, b in zip(SIDE_POSTS, SIDE_POSTS[1:])]
    enrejado(p + "marco_ventanal", panes, 0.26, OSCURO, 0.05)
    # Zocalo, cornisa y luz del resto del costado.
    box(p + "zocalo", (sx * (W - 0.15), -3.6, 0.35), (0.3, 7.2, 0.7), PANEL, 0.04)
    box(p + "cornisa", (sx * (W - 0.35), -9.0, H - 0.3), (0.7, 18.0, 0.25), PANEL, 0.04)
    box(p + "lampara_canal", (sx * (W - 0.62), -9.0, H - 0.44), (0.08, 17.4, 0.04), LUZ, 0.0)


# El parabrisas, como la cabina de un avion: un morro facetado que sale por delante de la mampara de
# proa (y = -18), baja por debajo del suelo del foso y sube hasta enlazar con las ventanas del techo.
# Cada punto del perfil: (y, z, media manga). Se estrecha hacia la nariz, como la nave.
CANOPY = [(-18.0, -1.6, 10.0), (-19.7, -0.6, 8.8), (-20.5, 1.0, 7.6), (-20.0, 2.6, 7.6), (-18.6, 3.9, 8.8), (-18.0, H + 0.35, 10.0)]
CANOPY_POSTS = (-1.0, -0.66, -0.33, 0.0, 0.33, 0.66, 1.0)


def canopy(p):
    """El marco del parabrisas, los laterales del morro y las ventanas del techo, en una sola malla: cada
    cristal es una cara de la rejilla y el alambre la convierte en largueros unidos en los nudos."""
    panes = []
    for (ya, za, wa), (yb, zb, wb) in zip(CANOPY, CANOPY[1:]):
        for f0, f1 in zip(CANOPY_POSTS, CANOPY_POSTS[1:]):
            panes.append([(f0 * wa, ya, za), (f1 * wa, ya, za), (f1 * wb, yb, zb), (f0 * wb, yb, zb)])
        # Los laterales del morro: del montante de la esquina al canto (arriba y abajo, triangulos).
        for sx in (-1, 1):
            panes.append([(sx * W, -18.0, za), (sx * wa, ya, za), (sx * wb, yb, zb), (sx * W, -18.0, zb)])
    # Ventanas del techo, sobre el foso: siguen a los montantes del parabrisas hasta y = -13.
    rows = [(-18.0 + 5.0 * s, s) for s in (0.0, 0.32, 0.66, 1.0)]
    for (ya, sa), (yb, sb) in zip(rows, rows[1:]):
        for f0, f1 in zip(CANOPY_POSTS, CANOPY_POSTS[1:]):
            pt = lambda f, y, s: (f * (10.0 - 0.4 * s), y, H + 0.35 - 0.15 * s)
            panes.append([pt(f0, ya, sa), pt(f1, ya, sa), pt(f1, yb, sb), pt(f0, yb, sb)])
    enrejado(p + "marco_cabina", panes, 0.2, OSCURO, 0.05)
    # Filo del suelo del foso, donde empieza el cristal de abajo, y una luz de navegacion en la nariz.
    box(p + "filo_suelo", (0, -17.98, PIT_TOP - 0.02), (2 * W, 0.06, 0.06), ACENTO, 0.0)
    box(p + "visera", (0, -17.85, PIT_TOP + 0.08), (2 * W - 0.6, 0.3, 0.16), CARCASA, 0.04)


STAIRS = ((0.0, 3.0), (-8.5, 2.0), (8.5, 2.0))   # (x, ancho) de las escaleras entre niveles


def railing(p, y, z):
    """Barandilla en el canto de un nivel (y, a la altura z del nivel de arriba), abierta en las
    escaleras: postes, pasamanos y barra media. Choca: nadie se cae al foso."""
    gaps = [(x - w * 0.5 - 0.05, x + w * 0.5 + 0.05) for x, w in STAIRS]
    for a, b in spans(-W + 0.3, W - 0.3, gaps):
        yy = y + 0.08
        n = max(int((b - a) / 1.2), 1)
        for k in range(n + 1):
            x = a + (b - a) * k / n
            box(p + "poste_barandilla", (x, yy, z + 0.52), (0.06, 0.06, 1.04), CARCASA, 0.01)
        cyl(p + "barandilla", ((a + b) * 0.5, yy, z + 1.05), 0.03, b - a, METAL, axis="X", seg=12, bevel=0.0)
        box(p + "barra_media", ((a + b) * 0.5, yy, z + 0.55), (b - a, 0.025, 0.04), CARCASA, 0.0)
        box(p + "rodapie", ((a + b) * 0.5, yy, z + 0.06), (b - a, 0.02, 0.12), OSCURO, 0.0)
        solido(p, ((a + b) * 0.5, yy, z + 0.55), (b - a, 0.1, 1.1))


def wall_bay(p, sx, y):
    """Puesto de sistemas metido en la pared del costado sx: armario bajo, pupitre inclinado con
    teclas, dos pantallas en angulo, columnas de pulsadores redondos y una franja de luz."""
    import random
    rnd = random.Random(int(y * 3 + sx * 7))
    M = basis(sx * (W - 0.02), y, 0.0, -sx, 0)
    lbox(M, p + "armario_puesto", (0, 0.3, 0.42), (2.2, 0.6, 0.84), PANEL, 0.03)
    lbox(M, p + "zocalo_puesto", (0, 0.27, 0.05), (2.2, 0.56, 0.1), OSCURO, 0.0)
    desk = tilt(M, 0.62, 0.86, -0.28)  # el pupitre, inclinado hacia quien se acerca
    lbox(desk, p + "pupitre", (0, -0.24, 0.02), (2.2, 0.5, 0.04), CARCASA, 0.01)
    for r in range(3):
        for c in range(20):
            m = TECLA if rnd.random() > 0.1 else PILOTOS[rnd.randrange(3)]
            lbox(desk, p + "tecla", (-0.95 + c * 0.1, -0.1 - r * 0.09, 0.05), (0.07, 0.07, 0.02), m, 0.005)
    lbox(desk, p + "acento_puesto", (0, 0.0, 0.035), (2.2, 0.02, 0.012), ACENTO)
    lbox(M, p + "panel_alto", (0, 0.06, 1.95), (2.2, 0.12, 1.9), CARCASA, 0.02)
    for u, ang in ((-0.52, 0.18), (0.52, -0.18)):
        from mathutils import Matrix
        S = M @ Matrix.Translation((u, 0.16, 1.55)) @ Matrix.Rotation(ang, 4, "Z") @ Matrix.Rotation(-0.12, 4, "X")
        framed(p, S, 0.86, 0.5, int(y * 5 + u * 10))
    for u in (-1.02, 1.02):
        for k in range(5):
            lcyl(M, p + "pulsador", (u, 0.14, 1.22 + k * 0.12), 0.035, 0.03, TECLA if k % 2 else PILOTOS[3], axis="Y", seg=12)
    louvers(p, M @ __import__("mathutils").Matrix.Translation((0, 0.121, 2.55)), 1.6, 0.3)
    solido(p, (sx * (W - 0.35), y, 0.6), (0.7, 2.2, 1.2))


def coffer(p, x0, x1, y0, y1):
    """Artesonado del techo: un marco que baja 0,4 m (sin tapar, desde la silla, las pantallas de las
    camaras), el fondo hundido y dos franjas de luz."""
    xm = (x0 + x1) * 0.5
    loop = [(xm, y0), (x1, y0), (x1, y1), (x0, y1), (x0, y0), (xm, y0)]
    tira(p + "artesonado", loop, 0.3, H - 0.4, H - 0.2, lambda u, v, d: (u, v, d), PANEL, r=0.6, bevel=0.03)
    box(p + "fondo_artesonado", ((x0 + x1) * 0.5, (y0 + y1) * 0.5, H - 0.26), (x1 - x0 - 0.3, y1 - y0 - 0.3, 0.02), OSCURO, 0.0)
    for x in (x0 + 0.55, x1 - 0.55):
        box(p + "lampara", (x, (y0 + y1) * 0.5, H - 0.3), (0.25, y1 - y0 - 1.0, 0.04), LUZ, 0.0)


def puente():
    p = "puente_"
    y0, y1 = -BRIDGE, 0.0
    # Suelos: el foso de proa, la grada y el nivel de la silla, con sus frentes y filos de luz.
    box(p + "suelo", (0, (y0 + PIT_END) * 0.5, (PIT_TOP + UNDER) * 0.5), (2 * W + 2 * T, PIT_END - y0, PIT_TOP - UNDER), SUELO, 0.0)
    box(p + "suelo", (0, (PIT_END + TIER_END) * 0.5, (TIER_TOP + UNDER) * 0.5), (2 * W + 2 * T, TIER_END - PIT_END, TIER_TOP - UNDER), SUELO, 0.0)
    box(p + "suelo", (0, TIER_END * 0.5, UNDER * 0.5), (2 * W + 2 * T, -TIER_END, -UNDER), SUELO, 0.0)
    solido(p, (0, (y0 + PIT_END) * 0.5, (PIT_TOP + UNDER) * 0.5), (2 * W, PIT_END - y0, PIT_TOP - UNDER))
    solido(p, (0, (PIT_END + TIER_END) * 0.5, (TIER_TOP + UNDER) * 0.5), (2 * W, TIER_END - PIT_END, TIER_TOP - UNDER))
    solido(p, (0, TIER_END * 0.5, -T * 0.5), (2 * W + 2 * T, -TIER_END, T))
    # Cristal y techo que no se ven como caja: el parabrisas en la proa y el techo entero (sobre el foso
    # son las ventanas de arriba).
    solido(p, (0, y0 - T * 0.5, (H + UNDER) * 0.5), (2 * W, T, H - UNDER))
    solido(p, (0, (y0 + y1) * 0.5, H + T * 0.5), (2 * W + 2 * T, y1 - y0, T))
    for edge, top in ((PIT_END, TIER_TOP), (TIER_END, 0.0)):
        box(p + "frente_nivel", (0, edge - 0.01, top - 0.3), (2 * W, 0.02, 0.6), PANEL, 0.0)
        box(p + "filo_nivel", (0, edge - 0.03, top - 0.04), (2 * W, 0.03, 0.03), ACENTO, 0.0)
    # Planchas en relieve en los tres niveles, estriadas en los pasos de las escaleras.
    aisle = lambda x, y: any(abs(x - sx_) < w_ * 0.5 + 0.2 for sx_, w_ in STAIRS)
    for a, b, top in ((y0, PIT_END, PIT_TOP), (PIT_END, TIER_END, TIER_TOP), (TIER_END, y1, 0.0)):
        deck_plates(p, -W + 0.3, W - 0.3, a, b, top, aisle)
    # Escaleras: en el centro y junto a cada costado, con el canto marcado.
    for x, w in STAIRS:
        for edge, top in ((PIT_END, PIT_TOP + 0.3), (TIER_END, TIER_TOP + 0.3)):
            box(p + "escalon", (x, edge - 0.225, (top + UNDER) * 0.5), (w, 0.45, top - UNDER), PANEL, 0.02)
            solido(p, (x, edge - 0.225, (top + UNDER) * 0.5), (w, 0.45, top - UNDER))
            box(p + "canto", (x, edge - 0.44, top + 0.004), (w, 0.04, 0.01), AVISO, 0.0)
            box(p + "canto", (x, edge - 0.02, top + 0.304 + PLATE), (w, 0.04, 0.01), AVISO, 0.0)
    # Techo, abierto sobre el foso (ventanas de techo del parabrisas), con cuadernas de una pieza que
    # bajan curvas hasta los costados; las dos de popa llegan hasta el zocalo.
    box(p + "techo", (0, -13.0 * 0.5, H + T * 0.5), (2 * W + 2 * T, 13.0, T), CASCO, 0.0)
    for i in range(7):
        y = -12.85 + i * 2.0
        low = 0.7 if y > -3.0 else 2.9
        hx = W - 0.15
        tira(p + "cuaderna", [(-hx, low), (-hx, H - 0.15), (hx, H - 0.15), (hx, low)], 0.3, -0.15, 0.15, lambda u, v, d, y=y: (u, y + d, v), CASCO, r=0.8, bevel=0.04)
    for sx in (-1, 1):
        bridge_window_wall(p, sx)
    canopy(p)
    # Popa del puente: mampara con la puerta al pasillo.
    wall_across(p, y1, -W, W, 0.0)
    # El foso: timon y navegacion.
    for x, seed in ((-3.0, 1), (3.0, 4)):
        lifted(PIT_TOP, console, p, x, -16.6, 2.4, facing=1, seed=seed)
        lifted(PIT_TOP, seat, p, x, -15.25, facing=1)
    lifted(PIT_TOP, floor_grate, p, 0.0, -14.0, 1.6, 0.6)
    # La grada: armas y escudos a babor, sensores a estribor.
    for x, seed in ((-6.5, 2), (6.5, 5)):
        lifted(TIER_TOP, console, p, x, -10.6, 1.6, facing=1, seed=seed)
        lifted(TIER_TOP, seat, p, x, -9.25, facing=1)
    marca(p, "puesto_1_Armas y escudos", (-6.5, -9.0, TIER_TOP))
    # La silla del capitan sobre su tarima, con los emisores de los hologramas.
    box(p + "tarima", (0, CHAIR_Y, 0.15), (3.2, 3.2, 0.3), CARCASA, 0.06)
    box(p + "filo_tarima", (0, CHAIR_Y, 0.302), (3.0, 3.0, 0.004), OSCURO, 0.0)
    for sx in (-1, 1):
        box(p + "luz_tarima", (sx * 1.58, CHAIR_Y, 0.16), (0.04, 3.0, 0.03), PANTALLA, 0.0)
        box(p + "luz_tarima", (0, CHAIR_Y + sx * 1.58, 0.16), (3.0, 0.04, 0.03), PANTALLA, 0.0)
    captain_chair(p, 0.0, CHAIR_Y)
    solido(p, (0, CHAIR_Y, 0.15), (3.2, 3.2, 0.3))
    solido(p, (0, CHAIR_Y, 0.8), (0.9, 0.9, 1.0))
    # Desde la silla se pilota (en el modo realista, se ve asi); la E de pilotaje se pulsa detras.
    marca(p, "silla", (0.0, CHAIR_Y, 0.3))
    marca(p, "puesto_0_Pilotaje", (0.0, CHAIR_Y + 2.3, 0.0))
    marca(p, "aparecer", (0.0, -2.0, 0.01))
    # Los hologramas de la interfaz, en arco delante de la silla, por debajo de los ojos (sentado, a
    # 1,5 m): no tapan el parabrisas. El juego sabe que trozo de la interfaz va en cada uno.
    eye = 1.05
    for i, (a, w, h, z) in enumerate(((-70.0, 0.62, 0.68, eye + 0.2), (-40.0, 0.62, 0.36, eye), (0.0, 1.10, 0.36, eye - 0.15),
                                      (40.0, 0.62, 0.62, eye + 0.1), (70.0, 0.62, 0.31, eye + 0.2))):
        r = math.radians(a)
        cyl(p + "emisor_holo", (math.sin(r) * 1.45, CHAIR_Y - math.cos(r) * 1.45, 0.33), 0.07, 0.06, mat("emisor", (0.4, 0.9, 1.0), emit=4.0), seg=12, bevel=0.0)
        marca(p, "holograma_%d" % i, (math.sin(r) * 1.45, CHAIR_Y - math.cos(r) * 1.45, z), -r, w, h)
    # Las tres camaras (babor, popa, estribor): monitores pequenos colgados del borde del techo, donde
    # empiezan las ventanas de arriba, vueltos hacia la silla.
    for k in range(3):
        x = (k - 1) * 1.45
        marca(p, "camara_%d" % k, (x, -12.85, 3.3), -math.atan2(x, CHAIR_Y + 12.85), 1.25, 0.7)
    # Puestos de trabajo a los lados de la tarima.
    for sx in (-1, 1):
        box(p + "mesa_puesto", (sx * 3.6, CHAIR_Y, 0.75), (0.9, 2.0, 0.05), PANEL, 0.02)
        box(p + "pie_puesto", (sx * 3.6, CHAIR_Y, 0.37), (0.6, 1.6, 0.72), CARCASA, 0.03)
        framed(p, basis(sx * 3.95, CHAIR_Y, 1.15, -sx, 0), 0.7, 0.4, int(sx + 21))
        laptop(p, sx * 3.5, CHAIR_Y - 0.5, 0.775, -sx, 0, int(sx + 23))
        office(p, sx)
    # Barandillas en los cantos de los niveles, puestos de sistemas en las paredes, el artesonado del
    # techo con su luz y la ventilacion.
    railing(p, PIT_END, TIER_TOP)
    railing(p, TIER_END, 0.0)
    for sx in (-1, 1):
        wall_bay(p, sx, -5.8)
    coffer(p, -3.0, 3.0, -11.6, -6.4)
    for sx in (-1, 1):
        ceiling_vent(p, sx * 5.0, -12.0, 0.8)
    # Donde revienta el puente cuando la nave se hunde: los monitores de las consolas, los puestos de las
    # paredes, la ventilacion, las tuberias sobre las escaleras y las luces del artesonado.
    for x in (-3.0, 3.0):
        explosion(p, "chispa", (x, -16.98, PIT_TOP + 2.05), hacia(0, 1))
    for x in (-6.5, 6.5):
        explosion(p, "chispa", (x, -10.98, TIER_TOP + 2.05), hacia(0, 1))
    for sx in (-1, 1):
        explosion(p, "cortocircuito", (sx * (W - 0.3), -5.8, 1.6), hacia(-sx, 0))
        explosion(p, "fuego", (sx * 5.0, -12.0, H - 0.1))
        explosion(p, "vapor", (sx * 8.5, -8.85, H - 0.3))
        explosion(p, "chispa", (sx * 2.45, -9.0, H - 0.35))

# --- Tramo de pasillo -----------------------------------------------------------
# Seccion de nave de verdad: el pasillo no es una caja. Las esquinas de arriba van achaflanadas (paneles
# a 45 grados con la luz), los zocalos inclinados llevan las luces de evacuacion, y cada 2 m una
# cuaderna recorre todo el perfil. Pasamanos a la altura de la cadera, para cuando falle la gravedad.

FACE = HALL - T * 0.5            # cara interior de las mamparas del pasillo
CHAMFER = ((FACE, 2.8), (1.2, 3.62))   # (x, z) de abajo y de arriba del chaflan
GUIA = mat("guia", (0.35, 1.0, 0.55), emit=3.0)
EXTINTOR = mat("extintor", (0.75, 0.06, 0.04), rough=0.4, metal=0.2)


def extrude_y(name, y0, y1, pts, m, bevel=0.0):
    """Un perfil en (X, Z) extruido de y0 a y1: chaflanes y zocalos que corren a lo largo del pasillo."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    a = [bm.verts.new((x, y0, z)) for x, z in pts]
    b = [bm.verts.new((x, y1, z)) for x, z in pts]
    n = len(pts)
    bm.faces.new(a)
    bm.faces.new(list(reversed(b)))
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((a[i], b[i], b[j], a[j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    return link(bpy.data.objects.new(name, me), m, bevel)


def spans(y0, y1, gaps):
    """Los tramos de y0 a y1 que quedan libres entre los huecos (a, b)."""
    out, start = [], y0
    for a, b in sorted(gaps):
        if a > start:
            out.append((start, min(a, y1)))
        start = max(start, b)
    if start < y1:
        out.append((start, y1))
    return [(a, b) for a, b in out if b - a > 0.2]


CUADERNAS = (0.15, 2.0, 4.0, 8.0, 10.0, SEG - 0.15)  # y de las cuadernas del pasillo


def corridor(p, door_y, risers):
    """Viste el pasillo de 0 a SEG: chaflanes con luz, zocalos con guias, cuadernas, pasamanos y el
    lomo del techo con sus tuberias. door_y: centro de las puertas; risers: {sx: [y de lo que hay en
    la pared y corta el zocalo y el pasamanos]}."""
    from mathutils import Matrix
    (xa, za), (xb, zb) = CHAMFER
    door = (door_y - GAP * 0.5 - 0.5, door_y + GAP * 0.5 + 0.5)
    for sx in (-1, 1):
        extrude_y(p + "chaflan", 0.0, SEG, [(sx * xa, za), (sx * (xa + 0.06), za + 0.06), (sx * (xb + 0.06), zb + 0.04), (sx * xb, zb)], PANEL, 0.0)
        # La luz del chaflan, corrida y algo hundida, y una junta oscura cada panel.
        mx, mz = (xa + xb) * 0.5, (za + zb) * 0.5
        for la, lb in spans(0.3, SEG - 0.3, [(y - 0.12, y + 0.12) for y in CUADERNAS if not door[0] < y < door[1]]):
            extrude_y(p + "lampara_chaflan", la, lb, [(sx * (mx - 0.02), mz - 0.08), (sx * (mx - 0.07), mz - 0.01), (sx * (mx - 0.05), mz + 0.0), (sx * mx, mz - 0.07)], LUZ, 0.0)
        cut = [(r - 0.3, r + 0.3) for r in risers.get(sx, [])] + [door]
        for a, b in spans(0.05, SEG - 0.05, cut):
            # Zocalo inclinado con una guia de evacuacion cada metro.
            extrude_y(p + "zocalo_pasillo", a, b, [(sx * FACE, 0.0), (sx * FACE, 0.28), (sx * (FACE - 0.04), 0.28), (sx * (FACE - 0.24), 0.0)], OSCURO, 0.0)
            y = math.ceil(a) + 0.5
            while y < b - 0.1:
                box(p + "guia", (sx * (FACE - 0.13), y, 0.15), (0.03, 0.12, 0.04), GUIA, 0.0)
                y += 1.0
            # Pasamanos en sus soportes.
            if b - a > 0.8:
                # La roseta va sobre las planchas bajas (0,025 de grueso) y por debajo del listel.
                zr, fp = 0.95, FACE - 0.025
                cyl(p + "pasamanos", (sx * (fp - 0.09), (a + b) * 0.5, zr), 0.022, b - a - 0.2, METAL, axis="Y", seg=10, bevel=0.0)
                for y in (a + 0.2, b - 0.2):
                    # Roseta atornillada a la mampara, brazo y la silleta donde apoya el tubo.
                    cyl(p + "soporte_pasamanos", (sx * (fp - 0.006), y, zr), 0.032, 0.012, CARCASA, axis="X", seg=14, bevel=0.003)
                    cyl(p + "soporte_pasamanos", (sx * (fp - 0.045), y, zr), 0.011, 0.066, CARCASA, axis="X", seg=12, bevel=0.0)
                    cyl(p + "soporte_pasamanos", (sx * (fp - 0.09), y, zr), 0.026, 0.03, CARCASA, axis="Y", seg=12, bevel=0.003)
                    for sz in (-1, 1):
                        tuerca(Matrix.Identity(4), p + "perno_soporte", (sx * (fp - 0.014), y, zr + sz * 0.018), 0.006, 0.006, axis="X")
    # Cuadernas: cada una de una pieza, sube por una mampara, sigue el chaflan, cruza el techo y baja por
    # la otra, con las esquinas redondeadas.
    f = FACE - 0.07
    section = [(-f, 0.0), (-f, 2.78), (-1.165, 3.55), (1.165, 3.55), (f, 2.78), (f, 0.0)]
    for y in CUADERNAS:
        if door[0] < y < door[1]:
            continue
        tira(p + "cuaderna_pasillo", section, 0.14, -0.07, 0.07, lambda u, v, d, y=y: (u, y + d, v), CASCO, r=0.25, bevel=0.03)
    # El lomo del techo: bandeja de cables, dos tuberias con abrazaderas y la luz entre ellas. Las
    # tuberias revientan (vapor) cuando la nave se hunde.
    box(p + "bandeja", (0, SEG * 0.5, H - 0.2), (1.1, SEG, 0.06), CARCASA, 0.02)
    cobre = mat("cobre", (0.72, 0.45, 0.25), rough=0.35, metal=0.9)
    for x, r, m in ((-0.38, 0.07, cobre), (0.38, 0.055, METAL)):
        for a, b in ((0.0, SEG * 0.5), (SEG * 0.5, SEG)):  # en dos tramos: cada uno se suelta solo
            cyl(p + "rompible_conducto", (x, (a + b) * 0.5, H - 0.32), r, b - a, m, axis="Y", seg=14, bevel=0.0)
        for y in (1.0, 3.0, 5.0, 7.0, 9.0, 11.0):
            # El tubo va a lo largo de Y y cuelga de la bandeja: -v del marco apunta hacia arriba.
            hang = Matrix(((1, 0, 0, x), (0, 0, 1, y), (0, -1, 0, H - 0.32), (0, 0, 0, 1)))
            abrazadera(p, hang, r, 0.32 - 0.23)
        explosion(p, "vapor", (x, 2.5 if x < 0 else 9.5, H - 0.4))


def extinguisher(p, M):
    """Armario de extintor en la pared, con el rotulo encima: lo que hay en cualquier nave de verdad."""
    lbox(M, p + "armario_extintor", (0, 0.06, 0), (0.36, 0.12, 0.62), CASCO, 0.015)
    lbox(M, p + "cristal_extintor", (0, 0.121, 0.03), (0.28, 0.003, 0.5), CRISTAL)
    lcyl(M, p + "extintor", (0, 0.06, -0.02), 0.07, 0.44, EXTINTOR, seg=12)
    lbox(M, p + "rotulo_extintor", (0, 0.1205, 0.37), (0.3, 0.003, 0.08), mat("rotulo_rojo", (1.0, 0.2, 0.15), emit=2.5))

def cabin(p, sx):
    mid = SEG * 0.5
    x = sx * (W - 1.2)
    # Litera con colchon y cabecero; taquilla con puerta y asa.
    box(p + "litera", (x, mid + 2.5, 0.22), (2.0, 2.4, 0.44), PANEL, 0.06)
    solido(p, (x, mid + 2.5, 0.3), (2.0, 2.4, 0.6))
    solido(p, (sx * (W - 0.6), mid - 2.5, 1.3), (1.0, 1.4, 2.6))  # la taquilla
    box(p + "colchon", (x, mid + 2.5, 0.53), (1.85, 2.25, 0.18), TELA, 0.08)
    box(p + "almohada", (x + sx * 0.5, mid + 2.5, 0.68), (0.5, 1.6, 0.12), mat("almohada", (0.75, 0.78, 0.82), rough=0.9, metal=0.0), 0.05)
    box(p + "taquilla", (sx * (W - 0.6), mid - 2.5, 1.3), (1.0, 1.4, 2.6), PANEL, 0.05)
    box(p + "asa", (sx * (W - 1.12), mid - 2.3, 1.3), (0.04, 0.04, 0.5), OSCURO, 0.01)
    box(p + "junta_taquilla", (sx * (W - 1.11), mid - 2.5, 1.3), (0.02, 0.02, 2.4), OSCURO, 0.0)
    box(p + "escritorio", (sx * (W - 0.5), mid, 0.75), (1.0, 1.6, 0.06), PANEL, 0.02)
    framed(p, basis(sx * (W - 0.06), mid, 1.5, -sx, 0), 1.1, 0.62, 4)
    laptop(p, sx * (W - 0.5), mid + 0.3, 0.78, -sx, 0, 2)
    box(p + "lampara", (sx * (W - 4.0), mid, H - 0.27), (1.0, 1.0, 0.05), LUZ, 0.0)
    ceiling_vent(p, sx * 4.5, 9.0, 0.6)


# --- Salas a los lados del pasillo ----------------------------------------------
# Van a estribor (x de 2 a 10); el juego las espeja para babor. Lo que estorba coincide con las cajas
# solidas de MakeShipDeck (OnFoot.cpp): si se mueve algo aqui, hay que moverlo alli.

def camarote():
    cabin("camarote_", 1)
    outer_wall("camarote_", 1, 0.0, SEG, (9.0,))


def comedor():
    p = "comedor_"
    mid = SEG * 0.5
    outer_wall(p, 1, 0.0, SEG, (5.0, 7.0))
    solido(p, (6.0, mid, 0.375), (1.4, 5.0, 0.75))                 # la mesa
    for x in (4.95, 7.05):
        solido(p, (x, mid, 0.23), (0.45, 5.0, 0.46))               # los bancos
    solido(p, (W - 0.4, mid, 0.53), (0.8, 8.0, 1.06))              # la barra
    solido(p, (3.0, 1.0, 0.95), (0.8, 0.8, 1.9))                   # la maquina de juegos
    box(p + "mesa", (6.0, mid, 0.72), (1.4, 5.0, 0.06), PANEL, 0.03)
    for y in (mid - 1.8, mid + 1.8):
        box(p + "pata_mesa", (6.0, y, 0.36), (0.2, 0.2, 0.72), OSCURO, 0.02)
    for x in (4.95, 7.05):
        box(p + "banco", (x, mid, 0.42), (0.45, 5.0, 0.08), TELA, 0.03)
        box(p + "base_banco", (x, mid, 0.19), (0.35, 4.6, 0.38), OSCURO, 0.03)
    box(p + "barra", (W - 0.4, mid, 0.5), (0.8, 8.0, 1.0), PANEL, 0.05)
    box(p + "encimera", (W - 0.42, mid, 1.03), (0.9, 8.1, 0.06), OSCURO, 0.02)
    for y in (mid - 2.5, mid, mid + 2.5):
        box(p + "dispensador", (W - 0.25, y, 1.6), (0.4, 0.7, 1.1), CASCO, 0.04)
        framed(p, basis(W - 0.45, y, 1.75, -1, 0), 0.4, 0.24, int(y))
    for y in (mid - 1.8, mid, mid + 1.8):
        cyl(p + "vaso", (6.0 + (0.3 if y != mid else -0.3), y, 0.81), 0.04, 0.12, mat("vaso", (0.8, 0.85, 0.9), rough=0.1), seg=10, bevel=0.0)
    for y in (mid - 2.0, mid + 2.0):
        box(p + "lampara", (6.0, y, H - 0.27), (1.0, 1.6, 0.05), LUZ, 0.0)
    arcade(p, 3.0, 1.0, 1, 0, mat("arcade_azul", (0.10, 0.16, 0.40), rough=0.4), 3)
    floor_grate(p, 8.6, 1.4, 0.6, 0.6)
    ceiling_vent(p, 4.0, 9.0, 0.7)
    laptop(p, 6.2, mid + 1.0, 0.75, -1, 0, 5)


def enfermeria():
    p = "enfermeria_"
    mid = SEG * 0.5
    outer_wall(p, 1, 0.0, SEG, (1.0, 11.0))
    blanco = mat("sabana", (0.85, 0.88, 0.90), rough=0.9, metal=0.0)
    for y in (mid - 3.0, mid + 3.0):
        solido(p, (W - 1.3, y, 0.4), (2.2, 1.0, 0.8))
    solido(p, (W - 0.4, mid, 1.1), (0.8, 2.2, 2.2))  # el armario
    for y in (mid - 3.0, mid + 3.0):
        box(p + "cama", (W - 1.3, y, 0.35), (2.2, 1.0, 0.7), PANEL, 0.06)
        box(p + "sabana", (W - 1.35, y, 0.74), (2.0, 0.9, 0.1), blanco, 0.04)
        box(p + "cabecero", (W - 0.25, y, 0.9), (0.1, 1.0, 0.8), CASCO, 0.03)
        box(p + "monitor", (W - 0.15, y + 0.75, 1.6), (0.15, 0.5, 0.4), OSCURO, 0.02)
        framed(p, basis(W - 0.075, y + 0.75, 1.6, -1, 0), 0.36, 0.26, int(y), mat("verde", (0.2, 0.9, 0.5), emit=3.0))
    box(p + "armario", (W - 0.4, mid, 1.1), (0.8, 2.2, 2.2), mat("blanco", (0.82, 0.84, 0.86), rough=0.3), 0.05)
    box(p + "cruz_h", (W - 0.81, mid, 1.5), (0.02, 0.6, 0.18), mat("verde", (0.2, 0.9, 0.5), emit=3.0), 0.0)
    box(p + "cruz_v", (W - 0.81, mid, 1.5), (0.02, 0.18, 0.6), mat("verde", (0.2, 0.9, 0.5), emit=3.0), 0.0)
    cyl(p + "escaner", (4.5, mid, H - 0.6), 0.7, 0.3, CASCO, seg=24, bevel=0.03)
    cyl(p + "luz_escaner", (4.5, mid, H - 0.76), 0.5, 0.02, mat("verde", (0.2, 0.9, 0.5), emit=3.0), seg=24, bevel=0.0)
    box(p + "lampara", (6.5, mid, H - 0.27), (1.2, 3.0, 0.05), LUZ, 0.0)
    floor_grate(p, 4.5, mid, 0.6, 0.6)
    ceiling_vent(p, 7.5, 1.5, 0.6)


def almacen():
    p = "almacen_"
    mid = SEG * 0.5
    outer_wall(p, 1, 0.0, SEG)
    solido(p, (W - 0.5, mid, 1.2), (1.0, 9.0, 2.4))      # estanterias
    solido(p, (5.5, mid - 2.5, 1.2), (1.2, 1.2, 2.4))    # contenedores apilados
    solido(p, (5.5, mid + 2.5, 0.6), (1.2, 1.2, 1.2))
    caja = mat("caja", (0.45, 0.42, 0.30), rough=0.7)
    for z in (0.15, 0.95, 1.75, 2.35):
        box(p + "estante", (W - 0.5, mid, z), (1.0, 9.0, 0.06), OSCURO, 0.01)
    for y in (mid - 4.5, mid, mid + 4.5):
        box(p + "poste", (W - 0.5, y, 1.2), (1.0, 0.08, 2.4), OSCURO, 0.01)
    import random
    rnd = random.Random(3)
    for z in (0.18, 0.98, 1.78):
        y = mid - 4.2
        while y < mid + 4.0:
            s = rnd.uniform(0.45, 0.7)
            box(p + "caja", (W - 0.5, y + s * 0.5, z + s * 0.5 * 0.9), (0.8, s, s * 0.9), caja, 0.03)
            y += s + rnd.uniform(0.05, 0.3)
    for (y, n) in ((mid - 2.5, 2), (mid + 2.5, 1)):
        for k in range(n):
            box(p + "contenedor", (5.5, y, 0.6 + k * 1.2), (1.2, 1.2, 1.2), CASCO if k == 0 else caja, 0.05)
    for i in range(6):
        box(p + "aviso", (5.5, mid - 2.5 + 3.2 + (i - 2.5) * 0.4, PLATE + 0.006), (1.6, 0.15, 0.01), AVISO, 0.0)
    box(p + "lampara", (6.0, mid, H - 0.27), (1.0, 1.0, 0.05), LUZ, 0.0)
    floor_grate(p, 7.6, 10.9, 1.2, 0.6)
    ceiling_vent(p, 4.0, 1.5, 0.8)


def tramo(p, dividers, airlock):
    shell(p, 0.0, SEG, walls=(-1,) if airlock else ())
    mid = SEG * 0.5
    for sx in (-1, 1):
        wall_along(p, sx * HALL, 0.0, SEG, mid)
        if dividers:
            box(p + "tabique", (sx * (HALL + W) * 0.5, 0.0, H * 0.5), (W - HALL, T, H), PANEL, 0.04)
            solido(p, (sx * (HALL + W) * 0.5, 0.0, H * 0.5), (W - HALL, T, H))
    # Las paredes del pasillo: ventilas altas, cajas de conexiones y tuberias de mantenimiento.
    for sx in (-1, 1):
        face = sx * (HALL - T * 0.5 - 0.005)
        for y in (3.0, 9.0):
            louvers(p, basis(face, y, 2.3, -sx, 0), 1.2, 0.45)
        tech_panel(p, basis(face, 1.3 if sx > 0 else 10.7, 1.3, -sx, 0), int(sx + 3))
        pipe_riser(p, basis(face, 10.9 if sx > 0 else 1.1, 0.0, -sx, 0), int(sx + 5))
        # Cuando la nave se hunde: las cajas de conexiones hacen cortocircuito y por las ventilas sale fuego.
        explosion(p, "cortocircuito", (face - sx * 0.15, 1.3 if sx > 0 else 10.7, 1.3), hacia(-sx, 0))
        explosion(p, "fuego", (face - sx * 0.05, 9.0 if sx > 0 else 3.0, 2.3), hacia(-sx, 0))
    corridor(p, mid, {1: [1.3, 10.9], -1: [10.7, 1.1]})
    extinguisher(p, basis(FACE - 0.005, mid + GAP * 0.5 + 0.6, 1.45, -1, 0))
    for y in (3.0, 9.0):
        floor_grate(p, 0.0, y, 1.6, 0.7)
    box(p + "lampara", (0, mid, H - 0.255), (0.5, 4.0, 0.04), LUZ, 0.0)
    for y in (0.6, SEG - 0.6):
        box(p + "aviso_suelo", (0, y, PLATE + 0.006), (2 * (FACE - 0.24) - 0.04, 0.12, 0.01), AVISO, 0.0)
    if airlock:
        x = -W
        marca(p, "esclusa", (x + 0.6, mid, 0.0))  # por donde se baja a la estacion
        box(p + "compuerta", (x + 0.12, mid, 1.4), (0.08, 2.4, 2.6), ESCLUSA, 0.0)
        box(p + "acento_esclusa", (x + 0.25, mid, 3.08), (0.32, 3.0, 0.08), ACENTO, 0.0)
        for i in range(-2, 3):
            box(p + "aviso", (x + 2.5, mid + i * 0.9, PLATE + 0.006), (2.0, 0.3, 0.01), AVISO, 0.0)
        box(p + "lampara", (x + 3.0, mid, H - 0.27), (1.0, 1.0, 0.05), mat("luz_esclusa", (0.6, 0.85, 1.0), emit=8.0), 0.0)
        # El marco de la compuerta: una pieza, con las esquinas de arriba redondeadas.
        tira(p + "marco_esclusa", [(-1.45, 0.0), (-1.45, 2.85), (1.45, 2.85), (1.45, 0.0)], 0.3, 0.1, 0.4, lambda u, v, d: (x + d, mid + u, v), OSCURO, r=0.6, bevel=0.06)


# --- Ingenieria -----------------------------------------------------------------

def ingenieria():
    p = "ingenieria_"
    shell(p, 0.0, ENGINE, holes=(1.0, 15.0))
    box(p + "popa", (0, ENGINE + T * 0.5, H * 0.5), (2 * W, T, H), CASCO, 0.0)
    solido(p, (0, ENGINE + T * 0.5, H * 0.5), (2 * W, T, H))
    wall_across(p, 0.0, -W, W, 0.0)
    core = ENGINE * 0.55
    # Lo que estorba: el generador con su zocalo y su remate, los conductos de los costados y la zona
    # de descanso (mesa, maquinas de juegos y de bebidas). La consola apunta la suya.
    solido(p, (0, core, H * 0.5), (2.6, 2.6, H))
    solido(p, (0, core, 0.5), (4.4, 4.4, 1.0))
    solido(p, (0, core, H - 0.5), (4.4, 4.4, 1.0))
    for sx in (-1, 1):
        solido(p, (sx * (W - 1.0), core, H * 0.5), (1.6, 6.0, H))
    solido(p, (-5.0, 4.0, 0.45), (2.4, 1.6, 0.9))
    solido(p, (-5.4, 14.4, 0.95), (2.0, 0.8, 1.9))
    solido(p, (5.5, 14.6, 1.0), (1.1, 0.75, 2.0))
    marca(p, "puesto_2_Ingeniería", (5.0, core - 5.6, 0.0))
    # El generador: un bloque de maquinaria (ocupa lo mismo que el plano: 2,6 m de lado y zocalo y
    # remate de 4,4 m), con rejillas de ventilacion en tres caras y el panel de control en la cuarta.
    cobre = mat("cobre", (0.72, 0.45, 0.25), rough=0.35, metal=0.9)
    box(p + "generador", (0, core, H * 0.5), (2.6, 2.6, H), CASCO, 0.05)
    box(p + "zocalo_generador", (0, core, 0.5), (4.4, 4.4, 1.0), PANEL, 0.06)
    box(p + "remate_generador", (0, core, H - 0.5), (4.4, 4.4, 1.0), PANEL, 0.06)
    for k in range(22):  # franjas de aviso en el canto del zocalo
        for side in (-1, 1):
            box(p + "aviso", (-2.1 + k * 0.2, core + side * 2.201, 0.9), (0.1, 0.004, 0.12), AVISO, 0.0)
            box(p + "aviso", (side * 2.201, core - 2.1 + k * 0.2, 0.9), (0.004, 0.1, 0.12), AVISO, 0.0)
    for fx, fy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        M = basis(fx * 1.3, core + fy * 1.3, 1.5, fx, fy)
        if fy == -1:  # mirando a la entrada: el panel de control
            framed(p, M @ __import__("mathutils").Matrix.Translation((-0.4, 0.002, 0.1)), 0.8, 0.45, 12)
            for r in range(4):
                for c in range(4):
                    lcyl(M, p + "disyuntor", (0.35 + c * 0.09, 0.015, -0.1 + r * 0.09), 0.02, 0.03, NEGRO if (r + c) % 5 else PILOTOS[2], axis="Y", seg=8)
        else:
            louvers(p, M, 1.8, 0.9)
        for u in (-1.0, 1.0):  # costillas verticales
            lbox(M, p + "costilla", (u * 1.1, 0.04, 0.0), (0.12, 0.08, 1.0), CARCASA, 0.01)
    for sx in (-1, 1):
        for sy in (-1, 1):  # tuberias del remate al techo
            cyl(p + "tubo_generador", (sx * 1.6, core + sy * 1.6, H - 0.5), 0.16, 1.0, cobre, seg=14, bevel=0.0)
            cyl(p + "brida", (sx * 1.6, core + sy * 1.6, H - 0.95), 0.21, 0.06, CARCASA, seg=14, bevel=0.0)
    # Rejillas en el suelo alrededor del generador.
    for sx in (-1, 1):
        floor_grate(p, sx * 3.0, core, 0.8, 2.6)
    floor_grate(p, 0.0, 2.0, 1.4, 0.6)
    # Tuberias de mantenimiento a lo largo de los dos costados, con bridas y valvulas.
    for sx in (-1, 1):
        cyl(p + "tubo_mantenimiento", (sx * (W - 0.35), ENGINE * 0.5, 2.75), 0.09, ENGINE - 0.8, cobre, axis="Y", seg=14, bevel=0.0)
        cyl(p + "tubo_mantenimiento", (sx * (W - 0.3), ENGINE * 0.5, 2.98), 0.06, ENGINE - 0.8, METAL, axis="Y", seg=12, bevel=0.0)
        for y in range(1, int(ENGINE), 2):
            cyl(p + "brida", (sx * (W - 0.35), float(y), 2.75), 0.13, 0.06, CARCASA, axis="Y", seg=14, bevel=0.0)
        for y in (6.0, 12.0):
            cyl(p + "eje_valvula", (sx * (W - 0.5), y, 2.75), 0.015, 0.3, METAL, axis="X", seg=8, bevel=0.0)
            cyl(p + "valvula", (sx * (W - 0.62), y, 2.75), 0.14, 0.03, VALVULA, axis="X", seg=18, bevel=0.0)
        ceiling_vent(p, sx * 5.0, 13.0, 0.8)
        ceiling_vent(p, sx * 5.0, 3.0, 0.8)
    # La zona de la tripulacion: mesa de planificacion, dos maquinas de juegos y una de bebidas.
    planning_table(p, -5.0, 4.0, 3)
    arcade(p, -6.0, 14.4, 0, -1, mat("arcade_azul", (0.10, 0.16, 0.40), rough=0.4), 1)
    arcade(p, -4.8, 14.4, 0, -1, mat("arcade_naranja", (0.55, 0.22, 0.06), rough=0.4), 2)
    vending(p, 5.5, 14.6, 0, -1)
    # Conductos de plasma a los costados: haces de tubos con abrazaderas.
    for sx in (-1, 1):
        for k in range(3):
            cyl(p + "tubo", (sx * (W - 0.5 - k * 0.45), core, H * 0.5), 0.2, H, mat("cobre", (0.72, 0.45, 0.25), rough=0.35, metal=0.9), seg=16, bevel=0.0)
        for z in (0.8, 2.0, 3.2):
            box(p + "abrazadera", (sx * (W - 0.95), core, z), (1.6, 0.6, 0.15), OSCURO, 0.03)
        box(p + "armario", (sx * (W - 0.5), core - 5.0, 1.2), (1.0, 2.4, 2.4), PANEL, 0.05)
        solido(p, (sx * (W - 0.5), core - 5.0, 1.2), (1.0, 2.4, 2.4))
        framed(p, basis(sx * (W - 1.0), core - 5.0, 1.5, -sx, 0), 1.4, 0.7, 7 + sx)
    console(p, 5.0, core - 4.2, 1.6, facing=-1, seed=3)
    # Cuando la nave se hunde: el panel del generador arde y las valvulas sueltan vapor.
    explosion(p, "fuego", (0.0, core - 1.45, 1.6), hacia(0, -1))
    for sx in (-1, 1):
        for y in (6.0, 12.0):
            explosion(p, "vapor", (sx * (W - 0.62), y, 2.75), hacia(-sx, 0))
    for y in (2.5, ENGINE - 2.5):
        box(p + "lampara", (0, y, H - 0.27), (3.0, 0.5, 0.05), LUZ, 0.0)


puente()
tramo("tramo_", dividers=True, airlock=False)
tramo("esclusa_", dividers=False, airlock=True)
ingenieria()
camarote()
comedor()
enfermeria()
almacen()


def write_cpp(path):
    """Las cajas y las marcas, en los ejes de la cubierta (x, y arriba, z hacia popa), para OnFoot.cpp."""
    def num(v):
        s = "%.3f" % v
        s = s.rstrip("0")
        if s.endswith("."):
            s += "0"
        if s in ("-0.0",):
            s = "0.0"
        return s + "f"
    out = ["// SPDX-License-Identifier: AGPL-3.0-only",
           "// Copyright (C) 2026 Chircoric",
           "// InteriorModulos.cpp - GENERADO por assets/modelos/interior/construir_interior.py: no se edita a mano.",
           "// Las cajas de choque y los sitios con nombre de cada modulo del interior (estilo %s)." % ESTILO,
           "#include \"game/InteriorModulos.h\"",
           "",
           "#include <array>",
           "",
           "namespace game {",
           "",
           "namespace {",
           ""]
    kinds = sorted(set(SOLIDS) | set(MARKS))
    for k in kinds:
        solids = SOLIDS.get(k, [])
        out.append("const std::array<ModuleSolid, %d> k_%s_solids{{" % (len(solids), k))
        for (x0, y0, z0, x1, y1, z1) in solids:
            out.append("    {%s, %s, %s, %s, %s, %s}," % tuple(num(v) for v in (x0, z0, y0, x1, z1, y1)))
        out.append("}};")
        marks = MARKS.get(k, [])
        out.append("const std::array<ModuleMark, %d> k_%s_marks{{" % (len(marks), k))
        for (name, x, y, z, yaw, w, h) in marks:
            out.append("    {\"%s\", %s, %s, %s, %s, %s, %s}," % (name, num(x), num(z), num(y), num(yaw), num(w), num(h)))
        out.append("}};")
        out.append("")
    out.append("const std::array<ModuleLayout, %d> kLayouts{{" % len(kinds))
    for k in kinds:
        out.append("    {\"%s\", \"%s\", k_%s_solids, k_%s_marks}," % (ESTILO, k, k, k))
    out.append("}};")
    out += ["", "}  // namespace", "",
            "const ModuleLayout* FindModuleLayout(std::string_view style, std::string_view kind) {",
            "    for (const ModuleLayout& m : kLayouts)",
            "        if (m.style == style && m.kind == kind) return &m;",
            "    return nullptr;",
            "}", "", "}  // namespace game", ""]
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(out))
    print("tablas", path, sum(len(v) for v in SOLIDS.values()), "cajas", sum(len(v) for v in MARKS.values()), "marcas")


def show_solids():
    """En el .blend, las cajas de choque se ven en alambre (coleccion «choques»): no se exportan."""
    col = bpy.data.collections.new("choques")
    scene.collection.children.link(col)
    for k, boxes in SOLIDS.items():
        for i, (x0, y0, z0, x1, y1, z1) in enumerate(boxes):
            me = bpy.data.meshes.new("choque")
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0)
            for v in bm.verts:
                v.co.x = (x0 + x1) * 0.5 + v.co.x * (x1 - x0)
                v.co.y = (y0 + y1) * 0.5 + v.co.y * (y1 - y0)
                v.co.z = (z0 + z1) * 0.5 + v.co.z * (z1 - z0)
            bm.to_mesh(me)
            bm.free()
            ob = bpy.data.objects.new("choque_%s_%d" % (k, i), me)
            ob.display_type = "WIRE"
            ob.hide_render = True
            col.objects.link(ob)


# --- Horneado -------------------------------------------------------------------
#
# Lo que un modelo hecho de piezas no tiene y uno real si: cantos redondeados a escala de milimetros,
# rincones que la luz alcanza peor y la pintura gastada en las aristas. En lugar de mas geometria, se
# hornea en una imagen por modulo (interior_horneado_<modulo>.png, junto al glTF), con una UV propia
# que no se repite (la unica UV del modulo; el juego proyecta aparte la de las texturas de material):
#   R, G  relieve en espacio tangente (X, Y; la Z se deduce), de un bisel de 8 mm en cada arista;
#   B     oclusion ambiental (1 = nada tapa);
#   A     arista viva: 1 en los cantos que sobresalen, donde se gasta la pintura; 0 en lo plano y en
#         los rincones.
# Solo los modulos de HORNEAR; los demas siguen sin imagen.
HORNEAR = {}  # en pausa: el horneado de prueba quedo detenido


def escribir_png(ruta, rgba):
    """PNG RGBA de 8 bits, sin pasar por la gestion de color de Blender (que tocaria el alfa).
    rgba: numpy (alto, ancho, 4) en 0..1, la fila 0 abajo como en Blender."""
    import numpy as np
    import struct
    import zlib
    alto, ancho = rgba.shape[:2]
    datos = np.clip(np.rint(rgba[::-1] * 255.0), 0, 255).astype(np.uint8)
    # Filtro «arriba» en todas las filas: la oclusion cambia despacio y se comprime mucho mejor.
    filas = datos.reshape(alto, ancho * 4).astype(np.int16)
    arriba = np.vstack([np.zeros((1, ancho * 4), np.int16), filas[:-1]])
    filtrado = ((filas - arriba) % 256).astype(np.uint8)
    crudo = np.hstack([np.full((alto, 1), 2, np.uint8), filtrado]).tobytes()

    def trozo(tipo, contenido):
        return struct.pack(">I", len(contenido)) + tipo + contenido + struct.pack(">I", zlib.crc32(tipo + contenido) & 0xFFFFFFFF)
    with open(ruta, "wb") as fh:
        fh.write(b"\x89PNG\r\n\x1a\n")
        fh.write(trozo(b"IHDR", struct.pack(">IIBBBBB", ancho, alto, 8, 6, 0, 0, 0)))
        fh.write(trozo(b"IDAT", zlib.compress(crudo, 9)))
        fh.write(trozo(b"IEND", b""))


def oculta(ob, n_mundo, c):
    """Caras que nunca se ven desde dentro: la cara de fuera del casco, la de debajo del suelo, la de
    encima del techo y las tapas que tocan el modulo de al lado. No gastan sitio en la imagen."""
    if c.z < -0.01 and n_mundo.z < -0.5:
        return True
    if c.z > H + 0.01 and n_mundo.z > 0.5:
        return True
    if abs(c.x) > W + 0.01 and n_mundo.x * math.copysign(1.0, c.x) > 0.5:
        return True
    return (c.y < 0.005 and n_mundo.y < -0.5) or (c.y > SEG - 0.005 and n_mundo.y > 0.5)


MUESTRAS_AO = 128
USAR_CPU = False


def dispositivo():
    """Cycles en la tarjeta (HIP en la RX 6600) y, si no hay o se pide --cpu, en el procesador."""
    scene.cycles.device = "CPU"
    if USAR_CPU:
        return
    try:
        pref = bpy.context.preferences.addons["cycles"].preferences
        pref.compute_device_type = "HIP"
        getattr(pref, "refresh_devices", getattr(pref, "get_devices", lambda: None))()
        hay = False
        for d in pref.devices:
            d.use = d.type == "HIP"
            hay = hay or d.use
        if hay:
            scene.cycles.device = "GPU"
    except Exception as e:  # sin Cycles o sin HIP: el procesador
        print("  sin GPU para Cycles (%s): se hornea en el procesador" % e)
    print("  Cycles en", scene.cycles.device)


def detallar(bm, ob):
    """La capa de detalle de la malla alta, sobre las caras grandes y planas de una pieza (planchas de
    mampara, losas del suelo, chaflanes): un borde de 2 cm que se queda y el campo de dentro hundido
    4 mm, con el canto biselado. Es el estampado de una plancha de verdad; ninguna cara de la baja lo
    tiene, y de ella sale el relieve del mapa."""
    grandes = []
    for f in bm.faces:
        if len(f.verts) != 4 or not 0.12 < f.calc_area() < 5.0:
            continue
        if oculta(ob, (ob.matrix_world.to_3x3() @ f.normal).normalized(), ob.matrix_world @ f.calc_center_median()):
            continue
        lados = sorted(e.calc_length() for e in f.edges)
        if lados[0] < 0.25 or lados[-1] > 5 * lados[0]:
            continue
        # Plana: las cuatro esquinas en el plano de la cara (las de los biseles no lo son).
        if max(abs((v.co - f.verts[0].co).dot(f.normal)) for v in f.verts) > 1e-4:
            continue
        grandes.append(f)
    if not grandes:
        return 0
    hundir = [(f, f.normal.copy()) for f in grandes]
    bmesh.ops.inset_individual(bm, faces=grandes, thickness=0.02, use_even_offset=True)
    cantos = set()
    for f, n in hundir:
        for v in f.verts:
            v.co -= n * 0.004
        cantos.update(f.edges)
    bmesh.ops.bevel(bm, geom=list(cantos), offset=0.003, segments=2, affect="EDGES")
    return len(grandes)


def alta_de(o):
    """La pieza o con su capa de detalle: un objeto aparte que no se exporta."""
    bm = bmesh.new()
    bm.from_mesh(o.data)
    detallar(bm, o)
    # Liso salvo en los quiebros de mas de 35 grados: las caras grandes planas y los cantos redondos.
    for f in bm.faces:
        f.smooth = True
    for e in bm.edges:
        e.smooth = len(e.link_faces) != 2 or e.calc_face_angle(0.0) < 0.61
    me = bpy.data.meshes.new("alto_" + o.name)
    bm.to_mesh(me)
    bm.free()
    for m in o.data.materials:
        me.materials.append(m)
    ob = bpy.data.objects.new("alto_" + o.name, me)
    ob.matrix_world = o.matrix_world
    scene.collection.objects.link(ob)
    return ob


def hornear(modulo, size, ruta):
    import numpy as np
    import time
    t0 = time.time()
    p = modulo + "_"

    def brilla(ob):
        for m in ob.data.materials:
            if m and m.use_nodes:
                bsdf = next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
                if bsdf and bsdf.inputs["Emission Strength"].default_value > 0:
                    return True
        return False
    piezas = [o for o in scene.objects if o.type == "MESH" and o.name.startswith(p)]
    objetivos = [o for o in piezas if "lampara" not in o.name and not brilla(o)]
    # Lo de los otros modulos (todos empiezan en Y = 0) no debe tapar nada.
    apagados = [o for o in scene.objects if o.type == "MESH" and not o.name.startswith(p) and not o.hide_render]
    for o in apagados:
        o.hide_render = True

    # Los modificadores se aplican aqui (el exportador lo haria igual): la UV debe ser la de la malla final.
    for o in objetivos:
        if o.data.users > 1:
            o.data = o.data.copy()
    bpy.ops.object.select_all(action="DESELECT")
    for o in objetivos:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objetivos[0]
    bpy.ops.object.convert(target="MESH")
    for o in objetivos:
        uv = o.data.uv_layers.new(name="horneado")
        o.data.uv_layers.active = uv
        uv.active_render = True

    # UV de todo el modulo en una sola imagen: islas por angulo, con la misma densidad en todas.
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.context.tool_settings.mesh_select_mode = (False, False, True)
    vistas = 0
    for o in objetivos:
        bm = bmesh.from_edit_mesh(o.data)
        giro = o.matrix_world.to_3x3()
        for f in bm.faces:
            f.select_set(False)
        for f in bm.faces:
            ver = not oculta(o, (giro @ f.normal).normalized(), o.matrix_world @ f.calc_center_median())
            f.select_set(ver)
            vistas += ver
        bmesh.update_edit_mesh(o.data)
    bpy.ops.uv.smart_project(angle_limit=math.radians(60.0), margin_method="FRACTION", island_margin=0.0015,
                             area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    print("  %s: %d piezas, %d caras vistas, UV en %.0f s" % (modulo, len(objetivos), vistas, time.time() - t0))

    # La malla alta: la baja misma (con sus cantos finos) mas una capa de detalle que no se exporta, y la
    # baja unida en un solo objeto con la UV de arriba (Blender solo hornea de varias altas a UNA baja).
    altas = [alta_de(o) for o in objetivos]
    for o in objetivos:
        o.hide_render = True
    copias = []
    for o in objetivos:
        c = o.copy()
        c.data = o.data.copy()
        c.name = "bajo_" + o.name
        c.hide_render = False
        scene.collection.objects.link(c)
        copias.append(c)
    bpy.ops.object.select_all(action="DESELECT")
    for c in copias:
        c.select_set(True)
    bpy.context.view_layer.objects.active = copias[0]
    bpy.ops.object.join()
    bajo = bpy.context.view_layer.objects.active
    tris = lambda ob: sum(len(f.vertices) - 2 for f in ob.data.polygons)
    print("  %s: alta %d triangulos, baja %d" % (modulo, sum(tris(a) for a in altas), tris(bajo)))

    scene.render.engine = "CYCLES"
    dispositivo()
    scene.render.bake.target = "IMAGE_TEXTURES"
    if scene.world is None:
        scene.world = bpy.data.worlds.new("mundo")
    scene.world.light_settings.distance = 0.6  # la oclusion mira hasta 60 cm alrededor

    # Cada material de las piezas apunta (nodo activo) a la imagen que toca hornear.
    materiales = {m for o in objetivos + altas + [bajo] for m in o.data.materials if m}
    nodos = {}
    for m in materiales:
        tree = m.node_tree
        img = tree.nodes.new("ShaderNodeTexImage")
        tree.nodes.active = img
        nodos[m] = img

    def pasada(tipo, muestras, preparar=None):
        imagen = bpy.data.images.new("horneado_" + tipo, size, size, alpha=False, float_buffer=True)
        imagen.colorspace_settings.name = "Non-Color"
        for m, img in nodos.items():
            img.image = imagen
        deshacer = [preparar(m) for m in materiales] if preparar else []
        scene.cycles.samples = muestras
        t = time.time()
        bpy.ops.object.select_all(action="DESELECT")
        for a in altas:
            a.select_set(True)
        bajo.select_set(True)
        bpy.context.view_layer.objects.active = bajo
        bpy.ops.object.bake(type=tipo, normal_space="TANGENT", margin=8, margin_type="EXTEND", use_clear=True,
                            use_selected_to_active=True, cage_extrusion=0.03, max_ray_distance=0.0, uv_layer="horneado")
        for d in deshacer:
            d()
        datos = np.empty(size * size * 4, np.float32)
        imagen.pixels.foreach_get(datos)
        bpy.data.images.remove(imagen)
        print("  %s %s: %.0f s" % (modulo, tipo, time.time() - t))
        return datos.reshape(size, size, 4)

    def bisel(radio):
        def preparar(m):
            tree = m.node_tree
            bsdf = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
            nodo = tree.nodes.new("ShaderNodeBevel")
            nodo.samples = 8
            nodo.inputs["Radius"].default_value = radio
            enlace = tree.links.new(nodo.outputs["Normal"], bsdf.inputs["Normal"])
            return lambda: (tree.links.remove(enlace), tree.nodes.remove(nodo))
        return preparar

    def arista(m):
        # Lo que el bisel tuerce la normal, solo donde la pieza sobresale (pointiness > 0,5).
        tree = m.node_tree
        salida = next(n for n in tree.nodes if n.type == "OUTPUT_MATERIAL")
        antes = salida.inputs["Surface"].links[0].from_socket if salida.inputs["Surface"].links else None
        nuevos = []

        def nodo(tipo, **kw):
            n = tree.nodes.new(tipo)
            for k, v in kw.items():
                setattr(n, k, v)
            nuevos.append(n)
            return n
        bev = nodo("ShaderNodeBevel", samples=8)
        bev.inputs["Radius"].default_value = 0.02
        geo = nodo("ShaderNodeNewGeometry")
        dot = nodo("ShaderNodeVectorMath", operation="DOT_PRODUCT")
        tree.links.new(bev.outputs["Normal"], dot.inputs[0])
        tree.links.new(geo.outputs["Normal"], dot.inputs[1])
        doblez = nodo("ShaderNodeMath", operation="MULTIPLY_ADD")  # (1 - dot) * 4
        tree.links.new(dot.outputs["Value"], doblez.inputs[0])
        doblez.inputs[1].default_value = -4.0
        doblez.inputs[2].default_value = 4.0
        convexo = nodo("ShaderNodeMapRange", clamp=True)
        tree.links.new(geo.outputs["Pointiness"], convexo.inputs["Value"])
        convexo.inputs["From Min"].default_value = 0.5
        convexo.inputs["From Max"].default_value = 0.53
        mezcla = nodo("ShaderNodeMath", operation="MULTIPLY", use_clamp=True)
        tree.links.new(doblez.outputs["Value"], mezcla.inputs[0])
        tree.links.new(convexo.outputs["Result"], mezcla.inputs[1])
        luz = nodo("ShaderNodeEmission")
        tree.links.new(mezcla.outputs["Value"], luz.inputs["Color"])
        tree.links.new(luz.outputs["Emission"], salida.inputs["Surface"])

        def deshacer():
            for n in nuevos:
                tree.nodes.remove(n)
            if antes is not None:
                tree.links.new(antes, salida.inputs["Surface"])
        return deshacer

    # Normal y oclusion salen de la geometria alta tal cual; los cantos, de lo que el bisel fino de la
    # alta tuerce la normal (donde la pieza sobresale: pointiness) y de lo que la oclusion no tapa.
    normal = pasada("NORMAL", 16)
    oclusion = pasada("AO", MUESTRAS_AO)
    cantos = pasada("EMIT", 16, arista)
    for m, img in nodos.items():
        m.node_tree.nodes.remove(img)
    escribir_png(ruta, np.dstack([normal[..., 0], normal[..., 1], oclusion[..., 0], cantos[..., 0]]))
    for ob in altas + [bajo]:
        malla = ob.data
        bpy.data.objects.remove(ob)
        bpy.data.meshes.remove(malla)
    for o in objetivos:
        o.hide_render = False
    for o in apagados:
        o.hide_render = False
    print("horneado", ruta, "%.0f s" % (time.time() - t0))


# Los nombres repetidos llevan .001: el juego solo mira el prefijo y si dicen «lampara».
print("objetos:", len(scene.objects))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
# Opciones (despues del destino y del .blend): --cpu, --horno modulo=lado[,modulo=lado] (cambia HORNEAR sin
# tocar el guion), --sin-tablas (no escribe InteriorModulos.cpp: para probar el horneado en otra carpeta).
USAR_CPU = "--cpu" in argv
SIN_TABLAS = "--sin-tablas" in argv
if "--horno" in argv:
    HORNEAR = {k: int(v) for k, v in (par.split("=") for par in argv[argv.index("--horno") + 1].split(",") if par)}
argv = [a for i, a in enumerate(argv) if not a.startswith("--") and not (i > 0 and argv[i - 1] == "--horno")]
if argv:
    import os
    for modulo, size in HORNEAR.items():
        hornear(modulo, size, os.path.join(os.path.dirname(os.path.abspath(argv[0])), "interior_horneado_%s.png" % modulo))
    bpy.ops.export_scene.gltf(filepath=argv[0], export_format="GLTF_SEPARATE", export_apply=True, export_yup=True)
    print("exportado", argv[0])
    here = os.path.dirname(os.path.abspath(__file__))
    if not SIN_TABLAS:
        write_cpp(os.path.normpath(os.path.join(here, "..", "..", "..", "game", "src", "InteriorModulos.cpp")))
    if len(argv) > 1:
        show_solids()
        bpy.ops.wm.save_as_mainfile(filepath=argv[1])