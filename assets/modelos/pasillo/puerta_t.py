# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Puertas de emergencia de doble cara para el cruce en T de pasillo_prototipo.blend.

Se ejecuta dentro de Blender con ese archivo abierto, despues de cruce_t.py. Arma un juego de puerta y lo pone en la
cuaderna que sigue al tramo completo de cada boca del cruce (cruce, tramo corto, tramo completo y puerta):

- hojas de 22 cm de grueso, con un cristal en medio de cada una y un bolsillo de palanca en cada cara;
- palanca, lector de manos, piloto de estado, marco acolchado y neon en las dos caras (seguros a los dos lados);
- el mamparo, el riel con su sellado y la junta del centro, compartidos.

Las piezas de una cara salen de la puerta del fondo del pasillo (en y = 12,40), y la otra cara es la misma girada
180 grados. Volver a ejecutarlo borra la coleccion `puertas_t` (y sus cajas de choque) y la rehace.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

LIB = bpy.path.abspath("//pasillo_lib.py")
exec(compile(open(LIB, encoding="utf-8").read(), LIB, "exec"))

YC = -2.65                         # eje del ramal (como en cruce_t.py)
Y_PUERTA_FONDO = 12.40             # plano medio de las hojas de la puerta del fondo
GROSOR = 0.22                      # grosor de las hojas de doble cara
CARA = -GROSOR / 2                 # cara de delante (hacia -y en coordenadas de la puerta)
H0, H1 = 0.02, 2.78                # las hojas suben dentro del mamparo: sin rendija bajo el dintel
BX, BZ = (0.031, 0.451), (0.86, 1.48)
FONDO = 0.08
VENTANA = (0.25, 0.81, 1.70, 2.36, 0.08)   # x desde el centro, z, radio de las esquinas (sobre el rotulo del bolsillo)
GIRO = Matrix.Rotation(math.pi, 4, "Z")
A_PUERTA = Matrix.Translation((0, -Y_PUERTA_FONDO, 0))


def M(n):
    return bpy.data.materials[n]


def vaciar(nombre):
    col = bpy.data.collections.get(nombre)
    if col:
        for o in list(col.objects):
            bpy.data.objects.remove(o)
    else:
        col = bpy.data.collections.new(nombre)
        bpy.context.scene.collection.children.link(col)
    return col


def preparar():
    puertas = vaciar("puertas_t")              # donde van las instancias del micromodulo
    micro = vaciar("micro_puerta")             # la biblioteca: el micromodulo, en el origen
    for o in list(bpy.data.collections["choques"].objects):
        if o.name.startswith("choque_puertat"):
            bpy.data.objects.remove(o)
    for me in list(bpy.data.meshes):
        if (me.name.startswith("kit_puertat_") or me.name.startswith("choque_micro")) and me.users == 0:
            bpy.data.meshes.remove(me)
    return puertas, micro


PUERTAS, MICRO = preparar()
COL = MICRO                                    # colocar() mete las piezas aqui
LARGO = 1.0                                    # largo del micromodulo
Y_HOJAS = 0.6                                  # plano medio de las hojas, dentro del micromodulo


def material_cristal():
    m = bpy.data.materials.get("cristal_puerta")
    if m:
        return m
    m = bpy.data.materials.new("cristal_puerta")
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (0.75, 0.82, 0.8, 1)
    b.inputs["Roughness"].default_value = 0.04
    b.inputs["Alpha"].default_value = 0.22
    b.inputs["Coat Weight"].default_value = 1.0
    try:
        m.surface_render_method = "BLENDED"
    except Exception:
        pass
    return m


# --------------------------------------------------------------------------------------------------- el juego de puerta
KIT = []      # (nombre, malla, objeto del que copiar modificadores, matriz local, padre, propiedades)


def malla_desde(nombres, ambas_caras, extra=Matrix()):
    """Junta las mallas de esos objetos de la puerta del fondo, pasadas a coordenadas de puerta; con la otra cara girada."""
    bm = bmesh.new()
    mats = []
    for n in nombres:
        o = bpy.data.objects[n]
        base = extra @ A_PUERTA @ o.matrix_world
        for Mx in ([base, GIRO @ base] if ambas_caras else [base]):
            tmp = bmesh.new()
            tmp.from_mesh(o.data)
            off = len(mats)
            for f in tmp.faces:
                f.material_index += off
            bmesh.ops.transform(tmp, matrix=Mx, verts=tmp.verts)
            me = bpy.data.meshes.new("_tmp")
            tmp.to_mesh(me)
            tmp.free()
            bm.from_mesh(me)
            bpy.data.meshes.remove(me)
        mats += list(o.data.materials)
    return bm, mats


def guardar(nombre, bm, mats, mods_de=None, M_local=Matrix(), padre=None, props=None, suave=None):
    me = bpy.data.meshes.new("kit_puertat_" + nombre)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    for m in mats:
        me.materials.append(m)
    if suave is not None:
        for p in me.polygons:
            p.use_smooth = suave
    KIT.append((nombre, me, mods_de, M_local, padre, props or {}))


def copiadas():
    lista = [
        ("mamparo", ["mod_mamparo.001"], False, Matrix(), "mod_mamparo.001"),
        ("marco", ["mod_puerta_parachoques.001"], True, Matrix(), "mod_puerta_parachoques.001"),
        ("neon", ["mod_puerta_luz.001"], True, Matrix(), "mod_puerta_luz.001"),
        ("neon_herrajes", ["mod_puerta_neon_herrajes.001"], True, Matrix(), "mod_puerta_neon_herrajes.001"),
        ("marco_pies", ["puerta_marco_pie_b", "puerta_marco_pie_e"], True, Matrix(), "puerta_marco_pie_b"),
        ("lector", ["puerta_desbloqueo"], True, Matrix(), "puerta_desbloqueo"),
        ("lector_marco", ["puerta_lector_marco"], True, Matrix(), "puerta_lector_marco"),
        ("lector_cristal", ["puerta_lector_cristal"], True, Matrix(), "puerta_lector_cristal"),
        ("lector_mano", ["puerta_lector_mano"], True, Matrix(), "puerta_lector_mano"),
        ("lector_barrido", ["puerta_lector_barrido"], True, Matrix(), "puerta_lector_barrido"),
        ("lector_rotulo", ["puerta_desbloqueo_rotulo"], True, Matrix(), "puerta_desbloqueo_rotulo"),
        ("estado_bisel", ["puerta_estado_bisel"], True, Matrix(), "puerta_estado_bisel"),
        ("umbral_aviso", ["pasillo_umbral_aviso"], True, Matrix(), None),
    ]
    for (nombre, srcs, ambas, extra, mods) in lista:
        bm, mats = malla_desde(srcs, ambas, extra)
        guardar(nombre, bm, mats, mods_de=mods)
    # piloto de estado: las dos caras en un objeto, con su propiedad "estado"
    bm, mats = malla_desde(["puerta_estado_piloto"], True)
    guardar("estado_piloto", bm, mats, mods_de="puerta_estado_piloto", props={"estado": 2})
    # riel, sellado y junta: compartidos, mas anchos por el grosor de las hojas; el riel 6 mm mas alto, sobre la goma
    ancho = Matrix.Diagonal((1, 2.0, 1, 1))
    bm, mats = malla_desde(["puerta_riel_suelo"], False, Matrix.Translation((0, 0, 0.006)) @ ancho)
    guardar("riel", bm, mats, mods_de="puerta_riel_suelo")
    bm, mats = malla_desde(["puerta_riel_sellado"], False, Matrix.Translation((0, 0, 0.006)) @ ancho)
    guardar("riel_sellado", bm, mats, mods_de="puerta_riel_sellado")
    bm, mats = malla_desde(["puerta_junta_centro"], False, Matrix.Diagonal((1, GROSOR / 0.08, 1, 1)))
    guardar("junta_centro", bm, mats, mods_de="puerta_junta_centro")


def rect_redondo(x0, x1, z0, z1, r, n=6):
    pts = []
    for (cx, cz, a0) in ((x1 - r, z0 + r, -90), (x1 - r, z1 - r, 0), (x0 + r, z1 - r, 90), (x0 + r, z0 + r, 180)):
        for k in range(n + 1):
            a = math.radians(a0 + 90 * k / n)
            pts.append((cx + r * math.cos(a), cz + r * math.sin(a)))
    return pts


def hojas():
    """Las dos hojas: bolsillo de palanca en cada cara (el de atras es el de la otra hoja girado), cristal en medio."""
    bm = bmesh.new()
    vx0, vx1, vz0, vz1, vr = VENTANA
    for sx in (-1, 1):
        lo_x, hi_x = sorted((sx * 0.012, sx * 1.04))
        bx0, bx1 = sorted((sx * BX[0], sx * BX[1]))
        wx0, wx1 = sorted((sx * vx0, sx * vx1))
        # alma entre los dos bolsillos
        caja(bm, (bx0, CARA + FONDO, BZ[0]), (bx1, -CARA - FONDO, BZ[1]))
        # alrededor del bolsillo, todo el grueso
        for (xa, xb, za, zb) in ((lo_x, hi_x, H0, BZ[0]), (lo_x, bx0, BZ[0], BZ[1]), (bx1, hi_x, BZ[0], BZ[1])):
            if xb - xa > 1e-3:
                caja(bm, (xa, CARA, za), (xb, -CARA, zb))
        # de lo alto del bolsillo arriba, con el hueco del cristal
        for (xa, xb, za, zb) in ((lo_x, hi_x, BZ[1], vz0), (lo_x, hi_x, vz1, H1), (lo_x, wx0, vz0, vz1), (wx1, hi_x, vz0, vz1)):
            if xb - xa > 1e-3:
                caja(bm, (xa, CARA, za), (xb, -CARA, zb))
        # patin en el riel
        caja(bm, (sx * 0.2 if sx > 0 else sx * 0.9, -0.08, -0.045), (sx * 0.9 if sx > 0 else sx * 0.2, 0.08, H0), mi=1)
        # paneles en relieve abajo, en las dos caras
        xm0, xm1 = sorted((sx * 0.5, sx * 0.95))
        caja(bm, (xm0, CARA - 0.012, 0.25), (xm1, CARA, 0.75), mi=1)
        caja(bm, (xm0, -CARA, 0.25), (xm1, -CARA + 0.012, 0.75), mi=1)
    guardar("hojas", bm, [M("cojin_carne"), M("vivo_cuero")], mods_de="mod_puerta_hojas.001", suave=False)
    # cristal y su marco de goma redondeado en cada cara
    bc, bg = bmesh.new(), bmesh.new()
    for sx in (-1, 1):
        x0, x1 = sorted((sx * vx0, sx * vx1))
        loop = rect_redondo(x0 + 0.01, x1 - 0.01, vz0 + 0.01, vz1 - 0.01, vr - 0.01)
        a = [bc.verts.new((x, -0.006, z)) for (x, z) in loop]
        b = [bc.verts.new((x, 0.006, z)) for (x, z) in loop]
        bc.faces.new(a)
        bc.faces.new(list(reversed(b)))
        for i in range(len(loop)):
            bc.faces.new((a[i], a[(i + 1) % len(a)], b[(i + 1) % len(b)], b[i]))
        for cara in (CARA, -CARA):
            dentro = rect_redondo(x0 + 0.005, x1 - 0.005, vz0 + 0.005, vz1 - 0.005, vr)
            fuera = rect_redondo(x0 - 0.02, x1 + 0.02, vz0 - 0.02, vz1 + 0.02, vr + 0.025)
            s = -1 if cara < 0 else 1
            fi = [bg.verts.new((x, cara, z)) for (x, z) in fuera]
            di = [bg.verts.new((x, cara, z)) for (x, z) in dentro]
            fo = [bg.verts.new((x, cara + s * 0.014, z)) for (x, z) in fuera]
            do = [bg.verts.new((x, cara + s * 0.014, z)) for (x, z) in dentro]
            n = len(fuera)
            for i in range(n):
                j = (i + 1) % n
                bg.faces.new((fo[i], fo[j], do[j], do[i]))       # cara vista
                bg.faces.new((fi[i], fo[i], fo[j], fi[j]))       # canto de fuera
                bg.faces.new((di[i], di[j], do[j], do[i]))       # canto de dentro, hasta el cristal
            # la goma del canto del hueco, hasta el cristal
            ci = [bg.verts.new((x, 0.0, z)) for (x, z) in dentro]
            for i in range(n):
                j = (i + 1) % n
                bg.faces.new((di[i], di[j], ci[j], ci[i]))
    guardar("cristal", bc, [material_cristal()], suave=False)
    guardar("cristal_marco", bg, [M("goma_calida")], suave=True)
    # borde blindado alrededor de la goma, en las dos caras: aro de acero grueso, remachado
    bb, br = bmesh.new(), bmesh.new()
    for sx in (-1, 1):
        x0, x1 = sorted((sx * vx0, sx * vx1))
        dentro = rect_redondo(x0 - 0.02, x1 + 0.02, vz0 - 0.02, vz1 + 0.02, vr + 0.025)
        fuera = rect_redondo(x0 - 0.07, x1 + 0.07, vz0 - 0.07, vz1 + 0.07, vr + 0.075)
        medio = rect_redondo(x0 - 0.045, x1 + 0.045, vz0 - 0.045, vz1 + 0.045, vr + 0.05, n=3)
        for cara in (CARA, -CARA):
            s_ = -1 if cara < 0 else 1
            fi = [bb.verts.new((x, cara, z)) for (x, z) in fuera]
            di = [bb.verts.new((x, cara, z)) for (x, z) in dentro]
            fo = [bb.verts.new((x, cara + s_ * 0.028, z)) for (x, z) in fuera]
            do = [bb.verts.new((x, cara + s_ * 0.028, z)) for (x, z) in dentro]
            n = len(fuera)
            for i in range(n):
                j = (i + 1) % n
                for f in ((fo[i], fo[j], do[j], do[i]), (fi[i], fo[i], fo[j], fi[j]), (di[j], di[i], do[i], do[j]),
                          (fi[j], fi[i], di[i], di[j])):
                    bb.faces.new(f if s_ > 0 else tuple(reversed(f)))
            # remaches cada ~8 cm por la linea media del aro
            per = [Vector((x, z)) for (x, z) in medio]
            tot = sum((per[(i + 1) % len(per)] - per[i]).length for i in range(len(per)))
            nr = int(tot / 0.08)
            acum, i, objetivo = 0.0, 0, 0.0
            for k in range(nr):
                objetivo = tot * k / nr
                while acum + (per[(i + 1) % len(per)] - per[i]).length < objetivo:
                    acum += (per[(i + 1) % len(per)] - per[i]).length
                    i += 1
                a_, b_ = per[i % len(per)], per[(i + 1) % len(per)]
                t = (objetivo - acum) / max(1e-9, (b_ - a_).length)
                q = a_ + (b_ - a_) * t
                bmesh.ops.create_uvsphere(br, u_segments=10, v_segments=5, radius=0.007,
                                          matrix=Matrix.Translation((q.x, cara + s_ * 0.028, q.y)))
    guardar("cristal_blindaje", bb, [M("metal_calido")], suave=False)
    guardar("cristal_remaches", br, [M("metal_calido")], suave=True)


def palancas():
    """Palanca de una cara (la de delante, en las dos hojas) y la de atras, girada. Cada una con origen en su eje."""
    w = BZ[1] - BZ[0]
    alto = BX[1] - BX[0] - 0.12
    zc = (BZ[0] + BZ[1]) / 2
    deco_a, deco_r, deco_f = bmesh.new(), bmesh.new(), bmesh.new()
    for sx, nm in ((-1, "b"), (1, "e")):
        bx0, bx1 = sorted((sx * BX[0], sx * BX[1]))
        piv = Vector((sx * (BX[0] + 0.06), CARA + FONDO * 0.5, zc))
        R = Matrix.Rotation(math.radians(90 if sx > 0 else -90), 4, "Y")
        bm, bg, bt, bc = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
        tubo(bm, (-w / 2 + 0.012, 0, 0), (w / 2 - 0.012, 0, 0), 0.022, 20)
        for xa in (-w / 2 + 0.12, w / 2 - 0.12):
            caja(bm, (xa - 0.018, -0.016, 0.0), (xa + 0.018, 0.016, alto))
            caja(bm, (xa - 0.012, -0.004, 0.0), (xa + 0.012, 0.028, 0.09))
            tubo(bm, (xa - 0.03, 0, 0), (xa + 0.03, 0, 0), 0.032, 16)
            tubo(bm, (xa - 0.026, 0, alto), (xa + 0.026, 0, alto), 0.028, 16)
        tubo(bm, (-w / 2 + 0.06, 0, alto), (w / 2 - 0.06, 0, alto), 0.02, 16)
        xt = sx * (w / 2 - 0.158)
        xin, xout = -sx * (w / 2 - 0.15), sx * (abs(xt) - 0.022)
        tubo(bg, (min(xin, xout), 0, alto), (max(xin, xout), 0, alto), 0.03, 16)
        tubo(bt, (xt - 0.009, 0, alto), (xt + 0.009, 0, alto), 0.07, 32)
        a, b = sorted((xt - sx * 0.009, xt - sx * 0.022))
        tubo(bt, (a, 0, alto), (b, 0, alto), 0.06, 32, mi=1)
        for e in (-1, 1):
            x0 = e * w / 2
            for (r, h0, h1) in ((0.05, 0.0, 0.006), (0.04, 0.006, 0.012), (0.03, 0.012, 0.018)):
                a, b = sorted((x0 - e * h0, x0 - e * h1))
                tubo(bc, (a, 0, 0), (b, 0, 0), r, 32)
        for B in (bm, bg, bt, bc):
            bmesh.ops.transform(B, matrix=R, verts=B.verts)
        Mp = Matrix.Translation(piv)
        for cara, Mc in (("", Matrix()), ("_atras", GIRO)):
            guardar("palanca_" + nm + cara, bm.copy(), [M("metal_calido")], M_local=Mc @ Mp, suave=True)
            guardar("palanca_%s%s_empunadura" % (nm, cara), bg.copy(), [M("goma_calida")], M_local=Mc @ Mp, padre="palanca_" + nm + cara, suave=True)
            guardar("palanca_%s%s_tope" % (nm, cara), bt.copy(), [M("metal_calido"), M("goma_calida")], M_local=Mc @ Mp,
                    padre="palanca_" + nm + cara, mods_de="puerta_palanca_e_tope", suave=True)
            guardar("palanca_%s%s_casquillos" % (nm, cara), bc.copy(), [M("estructura_calida")], M_local=Mc @ Mp,
                    mods_de="puerta_palanca_e_casquillos", suave=True)
        for B in (bm, bg, bt, bc):
            B.free()
        # franjas de aviso, rotulo y flecha del bolsillo (en la cara de delante; luego se gira)
        Y = CARA
        for k in range(int((BZ[1] - BZ[0]) / 0.09)):
            z = BZ[0] + 0.02 + k * 0.09
            x = (bx1 + 0.012) if sx > 0 else (bx0 - 0.035)
            caja(deco_a, (x, Y - 0.004, z), (x + 0.023, Y, z + 0.045))
        for ze in (BZ[0] - 0.03, BZ[1] + 0.006):
            xa, xb = (bx0, bx1 + 0.035) if sx > 0 else (bx0 - 0.035, bx1)
            caja(deco_a, (xa, Y - 0.004, ze), (xb, Y, ze + 0.024))
        caja(deco_r, (bx0 + 0.05, Y - 0.004, BZ[1] + 0.06), (bx1 - 0.05, Y, BZ[1] + 0.11))
        x0 = (bx1 + 0.08) if sx > 0 else (bx0 - 0.08)
        for k in range(2):
            chev = [(0, 0.075), (0.045, 0.075), (0.1, 0), (0.045, -0.075), (0, -0.075), (0.055, 0)]
            vf = [deco_f.verts.new((x0 + sx * (k * 0.06 + px), Y - 0.004, zc + pz)) for (px, pz) in chev]
            vb = [deco_f.verts.new((x0 + sx * (k * 0.06 + px), Y - 0.0005, zc + pz)) for (px, pz) in chev]
            deco_f.faces.new(vf)
            deco_f.faces.new(list(reversed(vb)))
            for i in range(6):
                deco_f.faces.new((vf[i], vf[(i + 1) % 6], vb[(i + 1) % 6], vb[i]))
    for B, nombre, mat in ((deco_a, "bolsillo_aviso", "aviso_calido"), (deco_r, "bolsillo_rotulo", "etiqueta_ambar"), (deco_f, "bolsillo_flecha", "aviso_calido")):
        dup = B.copy()
        bmesh.ops.transform(dup, matrix=GIRO, verts=dup.verts)
        me = bpy.data.meshes.new("_tmp")
        dup.to_mesh(me)
        dup.free()
        B.from_mesh(me)
        bpy.data.meshes.remove(me)
        guardar(nombre, B, [M(mat)], suave=False)


# --------------------------------------------------------------------------------------------------- colocar
def colocar(prefijo, P):
    hechos = {}
    for (nombre, me, mods_de, Ml, padre, props) in KIT:
        o = bpy.data.objects.new("%s_%s" % (prefijo, nombre), me)
        COL.objects.link(o)
        o.matrix_world = P @ Ml
        if mods_de:
            for m in bpy.data.objects[mods_de].modifiers:
                nm = o.modifiers.new(m.name, m.type)
                for p in ("width", "segments", "limit_method", "angle_limit", "harden_normals", "keep_sharp", "profile"):
                    if hasattr(m, p):
                        try:
                            setattr(nm, p, getattr(m, p))
                        except Exception:
                            pass
        else:
            o.modifiers.new("normales", "WEIGHTED_NORMAL").keep_sharp = True
        for k, v in props.items():
            o[k] = v
        hechos[nombre] = o
    for (nombre, me, mods_de, Ml, padre, props) in KIT:
        if padre:
            h, p = hechos[nombre], hechos[padre]
            mw = h.matrix_world.copy()
            h.parent = p
            h.matrix_world = mw
    if "estado_piloto" in hechos:
        hechos["estado_piloto"].id_properties_ui("estado").update(min=0, max=2, description="0 abierta, 1 cerrada a mano (mecanica), 2 cerrada por el sistema (digital)")
    src = bpy.data.objects["puerta_estado_luz"]
    for cara, Mc in (("", Matrix()), ("_atras", GIRO)):
        l = bpy.data.objects.new("%s_estado_luz%s" % (prefijo, cara), src.data)
        COL.objects.link(l)
        l.matrix_world = P @ Mc @ A_PUERTA @ src.matrix_world
    # cajas de choque: hojas cerradas (el juego las quita al abrir) y las dos jambas y el dintel del mamparo
    col = COL                                  # las cajas viajan con el micromodulo (cada instancia las lleva)
    mat = bpy.data.materials.get("choque")
    for nombre, lo, hi in (("hojas", (-1.05, -0.11, 0.0), (1.05, 0.11, 2.7)), ("jamba_b", (-2.3, -0.15, 0.0), (-1.05, 0.15, 3.6)),
                           ("jamba_e", (1.05, -0.15, 0.0), (2.3, 0.15, 3.6)), ("dintel", (-1.05, -0.15, 2.7), (1.05, 0.15, 3.6))):
        bm = bmesh.new()
        caja(bm, lo, hi)
        bmesh.ops.transform(bm, matrix=P, verts=bm.verts)
        me = bpy.data.meshes.new("choque_%s_%s" % (prefijo, nombre))
        bm.to_mesh(me)
        bm.free()
        o = bpy.data.objects.new(me.name, me)
        col.objects.link(o)
        if mat:
            me.materials.append(mat)
        o.display_type = "WIRE"
        o.hide_render = True


# --------------------------------------------------------------------------------------------------- micromodulo
# La puerta no se coloca a mano: es un micromodulo de LARGO = 1 m que va en cualquier junta entre dos modulos
# (el de despues se aparta 1 m). Por dentro: su propia cuaderna (0 .. 0,25), el mamparo con la puerta de doble cara
# (hojas en y = 0,6) y un relleno corto de casco, pasarela y zocalo. Bajo el mamparo, la rejilla se corta y la
# tapa una pletina atornillada, como bajo las cuadernas. El modulo de despues pone su cuaderna en y = 1.
FUENTE = ("mod_cuaderna.001", "mod_cuaderna_parachoques.001", "mod_mamparo.001", "mod_puerta_", "puerta_",
          "pasillo_umbral_aviso")


def es_fuente(o):
    return any(o.name.startswith(p) for p in FUENTE)


def relleno():
    """Cuaderna y relleno del micromodulo: copias enlazadas del modulo 0, el relleno encogido a LARGO."""
    S = Matrix.Diagonal((1, LARGO / 2.0, 1, 1))
    for src in bpy.data.objects:
        if not (src.type == "MESH" and src.users_collection and src.users_collection[0].name == "pasillo_prototipo"
                and (src.name.endswith("_0") or src.name.endswith("_0_b"))):
            continue
        base = src.name[:-2] if src.name.endswith("_0") else src.name[:-4]
        if base.startswith("cuaderna"):
            m = src.matrix_world
        elif base in ("casco", "pasarela", "pasarela_canto", "zocalo"):
            m = S @ src.matrix_world
        else:
            continue
        o = bpy.data.objects.new("micro_" + src.name, src.data)
        MICRO.objects.link(o)
        o.matrix_world = m
        for md in src.modifiers:
            nm = o.modifiers.new(md.name, md.type)
            for p in ("width", "segments", "limit_method", "angle_limit", "harden_normals", "keep_sharp", "profile",
                      "levels", "render_levels"):
                if hasattr(md, p):
                    try:
                        setattr(nm, p, getattr(md, p))
                    except Exception:
                        pass
    # pletinas sobre la zanja, de la cuaderna al final del micromodulo, a los dos lados
    bm = bmesh.new()
    for s in (1, -1):
        x0, x1 = sorted((s * 1.10, s * 1.66))
        caja(bm, (x0, 0.25, -0.05), (x1, LARGO - 0.004, 0.012), mi=0)
        for y in (0.33, LARGO - 0.08):
            for x in (s * 1.2, s * 1.56):
                perno(bm, (x, y, 0.012), (0, 0, 1), r=0.014, h=0.008, mi=1)
    o = objeto("micro_pletinas", bm, [M("estructura_calida"), M("metal_calido")], MICRO, bisel=0.005, segmentos=2)
    # caja de choque de la cuaderna (el resto de cajas sale de colocar)
    me = bpy.data.meshes.new("choque_micro_suelo")
    b2 = bmesh.new()
    caja(b2, (-2.0, 0.0, -0.4), (2.0, LARGO, 0.0))
    b2.to_mesh(me)
    b2.free()
    o = bpy.data.objects.new(me.name, me)
    MICRO.objects.link(o)
    o.display_type = "WIRE"
    o.hide_render = True


def poner(nombre, matriz):
    """Una instancia del micromodulo: origen en la junta, mirando a +Y (el modulo de despues empieza en y = LARGO)."""
    e = bpy.data.objects.new(nombre, None)
    e.instance_type = "COLLECTION"
    e.instance_collection = MICRO
    e.empty_display_size = 0.3
    PUERTAS.objects.link(e)
    e.matrix_world = matriz
    return e


def migrar():
    """Una sola vez: quita la puerta del fondo del pasillo (sus piezas quedan ocultas en `puerta_fuente`, porque de
    ellas sale el kit) y aparta 1 m los modulos 1 a 5 del pasillo para meter la puerta del cruce en y = 2."""
    pp = bpy.data.collections["pasillo_prototipo"]
    fuente = bpy.data.collections.get("puerta_fuente")
    if fuente is None:
        fuente = bpy.data.collections.new("puerta_fuente")
        bpy.context.scene.collection.children.link(fuente)
    for o in list(pp.objects):
        if es_fuente(o):
            pp.objects.unlink(o)
            fuente.objects.link(o)
    lc = bpy.context.view_layer.layer_collection.children
    lc["puerta_fuente"].exclude = True
    lc["micro_puerta"].exclude = True               # la biblioteca no se ve; sus instancias, si
    if pp.get("micro_puerta_apartado"):
        return
    for o in pp.objects:
        if o.parent is None and o.location.y > 1.99:
            o.location.y += LARGO
    for n in ("choque_suelo", "choque_pared_estribor", "choque_pared_babor", "choque_techo"):
        o = bpy.data.objects.get(n)
        if o:
            for v in o.data.vertices:
                if (o.matrix_world @ v.co).y > 1.99:
                    v.co.y += LARGO
    for n in ("choque_puerta_e", "choque_puerta_b", "choque_puerta_dintel", "choque_puerta_hojas"):
        o = bpy.data.objects.get(n)
        if o:
            bpy.data.objects.remove(o)
    pp["micro_puerta_apartado"] = True


def main():
    copiadas()
    hojas()
    palancas()
    T = Matrix.Translation
    colocar("micro", T((0, Y_HOJAS, 0)))
    relleno()
    migrar()
    Rr = Matrix.Rotation(math.radians(-90), 4, "Z")
    # bocas del cruce: pasillo (junta en y = 2), otro lado (el micromodulo acaba en la cuaderna de y = -7,55)
    # y ramal (junta en x = 4,70, donde antes estaba la cuaderna del final del ramal); y el fondo del pasillo
    poner("puerta_pasillo", T((0, 2.0, 0)))
    poner("puerta_lejos", T((0, -7.55 - LARGO, 0)))
    poner("puerta_ramal", T((4.70, YC, 0)) @ Rr)
    poner("puerta_fondo", T((0, 12.0 + LARGO, 0)))


main()
