# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Mete en avatar.blend los cuerpos de Tripo3D de todas las razas hibridas, macho y hembra:
#   cuerpo_<raza> (macho) y cuerpo_<raza>_h (hembra), mas sus ojos globo_/retina_/pupila_<raza>[_h].
# El felino macho (cuerpo_felino) NO se rehace: lleva la UV unica del pelaje y sus mapas; solo se le alisa
# en el sitio la ropa interior esculpida (sin tocar la topologia).
#
#   blender --background avatar.blend --python construir_cuerpos_tripo.py -- avatar.blend [raza ...]
#
# Cada cuerpo se escala por la altura de los ojos (no por la total, que cuenta orejas), se alinea el torso con
# el del felino, se alisan la ropa interior esculpida, el abdomen, el pecho, la entrepierna y el relieve de las
# piernas (y en la aviar, las plumas del cuello y el pecho), y se reduce a unos 26 000 triangulos. La zona de
# cada cara (manos, brazos, torso...) se guarda en el atributo "zona": los brazos se siguen desde la punta de
# los dedos por la malla, porque cada especie los trae en un angulo distinto. Es repetible.
import heapq
import os
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
sys.dont_write_bytecode = True
from uv_pelaje import uv_caja  # noqa: E402

SUELO = 0.029
ALTO_OJOS = 1.685          # la del felino
ZONAS = dict(zona_cabeza=1.53, zona_cuello=1.45, zona_cinturon=[0.954, 1.035], zona_piernas=0.99, zona_botas=0.135,
             zona_brazo_x=0.205, zona_munecas_z=1.04, zona_manos_min_z=0.75)
# El mismo orden que NOMBRES_ZONA de exportar_avatar.py
CABEZA, CUELLO, MANOS, BOTAS, CINTURON, PIERNAS, TORSO, BRAZOS = range(8)
TRIS_BASE = 150000         # primera reduccion, antes de alisar
TRIS_RESTO, TRIS_CARA, TRIS_MANOS = 12000, 10000, 4000

# Ojos medidos sobre las vistas de frente en rejilla (celdas de 600 px = 0,28 de la altura del modelo):
# (hoja, px, py del ojo de x>0, semiancho en px)
HOJA = {"canido": ("canino_cuerpo_macho", 356, 183, 16), "canido_h": ("canino_cuerpo_hembra", 955, 196, 18),
        "vulpino": ("vulpino_cuerpo_macho", 1561, 213, 21), "vulpino_h": ("vulpino_cuerpo_hembra", 370, 822, 21),
        "leporido": ("leporido_cuerpo_macho", 975, 1037, 17), "leporido_h": ("leporido_cuerpo_hembra", 1572, 1048, 17),
        "cervido": ("cervido_cuerpo_macho", 378, 148, 21), "cervido_h": ("cervido_cuerpo_hembra", 975, 160, 21),
        "ursido": ("ursido_cuerpo_macho", 1574, 123, 17), "ursido_h": ("ursido_cuerpo_hembra", 369, 720, 18),
        "aviar": ("aviar_cuerpo_macho", 969, 710, 22), "aviar_h": ("aviar_cuerpo_hembra", 1581, 728, 22),
        "saurio": ("sauria_cuerpo_macho", 450, 135, 38), "saurio_h": ("sauria_cuerpo_hembra", 1042, 147, 38),
        "roedor": ("roedor_grande_cuerpo_macho", 1576, 101, 14), "roedor_h": ("roedor_grande_cuerpo_hembra", 378, 727, 16),
        "tigre": ("tigre_cuerpo_macho", 963, 724, 18), "tigre_h": ("tigre_cuerpo_hembra", 1560, 732, 18),
        "leon": ("leon_cuerpo_macho", 365, 131, 19), "leon_h": ("leon_cuerpo_hembra", 962, 137, 19),
        "felino_h": ("felino_cuerpo_hembra", 1561, 179, 21), "cocodrilo": ("cocodrilo_cuerpo_hembraymacho", 398, 678, 19)}
PUPILA_RANURA = ("felino", "vulpino", "saurio", "cocodrilo")


def coords(me):
    P = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", P)
    return P.reshape(-1, 3).astype(np.float64)


def poner(me, P):
    me.vertices.foreach_set("co", P.astype(np.float32).ravel())
    me.update()


def aristas(me):
    e = np.empty(len(me.edges) * 2, dtype=np.int64)
    me.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    return np.concatenate([e[:, 0], e[:, 1]]), np.concatenate([e[:, 1], e[:, 0]])


def paso(x):
    x = np.clip(x, 0.0, 1.0)
    return x * x * (3 - 2 * x)


def caja(P, lo, hi, borde):
    """1 dentro de la caja, baja suave a 0 en `borde` metros por fuera."""
    d = np.maximum(np.maximum(np.array(lo) - P, P - np.array(hi)), 0.0).max(axis=1)
    return paso(1.0 - d / borde)


def alisar(P, ab, w, vueltas, taubin=False):
    a, b = ab
    grado = np.maximum(np.bincount(a, minlength=len(P)), 1)[:, None]
    activos = w > 1e-3
    usa = activos[a]
    a, b = a[usa], b[usa]
    for _ in range(vueltas):
        for f in ((0.6, -0.62) if taubin else (0.6,)):
            m = np.stack([np.bincount(a, weights=P[b, k], minlength=len(P)) for k in range(3)], axis=1) / grado
            P[activos] += ((m - P) * (w * f)[:, None])[activos]
    return P


def quitar_relieve(P, ab, w, vueltas):
    """Alisa fuerte y devuelve las formas grandes (alisando tambien lo quitado): se va el relieve fino
    (tirantes, bordes de la ropa) y se conserva el volumen."""
    S = alisar(P.copy(), ab, w, vueltas)
    D = alisar(P - S, ab, w, vueltas)
    return S + D


def alisar_cuerpo(P, ab, ident, yc, macho):
    X = np.abs(P[:, 0])
    A = np.stack([X, P[:, 1], P[:, 2]], axis=1)
    # Ropa interior esculpida (top, tirantes, braga), abdomen y espalda: Taubin quita el relieve sin encoger.
    P = alisar(P, ab, caja(A, (0, -9, 0.80), (0.20, 9, 1.47), 0.04), 160, taubin=True)
    if not macho:
        for _ in range(2):
            P = quitar_relieve(P, ab, caja(A, (0, -9, 0.84), (0.23, 9, 1.52), 0.035), 90)
    P = alisar(P, ab, caja(A, (0, -9, 0.84), (0.19, 9, 1.07), 0.04), 25)                # cintura de la braga
    P = alisar(P, ab, caja(A, (0, -9, 0.82), (0.075, yc, 0.95), 0.035), 120)            # entrepierna
    P = alisar(P, ab, caja(A, (0, -9, 1.20), (0.17, yc - 0.04, 1.37), 0.04), 40 if macho else 18)  # pecho
    P = alisar(P, ab, caja(A, (0, -9, 0.16), (0.30, 9, 0.80), 0.04), 12)                # grano de las piernas
    if ident.startswith("aviar"):
        # Plumas del cuello, el pecho y la espalda: quedan solo las de la cabeza.
        P = alisar(P, ab, caja(A, (0, -9, 1.27), (0.20, 9, 1.55), 0.045), 350)
        P = alisar(P, ab, caja(A, (0, -9, 1.27), (0.20, 9, 1.55), 0.045), 120, taubin=True)
    return P


def triangulos(me):
    return sum(len(p.vertices) - 2 for p in me.polygons)


def reducir(obj, objetivo, mascara=None):
    grupo = None
    if mascara is not None:
        grupo = obj.vertex_groups.new(name="reducir")
        grupo.add([int(i) for i in np.nonzero(mascara)[0]], 1.0, "REPLACE")
    mod = obj.modifiers.new("reducir", "DECIMATE")
    mod.ratio = min(1.0, objetivo / triangulos(obj.data))
    mod.use_collapse_triangulate = True
    if grupo:
        mod.vertex_group = grupo.name
    nueva = bpy.data.meshes.new_from_object(obj.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    obj.modifiers.remove(mod)
    obj.vertex_groups.clear()
    viejo = obj.data
    obj.data = nueva
    bpy.data.meshes.remove(viejo)
    return nueva


def brazos(me, yc):
    """Por vertice: (es del brazo, distancia a la punta de los dedos a lo largo del eje del brazo)."""
    P = coords(me)
    a, b = aristas(me)
    orden = np.argsort(a, kind="stable")
    ini = np.searchsorted(a[orden], np.arange(len(P) + 1))
    vec = b[orden]
    brazo = np.zeros(len(P), bool)
    punta = np.full(len(P), 9.0)
    for lado in (1, -1):
        cand = np.where((P[:, 0] * lado > 0.2) & (P[:, 2] < 1.15) & (P[:, 2] > 0.5))[0]
        t = cand[np.argmax(P[cand, 0] * lado)]
        T = P[t]
        S = np.array((0.19 * lado, yc, 1.40))
        L = np.linalg.norm(S - T)
        eje = (S - T) / L
        dist = {int(t): 0.0}
        cola = [(0.0, int(t))]
        while cola:
            d, v = heapq.heappop(cola)
            if d > dist[v] or d > L * 1.12:
                continue
            for u in vec[ini[v]:ini[v + 1]]:
                nd = d + float(np.linalg.norm(P[u] - P[v]))
                if nd < dist.get(int(u), 9.0):
                    dist[int(u)] = nd
                    heapq.heappush(cola, (nd, int(u)))
        ids = np.array([v for v, d in dist.items() if d <= L * 1.12])
        h = (P[ids] - T) @ eje
        # Cerca del eje del brazo, o bien apartado del tronco (el codo): los costados no cuentan.
        radio = np.linalg.norm(P[ids] - T - h[:, None] * eje, axis=1)
        ok = ids[(h <= L) & ((radio < 0.13) | (P[ids, 0] * lado > 0.27)) & (P[ids, 0] * lado > 0.10)]
        brazo[ok] = True
        punta[ok] = (P[ok] - T) @ eje
    return brazo, punta


def cortar_zonas(me, yc):
    """Parte las caras en los limites de las zonas (cintura, tobillos, cuello y munecas), para que los cambios
    de color de la ropa salgan rectos y no en dientes de sierra."""
    brazo, punta = brazos(me, yc)
    P = coords(me)
    bm = bmesh.new()
    bm.from_mesh(me)
    munecas = []
    for lado in (1, -1):
        s = np.where(brazo & (P[:, 0] * lado > 0) & (np.abs(punta - 0.19) < 0.012))[0]
        t = np.where(brazo & (P[:, 0] * lado > 0) & (punta < 0.03))[0]
        if len(s) and len(t):
            c = Vector(P[s].mean(axis=0))
            munecas.append((c, (c - Vector(P[t].mean(axis=0))).normalized()))
    es_brazo = {v.index for v in bm.verts if brazo[v.index]}
    marca = bm.verts.layers.int.new("brazo")
    for v in bm.verts:
        v[marca] = int(v.index in es_brazo)

    def corte(co, no, caras):
        geom = set(caras)
        for f in caras:
            geom.update(f.edges)
            geom.update(f.verts)
        bmesh.ops.bisect_plane(bm, geom=list(geom), plane_co=co, plane_no=no)

    for z in (ZONAS["zona_botas"], *ZONAS["zona_cinturon"], ZONAS["zona_piernas"], ZONAS["zona_cuello"], ZONAS["zona_cabeza"]):
        corte((0, 0, z), (0, 0, 1), [f for f in bm.faces if not any(v[marca] for v in f.verts)])
    for c, n in munecas:
        corte(c, n, [f for f in bm.faces if all(v[marca] for v in f.verts) and (f.calc_center_median() - c).length < 0.09])
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
    bm.verts.layers.int.remove(marca)
    bm.to_mesh(me)
    bm.free()
    me.update()


def terminar(obj, yc):
    """Los cortes entre zonas, la UV del pelaje y la zona de cada cara."""
    me = obj.data
    cortar_zonas(me, yc)
    for p in me.polygons:
        p.use_smooth = True
    uv_caja(me)
    for capa in [c for c in me.uv_layers if c.name != "pelaje"]:
        me.uv_layers.remove(capa)
    at = me.attributes.get("zona") or me.attributes.new("zona", "INT", "FACE")
    at.data.foreach_set("value", zonas_de_caras(me, yc))


def zonas_de_caras(me, yc):
    brazo, punta = brazos(me, yc)
    P = coords(me)
    z = []
    for p in me.polygons:
        v = list(p.vertices)
        c = P[v].mean(axis=0)
        en_brazo = brazo[v].sum() >= 2
        if en_brazo and punta[v].mean() < 0.19:
            k = MANOS
        elif en_brazo:
            k = BRAZOS
        elif c[2] >= ZONAS["zona_cabeza"]:
            k = CABEZA
        elif c[2] >= ZONAS["zona_cuello"]:
            k = CUELLO
        elif c[2] < ZONAS["zona_botas"]:
            k = BOTAS
        elif ZONAS["zona_cinturon"][0] <= c[2] < ZONAS["zona_cinturon"][1]:
            k = CINTURON
        elif c[2] < ZONAS["zona_piernas"]:
            k = PIERNAS
        else:
            k = TORSO
        z.append(k)
    return z


def coleccion(nombre):
    col = bpy.data.collections.get(nombre) or bpy.data.collections.new(nombre)
    if col.name not in bpy.context.scene.collection.children:
        bpy.context.scene.collection.children.link(col)
    return col


def quitar(nombre):
    for o in list(bpy.data.objects):
        if o.name == nombre or o.name.startswith(nombre + "."):
            me = o.data
            bpy.data.objects.remove(o)
            if me.users == 0:
                bpy.data.meshes.remove(me)


def malla(nombre, V, F, col):
    quitar(nombre)
    me = bpy.data.meshes.new(nombre)
    me.from_pydata([tuple(v) for v in V], [], F)
    me.update()
    for p in me.polygons:
        p.use_smooth = True
    ob = bpy.data.objects.new(nombre, me)
    coleccion(col).objects.link(ob)
    return ob


def centro_torso(P):
    s = (np.abs(P[:, 0]) < 0.08) & (P[:, 2] > 1.18) & (P[:, 2] < 1.28)
    return 0.5 * (P[s, 1].min() + P[s, 1].max())


def pompon(obj):
    """La cola de la liebre hembra: sale como la pieza cola_leporida (la llevan los dos) y se quita del cuerpo."""
    me = obj.data
    P = coords(me)
    s = (np.abs(P[:, 0]) < 0.05) & (P[:, 2] > 0.85) & (P[:, 2] < 1.15)
    i = np.where(s)[0][np.argmax(P[s, 1])]
    punta = P[i]
    centro = punta - (0.0, 0.055, 0.0)
    centro[0] = 0.0
    d = np.linalg.norm(P - centro, axis=1)
    sel = (d < 0.085) & (P[:, 1] > centro[1] - 0.03)
    caras = [list(p.vertices) for p in me.polygons if all(sel[v] for v in p.vertices)]
    usados = sorted({v for f in caras for v in f})
    nuevo = {v: k for k, v in enumerate(usados)}
    malla("cola_leporida", P[usados], [[nuevo[v] for v in f] for f in caras], "colas")
    # En el cuerpo, la zona se relaja con el borde quieto hasta quedar lisa.
    P = alisar(P, aristas(me), (sel & (d < 0.08)).astype(float), 2500)
    poner(me, P)
    print("  pompon: centro", np.round(centro, 3), len(caras), "caras")


def ojos(obj, ident, ex, ez, rx):
    """Los ojos como casquetes pegados a la superficie esculpida: blanco, iris y pupila."""
    me = obj.data
    bvh = BVHTree.FromPolygons([v.co.copy() for v in me.vertices], [list(p.vertices) for p in me.polygons])
    raza = ident.split("_")[0]
    grande = raza in ("saurio", "cervido", "leporido", "aviar")
    ry = rx * (0.90 if raza == "saurio" else 0.72 if grande else 0.52)
    ri = min(ry * (1.05 if grande else 1.0), rx * 0.75)
    pu = (ri * 0.16, ri * 0.78) if raza in PUPILA_RANURA else (ri * 0.45, ri * 0.45)
    for pieza, sx, sz, alza in (("globo", rx, ry, 0.0012), ("retina", ri, ri, 0.0019), ("pupila", pu[0], pu[1], 0.0026)):
        V, F = [], []
        for lado in (1, -1):
            n, m, base = 28, 6, len(V)
            for k in range(m + 1):
                for i in range(n if k else 1):
                    t = 2 * np.pi * i / n
                    du, dv = sx * k / m * np.cos(t), sz * k / m * np.sin(t)
                    # el iris y la pupila no se salen del parpado
                    dv = max(-ry, min(ry, dv))
                    o = Vector((lado * ex + du, -3.0, ez + dv))
                    hit, nor, _, _ = bvh.ray_cast(o, Vector((0, 1, 0)))
                    if hit is None:
                        hit, nor, _, _ = bvh.find_nearest(Vector((o.x, obj["ojo_y"], o.z)))
                    V.append(hit + Vector((0, -alza, 0)))
            def v(k, i):
                return base if k == 0 else base + 1 + (k - 1) * n + i % n
            for k in range(m):
                for i in range(n):
                    f = [v(k, i), v(k + 1, i), v(k + 1, i + 1)] + ([v(k, i + 1)] if k else [])
                    F.append(f)   # mirando a -Y
        ob = malla(f"{pieza}_{ident}", V, F, "rostro")
        ob.data.calc_loop_triangles()
        if sum(p.normal.y for p in ob.data.polygons) > 0:
            ob.data.flip_normals()


def interior(ident):
    """La ropa interior de cada cuerpo: las caras de la franja de la cadera (y del pecho en las hembras),
    cortadas por planos y separadas 4 mm de la piel. Sale como la pieza interior_<ident>."""
    obj = bpy.data.objects["cuerpo_" + ident]
    me = obj.data
    z = me.attributes.get("zona")
    franjas = [(0.855, 1.015)] + ([(1.232, 1.358)] if ident.endswith("_h") else [])
    V, F = [], []
    for z0, z1 in franjas:
        bm = bmesh.new()
        bm.from_mesh(me)
        bm.faces.ensure_lookup_table()
        fuera = []
        for f in bm.faces:
            c = f.calc_center_median()
            brazo = abs(c.x) > 0.19 and z.data[f.index].value in (MANOS, BRAZOS) if z else abs(c.x) > ZONAS["zona_brazo_x"]
            if brazo or c.z < z0 - 0.06 or c.z > z1 + 0.06:
                fuera.append(f)
        bmesh.ops.delete(bm, geom=fuera, context="FACES")
        for co, no in ((z0, -1), (z1, 1)):
            bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, co), plane_no=(0, 0, no), clear_outer=True)
        bm.normal_update()
        bm.verts.index_update()
        base = len(V)
        usados = [v for v in bm.verts if v.link_faces]
        n = {v: base + k for k, v in enumerate(usados)}
        V += [v.co + v.normal * 0.004 for v in usados]
        F += [[n[v] for v in f.verts] for f in bm.faces]
        bm.free()
    malla("interior_" + ident, V, F, "equipo")


def construir(ident, yc_felino):
    archivo, px, py, rpx = HOJA[ident]
    nombre = "cuerpo_" + ident
    quitar(nombre)
    antes = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(AQUI, "referencias", archivo + ".glb"))
    nuevos = [o for o in bpy.data.objects if o not in antes]
    obj = [o for o in nuevos if o.type == "MESH"][0]
    mw = obj.matrix_world.copy()
    obj.parent = None
    obj.matrix_world.identity()
    obj.data.transform(mw)
    for o in nuevos:
        if o != obj:
            bpy.data.objects.remove(o)
    materiales = list(obj.data.materials)
    obj.data.materials.clear()
    for mat in materiales:
        if mat and mat.users == 0:
            for n in (mat.node_tree.nodes if mat.node_tree else []):
                if n.type == "TEX_IMAGE" and n.image:
                    img = n.image
                    n.image = None
                    if img.users == 0:
                        bpy.data.images.remove(img)
            bpy.data.materials.remove(mat)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bm.to_mesh(obj.data)
    bm.free()
    bpy.context.view_layer.objects.active = obj
    coleccion("cuerpo_raza").objects.link(obj)
    for c in list(obj.users_collection):
        if c.name != "cuerpo_raza":
            c.objects.unlink(obj)
    me = reducir(obj, TRIS_BASE)

    # Escala por la altura de los ojos y torso alineado con el del felino.
    P = coords(me)
    z0 = P[:, 2].min()
    H = P[:, 2].max() - z0
    col, fil = px // 600, py // 600
    fx = (px - col * 600 - 300) / 600 * 0.28
    fz = 1.0 - (py - fil * 600) / 600 * 0.28
    s = (ALTO_OJOS - SUELO) / (fz * H)
    P[:, 2] -= z0
    P *= s
    P[:, 2] += SUELO
    P[:, 1] += yc_felino - centro_torso(P)
    ex, ez, rx = fx * H * s, ALTO_OJOS, rpx / 600 * 0.28 * H * s
    P = alisar_cuerpo(P, aristas(me), ident, yc_felino, macho=not ident.endswith("_h"))
    poner(me, P)
    if ident == "leporido_h":
        pompon(obj)
        me = obj.data

    def protegido(me):
        P = coords(me)
        brazo, punta = brazos(me, yc_felino)
        return (P[:, 2] >= ZONAS["zona_cabeza"] - 0.02) | (brazo & (punta < 0.19))

    prot = protegido(me)
    fijo = sum(len(p.vertices) - 2 for p in me.polygons if all(prot[v] for v in p.vertices))
    me = reducir(obj, fijo + TRIS_RESTO, ~prot)
    prot = protegido(me)
    resto = sum(len(p.vertices) - 2 for p in me.polygons if not any(prot[v] for v in p.vertices))
    me = reducir(obj, resto + TRIS_CARA + TRIS_MANOS, prot)

    obj.name = me.name = nombre
    terminar(obj, yc_felino)
    for k, v in ZONAS.items():
        obj[k] = v
    Q = coords(me)
    hit = BVHTree.FromPolygons([v.co.copy() for v in me.vertices], [list(p.vertices) for p in me.polygons]).ray_cast(Vector((ex, -3, ez)), Vector((0, 1, 0)))[0]
    obj["ojo_y"] = hit.y if hit else yc_felino - 0.1
    ojos(obj, ident, ex, ez, rx)
    cuenta = np.bincount([d.value for d in me.attributes["zona"].data], minlength=8)
    print(f"{nombre}: {triangulos(me)} t, alto {Q[:, 2].max():.2f}, zonas {list(cuenta)}", flush=True)


def main():
    a = sys.argv[sys.argv.index("--") + 1:]
    salida, razas = a[0], a[1:] or list(HOJA)
    felino = bpy.data.objects["cuerpo_felino"]
    me = felino.data
    P = coords(me)
    yc = centro_torso(P)
    if not felino.get("alisada_ropa"):
        A = np.stack([np.abs(P[:, 0]), P[:, 1], P[:, 2]], axis=1)
        P = alisar(P, aristas(me), caja(A, (0, -9, 0.84), (0.18, 9, 1.05), 0.035), 20, taubin=True)
        P = alisar(P, aristas(me), caja(A, (0, -9, 0.82), (0.07, yc, 0.95), 0.035), 10)
        poner(me, P)
        felino["alisada_ropa"] = 1
    solo_interior = razas == ["interior"]
    for ident in [] if solo_interior else razas:
        construir(ident, yc)
    for ident in ["felino"] + (list(HOJA) if solo_interior else razas):
        interior(ident)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(salida))
    print("guardado", salida)


if __name__ == "__main__":
    main()
