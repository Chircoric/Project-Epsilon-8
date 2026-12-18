# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# prototipo_ojo.py - Fase 1 de docs/diseno-ojos.md: el ojo humano nuevo en Blender y un render de referencia
# con Cycles, junto al ojo actual, para aprobar el aspecto antes de llevarlo al motor.
#
#   blender --background ../avatar.blend --python prototipo_ojo.py -- [render|blend] [muestras]
#
# No guarda avatar.blend: abre la cabeza, pone la piel fotografica del juego, quita el resto y monta en cada
# cuenca (centro y radio medidos sobre el objeto "ojos" actual):
#   ojo_esclera_<l>   el globo blanco, con la textura de esclerotica.png y luz que pasa por dentro
#   ojo_iris_<l>      el iris, un disco algo conico hundido detras de la cornea, con iris_gris.png
#   ojo_fondo_<l>     lo oscuro que se ve por la pupila
#   ojo_cornea_<l>    la pelicula de lagrimas sobre todo el globo con la cornea abombada (vidrio, IOR 1,376)
#   ojo_menisco_<l>   la tira de lagrima del borde del parpado inferior (agua)
# Renders en render/: nuevo_* y antes_* (ambos ojos, de frente, a 45 grados y de perfil).
# "blend" guarda ademas la escena en el scratchpad indicado por la variable OJO_BLEND (para mirarla a mano).
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
import texturas_ojo  # noqa: E402

JUEGO = os.path.normpath(os.path.join(AQUI, "..", "..", "..", "..", "game", "assets", "modelos"))
SALIDA = os.path.join(AQUI, "render")
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
MUESTRAS = next((int(a) for a in ARGS if a.isdigit()), 160)

# Medidas (m). El globo es el del ojo de MakeHuman: los parpados ya estan hechos alrededor de el.
ADELANTE = Vector((0.0, -1.0, 0.0))
ARRIBA = Vector((0.0, 0.0, 1.0))
R_IRIS = 0.0066        # radio del iris visible
R_LIMBO = 0.0069       # donde la cornea se une a la esclera
R_CORNEA = 0.0090      # radio de curvatura de la cornea (1,3 veces el limbo, como en un ojo real)
PUPILA = texturas_ojo.PUPILA
IOR_CORNEA = 1.376
# Tonos lineales del iris (exterior, central): un iris pardo refleja poco, en torno al 10 %.
TONO_IRIS = {"pardo": ((0.050, 0.021, 0.0075), (0.085, 0.040, 0.013)), "azul": ((0.10, 0.19, 0.32), (0.15, 0.17, 0.17)),
             "verde": ((0.08, 0.15, 0.06), (0.15, 0.14, 0.05))}
TONO_PIEL = (0.60, 0.42, 0.32)


# ---------------------------------------------------------------- utilidades

def medir_ojos():
    """Centro y radio de cada globo del objeto "ojos" actual (ajuste de esfera por minimos cuadrados)."""
    o = bpy.data.objects["ojos"]
    P = np.array([o.matrix_world @ v.co for v in o.data.vertices])
    salida = []
    for s in (1, -1):
        Q = P[P[:, 0] * s > 0]
        A = np.c_[2 * Q, np.ones(len(Q))]
        c = np.linalg.lstsq(A, (Q ** 2).sum(1), rcond=None)[0]
        salida.append((Vector(c[:3]), float(np.sqrt(c[3] + (c[:3] ** 2).sum())), s))
    return salida


def malla_rejilla(nombre, P, UV=None, tapa_ini=None, tapa_fin=None):
    """Malla de una rejilla filas x columnas (P: filas, columnas, 3); la ultima columna repite la primera
    (costura de la UV). tapa_ini/tapa_fin: un punto que cierra en abanico la primera/ultima fila."""
    filas, cols = P.shape[:2]
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")
    V = [[bm.verts.new(P[i, j]) for j in range(cols)] for i in range(filas)]
    for i in range(filas - 1):
        for j in range(cols - 1):
            f = bm.faces.new((V[i][j], V[i][j + 1], V[i + 1][j + 1], V[i + 1][j]))
            if UV is not None:
                for lp, (a, b) in zip(f.loops, ((i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j))):
                    lp[uvl].uv = UV[a, b]
    for tapa, fila in ((tapa_ini, 0), (tapa_fin, filas - 1)):
        if tapa is None:
            continue
        c = bm.verts.new(tapa)
        for j in range(cols - 1):
            vs = (c, V[fila][j], V[fila][j + 1]) if fila == 0 else (c, V[fila][j + 1], V[fila][j])
            f = bm.faces.new(vs)
            if UV is not None:
                uv_c = UV[fila].mean(axis=0) if UV is not None else (0, 0)
                for lp, uv in zip(f.loops, (uv_c, UV[fila, j], UV[fila, j + 1]) if fila == 0 else (uv_c, UV[fila, j + 1], UV[fila, j])):
                    lp[uvl].uv = uv
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-7)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me)
    bm.free()
    for p in me.polygons:
        p.use_smooth = True
    ob = bpy.data.objects.new(nombre, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def base_ojo(lado):
    """Ejes del ojo: adelante, arriba y hacia la sien (x>0 en el ojo derecho del personaje)."""
    sien = Vector((float(lado), 0.0, 0.0))
    return ADELANTE, ARRIBA, sien


def direcciones(th, ph, lado):
    f, u, s = base_ojo(lado)
    f, u, s = np.array(f), np.array(u), np.array(s)
    st = np.sin(th)[..., None]
    return np.cos(th)[..., None] * f + st * (np.cos(ph)[..., None] * s + np.sin(ph)[..., None] * u)


def suave_max(a, b, k):
    return 0.5 * (a + b + np.sqrt((a - b) ** 2 + k * k))


# ---------------------------------------------------------------- geometria

def construir_ojo(centro, R, lado):
    C = np.array(centro)
    l = "d" if lado > 0 else "i"
    th_limbo = math.asin(R_LIMBO / R)
    zL = R * math.cos(th_limbo)
    z0 = zL - math.sqrt(R_CORNEA ** 2 - R_LIMBO ** 2)  # centro de la esfera de la cornea, sobre el eje
    apice = z0 + R_CORNEA
    print("ojo %s: R %.2f mm, la cornea sobresale %.2f mm del globo" % (l, R * 1000, (apice - R) * 1000))

    # Pelicula + cornea: una esfera de radio R*1,003 que delante pasa a la cornea con un empalme suave.
    nth, nph = 96, 128
    th = np.linspace(0.0, math.pi, nth + 1)[1:-1]
    ph = np.linspace(0.0, 2 * math.pi, nph + 1)
    TH, PH = np.meshgrid(th, ph, indexing="ij")
    st = np.sin(TH)
    cornea = z0 * np.cos(TH) + np.sqrt(np.maximum(R_CORNEA ** 2 - (z0 * st) ** 2, 0.0))
    cornea = np.where(TH < th_limbo * 1.6, cornea, 0.0)
    rad = suave_max(R * 1.003, cornea, 0.0005)
    P = C + direcciones(TH, PH, lado) * rad[..., None]
    f = np.array(ADELANTE)
    cor = malla_rejilla("ojo_cornea_" + l, P, None, tapa_ini=C + f * suave_max(R * 1.003, apice, 0.0005), tapa_fin=C - f * R * 1.003)

    # Esclera: el globo sin el casquete del iris. UV equirrectangular (u alrededor desde la sien, v desde el frente).
    th_hueco = math.asin(R_IRIS * 0.97 / R)
    th = np.linspace(th_hueco, math.pi - 0.002, 72)
    TH, PH = np.meshgrid(th, ph, indexing="ij")
    P = C + direcciones(TH, PH, lado) * R
    UV = np.stack([PH / (2 * math.pi), 1.0 - TH / math.pi], axis=2)
    esc = malla_rejilla("ojo_esclera_" + l, P, UV, tapa_fin=C - f * R)

    # Iris: disco de la pupila a la raiz, algo conico (la pupila, delante, se apoya en el cristalino). La raiz
    # queda detras del borde del hueco de la esclera, para que no haya rendija.
    zr = math.sqrt(R ** 2 - R_IRIS ** 2) - 0.0004       # raiz
    zp = zr + 0.00045                                    # borde de la pupila
    rr = np.linspace(R_IRIS * PUPILA, R_IRIS * 1.04, 40)
    RR, PH2 = np.meshgrid(rr, ph, indexing="ij")
    t = np.clip((RR / R_IRIS - PUPILA) / (1 - PUPILA), 0, 1.04)
    z = zp + (zr - zp) * t ** 0.8
    fv, uv_, sv = (np.array(v) for v in base_ojo(lado))
    lado_tex = 1.0  # la textura se mira desde delante: la sien a la derecha del ojo derecho
    P = C + z[..., None] * fv + RR[..., None] * (np.cos(PH2)[..., None] * sv + np.sin(PH2)[..., None] * uv_)
    UV = np.stack([0.5 + 0.5 * RR / R_IRIS * np.cos(PH2) * lado_tex, 0.5 + 0.5 * RR / R_IRIS * np.sin(PH2)], axis=2)
    iri = malla_rejilla("ojo_iris_" + l, P, UV)

    # Fondo de la pupila: un casquete oscuro detras del iris.
    th = np.linspace(0.0, 0.9, 12)[1:]
    TH, PH3 = np.meshgrid(th, ph, indexing="ij")
    P = C + f * (zr - 0.004) + direcciones(TH, PH3, lado) * 0.0035 - f * 0.0035
    fon = malla_rejilla("ojo_fondo_" + l, P, None, tapa_ini=C + f * (zr - 0.004))
    return cor, esc, iri, fon, (C, R, th_limbo)


def menisco(cuerpo_bvh, C, R, lado):
    """Tira de lagrima a lo largo del borde del parpado inferior: para cada angulo de la mitad de abajo,
    el primer punto del globo que la piel tapa vista de frente."""
    f = np.array(ADELANTE)
    puntos = []
    for ph in np.linspace(math.radians(195), math.radians(345), 60):
        borde = None
        for th in np.linspace(0.15, 1.4, 250):
            p = C + direcciones(np.array(th), np.array(ph), lado) * R * 1.004
            golpe = cuerpo_bvh.ray_cast(Vector(p), Vector(f), 0.05)
            if golpe[0] is not None:
                borde = th
                break
        if borde is not None:
            puntos.append((borde, ph))
    if len(puntos) < 10:
        print("menisco: no se encontro el borde del parpado")
        return None
    # Suaviza el borde y lo pasa a una curva un poco por delante del globo, sobre el limite.
    bordes = np.array([b for b, _ in puntos])
    bordes = np.convolve(np.pad(bordes, 3, mode="edge"), np.ones(7) / 7, mode="valid")
    curva = [C + direcciones(np.array(b - 0.01), np.array(ph), lado) * (R * 1.003 + 0.0002) for b, (_, ph) in zip(bordes, puntos)]
    curva = np.array(curva)
    n = len(curva)
    radio = 0.00045 * np.sin(np.linspace(0, math.pi, n)) ** 0.5
    seg = 8
    P = np.zeros((n, seg + 1, 3))
    for i in range(n):
        tg = curva[min(i + 1, n - 1)] - curva[max(i - 1, 0)]
        tg /= np.linalg.norm(tg)
        nrm = curva[i] - C
        nrm /= np.linalg.norm(nrm)
        b = np.cross(tg, nrm)
        for k in range(seg + 1):
            a = 2 * math.pi * k / seg
            P[i, k] = curva[i] + radio[i] * (math.cos(a) * nrm + math.sin(a) * b)
    return malla_rejilla("ojo_menisco_" + ("d" if lado > 0 else "i"), P)


# ---------------------------------------------------------------- materiales

def nodo(mat, tipo):
    return next(n for n in mat.node_tree.nodes if n.type == tipo)


def material(nombre):
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    return m, nodo(m, "BSDF_PRINCIPLED")


def imagen(ruta, color=True):
    im = bpy.data.images.load(ruta, check_existing=True)
    if not color:
        im.colorspace_settings.name = "Non-Color"
    return im


def textura(mat, ruta, color=True):
    n = mat.node_tree.nodes.new("ShaderNodeTexImage")
    n.image = imagen(ruta, color)
    n.interpolation = "Cubic"
    return n


def sombra_transparente(mat, bsdf):
    """El vidrio deja pasar la luz a lo de dentro (sin causticas): en los rayos de sombra es transparente."""
    nt = mat.node_tree
    salida = nodo(mat, "OUTPUT_MATERIAL")
    lp = nt.nodes.new("ShaderNodeLightPath")
    tr = nt.nodes.new("ShaderNodeBsdfTransparent")
    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(lp.outputs["Is Shadow Ray"], mix.inputs[0])
    nt.links.new(bsdf.outputs[0], mix.inputs[1])
    nt.links.new(tr.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], salida.inputs["Surface"])


def mat_cornea():
    m, b = material("ojo_cornea")
    b.inputs["Base Color"].default_value = (1, 1, 1, 1)
    b.inputs["Roughness"].default_value = 0.0
    b.inputs["Transmission Weight"].default_value = 1.0
    b.inputs["IOR"].default_value = IOR_CORNEA
    sombra_transparente(m, b)
    return m


def mat_menisco():
    m, b = material("ojo_menisco")
    b.inputs["Roughness"].default_value = 0.02
    b.inputs["Transmission Weight"].default_value = 1.0
    b.inputs["IOR"].default_value = 1.333
    sombra_transparente(m, b)
    return m


def mat_esclera():
    m, b = material("ojo_esclera")
    nt = m.node_tree
    tx = textura(m, os.path.join(AQUI, "esclerotica.png"))
    nt.links.new(tx.outputs["Color"], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.35
    b.inputs["Subsurface Weight"].default_value = 0.15
    b.inputs["Subsurface Radius"].default_value = (1.0, 0.35, 0.25)
    b.inputs["Subsurface Scale"].default_value = 0.0015
    return m


def mat_iris(tono):
    exterior, central = TONO_IRIS[tono]
    m, b = material("ojo_iris_" + tono)
    nt = m.node_tree
    gris = textura(m, os.path.join(AQUI, "iris_gris.png"), color=False)
    mask = textura(m, os.path.join(AQUI, "iris_mascara.png"), color=False)
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(mask.outputs["Color"], sep.inputs[0])
    # Tono: exterior y central (heterocromia central) segun R; el gris (dividido por su media) lo modula.
    tono_mix = nt.nodes.new("ShaderNodeMix")
    tono_mix.data_type = "RGBA"
    nt.links.new(sep.outputs[0], tono_mix.inputs["Factor"])
    tono_mix.inputs[6].default_value = (*exterior, 1)
    tono_mix.inputs[7].default_value = (*central, 1)
    mul = nt.nodes.new("ShaderNodeMix")
    mul.data_type = "RGBA"
    mul.blend_type = "MULTIPLY"
    mul.inputs["Factor"].default_value = 1.0
    escala = nt.nodes.new("ShaderNodeMath")
    escala.operation = "MULTIPLY"
    escala.inputs[1].default_value = 1.0 / texturas_ojo.MEDIA
    nt.links.new(gris.outputs["Color"], escala.inputs[0])
    nt.links.new(escala.outputs[0], mul.inputs[6])
    nt.links.new(tono_mix.outputs[2], mul.inputs[7])
    # Trabeculas claras (B): hasta 1,8 veces mas claras, del mismo tono.
    claro = nt.nodes.new("ShaderNodeMix")
    claro.data_type = "RGBA"
    claro.blend_type = "DODGE"  # aclara multiplicando: conserva el tono (la trama lo lavaba de gris)
    nt.links.new(sep.outputs[2], claro.inputs["Factor"])
    nt.links.new(mul.outputs[2], claro.inputs[6])
    claro.inputs[7].default_value = (0.45, 0.45, 0.45, 1)
    nt.links.new(claro.outputs[2], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.55
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.6
    bump.inputs["Distance"].default_value = 0.0002
    nt.links.new(sep.outputs[1], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    # Por detras (lo que se ve por la pupila desde un lado) es negro.
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    negro = nt.nodes.new("ShaderNodeBsdfDiffuse")
    negro.inputs["Color"].default_value = (0.01, 0.005, 0.004, 1)
    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(geo.outputs["Backfacing"], mix.inputs[0])
    nt.links.new(b.outputs[0], mix.inputs[1])
    nt.links.new(negro.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], nodo(m, "OUTPUT_MATERIAL").inputs["Surface"])
    return m


def mat_fondo():
    m, b = material("ojo_fondo")
    b.inputs["Base Color"].default_value = (0.012, 0.006, 0.005, 1)
    b.inputs["Roughness"].default_value = 0.9
    return m


def mat_piel():
    m, b = material("proto_piel")
    nt = m.node_tree
    col = textura(m, os.path.join(JUEGO, "piel", "piel_color_clara_1.png"))
    orm = textura(m, os.path.join(JUEGO, "piel", "piel_orm.png"), color=False)
    nor = textura(m, os.path.join(JUEGO, "piel", "piel_normal.png"), color=False)
    mul = nt.nodes.new("ShaderNodeMix")
    mul.data_type = "RGBA"
    mul.blend_type = "MULTIPLY"
    mul.inputs["Factor"].default_value = 1.0
    mul.inputs[7].default_value = tuple(c / 0.72 for c in TONO_PIEL) + (1,)
    nt.links.new(col.outputs["Color"], mul.inputs[6])
    nt.links.new(mul.outputs[2], b.inputs["Base Color"])
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(orm.outputs["Color"], sep.inputs[0])
    nt.links.new(sep.outputs[1], b.inputs["Roughness"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.inputs["Strength"].default_value = 0.6
    nt.links.new(nor.outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    b.inputs["Subsurface Weight"].default_value = 0.25
    b.inputs["Subsurface Radius"].default_value = (1.0, 0.4, 0.25)
    b.inputs["Subsurface Scale"].default_value = 0.003
    return m


def mat_tarjeta(nombre, ruta, color):
    """Pestanas y cejas: imagen blanca con alfa, tenida."""
    m, b = material(nombre)
    nt = m.node_tree
    tx = textura(m, ruta)
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = 0.5
    nt.links.new(tx.outputs["Alpha"], b.inputs["Alpha"])
    return m


def mat_ojo_antes(tono):
    """El ojo actual tal como lo dibuja el juego: ojo.png, iris tenido (/0,72) y rugosidad baja."""
    exterior, _ = TONO_IRIS[tono]
    m, b = material("antes_ojo")
    nt = m.node_tree
    tx = textura(m, os.path.join(JUEGO, "ojos", "ojo.png"))
    nt.links.new(tx.outputs["Color"], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.08
    mi, bi = material("antes_iris")
    nt = mi.node_tree
    tx = textura(mi, os.path.join(JUEGO, "ojos", "ojo.png"))
    mul = nt.nodes.new("ShaderNodeMix")
    mul.data_type = "RGBA"
    mul.blend_type = "MULTIPLY"
    mul.inputs["Factor"].default_value = 1.0
    mul.inputs[7].default_value = tuple(c / 0.72 for c in exterior) + (1,)
    nt.links.new(tx.outputs["Color"], mul.inputs[6])
    nt.links.new(mul.outputs[2], bi.inputs["Base Color"])
    bi.inputs["Roughness"].default_value = 0.08
    return m, mi


def poner(ob, m):
    ob.data.materials.clear()
    ob.data.materials.append(m)


# ---------------------------------------------------------------- escena

def preparar_cabeza():
    cuerpo = bpy.data.objects["cuerpo"]
    if cuerpo.data.shape_keys:
        for k in cuerpo.data.shape_keys.key_blocks[1:]:
            k.value = 0.0
    quedan = {"cuerpo", "ojos", "iris", "pestanas_1", "cejas_1"}
    for o in list(bpy.data.objects):
        if o.name not in quedan:
            bpy.data.objects.remove(o, do_unlink=True)
    for o in bpy.data.objects:
        if o.name not in bpy.context.scene.collection.objects:
            bpy.context.scene.collection.objects.link(o)
        o.hide_render = False
        o.hide_viewport = False
        o.modifiers.clear() if o.name != "cuerpo" else None
    poner(cuerpo, mat_piel())
    poner(bpy.data.objects["pestanas_1"], mat_tarjeta("proto_pestanas", os.path.join(JUEGO, "ojos", "pestanas_1.png"), (0.025, 0.018, 0.014)))
    poner(bpy.data.objects["cejas_1"], mat_tarjeta("proto_cejas", os.path.join(JUEGO, "ojos", "cejas_1.png"), (0.10, 0.065, 0.045)))
    return cuerpo


def bvh_de(ob):
    dg = bpy.context.evaluated_depsgraph_get()
    ev = ob.evaluated_get(dg)
    me = ev.to_mesh()
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.transform(ob.matrix_world)
    arbol = BVHTree.FromBMesh(bm)
    bm.free()
    ev.to_mesh_clear()
    return arbol


def luces(foco):
    sc = bpy.context.scene
    w = sc.world or bpy.data.worlds.new("mundo")
    sc.world = w
    w.use_nodes = True
    nt = w.node_tree
    fondo = next(n for n in nt.nodes if n.type == "BACKGROUND")
    env = nt.nodes.new("ShaderNodeTexEnvironment")
    luz_dir = os.path.join(os.path.dirname(bpy.app.binary_path), "%d.%d" % bpy.app.version[:2], "datafiles", "studiolights", "world")
    env.image = bpy.data.images.load(os.path.join(luz_dir, "interior.exr"))
    nt.links.new(env.outputs["Color"], fondo.inputs["Color"])
    fondo.inputs["Strength"].default_value = 0.30

    def area(nombre, pos, energia, tam, color=(1, 1, 1)):
        d = bpy.data.lights.new(nombre, "AREA")
        d.energy, d.size, d.color = energia, tam, color
        o = bpy.data.objects.new(nombre, d)
        sc.collection.objects.link(o)
        o.location = pos
        o.rotation_euler = (Vector(foco) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
        return o

    area("clave", Vector(foco) + Vector((-0.45, -0.7, 0.45)), 20.0, 0.35, (1.0, 0.96, 0.9))
    area("relleno", Vector(foco) + Vector((0.6, -0.6, 0.05)), 3.5, 0.8, (0.85, 0.9, 1.0))
    area("contra", Vector(foco) + Vector((0.2, 0.6, 0.4)), 8.0, 0.4)


def camara(nombre, foco, direccion, distancia, lente):
    sc = bpy.context.scene
    cam = bpy.data.objects.get("proto_cam")
    if cam is None:
        cam = bpy.data.objects.new("proto_cam", bpy.data.cameras.new("proto_cam"))
        sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.lens = lente
    cam.data.clip_start = 0.005
    d = Vector(direccion).normalized()
    cam.location = Vector(foco) - d * distancia
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()


def render(ruta, ancho, alto):
    sc = bpy.context.scene
    sc.render.resolution_x, sc.render.resolution_y = ancho, alto
    sc.render.resolution_percentage = 100
    sc.render.filepath = ruta
    bpy.ops.render.render(write_still=True)
    print("render:", ruta)


def configurar_cycles():
    sc = bpy.context.scene
    try:
        sc.render.engine = "CYCLES"
    except TypeError as e:
        print("motor:", e)
    sc.cycles.samples = MUESTRAS
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 16
    sc.cycles.transmission_bounces = 16
    sc.cycles.transparent_max_bounces = 16
    sc.cycles.caustics_refractive = False
    sc.render.film_transparent = False
    sc.view_settings.look = "None"
    sc.view_settings.exposure = float(os.environ.get("OJO_EXPOSICION", "-0.6"))  # la escena salia pasada: AgX aplastaba los oscuros
    try:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        for tipo in ("HIP", "CUDA", "OPTIX", "ONEAPI"):
            try:
                prefs.compute_device_type = tipo
            except TypeError:
                continue
            prefs.get_devices()
            gpus = [d for d in prefs.devices if d.type == tipo]
            if gpus:
                for d in prefs.devices:
                    d.use = d.type == tipo
                sc.cycles.device = "GPU"
                print("Cycles en", tipo, [d.name for d in gpus])
                return
        print("Cycles en el procesador")
    except Exception as e:  # noqa: BLE001
        print("sin GPU:", e)


# ---------------------------------------------------------------- principal

def main():
    os.makedirs(SALIDA, exist_ok=True)
    if not all(os.path.exists(os.path.join(AQUI, n)) for n in ("iris_gris.png", "iris_mascara.png", "esclerotica.png")):
        texturas_ojo.escribir()
    ojos = medir_ojos()
    cuerpo = preparar_cabeza()
    configurar_cycles()
    arbol = bvh_de(cuerpo)

    nuevos = []
    m_cor, m_esc, m_fon, m_men = mat_cornea(), mat_esclera(), mat_fondo(), mat_menisco()
    m_iris = {t: mat_iris(t) for t in TONO_IRIS}
    for centro, R, lado in ojos:
        cor, esc, iri, fon, _ = construir_ojo(centro, R, lado)
        poner(cor, m_cor)
        poner(esc, m_esc)
        poner(iri, m_iris["pardo"])
        poner(fon, m_fon)
        men = menisco(arbol, np.array(centro), R, lado)
        if men:
            poner(men, m_men)
        nuevos += [o for o in (cor, esc, iri, fon, men) if o]
    viejos = [bpy.data.objects["ojos"], bpy.data.objects["iris"]]
    m_ojo, m_iris_v = mat_ojo_antes("pardo")
    poner(viejos[0], m_ojo)
    poner(viejos[1], m_iris_v)

    medio = (ojos[0][0] + ojos[1][0]) * 0.5
    der = ojos[0][0]  # ojo derecho del personaje (x>0)
    luces(medio)
    if "blend" in ARGS and os.environ.get("OJO_BLEND"):
        bpy.ops.wm.save_as_mainfile(filepath=os.environ["OJO_BLEND"], copy=True)
    if "prueba" in ARGS:
        # Una sola toma de frente, para probar cambios: "sincornea" quita la pelicula y la cornea.
        for o in viejos:
            o.hide_render = True
        for o in nuevos:
            o.hide_render = "sincornea" in ARGS and o.name.startswith("ojo_cornea_")
        camara("frente", der, Vector((0, 1, -0.03)), 0.11, 100)
        render(os.path.join(SALIDA, "prueba" + ("_sincornea" if "sincornea" in ARGS else "") + ".png"), 960, 720)
        return
    if "render" not in ARGS:
        return

    tomas = [
        ("ambos", medio + Vector((0, 0, 0.002)), Vector((0, 1, -0.05)), 0.32, 85, 1280, 640),
        ("frente", der, Vector((0, 1, -0.03)), 0.11, 100, 960, 720),
        ("45", der, Vector((-0.75, 1, -0.05)), 0.11, 100, 960, 720),
        ("perfil", der, Vector((-1.8, 1, -0.05)), 0.11, 100, 960, 720),
    ]
    for antes in (False, True):
        for o in nuevos:
            o.hide_render = antes
        for o in viejos:
            o.hide_render = not antes
        for nombre, foco, d, dist, lente, w, h in tomas:
            camara(nombre, foco, d, dist, lente)
            render(os.path.join(SALIDA, ("antes_" if antes else "nuevo_") + nombre + ".png"), w, h)
    # Los otros dos tonos, solo de frente.
    for o in nuevos:
        o.hide_render = False
    for o in viejos:
        o.hide_render = True
    for tono in ("azul", "verde"):
        for o in nuevos:
            if o.name.startswith("ojo_iris_"):
                poner(o, m_iris[tono])
        camara("frente", der, Vector((0, 1, -0.03)), 0.11, 100)
        render(os.path.join(SALIDA, "nuevo_frente_" + tono + ".png"), 960, 720)


main()
