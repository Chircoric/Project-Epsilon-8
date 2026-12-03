# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Animaciones de las maquinas de la cafeteria. Se ejecuta al final de cafeteria.py, sobre los objetos ya hechos.

Separa en objetos propios las piezas que se mueven (lamas de la cortina, pilas de los pozos con su plataforma y su
muelle, cubiertos y botones) con el pivote donde giran o se apoyan, y crea un clip por maquina en una pista NLA con
el nombre del clip, para que el exportador glTF (modo pistas NLA) saque una animacion con nombre por clip:

- `<quiosco>expendedora_<tipo>_entregar`: la racion avanza por la banda, aparta las lamas de plomo (que se
  balancean al volver) y queda en la bandeja.
- `<quiosco>molinillo_moler`: cae el chorro de molido y crece el monton en el portafiltro.
- `<quiosco>cafetera_g<n>_extraer`: dos chorros desde los picos del grupo n y la taza se llena.
- `<quiosco>dispensador_<tipo>_reponer`: al coger la pieza de arriba, el muelle sube la pila un paso.
- `<quiosco>dispensador_<cubierto>_dispensar`: se hunde el boton y cae un cubierto a la bandejita.

Las piezas que solo aparecen en la animacion (racion, taza, cafe, chorros) llevan `plantilla` = 1 y estan a escala 0
en reposo: el juego pone en su lugar el objeto de verdad al terminar.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

FPS = 30
YK = 43.0                                             # y de malla del fondo de los quioscos: y local + YK


def islas(me):
    """Componentes conexas de la malla: lista de conjuntos de indices de vertices."""
    padre = list(range(len(me.vertices)))

    def raiz(i):
        while padre[i] != i:
            padre[i] = padre[padre[i]]
            i = padre[i]
        return i
    for e in me.edges:
        a, b = raiz(e.vertices[0]), raiz(e.vertices[1])
        if a != b:
            padre[a] = b
    grupos = {}
    for i in range(len(me.vertices)):
        grupos.setdefault(raiz(i), set()).add(i)
    return list(grupos.values())


def centro(me, isla):
    s = Vector()
    for i in isla:
        s += me.vertices[i].co
    return s / len(isla)


def caja_isla(me, isla):
    xs = [me.vertices[i].co for i in isla]
    lo = Vector((min(v.x for v in xs), min(v.y for v in xs), min(v.z for v in xs)))
    hi = Vector((max(v.x for v in xs), max(v.y for v in xs), max(v.z for v in xs)))
    return lo, hi


def _borrar(ob, quedan):
    """Deja en la malla de ob solo los vertices de quedan (y sus caras)."""
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.index not in quedan], context="VERTS")
    bm.to_mesh(ob.data)
    bm.free()


def extraer(src, nombre, pred, pivote=None):
    """Saca de src a un objeto nuevo las islas que cumplen pred(centro, lo, hi). El pivote (coordenadas de malla) por
    defecto es el centro de la caja de lo extraido. Devuelve el objeto o None si no hay ninguna."""
    me = src.data
    sel = set()
    for isla in islas(me):
        lo, hi = caja_isla(me, isla)
        if pred(centro(me, isla), lo, hi):
            sel |= isla
    if not sel:
        return None
    ob = src.copy()
    ob.data = me.copy()
    ob.name = ob.data.name = nombre
    for c in src.users_collection:
        c.objects.link(ob)
    _borrar(ob, sel)
    _borrar(src, set(range(len(me.vertices))) - sel)
    if pivote is None:
        vs = [v.co for v in ob.data.vertices]
        lo = Vector((min(v.x for v in vs), min(v.y for v in vs), min(v.z for v in vs)))
        hi = Vector((max(v.x for v in vs), max(v.y for v in vs), max(v.z for v in vs)))
        pivote = (lo + hi) / 2
    pivote = Vector(pivote)
    ob.data.transform(Matrix.Translation(-pivote))
    ob.matrix_world = src.matrix_world @ Matrix.Translation(pivote)
    return ob


def malla(nombre, bm, mats, ref, pivote):
    """Objeto nuevo (plantilla) con la malla bm en coordenadas de malla, pivote en pivote, junto a ref."""
    bm.transform(Matrix.Translation(-Vector(pivote)))
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me)
    bm.free()
    for m in mats:
        me.materials.append(m)
    for p in me.polygons:
        p.use_smooth = True
    ob = bpy.data.objects.new(nombre, me)
    for c in ref.users_collection:
        c.objects.link(ob)
    ob.matrix_world = ref.matrix_world @ Matrix.Translation(pivote)
    return ob


def material(nombre, color, rugosidad=0.4):
    m = bpy.data.materials.get(nombre)
    if m is None:
        m = bpy.data.materials.new(nombre)
        m.use_nodes = True
        b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        b.inputs["Base Color"].default_value = (*color, 1.0)
        b.inputs["Roughness"].default_value = rugosidad
        m.diffuse_color = (*color, 1.0)
    return m


def clip(ob, nombre, claves, lineal=False):
    """Anima ob con claves {propiedad: [(fotograma, valor), ...]} (propiedades location, rotation_euler, scale; valor
    de 3 componentes), lo guarda en la pista NLA `nombre` y deja el objeto en reposo."""
    ad = ob.animation_data_create()
    act = bpy.data.actions.new(ob.name + "|" + nombre)
    ad.action = act
    reposo = {p: Vector(getattr(ob, p)) for p in claves}
    for prop, ks in claves.items():
        for f, v in ks:
            setattr(ob, prop, v)
            ob.keyframe_insert(prop, frame=f)
    try:
        curvas = act.fcurves
    except AttributeError:                              # Blender 4.4+: acciones por capas
        curvas = [fc for l in act.layers for s in l.strips for cb in s.channelbags for fc in cb.fcurves]
    if lineal:
        for fc in curvas:
            for k in fc.keyframe_points:
                k.interpolation = "LINEAR"
    tr = ad.nla_tracks.new()
    tr.name = nombre
    st = tr.strips.new(nombre, int(act.frame_range[0]), act)
    st.name = nombre
    tr.mute = True                                     # en la escena se ve el reposo; el exportador glTF las activa una a una
    ad.action = None
    for p, v in reposo.items():
        setattr(ob, p, v)
    ob["anim"] = nombre


def T(v):
    return Vector(v)


# ---------------------------------------------------------------- expendedoras

def anim_expendedora(pre, tipo):
    nm = pre + "expendedora_" + tipo
    cort = bpy.data.objects.get(nm + "_cortina_plomo")
    ent = bpy.data.objects.get(nm + "_entrega")
    if cort is None or ent is None:
        return
    W = cort.matrix_world
    Wi = W.inverted()
    pe = Wi @ ent.matrix_world.translation            # punto de entrega en coordenadas de malla
    me = cort.data
    lamas = sorted((caja_isla(me, i) for i in islas(me)), key=lambda c: c[0].x)
    yc = (lamas[0][0].y + lamas[0][1].y) / 2           # plano de la cortina
    ztop = lamas[0][1].z
    L = ztop - lamas[0][0].z
    clave = clip_nombre = nm + "_entregar"
    # racion plantilla: lata de pie o sobre tumbado, del color del primer menu
    bm = bmesh.new()
    if tipo == "latas":
        alto, fondo, ancho = 0.162, 0.11, 0.11
        bmesh.ops.create_cone(bm, cap_ends=True, segments=32, radius1=0.055, radius2=0.055, depth=alto,
                              matrix=Matrix.Translation((pe.x, pe.y, pe.z + alto / 2)))
        col = (0.75, 0.12, 0.05)
    else:
        alto, fondo, ancho = 0.05, 0.18, 0.25
        bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation((pe.x, pe.y, pe.z + alto / 2))
                              @ Matrix.Diagonal((ancho, fondo, alto, 1.0)))
        bmesh.ops.bevel(bm, geom=bm.edges[:], offset=0.012, segments=2, affect="EDGES")
        col = (0.95, 0.75, 0.45)
    rac = malla(nm + "_racion_plantilla", bm, [material("racion_" + tipo, col, 0.35)], cort, pe)
    rac["plantilla"] = 1
    rac["expende"] = tipo
    # recorrido: desde dentro de la maquina (tras la cortina) hasta la bandeja, a velocidad de banda
    ys = yc + 0.05 + fondo / 2
    v = 0.25 / FPS                                     # 0,25 m/s
    F = round((ys - pe.y) / v)
    base = rac.location.copy()
    def pos(f):
        return base + Vector((0, (ys - pe.y) - v * f, 0)) if f < F else base
    clip(rac, clave, {"location": [(0, pos(0)), (F, base), (F + 4, base)],
                      "scale": [(0, T((1, 1, 1))), (F + 4, T((1, 1, 1)))]}, lineal=True)
    rac.scale = (0, 0, 0)
    # lamas: las que toca la racion se apartan mientras pasa y luego se balancean hasta pararse
    ang = math.acos(max(-0.2, min(1.0, (L - alto - 0.01) / L)))
    f_in = round((ys - (yc + fondo / 2)) / v)          # el frente llega a la cortina
    f_up = round((ys - yc) / v)
    f_out = round((ys - (yc - fondo / 2)) / v)         # la trasera sale
    for k, (lo, hi) in enumerate(lamas):
        cx = (lo.x + hi.x) / 2
        d = abs(cx - pe.x) - ancho / 2
        fac = 1.0 if d < 0 else max(0.0, 0.45 - d / 0.25)    # las de al lado se mueven un poco por arrastre
        piv = Vector((cx, yc, ztop))
        la = extraer(cort, "%s_lama_%02d" % (nm, k), lambda c, a, b: abs(c.x - cx) < 1e-4 and abs(c.y - yc) < 0.01, piv)
        if la is None or fac == 0.0:
            continue
        a = -ang * fac
        r0 = la.rotation_euler.copy()
        R = lambda t: Vector((r0.x + t, r0.y, r0.z))
        clip(la, clave, {"rotation_euler": [(0, R(0)), (f_in, R(0)), (f_up, R(a)), (f_out, R(a)),
                                             (f_out + 6, R(-0.35 * a)), (f_out + 12, R(0.15 * a)),
                                             (f_out + 18, R(-0.05 * a)), (f_out + 24, R(0))]})
    if not cort.data.vertices:
        bpy.data.objects.remove(cort)


# ---------------------------------------------------------------- molinillo y cafetera

def chorro(nombre, ref, x, y, z0, z1, r, mat_):
    """Chorro vertical de z0 (arriba) a z1, con el pivote arriba (crece hacia abajo al escalar z)."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=10, radius1=r * 0.7, radius2=r, depth=z0 - z1,
                          matrix=Matrix.Translation((x, y, (z0 + z1) / 2)))
    ob = malla(nombre, bm, [mat_], ref, (x, y, z0))
    ob["plantilla"] = 1
    return ob


def anim_chorro(ob, clave, f0, f1, caida):
    """El chorro aparece en f0 y crece hasta abajo, dura hasta f1 y se corta: la cola cae caida metros."""
    l0 = ob.location.copy()
    clip(ob, clave, {"scale": [(f0, T((1, 1, 0.001))), (f0 + 4, T((1, 1, 1))), (f1, T((1, 1, 1))),
                               (f1 + 4, T((1, 1, 0.001)))],
                     "location": [(f0, l0), (f1, l0), (f1 + 4, l0 - Vector((0, 0, caida)))]}, lineal=True)
    ob.scale = (0, 0, 0)


def anim_molinillo(pre, ox):
    ref = bpy.data.objects.get(pre + "cafetera")
    if ref is None:
        return
    cx = 0.8 + ox
    clave = pre + "molinillo_moler"
    molido = material("cafe_molido", (0.12, 0.06, 0.03), 0.9)
    ch = chorro(pre + "molinillo_chorro", ref, cx, 6.495 + YK, 1.115, 1.075, 0.005, molido)
    anim_chorro(ch, clave, 6, 66, 0.035)
    bm = bmesh.new()
    perfil = [(0.0, 0.0), (0.036, 0.0), (0.03, 0.024), (0.0, 0.03)]
    rings = [[bm.verts.new((cx + r * math.cos(2 * math.pi * k / 20), 6.48 + YK + r * math.sin(2 * math.pi * k / 20), 1.066 + z))
              for k in range(20)] for r, z in perfil]
    for i in range(len(rings) - 1):
        for k in range(20):
            j = (k + 1) % 20
            bm.faces.new((rings[i][k], rings[i][j], rings[i + 1][j], rings[i + 1][k]))
    bmesh.ops.remove_doubles(bm, verts=rings[0] + rings[-1], dist=1e-6)
    mo = malla(pre + "molinillo_molido", bm, [molido], ref, (cx, 6.48 + YK, 1.066))
    mo["plantilla"] = 1
    clip(mo, clave, {"scale": [(0, T((0.3, 0.3, 0.001))), (10, T((0.4, 0.4, 0.05))), (66, T((1, 1, 1))), (70, T((1, 1, 1)))]})
    mo.scale = (0, 0, 0)


def anim_cafetera(pre, ox):
    ref = bpy.data.objects.get(pre + "cafetera")
    if ref is None:
        return
    cafe = material("cafe_liquido", (0.08, 0.035, 0.015), 0.15)
    crema = material("cafe_crema", (0.55, 0.33, 0.15), 0.3)
    porc = material("porcelana", (0.95, 0.94, 0.92), 0.15)
    for g, xg in enumerate((-0.5, -0.15, 0.2)):
        x = xg + ox
        clave = "%scafetera_g%d_extraer" % (pre, g)
        h, r, e, z = 0.065, 0.038, 0.0035, 0.995
        # taza plantilla (la pone el jugador) y el cafe que la llena
        bm = bmesh.new()
        perfil = [(0.0, 0.0), (r * 0.8, 0.0), (r, h), (r - e, h), (r * 0.8 - e, 0.008), (0.0, 0.008)]
        rings = [[bm.verts.new((x + pr * math.cos(2 * math.pi * k / 24), 6.42 + YK + pr * math.sin(2 * math.pi * k / 24), z + pz))
                  for k in range(24)] for pr, pz in perfil]
        for i in range(len(perfil) - 1):
            for k in range(24):
                j = (k + 1) % 24
                bm.faces.new((rings[i][k], rings[i][j], rings[i + 1][j], rings[i + 1][k]))
        bmesh.ops.remove_doubles(bm, verts=rings[0] + rings[-1], dist=1e-6)
        tz = malla("%scafetera_g%d_taza_plantilla" % (pre, g), bm, [porc], ref, (x, 6.42 + YK, z))
        tz["plantilla"] = 1
        F = 90
        clip(tz, clave, {"scale": [(0, T((1, 1, 1))), (F + 10, T((1, 1, 1)))]})
        tz.scale = (0, 0, 0)
        bm = bmesh.new()
        hl = h - 0.008
        rb, rt = r * 0.8 - e - 0.0005, r - e - 0.0005
        bmesh.ops.create_cone(bm, cap_ends=True, segments=24, radius1=rb, radius2=rt, depth=hl,
                              matrix=Matrix.Translation((x, 6.42 + YK, z + 0.008 + hl / 2)))
        for f in bm.faces:                             # la tapa de arriba es la crema
            f.material_index = 1 if f.calc_center_median().z > z + 0.008 + hl - 1e-4 else 0
        li = malla("%scafetera_g%d_cafe" % (pre, g), bm, [cafe, crema], ref, (x, 6.42 + YK, z + 0.008))
        li["plantilla"] = 1
        clip(li, clave, {"scale": [(8, T((0.85, 0.85, 0.001))), (F, T((0.97, 0.97, 0.8))), (F + 10, T((0.97, 0.97, 0.8)))]})
        li.scale = (0, 0, 0)
        for s, dx in enumerate((-0.015, 0.015)):
            ch = chorro("%scafetera_g%d_chorro_%d" % (pre, g, s), ref, x + dx, 6.44 + YK, 1.063, z + 0.01, 0.0022, cafe)
            anim_chorro(ch, clave, 4, F, 0.05)


# ---------------------------------------------------------------- dispensadores

POZOS = (("platos", -2.92, 0.145, 0.022), ("tazas", -2.54, 0.075, 0.065), ("vasos", -2.24, 0.055, 0.022))
Y_DISP = 6.64 + YK
ZP = 0.5                                              # plataforma con la pila llena
ZT = 0.94


def anim_dispensadores(pre, ox):
    pilas = {"platos": pre + "tazas", "tazas": pre + "tazas", "vasos": pre + "tarros"}
    for tipo, xl, r, paso in POZOS:
        x = xl + ox
        clave = "%sdispensador_%s_reponer" % (pre, tipo)
        cerca = lambda c, a, b, rr=r: (c.x - x) ** 2 + (c.y - Y_DISP) ** 2 < (rr * 0.5) ** 2
        movil = []
        src = bpy.data.objects.get(pilas[tipo])
        if src:
            ob = extraer(src, "%sdispensador_%s_pila" % (pre, tipo), lambda c, a, b: cerca(c, a, b) and a.z > ZP - 0.03 and b.z < ZT + 0.1,
                         (x, Y_DISP, ZP))
            if ob:
                movil.append(ob)
        neg = bpy.data.objects.get(pre + "cafetera_negro")
        if neg:
            ob = extraer(neg, "%sdispensador_%s_plataforma" % (pre, tipo),
                         lambda c, a, b: cerca(c, a, b) and abs(a.z - (ZP - 0.02)) < 0.003 and abs(b.z - ZP) < 0.003, (x, Y_DISP, ZP))
            if ob:
                movil.append(ob)
        arr = bpy.data.objects.get("%sdispensador_%s_arriba" % (pre, tipo))
        if arr:
            movil.append(arr)
        for ob in movil:
            l0 = ob.location.copy()
            baja = l0 - Vector((0, 0, paso))
            clip(ob, clave, {"location": [(0, baja), (3, baja), (13, l0 + Vector((0, 0, paso * 0.08))), (17, l0 - Vector((0, 0, paso * 0.03))), (20, l0)]})
        mu = bpy.data.objects.get(pre + "dispensador_muelles")
        if mu:
            m = extraer(mu, "%sdispensador_%s_muelle" % (pre, tipo), lambda c, a, b: cerca(c, a, b), (x, Y_DISP, 0.08))
            if m:
                Lm = ZP - 0.02 - 0.08
                s = (Lm - paso) / Lm
                S = lambda k: Vector((1, 1, k))
                clip(m, clave, {"scale": [(0, S(s)), (3, S(s)), (13, S(1 + 0.08 * paso / Lm)), (17, S(1 - 0.03 * paso / Lm)), (20, S(1))]})
    # cubiertos: cada uno el suyo, que sale por la boca y cae a la bandejita; el boton se hunde
    arr = bpy.data.objects.get(pre + "dispensador_cubiertos_arriba")
    neg = bpy.data.objects.get(pre + "cafetera_negro")
    tx0, ty0 = -3.14, 6.92 + YK
    for i, tipo in enumerate(("tenedor", "cuchillo", "cuchara")):
        cx = tx0 + 0.035 + 0.31 * i + 0.14 + ox
        clave = "%sdispensador_%s_dispensar" % (pre, tipo)
        if arr:
            cu = extraer(arr, "%sdispensador_%s_arriba" % (pre, tipo), lambda c, a, b: abs(c.x - cx) < 0.13)
            if cu:
                cu["dispensador"] = tipo
                cu["repone"] = 1
                l0 = cu.location.copy()
                r0 = cu.rotation_euler.copy()
                dy = ty0 + 0.03 - l0.y                 # empieza dentro de la torre, a la altura de la boca
                dz = 0.97 - l0.z
                P = lambda a, b: l0 + Vector((0, a, b))
                R = lambda t: Vector((r0.x + t, r0.y, r0.z))
                clip(cu, clave, {"location": [(0, P(dy, dz)), (4, P(dy, dz)), (9, P(dy * 0.35, dz * 0.5)), (13, P(0, 0.006)),
                                              (15, P(0, 0)), (17, P(0, 0.002)), (19, P(0, 0))],
                                 "rotation_euler": [(0, R(-0.5)), (4, R(-0.5)), (9, R(-0.25)), (13, R(0.03)), (15, R(0)), (19, R(0))]})
                cu.scale = (1, 1, 1)
        if neg:
            bo = extraer(neg, "%sdispensador_%s_boton" % (pre, tipo),
                         lambda c, a, b: abs(c.x - cx) < 0.002 and abs(c.z - 1.05) < 0.003 and abs(c.y - (ty0 - 0.006)) < 0.004)
            if bo:
                l0 = bo.location.copy()
                d = l0 + Vector((0, 0.008, 0))
                clip(bo, clave, {"location": [(0, l0), (2, d), (5, d), (8, l0)]})
    if arr and not arr.data.vertices:
        bpy.data.objects.remove(arr)


def main_anim(kioscos):
    for a in [a for a in bpy.data.actions if a.name.startswith("caf_k") and "|" in a.name and a.users == 0]:
        bpy.data.actions.remove(a)                     # acciones de una pasada anterior
    for n, ox in enumerate(kioscos):
        pre = "caf_k%d_" % n
        for tipo in ("latas", "sobres"):
            anim_expendedora(pre, tipo)
        anim_molinillo(pre, ox)
        anim_cafetera(pre, ox)
        anim_dispensadores(pre, ox)
    bpy.context.scene.render.fps = FPS
