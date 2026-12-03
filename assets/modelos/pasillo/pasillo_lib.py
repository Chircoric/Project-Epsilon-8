# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Herramientas para modelar las piezas del pasillo (prototipo de estilo): perfiles redondeados que se barren a lo largo
# de Y, chapas con grosor, tubos, rejillas, materiales de vista previa y la escena (colecciones). Las piezas resultantes
# son mallas normales de Blender: se editan a mano despues sin depender de este archivo.
#
# Ejes: X a lo ancho del pasillo, Y a lo largo (cada modulo de Y = 0 a Y = PASO), Z arriba con el suelo en 0. Metros.
import math

import bpy
import bmesh
from mathutils import Matrix, Vector

PASO = 2.0        # m: largo de un modulo
ANCHO = 1.45      # m: media anchura de la pasarela
ZANJA = 1.85      # m: borde de fuera de la zanja de servicio (bajo rejilla)
FALDA = (2.2, 0.85)   # el faldon inclinado acaba aqui (x, z)
MURO_Z = 2.35     # m: alto de la pared vertical
TECHO = 3.1       # m: el techo
COVE = (0.55, 3.3)    # el canal de luz del techo: media anchura y alto
GROSOR = 0.2      # m: grosor de las chapas


def perfil_interior():
    """La cara de dentro del pasillo, de un lado (x >= 0), de la zanja al centro del techo."""
    return [(ZANJA, -0.22), (ZANJA, 0.0), FALDA, (FALDA[0], MURO_Z), (1.55, TECHO), (COVE[0], TECHO), (COVE[0], COVE[1]), (0.0, COVE[1])]


def redondea(pts, r, n=6):
    """Polilinea 2D con cada esquina cambiada por un arco tangente de radio r (o menos si no cabe)."""
    P = [Vector(p) for p in pts]
    out = [P[0]]
    for i in range(1, len(P) - 1):
        a, b, c = P[i - 1], P[i], P[i + 1]
        u, v = (a - b).normalized(), (c - b).normalized()
        ang = math.acos(max(-1.0, min(1.0, u.dot(v))))
        if ang < 1e-3 or abs(ang - math.pi) < 1e-3:
            out.append(b)
            continue
        t = r / math.tan(ang / 2)
        t = min(t, (a - b).length * 0.45, (c - b).length * 0.45)
        rr = t * math.tan(ang / 2)
        p1, p2 = b + u * t, b + v * t
        bis = (u + v).normalized()
        centro = b + bis * (rr / math.sin(ang / 2))
        a1 = math.atan2(p1.y - centro.y, p1.x - centro.x)
        a2 = math.atan2(p2.y - centro.y, p2.x - centro.x)
        d = (a2 - a1 + math.pi) % (2 * math.pi) - math.pi
        for k in range(n + 1):
            aa = a1 + d * k / n
            out.append(Vector((centro.x + rr * math.cos(aa), centro.y + rr * math.sin(aa))))
    out.append(P[-1])
    clean = [out[0]]
    for q in out[1:]:
        if (q - clean[-1]).length > 1e-4:
            clean.append(q)
    return clean


def desplaza(pts, d):
    """La polilinea abierta desplazada d hacia su izquierda (con ingletes)."""
    P = [Vector(p) for p in pts]
    out = []
    for i in range(len(P)):
        if i == 0:
            t = (P[1] - P[0]).normalized()
        elif i == len(P) - 1:
            t = (P[-1] - P[-2]).normalized()
        else:
            t1, t2 = (P[i] - P[i - 1]).normalized(), (P[i + 1] - P[i]).normalized()
            t = (t1 + t2).normalized()
            d_ = d / max(t.dot(t2), 0.3)
            out.append(P[i] + Vector((-t.y, t.x)) * d_)
            continue
        out.append(P[i] + Vector((-t.y, t.x)) * d)
    return out


def material(nombre, color, rough=0.5, metal=0.0, emit=0.0, ruido=0.0):
    m = bpy.data.materials.get(nombre)
    if m:
        return m
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    nt = m.node_tree
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1.0)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emit:
        b.inputs["Emission Color"].default_value = (*color, 1.0)
        b.inputs["Emission Strength"].default_value = emit
    if ruido:
        # desgaste suave: el ruido sube y baja la rugosidad y oscurece un poco el color (solo vista previa)
        tc = nt.nodes.new("ShaderNodeTexCoord")
        no = nt.nodes.new("ShaderNodeTexNoise")
        no.inputs["Scale"].default_value = 3.0
        no.inputs["Detail"].default_value = 8.0
        nt.links.new(tc.outputs["Object"], no.inputs["Vector"])
        mr = nt.nodes.new("ShaderNodeMapRange")
        mr.inputs["To Min"].default_value = rough - ruido
        mr.inputs["To Max"].default_value = rough + ruido
        nt.links.new(no.outputs["Fac"], mr.inputs["Value"])
        nt.links.new(mr.outputs["Result"], b.inputs["Roughness"])
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.inputs["A"].default_value = (*color, 1.0)
        mix.inputs["B"].default_value = (color[0] * 0.7, color[1] * 0.7, color[2] * 0.72, 1.0)
        nt.links.new(no.outputs["Fac"], mix.inputs["Factor"])
        nt.links.new(mix.outputs["Result"], b.inputs["Base Color"])
    return m


def mats():
    return {
        "casco": material("casco_pasillo", (0.16, 0.17, 0.19), 0.45, 0.6, ruido=0.15),
        "panel": material("panel_pasillo", (0.30, 0.31, 0.33), 0.4, 0.3, ruido=0.12),
        "oscuro": material("oscuro_pasillo", (0.06, 0.065, 0.07), 0.55, 0.4),
        "metal": material("metal_pasillo", (0.55, 0.56, 0.58), 0.28, 1.0, ruido=0.08),
        "goma": material("goma_pasillo", (0.03, 0.03, 0.032), 0.85, 0.0),
        "rejilla": material("rejilla_pasillo", (0.2, 0.2, 0.21), 0.4, 0.9),
        "luz": material("luz_pasillo", (1.0, 0.86, 0.68), emit=6.0),
        "ambar": material("ambar_pasillo", (1.0, 0.45, 0.12), emit=4.0),
        "cian": material("cian_pasillo", (0.3, 0.75, 1.0), emit=4.0),
        "aviso": material("aviso_pasillo", (0.95, 0.62, 0.08), 0.5, 0.2),
        "cobre": material("cobre_pasillo", (0.62, 0.36, 0.22), 0.35, 1.0, ruido=0.1),
    }


def coleccion(nombre, padre=None):
    c = bpy.data.collections.get(nombre)
    if not c:
        c = bpy.data.collections.new(nombre)
        (padre or bpy.context.scene.collection).children.link(c)
    return c


def acabado(ob, bisel=0.02, segmentos=3, suave=True):
    """Bisel en las aristas vivas y normales ponderadas: cantos que cogen la luz y caras planas limpias."""
    if bisel > 0:
        m = ob.modifiers.new("bisel", "BEVEL")
        m.width = bisel
        m.segments = segmentos
        m.limit_method = "ANGLE"
        m.angle_limit = math.radians(30)
        m.harden_normals = False
    w = ob.modifiers.new("normales", "WEIGHTED_NORMAL")
    w.keep_sharp = True
    for p in ob.data.polygons:
        p.use_smooth = suave
    return ob


def objeto(nombre, bm, mat, coll, bisel=0.02, segmentos=3, suave=True):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(nombre, me)
    for m in (mat if isinstance(mat, (list, tuple)) else [mat]):
        me.materials.append(m)
    coll.objects.link(ob)
    return acabado(ob, bisel, segmentos, suave)


def extruir_perfil(bm, perfil, y0, y1, cerrado=True, mi=0):
    """Un perfil 2D (x, z) barrido de y0 a y1. Cerrado: solido con tapas. Abierto: solo la cinta."""
    a = [bm.verts.new((p[0], y0, p[1])) for p in perfil]
    b = [bm.verts.new((p[0], y1, p[1])) for p in perfil]
    n = len(perfil)
    caras = []
    for i in range(n if cerrado else n - 1):
        j = (i + 1) % n
        caras.append(bm.faces.new((a[i], a[j], b[j], b[i])))
    if cerrado:
        caras.append(bm.faces.new(list(reversed(a))))
        caras.append(bm.faces.new(b))
    for f in caras:
        f.material_index = mi
    return caras


def chapa(bm, linea, grosor, y0, y1, mi=0):
    """Una chapa que sigue una polilinea abierta (x, z), con grosor hacia su izquierda, de y0 a y1."""
    otra = desplaza(linea, grosor)
    perfil = [Vector(p) for p in linea] + list(reversed(otra))
    return extruir_perfil(bm, perfil, y0, y1, True, mi)


def caja(bm, lo, hi, mi=0, M=None):
    r = bmesh.ops.create_cube(bm, size=1.0)
    for v in r["verts"]:
        v.co = Vector(((lo[0] + hi[0]) / 2 + v.co.x * (hi[0] - lo[0]), (lo[1] + hi[1]) / 2 + v.co.y * (hi[1] - lo[1]), (lo[2] + hi[2]) / 2 + v.co.z * (hi[2] - lo[2])))
    if M is not None:
        bmesh.ops.transform(bm, matrix=M, verts=r["verts"])
    for f in {f for v in r["verts"] for f in v.link_faces}:
        f.material_index = mi
    return r["verts"]


def tubo(bm, p0, p1, r, seg=20, mi=0):
    p0, p1 = Vector(p0), Vector(p1)
    d = p1 - p0
    res = bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r, radius2=r, depth=d.length)
    R = Vector((0, 0, 1)).rotation_difference(d.normalized()).to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation((p0 + p1) * 0.5) @ R, verts=res["verts"])
    for f in {f for v in res["verts"] for f in v.link_faces}:
        f.material_index = mi
    return res["verts"]


def anillo(bm, centro, eje, r_in, r_out, largo, seg=24, mi=0):
    """Un aro (abrazadera, brida) de seccion rectangular alrededor de un eje."""
    c, e = Vector(centro), Vector(eje).normalized()
    R = Vector((0, 0, 1)).rotation_difference(e).to_matrix()
    vs = []
    rings = []
    for k in range(seg):
        a = 2 * math.pi * k / seg
        d = R @ Vector((math.cos(a), math.sin(a), 0))
        ring = [bm.verts.new(c + d * rr + e * zz) for rr, zz in ((r_in, -largo / 2), (r_out, -largo / 2), (r_out, largo / 2), (r_in, largo / 2))]
        rings.append(ring)
    caras = []
    for k in range(seg):
        a_, b_ = rings[k], rings[(k + 1) % seg]
        for j in range(4):
            caras.append(bm.faces.new((a_[j], a_[(j + 1) % 4], b_[(j + 1) % 4], b_[j])))
    for f in caras:
        f.material_index = mi
    return caras


def perno(bm, at, n, r=0.022, h=0.014, mi=0):
    nv = Vector(n).normalized()
    res = bmesh.ops.create_cone(bm, cap_ends=True, segments=6, radius1=r, radius2=r * 0.75, depth=h)
    R = Vector((0, 0, 1)).rotation_difference(nv).to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation(Vector(at) + nv * (h / 2)) @ R, verts=res["verts"])
    for f in {f for v in res["verts"] for f in v.link_faces}:
        f.material_index = mi


# --- Estilo acolchado (v2): pasillo de seccion casi circular con cojines ------------------------------------------
ELIPSE = (2.25, 1.95, 1.5)   # semiejes en x y z y altura del centro: el techo queda a 3,45 m
TH_PIE = -35.0               # grados: donde empieza la pared curva (encima del zocalo acolchado)


def elipse(th):
    """Punto de la pared (x, z) al angulo th (grados; 0 a media altura, 90 en el techo) y su normal hacia dentro."""
    a, b, c = ELIPSE
    t = math.radians(th)
    p = Vector((a * math.cos(t), c + b * math.sin(t)))
    n = -Vector((math.cos(t) / a, math.sin(t) / b)).normalized()
    return p, n


def cojin_curvo(bm, th0, th1, y0, y1, grosor=0.225, hueco=0.018, nu=12, nv=10, borde=0.06, mi=0, sobre=0.0):
    """Un cojin sobre la pared curva, de th0 a th1 (grados) y de y0 a y1: cara de delante abombada, cantos redondeados
    que bajan hasta la pared (como un colchon) y una pequena separacion (hueco) con los vecinos. sobre: cuanto se separa
    de la pared. Devuelve el contorno de su cara de delante, para ponerle el vivo."""
    import math as _m
    (pa, _), (pb, _) = elipse(th0), elipse(th1)
    # largo aproximado en el arco, para redondear los cantos por igual en las dos direcciones
    arco = sum((elipse(th0 + (th1 - th0) * (k + 1) / 20)[0] - elipse(th0 + (th1 - th0) * k / 20)[0]).length for k in range(20))
    largo = (y1 - y0)
    ths = [th0 + (th1 - th0) * (hueco / arco + (1 - 2 * hueco / arco) * i / nu) for i in range(nu + 1)]
    ys = [y0 + hueco + (largo - 2 * hueco) * j / nv for j in range(nv + 1)]
    front, back = {}, {}
    for i, th in enumerate(ths):
        p, n = elipse(th)
        du = min(i, nu - i) / nu * arco
        for j, y in enumerate(ys):
            dv = min(j, nv - j) / nv * largo
            e = min(1.0, min(du, dv) / borde)
            e = _m.sin(e * _m.pi / 2)                       # canto redondo: sube como un cuarto de circulo
            puff = 0.25 * grosor * _m.sin(_m.pi * i / nu) * _m.sin(_m.pi * j / nv)
            d = sobre + max(0.006, grosor * e) + puff * e
            front[i, j] = bm.verts.new((p.x + n.x * d, y, p.y + n.y * d))
            back[i, j] = bm.verts.new((p.x + n.x * sobre, y, p.y + n.y * sobre))
    caras = []
    for i in range(nu):
        for j in range(nv):
            caras.append(bm.faces.new((front[i, j], front[i + 1, j], front[i + 1, j + 1], front[i, j + 1])))
            caras.append(bm.faces.new((back[i, j], back[i, j + 1], back[i + 1, j + 1], back[i + 1, j])))
    borde_ij = [(i, 0) for i in range(nu)] + [(nu, j) for j in range(nv)] + [(i, nv) for i in range(nu, 0, -1)] + [(0, j) for j in range(nv, 0, -1)]
    for k in range(len(borde_ij)):
        a_, b_ = borde_ij[k], borde_ij[(k + 1) % len(borde_ij)]
        caras.append(bm.faces.new((front[a_], back[a_], back[b_], front[b_])))
    for f in caras:
        f.material_index = mi
        f.smooth = True
    # contorno para el vivo: un poco hacia dentro del borde, a la altura del canto
    vivo = []
    ins = 2
    for (i, j) in [(i, ins) for i in range(ins, nu - ins + 1)] + [(nu - ins, j) for j in range(ins + 1, nv - ins + 1)] + \
                  [(i, nv - ins) for i in range(nu - ins - 1, ins - 1, -1)] + [(ins, j) for j in range(nv - ins - 1, ins, -1)]:
        vivo.append(front[i, j].co.copy())
    return vivo


def suaviza(pts, cerrado=True, pasadas=3):
    """Chaikin: redondea las esquinas de una polilinea sin moverla mucho (cada pasada corta cada esquina a 1/4)."""
    P = [Vector(p) for p in pts]
    for _ in range(pasadas):
        Q = []
        n = len(P)
        rango = range(n) if cerrado else range(n - 1)
        if not cerrado:
            Q.append(P[0])
        for i in rango:
            a, b = P[i], P[(i + 1) % n]
            Q += [a * 0.75 + b * 0.25, a * 0.25 + b * 0.75]
        if not cerrado:
            Q.append(P[-1])
        P = Q
    return P


def tubo_camino(bm, pts, r, cerrado=True, seg=12, mi=0, pasadas=3):
    """Un tubo fino que sigue una polilinea 3D (el vivo de un cojin, un asa): las esquinas se redondean antes y cada aro
    se orienta arrastrando el anterior (transporte paralelo), asi el tubo no se retuerce ni se pellizca."""
    P = suaviza(pts, cerrado, pasadas) if pasadas else [Vector(p) for p in pts]
    N = len(P)
    tang = []
    for i in range(N):
        if cerrado:
            t = (P[(i + 1) % N] - P[i - 1])
        else:
            t = (P[min(i + 1, N - 1)] - P[max(i - 1, 0)])
        tang.append(t.normalized())
    ejes = [tang[0].orthogonal().normalized()]
    for i in range(1, N):
        a = ejes[-1] - tang[i] * ejes[-1].dot(tang[i])
        ejes.append(a.normalized() if a.length > 1e-8 else tang[i].orthogonal().normalized())
    rings = []
    for i in range(N):
        a = ejes[i]
        b = tang[i].cross(a).normalized()
        rings.append([bm.verts.new(P[i] + (a * math.cos(2 * math.pi * k / seg) + b * math.sin(2 * math.pi * k / seg)) * (r(i / max(N - 1, 1)) if callable(r) else r)) for k in range(seg)])
    # al cerrar, el ultimo aro puede haber girado respecto al primero: se empalma con el desfase mas corto
    shift = 0
    if cerrado:
        a0, aN = ejes[0], ejes[-1]
        ang = math.atan2(tang[0].cross(aN).dot(a0) * -1, aN.dot(a0))
        shift = int(round(ang / (2 * math.pi / seg))) % seg
    caras = []
    for i in range(N if cerrado else N - 1):
        r0, r1 = rings[i], rings[(i + 1) % N]
        off = shift if (cerrado and i == N - 1) else 0
        for k in range(seg):
            caras.append(bm.faces.new((r0[k], r0[(k + 1) % seg], r1[(k + 1 + off) % seg], r1[(k + off) % seg])))
    if not cerrado:
        caras.append(bm.faces.new(list(reversed(rings[0]))))
        caras.append(bm.faces.new(rings[-1]))
    for f in caras:
        f.material_index = mi
        f.smooth = True
    return caras
