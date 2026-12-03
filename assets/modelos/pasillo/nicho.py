# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Nicho con consola en la pared de estribor del pasillo acolchado (estilo v2).

Se ejecuta dentro de Blender con pasillo_prototipo.blend abierto. Crea la coleccion `nicho`, en x = 28, con tres
modulos: uno normal, el del nicho y otro normal que lo cierra.

El nicho ocupa el vano entero de su modulo, entre dos cuadernas, que hacen de jambas y tapan los cortes:
- En estribor, casco, cojines, vivos y zocalo se cortan en y = 0,15 (detras de la cuaderna) y por debajo de
  Z_DINTEL. Lo de arriba se queda: la pared sigue por encima del nicho.
- Un dintel acolchado (acero de 25 cm y parachoques, como una cuaderna tumbada) corre por la pared de una cuaderna a
  la otra y tapa el corte de los cojines.
- La capsula: un hueco de esquinas redondeadas, de FONDO_X de fondo, cortado por delante por un plano inclinado que
  nunca sobresale de la cara de las cuadernas. Suelo de goma, lampara con marco en el techo.
- La consola: pupitre redondeado con la tapa inclinada hacia el pasillo, pantalla en la tapa, filas de botones con
  luz, y una pantalla vertical en el fondo, con marco.
- Cajas de choque toscas `choque_nicho_*` en `choques`.

Volver a ejecutarlo rehace la coleccion.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

LIB = bpy.path.abspath("//pasillo_lib.py")
exec(compile(open(LIB, encoding="utf-8").read(), LIB, "exec"))

PASO = 2.0
ORIGEN = Vector((28.0, 0.0, 0.0))
Y_NICHO = PASO                     # el modulo del nicho es el segundo (y de 2 a 4)
Z_DINTEL = 2.30                    # techo del nicho
FONDO_X = 2.90                     # pared del fondo
HUECO_Y = (0.25, 2.0)              # de la cara de una cuaderna de acero a la de la otra (en el modulo)
R_CAPSULA = 0.14                   # radio de las esquinas de la capsula
CAPSULA_Y = (0.252, 1.998)         # de la cara de acero de una cuaderna a la de la otra (2 mm fuera)
PIEZAS_CORTADAS = ("casco", "cojines", "cojines_vivos", "zocalo", "zocalo_vivos", "cojines_mant", "cojines_mant_vivos",
                   "trampilla", "trampilla_marco", "trampilla_herrajes", "trampilla_rotulo")

T = Matrix.Translation
PROPS = ("width", "segments", "limit_method", "angle_limit", "harden_normals", "keep_sharp", "profile",
         "levels", "render_levels", "mode", "weight", "thickness")


def M(n):
    return bpy.data.materials[n]


def preparar():
    col = bpy.data.collections.get("nicho")
    if col:
        for o in list(col.objects):
            bpy.data.objects.remove(o)
    else:
        col = bpy.data.collections.new("nicho")
        bpy.context.scene.collection.children.link(col)
    for o in list(bpy.data.collections["choques"].objects):
        if o.name.startswith("choque_nicho"):
            bpy.data.objects.remove(o)
    for me in list(bpy.data.meshes):
        if me.name.startswith("nicho_corte_") and me.users == 0:
            bpy.data.meshes.remove(me)
    return col


COL = preparar()


def modulo0():
    return [o for o in bpy.data.objects if (o.name.endswith("_0") or o.name.endswith("_0_b")) and o.type == "MESH"
            and o.users_collection and o.users_collection[0].name == "pasillo_prototipo"]


def base_de(o):
    return o.name[:-2] if o.name.endswith("_0") else o.name[:-4]


def copia(nombre, src, matriz, malla=None):
    o = bpy.data.objects.new(nombre, malla or src.data)
    COL.objects.link(o)
    o.matrix_world = matriz
    for m in src.modifiers:
        nm = o.modifiers.new(m.name, m.type)
        for p in PROPS:
            if hasattr(m, p):
                try:
                    setattr(nm, p, getattr(m, p))
                except Exception:
                    pass
    return o


def pieza(nombre, bm, mats, bisel=0.0, seg=3, suave=True):
    o = objeto(nombre, bm, mats, COL, bisel=bisel, segmentos=seg, suave=suave)
    o.matrix_world = T(ORIGEN) @ T((0, Y_NICHO, 0))
    return o


def caja_choque(nombre, lo, hi):
    col = bpy.data.collections["choques"]
    bm = bmesh.new()
    caja(bm, lo, hi)
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(nombre, me)
    col.objects.link(o)
    o.matrix_world = T(ORIGEN) @ T((0, Y_NICHO, 0))
    mat = bpy.data.materials.get("choque")
    if mat:
        me.materials.append(mat)
    o.display_type = "WIRE"
    o.hide_render = True


# ============================================================================================ la pared
def pared(z):
    """Punto de la pared de estribor a la altura z: (x, normal hacia dentro en xz)."""
    if z <= 0.382:
        s = z / 0.382
        return 1.95 - 0.107 * s, Vector((-1.0, 0.28)).normalized()
    lo, hi = -35.0, 90.0
    for _ in range(40):
        mid = (lo + hi) / 2
        if elipse(mid)[0].y < z:
            lo = mid
        else:
            hi = mid
    p, n = elipse((lo + hi) / 2)
    return p.x, n


def cortar(bm, co, no):
    """Corta y se queda con lo que hay hacia no; tapa el corte."""
    geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
    ret = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=co, plane_no=no, dist=1e-5, clear_inner=True)
    corte = [e for e in ret["geom_cut"] if isinstance(e, bmesh.types.BMEdge) and e.is_valid and e.is_boundary]
    if corte:
        try:
            bmesh.ops.holes_fill(bm, edges=corte, sides=0)
        except Exception:
            pass


def malla_cortada(src):
    """La pieza de estribor sin el hueco: se queda lo de y < 0,15 y, del resto, lo de encima del dintel."""
    a = bmesh.new()
    a.from_mesh(src.data)
    cortar(a, (0, 0.15, 0), (0, -1, 0))
    b = bmesh.new()
    b.from_mesh(src.data)
    cortar(b, (0, 0.15, 0), (0, 1, 0))
    cortar(b, (0, 0, Z_DINTEL + 0.12), (0, 0, 1))
    me = bpy.data.meshes.new("nicho_corte_" + src.name)
    tmp = bpy.data.meshes.new("_tmp")
    b.to_mesh(tmp)
    b.free()
    a.from_mesh(tmp)
    bpy.data.meshes.remove(tmp)
    a.to_mesh(me)
    a.free()
    for m in src.data.materials:
        me.materials.append(m)
    return me


def modulos():
    for k in range(3):
        for src in modulo0():
            base = base_de(src)
            m = T(ORIGEN) @ T((0, k * PASO, 0)) @ src.matrix_world
            if k == 1 and not src.name.endswith("_b") and base in PIEZAS_CORTADAS:
                copia("nicho_m%d_%s" % (k, src.name), src, m, malla_cortada(src))
            else:
                copia("nicho_m%d_%s" % (k, src.name), src, m)
    for nm in ("cuaderna_0", "cuaderna_parachoques_0"):          # cierre
        src = bpy.data.objects[nm]
        copia("nicho_%s_fin" % nm[:-2], src, T(ORIGEN) @ T((0, 3 * PASO, 0)) @ src.matrix_world)
    for k in range(3):
        for suf, srcn, z in (("luz", "prueba_luz_0", 3.15), ("relleno", "prueba_techo_0", 2.6)):
            s = bpy.data.objects.get(srcn)
            if s:
                o = bpy.data.objects.new("nicho_%s_%d" % (suf, k), s.data)
                COL.objects.link(o)
                o.location = ORIGEN + Vector((0, (k + 0.5) * PASO, z))


# ============================================================================================ dintel
def dintel():
    """Cuaderna tumbada sobre el hueco: acero de 25 cm pegado a la pared y su parachoques, de cuaderna a cuaderna."""
    y0, y1 = HUECO_Y
    # seccion en xz: la pared de Z_DINTEL a Z_DINTEL + 0,25, desplazada 17 cm hacia dentro
    zs = [Z_DINTEL + 0.25 * k / 6 for k in range(7)]
    espalda = [(pared(z)[0], z) for z in zs]
    frente = []
    for z in reversed(zs):
        x, n = pared(z)
        frente.append((x + n.x * 0.17, z + n.y * 0.17))
    bc = bmesh.new()
    extruir_perfil(bc, [Vector(p) for p in espalda + frente], y0, y1)
    pieza("nicho_dintel", bc, M("estructura_calida"), bisel=0.02, seg=3)
    # parachoques: superelipse de 35 cm por delante del acero, centrada en el dintel
    zc = Z_DINTEL + 0.125
    x, n = pared(zc)
    t = Vector((-n.y, n.x))                       # tangente a la pared en xz (hacia arriba)
    if t.y < 0:
        t = -t
    B = Vector((x, zc)) + n * 0.17
    pe, fondo, nu = 2.4, 0.30, 16
    perfil = []
    for j in range(nu + 1):
        s = -1 + 2 * j / nu
        h = (1 - abs(s) ** pe) ** (1 / pe)
        perfil.append(B + t * (s * 0.175) + n * (fondo * h))
    bp = bmesh.new()
    extruir_perfil(bp, perfil, y0 + 0.05, y1 - 0.05)
    pieza("nicho_dintel_parachoques", bp, M("vivo_cuero"))


# ============================================================================================ capsula
def rect_redondo(a0, a1, b0, b1, r, n=6):
    pts = []
    for (ca, cb, g0) in ((a1 - r, b0 + r, -90), (a1 - r, b1 - r, 0), (a0 + r, b1 - r, 90), (a0 + r, b0 + r, 180)):
        for k in range(n + 1):
            g = math.radians(g0 + 90 * k / n)
            pts.append((ca + r * math.cos(g), cb + r * math.sin(g)))
    return pts


def capsula():
    """El hueco: perfil redondeado (y, z) barrido en x hasta el fondo, con el fondo redondeado.
    - De lado va de la cara de acero de una cuaderna a la de la otra (CAPSULA_Y): sin rendija con ellas. No toca
      los parachoques, que empiezan 17 cm por delante de la pared.
    - Su borde de delante sigue la curva de la pared, 15 cm por delante de ella: queda detras del acero de las
      cuadernas (que sobresale 17 cm) y no asoma por delante de los parachoques."""
    y0, y1 = CAPSULA_Y
    base = rect_redondo(y0, y1, 0.0, Z_DINTEL, R_CAPSULA)
    perfil = []                                    # los lados rectos, partidos cada 10 cm: el borde sigue la pared
    for i in range(len(base)):
        (ya, za), (yb, zb) = base[i], base[(i + 1) % len(base)]
        m = max(1, int(math.hypot(yb - ya, zb - za) / 0.1))
        perfil += [(ya + (yb - ya) * k / m, za + (zb - za) * k / m) for k in range(m)]
    bm = bmesh.new()
    n = len(perfil)
    xs = [None, FONDO_X - R_CAPSULA] + [FONDO_X - R_CAPSULA + R_CAPSULA * math.sin(math.radians(90 * k / 6)) for k in range(1, 7)]
    filas = []
    for i, x in enumerate(xs):
        enc = 0.0 if i < 2 else R_CAPSULA * (1 - math.cos(math.radians(90 * (i - 1) / 6)))
        fila = []
        for (y, z) in perfil:
            # el fondo se redondea encogiendo el perfil hacia su centro
            cy, cz = (y0 + y1) / 2, Z_DINTEL / 2
            dy, dz = y - cy, z - cz
            ky = max(0.0, 1 - enc / max(1e-6, abs(dy))) if abs(dy) > 1e-6 else 1
            kz = max(0.0, 1 - enc / max(1e-6, abs(dz))) if abs(dz) > 1e-6 else 1
            xx = pared(z)[0] - 0.15 if x is None else x
            fila.append(bm.verts.new((xx, cy + dy * ky, cz + dz * kz)))
        filas.append(fila)
    for i in range(len(filas) - 1):
        a, b = filas[i], filas[i + 1]
        for j in range(n):
            bm.faces.new((a[j], b[j], b[(j + 1) % n], a[(j + 1) % n]))
    bm.faces.new(filas[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    xw = pared(Z_DINTEL)[0]
    bmesh.ops.reverse_faces(bm, faces=bm.faces)           # se ve desde dentro
    o = pieza("nicho_capsula", bm, M("cojin_carne"))
    o.modifiers.new("grosor", "SOLIDIFY").thickness = 0.03
    # suelo de goma estriada, de la rejilla al fondo
    bg = bmesh.new()
    caja(bg, (1.645, y0 + 0.03, 0.0), (FONDO_X - 0.08, y1 - 0.03, 0.012))
    k = 1.70
    while k < FONDO_X - 0.12:
        caja(bg, (k, y0 + 0.06, 0.012), (k + 0.02, y1 - 0.06, 0.016))
        k += 0.05
    pieza("nicho_suelo", bg, M("goma_calida"), bisel=0.003, seg=1)
    # lampara del techo con marco de cuatro lados
    bl, bmc = bmesh.new(), bmesh.new()
    lx0, lx1, ly0, ly1 = xw + 0.12, FONDO_X - 0.25, y0 + 0.3, y1 - 0.3
    caja(bl, (lx0, ly0, Z_DINTEL - 0.012), (lx1, ly1, Z_DINTEL - 0.004))
    for (a, b) in (((lx0 - 0.03, ly0 - 0.03), (lx1 + 0.03, ly0)), ((lx0 - 0.03, ly1), (lx1 + 0.03, ly1 + 0.03)),
                   ((lx0 - 0.03, ly0), (lx0, ly1)), ((lx1, ly0), (lx1 + 0.03, ly1))):
        caja(bmc, (a[0], a[1], Z_DINTEL - 0.03), (b[0], b[1], Z_DINTEL))
    pieza("nicho_luz", bl, M("luz_calida"), suave=False)
    pieza("nicho_luz_marco", bmc, M("estructura_calida"), bisel=0.006, seg=2)
    luz = bpy.data.lights.new("nicho_luz_real", "AREA")
    luz.energy = 60
    luz.color = (1.0, 0.82, 0.62)
    luz.size = 0.6
    lo = bpy.data.objects.new("nicho_luz_real", luz)
    COL.objects.link(lo)
    lo.matrix_world = T(ORIGEN) @ T(((lx0 + lx1) / 2, Y_NICHO + (y0 + y1) / 2, Z_DINTEL - 0.05))


def pantalla():
    """Cristal oscuro con un brillo ambar suave (no quema el blanco)."""
    m = bpy.data.materials.get("pantalla_consola")
    if m:
        return m
    m = bpy.data.materials.new("pantalla_consola")
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (0.02, 0.018, 0.015, 1)
    b.inputs["Roughness"].default_value = 0.08
    b.inputs["Emission Color"].default_value = (1.0, 0.55, 0.18, 1)
    b.inputs["Emission Strength"].default_value = 0.6
    return m


# ============================================================================================ consola
def material(nombre, color, rough=0.4, emit=None, fuerza=0.0):
    m = bpy.data.materials.get(nombre)
    if m:
        return m
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = color
    b.inputs["Roughness"].default_value = rough
    if emit:
        b.inputs["Emission Color"].default_value = emit
        b.inputs["Emission Strength"].default_value = fuerza
    return m


def uv_plano(o, eje_u, eje_v):
    """UV de 0 a 1 sobre la cara de la pantalla, proyectando por dos ejes locales: ahi el juego pone la imagen o el gif."""
    me = o.data
    uv = me.uv_layers.new(name="pantalla")
    pts = [v.co for v in me.vertices]
    us = [p.dot(eje_u) for p in pts]
    vs = [p.dot(eje_v) for p in pts]
    u0, u1, v0, v1 = min(us), max(us), min(vs), max(vs)
    for poly in me.polygons:
        for li in poly.loop_indices:
            p = me.vertices[me.loops[li].vertex_index].co
            uv.data[li].uv = ((p.dot(eje_u) - u0) / max(1e-6, u1 - u0), (p.dot(eje_v) - v0) / max(1e-6, v1 - v0))


def marcar_pantalla(o, ident):
    """Propiedades que lee el juego: que imagen o gif poner y si se anima (segun la opcion grafica)."""
    o["pantalla_id"] = ident
    o["pantalla_gif"] = ""              # ruta del gif; vacia: imagen fija o el brillo del material
    o["pantalla_anima"] = True          # el juego la congela si las pantallas animadas estan desactivadas
    o.id_properties_ui("pantalla_anima").update(description="Se anima si la opcion grafica de pantallas animadas esta activa")


def consola():
    y0, y1 = HUECO_Y
    cy0, cy1 = y0 + 0.2, y1 - 0.2
    ga, gb = cy0 + 0.22, cy1 - 0.22                 # el hueco de mantenimiento, en la parte de delante
    plast = material("plastico_consola", (0.78, 0.74, 0.68, 1), 0.35)
    tecla = material("tecla_consola", (0.86, 0.84, 0.8, 1), 0.3)
    retro = material("retroiluminado", (0.9, 0.85, 0.75, 1), 0.4, (1.0, 0.86, 0.62, 1), 3.0)
    oscuro = material("plastico_oscuro", (0.06, 0.055, 0.05, 1), 0.5)
    bola = material("bola_seguimiento", (0.85, 0.82, 0.74, 1), 0.15)
    # --- pupitre: perfil (x, z) con la tapa inclinada y la nariz redondeada. Los dos costados llevan el perfil
    # entero (con rebaje para los pies); en medio solo la tapa, y debajo queda el hueco de mantenimiento.
    def nariz(p):
        r = 0.06
        for k in range(7):
            a = math.radians(180 - 120 * k / 6)
            p.append((2.30 + r + r * math.cos(a) - 0.06, 0.80 + r * math.sin(a)))
        p.append((FONDO_X - 0.04, 1.06))
        return p
    entero = [(FONDO_X - 0.04, 0.012), (2.40, 0.012)]
    for k in range(7):
        a = math.radians(-90 + 90 * k / 6)
        entero.append((2.34 + 0.06 * math.cos(a), 0.112 + 0.10 * math.sin(a)))
    entero += [(2.30, 0.13), (2.30, 0.72)]
    nariz(entero)
    tapa = nariz([(FONDO_X - 0.04, 0.60), (2.30, 0.60), (2.30, 0.72)])
    bp = bmesh.new()
    extruir_perfil(bp, [Vector(p) for p in entero], cy0, ga)
    extruir_perfil(bp, [Vector(p) for p in entero], gb, cy1)
    extruir_perfil(bp, [Vector(p) for p in tapa], ga - 0.001, gb + 0.001)
    pieza("nicho_pupitre", bp, M("estructura_calida"), bisel=0.03, seg=4)
    # --- la tapa: plano inclinado de la nariz al fondo; u a lo largo (desde la nariz), y de lado
    za, xa = 0.85, 2.36
    zb, xb = 1.06, FONDO_X - 0.04
    d = Vector((xb - xa, zb - za)).normalized()
    nrm = Vector((-d.y, d.x))
    if nrm.y < 0:
        nrm = -nrm
    n3 = Vector((nrm.x, 0, nrm.y))
    largo = (Vector((xb, zb)) - Vector((xa, za))).length
    def en_tapa(u, y, sobre=0.0):
        p = Vector((xa, za)) + d * u + nrm * sobre
        return Vector((p.x, y, p.y))
    giro = n3.to_track_quat("Z", "Y").to_matrix().to_4x4()
    def placa(b, u0, u1, ya, yb, s0, s1, mi=0):
        vs = [en_tapa(u, y, s) for (u, y) in ((u0, ya), (u1, ya), (u1, yb), (u0, yb)) for s in (s0, s1)]
        v = [b.verts.new(p) for p in vs]
        for f in ((0, 2, 4, 6), (1, 7, 5, 3), (0, 1, 3, 2), (2, 3, 5, 4), (4, 5, 7, 6), (6, 7, 1, 0)):
            b.faces.new([v[i] for i in f]).material_index = mi
    def boton(b, u, y, r=0.012, h=0.008, mi=0):
        bmesh.ops.create_cone(b, cap_ends=True, segments=20, radius1=r, radius2=r * 0.85, depth=h,
                              matrix=T(en_tapa(u, y, h / 2)) @ giro)
        for f in b.faces:
            if f.material_index == 0 and mi:
                pass
    cy = (cy0 + cy1) / 2
    # pantalla tactil de la tapa, arriba, con marco
    bm_, bs = bmesh.new(), bmesh.new()
    placa(bm_, largo * 0.48, largo * 0.97, cy0 + 0.22, cy1 - 0.22, 0.0, 0.014)
    q = [bs.verts.new(en_tapa(u, y, 0.0145)) for (u, y) in ((largo * 0.51, cy0 + 0.25), (largo * 0.94, cy0 + 0.25),
                                                           (largo * 0.94, cy1 - 0.25), (largo * 0.51, cy1 - 0.25))]
    bs.faces.new(q)
    pieza("nicho_pantalla_marco", bm_, M("estructura_calida"), bisel=0.005, seg=2)
    o = pieza("nicho_pantalla", bs, pantalla(), suave=False)
    uv_plano(o, Vector((0, 1, 0)), Vector((d.x, 0, d.y)))
    marcar_pantalla(o, "consola_tactil")
    # bandeja de mandos: una placa de plastico claro bajo los controles
    bmn = bmesh.new()
    placa(bmn, largo * 0.03, largo * 0.45, cy0 + 0.05, cy1 - 0.05, 0.0, 0.012)
    pieza("nicho_mandos_placa", bmn, plast, bisel=0.01, seg=3)
    s0 = 0.012                                       # sobre la placa
    # teclado retroiluminado (izquierda): fondo de luz y teclas encima
    bt, bl = bmesh.new(), bmesh.new()
    ku0, ku1, ky0, ky1 = largo * 0.08, largo * 0.40, cy0 + 0.09, cy0 + 0.42
    placa(bl, ku0, ku1, ky0, ky1, s0, s0 + 0.003)
    nf, nc = 6, 11
    for i in range(nf):
        for j in range(nc):
            ua = ku0 + 0.006 + (ku1 - ku0 - 0.012) * i / nf
            ya = ky0 + 0.006 + (ky1 - ky0 - 0.012) * j / nc
            placa(bt, ua + 0.003, ua + (ku1 - ku0 - 0.012) / nf - 0.003, ya + 0.003,
                  ya + (ky1 - ky0 - 0.012) / nc - 0.003, s0 + 0.003, s0 + 0.011)
    pieza("nicho_teclado_luz", bl, retro, suave=False)
    pieza("nicho_teclado", bt, tecla, bisel=0.0025, seg=2)
    # bola de seguimiento (centro) con su aro y un anillo de botones
    bb, bk, ba = bmesh.new(), bmesh.new(), bmesh.new()
    cu_, cyb = largo * 0.17, cy - 0.02
    c = en_tapa(cu_, cyb, s0)
    bmesh.ops.create_uvsphere(bb, u_segments=32, v_segments=16, radius=0.038, matrix=T(c + n3 * 0.004))
    anillo(ba, c + n3 * 0.006, n3, 0.042, 0.075, 0.012, 48)
    for k in range(8):
        a = math.radians(22.5 + 45 * k)
        uu, yy = cu_ + 0.1 * math.cos(a), cyb + 0.1 * math.sin(a)
        bmesh.ops.create_cone(bk, cap_ends=True, segments=20, radius1=0.016, radius2=0.013, depth=0.01,
                              matrix=T(en_tapa(uu, yy, s0 + 0.005)) @ giro)
    pieza("nicho_bola", bb, bola)
    pieza("nicho_bola_aro", ba, oscuro, bisel=0.003, seg=2)
    # mandos giratorios: una fila sobre la bola, con estrias
    for j in range(7):
        y = cy - 0.21 + 0.07 * j
        cc = en_tapa(largo * 0.37, y, s0)
        bmesh.ops.create_cone(bk, cap_ends=True, segments=24, radius1=0.019, radius2=0.016, depth=0.024,
                              matrix=T(cc + n3 * 0.012) @ giro)
    pieza("nicho_mandos", bk, tecla, bisel=0.003, seg=2)
    # deslizadores (derecha): ranuras oscuras con su cursor
    bd, bc = bmesh.new(), bmesh.new()
    for j in range(8):
        y = cy1 - 0.42 + 0.045 * j
        placa(bd, largo * 0.08, largo * 0.36, y - 0.005, y + 0.005, s0, s0 + 0.002)
        uc = largo * (0.12 + 0.025 * ((j * 5) % 8))
        placa(bc, uc, uc + 0.022, y - 0.012, y + 0.012, s0 + 0.002, s0 + 0.016)
    pieza("nicho_deslizadores", bd, oscuro, suave=False)
    pieza("nicho_deslizadores_cursor", bc, tecla, bisel=0.003, seg=2)
    # botones de la nariz, con luz unos si y otros no
    bn, bnl = bmesh.new(), bmesh.new()
    for j in range(14):
        y = cy0 + 0.1 + (cy1 - cy0 - 0.2) * j / 13
        bmesh.ops.create_cone(bnl if j % 3 == 0 else bn, cap_ends=True, segments=16, radius1=0.013, radius2=0.011,
                              depth=0.008, matrix=T(en_tapa(largo * 0.045, y, s0 + 0.004)) @ giro)
    pieza("nicho_botones", bn, tecla, bisel=0.002, seg=1)
    pieza("nicho_botones_luz", bnl, M("piloto_estado"), bisel=0.002, seg=1)
    # --- pantalla vertical del fondo, con marco redondeado
    bv, bf = bmesh.new(), bmesh.new()
    pz0, pz1 = 1.25, 2.05
    prf = rect_redondo(cy0 + 0.1, cy1 - 0.1, pz0, pz1, 0.06)
    a = [bf.verts.new((FONDO_X - 0.035, y, z)) for (y, z) in prf]
    b = [bf.verts.new((FONDO_X - 0.075, y, z)) for (y, z) in prf]
    for i in range(len(prf)):
        bf.faces.new((a[i], a[(i + 1) % len(prf)], b[(i + 1) % len(prf)], b[i]))
    bf.faces.new(list(reversed(b)))
    prs = rect_redondo(cy0 + 0.16, cy1 - 0.16, pz0 + 0.06, pz1 - 0.06, 0.03)
    bv.faces.new([bv.verts.new((FONDO_X - 0.078, y, z)) for (y, z) in prs])
    pieza("nicho_pantalla_fondo_marco", bf, M("estructura_calida"), bisel=0.008, seg=2)
    o = pieza("nicho_pantalla_fondo", bv, pantalla(), suave=False)
    uv_plano(o, Vector((0, -1, 0)), Vector((0, 0, 1)))
    marcar_pantalla(o, "consola_fondo")
    mantenimiento(ga, gb)


def mantenimiento(ga, gb):
    """Trampilla de mantenimiento bajo la tapa: marco, rejilla de lamas (deja ver dentro), bisagras, tornillos y
    rotulo. Dentro, el equipo cableado: el PC, un disipador con tubos de cobre, la fuente de alimentacion y una caja de audio."""
    plast = bpy.data.materials["plastico_consola"]
    oscuro = bpy.data.materials["plastico_oscuro"]
    z0, z1 = 0.14, 0.585
    xf = 2.30                                       # cara de delante del pupitre
    bmk, bre = bmesh.new(), bmesh.new()
    m = 0.035
    # marco de cuatro lados
    caja(bmk, (xf - 0.02, ga, z0), (xf + 0.01, gb, z0 + m))
    caja(bmk, (xf - 0.02, ga, z1 - m), (xf + 0.01, gb, z1))
    caja(bmk, (xf - 0.02, ga, z0 + m), (xf + 0.01, ga + m, z1 - m))
    caja(bmk, (xf - 0.02, gb - m, z0 + m), (xf + 0.01, gb, z1 - m))
    # lamas inclinadas, con hueco entre ellas: se ve el PC detras
    nl = 8
    for k in range(nl):
        zc = z0 + m + 0.012 + (z1 - z0 - 2 * m - 0.024) * k / (nl - 1)
        R = T((xf - 0.006, 0, zc)) @ Matrix.Rotation(math.radians(-20), 4, "Y")
        caja(bre, (-0.011, ga + m, -0.004), (0.011, gb - m, 0.004), M=R)
    # bisagras abajo, tornillos de cuarto de vuelta arriba y rotulo
    bh = bmesh.new()
    for y in (ga + 0.12, gb - 0.12):
        tubo(bh, (xf - 0.025, y - 0.05, z0 + 0.012), (xf - 0.025, y + 0.05, z0 + 0.012), 0.009, 12)
        perno(bh, (xf - 0.02, y, z1 - m / 2), (-1, 0, 0), r=0.012, h=0.006)
    # bajo la trampilla, un zocalo oscuro metido como el rebaje de los costados (no se ve el hueco por abajo)
    caja(bmk, (2.385, ga + 0.002, 0.012), (2.41, gb - 0.002, z0 + 0.005))
    pieza("nicho_mant_marco", bmk, M("trampilla_terracota"), bisel=0.006, seg=2)
    pieza("nicho_mant_rejilla", bre, M("rejilla_calida"), bisel=0.002, seg=1)
    pieza("nicho_mant_herrajes", bh, M("metal_calido"), bisel=0.002, seg=1)
    br = bmesh.new()
    caja(br, (xf - 0.024, (ga + gb) / 2 - 0.09, z1 - m + 0.006), (xf - 0.02, (ga + gb) / 2 + 0.09, z1 - 0.006))
    pieza("nicho_mant_rotulo", br, M("etiqueta_ambar"), suave=False)
    # --- bastidor (rack) atornillado: todo el equipo apoya o se atornilla en el, nada flota
    br, bbo = bmesh.new(), bmesh.new()
    rx0, rx1 = 2.40, FONDO_X - 0.06                 # postes de delante y de atras
    rya, ryb = ga + 0.015, gb - 0.015
    lado = 0.025
    for x in (rx0, rx1 - lado):
        for y in (rya, ryb - lado):
            caja(br, (x, y, 0.012), (x + lado, y + lado, 0.56))               # poste
            caja(br, (x - 0.02, y - 0.02, 0.012), (x + lado + 0.02, y + lado + 0.02, 0.018))   # pie
            for (dx, dy) in ((-0.012, -0.012), (lado + 0.012, -0.012), (-0.012, lado + 0.012), (lado + 0.012, lado + 0.012)):
                perno(bbo, (x + dx, y + dy, 0.018), (0, 0, 1), r=0.006, h=0.004)
    for y in (rya, ryb - lado):                     # travesanos de arriba, de delante a atras
        caja(br, (rx0, y, 0.535), (rx1, y + lado, 0.56))
    for x in (rx0, rx1 - lado):                     # y de un lado a otro
        caja(br, (x, rya, 0.535), (x + lado, ryb, 0.56))
    # placa trasera, entre los postes de atras: en ella se atornilla el disipador
    caja(br, (rx1 - lado - 0.004, rya + lado, 0.04), (rx1 - lado, ryb - lado, 0.52))
    # bandeja de abajo, con labio, sobre la que apoyan el PC y la fuente
    caja(br, (rx0 + lado, rya + lado, 0.018), (rx1 - lado, ryb - lado, 0.03))
    caja(br, (rx0 + lado, rya + lado, 0.03), (rx0 + lado + 0.006, ryb - lado, 0.05))
    # bandeja de en medio, para la caja de audio (encima de la fuente), con escuadras a los postes
    caja(br, (rx0 + lado, gb - 0.40, 0.235), (rx1 - lado, ryb - lado, 0.25))
    caja(br, (rx0 + lado, gb - 0.40, 0.25), (rx0 + lado + 0.006, ryb - lado, 0.265))
    for x in (rx0 + lado, rx1 - lado - 0.03):
        caja(br, (x, ryb - lado - 0.004, 0.19), (x + 0.03, ryb - lado, 0.25))
    # tornillos de las bandejas a los postes
    for x in (rx0 + lado / 2, rx1 - lado / 2):
        for y in (rya - 0.001, ryb + 0.001):
            n = Vector((0, -1 if y < (rya + ryb) / 2 else 1, 0))
            for z in (0.024, 0.242, 0.548):
                perno(bbo, (x, y, z), n, r=0.006, h=0.003)
    # flejes que sujetan el PC a la bandeja, atornillados abajo por los dos lados
    for x in (2.52, FONDO_X - 0.20):
        caja(br, (x, ga + 0.045, 0.03), (x + 0.025, ga + 0.05, 0.444))
        caja(br, (x, ga + 0.045, 0.44), (x + 0.025, ga + 0.405, 0.446))
        caja(br, (x, ga + 0.40, 0.03), (x + 0.025, ga + 0.405, 0.444))
        for y in (ga + 0.047, ga + 0.403):
            perno(bbo, (x + 0.0125, y, 0.05), Vector((0, -1 if y < ga + 0.2 else 1, 0)), r=0.005, h=0.003)
    pieza("nicho_rack", br, M("metal_calido"), bisel=0.003, seg=2)
    pieza("nicho_rack_tornillos", bbo, M("metal_calido"), bisel=0.001, seg=1)
    # --- dentro: el equipo de la consola, todo cableado
    # PC (izquierda): carcasa redondeada de torre, tumbada de lado, con rejillas, bahia y piloto
    bpc, bv, bled = bmesh.new(), bmesh.new(), bmesh.new()
    px0, px1 = 2.44, FONDO_X - 0.10
    pya, pyb = ga + 0.05, ga + 0.40
    yc = (pya + pyb) / 2
    caja(bpc, (px0, pya, 0.03), (px1, pyb, 0.44))
    for k in range(9):                              # rejilla de ventilacion en la cara de delante
        z = 0.12 + 0.025 * k
        caja(bv, (px0 - 0.004, pya + 0.04, z), (px0 + 0.002, yc + 0.04, z + 0.012))
    caja(bv, (px0 - 0.004, yc + 0.07, 0.30), (px0 + 0.002, pyb - 0.04, 0.40))   # bahia
    bmesh.ops.create_cone(bled, cap_ends=True, segments=16, radius1=0.008, radius2=0.008, depth=0.006,
                          matrix=T((px0 - 0.004, pyb - 0.06, 0.20)) @ Matrix.Rotation(math.radians(90), 4, "Y"))
    # fuente de alimentacion (derecha, abajo): caja con un ventilador de rejilla redonda en la cara de delante
    fya, fyb = gb - 0.38, gb - 0.05
    fx0 = 2.46
    caja(bpc, (fx0, fya, 0.03), (FONDO_X - 0.12, fyb, 0.21))
    fc = Vector((fx0 - 0.002, (fya + fyb) / 2 - 0.04, 0.12))
    eje = Matrix.Rotation(math.radians(-90), 4, "Y")
    for r in (0.025, 0.045, 0.065):                 # rejilla del ventilador: aros y una cruz
        anillo(bv, fc, Vector((-1, 0, 0)), r - 0.004, r, 0.006, 32)
    caja(bv, (fx0 - 0.005, fc.y - 0.066, fc.z - 0.003), (fx0 + 0.001, fc.y + 0.066, fc.z + 0.003))
    caja(bv, (fx0 - 0.005, fc.y - 0.003, fc.z - 0.066), (fx0 + 0.001, fc.y + 0.003, fc.z + 0.066))
    caja(bv, (fx0 - 0.004, fyb - 0.07, 0.08), (fx0 + 0.002, fyb - 0.03, 0.12))   # interruptor
    bmesh.ops.create_cone(bled, cap_ends=True, segments=16, radius1=0.006, radius2=0.006, depth=0.006,
                          matrix=T((fx0 - 0.004, fyb - 0.05, 0.16)) @ Matrix.Rotation(math.radians(90), 4, "Y"))
    # caja de audio (derecha, encima de la fuente): mandos, conectores y un vumetro de luces
    caja(bpc, (fx0 + 0.02, fya + 0.01, 0.25), (FONDO_X - 0.14, fyb - 0.01, 0.36))       # sobre la bandeja de en medio
    bk = bmesh.new()
    for j in range(4):
        y = fya + 0.05 + 0.055 * j
        bmesh.ops.create_cone(bk, cap_ends=True, segments=20, radius1=0.014, radius2=0.012, depth=0.016,
                              matrix=T((fx0 + 0.012, y, 0.31)) @ Matrix.Rotation(math.radians(-90), 4, "Y"))
    for j in range(3):                              # conectores: anillo metalico con el hueco oscuro
        y = fyb - 0.04 - 0.035 * j
        anillo(bk, Vector((fx0 + 0.014, y, 0.285)), Vector((-1, 0, 0)), 0.006, 0.011, 0.008, 16)
    for j in range(6):                              # vumetro
        caja(bled, (fx0 + 0.015, fyb - 0.15 + 0.012 * j, 0.33), (fx0 + 0.019, fyb - 0.141 + 0.012 * j, 0.345))
    # disipador (en medio): base atornillada al fondo, aletas y tubos de calor de cobre hasta el PC
    bd, bcu = bmesh.new(), bmesh.new()
    dya, dyb = pyb + 0.04, fya - 0.04
    caja(bd, (FONDO_X - 0.125, dya, 0.06), (FONDO_X - 0.089, dyb, 0.46))         # base, contra la placa trasera del bastidor
    na = max(6, int((dyb - dya) / 0.012))
    for k in range(na):
        y = dya + 0.004 + (dyb - dya - 0.008) * k / (na - 1)
        caja(bd, (2.52, y - 0.0015, 0.08), (FONDO_X - 0.12, y + 0.0015, 0.44))    # aletas
    for z in (0.16, 0.26, 0.36):
        pts = [Vector((FONDO_X - 0.10, dya + 0.01, z)), Vector((FONDO_X - 0.12, pyb + 0.01, z)),
               Vector((FONDO_X - 0.16, pyb - 0.02, z))]
        tubo_camino(bcu, pts, 0.006, False, 10, 0, 0)
        tubo_camino(bcu, [Vector((2.54, dya + 0.02, z)), Vector((2.54, dyb - 0.02, z))], 0.005, False, 10, 0, 0)
    for k in range(4):
        perno(bd, (FONDO_X - 0.12, dya + 0.02 + (dyb - dya - 0.04) * (k % 2), 0.09 + 0.34 * (k // 2)), (-1, 0, 0),
              r=0.007, h=0.004, mi=1)
    pieza("nicho_pc", bpc, plast, bisel=0.02, seg=4)
    pieza("nicho_pc_rejilla", bv, oscuro, bisel=0.002, seg=1)
    pieza("nicho_pc_piloto", bled, M("piloto_estado"), suave=False)
    pieza("nicho_audio_mandos", bk, M("metal_calido"), bisel=0.002, seg=1)
    pieza("nicho_disipador", bd, [M("metal_calido"), M("estructura_calida")], bisel=0.001, seg=1)
    cobre = bpy.data.materials.get("cobre_calido") or bpy.data.materials.new("cobre_calido")
    cobre.use_nodes = True
    bsdf = next(n for n in cobre.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = (0.75, 0.38, 0.2, 1)
    bsdf.inputs["Metallic"].default_value = 1.0
    bsdf.inputs["Roughness"].default_value = 0.3
    pieza("nicho_disipador_tubos", bcu, cobre)
    # cables: del PC a la tapa, de la fuente al PC y del audio al PC, con un poco de comba
    bcab = bmesh.new()
    def cable(p0, p2, alto, r):
        p1 = (p0 + p2) / 2 + Vector((0.04, 0, alto))
        pts = [p0 * (1 - t) ** 2 + p1 * 2 * t * (1 - t) + p2 * t * t for t in [k / 14 for k in range(15)]]
        tubo_camino(bcab, pts, r, False, 10, 0, 1)
    for j, dy in enumerate((-0.10, -0.03, 0.04)):
        cable(Vector((px1 - 0.05, yc + dy, 0.44)), Vector((2.70, yc + dy * 1.6, 0.60)), 0.12, 0.008 + 0.002 * j)
    cable(Vector((FONDO_X - 0.14, fyb - 0.06, 0.21)), Vector((px1 - 0.08, pyb - 0.03, 0.40)), 0.25, 0.01)
    cable(Vector((FONDO_X - 0.15, fya + 0.08, 0.36)), Vector((px1 - 0.12, pyb - 0.06, 0.43)), 0.12, 0.006)
    pieza("nicho_pc_cables", bcab, oscuro)


# ============================================================================================ choques
def choques():
    y0, y1 = HUECO_Y
    caja_choque("choque_nicho_suelo", (1.6, y0, -0.4), (FONDO_X + 0.05, y1, 0.0))
    caja_choque("choque_nicho_techo", (1.6, y0, Z_DINTEL), (FONDO_X + 0.05, y1, Z_DINTEL + 0.4))
    caja_choque("choque_nicho_fondo", (FONDO_X, y0, 0.0), (FONDO_X + 0.3, y1, Z_DINTEL))
    caja_choque("choque_nicho_lado_a", (1.6, y0 - 0.3, 0.0), (FONDO_X + 0.3, y0, Z_DINTEL))
    caja_choque("choque_nicho_lado_b", (1.6, y1, 0.0), (FONDO_X + 0.3, y1 + 0.3, Z_DINTEL))
    caja_choque("choque_nicho_consola", (2.24, y0 + 0.2, 0.0), (FONDO_X, y1 - 0.2, 1.06))   # la trampilla, cerrada


def main():
    modulos()
    dintel()
    capsula()
    consola()
    choques()


main()
