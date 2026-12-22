# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Fragata humana ligera y pesada (docs/naves/01b-fragata.md) para Nebulosa.
#
# La normal es la nave inicial (nave_epsilon.blend, hecha a mano) y este guion no la toca: abre el .blend,
# lo transforma en memoria y exporta, sin guardarlo nunca. Se ejecuta sin abrir Blender a mano:
#     blender --background ..\nave_epsilon\nave_epsilon.blend --python construir_fragata.py
# Por defecto escribe fragata_ligera.gltf y fragata_pesada.gltf (y sus .bin) en game/assets/modelos. Con
# EPSILON_DESTINO, en otra carpeta; con EPSILON_VARIANTES ("ligera", "pesada"), solo esas. Las texturas
# son las de la nave inicial: se exporta a una carpeta temporal y solo se copian el .gltf y el .bin.
#
# Ejes de Blender, en metros: proa a +Y, arriba +Z, babor a -X, origen a media eslora. Las piezas
# conservan los nombres de la nave inicial, que deciden su zona (ZoneOfPart, HullZones.cpp).
# Anclajes: nodos vacios hp_torreta_N con +Z hacia fuera del casco y los extras tipo/ranura/base.

import bpy, math, os, shutil, sys, tempfile
from mathutils import Matrix, Vector

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.normpath(os.path.join(AQUI, "..", "..", ".."))
FUENTE = os.path.join(RAIZ, "assets", "modelos", "nave_epsilon", "nave_epsilon.blend")
DESTINO = os.environ.get("EPSILON_DESTINO", os.path.join(RAIZ, "game", "assets", "modelos"))
ELEGIDAS = [v for v in os.environ.get("EPSILON_VARIANTES", "ligera,pesada").split(",") if v]
COLECCION = "Nave_Epsilon"

# Tabla de parametros. escala: eslora de la clase / 1,5 km de la normal (kShipClasses), aplicada a toda
# la nave; el resto, sobre la nave ya escalada.
#   radiadores: escala de los paneles de popa   sin_cupula_inferior: quita la cupula de sensores
#   extra: anclajes nuevos (ranura, pieza en la que se apoya, y del eje en m, angulo alrededor del eje Y:
#          0 = arriba, 180 = abajo, -45 = arriba a babor), en medidas de la nave inicial
#   pesadas: ranuras con base pesada (barbetas para la torreta de 58 m), que crecen con barbeta
#   blindaje: costillas en los tanques y faldon ceramico en el platillo
#   silueta: "esbelta" (un anillo, tres tanques, espina, cuello y cabeza finos) o "herradura" (cabina
#            central y parachoques en herradura); motores: 3 o 6; radiadores: 2 o 4 paneles (en X); None deja la forma de la normal
VARIANTES = {
    "ligera": dict(archivo="fragata_ligera.gltf", escala=1.2 / 1.5, radiadores=0.85, sin_cupula_inferior=True,
                   extra=[], pesadas=[], barbeta=1.0, blindaje=False, silueta="esbelta"),
    "pesada": dict(archivo="fragata_pesada.gltf", escala=1.9 / 1.5, radiadores=1.15, sin_cupula_inferior=False,
                   extra=[(7, "espina_central", -50.0, 0.0), (8, "espina_central", -50.0, 180.0),
                          (9, "nucleo_modulo_popa", -505.0, -90.0)],
                   pesadas=[5, 6], barbeta=1.5, blindaje=True, silueta="herradura", motores=6, paneles=4,
                   hexagonos=True),
}
# Silueta esbelta, en medidas de la nave inicial
ESBELTA = dict(espina=0.72, tanques=0.8, cabeza_x=0.68, cabeza_z=0.8, avance=90.0, cuello=0.45, cuello_fin=290.0)
# Silueta en herradura (boceto del 2026-12-18), en medidas de la nave inicial: la cabina es un cilindro de
# radio cabina_r desde cabina_desde_y hasta centro_y y una nariz de largo nariz (la cabina va dentro);
# alrededor, el parachoques: arco de elipse (semiejes x, y del borde de dentro y de fuera) de -fin_ang a
# +fin_ang grados desde la proa, seccion eliptica de alto choque_alto, bloques separados hueco_ang grados y
# puntas que se cierran en redondo en punta_ang grados. La placa que los une mide placa m en medio y engorda
# hasta placa_junto_cabina y placa_junto_choque junto a cada cuerpo; entre agujero_u la placa se abre en un
# anillo cruzado por amortiguadores radiales cada paso grados, con bisagras y tapas de blindaje solapadas
HERRADURA = dict(centro_y=470.0, cabina_r=55.0, cabina_desde_y=200.0, nariz=110.0,
                 choque_in=(100.0, 170.0), choque_out=(190.0, 260.0), choque_alto=56.0, fin_ang=135.0,
                 punta_ang=14.0, bloques=11, hueco_ang=1.2, placa=12.0, placa_junto_cabina=34.0,
                 placa_junto_choque=22.0, agujero_u=(0.25, 0.75),
                 amortiguador=dict(paso=5.0, camisa_r=2.4, vastago_r=1.3, ojo_r=2.6, horquilla=4.0, tapa_ancho=7.5, tapa_parte=0.6,
                                   tapa_grueso=1.2),
                 antenas=dict(franja_ang=(-100.0, -50.0, 0.0, 50.0, 100.0), franja_u=0.88, hex_r=5.0, hex_alto=1.4,
                              largo=16.0, grosor=0.5, frente_ang=(-21.0, -7.0, 7.0, 21.0), carenado=(5.0, 14.0, 4.5),
                              frente_largo=24.0),
                 esclusas=dict(centro=0.0, base=(0.6, 0.5), base_hombro=0.6, base_grueso=1.5, base_metida=3.0, esclusa_r=5.0, esclusa_largo=6.0,
                               esclusa_x=0.4, rendija_x=-0.4, rendija=(6.0, 12.0), lamas=4),
                 emisor_y=20.0, ranuras_z=-3.0, bahia=-35.0)
# Seis motores: centro (x, z) de cada uno antes de moverlo (principal o gondola, original 0 o copia girada 1),
# radio al que se apartan del eje, escala de cada motor y ensanche del carenado de popa
SEIS_CENTROS = {("principal", 0): (0.0, 65.9), ("babor", 0): (-57.1, -32.9), ("estribor", 0): (57.1, -32.9),
                ("principal", 1): (0.0, -65.9), ("estribor", 1): (57.1, 32.9), ("babor", 1): (-57.1, 32.9)}
HEX_RADIO, HEX_GRUESO = 1.4, 6.0   # zocalo hexagonal de las torretas: radio sobre la base y grueso (m)
MOTOR_RADIO, MOTOR_ESCALA, MOTOR_CARENADO, MOTOR_Y = 92.0, 0.8, 1.15, -760.0
CABEZA = ("puente_", "proa_")   # piezas de la cabeza; ademas hp_torreta_1..4 y atraque
BASE_MODELO = "nucleo_ranura_torreta_5"   # la base de torreta que se copia para las ranuras nuevas
ALTURA_ANCLA = 2.6                        # m del origen de la base a su anclaje (93,5 - 90,9 en la ranura 5)


def objetos():
    return [o for o in bpy.data.collections[COLECCION].all_objects]


def escalar_todo(s):
    """Escala uniforme: la malla de cada pieza y la posicion de cada objeto en su padre (todos sin escala)."""
    S = Matrix.Scale(s, 4)
    for me in {o.data for o in objetos() if o.type == "MESH"}:
        me.transform(S)
    for o in objetos():
        o.location = o.location * s


def escalar_en_torno(o, centro, fx, fy, fz):
    """Escala la malla de o alrededor de un punto del mundo (o sin rotacion ni escala)."""
    c = centro - o.matrix_world.translation
    M = Matrix.Translation(c) @ Matrix.Diagonal((fx, fy, fz, 1.0)) @ Matrix.Translation(-c)
    o.data.transform(M)


# Piezas que forman la piel de cada sitio: se toma la mas exterior (la espina va forrada de ventanales).
PIEL = {"espina_central": ["espina_central", "espina_ventanales"],
        "nucleo_modulo_popa": ["nucleo_modulo_popa", "espina_ventanales", "nucleo_carenado_motores"]}


def superficie(nombre, y, angulo):
    """Punto mas exterior de la piel de una pieza en el plano y, mirando desde el eje con ese angulo."""
    a = math.radians(angulo)
    d = Vector((math.sin(a), 0.0, math.cos(a)))
    mejor = None
    for pieza in PIEL.get(nombre, [nombre]):
        o = bpy.data.objects.get(pieza)
        if not o: continue
        inv = o.matrix_world.inverted()
        lejos = inv @ (Vector((0.0, y, 0.0)) + d * 1000.0)   # desde fuera hacia el eje: la cara de fuera
        hit, loc, _, _ = o.ray_cast(lejos, (inv.to_3x3() @ -d).normalized())
        if hit:
            p = o.matrix_world @ loc
            if mejor is None or (p - Vector((0.0, y, 0.0))).length > (mejor - Vector((0.0, y, 0.0))).length:
                mejor = p
    assert mejor is not None, f"sin superficie en {nombre} y={y} angulo={angulo}"
    return mejor, d


def ranura_nueva(n, pieza, y, angulo, root):
    base = bpy.data.objects[BASE_MODELO]
    punto, d = superficie(pieza, y, angulo)
    rot = Matrix.Rotation(math.radians(angulo), 4, "Y")
    me = base.data.copy()
    zona = "nucleo" if pieza.startswith("nucleo") else "espina"
    o = bpy.data.objects.new(f"{zona}_ranura_torreta_{n}", me)
    bpy.data.collections[COLECCION].objects.link(o)
    o.parent = root
    # La base y el anclaje de la ranura 5 miran hacia arriba (+Z): se giran alrededor del eje Y.
    o.matrix_world = Matrix.Translation(punto) @ rot @ base.matrix_world.to_quaternion().to_matrix().to_4x4()
    e = bpy.data.objects.new(f"hp_torreta_{n}", None)
    bpy.data.collections[COLECCION].objects.link(e)
    e.parent = root
    e.empty_display_size = 6.0
    modelo = bpy.data.objects["hp_torreta_5"]
    e.matrix_world = Matrix.Translation(punto + d * ALTURA_ANCLA) @ rot @ modelo.matrix_world.to_quaternion().to_matrix().to_4x4()
    e["tipo"] = "torreta"
    e["ranura"] = n


def costillas_tanques():
    """Cuatro aros de blindaje sobre cada tanque de bodega (su eje va a lo largo de Y)."""
    import bmesh
    mat = bpy.data.materials["acero_blindaje"]
    root = bpy.data.objects[COLECCION]
    for i in range(1, 7):
        t = bpy.data.objects.get(f"bodega_{i}")
        if not t: continue
        pts = [t.matrix_world @ v.co for v in t.data.vertices]
        lo = Vector([min(p[k] for p in pts) for k in range(3)])
        hi = Vector([max(p[k] for p in pts) for k in range(3)])
        cx, cz = (lo.x + hi.x) / 2, (lo.z + hi.z) / 2
        r = (hi.z - lo.z) / 2 * 1.05
        largo = hi.y - lo.y
        bm = bmesh.new()
        for k in range(4):
            yc = lo.y + largo * (0.30 + 0.16 * k)
            res = bmesh.ops.create_cone(bm, cap_ends=True, segments=32, radius1=r, radius2=r, depth=largo * 0.035)
            m = Matrix.Translation((cx, yc, cz)) @ Matrix.Rotation(math.radians(90), 4, "X")
            bmesh.ops.transform(bm, matrix=m, verts=res["verts"])
        me = bpy.data.meshes.new(f"bodega_{i}_costillas")
        bm.to_mesh(me); bm.free()
        me.materials.append(mat)
        o = bpy.data.objects.new(f"bodega_{i}_costillas", me)
        bpy.data.collections[COLECCION].objects.link(o)
        o.parent = root


def faldon_platillo():
    """Faldon ceramico: una copia de la franja del canto del platillo, algo mayor, en ceramica."""
    f = bpy.data.objects["puente_franja"]
    me = f.data.copy()
    me.materials.clear()
    me.materials.append(bpy.data.materials["ceramica_ablativa"])
    o = bpy.data.objects.new("puente_blindaje_faldon", me)
    bpy.data.collections[COLECCION].objects.link(o)
    o.parent = f.parent
    o.matrix_world = f.matrix_world.copy()
    pts = [f.matrix_world @ v.co for v in me.vertices]
    cy = (min(p.y for p in pts) + max(p.y for p in pts)) / 2
    escalar_en_torno(o, Vector((0.0, cy, 0.0)), 1.03, 1.015, 1.12)


def aplicar(o, M):
    """Lleva la pieza por la transformacion M del mundo: en la malla (copia propia), o el punto si es un vacio."""
    if o.type == "MESH":
        o.data = o.data.copy()
        W = o.matrix_world
        o.data.transform(W.inverted() @ M @ W)
    else:
        p = o.matrix_world.translation.copy()
        o.matrix_world = Matrix.Translation(M @ p - p) @ o.matrix_world


def en_eje(fx, fy, fz, y0=0.0):
    """Escala alrededor del eje de la nave (x = z = 0), con y fija en y0."""
    c = Vector((0.0, y0, 0.0))
    return Matrix.Translation(c) @ Matrix.Diagonal((fx, fy, fz, 1.0)) @ Matrix.Translation(-c)


def es_cabeza(o):
    return o.name.startswith(CABEZA) or o.name == "atraque" or o.name in [f"hp_torreta_{i}" for i in range(1, 5)]


def quitar(pred):
    for o in [o for o in objetos() if pred(o)]:
        bpy.data.objects.remove(o, do_unlink=True)


def tubo(nombre, a, b, r, mat, root):
    """Cilindro de radio r de a a b (puntos del mundo), con tapas."""
    import bmesh
    a, b = Vector(a), Vector(b)
    eje = b - a
    bm = bmesh.new()
    res = bmesh.ops.create_cone(bm, cap_ends=True, segments=40, radius1=r, radius2=r, depth=eje.length)
    rot = Vector((0.0, 0.0, 1.0)).rotation_difference(eje.normalized()).to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation((a + b) / 2) @ rot, verts=res["verts"])
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = True
    me.materials.append(mat)
    o = bpy.data.objects.new(nombre, me)
    bpy.data.collections[COLECCION].objects.link(o)
    o.parent = root
    return o


def silueta_esbelta(root):
    E = ESBELTA
    quitar(lambda o: o.name.startswith(("rotor2_", "espina_cojinete_2")) or o.name == "rotor_2")
    quitar(lambda o: any(o.name == f"bodega_{i}" or o.name.startswith(f"bodega_{i}_") for i in (2, 4, 6)))
    for o in objetos():
        if o.name.startswith("espina_") and o.name != "espina_cuello":
            aplicar(o, en_eje(E["espina"], 1.0, E["espina"]))
        elif o.name.startswith("bodega_"):
            aplicar(o, en_eje(E["tanques"], 1.0, E["tanques"]))
        elif es_cabeza(o):
            aplicar(o, Matrix.Translation((0.0, E["avance"], 0.0)) @ en_eje(E["cabeza_x"], 1.0, E["cabeza_z"]))
    cuello = bpy.data.objects["espina_cuello"]
    aplicar(cuello, en_eje(E["cuello"], (E["cuello_fin"] - 140.0) / 82.0, E["cuello"], 140.0))


def pieza_bm(nombre, bm, mat, root, suave=True):
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = suave
    me.materials.append(mat)
    o = bpy.data.objects.new(nombre, me)
    bpy.data.collections[COLECCION].objects.link(o)
    o.parent = root
    return o


def facetado(nombre, verts, caras, mat, root):
    """Malla de caras planas (sombreado plano: cada triangulo se ve como un panel)."""
    import bmesh
    bm = bmesh.new()
    vs = [bm.verts.new(v) for v in verts]
    for c in caras:
        try: bm.faces.new([vs[i] for i in c])
        except ValueError: pass
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return pieza_bm(nombre, bm, mat, root, suave=False)


def banda_u(nombre, yc, r_in, r_out, z0, z1, y_fin, tramos, hueco, mat, root, abre=0.0, eliptica=False,
            redondeo=0.0):
    """Banda en U alrededor de (0, yc), abierta hacia atras: un arco de 180 grados por delante y dos patas
    rectas hasta y_fin. tramos > 1 la parte en bloques con un hueco (en m) entre ellos; abre ensancha el
    final de las patas hacia fuera. eliptica da a la seccion forma de elipse (redonda de arriba abajo) en
    vez de rectangulo; redondeo (m) curva hacia delante el filo de atras de las patas, que acaban en punta
    redonda."""
    import bmesh
    pares = []   # (interior, exterior, factor de grueso) de la pata de babor a la de estribor
    patas = 24
    largo_pata = yc - y_fin

    def pata(t, sx):
        y = y_fin + largo_pata * t
        f = abre * (1 - t) ** 2
        w = 1.0
        if redondeo > 0 and largo_pata * t < redondeo:
            u = 1.0 - largo_pata * t / redondeo
            w = max(0.08, math.sqrt(max(0.0, 1.0 - u * u)))
        ri, ro = r_in, r_in + (r_out + f - r_in) * w
        return ((sx * ri, y), (sx * ro, y), w)

    for i in range(patas + 1):
        pares.append(pata(i / patas, -1))
    for i in range(1, 72):
        a = math.pi * (-0.5 + i / 72)
        pares.append(((r_in * math.sin(a), yc + r_in * math.cos(a)), (r_out * math.sin(a), yc + r_out * math.cos(a)), 1.0))
    for i in range(patas, -1, -1):
        pares.append(pata(i / patas, 1))
    largo = [0.0]
    for k in range(1, len(pares)):
        c0 = (Vector(pares[k - 1][0]) + Vector(pares[k - 1][1])) / 2
        c1 = (Vector(pares[k][0]) + Vector(pares[k][1])) / 2
        largo.append(largo[-1] + (c1 - c0).length)
    total = largo[-1]
    zm, za = (z0 + z1) / 2, (z1 - z0) / 2
    lados = 24 if eliptica else 4

    def seccion(pi_, po, w):
        if not eliptica:
            return [(pi_.x, pi_.y, z0), (po.x, po.y, z0), (po.x, po.y, z1), (pi_.x, pi_.y, z1)]
        c = (pi_ + po) / 2; r = (po - pi_) / 2
        return [(c.x + r.x * math.cos(t), c.y + r.y * math.cos(t), zm + za * w * math.sin(t))
                for t in (2 * math.pi * j / lados for j in range(lados))]

    bm = bmesh.new()
    for b in range(tramos):
        ini = total * b / tramos + (hueco / 2 if tramos > 1 else 0)
        fin = total * (b + 1) / tramos - (hueco / 2 if tramos > 1 else 0)

        def punto(s):
            k = next((j for j in range(1, len(largo)) if largo[j] >= s), len(largo) - 1)
            u = (s - largo[k - 1]) / max(1e-6, largo[k] - largo[k - 1])
            a0, a1 = pares[k - 1], pares[k]
            return Vector(a0[0]).lerp(Vector(a1[0]), u), Vector(a0[1]).lerp(Vector(a1[1]), u), a0[2] + (a1[2] - a0[2]) * u

        cortes = [ini] + [s for s in largo if ini < s < fin] + [fin]
        anillos = [[bm.verts.new(p) for p in seccion(*punto(s))] for s in cortes]
        for a0, a1 in zip(anillos, anillos[1:]):
            for j in range(lados):
                bm.faces.new((a0[j], a0[(j + 1) % lados], a1[(j + 1) % lados], a1[j]))
        bm.faces.new(list(reversed(anillos[0]))); bm.faces.new(anillos[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return pieza_bm(nombre, bm, mat, root, suave=eliptica)


def barrido(nombre, yc, ang_fin, seccion, pasos, tramos, hueco_ang, mat, root, suave=True):
    """Barre una seccion a lo largo de un arco de elipse alrededor de (0, yc), desde -ang_fin hasta +ang_fin
    grados (0 = proa, 180 = popa). seccion(theta, fraccion) da los puntos (x, y, z) de la seccion en ese
    angulo; fraccion va de 0 a 1 en cada bloque, para redondear sus extremos. tramos > 1 lo parte en bloques
    separados hueco_ang grados, o una lista de (desde, hasta) en grados con los tramos que se quieren."""
    import bmesh
    bm = bmesh.new()
    if isinstance(tramos, list):
        rangos = tramos
    else:
        ancho = 2 * ang_fin / tramos
        rangos = [(-ang_fin + b * ancho + (hueco_ang / 2 if tramos > 1 else 0),
                   -ang_fin + (b + 1) * ancho - (hueco_ang / 2 if tramos > 1 else 0)) for b in range(tramos)]
    for a0, a1 in rangos:
        n = max(2, int(pasos * (a1 - a0) / (2 * ang_fin)))
        anillos = []
        for i in range(n + 1):
            th = math.radians(a0 + (a1 - a0) * i / n)
            # fraccion a lo largo de todo el arco (0 y 1 en sus dos extremos)
            f = (a0 + (a1 - a0) * i / n + ang_fin) / (2 * ang_fin)
            anillos.append([bm.verts.new(p) for p in seccion(th, f)])
        k = len(anillos[0])
        for r0, r1 in zip(anillos, anillos[1:]):
            for j in range(k):
                bm.faces.new((r0[j], r0[(j + 1) % k], r1[(j + 1) % k], r1[j]))
        bm.faces.new(list(reversed(anillos[0]))); bm.faces.new(anillos[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.01)
    return pieza_bm(nombre, bm, mat, root, suave=suave)


def elipse(ax, ay, yc, th):
    return Vector((ax * math.sin(th), yc + ay * math.cos(th), 0.0))


def detalle_esfera(nombre, centro, r, mat, root):
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=16, v_segments=8, radius=r)
    bmesh.ops.translate(bm, vec=Vector(centro), verts=bm.verts)
    return pieza_bm(nombre, bm, mat, root)


def detalle_caja(nombre, centro, tam, giro_z, mat, root):
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.transform(bm, matrix=Matrix.Translation(centro) @ Matrix.Rotation(giro_z, 4, "Z") @
                        Matrix.Diagonal((tam[0], tam[1], tam[2], 1.0)), verts=bm.verts)
    return pieza_bm(nombre, bm, mat, root, suave=False)


def silueta_herradura(root):
    """Cabeza del boceto del 2026-12-18: en el centro, la cabina, una capsula larga que sigue al cuello y
    acaba en una nariz redonda con un aro; alrededor, un parachoques en arco de elipse, de seccion eliptica,
    partido en bloques y con las puntas redondas; entre los dos, una placa delgada que se curva para unirse a
    los dos cuerpos, con mecanismos y antenas."""
    import bmesh
    H = HERRADURA
    m = bpy.data.materials
    deja = ("puente_ranura_torreta_", "puente_bahia_")
    quitar(lambda o: (o.name.startswith("puente_") and not o.name.startswith(deja)) or o.name == "proa_escudo")
    yc, rc = H["centro_y"], H["cabina_r"]
    # Cabina: cilindro del cuello hasta yc y media esfera alargada por delante, con su aro
    tubo("puente_cabina_casco", (0.0, H["cabina_desde_y"], 0.0), (0.0, yc, 0.0), rc, m["casco_puente"], root)
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=48, v_segments=24, radius=1.0)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.y < -1e-4], context="VERTS")
    bmesh.ops.transform(bm, matrix=Matrix.Translation((0.0, yc, 0.0)) @ Matrix.Diagonal((rc, H["nariz"], rc, 1.0)),
                        verts=bm.verts)
    pieza_bm("puente_cabina_nariz", bm, m["casco_puente"], root)
    banda_u("puente_cabina_aro", yc, rc * 1.02, rc * 1.12, -6.0, 6.0, yc - 60.0, 1, 0.0, m["metal_gris"], root)
    # Parachoques: arco de elipse con seccion eliptica; sus dos colas acaban en cara plana de cantos suaves
    (axi, ayi), (axo, ayo) = H["choque_in"], H["choque_out"]
    alto, fin = H["choque_alto"] / 2, H["fin_ang"]
    punta = H["punta_ang"] / (2 * fin)

    def sec_choque(th, f):
        pi_, po = elipse(axi, ayi, yc, th), elipse(axo, ayo, yc, th)
        c, r = (pi_ + po) / 2, (po - pi_) / 2
        d = min(f, 1 - f)
        # Cola cortada: cara plana con el canto redondeado (superelipse en vez de cuarto de circulo)
        w = 1.0 if d >= punta else max(0.05, (1 - (1 - d / punta) ** 6) ** (1 / 6))
        return [(c.x + r.x * w * math.cos(t), c.y + r.y * w * math.cos(t), alto * w * math.sin(t))
                for t in (2 * math.pi * j / 24 for j in range(24))]
    barrido("puente_parachoques", yc, fin, sec_choque, 240, H["bloques"], H["hueco_ang"], m["casco_puente"], root)
    # Placa: de la cabina al parachoques, gruesa junto a los dos y fina en medio, para que parezca unida
    hc, hm, hb = H["placa_junto_cabina"], H["placa"] / 2, H["placa_junto_choque"]

    def borde_placa(th):
        return (elipse(rc * 0.85, (H["nariz"] if math.cos(th) >= 0 else rc) * 0.85, yc, th),
                elipse(axi + 12.0, ayi + 12.0, yc, th))

    def sec_placa(u0, u1):
        def sec(th, f):
            pi_, po = borde_placa(th)
            arriba, abajo = [], []
            for j in range(13):
                u = u0 + (u1 - u0) * j / 12
                h = hm + (hc - hm) * (1 - u) ** 3 + (hb - hm) * u ** 3
                p = pi_.lerp(po, u)
                arriba.append((p.x, p.y, h)); abajo.append((p.x, p.y, -h))
            return arriba + list(reversed(abajo))
        return sec
    # La placa en dos franjas, la de la cabina y la del parachoques, separadas por un anillo abierto que
    # cruzan los amortiguadores, para que el golpe en el parachoques no pase entero a la cabina
    fin_p = fin - H["punta_ang"] * 0.5
    u0, u1 = H["agujero_u"]
    barrido("puente_placa", yc, fin_p, sec_placa(0.0, u0 + 0.02), 160, 1, 0.0, m["metal_gris"], root)
    barrido("puente_placa_exterior", yc, fin_p, sec_placa(u1 - 0.02, 1.0), 160, 1, 0.0, m["metal_gris"], root)
    # Entre las dos franjas, un anillo abierto lleno de amortiguadores radiales, cada uno con una bisagra en
    # cada punta (placa de apoyo, dos orejas, bulon y ojo) y tapado arriba y abajo por dos placas de
    # blindaje que se solapan sin unirse: una sale de la cabina y otra del parachoques, para que el
    # amortiguador pueda encogerse. Todo se junta al final en una sola pieza.
    gris, blindaje = m["metal_gris"], m["acero_blindaje"]
    A = H["amortiguador"]
    hechos = []
    def guarda(o): hechos.append(o); return o
    ang, k = -fin_p + A["paso"] / 2, 0
    while ang < fin_p - A["paso"] / 2 + 1e-6:
        th = math.radians(ang)
        pi_, po = borde_placa(th)
        pa, pb = pi_.lerp(po, u0 - 0.01), pi_.lerp(po, u1 + 0.01)
        radial = (pb - pa).normalized()
        giro = math.atan2(radial.y, radial.x)
        camisa_fin = pa.lerp(pb, 0.55)
        guarda(tubo(f"puente_amortiguador_{k}_camisa", pa + radial * A["horquilla"], camisa_fin, A["camisa_r"], gris, root))
        guarda(tubo(f"puente_amortiguador_{k}_vastago", camisa_fin - radial * 4.0, pb - radial * A["horquilla"],
                    A["vastago_r"], gris, root))
        guarda(tubo(f"puente_amortiguador_{k}_collar", camisa_fin - radial * 2.0, camisa_fin + radial * 1.0,
                    A["camisa_r"] * 1.25, gris, root))
        tang = Vector((radial.y, -radial.x, 0.0))
        for e, q, hacia in (("a", pa, radial), ("b", pb, -radial)):
            guarda(detalle_caja(f"puente_amortiguador_{k}{e}_apoyo", q + hacia * 1.0,
                                (2.0, A["ojo_r"] * 3.0, A["ojo_r"] * 3.4), math.atan2(hacia.y, hacia.x), blindaje, root))
            ojo = q + hacia * A["horquilla"] * 0.6
            for lado in (1, -1):
                guarda(detalle_caja(f"puente_amortiguador_{k}{e}_oreja{lado}", ojo - hacia * A["horquilla"] * 0.2 +
                                    Vector((0, 0, lado * A["ojo_r"] * 1.15)), (A["horquilla"] * 1.2, A["ojo_r"] * 2.2, 1.2),
                                    math.atan2(hacia.y, hacia.x), blindaje, root))
            guarda(tubo(f"puente_amortiguador_{k}{e}_ojo", ojo - tang * A["ojo_r"] * 0.5, ojo + tang * A["ojo_r"] * 0.5,
                        A["ojo_r"], gris, root))
            guarda(tubo(f"puente_amortiguador_{k}{e}_bulon", ojo - Vector((0, 0, A["ojo_r"] * 1.7)),
                        ojo + Vector((0, 0, A["ojo_r"] * 1.7)), A["ojo_r"] * 0.35, gris, root))
        # Tapas: la de la cabina cubre del 0 al 60 % y la del parachoques del 40 al 100 %, un poco mas alta
        largo = (pb - pa).length
        # Cada tapa cubre solo su amortiguador: mas estrecha que el hueco entre vecinos, para que no se toquen
        vecino = borde_placa(th + math.radians(A["paso"]))
        hueco = (vecino[0].lerp(vecino[1], u0) - pa).length
        ancho_tapa = min(A["tapa_ancho"], hueco * A["tapa_parte"])
        for lado in (1, -1):
            for t0, t1, extra, nombre in ((0.0, 0.6, 0.0, "cabina"), (0.4, 1.0, A["tapa_grueso"] * 1.3, "choque")):
                c0, c1 = pa.lerp(pb, t0), pa.lerp(pb, t1)
                z = lado * (A["ojo_r"] * 1.9 + A["tapa_grueso"] / 2 + extra)
                guarda(detalle_caja(f"puente_amortiguador_{k}_tapa_{nombre}{'a' if lado > 0 else 'b'}",
                                    (c0 + c1) / 2 + Vector((0, 0, z)), ((t1 - t0) * largo, ancho_tapa, A["tapa_grueso"]),
                                    giro, blindaje, root))
        ang += A["paso"]; k += 1
    # Juntar los cientos de piezas pequenas en una sola malla
    bpy.ops.object.select_all(action="DESELECT")
    for o in hechos: o.select_set(True)
    bpy.context.view_layer.objects.active = hechos[0]
    bpy.ops.object.join()
    hechos[0].name = "puente_amortiguadores"
    # Antenas: en la franja del parachoques, bases hexagonales finas con una antena corta y tres filamentos;
    # al frente del parachoques, antenas con carenado
    AN = H["antenas"]
    hechas = []
    for k, ang in enumerate(AN["franja_ang"]):
        th = math.radians(ang)
        pi_, po = borde_placa(th)
        u = AN["franja_u"]
        q = pi_.lerp(po, u)
        h_ = hm + (hc - hm) * (1 - u) ** 3 + (hb - hm) * u ** 3
        base = q + Vector((0, 0, h_))
        bm = bmesh.new()
        res = bmesh.ops.create_cone(bm, cap_ends=True, segments=6, radius1=AN["hex_r"], radius2=AN["hex_r"] * 0.85,
                                    depth=AN["hex_alto"])
        bmesh.ops.translate(bm, vec=base + Vector((0, 0, AN["hex_alto"] / 2 - 0.3)), verts=res["verts"])
        hechas.append(pieza_bm(f"puente_antena_{k}_hexagono", bm, m["acero_blindaje"], root, suave=False))
        tope = base + Vector((0, 0, AN["hex_alto"]))
        hechas.append(tubo(f"puente_antena_{k}", tope, tope + Vector((0, 0, AN["largo"])), AN["grosor"], m["metal_gris"], root))
        hechas.append(detalle_esfera(f"puente_antena_{k}_punta", tope + Vector((0, 0, AN["largo"])), AN["grosor"] * 2.2,
                                     m["metal_gris"], root))
        for j in range(3):   # filamentos alrededor, algo abiertos hacia fuera
            a = math.radians(30 + 120 * j)
            pie = tope + Vector((math.cos(a), math.sin(a), 0)) * AN["hex_r"] * 0.55
            punta = pie + Vector((math.cos(a) * 1.8, math.sin(a) * 1.8, AN["largo"] * (0.55 + 0.12 * j)))
            hechas.append(tubo(f"puente_antena_{k}_filamento_{j}", pie, punta, AN["grosor"] * 0.45, m["metal_gris"], root))
    # Frente del parachoques: carenado en forma de gota sobre el lomo, mirando a proa, y una antena que sale de
    # su nariz apuntando hacia delante
    (axi_, ayi_), (axo_, ayo_) = H["choque_in"], H["choque_out"]
    for k, ang in enumerate(AN["frente_ang"]):
        th = math.radians(ang)
        c = (elipse(axi_, ayi_, yc, th) + elipse(axo_, ayo_, yc, th)) / 2
        z = H["choque_alto"] / 2 - 1.0
        cx_, cy_, cz_ = AN["carenado"]
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=24, v_segments=12, radius=1.0)
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < -1e-4], context="VERTS")
        for v in bm.verts:   # gota: afilada hacia atras (hacia la cabina)
            if v.co.y < 0: v.co.x *= 1 + v.co.y * 0.6; v.co.z *= 1 + v.co.y * 0.4
        giro = 0.0   # la gota mira a proa (+Y), con la cola hacia atras
        bmesh.ops.transform(bm, matrix=Matrix.Translation(c + Vector((0, 0, z))) @ Matrix.Rotation(giro, 4, "Z") @
                            Matrix.Diagonal((cx_, cy_, cz_, 1.0)), verts=bm.verts)
        hechas.append(pieza_bm(f"puente_antena_frente_{k}_carenado", bm, m["casco_puente"], root))
        # La antena sale de la nariz del carenado y apunta a proa, en horizontal
        pie = c + Vector((0, cy_ * 0.85, z + cz_ * 0.35))
        frente = Vector((0, 1, 0))
        hechas.append(tubo(f"puente_antena_frente_{k}", pie, pie + frente * AN["frente_largo"], AN["grosor"] * 1.1,
                           m["metal_gris"], root))
        hechas.append(detalle_esfera(f"puente_antena_frente_{k}_punta", pie + frente * AN["frente_largo"],
                                     AN["grosor"] * 2.0, m["metal_gris"], root))
    bpy.ops.object.select_all(action="DESELECT")
    for o in hechas: o.select_set(True)
    bpy.context.view_layer.objects.active = hechas[0]
    bpy.ops.object.join()
    hechas[0].name = "puente_antenas"
    # Cara plana de la cola de cada pata: una placa hexagonal alargada que sigue la curva del casco y,
    # sobre ella, una esclusa (cuerpo, marco, escotilla, rueda y cierres) y una rendija con su marco
    ES = H["esclusas"]
    hechas = []

    def caja_local(nombre, F, centro, tam, mat, bisel=0.0):
        bm = bmesh.new()
        res = bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.transform(bm, matrix=F @ Matrix.Translation(centro) @ Matrix.Diagonal((tam[0], tam[1], tam[2], 1.0)),
                            verts=res["verts"])
        if bisel > 0:
            bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bisel, segments=3, affect="EDGES")
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        return pieza_bm(nombre, bm, mat, root, suave=False)

    mid = lambda th: (elipse(axi_, ayi_, yc, th) + elipse(axo_, ayo_, yc, th)) / 2
    for lado in (1, -1):
        s_ = "e" if lado > 0 else "b"
        thf = math.radians(lado * fin)
        c = mid(thf)
        d = (c - mid(math.radians(lado * (fin - 1.0)))).normalized()     # hacia fuera de la cara
        radial = (elipse(axo_, ayo_, yc, thf) - elipse(axi_, ayi_, yc, thf))
        rr = radial.length / 2; radial.normalize()
        radial = (radial - d * radial.dot(d)).normalized()
        up = Vector((0.0, 0.0, 1.0))
        c = c + radial * rr * ES["centro"]
        casco = bpy.data.objects["puente_parachoques"]
        inv = casco.matrix_world.inverted()

        def en_casco(x, y):
            """Punto del parachoques bajo (x, y) de la cara, mirando desde fuera."""
            hit, loc, _, _ = casco.ray_cast(inv @ (c + radial * x + up * y + d * 80.0), (inv.to_3x3() @ -d).normalized())
            assert hit, "la placa de la esclusa se sale de la cola del parachoques"
            return casco.matrix_world @ loc

        def marco_en(x, y, paso=4.0):
            """Ejes apoyados en el casco en (x, y): X hacia fuera de la nave, Z la normal de la superficie."""
            ex = (en_casco(x + paso, y) - en_casco(x - paso, y)).normalized()
            ey = (en_casco(x, y + paso) - en_casco(x, y - paso)).normalized()
            nz = ex.cross(ey).normalized()
            if nz.dot(d) < 0: nz = -nz
            ey = nz.cross(ex).normalized()
            M = Matrix((ex, ey, nz)).transposed().to_4x4(); M.translation = en_casco(x, y)
            return M
        bx, by = rr * ES["base"][0], H["choque_alto"] / 2 * ES["base"][1]
        g = ES["base_grueso"]
        # Placa: hexagono alargado en anillos; cada vertice se apoya en el casco, asi que copia su curva
        hx = bx * ES["base_hombro"]
        esq = [(bx, 0.0), (hx, by), (-hx, by), (-bx, 0.0), (-hx, -by), (hx, -by)]
        borde = [(p_[0] + (q_[0] - p_[0]) * i / 8, p_[1] + (q_[1] - p_[1]) * i / 8)
                 for p_, q_ in zip(esq, esq[1:] + esq[:1]) for i in range(8)]
        bm = bmesh.new()
        anillos = [[bm.verts.new(en_casco(x * s, y * s) + d * h) for x, y in borde]
                   for s, h in ((0.25, g), (0.5, g), (0.75, g), (0.95, g), (1.0, g - 0.8), (1.0, -ES["base_metida"]))]
        for r0, r1 in zip(anillos, anillos[1:]):
            for j in range(len(borde)):
                k = (j + 1) % len(borde)
                bm.faces.new((r0[j], r0[k], r1[k], r1[j]))
        bm.faces.new(anillos[0]); bm.faces.new(anillos[-1])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        hechas.append(pieza_bm(f"puente_esclusa_{s_}_base", bm, m["acero_blindaje"], root, suave=False))
        caida = [(c - en_casco(x, y)).dot(d) for x, y in borde]
        print(f"PLACA {s_}: {2 * bx:.1f} x {2 * by:.1f} m, el casco cae {min(caida):.2f} a {max(caida):.2f} m en el borde")
        z0 = g
        R = marco_en(bx * ES["rendija_x"], 0.0)
        r = ES["esclusa_r"]
        F = marco_en(bx * ES["esclusa_x"], 0.0)
        radial, up, d = (F.to_3x3().col[i].copy() for i in range(3))
        pe = F @ Vector((0.0, 0.0, z0))
        nombre = f"puente_esclusa_{s_}"
        hechas.append(tubo(nombre + "_cuerpo", pe - d * 1.0, pe + d * ES["esclusa_largo"], r, m["metal_gris"], root))
        punta = pe + d * ES["esclusa_largo"]
        hechas.append(tubo(nombre + "_marco", punta - d * 2.0, punta + d * 0.6, r * 1.2, m["acero_blindaje"], root))
        hechas.append(tubo(nombre + "_escotilla", punta, punta + d * 1.0, r * 0.75, m["casco_puente"], root))
        hechas.append(tubo(nombre + "_rueda", punta + d * 1.0, punta + d * 1.8, r * 0.25, m["metal_gris"], root))
        for j in range(4):
            a = math.pi / 4 + j * math.pi / 2
            q = punta + (radial * math.cos(a) + up * math.sin(a)) * r * 1.05
            hechas.append(tubo(f"{nombre}_cierre{j}", q - d * 1.0, q + d * 1.6, 0.9, m["metal_gris"], root))
        rw, rh = ES["rendija"]
        hechas.append(caja_local(f"{nombre}_rendija_marco", R, Vector((0, 0, z0 + 0.6)), (rw + 3.0, rh + 3.0, 1.2),
                                 m["metal_gris"], bisel=0.5))
        hechas.append(caja_local(f"{nombre}_rendija", R, Vector((0, 0, z0 + 1.25)), (rw, rh, 0.3), m["franja_negra"]))
        for j in range(ES["lamas"]):   # lamas que cruzan la rendija
            yy = (j + 1) / (ES["lamas"] + 1) * rh - rh / 2
            hechas.append(caja_local(f"{nombre}_rendija_lama{j}", R, Vector((0, yy, z0 + 1.4)), (rw, 0.8, 0.5),
                                     m["metal_gris"]))
    bpy.ops.object.select_all(action="DESELECT")
    for o in hechas: o.select_set(True)
    bpy.context.view_layer.objects.active = hechas[0]
    bpy.ops.object.join()
    hechas[0].name = "puente_esclusas"
    # Lo demas se lleva a la nueva piel: torretas sobre el parachoques, bahia bajo la cabina
    axm, aym = (axi + axo) / 2, (ayi + ayo) / 2
    for o in objetos():
        n_ = o.name
        if n_.startswith("proa_emisor"):
            aplicar(o, Matrix.Translation((0.0, H["emisor_y"], 0.0)))
        elif n_.startswith("puente_ranura_torreta_") or n_ in [f"hp_torreta_{i}" for i in range(1, 5)]:
            if o.type == "MESH":
                pts = [o.matrix_world @ v.co for v in o.data.vertices]
                x = sum(p.x for p in pts) / len(pts); y = sum(p.y for p in pts) / len(pts)
            else:
                x, y = o.matrix_world.translation.x, o.matrix_world.translation.y
            cos_t = max(-1.0, min(1.0, (y - yc) / aym))
            xm = math.copysign(axm * math.sqrt(1 - cos_t * cos_t), x)
            aplicar(o, Matrix.Translation((xm - x, 0.0, H["ranuras_z"])))
        elif n_.startswith("puente_bahia_") or n_ == "atraque":
            aplicar(o, Matrix.Translation((0.0, 0.0, H["bahia"])))


def bases_hexagonales(root):
    """Bajo cada base de torreta, una placa hexagonal algo mayor, con un reborde: el zocalo del modulo."""
    import bmesh
    bpy.context.view_layer.update()   # tras escalar, las matrices del mundo aun no estan al dia
    mat = bpy.data.materials["acero_blindaje"]; borde = bpy.data.materials["metal_gris"]
    for o in [o for o in objetos() if o.type == "MESH" and "_ranura_torreta_" in o.name]:
        n = o.name.rsplit("_", 1)[1]
        ancla = bpy.data.objects.get(f"hp_torreta_{n}")
        if not ancla: continue
        pts = [o.matrix_world @ v.co for v in o.data.vertices]
        c = sum(pts, Vector()) / len(pts)
        # La base es un disco: su eje es el de los suyos en que la malla es mas fina, hacia fuera del casco
        ejes = [(o.matrix_world.to_3x3() @ Vector(e)).normalized() for e in ((1, 0, 0), (0, 1, 0), (0, 0, 1))]
        d = min(ejes, key=lambda e: max((p - c).dot(e) for p in pts) - min((p - c).dot(e) for p in pts))
        if d.dot(c - Vector((0.0, c.y, 0.0))) < 0: d = -d
        alto = [(p - c).dot(d) for p in pts]
        r = max(((p - c) - d * (p - c).dot(d)).length for p in pts)
        # Alinear al casco: normal de la pieza que hay debajo (rayo desde encima del zocalo hacia dentro)
        dg = bpy.context.evaluated_depsgraph_get()
        propias = {o.name, f"hp_torreta_{n}"}

        def rayo(origen, dir_):
            p0 = origen
            for _ in range(6):
                hit, loc, nor, _, ob, _ = bpy.context.scene.ray_cast(dg, p0, dir_, distance=600.0)
                if not hit: return None
                if ob.name in propias or "_ranura_torreta_" in ob.name or ob.name.startswith("torreta"):
                    p0 = loc + dir_ * 0.05; continue
                return loc, nor
            return None
        base_z = min(alto)
        h0 = rayo(c + d * (base_z + 1.0), -d)
        if h0 and h0[1].dot(d) > 0.5 and (h0[1].normalized() - d).length > 1e-3:
            giro = d.rotation_difference(h0[1].normalized()).to_matrix().to_4x4()
            M = Matrix.Translation(h0[0]) @ giro @ Matrix.Translation(-h0[0])
            aplicar(o, M)
            if ancla: ancla.matrix_world = M @ ancla.matrix_world
            for t_ in [t_ for t_ in objetos() if t_.name.startswith(f"torreta_{n}_")]: aplicar(t_, M)
            bpy.context.view_layer.update()
            pts = [o.matrix_world @ v.co for v in o.data.vertices]
            c = sum(pts, Vector()) / len(pts)
            d = h0[1].normalized()
            alto = [(p - c).dot(d) for p in pts]
            base_z = min(alto)
        rot = Vector((0.0, 0.0, 1.0)).rotation_difference(d).to_matrix().to_4x4()
        # Carenado: tronco hexagonal bajo el zocalo que baja hasta el casco en cada esquina y se mete en el
        # cada esquina de abajo baja hasta el casco que tiene debajo (se adapta a la curva) y se mete 2 m
        tope = base_z - HEX_GRUESO * 0.3
        R2, R1 = r * HEX_RADIO * 1.02, r * HEX_RADIO * 1.12
        arriba, abajo, hondos = [], [], []
        for k in range(6):
            a = k * math.pi / 3 + math.pi / 6   # mismas esquinas que el zocalo (create_cone empieza en 30)
            u = rot.to_3x3() @ Vector((math.cos(a), math.sin(a), 0.0))
            arriba.append(c + u * R2 + d * tope)
            q = c + u * R1 + d * tope
            h = rayo(q, -d)
            hondos.append((q - h[0]).dot(d) if h and (q - h[0]).dot(d) < r * 1.5 else None)
            abajo.append((q, u))
        validos = [x for x in hondos if x is not None] or [4.0]
        bm = bmesh.new()
        va = [bm.verts.new(p_) for p_ in arriba]
        vb = [bm.verts.new(q - d * ((hondos[k] if hondos[k] is not None else max(validos)) + 2.0))
              for k, (q, u) in enumerate(abajo)]
        for k in range(6):
            bm.faces.new((va[k], va[(k + 1) % 6], vb[(k + 1) % 6], vb[k]))
        bm.faces.new(va[::-1]); bm.faces.new(vb)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        me = bpy.data.meshes.new(f"{o.name}_carenado"); bm.to_mesh(me); bm.free()
        me.materials.append(mat)
        h_ = bpy.data.objects.new(f"{o.name}_carenado", me)
        bpy.data.collections[COLECCION].objects.link(h_); h_.parent = root
        for nombre, radio, grueso, z, m_ in ((f"{o.name}_hexagono", r * HEX_RADIO, HEX_GRUESO, base_z, mat),
                                            (f"{o.name}_hexagono_reborde", r * HEX_RADIO * 1.06, HEX_GRUESO * 0.4,
                                             base_z - HEX_GRUESO * 0.4, borde)):
            bm = bmesh.new()
            res = bmesh.ops.create_cone(bm, cap_ends=True, segments=6, radius1=radio, radius2=radio * 0.93, depth=grueso)
            bmesh.ops.transform(bm, matrix=Matrix.Translation(c + d * (z + grueso * 0.5 - grueso * 0.3)) @ rot,
                                verts=res["verts"])
            me = bpy.data.meshes.new(nombre); bm.to_mesh(me); bm.free()
            me.materials.append(m_)
            h = bpy.data.objects.new(nombre, me)
            bpy.data.collections[COLECCION].objects.link(h); h.parent = root


MOTORES = ("gondola_", "nucleo_motor_principal", "nucleo_tobera_principal", "nucleo_escape_principal")


def seis_motores(root):
    """Los tres motores (el principal y las dos gondolas, a 120 grados) se copian girados 180 grados
    alrededor del eje: seis en hexagono. Se apartan del eje y se achican para que las toberas no choquen."""
    giro = Matrix.Rotation(math.pi, 4, "Y")
    originales = [o for o in objetos() if o.type == "MESH" and o.name.startswith(MOTORES)]
    for o in originales:
        c = o.copy(); c.data = o.data.copy()
        nombre = o.name.replace("babor", "#").replace("estribor", "babor").replace("#", "estribor")
        c.name = nombre + "_2" if nombre == o.name else nombre.replace("gondola_", "gondola2_")
        bpy.data.collections[COLECCION].objects.link(c)
        c.parent = o.parent; c.matrix_world = o.matrix_world.copy()
        aplicar(c, giro)
    # Centro de cada motor: el de su tobera (las piezas de un motor comparten el prefijo hasta _tobera/_motor)
    for o in [o for o in objetos() if o.type == "MESH" and o.name.startswith(MOTORES + ("gondola2_",))]:
        clave = "principal" if "principal" in o.name else ("babor" if "babor" in o.name else "estribor")
        lado = 1 if o.name.endswith("_2") or o.name.startswith("gondola2_") else 0
        centros = SEIS_CENTROS[(clave, lado)]
        c = Vector((centros[0], MOTOR_Y, centros[1]))   # se achica hacia su tobera, sin moverse en y
        d = Vector((c.x, 0.0, c.z)).normalized()
        nuevo = d * MOTOR_RADIO + Vector((0.0, MOTOR_Y, 0.0))
        M = Matrix.Translation(nuevo) @ Matrix.Diagonal((MOTOR_ESCALA,) * 3 + (1.0,)) @ Matrix.Translation(-c)
        aplicar(o, M)
    car = bpy.data.objects["nucleo_carenado_motores"]
    aplicar(car, en_eje(MOTOR_CARENADO, 1.0, MOTOR_CARENADO))


def cuatro_radiadores(root):
    """Los dos paneles de popa (babor y estribor) se copian girados 90 grados y los cuatro se giran 45: una X
    que deja libres arriba y abajo para las torretas 5 y 6."""
    piezas = [o for o in objetos() if o.type == "MESH" and o.name.startswith("radiador_")]
    for o in piezas:
        c = o.copy(); c.data = o.data.copy()
        c.name = o.name.replace("radiador_", "radiador2_")
        bpy.data.collections[COLECCION].objects.link(c)
        c.parent = o.parent; c.matrix_world = o.matrix_world.copy()
        aplicar(c, Matrix.Rotation(math.pi / 2, 4, "Y"))
    for o in [o for o in objetos() if o.type == "MESH" and o.name.startswith(("radiador_", "radiador2_"))]:
        aplicar(o, Matrix.Rotation(math.pi / 4, 4, "Y"))


def construir(var, P):
    bpy.ops.wm.open_mainfile(filepath=FUENTE)
    root = bpy.data.objects[COLECCION]
    s = P["escala"]
    # Las ranuras nuevas se buscan en las medidas de la nave inicial, antes de escalar.
    for n, pieza, y, angulo in P["extra"]:
        ranura_nueva(n, pieza, y, angulo, root)
    if P["blindaje"]:   # antes de la silueta, para que la segunda cabeza copie el faldon
        costillas_tanques()
        faldon_platillo()
    if P["silueta"] == "esbelta": silueta_esbelta(root)
    if P["silueta"] == "herradura": silueta_herradura(root)
    if P.get("motores") == 6: seis_motores(root)
    escalar_todo(s)
    if P["sin_cupula_inferior"]:
        for o in [o for o in objetos() if o.name.startswith("puente_cupula_inferior")]:
            bpy.data.objects.remove(o, do_unlink=True)
    for lado, sx in (("babor", -1), ("estribor", 1)):
        anclaje = Vector((sx * 104.0 * s, -575.7 * s, 0.0))   # donde el panel toca el mastil
        for o in objetos():
            if o.type == "MESH" and o.name.startswith("radiador_" + lado) and not o.name.endswith(("_bridas", "_mastil")):
                escalar_en_torno(o, anclaje, P["radiadores"], P["radiadores"], 1.0)
    if P.get("paneles") == 4: cuatro_radiadores(root)
    for n in P["pesadas"]:
        b = bpy.data.objects.get(f"nucleo_ranura_torreta_{n}") or bpy.data.objects.get(f"puente_ranura_torreta_{n}")
        escalar_en_torno(b, b.matrix_world.translation, P["barbeta"], P["barbeta"], 1.0)
    for o in objetos():
        if o.name.startswith("hp_torreta_"):
            o["base"] = "pesada" if o.get("ranura") in P["pesadas"] else "ligera"
    if P.get("hexagonos"): bases_hexagonales(root)
    return root


def medir():
    lo = Vector((1e9,) * 3); hi = Vector((-1e9,) * 3); tris = 0; piezas = 0
    for o in objetos():
        if o.type != "MESH": continue
        piezas += 1
        tris += sum(len(p.vertices) - 2 for p in o.data.polygons)
        for v in o.data.vertices:
            p = o.matrix_world @ v.co
            for i in range(3): lo[i] = min(lo[i], p[i]); hi[i] = max(hi[i], p[i])
    anclas = sorted(o.name for o in objetos() if o.name.startswith("hp_"))
    return lo, hi, tris, piezas, anclas


def exportar(root, archivo):
    tmp = tempfile.mkdtemp(prefix="fragata_")
    bpy.ops.object.select_all(action="DESELECT")
    for o in objetos(): o.select_set(True)
    bpy.context.view_layer.objects.active = root
    bpy.ops.export_scene.gltf(filepath=os.path.join(tmp, archivo), export_format="GLTF_SEPARATE",
                              use_selection=True, export_texture_dir="texturas", export_yup=True,
                              export_apply=True, export_animations=False, export_extras=True,
                              export_tangents=True)
    os.makedirs(DESTINO, exist_ok=True)
    tallo = os.path.splitext(archivo)[0]
    for ext in (".gltf", ".bin"):
        shutil.copyfile(os.path.join(tmp, tallo + ext), os.path.join(DESTINO, tallo + ext))
    faltan = [f for f in os.listdir(os.path.join(tmp, "texturas"))
              if not os.path.exists(os.path.join(RAIZ, "game", "assets", "modelos", "texturas", f))] \
        if os.path.isdir(os.path.join(tmp, "texturas")) else []
    shutil.rmtree(tmp, ignore_errors=True)
    print("Exportado", archivo, "| texturas que no estan en el juego:", faltan or "ninguna")


for var in ELEGIDAS:
    P = VARIANTES[var]
    root = construir(var, P)
    lo, hi, tris, piezas, anclas = medir()
    print(f"FRAGATA {var}: eslora {hi.y - lo.y:.1f} m, ancho {hi.x - lo.x:.1f} m, alto {hi.z - lo.z:.1f} m, "
          f"{piezas} piezas, {tris} triangulos, anclajes {anclas}")
    exportar(root, P["archivo"])
