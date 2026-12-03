# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Apartamento tipo de la zona residencial (estilo acolchado v2). Uno por jugador.

Se ejecuta dentro de Blender con pasillo_prototipo.blend abierto. Crea la coleccion `apartamento`, en x = 70, y sus
cajas de choque `choque_apto_*` en `choques`. Volver a ejecutarlo rehace las dos cosas.

Planta (metros, locales; el pasillo queda en y < 0, el suelo en z = 0, el techo en ALTO):
- interior de 6 x 9 m: x de -3 a 3, y de 0 a 9;
- salon y cocina, y de 0 a 4,94: entrada en el muro del pasillo (x de -2,7 a -1,5), cocina en la pared de babor
  (x = -3), sofa mirando a la ventana-pantalla de estribor (x = 3), pantalla mural junto a la entrada;
- tabique en y = 5 con dos vanos redondeados: al bano (babor) y al dormitorio (estribor);
- dormitorio, x de -0,24 a 3: cama doble con cabecero acolchado contra el fondo, mesillas, armario empotrado;
- bano, x de -3 a -0,36: ducha de capsula de cristal, lavabo con espejo, inodoro suspendido.

Todo apoya en el suelo o se atornilla a una pared; las piezas se tocan sin cruzarse. Los cojines de pared se cortan
alrededor de los vanos y de los muebles empotrados, y 11 cm antes de cada rincon, para no chocar con los de la otra
pared. La cornisa de luz calida corre por el techo de cada estancia, encima de los cojines.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

LIB = bpy.path.abspath("//pasillo_lib.py")
exec(compile(open(LIB, encoding="utf-8").read(), LIB, "exec"))

ORIGEN = Vector((70.0, 0.0, 0.0))
ALTO = 2.70            # techo
Z_COJIN = (0.14, 2.46) # cojines de pared, entre el zocalo y la cornisa
Z_CORNISA = 2.47
R_VANO = 0.35          # radio de las esquinas de arriba de los vanos
T = Matrix.Translation
X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))


def preparar():
    col = bpy.data.collections.get("apartamento")
    if col:
        for o in list(col.objects):
            bpy.data.objects.remove(o)
    else:
        col = bpy.data.collections.new("apartamento")
        bpy.context.scene.collection.children.link(col)
    for o in list(bpy.data.collections["choques"].objects):
        if o.name.startswith("choque_apto"):
            bpy.data.objects.remove(o)
    for me in list(bpy.data.meshes):
        if me.name.startswith("apto_") and me.users == 0:
            bpy.data.meshes.remove(me)
    return col


COL = preparar()


def mat(nombre, color, rough=0.5, metal=0.0, emit=None, fuerza=0.0, alfa=1.0):
    m = bpy.data.materials.get(nombre)
    if m:
        return m
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emit:
        b.inputs["Emission Color"].default_value = (*emit, 1)
        b.inputs["Emission Strength"].default_value = fuerza
    if alfa < 1:
        b.inputs["Alpha"].default_value = alfa
        try:
            m.surface_render_method = "BLENDED"
        except Exception:
            pass
    return m


def ventana_espacio():
    """Lo que muestra la ventana-pantalla sin gif: negro con estrellas y un velo de la Nebulosa Naranja."""
    m = bpy.data.materials.get("ventana_espacio")
    if m:
        return m
    m = bpy.data.materials.new("ventana_espacio")
    m.use_nodes = True
    nt = m.node_tree
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (0.005, 0.005, 0.008, 1)
    b.inputs["Roughness"].default_value = 0.05
    tc = nt.nodes.new("ShaderNodeTexCoord")
    est = nt.nodes.new("ShaderNodeTexNoise")
    est.inputs["Scale"].default_value = 260.0
    est.inputs["Detail"].default_value = 0.0
    rampa = nt.nodes.new("ShaderNodeValToRGB")
    rampa.color_ramp.elements[0].position = 0.80
    rampa.color_ramp.elements[1].position = 0.83
    neb = nt.nodes.new("ShaderNodeTexNoise")
    neb.inputs["Scale"].default_value = 1.6
    neb.inputs["Detail"].default_value = 6.0
    rn = nt.nodes.new("ShaderNodeValToRGB")
    rn.color_ramp.elements[0].position = 0.45
    rn.color_ramp.elements[0].color = (0, 0, 0, 1)
    rn.color_ramp.elements[1].color = (0.9, 0.32, 0.08, 1)
    suma = nt.nodes.new("ShaderNodeMix")
    suma.data_type = "RGBA"
    suma.blend_type = "ADD"
    suma.inputs["Factor"].default_value = 1.0
    nt.links.new(tc.outputs["UV"], est.inputs["Vector"])
    nt.links.new(tc.outputs["UV"], neb.inputs["Vector"])
    nt.links.new(est.outputs["Fac"], rampa.inputs["Fac"])
    nt.links.new(neb.outputs["Fac"], rn.inputs["Fac"])
    nt.links.new(rn.outputs["Color"], suma.inputs["A"])
    nt.links.new(rampa.outputs["Color"], suma.inputs["B"])
    nt.links.new(suma.outputs["Result"], b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = 1.5
    return m


MT = {
    "cojin": bpy.data.materials["cojin_carne"],
    "vivo": bpy.data.materials["vivo_cuero"],
    "estructura": bpy.data.materials["estructura_calida"],
    "goma": bpy.data.materials["goma_calida"],
    "luz": bpy.data.materials["luz_calida"],
    "metal": bpy.data.materials["metal_calido"],
    "pantalla": bpy.data.materials["pantalla_consola"],
    "piloto": bpy.data.materials["piloto_estado"],
    "lector": bpy.data.materials["lector_cristal"],
    "lector_luz": bpy.data.materials["lector_luz"],
    "cristal": bpy.data.materials["cristal_puerta"],
    "aviso": bpy.data.materials["aviso_calido"],
    "suelo": mat("suelo_apto", (0.42, 0.29, 0.21), 0.55),
    "alfombra": mat("alfombra_apto", (0.62, 0.36, 0.27), 0.95),
    "tela": mat("tela_sofa", (0.72, 0.45, 0.36), 0.9),
    "mueble": mat("mueble_crema", (0.82, 0.72, 0.6), 0.45),
    "encimera": mat("encimera_piedra", (0.88, 0.84, 0.78), 0.25),
    "ceramica": mat("ceramica_apto", (0.92, 0.88, 0.83), 0.2),
    "sabana": mat("sabana_apto", (0.93, 0.9, 0.84), 0.85),
    "manta": mat("manta_apto", (0.66, 0.4, 0.3), 0.9),
    "espejo": mat("espejo_apto", (0.9, 0.9, 0.9), 0.02, 1.0),
    "vitro": mat("vitro_apto", (0.02, 0.02, 0.02), 0.08),
    "ventana": ventana_espacio(),
}


def pieza(nombre, bm, mats, bisel=0.0, seg=3, suave=True):
    o = objeto("apto_" + nombre, bm, mats if isinstance(mats, (list, tuple)) else [mats], COL, bisel=bisel, segmentos=seg, suave=suave)
    o.matrix_world = T(ORIGEN)
    return o


def choque(nombre, lo, hi):
    bm = bmesh.new()
    caja(bm, lo, hi)
    me = bpy.data.meshes.new("choque_apto_" + nombre)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new("choque_apto_" + nombre, me)
    bpy.data.collections["choques"].objects.link(o)
    o.matrix_world = T(ORIGEN)
    m = bpy.data.materials.get("choque")
    if m:
        me.materials.append(m)
    o.display_type = "WIRE"
    o.hide_render = True


# ============================================================================================ geometria comun
def arco(c, r, g0, g1, n=8):
    return [(c[0] + r * math.cos(math.radians(g0 + (g1 - g0) * k / n)), c[1] + r * math.sin(math.radians(g0 + (g1 - g0) * k / n))) for k in range(n + 1)]


def rect_redondo(a0, a1, b0, b1, r, n=6):
    pts = []
    for (ca, cb, g0) in ((a1 - r, b0 + r, -90), (a1 - r, b1 - r, 0), (a0 + r, b1 - r, 90), (a0 + r, b0 + r, 180)):
        pts += arco((ca, cb), r, g0, g0 + 90, n)
    return pts


def limpia(pts, cerrado=True):
    out = []
    for p in pts:
        if not out or (Vector(p) - Vector(out[-1])).length > 1e-5:
            out.append(p)
    if cerrado and len(out) > 2 and (Vector(out[0]) - Vector(out[-1])).length < 1e-5:
        out.pop()
    return out


def prisma(bm, pts, f, t0, t1, mi=0):
    """Poligono 2D (a, b) sin agujeros barrido en t: f(a, b, t) -> punto 3D."""
    pts = limpia(pts)
    A = [bm.verts.new(f(a, b, t0)) for a, b in pts]
    B = [bm.verts.new(f(a, b, t1)) for a, b in pts]
    n = len(pts)
    caras = [bm.faces.new(list(reversed(A))), bm.faces.new(B)]
    for i in range(n):
        j = (i + 1) % n
        caras.append(bm.faces.new((A[i], A[j], B[j], B[i])))
    for c in caras:
        c.material_index = mi
    return caras


def disco(bm, c, r, z0, z1, seg=40, mi=0):
    pts = [(c[0] + r * math.cos(2 * math.pi * k / seg), c[1] + r * math.sin(2 * math.pi * k / seg)) for k in range(seg)]
    return prisma(bm, pts, lambda a, b, t: (a, b, t), z0, z1, mi)


def cojin_plano(bm, O, U, N, s0, s1, z0, z1, grosor=0.20, borde=0.06, puff=0.25, hueco=0.012, nu=10, nv=12, mi=0):
    """Cojin sobre una pared plana (O en la pared a z = 0, U a lo largo, N hacia la estancia): cantos redondos que bajan
    a la pared, como un colchon, y la cara de delante abombada. Devuelve el contorno para el vivo."""
    O, U, N = Vector(O), Vector(U), Vector(N)
    ancho, alto = s1 - s0, z1 - z0
    ss = [s0 + hueco + (ancho - 2 * hueco) * i / nu for i in range(nu + 1)]
    zs = [z0 + hueco + (alto - 2 * hueco) * j / nv for j in range(nv + 1)]
    fr, bk = {}, {}
    for i, s in enumerate(ss):
        du = min(i, nu - i) / nu * ancho
        for j, z in enumerate(zs):
            dv = min(j, nv - j) / nv * alto
            e = math.sin(min(1.0, min(du, dv) / borde) * math.pi / 2)
            d = max(0.004, grosor * e) + puff * grosor * math.sin(math.pi * i / nu) * math.sin(math.pi * j / nv) * e
            base = O + U * s + Z * z
            fr[i, j] = bm.verts.new(base + N * d)
            bk[i, j] = bm.verts.new(base)
    caras = []
    for i in range(nu):
        for j in range(nv):
            caras.append(bm.faces.new((fr[i, j], fr[i + 1, j], fr[i + 1, j + 1], fr[i, j + 1])))
            caras.append(bm.faces.new((bk[i, j], bk[i, j + 1], bk[i + 1, j + 1], bk[i + 1, j])))
    bo = [(i, 0) for i in range(nu)] + [(nu, j) for j in range(nv)] + [(i, nv) for i in range(nu, 0, -1)] + [(0, j) for j in range(nv, 0, -1)]
    for k in range(len(bo)):
        a_, b_ = bo[k], bo[(k + 1) % len(bo)]
        caras.append(bm.faces.new((fr[a_], bk[a_], bk[b_], fr[b_])))
    for c in caras:
        c.material_index = mi
        c.smooth = True
    ins = 2
    anillo_ij = [(i, ins) for i in range(ins, nu - ins + 1)] + [(nu - ins, j) for j in range(ins + 1, nv - ins + 1)] + \
                [(i, nv - ins) for i in range(nu - ins - 1, ins - 1, -1)] + [(ins, j) for j in range(nv - ins - 1, ins, -1)]
    return [fr[k].co.copy() for k in anillo_ij]


def intervalos(L, excl, margen=0.11, z0=0.0):
    """Tramos libres de [margen, L - margen] quitando los excluidos. Un excluido (a, b, z) solo quita las filas que
    empiezan por debajo de z (el cabecero deja la fila de arriba)."""
    libres = [(margen, L - margen)]
    for e in excl:
        a, b = e[0], e[1]
        if len(e) > 2 and z0 >= e[2] - 1e-6:
            continue
        nuevo = []
        for c, d in libres:
            if b <= c or a >= d:
                nuevo.append((c, d))
            else:
                if a > c:
                    nuevo.append((c, a))
                if b < d:
                    nuevo.append((b, d))
        libres = nuevo
    return [(c, d) for c, d in libres if d - c > 0.15]


# ============================================================================================ muros
# (nombre, A, B, grosor, vanos [(s0, s1, alto)])
MUROS = [
    ("muro_pasillo", (-3.2, -0.1), (3.2, -0.1), 0.2, [(0.5, 1.7, 2.15)]),
    ("muro_fondo", (-3.2, 9.1), (3.2, 9.1), 0.2, []),
    ("muro_babor", (-3.1, 0.0), (-3.1, 9.0), 0.2, []),
    ("muro_estribor", (3.1, 0.0), (3.1, 9.0), 0.2, []),
    ("tabique_y5", (-3.0, 5.0), (3.0, 5.0), 0.12, [(1.2, 2.1, 2.1), (3.2, 4.1, 2.1)]),
    ("tabique_bano", (-0.3, 5.06), (-0.3, 9.0), 0.12, []),
]


def mapa_muro(A, B):
    A, B = Vector((*A, 0)), Vector((*B, 0))
    U = (B - A).normalized()
    Nw = Vector((-U.y, U.x, 0))
    return A, U, Nw, (B - A).length


def contorno_muro(L, vanos):
    pts = [(0.0, 0.0)]
    for s0, s1, h in sorted(vanos):
        pts += [(s0, 0.0)] + arco((s0 + R_VANO, h - R_VANO), R_VANO, 180, 90) + arco((s1 - R_VANO, h - R_VANO), R_VANO, 90, 0) + [(s1, 0.0)]
    pts += [(L, 0.0), (L, ALTO), (0.0, ALTO)]
    return pts


def muros():
    bm = bmesh.new()
    bmarco, bpie = bmesh.new(), bmesh.new()
    for nombre, A2, B2, g, vanos in MUROS:
        A, U, Nw, L = mapa_muro(A2, B2)
        prisma(bm, contorno_muro(L, vanos), lambda s, z, t: A + U * s + Nw * t + Z * z, -g / 2, g / 2)
        # caja de choque por trozo de muro, y dintel encima de cada vano
        cortes = [0.0] + [v for s0, s1, h in sorted(vanos) for v in (s0, s1)] + [L]
        for k in range(0, len(cortes), 2):
            a, b = cortes[k], cortes[k + 1]
            p, q = A + U * a - Nw * g / 2, A + U * b + Nw * g / 2
            choque("%s_%d" % (nombre, k // 2), (min(p.x, q.x), min(p.y, q.y), 0), (max(p.x, q.x), max(p.y, q.y), ALTO))
        for i, (s0, s1, h) in enumerate(vanos):
            p, q = A + U * s0 - Nw * g / 2, A + U * s1 + Nw * g / 2
            choque("%s_dintel%d" % (nombre, i), (min(p.x, q.x), min(p.y, q.y), h), (max(p.x, q.x), max(p.y, q.y), ALTO))
            # marco acolchado en las dos caras: un tubo de 5 cm por el canto del vano, sobre zapatas de acero
            rt = 0.05
            for sg in (-1, 1):
                camino = [(s0, rt + 0.01)] + arco((s0 + R_VANO, h - R_VANO), R_VANO, 180, 90, 10) + arco((s1 - R_VANO, h - R_VANO), R_VANO, 90, 0, 10) + [(s1, rt + 0.01)]
                pts = [A + U * s + Nw * (sg * (g / 2 + rt)) + Z * z for s, z in limpia(camino, False)]
                tubo_camino(bmarco, pts, rt, cerrado=False, seg=14, pasadas=0)
                for s in (s0, s1):
                    c = A + U * s + Nw * (sg * (g / 2 + rt))
                    caja(bpie, (c.x - 0.06, c.y - 0.06, 0.0), (c.x + 0.06, c.y + 0.06, rt + 0.01))
    o = pieza("muros", bm, MT["estructura"], bisel=0.015, seg=2)
    pieza("vanos_marco", bmarco, MT["vivo"])
    pieza("vanos_zapatas", bpie, MT["metal"], bisel=0.012, seg=2)
    # suelo y techo: losas que pasan bajo y sobre los muros
    bs = bmesh.new()
    caja(bs, (-3.2, -0.2, -0.12), (3.2, 9.2, 0.0))
    pieza("suelo", bs, MT["suelo"], bisel=0.01, seg=2)
    bt = bmesh.new()
    caja(bt, (-3.2, -0.2, ALTO), (3.2, 9.2, ALTO + 0.12))
    pieza("techo", bt, MT["mueble"], bisel=0.01, seg=2)
    choque("suelo", (-3.2, -0.2, -0.12), (3.2, 9.2, 0.0))
    choque("techo", (-3.2, -0.2, ALTO), (3.2, 9.2, ALTO + 0.12))


# ============================================================================================ cojines y cornisa
# (O, U, N, largo, excluidos en s, acolchado o azulejo)
CARAS = [
    ((-3, 0), X, Y, 6.0, [(0.18, 1.62), (3.45, 5.55)], "cojin"),       # salon, muro del pasillo: entrada y pantalla mural
    ((3, 0), Y, -X, 4.94, [(0.98, 4.42)], "cojin"),                    # salon, estribor: ventana-pantalla
    ((-3, 0), Y, X, 4.94, [(1.05, 4.75)], "cojin"),                    # salon, babor: cocina
    ((-3, 4.94), X, -Y, 6.0, [(1.08, 2.22), (3.08, 4.22)], "cojin"),   # salon, tabique: vanos
    ((-0.24, 9), X, -Y, 3.24, [(0.72, 2.56, 1.3)], "cojin"),           # dormitorio, fondo: cabecero (solo la fila de abajo)
    ((3, 5.06), Y, -X, 3.94, [(0.0, 1.46)], "cojin"),                  # dormitorio, estribor: armario
    ((-0.24, 5.06), Y, X, 3.94, [], "cojin"),                          # dormitorio, tabique del bano
    ((-0.24, 5.06), X, Y, 3.24, [(0.32, 1.46), (2.62, 3.3)], "cojin"),  # dormitorio, tabique y5: vano y armario
    ((-3, 9), X, -Y, 2.64, [], "azulejo"),                             # bano
    ((-3, 5.06), Y, X, 3.94, [], "azulejo"),
    ((-0.36, 5.06), Y, -X, 3.94, [], "azulejo"),
    ((-3, 5.06), X, Y, 2.64, [(1.08, 2.22)], "azulejo"),
]


def cojines():
    bc, bv, ba, bz = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    for O2, U, N, L, excl, tipo in CARAS:
        O = Vector((*O2, 0))
        for a, b in intervalos(L, excl):
            # zocalo acolchado del tramo, de canto redondo
            p, q = O + U * a, O + U * b + N * 0.06
            caja(bz, (min(p.x, q.x), min(p.y, q.y), 0.0), (max(p.x, q.x), max(p.y, q.y), Z_COJIN[0] - 0.004))
        for z0, z1 in ((Z_COJIN[0], 1.30), (1.30, Z_COJIN[1])):
            for a, b in intervalos(L, excl, z0=z0):
                n = max(1, round((b - a) / 0.9))
                w = (b - a) / n
                for k in range(n):
                    if tipo == "cojin":
                        viv = cojin_plano(bc, O, U, N, a + w * k, a + w * (k + 1), z0, z1)
                        tubo_camino(bv, viv, 0.008, cerrado=True, seg=8)
                    else:
                        cojin_plano(ba, O, U, N, a + w * k, a + w * (k + 1), z0, z1, grosor=0.02, borde=0.02, puff=0.0, hueco=0.004, nu=4, nv=4)
    pieza("cojines", bc, MT["cojin"])
    pieza("cojines_vivos", bv, MT["vivo"])
    pieza("azulejos", ba, MT["ceramica"])
    pieza("zocalos", bz, MT["vivo"], bisel=0.04, seg=4)


def anillo_rect(bm, x0, x1, y0, y1, perfil, mi=0):
    """Perfil (d, z) barrido por dentro del rectangulo de una estancia, con ingletes en los rincones."""
    perfil = limpia(perfil)
    rings = []
    for d, z in perfil:
        rings.append([bm.verts.new(p) for p in ((x0 + d, y0 + d, z), (x1 - d, y0 + d, z), (x1 - d, y1 - d, z), (x0 + d, y1 - d, z))])
    n = len(rings)
    for i in range(n):
        r0, r1 = rings[i], rings[(i + 1) % n]
        for k in range(4):
            f = bm.faces.new((r0[k], r0[(k + 1) % 4], r1[(k + 1) % 4], r1[k]))
            f.material_index = mi


ESTANCIAS = {"salon": (-3, 3, 0, 4.94), "dormitorio": (-0.24, 3, 5.06, 9), "bano": (-3, -0.36, 5.06, 9)}


def cornisa():
    bc, bl = bmesh.new(), bmesh.new()
    perfil = [(0.0, Z_CORNISA)] + arco((0.16, Z_CORNISA + 0.04), 0.04, -90, 0, 5) + arco((0.16, Z_CORNISA + 0.07), 0.04, 0, 90, 5) + [(0.0, Z_CORNISA + 0.11)]
    luz = [(0.05, Z_CORNISA + 0.11), (0.05, Z_CORNISA + 0.12), (0.15, Z_CORNISA + 0.12), (0.15, Z_CORNISA + 0.11)]
    for x0, x1, y0, y1 in ESTANCIAS.values():
        anillo_rect(bc, x0, x1, y0, y1, list(reversed(perfil)))
        anillo_rect(bl, x0, x1, y0, y1, list(reversed(luz)))
    pieza("cornisa", bc, MT["mueble"], bisel=0.01, seg=2)
    pieza("cornisa_luz", bl, MT["luz"], suave=False)
    for nombre, (x0, x1, y0, y1) in ESTANCIAS.items():
        l = bpy.data.lights.new("apto_luz_" + nombre, "AREA")
        l.energy = 120 if nombre != "salon" else 220
        l.color = (1.0, 0.8, 0.6)
        l.shape = "RECTANGLE"
        l.size, l.size_y = (x1 - x0) * 0.6, (y1 - y0) * 0.6
        o = bpy.data.objects.new("apto_luz_" + nombre, l)
        COL.objects.link(o)
        o.matrix_world = T(ORIGEN) @ T(((x0 + x1) / 2, (y0 + y1) / 2, ALTO - 0.02))


# ============================================================================================ entrada
def entrada():
    """Puerta corredera de una hoja en el muro del pasillo (x de -2,7 a -1,5), con junta, lector de manos y piloto."""
    s0, s1, h = -2.7, -1.5, 2.15
    hoja = [(-2.68, 0.012), (-1.52, 0.012)] + \
        arco((-1.52 - (R_VANO - 0.02), h - R_VANO), R_VANO - 0.02, 0, 90) + arco((-2.68 + (R_VANO - 0.02), h - R_VANO), R_VANO - 0.02, 90, 180)
    bh = bmesh.new()
    prisma(bh, hoja, lambda x, z, t: (x, t, z), -0.13, -0.07)
    o = pieza("puerta_hoja", bh, MT["mueble"], bisel=0.02, seg=3)
    # junta de goma en la rendija entre hoja y vano
    camino = [(-2.69, 0.012)] + arco((s0 + R_VANO, h - R_VANO), R_VANO - 0.01, 180, 90, 10) + arco((s1 - R_VANO, h - R_VANO), R_VANO - 0.01, 90, 0, 10) + [(-1.51, 0.012)]
    bj = bmesh.new()
    tubo_camino(bj, [Vector((x, -0.1, z)) for x, z in limpia(camino, False)], 0.012, cerrado=False, seg=8, pasadas=0)
    pieza("puerta_junta", bj, MT["goma"])
    # un cojin en cada cara de la hoja, con su vivo
    bc, bv = bmesh.new(), bmesh.new()
    for O, U, N in (((0, -0.07, 0), X, Y), ((0, -0.13, 0), X, -Y)):
        viv = cojin_plano(bc, O, U, N, -2.55, -1.65, 0.45, 1.85, grosor=0.035, borde=0.03)
        tubo_camino(bv, viv, 0.006, cerrado=True, seg=8)
    pieza("puerta_cojines", bc, MT["cojin"])
    pieza("puerta_cojines_vivos", bv, MT["vivo"])
    choque("puerta_hoja", (-2.7, -0.13, 0), (-1.5, -0.07, h))
    # lector de manos en el lado del pasillo (cara y = -0.2), a la derecha de la puerta
    bl, bg, bm_luz = bmesh.new(), bmesh.new(), bmesh.new()
    caja(bl, (-1.36, -0.235, 1.02), (-1.16, -0.2, 1.32))
    caja(bg, (-1.33, -0.24, 1.05), (-1.19, -0.235, 1.29))
    mano = [Vector((-1.26 + 0.035 * math.cos(a), -0.242, 1.15 + 0.05 * math.sin(a))) for a in [2 * math.pi * k / 16 for k in range(16)]]
    tubo_camino(bm_luz, mano, 0.003, cerrado=True, seg=6)
    for zz in (1.06, 1.31):
        perno(bl, (-1.34, -0.235, zz), (0, -1, 0), r=0.008, h=0.004)
        perno(bl, (-1.18, -0.235, zz), (0, -1, 0), r=0.008, h=0.004)
    pieza("lector", bl, MT["estructura"], bisel=0.012, seg=3)
    pieza("lector_cristal", bg, MT["lector"], bisel=0.003, seg=1)
    pieza("lector_mano", bm_luz, MT["lector_luz"])
    # piloto de estado encima del lector, en su bisel
    bb, bp = bmesh.new(), bmesh.new()
    caja(bb, (-1.30, -0.225, 1.36), (-1.22, -0.2, 1.42))
    caja(bp, (-1.285, -0.235, 1.37), (-1.235, -0.225, 1.41))
    pieza("estado_bisel", bb, MT["estructura"], bisel=0.01, seg=2)
    p = pieza("estado_piloto", bp, MT["piloto"], bisel=0.004, seg=2)
    p["estado"] = 0
    p.id_properties_ui("estado").update(min=0, max=2, description="0 abierta, 1 cerrada a mano (mecanica), 2 cerrada por el sistema (digital)")
    l = bpy.data.lights.new("apto_estado_luz", "POINT")
    l.energy = 0.5
    l.color = (0.3, 1.0, 0.4)
    l.shadow_soft_size = 0.02
    lo = bpy.data.objects.new("apto_estado_luz", l)
    COL.objects.link(lo)
    lo.matrix_world = T(ORIGEN) @ T((-1.26, -0.27, 1.39))


# ============================================================================================ pantallas
def uv_plano(o, eje_u, eje_v):
    me = o.data
    uv = me.uv_layers.new(name="pantalla")
    us = [v.co.dot(eje_u) for v in me.vertices]
    vs = [v.co.dot(eje_v) for v in me.vertices]
    u0, u1, v0, v1 = min(us), max(us), min(vs), max(vs)
    for poly in me.polygons:
        for li in poly.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            uv.data[li].uv = ((co.dot(eje_u) - u0) / max(1e-6, u1 - u0), (co.dot(eje_v) - v0) / max(1e-6, v1 - v0))


def marcar_pantalla(o, ident):
    o["pantalla_id"] = ident
    o["pantalla_gif"] = ""
    o["pantalla_anima"] = True
    o.id_properties_ui("pantalla_anima").update(description="Se anima si la opcion grafica de pantallas animadas esta activa")


def pantallas():
    # pantalla mural del salon, en el muro del pasillo (cara y = 0)
    bb, bs = bmesh.new(), bmesh.new()
    prisma(bb, rect_redondo(0.5, 2.5, 1.0, 2.1, 0.08), lambda x, z, t: (x, t, z), 0.0, 0.045)
    prisma(bs, rect_redondo(0.56, 2.44, 1.06, 2.04, 0.05), lambda x, z, t: (x, t, z), 0.045, 0.052)
    pieza("mural_marco", bb, MT["estructura"], bisel=0.012, seg=3)
    o = pieza("mural_pantalla", bs, MT["pantalla"], bisel=0.002, seg=1)
    uv_plano(o, Vector((-1, 0, 0)), Z)
    marcar_pantalla(o, "apto_mural")
    # ventana-pantalla al espacio, en el muro de estribor (cara x = 3), con marco acolchado
    bb, bs, bt = bmesh.new(), bmesh.new(), bmesh.new()
    prisma(bb, rect_redondo(1.05, 4.35, 0.65, 2.25, 0.25), lambda y, z, t: (t, y, z), 3.0, 2.95)
    prisma(bs, rect_redondo(1.13, 4.27, 0.73, 2.17, 0.2), lambda y, z, t: (t, y, z), 2.95, 2.942)
    pts = [Vector((2.95 - 0.045, y, z)) for y, z in rect_redondo(1.07, 4.33, 0.67, 2.23, 0.24, 8)]
    tubo_camino(bt, pts, 0.045, cerrado=True, seg=14, pasadas=1)
    pieza("ventana_marco", bb, MT["estructura"], bisel=0.012, seg=3)
    o = pieza("ventana_pantalla", bs, MT["ventana"], bisel=0.002, seg=1)
    uv_plano(o, Vector((0, -1, 0)), Z)
    marcar_pantalla(o, "apto_ventana")
    pieza("ventana_marco_acolchado", bt, MT["vivo"])


# ============================================================================================ salon
def salon():
    # alfombra redondeada
    ba = bmesh.new()
    prisma(ba, rect_redondo(0.15, 2.8, 1.0, 4.0, 0.35), lambda x, y, t: (x, y, t), 0.0, 0.01)
    pieza("alfombra", ba, MT["alfombra"], bisel=0.004, seg=2)
    z0 = 0.01
    # sofa de tres plazas mirando a la ventana (+x)
    bz, bc, bb, bw = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    caja(bz, (0.45, 1.4, z0), (1.15, 3.6, z0 + 0.08))                       # zocalo hundido
    caja(bb, (0.35, 1.5, z0 + 0.08), (1.25, 3.5, z0 + 0.36))                # casco del asiento
    caja(bb, (0.35, 1.5, z0 + 0.36), (0.47, 3.5, z0 + 0.82))                # respaldo
    for ya, yb in ((1.3, 1.5), (3.5, 3.7)):
        caja(bw, (0.35, ya, z0 + 0.08), (1.25, yb, z0 + 0.66))               # brazos
    for k in range(3):
        ya, yb = 1.5 + 2.0 * k / 3 + 0.005, 1.5 + 2.0 * (k + 1) / 3 - 0.005
        caja(bc, (0.63, ya, z0 + 0.36), (1.23, yb, z0 + 0.52))                # asientos
        caja(bc, (0.47, ya, z0 + 0.36), (0.63, yb, z0 + 0.90))                # cojines del respaldo
    pieza("sofa_zocalo", bz, MT["goma"], bisel=0.02, seg=2)
    pieza("sofa_casco", bb, MT["tela"], bisel=0.05, seg=4)
    pieza("sofa_brazos", bw, MT["tela"], bisel=0.09, seg=5)
    pieza("sofa_cojines", bc, MT["tela"], bisel=0.06, seg=5)
    choque("sofa", (0.35, 1.3, 0), (1.25, 3.7, 0.9))
    # mesa baja redonda: pie de disco, columna y tablero
    c = (2.05, 2.5)
    bm_ = bmesh.new()
    disco(bm_, c, 0.28, z0, z0 + 0.04)
    tubo(bm_, (c[0], c[1], z0 + 0.04), (c[0], c[1], 0.39), 0.06, seg=24)
    pieza("mesa_pie", bm_, MT["metal"], bisel=0.012, seg=3)
    bt = bmesh.new()
    disco(bt, c, 0.45, 0.39, 0.44, seg=56)
    pieza("mesa_tablero", bt, MT["mueble"], bisel=0.02, seg=4)
    choque("mesa", (c[0] - 0.45, c[1] - 0.45, 0), (c[0] + 0.45, c[1] + 0.45, 0.44))


# ============================================================================================ cocina
def cocina():
    """En la pared de babor (x = -3), de y = 1,1 a 4,0, y una columna de despensa hasta 4,7."""
    x0, xf = -3.0, -2.40          # casco: de la pared al frente
    y0, y1 = 1.1, 4.0
    fy0, fy1 = 1.58, 2.22          # hueco del fregadero
    bz, bcas, bfr, bas = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    caja(bz, (x0, y0, 0), (xf - 0.06, y1, 0.1))
    caja(bcas, (x0, y0, 0.1), (xf, fy0, 0.86))
    caja(bcas, (x0, fy1, 0.1), (xf, y1, 0.86))
    caja(bcas, (x0, fy0, 0.1), (xf, fy1, 0.68))                 # bajo el fregadero
    caja(bcas, (x0, fy0, 0.68), (-2.88, fy1, 0.86))             # trasera
    caja(bcas, (-2.48, fy0, 0.68), (xf, fy1, 0.86))             # frente
    k = y0
    while k < y1 - 0.01:
        kb = min(y1, k + 0.6)
        caja(bfr, (xf, k + 0.004, 0.11), (xf + 0.02, kb - 0.004, 0.85))
        tubo(bas, (xf + 0.05, k + 0.1, 0.78), (xf + 0.05, kb - 0.1, 0.78), 0.009, seg=10)
        for yy in (k + 0.1, kb - 0.1):
            tubo(bas, (xf + 0.02, yy, 0.78), (xf + 0.05, yy, 0.78), 0.007, seg=8)
        k = kb
    pieza("cocina_zocalo", bz, MT["goma"], bisel=0.01, seg=1)
    pieza("cocina_casco", bcas, MT["mueble"], bisel=0.008, seg=2)
    pieza("cocina_frentes", bfr, MT["mueble"], bisel=0.012, seg=3)
    pieza("cocina_asas", bas, MT["metal"])
    # encimera redondeada en cuatro trozos alrededor del fregadero
    be = bmesh.new()
    xe = -2.34
    caja(be, (x0, y0, 0.86), (xe, fy0, 0.9))
    caja(be, (x0, fy1, 0.86), (xe, y1, 0.9))
    caja(be, (x0, fy0, 0.86), (-2.88, fy1, 0.9))
    caja(be, (-2.48, fy0, 0.86), (xe, fy1, 0.9))
    pieza("encimera", be, MT["encimera"], bisel=0.018, seg=4)
    # fregadero: cubeta abierta con reborde sobre la encimera, y grifo
    bf = bmesh.new()
    caja(bf, (-2.875, fy0 + 0.005, 0.69), (-2.485, fy1 - 0.005, 0.9))
    top = [f for f in bf.faces if f.normal.z > 0.5 or min(v.co.z for v in f.verts) > 0.89]
    bmesh.ops.delete(bf, geom=top, context="FACES")
    o = pieza("fregadero", bf, MT["metal"], bisel=0.03, seg=4)
    o.modifiers.new("grosor", "SOLIDIFY").thickness = 0.012
    o.modifiers.move(len(o.modifiers) - 1, 0)
    bg = bmesh.new()
    disco(bg, (-2.94, (fy0 + fy1) / 2), 0.03, 0.906, 0.93, seg=20)
    gr = [Vector((-2.94, (fy0 + fy1) / 2, 0.93)), Vector((-2.94, (fy0 + fy1) / 2, 1.22)), Vector((-2.78, (fy0 + fy1) / 2, 1.22)), Vector((-2.70, (fy0 + fy1) / 2, 1.10))]
    tubo_camino(bg, gr, 0.014, cerrado=False, seg=12, pasadas=3)
    pieza("grifo", bg, MT["metal"])
    # reborde: un marco sobre la encimera que tapa la junta con la cubeta
    bmr = bmesh.new()
    ext = rect_redondo(-2.9, -2.46, fy0 - 0.02, fy1 + 0.02, 0.05)
    inn = rect_redondo(-2.875, -2.485, fy0 + 0.005, fy1 - 0.005, 0.03)
    A = [bmr.verts.new((x, y, 0.9)) for x, y in ext]
    B = [bmr.verts.new((x, y, 0.906)) for x, y in ext]
    C = [bmr.verts.new((x, y, 0.9)) for x, y in inn]
    D = [bmr.verts.new((x, y, 0.906)) for x, y in inn]
    n = len(ext)
    for i in range(n):
        j = (i + 1) % n
        bmr.faces.new((A[i], A[j], B[j], B[i]))
        bmr.faces.new((D[i], D[j], C[j], C[i]))
        bmr.faces.new((B[i], B[j], D[j], D[i]))
        bmr.faces.new((C[i], C[j], A[j], A[i]))
    pieza("fregadero_reborde", bmr, MT["metal"])
    # placa de induccion con cuatro aros que brillan poco
    bv, bvl = bmesh.new(), bmesh.new()
    prisma(bv, rect_redondo(-2.9, -2.42, 2.75, 3.45, 0.04), lambda x, y, t: (x, y, t), 0.9, 0.906)
    for cx, cy in ((-2.78, 2.92), (-2.78, 3.28), (-2.55, 2.92), (-2.55, 3.28)):
        anillo(bvl, (cx, cy, 0.9075), (0, 0, 1), 0.075, 0.085, 0.003, seg=32)
    pieza("placa", bv, MT["vitro"], bisel=0.003, seg=1)
    pieza("placa_aros", bvl, MT["lector_luz"], suave=False)
    # salpicadero de azulejo entre encimera y armarios altos
    ba = bmesh.new()
    for a, b in ((y0, 2.05), (2.05, 3.0), (3.0, y1)):
        cojin_plano(ba, (x0, 0, 0), Y, X, a, b, 0.9, 1.5, grosor=0.012, borde=0.01, puff=0.0, hueco=0.003, nu=3, nv=3)
    pieza("salpicadero", ba, MT["ceramica"])
    # armarios altos con tira de luz debajo, atornillados a la pared
    bu, buf, bl = bmesh.new(), bmesh.new(), bmesh.new()
    caja(bu, (x0, y0, 1.5), (-2.66, y1, 2.3))
    k = y0
    while k < y1 - 0.01:
        kb = min(y1, k + 0.6)
        caja(buf, (-2.66, k + 0.004, 1.505), (-2.64, kb - 0.004, 2.295))
        k = kb
    caja(bl, (-2.86, y0 + 0.05, 1.49), (-2.72, y1 - 0.05, 1.5))
    pieza("armarios_altos", bu, MT["mueble"], bisel=0.01, seg=2)
    pieza("armarios_altos_frentes", buf, MT["mueble"], bisel=0.012, seg=3)
    pieza("armarios_altos_luz", bl, MT["luz"], suave=False)
    l = bpy.data.lights.new("apto_luz_encimera", "AREA")
    l.energy = 40
    l.color = (1.0, 0.82, 0.6)
    l.shape = "RECTANGLE"
    l.size, l.size_y = 0.14, y1 - y0 - 0.1
    lo = bpy.data.objects.new("apto_luz_encimera", l)
    COL.objects.link(lo)
    lo.matrix_world = T(ORIGEN) @ T((-2.79, (y0 + y1) / 2, 1.485))
    # columna de despensa
    bcol, bcf = bmesh.new(), bmesh.new()
    caja(bcol, (x0, 4.02, 0.1), (xf, 4.7, 2.44))
    caja(bcf, (xf, 4.03, 0.11), (xf + 0.02, 4.69, 2.43))
    tubo(bcf, (xf + 0.05, 4.12, 0.9), (xf + 0.05, 4.12, 1.6), 0.009, seg=10)
    pieza("despensa", bcol, MT["mueble"], bisel=0.01, seg=2)
    pieza("despensa_frente", bcf, MT["mueble"], bisel=0.012, seg=3)
    bz2 = bmesh.new()
    caja(bz2, (x0, 4.02, 0), (xf - 0.06, 4.7, 0.1))
    pieza("despensa_zocalo", bz2, MT["goma"], bisel=0.01, seg=1)
    choque("cocina", (x0, y0, 0), (xe, 4.7, 0.9))
    choque("cocina_altos", (x0, y0, 1.5), (-2.64, 4.7, 2.44))


# ============================================================================================ dormitorio
def dormitorio():
    # cabecero: tablero atornillado al fondo (y = 9) con tres cojines y sus vivos
    bt, bc, bv = bmesh.new(), bmesh.new(), bmesh.new()
    caja(bt, (0.5, 8.92, 0.1), (2.3, 9.0, 1.3))
    for k in range(3):
        viv = cojin_plano(bc, (0, 8.92, 0), X, -Y, 0.52 + 0.6 * k, 0.52 + 0.6 * (k + 1) - 0.04 * (k == 2), 0.36, 1.26, grosor=0.225, borde=0.07, puff=0.3)
        tubo_camino(bv, viv, 0.008, cerrado=True, seg=8)
    pieza("cabecero_tablero", bt, MT["mueble"], bisel=0.02, seg=3)
    pieza("cabecero_cojines", bc, MT["cojin"])
    pieza("cabecero_vivos", bv, MT["vivo"])
    # cama doble (1,6 x 2,0 m): zocalo hundido, bastidor, colchon, manta y almohadas
    bz, bb, bc2, bm_, ba = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    caja(bz, (0.7, 6.9, 0), (2.1, 8.72, 0.08))
    caja(bb, (0.6, 6.8, 0.08), (2.2, 8.80, 0.34))
    caja(bc2, (0.63, 6.83, 0.34), (2.17, 8.77, 0.56))
    caja(bm_, (0.6, 6.78, 0.56), (2.2, 8.0, 0.61))
    caja(ba, (0.76, 8.22, 0.56), (1.36, 8.70, 0.70))
    caja(ba, (1.44, 8.22, 0.56), (2.04, 8.70, 0.70))
    pieza("cama_zocalo", bz, MT["goma"], bisel=0.02, seg=2)
    pieza("cama_bastidor", bb, MT["mueble"], bisel=0.05, seg=4)
    pieza("cama_colchon", bc2, MT["sabana"], bisel=0.08, seg=5)
    pieza("cama_manta", bm_, MT["manta"], bisel=0.025, seg=3)
    pieza("cama_almohadas", ba, MT["sabana"], bisel=0.065, seg=5)
    choque("cama", (0.6, 6.78, 0), (2.2, 9.0, 0.7))
    # mesillas con lamparita
    bn, bl, bp = bmesh.new(), bmesh.new(), bmesh.new()
    for xa, xb in ((0.0, 0.46), (2.34, 2.8)):
        caja(bn, (xa, 8.38, 0.0), (xb, 8.88, 0.5))
        caja(bp, (xa + 0.02, 8.36, 0.3), (xb - 0.02, 8.38, 0.46))
        cx = (xa + xb) / 2
        disco(bl, (cx, 8.63), 0.07, 0.5, 0.52, seg=24)
        tubo(bl, (cx, 8.63, 0.52), (cx, 8.63, 0.66), 0.012, seg=10)
        choque("mesilla_%d" % int(xa * 10), (xa, 8.38, 0), (xb, 8.88, 0.5))
    pieza("mesillas", bn, MT["mueble"], bisel=0.04, seg=4)
    pieza("mesillas_cajon", bp, MT["mueble"], bisel=0.008, seg=2)
    pieza("lamparitas_pie", bl, MT["metal"], bisel=0.005, seg=2)
    bg = bmesh.new()
    for cx in (0.23, 2.57):
        bmesh.ops.create_uvsphere(bg, u_segments=24, v_segments=12, radius=0.08, matrix=T((cx, 8.63, 0.74)))
    pieza("lamparitas_globo", bg, MT["luz"])
    # armario empotrado en estribor (x de 2,4 a 3, y de 5,06 a 6,5)
    bw, bwf, bwa = bmesh.new(), bmesh.new(), bmesh.new()
    caja(bw, (2.42, 5.06, 0.1), (3.0, 6.5, 2.44))
    caja(bwa, (2.46, 5.06, 0), (3.0, 6.5, 0.1))
    for ya, yb in ((5.06, 5.78), (5.78, 6.5)):
        caja(bwf, (2.40, ya + 0.004, 0.11), (2.42, yb - 0.004, 2.43))
        tubo(bwf, (2.37, (ya + yb) / 2 + (0.28 if ya < 5.5 else -0.28), 0.8), (2.37, (ya + yb) / 2 + (0.28 if ya < 5.5 else -0.28), 1.5), 0.01, seg=10)
    pieza("armario", bw, MT["mueble"], bisel=0.01, seg=2)
    pieza("armario_frentes", bwf, MT["mueble"], bisel=0.012, seg=3)
    pieza("armario_zocalo", bwa, MT["goma"], bisel=0.01, seg=1)
    choque("armario", (2.4, 5.06, 0), (3.0, 6.5, 2.44))


# ============================================================================================ bano
def bano():
    pared = 0.02     # los azulejos sobresalen 2 cm
    # ducha de capsula: plato redondo, cristal cilindrico, aro de acero arriba sujeto a las dos paredes y rociador
    c = (-2.45, 8.45)
    bp = bmesh.new()
    disco(bp, c, 0.5, 0.0, 0.06, seg=48)
    pieza("ducha_plato", bp, MT["ceramica"], bisel=0.02, seg=3)
    bc = bmesh.new()
    seg = 48
    abajo = [bc.verts.new((c[0] + 0.47 * math.cos(2 * math.pi * k / seg), c[1] + 0.47 * math.sin(2 * math.pi * k / seg), 0.06)) for k in range(seg)]
    arriba = [bc.verts.new((v.co.x, v.co.y, 2.18)) for v in abajo]
    for k in range(seg):
        j = (k + 1) % seg
        bc.faces.new((abajo[k], abajo[j], arriba[j], arriba[k]))
    o = pieza("ducha_cristal", bc, MT["cristal"])
    o.modifiers.new("grosor", "SOLIDIFY").thickness = 0.01
    o.modifiers.move(len(o.modifiers) - 1, 0)
    ba = bmesh.new()
    anillo(ba, (c[0], c[1], 2.2), (0, 0, 1), 0.455, 0.49, 0.04, seg=48)
    anillo(ba, (c[0], c[1], 0.075), (0, 0, 1), 0.455, 0.49, 0.03, seg=48)
    # junquillos verticales de la puerta de la capsula
    tubo(ba, (c[0] - 0.49 * 0.7071, c[1] - 0.49 * 0.7071, 0.09), (c[0] - 0.49 * 0.7071, c[1] - 0.49 * 0.7071, 2.18), 0.012, seg=10)
    tubo(ba, (c[0] + 0.49, c[1] - 0.0, 0.09), (c[0] + 0.49, c[1], 2.18), 0.012, seg=10)
    # brazos del aro a las dos paredes, con su pletina atornillada al azulejo
    for p0, p1, n in (((c[0], c[1] + 0.49, 2.2), (c[0], 9 - pared, 2.2), (0, -1, 0)), ((c[0] - 0.49, c[1], 2.2), (-3 + pared, c[1], 2.2), (1, 0, 0))):
        tubo(ba, p0, p1, 0.012, seg=10)
        pc = Vector(p1)
        nv = Vector(n)
        tubo(ba, pc, pc + nv * 0.008, 0.035, seg=16)
    tubo(ba, (c[0], c[1], ALTO), (c[0], c[1], 2.28), 0.015, seg=12)
    disco(ba, c, 0.15, 2.26, 2.28, seg=32)
    disco(ba, c, 0.05, ALTO - 0.008, ALTO, seg=20)
    pieza("ducha_acero", ba, MT["metal"], bisel=0.004, seg=2)
    choque("ducha", (c[0] - 0.5, c[1] - 0.5, 0), (c[0] + 0.5, c[1] + 0.5, 2.2))
    # lavabo en babor: tablero volado sobre dos escuadras, seno encima, grifo de pared y espejo retroiluminado
    xw = -3 + pared
    bt, be, bs = bmesh.new(), bmesh.new(), bmesh.new()
    caja(bt, (xw, 5.9, 0.82), (-2.5, 6.8, 0.88))
    for yy in (6.05, 6.65):
        caja(be, (xw, yy - 0.015, 0.62), (xw + 0.02, yy + 0.015, 0.82))
        caja(be, (xw + 0.02, yy - 0.015, 0.80), (-2.62, yy + 0.015, 0.82))
        perno(be, (xw + 0.02, yy, 0.67), (1, 0, 0), r=0.01, h=0.005)
    caja(bs, (-2.88, 6.1, 0.88), (-2.58, 6.6, 1.0))
    pieza("lavabo_tablero", bt, MT["encimera"], bisel=0.02, seg=4)
    pieza("lavabo_escuadras", be, MT["metal"], bisel=0.004, seg=2)
    pieza("lavabo_seno", bs, MT["ceramica"], bisel=0.055, seg=5)
    bg = bmesh.new()
    disco(bg, (0, 0), 0.025, 0, 0.01)
    bmesh.ops.transform(bg, matrix=T((xw, 6.35, 1.12)) @ Matrix.Rotation(math.radians(90), 4, "Y"), verts=bg.verts)
    tubo(bg, (xw + 0.01, 6.35, 1.12), (-2.82, 6.35, 1.12), 0.012, seg=10)
    tubo(bg, (-2.82, 6.35, 1.12), (-2.8, 6.35, 1.09), 0.012, seg=10)
    pieza("lavabo_grifo", bg, MT["metal"])
    bl, bm_ = bmesh.new(), bmesh.new()
    prisma(bl, rect_redondo(5.88, 6.82, 1.18, 2.08, 0.2), lambda y, z, t: (t, y, z), xw, xw + 0.01)
    prisma(bm_, rect_redondo(5.92, 6.78, 1.22, 2.04, 0.17), lambda y, z, t: (t, y, z), xw + 0.01, xw + 0.022)
    pieza("espejo_luz", bl, MT["luz"], bisel=0.003, seg=1)
    pieza("espejo", bm_, MT["espejo"], bisel=0.004, seg=2)
    choque("lavabo", (xw, 5.9, 0.6), (-2.5, 6.8, 1.0))
    # inodoro suspendido en el fondo (y = 9) con placa de descarga
    yw = 9 - pared
    bi, bq = bmesh.new(), bmesh.new()
    caja(bi, (-1.45, 8.42, 0.30), (-1.07, yw, 0.42))
    caja(bq, (-1.44, 8.43, 0.42), (-1.08, yw - 0.06, 0.445))
    pieza("inodoro", bi, MT["ceramica"], bisel=0.11, seg=6)
    pieza("inodoro_tapa", bq, MT["ceramica"], bisel=0.03, seg=4)
    bpz = bmesh.new()
    prisma(bpz, rect_redondo(-1.42, -1.1, 0.98, 1.18, 0.03), lambda x, z, t: (x, t, z), yw, yw - 0.01)
    caja(bpz, (-1.30, yw - 0.016, 1.03), (-1.22, yw - 0.01, 1.13))
    pieza("inodoro_placa", bpz, MT["metal"], bisel=0.003, seg=1)
    choque("inodoro", (-1.45, 8.42, 0.3), (-1.07, yw, 0.45))


def camaras():
    """Camaras de prueba, una por estancia."""
    for nombre, pos, mira in (("apto_camara", (-2.2, 0.4, 1.65), (2.5, 3.5, 0.9)),
                              ("apto_camara_cocina", (2.0, 4.3, 1.6), (-2.8, 1.8, 1.0)),
                              ("apto_camara_dormitorio", (0.1, 5.4, 1.6), (2.0, 8.8, 0.6)),
                              ("apto_camara_bano", (-0.6, 5.3, 1.6), (-2.5, 8.3, 1.0))):
        c = bpy.data.cameras.get(nombre) or bpy.data.cameras.new(nombre)
        c.lens = 16
        o = bpy.data.objects.new(nombre, c)
        COL.objects.link(o)
        o.location = ORIGEN + Vector(pos)
        o.rotation_euler = (Vector(mira) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()


def main():
    camaras()
    muros()
    cojines()
    cornisa()
    entrada()
    pantallas()
    salon()
    cocina()
    dormitorio()
    bano()
    print("apartamento:", len(COL.objects), "objetos")


main()
