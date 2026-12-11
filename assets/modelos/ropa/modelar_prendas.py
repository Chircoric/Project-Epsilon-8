# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# modelar_prendas.py - Prendas modeladas al estilo de las de MPFB, a partir de los patrones de
# construir_ropa.py:
#
#   blender --background --factory-startup ..\avatar\avatar.blend --python modelar_prendas.py -- camiseta vaqueros
#
# Por prenda:
#   1. Patron: la pieza "ropa_<id>" de ropa.blend (forma neutra, con su corte y su holgura).
#   2. Quads limpios (QuadriFlow), con los bordes conservados.
#   3. Simulacion de tela: gravedad, choque con el cuerpo y sujeta por el canesu o la cintura;
#      salen la caida y los pliegues.
#   4. Grosor de tela (con borde en bajos, puños y cuello) y UV.
#   5. Atado al cuerpo como un .mhclo: cada vertice queda en un triangulo del cuerpo (baricentricas)
#      con su desplazamiento en el marco local; con eso se rehace para cada forma del cuerpo y la
#      prenda lleva las mismas formas (shape keys) que el cuerpo.
# NO guarda avatar.blend: escribe prendas.blend y hojas de capturas (modelo_*.png) en esta carpeta.

import math
import os
import sys

import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
sys.dont_write_bytecode = True
import captura  # noqa: E402

# Ajustes de tela por prenda (patron, caras, sujecion, tela, color).
PRENDAS = {
    # tela: compresion baja deja que la tela se arrugue; crece > 0 le da tela de sobra (pliegues).
    "camiseta": dict(caras=6000, sujeta=("arriba", 1.36, 0.06), color=(0.78, 0.13, 0.10),
                     tela=dict(masa=0.20, tension=10.0, compresion=1.0, flexion=0.008, crece=0.035),
                     grosor=0.0025, cuadros=80,
                     caida=dict(alto=1.40, ancho=0.22, estrecha=0.12),
                     pliegues=dict(alto=0.009, libre=0.012, escala=(40, 40, 9), escala_quiebre=(30, 30, 30),
                                   quiebre=0.0, z_quiebre=0.0)),
    "vaqueros": dict(caras=5000, sujeta=("arriba", 0.92, 0.05), color=(0.13, 0.22, 0.45),
                     tela=dict(masa=0.45, tension=35.0, compresion=3.0, flexion=0.15, crece=0.025),
                     grosor=0.0035, cuadros=80,
                     pliegues=dict(alto=0.005, libre=0.015, escala=(35, 35, 8), escala_quiebre=(25, 25, 70),
                                   quiebre=1.0, z_quiebre=0.40)),
}

cuerpo = bpy.data.objects["cuerpo"]
claves = cuerpo.data.shape_keys.key_blocks
N = len(cuerpo.data.vertices)
for k in list(claves)[1:]:
    k.value = 0.0   # avatar.blend guarda todas las formas a 1


def coords(clave):
    a = np.empty(N * 3, dtype=np.float32)
    clave.data.foreach_get("co", a)
    return a.reshape(-1, 3).astype(np.float64)


base = coords(claves["Basis"])
cuerpo.data.calc_loop_triangles()
T = np.array([tuple(t.vertices) for t in cuerpo.data.loop_triangles])


def normales(P):
    nf = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    nv = np.zeros_like(P)
    for c in range(3):
        np.add.at(nv, T[:, c], nf)
    return nv / np.maximum(np.linalg.norm(nv, axis=1, keepdims=True), 1e-12)


def con(obj, operador, **kw):
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    with bpy.context.temp_override(object=obj, active_object=obj, selected_objects=[obj],
                                   selected_editable_objects=[obj]):
        return operador(**kw)


def malla_de(nombre, verts, caras):
    me = bpy.data.meshes.new(nombre)
    me.from_pydata([tuple(v) for v in verts], [], caras)
    me.update()
    o = bpy.data.objects.new(nombre, me)
    bpy.context.scene.collection.objects.link(o)
    return o


def evaluada(obj, nombre):
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(obj.evaluated_get(dg), depsgraph=dg)
    me.name = nombre
    return me


# --- 1-2. Patron y quads ----------------------------------------------------------------------
def patron(ident, caras):
    with bpy.data.libraries.load(os.path.join(AQUI, "ropa.blend")) as (src, dst):
        dst.objects = ["ropa_" + ident]
    p = dst.objects[0]
    v = [tuple(x.co) for x in p.data.vertices]
    f = [tuple(q.vertices) for q in p.data.polygons]
    bpy.data.objects.remove(p)
    o = malla_de("prenda_" + ident, v, f)
    con(o, bpy.ops.object.quadriflow_remesh, target_faces=caras, use_preserve_boundary=True,
        use_preserve_sharp=False, use_mesh_symmetry=True, smooth_normals=True)
    alisar_bordes(o)
    return o


def alisar_bordes(o, veces=40):
    """QuadriFlow deja los bordes (bajo, puños, cuello) dentados: se alisan a lo largo de si mismos."""
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(o.data)
    borde = [v for v in bm.verts if v.is_boundary]
    vecinos = {v: [e.other_vert(v) for e in v.link_edges if e.is_boundary] for v in borde}
    # Cada borde es un lazo; al alisarlo encoge (frunce el bajo como un elastico): se vuelve a su tamaño.
    lazos, visto = [], set()
    for v in borde:
        if v in visto:
            continue
        lazo, pila = [], [v]
        while pila:
            w = pila.pop()
            if w in visto:
                continue
            visto.add(w)
            lazo.append(w)
            pila += [x for x in vecinos[w] if x not in visto]
        lazos.append(lazo)
    tam = []
    for lazo in lazos:
        c = sum((w.co for w in lazo), lazo[0].co * 0) / len(lazo)
        tam.append(sum((w.co - c).length for w in lazo) / len(lazo))
    for _ in range(veces):
        nuevo = {}
        for v, ns in vecinos.items():
            if len(ns) == 2:
                nuevo[v] = v.co * 0.5 + (ns[0].co + ns[1].co) * 0.25
        for v, c in nuevo.items():
            v.co = c
    for lazo, t0 in zip(lazos, tam):
        c = sum((w.co for w in lazo), lazo[0].co * 0) / len(lazo)
        t1 = sum((w.co - c).length for w in lazo) / len(lazo)
        if t1 > 1e-6:
            for w in lazo:
                w.co = c + (w.co - c) * (t0 / t1)
    # La fila de dentro sigue al borde para que no queden caras aplastadas.
    for _ in range(4):
        for v in bm.verts:
            if not v.is_boundary and any(w.is_boundary for e in v.link_edges for w in e.verts):
                ns = [e.other_vert(v) for e in v.link_edges]
                v.co = v.co * 0.5 + sum((w.co for w in ns), v.co * 0) / len(ns) * 0.5
    bm.to_mesh(o.data)
    bm.free()


# --- 3. Tela ----------------------------------------------------------------------------------
def simular(o, ajustes):
    col = cuerpo.modifiers.get("choque") or cuerpo.modifiers.new("choque", "COLLISION")
    cuerpo.collision.thickness_outer = 0.004
    cuerpo.collision.thickness_inner = 0.02
    cuerpo.collision.cloth_friction = 8.0

    modo, z, ancho = ajustes["sujeta"]
    g = o.vertex_groups.new(name="sujeta")
    for v in o.data.vertices:
        w = min(max((v.co.z - (z - ancho)) / ancho, 0.0), 1.0)
        if w > 0:
            g.add([v.index], w * w * (3 - 2 * w), "REPLACE")

    m = o.modifiers.new("tela", "CLOTH")
    s = m.settings
    t = ajustes["tela"]
    s.quality = 8
    s.mass = t["masa"]
    s.air_damping = 2.0
    s.tension_stiffness = t["tension"]
    s.compression_stiffness = t["compresion"]
    s.shrink_min = -t["crece"]
    s.shear_stiffness = t["tension"] * 0.5
    s.bending_stiffness = t["flexion"]
    s.vertex_group_mass = "sujeta"
    s.pin_stiffness = 1.0
    m.collision_settings.distance_min = 0.004
    m.collision_settings.use_self_collision = False
    m.collision_settings.collision_quality = 4
    escena = bpy.context.scene
    m.point_cache.frame_start = 1
    m.point_cache.frame_end = ajustes["cuadros"]
    escena.frame_start, escena.frame_end = 1, ajustes["cuadros"]
    antes = np.array([tuple(v.co) for v in o.data.vertices])
    for f in range(1, ajustes["cuadros"] + 1):
        escena.frame_set(f)
    me = evaluada(o, o.name + "_tela")
    # Algun vertice suelto puede salir disparado: vuelve a donde estaba antes de simular.
    despues = np.array([tuple(v.co) for v in me.vertices])
    malos = np.linalg.norm(despues - antes, axis=1) > 0.08
    for i in np.nonzero(malos)[0]:
        me.vertices[i].co = antes[i]
    print(f"  tela: {int(malos.sum())} vertices disparados devueltos")
    relajar(me)
    pliegues(me, ajustes["pliegues"])
    o.modifiers.remove(m)
    vieja = o.data
    o.data = me
    bpy.data.meshes.remove(vieja)
    escena.frame_set(1)


def relajar(me, veces=3, fuerza=0.35, minimo=0.003):
    """Quita pellizcos de la simulacion (alisado suave) y saca de la piel lo que haya entrado."""
    V = np.array([tuple(v.co) for v in me.vertices])
    A = np.array([tuple(e.vertices) for e in me.edges], dtype=np.int64)
    borde = np.zeros(len(V), bool)
    cuenta_caras = {}
    for p in me.polygons:
        for k in p.edge_keys:
            cuenta_caras[k] = cuenta_caras.get(k, 0) + 1
    for (a, b), c in cuenta_caras.items():
        if c == 1:
            borde[a] = borde[b] = True
    n = np.zeros(len(V))
    np.add.at(n, A[:, 0], 1)
    np.add.at(n, A[:, 1], 1)
    for _ in range(veces):
        s = np.zeros_like(V)
        np.add.at(s, A[:, 0], V[A[:, 1]])
        np.add.at(s, A[:, 1], V[A[:, 0]])
        nuevo = V + fuerza * (s / np.maximum(n, 1)[:, None] - V)
        V = np.where(borde[:, None], V, nuevo)
    bvh = BVHTree.FromPolygons([tuple(p) for p in base], [tuple(t) for t in T])
    nv = normales(base)
    dentro = 0
    for i, p in enumerate(V):
        loc, _, idx, _ = bvh.find_nearest(p)
        nrm = nv[T[idx]].mean(axis=0)
        nrm /= np.linalg.norm(nrm)
        d = (p - np.array(loc)) @ nrm
        if d < minimo:
            V[i] = p + (minimo - d) * nrm
            dentro += 1
    for i, v in enumerate(me.vertices):
        v.co = V[i]
    print(f"  relajada: {dentro} vertices sacados de la piel")


def ruido(P, escala, semilla, ondas=7):
    """Suma de ondas en direcciones al azar, con la escala por eje (alarga los pliegues)."""
    r = np.random.default_rng(semilla)
    Q = P * np.array(escala)
    out = np.zeros(len(P))
    for _ in range(ondas):
        d = r.normal(size=3)
        d /= np.linalg.norm(d)
        k = r.uniform(0.7, 1.4)
        out += np.sin(Q @ d * k + r.uniform(0, 2 * math.pi))
    return out / math.sqrt(ondas)


def pliegues(me, aj):
    """Pliegues donde la tela cuelga separada de la piel; nada donde apoya (hombros, cinturilla)."""
    me.update()
    V = np.array([tuple(v.co) for v in me.vertices])
    Nv = np.array([tuple(v.normal) for v in me.vertices])
    bvh = BVHTree.FromPolygons([tuple(p) for p in base], [tuple(t) for t in T])
    hueco = np.array([bvh.find_nearest(p)[3] for p in V])
    libre = np.clip((hueco - 0.006) / aj["libre"], 0.0, 1.0)
    caida = ruido(V, aj["escala"], 3)                                       # pliegues de caida
    quiebre = ruido(V, aj["escala_quiebre"], 11) * np.clip((aj["z_quiebre"] - V[:, 2]) / 0.12, 0, 1)
    d = aj["alto"] * libre * (caida + aj["quiebre"] * quiebre)
    V = V + Nv * d[:, None]
    for i, v in enumerate(me.vertices):
        v.co = V[i]
    print(f"  pliegues: hasta {np.abs(d).max() * 1000:.1f} mm")


# --- 4. Grosor y UV ---------------------------------------------------------------------------
def acabar(o, grosor):
    m = o.modifiers.new("grosor", "SOLIDIFY")
    m.thickness = grosor
    m.offset = -1.0          # hacia dentro: la cara de fuera queda donde la dejo la tela
    m.use_rim = True
    m.use_even_offset = False
    m.use_quality_normals = True
    me = evaluada(o, o.name + "_malla")
    o.modifiers.remove(m)
    vieja = o.data
    o.data = me
    bpy.data.meshes.remove(vieja)
    for p in o.data.polygons:
        p.use_smooth = True
    con(o, bpy.ops.object.mode_set, mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.004)
    bpy.ops.object.mode_set(mode="OBJECT")


# --- 5. Atado al cuerpo -----------------------------------------------------------------------
def marco(P, nv, tri, bari):
    a, b, c = P[T[tri, 0]], P[T[tri, 1]], P[T[tri, 2]]
    sitio = a * bari[:, :1] + b * bari[:, 1:2] + c * bari[:, 2:]
    n = nv[T[tri, 0]] * bari[:, :1] + nv[T[tri, 1]] * bari[:, 1:2] + nv[T[tri, 2]] * bari[:, 2:]
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    t1 = b - a
    t1 -= (t1 * n).sum(1, keepdims=True) * n
    t1 /= np.maximum(np.linalg.norm(t1, axis=1, keepdims=True), 1e-12)
    t2 = np.cross(n, t1)
    return sitio, n, t1, t2


def atar(o):
    """Por vertice: triangulo, baricentricas y desplazamiento (n, t1, t2) en el cuerpo neutro."""
    bvh = BVHTree.FromPolygons([tuple(p) for p in base], [tuple(t) for t in T])
    V = np.array([tuple(v.co) for v in o.data.vertices])
    tri = np.zeros(len(V), dtype=np.int64)
    bari = np.zeros((len(V), 3))
    for i, p in enumerate(V):
        loc, _, idx, _ = bvh.find_nearest(p)
        a, b, c = base[T[idx]]
        v0, v1, v2 = b - a, c - a, np.array(loc) - a
        d00, d01, d11 = v0 @ v0, v0 @ v1, v1 @ v1
        d20, d21 = v2 @ v0, v2 @ v1
        den = d00 * d11 - d01 * d01
        y = (d11 * d20 - d01 * d21) / den
        z = (d00 * d21 - d01 * d20) / den
        tri[i] = idx
        bari[i] = (1 - y - z, y, z)
    sitio, n, t1, t2 = marco(base, normales(base), tri, bari)
    d = V - sitio
    desp = np.stack([(d * n).sum(1), (d * t1).sum(1), (d * t2).sum(1)], axis=1)
    return tri, bari, desp


def rehacer(P, tri, bari, desp):
    sitio, n, t1, t2 = marco(P, normales(P), tri, bari)
    return sitio + n * desp[:, :1] + t1 * desp[:, 1:2] + t2 * desp[:, 2:]


def colgar(V, peso, caida):
    """La tela del torso cae: bajo el pecho (o la barriga) no vuelve hacia la piel.

    En coordenadas polares alrededor del eje vertical, por cortes y sectores, el radio de la prenda
    no baja mas deprisa que "estrecha" por metro; cada corte se desplaza entero hacia fuera lo que
    le falte, asi que el grosor de la tela se conserva."""
    paso, sec = 0.012, 72
    alto = caida["alto"]
    zi = np.floor((alto - V[:, 2]) / paso).astype(int)
    dentro = (peso > 0) & (zi >= 0)
    nz = int(zi[dentro].max()) + 2 if dentro.any() else 1
    zc = np.clip(zi, 0, nz - 1)
    cy = np.zeros(nz)
    for i in range(nz):
        m = dentro & (zc == i)
        if m.any():
            cy[i] = (V[m, 1].min() + V[m, 1].max()) / 2
    y0 = cy[zc]
    th = np.arctan2(V[:, 1] - y0, V[:, 0])
    r = np.hypot(V[:, 0], V[:, 1] - y0)
    ti = ((th + math.pi) / (2 * math.pi) * sec).astype(int) % sec
    R = np.zeros((nz, sec))
    np.maximum.at(R, (zc[dentro], ti[dentro]), r[dentro])
    H = R.copy()
    for i in range(1, nz):
        H[i] = np.maximum(H[i], H[i - 1] - caida["estrecha"] * paso)
    falta = np.where(R > 0, H - R, 0.0)
    # Alisado entre sectores y cortes vecinos para que no queden escalones.
    for _ in range(3):
        falta = (falta + np.roll(falta, 1, 1) + np.roll(falta, -1, 1)) / 3
        falta[1:-1] = (falta[:-2] + falta[1:-1] * 2 + falta[2:]) / 4
    d = falta[zc, ti] * peso
    out = V.copy()
    out[:, 0] += d * np.cos(th)
    out[:, 1] += d * np.sin(th)
    return out


def colgar_forma(V0c, Vk, V0, peso, caida):
    """Caida de una forma del cuerpo, sumable: el juego suma las formas, asi que cada una solo AÑADE
    la caida de lo que ella abulta respecto a la prenda neutra (nunca resta la caida neutra).

    V0c: prenda neutra ya colgada; Vk y V0: prenda atada en la forma y en la neutra."""
    paso, sec = 0.012, 72
    alto = caida["alto"]
    zi = np.floor((alto - V0[:, 2]) / paso).astype(int)
    dentro = (peso > 0) & (zi >= 0)
    if not dentro.any():
        return V0c + (Vk - V0)
    nz = int(zi[dentro].max()) + 2
    zc = np.clip(zi, 0, nz - 1)
    cy = np.zeros(nz)
    for i in range(nz):
        m = dentro & (zc == i)
        if m.any():
            cy[i] = (V0[m, 1].min() + V0[m, 1].max()) / 2
    th = np.arctan2(V0[:, 1] - cy[zc], V0[:, 0])
    ti = ((th + math.pi) / (2 * math.pi) * sec).astype(int) % sec
    D = Vk - V0
    dr = D[:, 0] * np.cos(th) + D[:, 1] * np.sin(th)     # cuanto sale la forma hacia fuera
    R = np.zeros((nz, sec))
    np.maximum.at(R, (zc[dentro], ti[dentro]), dr[dentro])
    H = R.copy()
    for i in range(1, nz):
        H[i] = np.maximum(H[i], H[i - 1] - caida["estrecha"] * paso)
    falta = H - R
    for _ in range(3):
        falta = (falta + np.roll(falta, 1, 1) + np.roll(falta, -1, 1)) / 3
        falta[1:-1] = (falta[:-2] + falta[1:-1] * 2 + falta[2:]) / 4
    d = np.maximum(falta[zc, ti], 0.0) * peso
    out = V0c + D
    out[:, 0] += d * np.cos(th)
    out[:, 1] += d * np.sin(th)
    return out


def peso_torso(V, caida):
    """1 en el torso por debajo de "alto", 0 en las mangas y por encima."""
    z, x = V[:, 2], np.abs(V[:, 0])
    a = np.clip((caida["alto"] - z) / 0.05, 0, 1)
    b = np.clip((caida["ancho"] - x) / 0.04, 0, 1)
    return a * b


alisado_formas = 80   # pasadas de alisado del cambio de cada forma sobre la prenda


def formas(o, tri, bari, desp, caida=None):
    V0 = rehacer(base, tri, bari, desp)
    real = np.array([tuple(v.co) for v in o.data.vertices])
    print(f"  atado: error en la forma neutra {np.abs(V0 - real).max() * 1000:.3f} mm")
    peso = peso_torso(V0, caida) if caida else None
    V0atada = V0
    if caida:
        V0 = colgar(V0atada, peso, caida)
        for i, v in enumerate(o.data.vertices):
            v.co = V0[i]
    o.shape_key_add(name="Basis")
    A = np.array([tuple(e.vertices) for e in o.data.edges], dtype=np.int64)
    cuenta = np.zeros(len(V0))
    np.add.at(cuenta, A[:, 0], 1)
    np.add.at(cuenta, A[:, 1], 1)
    cuenta = np.maximum(cuenta, 1)[:, None]
    minimo = np.minimum(desp[:, 0], 0.006)

    def separar(V, P):
        """Nunca dentro de la piel; el empuje se reparte en tienda (sin pezones ni bultos sueltos)."""
        sitio, n, _, _ = marco(P, normales(P), tri, bari)
        empuje = np.maximum(minimo - ((V - sitio) * n).sum(1), 0.0)
        for _ in range(12):
            s = np.zeros(len(V))
            np.add.at(s, A[:, 0], empuje[A[:, 1]])
            np.add.at(s, A[:, 1], empuje[A[:, 0]])
            empuje = np.maximum(empuje, 0.85 * s / cuenta[:, 0])
        return V + empuje[:, None] * n

    V0 = separar(V0, base)
    for i, v in enumerate(o.data.vertices):
        v.co = V0[i]
    o.data.shape_keys.key_blocks["Basis"].data.foreach_set("co", V0.astype(np.float32).ravel())
    puestas = 0
    for k in list(claves)[1:]:
        Pk = coords(k)
        V = rehacer(Pk, tri, bari, desp)
        # La tela sigue la forma grande del cuerpo, no su detalle (pezones, abdominales, surcos):
        # el cambio de la forma se alisa sobre la prenda.
        D = V - V0atada
        for _ in range(alisado_formas):
            s = np.zeros_like(D)
            np.add.at(s, A[:, 0], D[A[:, 1]])
            np.add.at(s, A[:, 1], D[A[:, 0]])
            D = D + 0.5 * (s / cuenta - D)
        V = V0atada + D
        if caida:
            V = colgar_forma(V0, V, V0atada, peso, caida)
        else:
            V = V0 + D
        V = separar(V, Pk)
        if np.abs(V - V0).max() < 2e-4:
            continue
        nueva = o.shape_key_add(name=k.name, from_mix=False)
        nueva.value = 0.0
        nueva.data.foreach_set("co", V.astype(np.float32).ravel())
        puestas += 1
    return puestas


def material(nombre, color):
    m = bpy.data.materials.get(nombre) or bpy.data.materials.new(nombre)
    m.diffuse_color = (*color, 1.0)
    return m


# --- Hojas ------------------------------------------------------------------------------------
def hoja(objs, ruta, vista, valores=None):
    escena = captura.preparar()
    for o in bpy.data.objects:
        if o.type == "MESH":
            o.hide_render = True
    paso = 1.35
    nuevos = []
    for i, prenda in enumerate(objs):
        for src in (cuerpo, prenda):
            o = bpy.data.objects.new(src.name + "_hoja", src.data)
            o.location = (i * paso, 0, 0)
            o.rotation_euler = (0, 0, {"atras": math.pi, "lado": math.pi / 2}.get(vista, 0))
            escena.collection.objects.link(o)
            nuevos.append(o)
    todas = list(claves)[1:] + [k for p in objs for k in list(p.data.shape_keys.key_blocks)[1:]]
    for k in todas:
        k.value = 0.0
    for nombre, v in (valores or {}).items():
        claves[nombre].value = v
        for p in objs:
            kb = p.data.shape_keys.key_blocks.get(nombre)
            if kb:
                kb.value = v
    cam = bpy.data.objects.get("cam_modelo") or bpy.data.objects.new("cam_modelo", bpy.data.cameras.new("cam_modelo"))
    if cam.name not in escena.collection.objects:
        escena.collection.objects.link(cam)
    cam.data.type = "ORTHO"
    ancho = len(objs) * paso + 0.1
    cam.data.ortho_scale = max(ancho, 1.95 * ancho / ancho)
    cam.data.ortho_scale = max(ancho, 1.95)
    cam.location = ((len(objs) - 1) * paso / 2, -8, 0.95)
    cam.rotation_euler = (math.pi / 2, 0, 0)
    escena.camera = cam
    escena.render.resolution_x = 900 if ancho >= 1.95 else int(900 * ancho / 1.95)
    escena.render.resolution_x = int(520 * len(objs))
    escena.render.resolution_y = int(520 * len(objs) * 1.95 / cam.data.ortho_scale)
    escena.render.filepath = ruta
    bpy.ops.render.render(write_still=True)
    for o in nuevos:
        bpy.data.objects.remove(o, do_unlink=True)
    for k in todas:
        k.value = 0.0


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(PRENDAS)
    objs = []
    for ident in args:
        aj = PRENDAS[ident]
        print("prenda", ident)
        o = patron(ident, aj["caras"])
        print(f"  quads: {len(o.data.vertices)} vertices, {len(o.data.polygons)} caras")
        simular(o, aj)
        acabar(o, aj["grosor"])
        tri, bari, desp = atar(o)
        n = formas(o, tri, bari, desp, aj.get("caida"))
        o.data.materials.append(material("prenda_" + ident, aj["color"]))
        print(f"  final: {len(o.data.vertices)} vertices, {len(o.data.polygons)} caras, {n} formas")
        objs.append(o)
    cuerpo.modifiers.remove(cuerpo.modifiers["choque"])
    for vista in ("frente", "lado", "atras"):
        hoja(objs, os.path.join(AQUI, f"modelo_{vista}.png"), vista)
    complexion = {"femenino": 1.0, "pecho_mas_f": 0.8, "cadera_mas": 0.8, "robusta": 0.6, "cintura_menos": 0.5}
    hoja(objs, os.path.join(AQUI, "modelo_complexion.png"), "frente", complexion)
    hoja(objs, os.path.join(AQUI, "modelo_complexion_lado.png"), "lado", complexion)
    bpy.data.libraries.write(os.path.join(AQUI, "prendas.blend"), set(objs), fake_user=True)
    print("escrito prendas.blend")


main()
