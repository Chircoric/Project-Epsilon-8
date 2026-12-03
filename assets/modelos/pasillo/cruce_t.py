# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Cruce en T del pasillo acolchado (estilo v2), pegado al principio del pasillo de pasillo_prototipo.blend.

Se ejecuta dentro de Blender con ese archivo abierto (pestaña Scripting o exec). Crea la coleccion `cruce_t` con:

- el nudo: el tubo principal y el ramal (hacia +X) se cortan como dos bovedas; sus aristas llevan un parachoques
  acolchado y se juntan arriba en un medallon con un anillo de neon;
- cojines, franjas de luz y casco recortados por esas aristas;
- suelo: pasarela en T, tapas de drenaje con su zanja y pletinas en las esquinas y bajo las cuadernas;
- zocalos que doblan las esquinas con canto redondo;
- un tramo de pasillo mas alla del cruce y un tramo de ramal, como copias enlazadas de los modulos;
- sus cajas de choque toscas en la coleccion `choques`.

Volver a ejecutarlo borra la coleccion `cruce_t` (y sus cajas de choque) y la rehace.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

LIB = bpy.path.abspath("//pasillo_lib.py")
exec(compile(open(LIB, encoding="utf-8").read(), LIB, "exec"))

A, Bz, Cz = ELIPSE                    # 2,25 / 1,95 / 1,5
YC = -2.65                            # eje del ramal
Y_CORR = -0.05                        # cara del parachoques de la primera cuaderna del pasillo
Y_FAR = 2 * YC - Y_CORR               # -5,25: cara del parachoques de la cuaderna del otro lado
L_FAR = Y_FAR - 0.30                  # -5,55: origen de esa cuaderna
X_RAM = 2.65                          # cara del parachoques de la cuaderna del ramal
L_RAM = X_RAM + 0.05                  # 2,70: origen de esa cuaderna (girada -90 grados)
R_NUDO = 1.0                          # radio en planta del medallon del techo
R_HUECO = R_NUDO + 0.12               # los cojines y las franjas se apartan del medallon hasta aqui
G_ARISTA = 0.30                       # los cojines se apartan de la arista hasta aqui (el parachoques no los pisa)
BANDAS = ((-35.0, 2.0), (2.0, 38.0), (38.0, 63.0), (72.0, 90.0))   # filas de cojines, como en el pasillo
BANDA_LUZ = (64.5, 71.6)


def M(n):
    return bpy.data.materials[n]


# --------------------------------------------------------------------------------------------------- coleccion
def preparar():
    col = bpy.data.collections.get("cruce_t")
    if col:
        for o in list(col.objects):
            bpy.data.objects.remove(o)
    else:
        col = bpy.data.collections.new("cruce_t")
        bpy.context.scene.collection.children.link(col)
    for o in list(bpy.data.collections["choques"].objects):
        if o.name.startswith("choque_cruce"):
            bpy.data.objects.remove(o)
    return col


COL = preparar()


def pieza(nombre, bm, mats, bisel=0.0, seg=3, suave=True, subsurf=0):
    o = objeto(nombre, bm, mats, COL, bisel=bisel, segmentos=seg, suave=suave)
    if subsurf:
        s = o.modifiers.new("subsurf", "SUBSURF")
        s.levels = subsurf
        s.render_levels = subsurf
        o.modifiers.move(len(o.modifiers) - 1, 0)
    return o


def espejo(bm):
    """Duplica lo construido del lado y > YC al otro lado (simetria del cruce)."""
    geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
    ret = bmesh.ops.duplicate(bm, geom=geom)
    vs = [g for g in ret["geom"] if isinstance(g, bmesh.types.BMVert)]
    fs = [g for g in ret["geom"] if isinstance(g, bmesh.types.BMFace)]
    for v in vs:
        v.co.y = 2 * YC - v.co.y
    bmesh.ops.reverse_faces(bm, faces=fs)


# --------------------------------------------------------------------------------------------------- geometria
def pared_principal(th, y, lado=1):
    """Punto del tubo principal (eje Y) y su normal hacia dentro. lado 1 estribor, -1 babor."""
    p, n = elipse(th)
    return Vector((lado * p.x, y, p.y)), Vector((lado * n.x, 0.0, n.y))


def pared_ramal(t, x, s=1):
    """Punto del ramal (eje X) y su normal hacia dentro. s 1: pared del lado y > YC."""
    p, n = elipse(t)
    return Vector((x, YC + s * p.x, p.y)), Vector((0.0, s * n.x, n.y))


def arista(th):
    """La arista donde se cortan el tubo principal y el ramal (lado y > YC): x = y - YC = A cos th."""
    p, _ = elipse(th)
    return Vector((p.x, YC + p.x, p.y))


def techo(x, y):
    zm = Cz + Bz * math.sqrt(max(0.0, 1 - (x / A) ** 2))
    if x > 0:
        zb = Cz + Bz * math.sqrt(max(0.0, 1 - ((y - YC) / A) ** 2))
        return max(zm, zb)
    return zm


def corte_nudo(xa):
    """Distancia en el otro eje a la que el circulo del medallon deja libre la pared (0 si no la toca)."""
    return math.sqrt(max(0.0, R_HUECO ** 2 - xa ** 2))


def cojin_param(bm, F, nu=12, nv=10, grosor=0.225, hueco=0.018, borde=0.06, mi=0):
    """Cojin sobre una superficie dada por F(u, v) -> (punto, normal hacia dentro), u y v en [0, 1].
    Igual que cojin_curvo, pero el dominio puede estar recortado (aristas, medallon). Devuelve el contorno del vivo."""
    def largo(fu):
        pts = [fu(k / 16) for k in range(17)]
        return sum((pts[k + 1] - pts[k]).length for k in range(16))
    lu = largo(lambda u: F(u, 0.5)[0])
    lv = largo(lambda v: F(0.5, v)[0])
    hu, hv = hueco / lu, hueco / lv
    us = [hu + (1 - 2 * hu) * i / nu for i in range(nu + 1)]
    vs = [hv + (1 - 2 * hv) * j / nv for j in range(nv + 1)]
    front, back = {}, {}
    for i, u in enumerate(us):
        du = min(i, nu - i) / nu * lu
        for j, v in enumerate(vs):
            dv = min(j, nv - j) / nv * lv
            p, n = F(u, v)
            e = math.sin(min(1.0, min(du, dv) / borde) * math.pi / 2)
            puff = 0.25 * grosor * math.sin(math.pi * i / nu) * math.sin(math.pi * j / nv)
            d = max(0.006, grosor * e) + puff * e
            front[i, j] = bm.verts.new(p + n * d)
            back[i, j] = bm.verts.new(p)
    caras = []
    for i in range(nu):
        for j in range(nv):
            caras.append(bm.faces.new((front[i, j], front[i + 1, j], front[i + 1, j + 1], front[i, j + 1])))
            caras.append(bm.faces.new((back[i, j], back[i, j + 1], back[i + 1, j + 1], back[i + 1, j])))
    bij = [(i, 0) for i in range(nu)] + [(nu, j) for j in range(nv)] + [(i, nv) for i in range(nu, 0, -1)] + [(0, j) for j in range(nv, 0, -1)]
    for k in range(len(bij)):
        a_, b_ = bij[k], bij[(k + 1) % len(bij)]
        caras.append(bm.faces.new((front[a_], back[a_], back[b_], front[b_])))
    for f in caras:
        f.material_index = mi
    ins = 2
    vivo = [front[i, j].co.copy() for (i, j) in
            [(i, ins) for i in range(ins, nu - ins + 1)] + [(nu - ins, j) for j in range(ins + 1, nv - ins + 1)] +
            [(i, nv - ins) for i in range(nu - ins - 1, ins - 1, -1)] + [(ins, j) for j in range(nv - ins - 1, ins, -1)]]
    return vivo


def superficie(bm, F, nu, nv, mi=0):
    """Una superficie de una cara (casco, franja de luz) sobre F(u, v) -> punto."""
    V = [[bm.verts.new(F(i / nu, j / nv)) for j in range(nv + 1)] for i in range(nu + 1)]
    for i in range(nu):
        for j in range(nv):
            f = bm.faces.new((V[i][j], V[i + 1][j], V[i + 1][j + 1], V[i][j + 1]))
            f.material_index = mi


def interp(a, b, u):
    return a + (b - a) * u


# --------------------------------------------------------------------------------------------------- dominios
# Para cada pared, el rango del otro eje en funcion del angulo. Todo del lado y > YC; luego se espeja.
def dom_estribor(th, g=G_ARISTA, nudo=True, y_fin=Y_CORR + 0.02):
    p, _ = elipse(th)
    y0 = YC + p.x + g
    if nudo:
        y0 = max(y0, YC + corte_nudo(p.x))
    return y0, y_fin


def dom_ramal(t, g=G_ARISTA, nudo=True, x_fin=X_RAM + 0.02):
    p, _ = elipse(t)
    x0 = p.x + g
    if nudo:
        x0 = max(x0, corte_nudo(p.x))
    return x0, x_fin


def dom_babor(th, y_ini=YC + 0.15, nudo=True, y_fin=Y_CORR + 0.02):
    p, _ = elipse(th)
    y0 = y_ini
    if nudo:
        y0 = max(y0, YC + corte_nudo(p.x))
    return y0, y_fin


# --------------------------------------------------------------------------------------------------- cojines
def cojines():
    bm, bv = bmesh.new(), bmesh.new()

    def poner(F, nu=12, nv=10):
        vivo = cojin_param(bm, F, nu=nu, nv=nv)
        tubo_camino(bv, vivo, 0.008, True, 10, 0, 1)

    for (t0, t1) in BANDAS:
        # estribor del tubo principal, entre la arista y la cuaderna del pasillo
        def Fe(u, v, t0=t0, t1=t1):
            th = interp(t0, t1, u)
            y0, y1 = dom_estribor(th)
            return pared_principal(th, interp(y0, y1, v), 1)
        poner(Fe)
        # pared del ramal, entre la arista y su cuaderna
        def Fr(u, v, t0=t0, t1=t1):
            t = interp(t0, t1, u)
            x0, x1 = dom_ramal(t)
            return pared_ramal(t, interp(x0, x1, v), 1)
        poner(Fr)
        # babor: dos cojines por mitad, salvo la fila de arriba (que recorta el medallon)
        if t1 >= 90:
            def Fb(u, v, t0=t0, t1=t1):
                th = interp(t0, t1, u)
                y0, y1 = dom_babor(th)
                return pared_principal(th, interp(y0, y1, v), -1)
            poner(Fb)
        else:
            ym = (YC + 0.15 + Y_CORR + 0.02) / 2
            for k in range(2):
                def Fb(u, v, t0=t0, t1=t1, k=k):
                    th = interp(t0, t1, u)
                    y0, y1 = dom_babor(th)
                    ya, yb = (y0, ym) if k == 0 else (ym, y1)
                    return pared_principal(th, interp(ya, yb, v), -1)
                poner(Fb)
    espejo(bm)
    espejo(bv)
    pieza("cruce_cojines", bm, M("cojin_carne"), subsurf=1)
    pieza("cruce_cojines_vivos", bv, M("vivo_cuero"))


# --------------------------------------------------------------------------------------------------- casco
def casco():
    """El fondo de todo: la pared de la elipse bajo los cojines y la pared baja tras el zocalo."""
    bm = bmesh.new()
    pie = lambda s: (1.95 - 0.107 * s, 0.382 * s)          # pared baja: de (1,95, 0) a (1,843, 0,382)
    y_fin, x_fin = Y_CORR + 0.15, X_RAM + 0.15     # entra bajo la cuaderna: sin rendija entre el casco y ella
    # elipse
    superficie(bm, lambda u, v: pared_principal(interp(-35, 90, u), interp(YC + elipse(interp(-35, 90, u))[0].x, y_fin, v), 1)[0], 60, 16)
    superficie(bm, lambda u, v: pared_ramal(interp(-35, 90, u), interp(elipse(interp(-35, 90, u))[0].x, x_fin, v), 1)[0], 60, 16)
    superficie(bm, lambda u, v: pared_principal(interp(90, -35, u), interp(YC, y_fin, v), -1)[0], 60, 16)
    # pared baja
    def pe(u, v):
        xw, z = pie(u)
        return Vector((xw, interp(YC + xw, y_fin, v), z))
    def pr(u, v):
        xw, z = pie(u)
        return Vector((interp(xw, x_fin, v), YC + xw, z))
    def pb(u, v):
        xw, z = pie(1 - u)
        return Vector((-xw, interp(YC, y_fin, v), z))
    superficie(bm, pe, 4, 10)
    superficie(bm, pr, 4, 10)
    superficie(bm, pb, 4, 10)
    espejo(bm)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    pieza("cruce_casco", bm, M("estructura_calida"))


# --------------------------------------------------------------------------------------------------- luces del techo
def franjas():
    bl, bmc = bmesh.new(), bmesh.new()
    t0, t1 = BANDA_LUZ
    off = 0.06

    def franja(F):
        """Una lampara: la franja de luz y un marco de cuatro lados (como el de las tapas de rejilla)."""
        superficie(bl, lambda u, v: (lambda pn: pn[0] + pn[1] * off)(F(u, v)), 6, 24)
        bordes = [[F(u, k / 24) for k in range(25)] for u in (0.0, 1.0)] + [[F(k / 6, v) for k in range(7)] for v in (0.0, 1.0)]
        for pts0 in bordes:
            fila = [(bmc.verts.new(p), bmc.verts.new(p + n * 0.09)) for (p, n) in pts0]
            for k in range(len(fila) - 1):
                (a0, a1), (b0, b1) = fila[k], fila[k + 1]
                bmc.faces.new((a0, a1, b1, b0))

    g = G_ARISTA + 0.08                     # las lamparas acaban antes del parachoques de la arista
    fin_y, fin_x = Y_CORR - 0.1, X_RAM - 0.1  # y antes del parachoques de la cuaderna
    franja(lambda u, v: (lambda th: pared_principal(th, interp(*dom_estribor(th, g=g, y_fin=fin_y), v), 1))(interp(t0, t1, u)))
    franja(lambda u, v: (lambda t: pared_ramal(t, interp(*dom_ramal(t, g=g, x_fin=fin_x), v), 1))(interp(t0, t1, u)))
    franja(lambda u, v: (lambda th: pared_principal(th, interp(*dom_babor(th, y_ini=YC, y_fin=fin_y), v), -1))(interp(t0, t1, u)))
    espejo(bl)
    espejo(bmc)
    pieza("cruce_luz_techo", bl, M("luz_calida"), suave=False)
    o = pieza("cruce_luz_techo_marco", bmc, M("estructura_calida"), suave=False)
    o.modifiers.new("grosor", "SOLIDIFY").thickness = 0.012


def nudo():
    """Medallon acolchado en el cruce de las aristas, con un difusor en el centro y un anillo de neon alrededor."""
    bm, bv, bd, bn, bh, bf = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    nr, nf = 10, 64
    grosor, borde = 0.1, 0.12
    # el medallon es redondo: sigue una cupula de revolucion (siempre por debajo del techo) y un faldon lo une al techo
    cupula = lambda r: Cz + Bz * math.sqrt(max(0.0, 1 - (r / A) ** 2))
    rings_f, rings_b = [], []
    for i in range(1, nr + 1):
        r = R_NUDO * i / nr
        e = math.sin(min(1.0, (R_NUDO - r) / borde) * math.pi / 2) if r < R_NUDO else 0.0
        puff = 0.03 * math.cos(r / R_NUDO * math.pi / 2)
        rf, rb = [], []
        for k in range(nf):
            a = 2 * math.pi * k / nf
            x, y = r * math.cos(a), YC + r * math.sin(a)
            z = cupula(r)
            rf.append(bm.verts.new((x, y, z - max(0.006, grosor * e) - puff * e)))
            rb.append(bm.verts.new((x, y, z)))
        rings_f.append(rf)
        rings_b.append(rb)
    cf = bm.verts.new((0, YC, cupula(0) - grosor - 0.03))
    for k in range(nf):
        k2 = (k + 1) % nf
        bm.faces.new((cf, rings_f[0][k2], rings_f[0][k]))
        for i in range(nr - 1):
            bm.faces.new((rings_f[i][k], rings_f[i][k2], rings_f[i + 1][k2], rings_f[i + 1][k]))
            bm.faces.new((rings_b[i][k], rings_b[i + 1][k], rings_b[i + 1][k2], rings_b[i][k2]))
        bm.faces.new((rings_f[nr - 1][k], rings_f[nr - 1][k2], rings_b[nr - 1][k2], rings_b[nr - 1][k]))
    pieza("cruce_medallon", bm, M("cojin_carne"), subsurf=1)
    # faldon: de la cupula al techo de verdad, por fuera del canto del medallon
    top, bot = [], []
    for k in range(nf):
        a = 2 * math.pi * k / nf
        x, y = (R_NUDO + 0.004) * math.cos(a), YC + (R_NUDO + 0.004) * math.sin(a)
        bot.append(bf.verts.new((x, y, cupula(R_NUDO) - 0.02)))
        top.append(bf.verts.new((x, y, techo(x, y) + 0.01)))
    for k in range(nf):
        k2 = (k + 1) % nf
        bf.faces.new((bot[k], bot[k2], top[k2], top[k]))
    o = pieza("cruce_medallon_faldon", bf, M("estructura_calida"))
    o.modifiers.new("grosor", "SOLIDIFY").thickness = 0.01
    # vivo del medallon
    rv = R_NUDO - 0.16
    pts = []
    for k in range(64):
        a = 2 * math.pi * k / 64
        x, y = rv * math.cos(a), YC + rv * math.sin(a)
        pts.append(Vector((x, y, cupula(rv) - grosor - 0.03 * math.cos(rv / R_NUDO * math.pi / 2) - 0.004)))
    tubo_camino(bv, pts, 0.009, True, 10, 0, 0)
    pieza("cruce_medallon_vivo", bv, M("vivo_cuero"))
    # difusor del centro: plato oscuro con tres aros
    zc = cupula(0) - grosor - 0.03
    bmesh.ops.create_cone(bd, cap_ends=True, segments=48, radius1=0.22, radius2=0.22, depth=0.02,
                          matrix=Matrix.Translation((0, YC, zc - 0.005)))
    for r in (0.08, 0.14, 0.2):
        anillo(bd, (0, YC, zc - 0.018), (0, 0, 1), r - 0.008, r, 0.012, 48, mi=1)
    pieza("cruce_difusor", bd, [M("estructura_calida"), M("metal_calido")], bisel=0.003, seg=2)
    # anillo de neon en el hueco entre el medallon y los cojines, con sus grapas
    rl = (R_NUDO + R_HUECO) / 2
    pts = []
    for k in range(96):
        a = 2 * math.pi * k / 96
        x, y = rl * math.cos(a), YC + rl * math.sin(a)
        pts.append(Vector((x, y, cupula(rl) - 0.05)))
    tubo_camino(bn, pts, 0.022, True, 14, 0, 1)
    pieza("cruce_neon", bn, M("luz_calida"))
    for k in range(12):
        a = 2 * math.pi * (k + 0.5) / 12
        x, y = rl * math.cos(a), YC + rl * math.sin(a)
        z0, z1 = cupula(rl) - 0.05, techo(x, y)
        tubo(bh, (x, y, z0 - 0.025), (x, y, z1 + 0.01), 0.012, 12)
        anillo(bh, (x, y, z0), (math.cos(a + math.pi / 2), math.sin(a + math.pi / 2), 0), 0.024, 0.032, 0.02, 16)
    pieza("cruce_neon_grapas", bh, M("metal_calido"), bisel=0.002, seg=2)


# --------------------------------------------------------------------------------------------------- parachoques
def almohada(bm, back, normales, wdir, ancho, fondo, nu=14, p=2.4):
    """Barrido de la seccion de cojin (superelipse) a lo largo de una linea de espalda."""
    filas = []
    for B, N in zip(back, normales):
        fila = []
        for j in range(nu + 1):
            s = -1 + 2 * j / nu
            h = (1 - abs(s) ** p) ** (1 / p)
            fila.append(bm.verts.new(B + wdir * (s * ancho / 2) + N * (fondo * h)))
        filas.append(fila)
    for i in range(len(filas) - 1):
        a, b = filas[i], filas[i + 1]
        for j in range(nu):
            bm.faces.new((a[j], a[j + 1], b[j + 1], b[j]))
        bm.faces.new((a[nu], a[0], b[0], b[nu]))
    for fila in (filas[0], filas[-1]):
        bm.faces.new(fila if fila is filas[-1] else list(reversed(fila)))


def parachoques():
    """Parachoques redondo en cada arista del cruce y media cuaderna acolchada en la pared de babor."""
    bm = bmesh.new()
    # aristas: tubo que abraza la esquina; empieza por encima del zocalo (sin pisarlo) con la punta redonda
    th_fin = math.degrees(math.acos(min(1.0, (R_HUECO + 0.02) / (math.sqrt(2) * A))))
    pts = []
    for k in range(60):
        th = interp(-29.0, th_fin, k / 59)
        p, n = elipse(th)
        n1, n2 = Vector((n.x, 0, n.y)), Vector((0, n.x, n.y))
        pts.append(arista(th) + (n1 + n2).normalized() * 0.10)
    tubo_camino(bm, pts, 0.2, False, 24, 0, 0)
    bmesh.ops.create_uvsphere(bm, u_segments=24, v_segments=12, radius=0.2, matrix=Matrix.Translation(pts[0]))
    espejo(bm)
    # media cuaderna de babor, en y = YC: cuaderna de acero de 25 cm y su parachoques, como las del pasillo
    linea = []                                   # (punto en la pared, normal hacia dentro)
    for k in range(6):
        s = k / 5
        linea.append((Vector((-(1.95 - 0.107 * s), YC, 0.382 * s)), Vector((1.0, 0, 0.28)).normalized()))
    th_top = math.degrees(math.acos((R_HUECO + 0.05) / A))
    for k in range(1, 50):
        th = interp(-35.0, th_top, k / 49)
        linea.append(pared_principal(th, YC, -1))
    bc = bmesh.new()
    filas = []
    for (O, n) in linea:
        I = O + n * 0.17
        filas.append([bc.verts.new(O + Vector((0, -0.125, 0))), bc.verts.new(I + Vector((0, -0.125, 0))),
                      bc.verts.new(I + Vector((0, 0.125, 0))), bc.verts.new(O + Vector((0, 0.125, 0)))])
    for i in range(len(filas) - 1):
        a, b = filas[i], filas[i + 1]
        for j in range(4):
            bc.faces.new((a[j], a[(j + 1) % 4], b[(j + 1) % 4], b[j]))
    bc.faces.new(list(reversed(filas[0])))
    bc.faces.new(filas[-1])
    pieza("cruce_media_cuaderna", bc, M("estructura_calida"), bisel=0.02, seg=3)
    almohada(bm, [O + n * 0.17 for (O, n) in linea], [n for (O, n) in linea], Vector((0, 1, 0)), 0.35, 0.30)
    pieza("cruce_parachoques", bm, M("vivo_cuero"))


# --------------------------------------------------------------------------------------------------- zocalos
PERFIL_ZOC = []
for k in range(5):                                          # de la espalda abajo al canto de delante
    a = math.radians(-90 + 90 * k / 4)
    PERFIL_ZOC.append((0.324 + 0.036 * math.cos(a), 0.036 + 0.036 * math.sin(a)))
for k in range(11):
    a = math.radians(90 * k / 10)
    PERFIL_ZOC.append((0.18 + 0.18 * math.cos(a), 0.24 + 0.18 * math.sin(a)))
PERFIL_ZOC = [(0.0, 0.0)] + PERFIL_ZOC + [(0.0, 0.42)]


def zocalos():
    """Zocalos rectos (bisel por pesos) y la esquina barrida que dobla la arista. Todos del lado y > YC."""
    # rectos: (eje, espalda, sentido del frente, desde, hasta, redondo en desde, redondo en hasta)
    rectos = [
        ("y", 2.0, -1, YC + 2.0, Y_CORR - 0.04, False, True),       # estribor, de la esquina a la cuaderna
        ("x", YC + 2.0, -1, 2.0, X_RAM - 0.04, False, True),        # ramal, de la esquina a su cuaderna
        ("y", -2.0, 1, YC + 0.215, Y_CORR - 0.04, True, True),      # babor
    ]
    bz = bmesh.new()
    pesos = []
    for (eje, fijo, lado, a, b, ra, rb) in rectos:
        if eje == "y":
            x0, x1 = sorted((fijo, fijo + lado * 0.36))
            v = caja(bz, (x0, a, 0.0), (x1, b, 0.42))
        else:
            y0, y1 = sorted((fijo, fijo + lado * 0.36))
            v = caja(bz, (a, y0, 0.0), (b, y1, 0.42))
        pesos.append((v, eje, fijo, lado, a, b, ra, rb))
    bw = bz.edges.layers.float.new("bevel_weight_edge")
    for (v, eje, fijo, lado, a, b, ra, rb) in pesos:
        sv = set(v)
        frente = fijo + lado * 0.36
        ax = 1 if eje == "y" else 0          # coordenada a lo largo
        ac = 0 if eje == "y" else 1          # coordenada de frente
        for e in {e for vv in v for e in vv.link_edges}:
            p, q = e.verts[0].co, e.verts[1].co
            igual = lambda c, val: abs(p[c] - val) < 1e-4 and abs(q[c] - val) < 1e-4
            en_frente, arriba, abajo, espalda = igual(ac, frente), igual(2, 0.42), igual(2, 0.0), igual(ac, fijo)
            fin_a, fin_b = igual(ax, a), igual(ax, b)
            if espalda or (fin_a and not ra) or (fin_b and not rb):
                w = 0.0
            elif abajo:
                w = 0.2
            elif en_frente or arriba or fin_a or fin_b:
                w = 1.0
            else:
                w = 0.0
            e[bw] = w
    espejo(bz)
    o = pieza("cruce_zocalos", bz, M("cojin_carne"), bisel=0.0)
    m = o.modifiers.new("bisel", "BEVEL")
    m.limit_method = "WEIGHT"
    m.width = 0.18
    m.segments = 10
    m.profile = 0.5
    o.modifiers.move(len(o.modifiers) - 1, 0)
    # esquina: el perfil barrido un cuarto de vuelta alrededor de la arista (centro en x = 2, y = YC + 2)
    be = bmesh.new()
    cx, cy = 2.0, YC + 2.0
    n = len(PERFIL_ZOC)
    filas = []
    for k in range(17):
        f = math.radians(90 * k / 16)
        filas.append([be.verts.new((cx - d * math.cos(f), cy - d * math.sin(f), z)) for (d, z) in PERFIL_ZOC])
    for k in range(16):
        a, b = filas[k], filas[k + 1]
        for i in range(n):
            be.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
    be.faces.new(list(reversed(filas[0])))
    be.faces.new(filas[-1])
    espejo(be)
    pieza("cruce_zocalo_esquinas", be, M("cojin_carne"))
    # vivos: babor recto; en estribor un solo vivo que dobla la esquina
    bv = bmesh.new()
    def rr(s0, s1, z0, z1, r, n=5):
        pts = []
        for (cs, cz_, a0) in ((s1 - r, z0 + r, -90), (s1 - r, z1 - r, 0), (s0 + r, z1 - r, 90), (s0 + r, z0 + r, 180)):
            for k in range(n + 1):
                a = math.radians(a0 + 90 * k / n)
                pts.append((cs + r * math.cos(a), cz_ + r * math.sin(a)))
        return pts
    yb0, yb1 = YC + 0.215 + 0.2, Y_CORR - 0.04 - 0.25
    tubo_camino(bv, [(-1.64 + 0.004, s, z) for (s, z) in rr(yb0, yb1, 0.075, 0.2, 0.05)], 0.008, True, 10, 0, 1)
    # camino en L por el frente (d = 0,364): estribor (y baja hacia la esquina), arco, ramal (x sube)
    d = 0.364
    tramo_e = (Y_CORR - 0.04 - 0.25) - (YC + 2.0)
    arco = math.pi / 2 * d
    tramo_r = (X_RAM - 0.04 - 0.25) - 2.0
    total = tramo_e + arco + tramo_r
    def camino(s):
        if s <= tramo_e:
            return Vector((cx - d, Y_CORR - 0.04 - 0.25 - s))
        s -= tramo_e
        if s <= arco:
            f = s / d
            return Vector((cx - d * math.cos(f), cy - d * math.sin(f)))
        s -= arco
        return Vector((cx + s, cy - d))
    # el contorno en (s, z), con los lados largos partidos en trozos de 5 cm para que sigan bien el arco
    pts = []
    base = rr(0.0, total, 0.075, 0.2, 0.05)
    for i in range(len(base)):
        (s0, z0), (s1, z1) = base[i], base[(i + 1) % len(base)]
        n = max(1, int(abs(s1 - s0) / 0.05))
        for k in range(n):
            s, z = interp(s0, s1, k / n), interp(z0, z1, k / n)
            q = camino(min(max(s, 0.0), total))
            pts.append((q.x, q.y, z))
    tubo_camino(bv, pts, 0.008, True, 10, 0, 1)
    espejo(bv)
    pieza("cruce_zocalo_vivos", bv, M("vivo_cuero"))


# --------------------------------------------------------------------------------------------------- suelo
def rejilla(bm, eje, c0, c1, a, b):
    """Tapa de drenaje con marco, asas y asiento. eje: 'y' o 'x' (a lo largo); c0..c1 de canto a canto; a..b a lo largo."""
    def P(c, l, z):
        return (c, l, z) if eje == "y" else (l, c, z)
    def box(ca, cb, la, lb, za, zb, mi=0):
        p0, p1 = P(ca, la, za), P(cb, lb, zb)
        caja(bm, tuple(min(p0[i], p1[i]) for i in range(3)), tuple(max(p0[i], p1[i]) for i in range(3)), mi=mi)
    Bm = 0.03
    # barras de traves cada 6,3 cm y dos largueros
    n = int((b - a - 2 * Bm) / 0.063)
    paso = (b - a - 2 * Bm) / n
    for k in range(1, n):
        l = a + Bm + k * paso
        box(c0 + Bm, c1 - Bm, l - 0.008, l + 0.008, -0.035, 0.0)
    for f in (1 / 3, 2 / 3):
        c = interp(c0, c1, f)
        box(c - 0.01, c + 0.01, a + Bm, b - Bm, -0.045, -0.003)
    # marco
    box(c0, c1, a, a + Bm, -0.05, 0.003)
    box(c0, c1, b - Bm, b, -0.05, 0.003)
    box(c0, c0 + Bm, a + Bm, b - Bm, -0.05, 0.003)
    box(c1 - Bm, c1, a + Bm, b - Bm, -0.05, 0.003)
    # asas
    cm = (c0 + c1) / 2
    for l in (a + Bm / 2, b - Bm / 2):
        box(cm - 0.04, cm + 0.04, l - 0.006, l + 0.006, 0.003, 0.006, mi=1)
    # asiento
    S = 0.015
    box(c0 - S, c1 + S, a - S, a, -0.06, -0.002, mi=1)
    box(c0 - S, c1 + S, b, b + S, -0.06, -0.002, mi=1)
    box(c0 - S, c0, a, b, -0.06, -0.002, mi=1)
    box(c1, c1 + S, a, b, -0.06, -0.002, mi=1)


def zanja(bm, bl, eje, sentido, a, b, eje_c=0.0):
    """Zanja de servicio bajo una tapa, como mod_zanja. sentido: 1 si el canto de fuera queda hacia +, -1 si hacia -.
    eje_c: donde esta el eje del tubo en la coordenada de canto (0 en el principal, YC en el ramal)."""
    def P(c, l, z):
        return (c, l, z) if eje == "y" else (l, c, z)
    def box(ca, cb, la, lb, za, zb, b_=bm, mi=0):
        p0, p1 = P(ca, la, za), P(cb, lb, zb)
        caja(b_, tuple(min(p0[i], p1[i]) for i in range(3)), tuple(max(p0[i], p1[i]) for i in range(3)), mi=mi)
    s = sentido
    c = lambda v: eje_c + s * v
    box(c(1.12), c(1.64), a, b, -0.32, -0.3)            # fondo
    box(c(1.12), c(1.15), a, b, -0.3, 0.0)              # canto de dentro
    box(c(1.60), c(1.64), a, b, -0.3, 0.01)             # canto de fuera
    box(c(1.14), c(1.62), a, b, -0.255, -0.25)          # repisa
    for l in (a, b - 0.02):
        box(c(1.12), c(1.64), l, l + 0.02, -0.3, -0.06)  # testeros
    box(c(1.22), c(1.52), a + 0.05, b - 0.05, -0.248, -0.246, b_=bl)


def pletina(bm, x0, x1, y0, y1, pernos):
    caja(bm, (x0, y0, -0.05), (x1, y1, 0.012), mi=0)
    for (x, y) in pernos:
        perno(bm, (x, y, 0.012), (0, 0, 1), r=0.014, h=0.008, mi=2)


def suelo():
    br, bz, bl, bp = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    # babor: dos tapas, entre la cuaderna del pasillo y la media cuaderna
    rejilla(br, "y", -1.59, -1.15, YC + 0.21, Y_CORR - 0.035)
    zanja(bz, bl, "y", -1, YC + 0.195, Y_CORR - 0.02)
    # estribor: de la esquina a la cuaderna del pasillo
    rejilla(br, "y", 1.15, 1.59, YC + 1.995, Y_CORR - 0.035)
    zanja(bz, bl, "y", 1, YC + 1.98, Y_CORR - 0.02)
    # ramal: de la esquina a su cuaderna (canto de fuera hacia y > YC)
    rejilla(br, "x", YC + 1.15, YC + 1.59, 1.995, X_RAM - 0.035)
    zanja(bz, bl, "x", 1, 1.98, X_RAM - 0.02, eje_c=YC)
    # pletina de la esquina, bajo el zocalo que dobla
    pletina(bp, 1.10, 1.98, YC + 1.10, YC + 1.98, [(1.25, YC + 1.25), (1.85, YC + 1.25), (1.25, YC + 1.85), (1.55, YC + 1.55)])
    # pletina bajo la media cuaderna de babor (solo la mitad: se espeja)
    pletina(bp, -1.995, -1.1, YC, YC + 0.195, [(-1.25, YC + 0.12), (-1.45, YC + 0.12), (-1.8, YC + 0.12)])
    for b_ in (br, bz, bl, bp):
        espejo(b_)
    bmesh.ops.remove_doubles(bp, verts=bp.verts, dist=1e-4)
    pieza("cruce_rejillas", br, [M("rejilla_calida"), M("estructura_calida")], bisel=0.003, seg=2)
    pieza("cruce_zanjas", bz, M("estructura_calida"), bisel=0.004, seg=2)
    pieza("cruce_zanjas_luz", bl, M("brillo_bajo_rejilla"), suave=False)
    pieza("cruce_pletinas", bp, [M("estructura_calida"), M("goma_calida"), M("metal_calido")], bisel=0.005, seg=2)


def cantos_estribor():
    """El canto de goma de estribor dobla hacia el ramal con una curva, de una pieza, en vez de cruzarse."""
    bm = bmesh.new()
    xc, rc = 1.11, 0.12
    pts = []
    y_codo = YC + xc + rc
    n = max(2, int((-0.002 - y_codo) / 0.1))
    pts += [Vector((xc, interp(-0.002, y_codo, k / n), 0.0)) for k in range(n)]
    for k in range(13):
        a = math.radians(180 + 90 * k / 12)
        pts.append(Vector((xc + rc + rc * math.cos(a), YC + xc + rc + rc * math.sin(a), 0.0)))
    x_codo = xc + rc
    n = max(2, int((L_RAM - 0.002 - x_codo) / 0.1))
    pts += [Vector((interp(x_codo, L_RAM - 0.002, k / n), YC + xc, 0.0)) for k in range(1, n + 1)]
    tubo_camino(bm, pts, 0.04, False, 16, 0, 0)
    espejo(bm)
    pieza("cruce_cantos_estribor", bm, M("goma_calida"))


# --------------------------------------------------------------------------------------------------- copias enlazadas
def copia(nombre, malla, matriz, mods_de=None):
    o = bpy.data.objects.new(nombre, bpy.data.meshes[malla])
    COL.objects.link(o)
    o.matrix_world = matriz
    if mods_de is not None:
        for m in mods_de.modifiers:
            nm = o.modifiers.new(m.name, m.type)
            for p in ("width", "segments", "limit_method", "angle_limit", "harden_normals", "keep_sharp", "profile", "levels", "render_levels"):
                if hasattr(m, p):
                    try:
                        setattr(nm, p, getattr(m, p))
                    except Exception:
                        pass
    return o


def copias():
    T = Matrix.Translation
    Rr = Matrix.Rotation(math.radians(-90), 4, "Z")          # local y -> mundo x (el ramal)
    Sx = Matrix.Diagonal((-1, 1, 1, 1))
    # pasarela principal por el cruce (las estrias van a lo largo, asi que se puede estirar en y)
    def estirada(nombre, malla, y0, y1, espejar, base_x=0.0):
        S = Matrix.Diagonal((1, (y1 - y0) / 2.0, 1, 1))
        m = T((base_x, y0, 0)) @ (Sx if espejar else Matrix()) @ S
        return copia(nombre, malla, m, bpy.data.objects["pasarela_0"])
    # una pieza de goma por pasillo: la del pasillo principal (de cuaderna a cuaderna) y la del ramal,
    # con 4 mm de junta entre ellas, para que se lean como piezas que se pueden cambiar
    estirada("cruce_pasarela", "mod_pasarela", L_FAR + 0.002, -0.002, False)
    estirada("cruce_pasarela_b", "mod_pasarela", L_FAR + 0.002, -0.002, True)
    estirada("cruce_canto_babor", "mod_pasarela_canto", L_FAR + 0.002, -0.002, True)
    def ramal(nombre, malla, x0, x1, espejar):
        S = Matrix.Diagonal((1, (x1 - x0) / 2.0, 1, 1))
        m = T((x0, YC, 0)) @ Rr @ (Sx if espejar else Matrix()) @ S
        return copia(nombre, malla, m, bpy.data.objects["pasarela_0"])
    ramal("cruce_pasarela_ramal", "mod_pasarela", 1.104, L_RAM - 0.002, False)
    ramal("cruce_pasarela_ramal_b", "mod_pasarela", 1.104, L_RAM - 0.002, True)
    cantos_estribor()
    # cuaderna del otro lado del cruce y su pletina
    for nm, malla in (("cuaderna", "mod_cuaderna"), ("cuaderna_parachoques", "mod_cuaderna_parachoques")):
        copia("cruce_%s_lejos" % nm, malla, T((0, L_FAR, 0)), bpy.data.objects["%s_0" % nm])
    copia("cruce_zanja_remate_lejos", "mod_zanja_remate", T((0, L_FAR, 0)), bpy.data.objects["zanja_remate_0"])
    copia("cruce_zanja_remate_lejos_b", "mod_zanja_remate", T((0, L_FAR, 0)) @ Sx, bpy.data.objects["zanja_remate_0"])
    # un tramo de pasillo antes y un tramo de ramal: el modulo 0 entero, copiado
    modulo0 = [o for o in bpy.data.objects if (o.name.endswith("_0") or o.name.endswith("_0_b")) and o.type == "MESH"
               and o.users_collection and o.users_collection[0].name == "pasillo_prototipo"]
    for o in modulo0:
        copia("pasillo_m1_" + o.name, o.data.name, T((0, L_FAR - 2.0, 0)) @ o.matrix_world, o)
        copia("ramal_" + o.name, o.data.name, T((L_RAM, YC, 0)) @ Rr @ o.matrix_world, o)
    # el final del ramal no lleva cuaderna: ahi va el micromodulo de puerta (puerta_t.py), que trae la suya
    # luces de prueba
    for n, loc in (("cruce_luz_nudo", (0.0, YC, 3.0)), ("cruce_luz_ramal", (L_RAM + 1.2, YC, 3.15)), ("cruce_luz_pasillo", (0.0, L_FAR - 0.8, 3.15))):
        src = bpy.data.objects["prueba_luz_0"]
        o = bpy.data.objects.new(n, src.data)
        COL.objects.link(o)
        o.location = loc
        if n == "cruce_luz_ramal":
            o.rotation_euler = (0, 0, math.radians(-90))
    for n, loc in (("cruce_relleno_a", (0.0, YC + 1.25, 2.6)), ("cruce_relleno_b", (0.0, YC - 1.25, 2.6)), ("cruce_relleno_c", (1.8, YC, 2.6)),
                   ("ramal_relleno", (L_RAM + 1.0, YC, 2.6)), ("pasillo_m1_relleno", (0.0, L_FAR - 1.0, 2.6))):
        o = bpy.data.objects.new(n, bpy.data.objects["prueba_techo_0"].data)
        COL.objects.link(o)
        o.location = loc


# --------------------------------------------------------------------------------------------------- choques
def choques():
    col = bpy.data.collections["choques"]
    mat = bpy.data.materials.get("choque")
    def c(nombre, lo, hi):
        bm = bmesh.new()
        caja(bm, lo, hi)
        me = bpy.data.meshes.new(nombre)
        bm.to_mesh(me)
        bm.free()
        o = bpy.data.objects.new(nombre, me)
        col.objects.link(o)
        if mat:
            me.materials.append(mat)
        o.display_type = "WIRE"
        o.hide_render = True
    c("choque_cruce_suelo", (-2.0, Y_FAR, -0.4), (2.0, Y_CORR, 0.0))
    c("choque_cruce_suelo_ramal", (2.0, YC - 2.0, -0.4), (L_RAM, YC + 2.0, 0.0))
    c("choque_cruce_babor", (-2.45, Y_FAR, 0.0), (-1.62, Y_CORR, 3.0))
    c("choque_cruce_estribor_a", (1.62, YC + 1.62, 0.0), (2.45, Y_CORR, 3.0))
    c("choque_cruce_estribor_b", (1.62, Y_FAR, 0.0), (2.45, YC - 1.62, 3.0))
    c("choque_cruce_ramal_a", (2.0, YC + 1.62, 0.0), (L_RAM, YC + 2.45, 3.0))
    c("choque_cruce_ramal_b", (2.0, YC - 2.45, 0.0), (L_RAM, YC - 1.62, 3.0))
    c("choque_cruce_techo", (-2.0, Y_FAR, 3.05), (2.0, Y_CORR, 3.8))
    c("choque_cruce_techo_ramal", (2.0, YC - 2.0, 3.05), (L_RAM, YC + 2.0, 3.8))


def main():
    casco()
    cojines()
    franjas()
    nudo()
    parachoques()
    zocalos()
    suelo()
    copias()
    choques()


main()
