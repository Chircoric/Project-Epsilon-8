# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Las dos esquinas del pasillo acolchado (estilo v2), hechas con los modulos de siempre.

Se ejecuta dentro de Blender con pasillo_prototipo.blend abierto. Crea dos colecciones:

`esquina_codo`: codo redondo de 90 grados hacia estribor, en x = -14.
- `codo_arco` es un cuarto de circulo en planta; el arco del eje mide justo N_ARCO modulos.
- Cada pieza del modulo 0 (menos las cuadernas) va como copia con un modificador Curve que la dobla sobre el arco.
  Las piezas de `modulos` tienen pocos vertices a lo largo y se doblarian a trozos rectos, asi que el codo usa
  una version densa de cada malla (`densa_<malla>`, partida cada 10 cm en Y), compartida por todas sus copias.
- Cuadernas rectas y radiales en cada junta y en las bocas; un tramo recto a cada lado.

`esquina_angulo`: esquina en angulo recto hacia estribor, en x = -30, cortada a inglete (plano x + y = 0).
- Los dos pasillos son los modulos cortados por el plano del inglete (`inglete_<objeto>`).
- Sobre el corte, una cuaderna de acero y su parachoques acolchado recorren el inglete del suelo de estribor
  (la arista de dentro) al suelo de babor (el rincon de fuera), pasando por el techo. Tapan los cortes.
- Los zocalos se cortan antes, contra la cara de la cuaderna, para no cruzarse con ella.
- En el suelo, una pletina diagonal atornillada con dos juntas de goma tapa el corte de pasarela y rejillas.

Las dos giran a estribor; para babor se espeja el conjunto entero (escala X = -1).
Si se cambia una pieza de `modulos`, hay que volver a ejecutar este script (las mallas densas y cortadas salen
de ellas). Volver a ejecutarlo rehace las dos colecciones y sus cajas `choque_esquina_*`.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

LIB = bpy.path.abspath("//pasillo_lib.py")
exec(compile(open(LIB, encoding="utf-8").read(), LIB, "exec"))

PASO = 2.0                                  # largo de un modulo
N_ARCO = 4                                  # modulos en el arco del codo
R_EJE = N_ARCO * PASO / (math.pi / 2)       # 5,09 m: por dentro las piezas quedan a un 52 %, por fuera a 1,48
ORIGEN_CODO = Vector((-14.0, 0.0, 0.0))
ORIGEN_ANG = Vector((-30.0, 0.0, 0.0))
CUAD_ANCHO = 0.25                           # ancho de la cuaderna del inglete (acero)
PARA_ANCHO = 0.35                           # ancho de su parachoques
PLETINA = 0.145                             # media anchura de la pletina del inglete (sin las juntas)
PIE = 0.31                                  # media anchura de la pletina del inglete
REDONDO = 0.07                              # radio del chaflan redondo de la cuaderna del inglete en el rincon
ZOC_DENTRO = PARA_ANCHO / 2 + 0.005         # en la arista de dentro, el zocalo acaba a esta distancia (por la pared)
ZOC_FUERA = 0.17 + 0.30 + REDONDO + PARA_ANCHO / 2 + 0.005   # en el rincon de fuera la cuaderna ocupa mas pared

T = Matrix.Translation
Rz = lambda g: Matrix.Rotation(math.radians(g), 4, "Z")
Sx = Matrix.Diagonal((-1, 1, 1, 1))
PROPS = ("width", "segments", "limit_method", "angle_limit", "harden_normals", "keep_sharp", "profile",
         "levels", "render_levels", "mode", "weight", "thickness")


def M(n):
    return bpy.data.materials[n]


def coleccion(nombre):
    col = bpy.data.collections.get(nombre)
    if col:
        for o in list(col.objects):
            bpy.data.objects.remove(o)
    else:
        col = bpy.data.collections.new(nombre)
        bpy.context.scene.collection.children.link(col)
    return col


def preparar():
    for viejo in ("esquina",):                                  # la primera version
        c = bpy.data.collections.get(viejo)
        if c:
            for o in list(c.objects):
                bpy.data.objects.remove(o)
            bpy.data.collections.remove(c)
    for o in list(bpy.data.collections["choques"].objects):
        if o.name.startswith("choque_esquina"):
            bpy.data.objects.remove(o)
    a, b = coleccion("esquina_codo"), coleccion("esquina_angulo")
    for me in list(bpy.data.meshes):
        if (me.name.startswith("densa_") or me.name.startswith("inglete_")) and me.users == 0:
            bpy.data.meshes.remove(me)
    for cu in list(bpy.data.curves):
        if cu.users == 0 and (cu.name.startswith("esquina_arco") or cu.name.startswith("codo_arco")):
            bpy.data.curves.remove(cu)
    return a, b


CODO, ANG = preparar()


def modulo0():
    return [o for o in bpy.data.objects if (o.name.endswith("_0") or o.name.endswith("_0_b")) and o.type == "MESH"
            and o.users_collection and o.users_collection[0].name == "pasillo_prototipo"]


def copiar_mods(src, o):
    for m in src.modifiers:
        nm = o.modifiers.new(m.name, m.type)
        for p in PROPS:
            if hasattr(m, p):
                try:
                    setattr(nm, p, getattr(m, p))
                except Exception:
                    pass


def copia(col, nombre, src, matriz, malla=None):
    o = bpy.data.objects.new(nombre, malla or src.data)
    col.objects.link(o)
    o.matrix_world = matriz
    copiar_mods(src, o)
    return o


def objeto_bm(col, nombre, bm, mats, bisel=0.0, seg=3):
    return objeto(nombre, bm, mats, col, bisel=bisel, segmentos=seg)


def caja_choque(nombre, lo, hi, matriz):
    col = bpy.data.collections["choques"]
    bm = bmesh.new()
    caja(bm, lo, hi)
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(nombre, me)
    col.objects.link(o)
    o.matrix_world = matriz
    mat = bpy.data.materials.get("choque")
    if mat:
        me.materials.append(mat)
    o.display_type = "WIRE"
    o.hide_render = True


def luces_prueba(col, sitios):
    """Luz y relleno de techo de prueba, como en el pasillo. sitios: (nombre, punto en el eje, giro en grados)."""
    for nombre, p, g in sitios:
        for suf, src, z in (("luz", "prueba_luz_0", 3.15), ("relleno", "prueba_techo_0", 2.6)):
            s = bpy.data.objects.get(src)
            if s is None:
                continue
            o = bpy.data.objects.new("%s_%s" % (nombre, suf), s.data)
            col.objects.link(o)
            o.location = p + Vector((0, 0, z))
            o.rotation_euler = (0, 0, math.radians(g))


# ============================================================================================ codo redondo
def densa(me):
    """La malla partida cada 10 cm a lo largo (Y), para que el Curve la doble en arco y no a trozos."""
    nombre = "densa_" + me.name
    d = bpy.data.meshes.get(nombre)
    if d:
        bpy.data.meshes.remove(d)
    bm = bmesh.new()
    bm.from_mesh(me)
    for k in list(range(-1, 7)) + list(range(4, 40, 2)):     # cada 5 cm al principio (la cuaderna), luego cada 10
        geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
        bmesh.ops.bisect_plane(bm, geom=geom, plane_co=(0, k * 0.05, 0), plane_no=(0, 1, 0), dist=1e-5)
    d = bpy.data.meshes.new(nombre)
    bm.to_mesh(d)
    bm.free()
    for m in me.materials:
        d.materials.append(m)
    return d


def punto_arco(s):
    """Punto del eje a la distancia s del arco, y su giro en grados (empieza mirando a +Y, gira a +X)."""
    f = s / R_EJE
    return Vector((R_EJE - R_EJE * math.cos(f), R_EJE * math.sin(f), 0.0)), -math.degrees(f)


def codo():
    O = T(ORIGEN_CODO)
    cu = bpy.data.curves.new("codo_arco", "CURVE")
    cu.dimensions = "3D"
    cu.twist_mode = "Z_UP"
    sp = cu.splines.new("POLY")
    n = 128
    sp.points.add(n)
    for k in range(n + 1):
        p, _ = punto_arco(N_ARCO * PASO * k / n)
        sp.points[k].co = (p.x, p.y, 0.0, 1.0)
        sp.points[k].tilt = math.pi / 2       # sin esto, el Curve cambia X por Z y el pasillo queda tumbado
    guia = bpy.data.objects.new("codo_arco", cu)
    CODO.objects.link(guia)
    guia.matrix_world = O
    guia.hide_render = True

    densas = {}
    for k in range(N_ARCO):
        for src in modulo0():
            # tambien las cuadernas se doblan: por fuera la franja que cada modulo deja para su cuaderna se estira
            # y una cuaderna recta no la taparia (se veria el casco detras)
            if src.name.startswith("cuaderna"):
                me = src.data              # corta (35 cm): se dobla bien sin partirla, y partida saldrian estrias
            else:
                me = densas.get(src.data.name) or densas.setdefault(src.data.name, densa(src.data))
            o = copia(CODO, "codo_m%d_%s" % (k, src.name), src, O @ T((0, k * PASO, 0)) @ src.matrix_world, me)
            m = o.modifiers.new("arco", "CURVE")
            m.object = guia
            m.deform_axis = "POS_Y"
            o.modifiers.move(len(o.modifiers) - 1, 0)       # se dobla antes de biselar y suavizar
    # cuaderna recta solo al final del arco: es la del tramo recto de despues
    for k in (N_ARCO,):
        p, g = punto_arco(k * PASO)
        for nm in ("cuaderna_0", "cuaderna_parachoques_0"):
            src = bpy.data.objects[nm]
            copia(CODO, "codo_%s_j%d" % (nm[:-2], k), src, O @ T(p) @ Rz(g) @ src.matrix_world)
    # un tramo recto a cada lado
    fin, g = punto_arco(N_ARCO * PASO)
    for src in modulo0():
        copia(CODO, "codo_antes_" + src.name, src, O @ T((0, -PASO, 0)) @ src.matrix_world)
        if not src.name.startswith("cuaderna"):
            copia(CODO, "codo_despues_" + src.name, src, O @ T(fin) @ Rz(g) @ src.matrix_world)
    for nm in ("cuaderna_0", "cuaderna_parachoques_0"):
        src = bpy.data.objects[nm]
        copia(CODO, "codo_%s_fin" % nm[:-2], src, O @ T(fin) @ Rz(g) @ T((0, PASO, 0)) @ src.matrix_world)
    luces_prueba(CODO, [("codo_%d" % k, ORIGEN_CODO + punto_arco((k + 0.5) * PASO)[0], punto_arco((k + 0.5) * PASO)[1])
                        for k in range(N_ARCO)])
    # choques: suelo, techo y dos paredes por cada metro de arco
    nt = 2 * N_ARCO
    paso = N_ARCO * PASO / nt
    for k in range(nt):
        p, g = punto_arco((k + 0.5) * paso)
        Mk = O @ T(p) @ Rz(g)
        lf = paso * (R_EJE + 2.45) / R_EJE / 2 + 0.05     # cubre el trozo por fuera; por dentro se solapan
        li = paso * (R_EJE - 1.62) / R_EJE / 2 + 0.02
        caja_choque("choque_esquina_codo_suelo_%d" % k, (-2.0, -lf, -0.4), (2.0, lf, 0.0), Mk)
        caja_choque("choque_esquina_codo_techo_%d" % k, (-2.0, -lf, 3.05), (2.0, lf, 3.8), Mk)
        caja_choque("choque_esquina_codo_babor_%d" % k, (-2.45, -lf, 0.0), (-1.62, lf, 3.0), Mk)
        caja_choque("choque_esquina_codo_estribor_%d" % k, (1.62, -li, 0.0), (2.45, li, 3.0), Mk)


# ============================================================================================ esquina en angulo
# Marco local de la esquina: el pasillo A llega por -Y hacia +Y por el eje x = 0; el B sale hacia +X por el eje y = 0.
# El inglete es el plano x + y = 0: A se queda con x + y <= 0 y B con x + y >= 0.
# La arista de dentro esta en (2, -2) y el rincon de fuera en (-2, 2).
N_INGLETE = Vector((1, 1, 0)).normalized()
# Las juntas de los modulos no pueden caer en las esquinas (y = -2 en la arista de dentro, y = 2 en el rincon de
# fuera): ahi la cuaderna del modulo quedaria pegada a la del inglete y solo dejaria trozos recortados. Con este
# desfase las juntas caen en y = -3,1 (antes del nudo), -1,1 y 0,9 (estas se cortan arriba, contra la del inglete).
DESFASE = -1.1
BOCA = -3 * PASO + DESFASE                    # -7,1: la boca de cada pasillo
RB = Rz(-90)                                  # local del modulo -> pasillo B (local y -> mundo x, local x -> mundo -y)


def cortada(src, matriz, lado, separa=0.0, plano=None):
    """Copia de la malla de src puesta con matriz (marco de la esquina) y cortada por el inglete.
    lado -1: se queda con x + y <= -separa (pasillo A); +1: con x + y >= separa (pasillo B).
    La malla queda en coordenadas de la esquina (el objeto va en ORIGEN_ANG sin girar)."""
    bm = bmesh.new()
    bm.from_mesh(src.data)
    bm.transform(matriz)
    if matriz.determinant() < 0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
    geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
    if plano:
        co, no = plano                        # (punto, normal hacia lo que se queda)
    else:
        co = N_INGLETE * (lado * separa)
        no = -N_INGLETE if lado < 0 else N_INGLETE
    # clear_inner borra lo que queda detras del plano (en contra de su normal): la normal apunta a lo que se queda
    ret = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=co, plane_no=no, dist=1e-5, clear_inner=True)
    # tapa del corte: que no se vea hueca ninguna pieza
    corte = [e for e in ret["geom_cut"] if isinstance(e, bmesh.types.BMEdge) and e.is_valid and e.is_boundary]
    if corte:
        try:
            bmesh.ops.holes_fill(bm, edges=corte, sides=0)
        except Exception:
            pass
    if not bm.verts:
        bm.free()
        return None
    me = bpy.data.meshes.new("inglete_" + src.name)
    bm.to_mesh(me)
    bm.free()
    for m in src.data.materials:
        me.materials.append(m)
    return me


def angulo():
    O = T(ORIGEN_ANG)
    sep_zocalo = PARA_ANCHO / 2 / math.sqrt(2) + 0.004   # acaban contra el costado del parachoques (medido a lo largo de la pared)
    # pasillo A: modulos en y = -6 .. 4 (el ultimo solo llega al rincon de fuera); pasillo B, lo mismo girado
    for k in range(-3, 2):
        for src in modulo0():
            # cada modulo deja libre su primera franja para la cuaderna: cerca del nudo tambien hay que ponerla
            # (si no, queda una franja sin cojin), recortada contra la cara de la cuaderna del inglete
            if src.name.startswith("cuaderna"):
                sep = sep_zocalo
            elif src.name.startswith(("pasarela", "rejilla", "zanja")):
                sep = PIE + 0.008           # todo el suelo acaba contra la pletina del inglete, con su junta
            else:
                sep = 0.0
            for lado, base, et in ((-1, T((0, k * PASO + DESFASE, 0)), "a"), (1, None, "b")):
                # B es A girado: su modulo k esta en y_local = k*PASO medido desde el nudo hacia fuera,
                # asi que se espeja el sentido: B se aleja del nudo hacia +X
                if lado > 0:
                    base = RB @ Matrix.Diagonal((1, -1, 1, 1)) @ T((0, k * PASO + DESFASE, 0))
                plano = None
                if src.name.startswith("zocalo"):
                    # los zocalos se cortan en perpendicular a su pared, contra el costado del parachoques
                    babor = src.name.endswith("_b")
                    d = ZOC_FUERA if babor else ZOC_DENTRO
                    if lado < 0:
                        plano = (Vector((0, (1.95 if babor else -1.95) - d, 0)), Vector((0, -1, 0)))
                    else:
                        plano = (Vector(((-1.95 if babor else 1.95) + d, 0, 0)), Vector((1, 0, 0)))
                me = cortada(src, base @ src.matrix_world, lado, sep, plano)
                if me is None:
                    continue
                o = copia(ANG, "ang_%s%d_%s" % (et, k + 3, src.name), src, O, me)
    # cuadernas de las bocas
    for nm in ("cuaderna_0", "cuaderna_parachoques_0"):
        src = bpy.data.objects[nm]
        copia(ANG, "ang_%s_boca_a" % nm[:-2], src, O @ T((0, BOCA, 0)) @ src.matrix_world)
        copia(ANG, "ang_%s_boca_b" % nm[:-2], src, O @ RB @ Matrix.Diagonal((1, -1, 1, 1)) @ T((0, BOCA, 0)) @ src.matrix_world)
    cuaderna_inglete()
    pletina_inglete()
    luces_prueba(ANG, [("ang_a", ORIGEN_ANG + Vector((0, -3.0, 0)), 0), ("ang_b", ORIGEN_ANG + Vector((3.0, 0, 0)), -90),
                       ("ang_nudo", ORIGEN_ANG + Vector((0.0, 0.0, 0)), -45)])
    # choques
    caja_choque("choque_esquina_ang_suelo_a", (-2.0, BOCA, -0.4), (2.0, 2.0, 0.0), O)
    caja_choque("choque_esquina_ang_suelo_b", (2.0, -2.0, -0.4), (-BOCA, 2.0, 0.0), O)
    caja_choque("choque_esquina_ang_techo_a", (-2.0, BOCA, 3.05), (2.0, 2.0, 3.8), O)
    caja_choque("choque_esquina_ang_techo_b", (2.0, -2.0, 3.05), (-BOCA, 2.0, 3.8), O)
    caja_choque("choque_esquina_ang_babor", (-2.45, BOCA, 0.0), (-1.62, 2.45, 3.0), O)
    caja_choque("choque_esquina_ang_fondo", (-1.62, 1.62, 0.0), (-BOCA, 2.45, 3.0), O)
    caja_choque("choque_esquina_ang_estribor_a", (1.62, BOCA, 0.0), (2.45, -1.62, 3.0), O)
    caja_choque("choque_esquina_ang_estribor_b", (2.45, -2.45, 0.0), (-BOCA, -1.62, 3.0), O)


def linea_inglete():
    """La linea del inglete sobre la pared, de estribor (la arista de dentro) a babor (el rincon de fuera), pasando
    por el techo: (x en la seccion del pasillo A, z, normal de su pared en x y z). El punto es (x, -x, z)."""
    pts = []
    def poner(xw, z, nx, nz):                 # xw: x en la seccion del pasillo A; (nx, nz): normal de su pared
        pts.append((xw, z, nx, nz))
    PIE_S = (0.0, 0.03, 0.2, 0.4, 0.6, 0.8, 1.0)   # al pie, la normal es horizontal: el anillo apoya plano en el suelo
    for s in PIE_S:                           # pared baja de estribor, de abajo arriba
        poner(1.95 - 0.107 * s, 0.003 + 0.379 * s, -1.0, 0.28 * min(1.0, s / 0.4))
    for k in range(1, 60):                    # la elipse, de estribor (th -35) a babor, por arriba
        u = k / 60
        th = -35.0 + 250.0 * u
        if th <= 90.0:
            p, n = elipse(th)
            poner(p.x, p.y, n.x, n.y)
        else:
            p, n = elipse(180.0 - th)
            poner(-p.x, p.y, -n.x, n.y)
    for s in reversed(PIE_S):                 # pared baja de babor, de arriba abajo
        poner(-(1.95 - 0.107 * s), 0.003 + 0.379 * s, 1.0, 0.28 * min(1.0, s / 0.4))
    return pts


def seccion(xw, z, nx, nz, medio, alto, nlado=8, nf=5, href=None):
    """Seccion doblada que abraza las dos paredes en el inglete: un ala apoya en la pared del pasillo A (se aparta
    hacia -Y), la otra en la del B (hacia +X), y en medio un chaflan redondo (curva de Bezier sobre el punto donde
    se cortan las dos caras desplazadas). En la arista de dentro (convexa) el chaflan envuelve el canto; en el
    rincon de fuera (concavo) las alas empiezan donde se cortan las caras, mas REDONDO.
    alto(s): separacion de la pared, s de -1 (punta del ala A) a 1 (punta del ala B), 0 en el chaflan.
    Devuelve siempre nlado + 1 + nf + nlado + 1 puntos, del ala A al ala B."""
    P = Vector((xw, -xw, z))
    nA, nB = Vector((nx, 0.0, nz)).normalized(), Vector((0.0, -nx, nz)).normalized()
    dA, dB = Vector((0.0, -1.0, 0.0)), Vector((1.0, 0.0, 0.0))
    m = (nA + nB) / (1.0 + nA.dot(nB))         # donde se cortan las dos caras desplazadas una unidad
    h0 = alto(0.0)
    # href: la altura que manda donde empiezan las alas en el rincon (la misma para todas las capas, que casen)
    dc = (m * (h0 if href is None else href)).dot(dA)   # > 0 en el rincon concavo
    e = dc + REDONDO if dc > 1e-4 else 0.0
    pts = []
    for j in range(nlado + 1):                 # ala A, de la punta al chaflan
        s = -1 + j / nlado
        pts.append(P + dA * (e + (-s) * medio) + nA * alto(s))
    tA, tB, Q = P + dA * e + nA * h0, P + dB * e + nB * h0, P + m * h0
    for k in range(1, nf + 1):
        t = k / (nf + 1)
        pts.append(tA * (1 - t) ** 2 + Q * (2 * t * (1 - t)) + tB * t * t)
    for j in range(nlado + 1):                 # ala B, del chaflan a la punta
        s = j / nlado
        pts.append(P + dB * (e + s * medio) + nB * alto(s))
    return pts


def barrido(bm, anillos):
    """Une anillos cerrados del mismo numero de puntos y tapa los extremos."""
    filas = [[bm.verts.new(p) for p in an] for an in anillos]
    n = len(filas[0])
    for i in range(len(filas) - 1):
        a, b = filas[i], filas[i + 1]
        for j in range(n):
            bm.faces.new((a[j], a[(j + 1) % n], b[(j + 1) % n], b[j]))
    bm.faces.new(list(reversed(filas[0])))
    bm.faces.new(filas[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)


def cuaderna_inglete():
    linea = linea_inglete()
    hc, prof = CUAD_ANCHO / 2, 0.17
    pe, fondo = 2.4, 0.30
    sup = lambda s: (1 - abs(s) ** pe) ** (1 / pe)
    # cuaderna de acero, de 25 cm, sobresale 17 cm de cada pared; su espalda va pegada a las dos paredes
    bc = bmesh.new()
    an = []
    for (xw, z, nx, nz) in linea:
        delante = seccion(xw, z, nx, nz, hc, lambda s: prof, nlado=2, href=prof + fondo)
        espalda = seccion(xw, z, nx, nz, hc, lambda s: 0.0, nlado=2, href=prof + fondo)
        an.append(delante + list(reversed(espalda)))
    barrido(bc, an)
    o = objeto_bm(ANG, "ang_cuaderna_inglete", bc, M("estructura_calida"), bisel=0.01, seg=2)
    o.matrix_world = T(ORIGEN_ANG)
    # parachoques: seccion de cojin (superelipse) por delante de la cuaderna, doblada igual; su espalda es la
    # cara de delante de la cuaderna
    bp = bmesh.new()
    an = []
    for (xw, z, nx, nz) in linea:
        delante = seccion(xw, z, nx, nz, PARA_ANCHO / 2, lambda s: prof + fondo * sup(s), nlado=7, href=prof + fondo)
        espalda = seccion(xw, z, nx, nz, PARA_ANCHO / 2, lambda s: prof, nlado=7, href=prof + fondo)
        an.append(delante + list(reversed(espalda[1:-1])))
    barrido(bp, an)
    o = objeto_bm(ANG, "ang_parachoques_inglete", bp, M("vivo_cuero"))
    o.matrix_world = T(ORIGEN_ANG)


def pletina_inglete():
    """Una sola pletina sobre el corte del suelo, de pared a pared, al ras del suelo (no se monta sobre nada):
    pasarela, cantos, rejillas y zanjas se recortan contra ella, con una junta de goma al ras a cada lado.
    Sobre ella apoyan el pie de la cuaderna del inglete y los zocalos."""
    w = N_INGLETE
    t = Vector((1, -1, 0)).normalized()           # a lo largo del inglete
    r2 = math.sqrt(2)
    largo = 2.05 * r2                             # entra bajo las paredes bajas: sin rendija
    R = Matrix((t, w, (0, 0, 1))).transposed().to_4x4()   # local x -> t, local y -> w
    bm = bmesh.new()
    caja(bm, (-largo, -PIE, -0.05), (largo, PIE, 0.0), mi=0, M=R)
    for sg in (-1, 1):
        caja(bm, (-largo, sg * (PIE + 0.004) - 0.004, -0.04), (largo, sg * (PIE + 0.004) + 0.004, 0.0), mi=1, M=R)
    for i in range(5):                            # pernos solo donde se ven, entre los zocalos
        k = (-1.0 + 0.5 * i) * r2
        for q in (-PIE + 0.06, PIE - 0.06):
            p = t * k + w * q
            perno(bm, (p.x, p.y, 0.0), (0, 0, 1), r=0.014, h=0.004, mi=2)
    o = objeto_bm(ANG, "ang_pletina_inglete", bm, [M("estructura_calida"), M("goma_calida"), M("metal_calido")],
                  bisel=0.003, seg=2)
    o.matrix_world = T(ORIGEN_ANG)


def main():
    codo()
    angulo()


main()
