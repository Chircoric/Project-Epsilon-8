# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Detalles del puente oscuro, cargados por construir_puente_oscuro.py (exec en su espacio de nombres):
#   - suelos con relieve: chapa estriada en la oficina y placas de lagrimas, rejilla y estrias en la zona de popa;
#   - goma-espuma hexagonal de poco detalle en las paredes (popa, costados y muros de la oficina);
#   - soportes de pantalla con placa, pernos y brazo articulado, y cables con su comba hasta una canaleta;
#   - colgadores de las pantallas grandes del techo, con abrazaderas y mazos de cables;
#   - luces de pared y de peldano;
#   - arcos de acero solidos bajo la zona del capitan, entre los pilares, con remaches, clave y luz;
#   - perfiles de goma-espuma en angulo recto en todos los bordes rectos (losas, esquinas, puertas, escaleras,
#     consolas, isla).
import random

MONITORES = []    # (c, right, up, w, h) de las pantallas de la oficina
CONSOLAS = []     # (c, t, n, h, largo)

_monitor0 = Pantallas.monitor
_consola0 = Consolas.consola


def _monitor(self, c, right, up, w, h, depth=0.07, bezel=0.045, pie=True, rugoso=False):
    MONITORES.append((Vector(c), Vector(right).normalized(), Vector(up).normalized(), w, h, pie))
    return _monitor0(self, c, right, up, w, h, depth, bezel, pie, rugoso)


def _consola(self, c, t, n, h, largo=2.6, tapas=2):
    CONSOLAS.append((Vector(c), Vector(t).normalized(), Vector(n).normalized(), h, largo))
    return _consola0(self, c, t, n, h, largo, tapas)


Pantallas.monitor = _monitor
Consolas.consola = _consola


# --- utilidades -------------------------------------------------------------------------------------------------
def perfil_L(m, p0, p1, a, b, g=0.06, e=0.025):
    """Goma-espuma en angulo recto a lo largo de p0-p1 abrazando un canto: a y b son las dos caras que forman el canto
    (vectores unitarios hacia fuera). Seccion en L de alas g y grosor e, con el canto exterior achaflanado."""
    p0, p1, a, b = Vector(p0), Vector(p1), Vector(a).normalized(), Vector(b).normalized()
    t = (p1 - p0).normalized()
    sec = [(0, 0), (g, 0), (g, e), (e + 0.008, e), (e, e + 0.008), (e, g), (0, g)]
    # punto (u, v): u a lo largo de -b (sobre la cara a), v a lo largo de -a (sobre la cara b), desplazado fuera
    def P(base, u, v):
        return base + a * (e - v) * 0 + (-b) * u + (-a) * v + a * e + b * e - a * 0
    va = [m.bm.verts.new(p0 - b * (u - e) - a * (v - e)) for u, v in sec]
    vb = [m.bm.verts.new(p1 - b * (u - e) - a * (v - e)) for u, v in sec]
    n = len(sec)
    fs = [m.bm.faces.new(list(reversed(va))), m.bm.faces.new(vb)]
    for i in range(n):
        fs.append(m.bm.faces.new((va[i], va[(i + 1) % n], vb[(i + 1) % n], vb[i])))
    m._mark(fs, 0)


def caja_bordes(m, lo, hi, caras="zxy", g=0.06):
    """Perfiles en L en las aristas de una caja alineada: las 4 verticales y las 4 de arriba (y abajo si 'b')."""
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    if "v" in caras:
        for x, sx in ((x0, -1), (x1, 1)):
            for y, sy in ((y0, -1), (y1, 1)):
                perfil_L(m, (x, y, z0), (x, y, z1), (sx, 0, 0), (0, sy, 0), g)
    if "t" in caras:
        for y, sy in ((y0, -1), (y1, 1)):
            perfil_L(m, (x0, y, z1), (x1, y, z1), (0, 0, 1), (0, sy, 0), g)
        for x, sx in ((x0, -1), (x1, 1)):
            perfil_L(m, (x, y0, z1), (x, y1, z1), (0, 0, 1), (sx, 0, 0), g)
    if "b" in caras:
        for y, sy in ((y0, -1), (y1, 1)):
            perfil_L(m, (x0, y, z0), (x1, y, z0), (0, 0, -1), (0, sy, 0), g)
        for x, sx in ((x0, -1), (x1, 1)):
            perfil_L(m, (x, y0, z0), (x, y1, z0), (0, 0, -1), (sx, 0, 0), g)


def cable(m, p0, p1, comba=0.15, r=0.008, n=12):
    """Cable con comba (parabola) de p0 a p1."""
    p0, p1 = Vector(p0), Vector(p1)
    pts = [p0 + (p1 - p0) * (k / n) - Vector((0, 0, comba * 4 * (k / n) * (1 - k / n))) for k in range(n + 1)]
    m.barrido(pts, circulo(r, 6))


def hexagono(m, c, nrm, up, r=0.13, fondo=0.045, mi=0):
    """Un cojin hexagonal de goma-espuma sobre una pared: tronco de dos alturas, cara plana algo menor."""
    c, nrm, up = Vector(c), Vector(nrm).normalized(), Vector(up).normalized()
    rt = up.cross(nrm).normalized()
    def anillo(rr, d):
        return [c + nrm * d + rt * (rr * math.cos(math.pi / 6 + i * math.pi / 3)) + up * (rr * math.sin(math.pi / 6 + i * math.pi / 3)) for i in range(6)]
    a0, a1, a2 = anillo(r, 0.0), anillo(r, fondo * 0.55), anillo(r * 0.8, fondo)
    bm = m.bm
    v = [[bm.verts.new(p) for p in a] for a in (a0, a1, a2)]
    fs = [bm.faces.new(list(reversed(v[0]))), bm.faces.new(v[2])]
    for k in range(2):
        for i in range(6):
            fs.append(bm.faces.new((v[k][i], v[k][(i + 1) % 6], v[k + 1][(i + 1) % 6], v[k + 1][i])))
    m._mark(fs, mi)


def panal(m, origen, eje_u, eje_v, nrm, U, V, r=0.13, salta=None, mi=None):
    """Panal de cojines hexagonales en un rectangulo de pared: origen y ejes u (horizontal) y v (vertical)."""
    origen, eje_u, eje_v = Vector(origen), Vector(eje_u).normalized(), Vector(eje_v).normalized()
    dx, dy = r * math.sqrt(3) + 0.012, r * 1.5 + 0.01
    rnd = random.Random(int(abs(origen.x * 7 + origen.y * 3)))
    j = 0
    v = r
    while v < V - r * 0.9:
        u = r * 0.9 + (dx / 2 if j % 2 else 0.0)
        while u < U - r * 0.9:
            p = origen + eje_u * u + eje_v * v
            if not (salta and salta(p)):
                hexagono(m, p, nrm, eje_v, r, 0.045, rnd.choice((0, 0, 0, 1)) if mi is None else mi)
            u += dx
        v += dy
        j += 1


# --- 1. suelos con relieve ------------------------------------------------------------------------------------
def suelos(es, rj):
    """Oficina: placas de 1,2 m de chapa estriada, en espiga (las estrias cambian de sentido placa a placa), con junta.
    Zona de popa del puente: placas de lagrimas (relieve en rombo) con calles de rejilla, solo donde el suelo es 0."""
    for nombre, ya, yb, sx in ETAPAS:
        nx, ny = int(2 * sx / 1.2), int((yb - ya) / 1.2)
        px, py = 2 * sx / nx, (yb - ya) / ny
        for i in range(nx):
            for j in range(ny):
                x0, y0 = -sx + i * px + 0.012, ya + j * py + 0.012
                x1, y1 = x0 + px - 0.024, y0 + py - 0.024
                es.caja((x0, y0, OF_Z), (x1, y1, OF_Z + 0.008), 1)
                k = 7
                for q in range(k):
                    if (i + j) % 2:
                        xa = x0 + 0.05 + (x1 - x0 - 0.1) * q / (k - 1)
                        es.caja((xa - 0.012, y0 + 0.05, OF_Z + 0.008), (xa + 0.012, y1 - 0.05, OF_Z + 0.016), 1)
                    else:
                        ya_ = y0 + 0.05 + (y1 - y0 - 0.1) * q / (k - 1)
                        es.caja((x0 + 0.05, ya_ - 0.012, OF_Z + 0.008), (x1 - 0.05, ya_ + 0.012, OF_Z + 0.016), 1)
    # zona de popa: placas de 1,5 m con lagrimas en rombo; cada cuarta fila, una calle de rejilla con pletinas
    paso = 1.5
    for i in range(-14, 14):
        for j in range(7):
            x0, y0 = i * paso, REAR - 0.02 - (j + 1) * paso
            xc, yc = x0 + paso / 2, y0 + paso / 2
            if any(tier_h(xc + dx, yc + dy) > 0.01 for dx in (-0.7, 0.7) for dy in (-0.7, 0.7)):
                continue
            if abs(xc) < 2.2 and yc < -501.5:            # pie de la escalera de la isla
                continue
            if abs(xc) > G["HALF"] - 0.6:
                continue
            if j == 3:                                     # calle de rejilla
                rj.caja((x0 + 0.02, y0 + 0.02, 0.0), (x0 + paso - 0.02, y0 + paso - 0.02, 0.006), 0)
                for q in range(14):
                    xa = x0 + 0.06 + q * (paso - 0.12) / 13
                    rj.caja((xa - 0.006, y0 + 0.04, 0.006), (xa + 0.006, y0 + paso - 0.04, 0.03), 0)
                continue
            es.caja((x0 + 0.015, y0 + 0.015, 0.0), (x0 + paso - 0.015, y0 + paso - 0.015, 0.01), 1)
            for a in range(6):
                for b in range(6):
                    cx_ = x0 + 0.15 + a * 0.24 + (0.12 if b % 2 else 0)
                    cy_ = y0 + 0.15 + b * 0.24
                    if cx_ > x0 + paso - 0.1:
                        continue
                    ang = math.radians(45 if (a + b) % 2 else -45)
                    M = Matrix.Translation((cx_, cy_, 0.014)) @ Matrix.Rotation(ang, 4, "Z")
                    es.caja_c((0, 0, 0), (0.1, 0.022, 0.008), 1, M)


# --- 2. goma-espuma hexagonal en las paredes --------------------------------------------------------------------
def paredes_hex(gm):
    # pared de popa del puente, bajo el altillo y a los lados: sin puerta, ni escaleras, ni ventanas del vestibulo
    def salta_popa(p):
        if abs(p.x) < G["BACK_DOOR"] + 0.4 and p.z < G["BACK_DOOR_H"] + 0.4:
            return True
        if LAT_X0 - 0.4 < abs(p.x) < LAT_X1 + 0.6:          # escaleras de popa
            return True
        if p.z > OF_Z - LOSA - 0.5 and abs(p.x) < ETAPAS[0][3] + 0.3:
            return True
        return tier_h(p.x, REAR - 0.5) > p.z - 0.4
    panal(gm, (-G["HALF"] + 0.2, YR, 0.25), (1, 0, 0), (0, 0, 1), (0, -1, 0), 2 * G["HALF"] - 0.4, 5.0, 0.16, salta_popa)
    # costados del puente, por encima de las gradas, de la popa hasta donde llega el cristal
    for s in (-1, 1):
        x = s * G["HALF"]
        y0, y1 = -514.0, REAR - 0.5
        def salta_lado(p, s=s):
            if s > 0 and G["LOCK_DOOR0"] - 0.4 < p.y < G["LOCK_DOOR1"] + 0.4 and p.z < G["DOOR_H"] + 0.6:
                return True
            if (p.y < -510.4 or any(b0 - 0.3 < p.y < b1 + 0.3 for b0, b1 in G["SIDE_BAYS"])) and p.z > G["SIDE_SILL"] - 0.45:
                return True                                # ventanales
            return p.z < tier_h(s * (G["HALF"] - 0.6), p.y) + 0.4
        panal(gm, (x, y1 if s > 0 else y0, 0.3), (0, -1, 0) if s > 0 else (0, 1, 0), (0, 0, 1), (-s, 0, 0), y1 - y0, 7.6, 0.16, salta_lado)
    # muros de dentro de la oficina: el zocalo bajo las ventanas y la pared de popa de la etapa 1
    for nombre, ya, yb, sx in ETAPAS:
        for s in (-1, 1):
            def salta_of(p, nombre=nombre):
                return nombre == "terminales" and p.y > YR - 2.0
            panal(gm, (s * (sx - 0.002), yb if s > 0 else ya, OF_Z + 0.08), (0, -1, 0) if s > 0 else (0, 1, 0), (0, 0, 1), (-s, 0, 0),
                  yb - ya, 0.9, 0.1, salta_of, mi=0)


# --- 3. pantallas: soportes, cables y colgadores -----------------------------------------------------------------
def soportes(mt, sp, cb, lz):
    for c, right, up, w, h, pie in MONITORES:
        n = up.cross(right).normalized()                 # hacia quien mira
        trasera = c - n * 0.07
        if pie:                                           # de escritorio: pie con brazo y base atornillada
            base = Vector((trasera.x, trasera.y, OF_Z + 0.78)) - n * 0.12
            sp.cilindro(base, base + Vector((0, 0, 0.012)), 0.11, 16)
            for k in range(4):
                a = k * math.pi / 2 + math.pi / 4
                mt.cilindro(base + Vector((0.075 * math.cos(a), 0.075 * math.sin(a), 0.012)), base + Vector((0.075 * math.cos(a), 0.075 * math.sin(a), 0.02)), 0.01, 6)
            codo = base + Vector((0, 0, 0.3))
            sp.cilindro(base, codo, 0.025, 10)
            sp.cilindro(codo - right * 0.03, codo + right * 0.03, 0.035, 10)
            sp.cilindro(codo, trasera, 0.02, 10)
            sp.caja_c((0, 0, 0), (0.14, 0.14, 0.03), 0, Matrix.Translation(trasera) @ Matrix((right, up, n)).transposed().to_4x4())
            cable(cb, trasera - up * 0.1, base + Vector((0, 0, 0.02)) - n * 0.15, 0.08, 0.006)
            cable(cb, trasera - up * 0.1 + right * 0.03, base + Vector((0, 0, 0.02)) - n * 0.15 + right * 0.04, 0.1, 0.005)
            continue
        # de pared: placa con 4 pernos, brazo de doble articulacion, placa VESA y cables a una canaleta
        pared = trasera - n * 0.18
        M = Matrix.Translation(pared) @ Matrix((right, up, n)).transposed().to_4x4()
        sp.caja_c((0, 0, 0.01), (0.22, 0.32, 0.02), 0, M)
        for sx in (-1, 1):
            for sy in (-1, 1):
                mt.cilindro(M @ Vector((sx * 0.08, sy * 0.12, 0.02)), M @ Vector((sx * 0.08, sy * 0.12, 0.035)), 0.012, 6)
        j1 = M @ Vector((0, 0, 0.09))
        sp.cilindro(M @ Vector((0, 0, 0.02)), j1, 0.03, 10)
        sp.cilindro(j1 - up * 0.04, j1 + up * 0.04, 0.04, 12)
        sp.cilindro(j1, trasera - n * 0.02, 0.025, 10)
        sp.caja_c((0, 0, 0), (0.2, 0.2, 0.025), 0, Matrix.Translation(trasera - n * 0.01) @ Matrix((right, up, n)).transposed().to_4x4())
        for sx in (-1, 1):
            for sy in (-1, 1):
                mt.cilindro(trasera + right * sx * 0.075 + up * sy * 0.075 - n * 0.02, trasera + right * sx * 0.075 + up * sy * 0.075 + n * 0.0, 0.007, 6)
        # canaleta vertical de la pantalla al zocalo, con su luz piloto, y los cables que caen a ella
        suelo = (OF_Z if c.z > OF_Z else 0.0) + 0.05
        cp = pared + right * (w * 0.5 + 0.12)
        sp.caja((min(cp.x, cp.x + n.x * 0.06) - 0.04 * abs(right.x), min(cp.y, cp.y + n.y * 0.06) - 0.04 * abs(right.y), suelo),
                (max(cp.x, cp.x + n.x * 0.06) + 0.04 * abs(right.x), max(cp.y, cp.y + n.y * 0.06) + 0.04 * abs(right.y), c.z), 0)
        lz.caja_c((0, 0, 0), (0.02, 0.02, 0.06), 0, Matrix.Translation(cp + n * 0.065 + Vector((0, 0, (c.z - suelo) * 0.5 + suelo - cp.z))))
        for k, dz in enumerate((0.0, 0.05, 0.1)):
            cable(cb, trasera - up * (h * 0.3) + right * (w * 0.2 + k * 0.03) - n * 0.03, cp + n * 0.03 + Vector((0, 0, -0.1 - dz)), 0.06 + 0.03 * k, 0.006)
    # consolas de la oficina: mazo de cables de cada una a una caja de registro en el suelo, por detras
    for c, t, n, h, largo in CONSOLAS:
        detras = c + Vector((0, 0, h)) - n * 0.5
        caja = detras - n * 0.35
        sp.caja_c((0, 0, 0), (0.34, 0.22, 0.08), 0, Matrix.Translation(caja + Vector((0, 0, 0.04))) @ Matrix((t, n, Vector((0, 0, 1)))).transposed().to_4x4())
        for k in range(4):
            dx = (k - 1.5) * 0.06
            cable(cb, detras + t * dx + Vector((0, 0, 0.55)), caja + t * dx * 0.5 + Vector((0, 0, 0.08)), 0.12 + 0.02 * k, 0.007)
    # pantallas grandes colgadas de la boveda: dos tirantes con abrazaderas y un mazo de cables trenzado
    for (x, z, y) in G["CAMERAS"]:
        for sx in (-1, 1):
            p = Vector((x + sx * G["CAM_W"] * 0.35, y + 0.05, z + G["CAM_H"] * 0.5 + 0.05))
            q = Vector((p.x, p.y, G["roof"](p.x, p.y) - 0.05))
            sp.cilindro(p, q, 0.03, 10)
            sp.caja_c((0, 0, 0), (0.12, 0.12, 0.06), 0, Matrix.Translation(p))
            sp.cilindro(q - Vector((0, 0, 0.03)), q, 0.12, 12)
            for k in range(4):
                a = k * math.pi / 2
                mt.cilindro(q + Vector((0.09 * math.cos(a), 0.09 * math.sin(a), -0.04)), q + Vector((0.09 * math.cos(a), 0.09 * math.sin(a), -0.03)), 0.012, 6)
            for k in range(3):
                zk = p.z + (q.z - p.z) * (k + 1) / 4
                sp.cilindro(Vector((p.x, p.y, zk - 0.02)), Vector((p.x, p.y, zk + 0.02)), 0.045, 10)
        top = Vector((x, y + 0.12, z + G["CAM_H"] * 0.5))
        for k in range(5):
            a = 2 * math.pi * k / 5
            pts = []
            hh = G["roof"](x, y) - top.z
            for i in range(13):
                f = i / 12
                pts.append(top + Vector((0.035 * math.cos(a + f * 6.0), 0.035 * math.sin(a + f * 6.0) + 0.02, hh * f)))
            cb.barrido(pts, circulo(0.009, 6))


# --- 4. luces ---------------------------------------------------------------------------------------------------
def luces(es, lz):
    """Apliques de pared bajos en la oficina (cada 1,5 m, en el zocalo) y luces de peldano en las escaleras."""
    for nombre, ya, yb, sx in ETAPAS:
        for s in (-1, 1):
            n = int((yb - ya) / 1.5)
            for k in range(1, n + 1):
                y = ya + (yb - ya) * k / (n + 1)
                x = s * (sx - 0.003)
                es.caja((min(x, x - s * 0.04), y - 0.12, OF_Z + 0.25), (max(x, x - s * 0.04), y + 0.12, OF_Z + 0.37), 0)
                lz.caja((min(x - s * 0.04, x - s * 0.045), y - 0.09, OF_Z + 0.27), (max(x - s * 0.04, x - s * 0.045), y + 0.09, OF_Z + 0.3), 0)
    # luces bajo los cantos de las consolas
    for c, t, n, h, largo in CONSOLAS:
        p = c + Vector((0, 0, h + 0.64)) + n * 0.45
        lz.caja_c((0, 0, 0), (largo - 0.3, 0.015, 0.01), 0, Matrix.Translation(p) @ Matrix((t, n, Vector((0, 0, 1)))).transposed().to_4x4())


# --- 5. porticos bajo la zona del capitan --------------------------------------------------------------------------
# de pilar a pilar en angulo recto, siguiendo los cantos escalonados de las losas de la oficina (sin diagonales)
_MEDIO = [(3.6, -509.6), (6.6, -509.6), (6.6, -506.4), (10.0, -506.4), (10.0, -502.4), (12.8, -502.4), (12.8, -499.2)]
PILARES_ARCO = [(-x, y) for x, y in reversed(_MEDIO)] + _MEDIO


def lamina(m, poly, t, n, base, d0, d1, mi=0):
    """Extruye un poligono (u, z) del plano del portico entre las profundidades d0 y d1 (a lo largo de n)."""
    pa = [base + t * u + n * d0 + Vector((0, 0, z)) for u, z in poly]
    pb = [base + t * u + n * d1 + Vector((0, 0, z)) for u, z in poly]
    m.solido(pa, pb, mi)


def bloque(m, c, t, n, w, h, d, ch, mi=0):
    """Bloque achaflanado recto (seccion chaflan en t-z) que sale d de una cara de normal n."""
    poly = G["chaflan"](w, h, ch)
    lamina(m, poly, t, n, c, 0.0, d, mi)


def luz_escalonada(sp, lz, c, t, n, w, h):
    """Bloque grueso de iluminacion en una cara: tres escalones con chaflan recto y grueso, y la luz en el ultimo,
    hundida en un marco."""
    bloque(sp, c, t, n, w, h, 0.10, 0.08)
    bloque(sp, c + n * 0.10, t, n, w - 0.14, h - 0.12, 0.08, 0.06)
    bloque(sp, c + n * 0.18, t, n, w - 0.28, h - 0.24, 0.05, 0.04)
    bloque(lz, c + n * 0.225, t, n, w - 0.42, max(0.05, h - 0.4), 0.012, 0.02)


def tira(pt, a3, t, n, u0, u1, z0, z1, d0, d1, mi=0):
    """Caja del plano del portico: de u0 a u1 a lo largo de t, de z0 a z1, de d0 a d1 a lo largo de n."""
    lamina(pt, [(u0, z0), (u1, z0), (u1, z1), (u0, z1)], t, n, a3, d0, d1, mi)


def marco_recto(pt, rv, lz, a3, t, n, ua, ub, zb, zt, zl, prof=0.55, capas=4, paso=0.09):
    """Marco de mamparo recto, sin diagonales: jambas y dintel en capas (cada una mas adentro en el hueco y menos
    gruesa), paneles hundidos en las jambas con tiras de luz verticales, dintel de vigas apiladas con estrias y un
    bloque de luz escalonado encima. ua-ub y zb-zt es el hueco libre; zl, donde acaba el macizo por arriba."""
    for k in range(capas):
        e = k * paso                                  # cuanto entra esta capa en el hueco
        d = prof - k * 0.11                           # media profundidad
        w = 0.5 - k * 0.06                            # ancho de jamba de esta capa
        for u, s in ((ua, -1), (ub, 1)):              # jambas (s hacia fuera del hueco)
            u_in = u - s * e
            tira(pt, a3, t, n, min(u_in, u_in + s * w), max(u_in, u_in + s * w), zb, zt - e + 0.001, -d, d, 0)
        tira(pt, a3, t, n, ua + e - (0.5 - k * 0.06), ub - e + (0.5 - k * 0.06), zt - e, zl if k == 0 else zt - e + 0.32 - k * 0.04, -d, d, 0)
    # paneles hundidos y luces verticales en la cara de las jambas
    for u, s in ((ua, -1), (ub, 1)):
        for f in (-1, 1):
            uc = u + s * 0.28
            tira(rv, a3, t, n, uc - 0.14, uc + 0.14, zb + 0.35, zt - 0.5, f * prof, f * (prof + 0.012), 0)
            tira(lz, a3, t, n, uc - 0.02, uc + 0.02, zb + 0.6, zt - 0.8, f * (prof + 0.012), f * (prof + 0.02), 0)
            for zz in (zb + 0.25, zt - 0.4):           # tornillos de los paneles
                for du in (-0.1, 0.1):
                    q = a3 + t * (uc + du) + n * (f * prof) + Vector((0, 0, zz))
                    rv.cilindro(q, q + n * (f * 0.015), 0.018, 6)
    # estrias del dintel, de jamba a jamba, en las dos caras
    z = zt + 0.1
    while z < zl - 0.08:
        for f in (-1, 1):
            tira(rv, a3, t, n, ua - 0.4, ub + 0.4, z, z + 0.03, f * prof, f * (prof + 0.01), 0)
        z += 0.13
    # bloques de luz escalonados: en el dintel y bajo el hueco de cada jamba
    for f in (-1, 1):
        nn = n * f
        luz_escalonada(pt, lz, a3 + t * ((ua + ub) / 2) + nn * prof + Vector((0, 0, min(zt + 0.35, zl - 0.25))), t, nn, min(1.4, (ub - ua) * 0.5), 0.36)


def pared_tramo(pt, rv, lz, pu, av, a, b, puerta=True):
    """Pared maciza entre dos pilares, del suelo (siguiendo las gradas, en tiras de 0,25 m) hasta la viga de la losa,
    con pilastras rectas en los extremos, zocalo, estrias y una puerta de emergencia donde el suelo es llano."""
    a3, b3 = Vector((a[0], a[1], 0)), Vector((b[0], b[1], 0))
    L = (b3 - a3).length
    t = (b3 - a3).normalized()
    n = Vector((-t.y, t.x, 0))
    zl = OF_Z - LOSA - 0.25
    alto = lambda u: tier_h(*(a3 + t * u).xy)
    # puerta: el tramo de 1,4 m mas centrado con el suelo llano
    hueco = None
    if puerta:
        mejor = None
        u = 0.6
        while u + 1.4 < L - 0.6:
            hs = {round(alto(u + du), 3) for du in (0.0, 0.35, 0.7, 1.05, 1.4)}
            if len(hs) == 1:
                cdist = abs(u + 0.7 - L / 2)
                if mejor is None or cdist < mejor[0]:
                    mejor = (cdist, u)
            u += 0.05
        if mejor:
            hueco = (mejor[1] + 0.1, mejor[1] + 1.3, alto(mejor[1] + 0.7))
    k = int(L / 0.25) + 1
    for i in range(k):
        u0, u1 = L * i / k, L * (i + 1) / k
        h = alto((u0 + u1) / 2)
        if hueco and u1 > hueco[0] - 0.45 and u0 < hueco[1] + 0.45:
            continue
        tira(pt, a3, t, n, u0, u1, h, zl, -0.3, 0.3, 0)
        tira(pt, a3, t, n, u0, u1, h, h + 0.3, -0.36, 0.36, 0)                      # zocalo
    # pilastras en los extremos, junto a los pilares
    for u0, u1 in ((0.0, 0.55), (L - 0.55, L)):
        h = alto((u0 + u1) / 2)
        tira(pt, a3, t, n, u0, u1, h, zl, -0.45, 0.45, 0)
        tira(pt, a3, t, n, u0 + 0.08, u1 - 0.08, h, zl, -0.52, 0.52, 0)
    # estrias horizontales en las dos caras
    for f in (-1, 1):
        z = 1.2
        while z < zl - 0.1:
            segs = [(0.6, L - 0.6)]
            if hueco:
                segs = [(0.6, hueco[0] - 0.7), (hueco[1] + 0.7, L - 0.6)]
            for s0, s1 in segs:
                if s1 - s0 > 0.2:
                    base = max(alto(s0), alto(s1))
                    if z > base + 0.5:
                        tira(rv, a3, t, n, s0, s1, z, z + 0.025, f * 0.3, f * 0.31, 0)
            z += 0.45
    if not hueco:
        return
    ua, ub, h0 = hueco
    zt = h0 + 2.25
    # macizo alrededor de la puerta y su marco de mamparo
    tira(pt, a3, t, n, ua - 0.45, ub + 0.45, zt + 0.5, zl, -0.3, 0.3, 0)
    marco_recto(pt, rv, lz, a3, t, n, ua, ub, h0, zt, zt + 0.5, prof=0.42, capas=3, paso=0.06)
    # hoja de la puerta de emergencia, cerrada: dos paneles, cuarterones, franjas de aviso, palanca y mirilla
    hu0, hu1 = ua + 0.18, ub - 0.18
    ht = zt - 0.18
    tira(pu, a3, t, n, hu0, hu1, h0 + 0.01, ht, -0.06, 0.06, 0)
    for f in (-1, 1):
        for z0, z1 in ((h0 + 0.15, h0 + 1.0), (h0 + 1.15, ht - 0.15)):
            tira(pu, a3, t, n, hu0 + 0.1, hu1 - 0.1, z0, z1, f * 0.06, f * 0.08, 0)
        # franjas de aviso diagonales en el pie de la puerta (en tiras rectas alternas)
        m = 6
        for q in range(m):
            if q % 2 == 0:
                tira(av, a3, t, n, hu0 + (hu1 - hu0) * q / m, hu0 + (hu1 - hu0) * (q + 1) / m, h0 + 0.02, h0 + 0.13, f * 0.06, f * 0.085, 0)
        # palanca de apertura manual y mirilla
        tira(rv, a3, t, n, hu1 - 0.25, hu1 - 0.12, h0 + 0.9, h0 + 1.3, f * 0.08, f * 0.12, 0)
        tira(rv, a3, t, n, hu1 - 0.45, hu1 - 0.12, h0 + 1.24, h0 + 1.3, f * 0.12, f * 0.16, 0)
        tira(lz, a3, t, n, (hu0 + hu1) / 2 - 0.15, (hu0 + hu1) / 2 + 0.15, h0 + 1.55, h0 + 1.7, f * 0.08, f * 0.085, 1)
        # rotulo de salida de emergencia sobre el marco: bloque escalonado con luz roja
        c = a3 + t * ((ua + ub) / 2) + n * (f * 0.42) + Vector((0, 0, zt + 0.25))
        bloque(pt, c, t, n * f, 0.9, 0.3, 0.08, 0.05)
        bloque(lz, c + n * f * 0.08, t, n * f, 0.7, 0.16, 0.012, 0.02, 1)
        # lector y luz de estado junto al marco
        tira(rv, a3, t, n, ub + 0.5, ub + 0.65, h0 + 1.2, h0 + 1.5, f * 0.3, f * 0.34, 0)
        tira(lz, a3, t, n, ub + 0.53, ub + 0.62, h0 + 1.42, h0 + 1.46, f * 0.34, f * 0.345, 1)


def portico_recto(pt, rv, lz, a, b):
    """Portico de paso (por el camino): marco de mamparo recto, gruesos jambas y dintel en capas, a todo el tramo."""
    a3, b3 = Vector((a[0], a[1], 0)), Vector((b[0], b[1], 0))
    L = (b3 - a3).length
    t = (b3 - a3).normalized()
    n = Vector((-t.y, t.x, 0))
    zl = OF_Z - LOSA - 0.25
    ua, ub = 0.3 + 0.27, L - 0.3 - 0.27
    zb = min(tier_h(*(a3 + t * u).xy) for u in (ua, ub))
    zt = zl - 0.75
    # las jambas arrancan cada una de su suelo: se rellena hasta zb por debajo si el suelo esta mas alto
    marco_recto(pt, rv, lz, a3, t, n, ua, ub, zb, zt, zl)
    for u, s in ((ua, -1), (ub, 1)):
        h = tier_h(*(a3 + t * u).xy)
        tira(pt, a3, t, n, min(u, u + s * 0.6), max(u, u + s * 0.6), h, h + 0.35, -0.65, 0.65, 0)   # zocalo


def paso_pasillo(pt, rv, lz, pu, av, a, b):
    """Tramo central: pared con el hueco del pasillo que sube a la isla (a RING_TOP), enmarcado como una puerta de
    emergencia abierta (la hoja recogida arriba)."""
    a3, b3 = Vector((a[0], a[1], 0)), Vector((b[0], b[1], 0))
    L = (b3 - a3).length
    t = (b3 - a3).normalized()
    n = Vector((-t.y, t.x, 0))
    zl = OF_Z - LOSA - 0.25
    xm = L / 2
    hw = G["WALK_HALF"] + 0.35
    ua, ub = xm - hw, xm + hw
    zb, zt = RING_TOP, RING_TOP + 2.05
    k = int(L / 0.25) + 1
    for i in range(k):
        u0, u1 = L * i / k, L * (i + 1) / k
        h = tier_h(*(a3 + t * ((u0 + u1) / 2)).xy)
        if u1 > ua - 0.45 and u0 < ub + 0.45:
            # bajo el hueco: macizo hasta el piso del pasillo (que ya es solido entre +-WALK_HALF)
            tira(pt, a3, t, n, u0, u1, h, zb, -0.3, 0.3, 0)
            continue
        tira(pt, a3, t, n, u0, u1, h, zl, -0.3, 0.3, 0)
    for u0, u1 in ((0.0, 0.55), (L - 0.55, L)):
        h = tier_h(*(a3 + t * ((u0 + u1) / 2)).xy)
        tira(pt, a3, t, n, u0, u1, h, zl, -0.45, 0.45, 0)
    marco_recto(pt, rv, lz, a3, t, n, ua, ub, zb, zt, zl, prof=0.42, capas=3, paso=0.06)
    # hoja recogida bajo el dintel, con su franja de aviso en el canto
    tira(pu, a3, t, n, ua + 0.1, ub - 0.1, zt - 0.12, zt - 0.02, -0.06, 0.06, 0)
    for f in (-1, 1):
        tira(av, a3, t, n, ua + 0.1, ub - 0.1, zt - 0.12, zt - 0.08, f * 0.06, f * 0.065, 0)


def arcos(sp, rv, lz):
    """Bajo el altillo, de pilar a pilar: dos porticos de paso donde cruza el camino, el paso del pasillo de la isla en
    el centro y el resto pared con puertas de emergencia."""
    pt, pu, av = Malla(), Malla(), Malla()
    tramos = list(zip(PILARES_ARCO, PILARES_ARCO[1:]))
    for i, (a, b) in enumerate(tramos):
        if abs(a[1] - b[1]) < 0.1 and abs(a[1] + 509.6) < 0.1 and {abs(a[0]), abs(b[0])} == {3.6, 6.6}:
            portico_recto(pt, rv, lz, a, b)
        elif abs(a[0] + b[0]) < 0.1 and abs(a[0]) < 4:      # ya sin pasarela: pared con puerta de emergencia
            pared_tramo(pt, rv, lz, pu, av, a, b)
        else:
            pared_tramo(pt, rv, lz, pu, av, a, b, puerta=math.dist(a, b) > 2.8)
    pt.objeto("oscuro_porticos", [MATS["soporte_pavonado"]], 0.03, 1)
    pu.objeto("oscuro_puertas_emergencia", [MATS["oficina_blindaje"]], 0.012, 1)
    av.objeto("oscuro_puertas_aviso", [MATS["aviso"]])


# --- 5b. lineas guia del camino --------------------------------------------------------------------------------
def camino_suave():
    """Rehace el camino marcado de la sala de la isla: la cinta de rejilla y sus dos filos amarillos siguen un trazado
    redondeado (radio 1,1 m) y continuo, con las normales promediadas en cada punto, asi que no se montan ni dejan
    huecos en los giros. Las dos ramas entran por los lados en la calle central, cuyos filos empiezan justo donde
    acaban los de las ramas. Cada trozo va a la altura de su peldano y se corta exactamente en el canto."""
    for nombre in ("puente_camino", "puente_camino_filo"):
        ob = bpy.data.objects.get(nombre)
        if ob:
            bpy.data.objects.remove(ob)
    g, av = Malla(), Malla()
    alto = lambda q: tier_h(q.x, q.y)
    W = 0.6
    bandas = [(-W + 0.1 * i, -W + 0.1 * (i + 1)) for i in range(12)]

    def cinta(P, bandas_ok=None):
        # remuestreo cada 0,05 m con normal promediada
        Q = []
        for p, q in zip(P, P[1:]):
            k = max(1, int((q - p).length / 0.05))
            Q += [p + (q - p) * (i / k) for i in range(k)]
        Q.append(P[-1])
        N = []
        for i in range(len(Q)):
            d = (Q[min(i + 1, len(Q) - 1)] - Q[max(i - 1, 0)]).normalized()
            N.append(Vector((-d.y, d.x)))
        for w0, w1 in bandas:
            filo = w0 < -0.5 + 1e-6 or w1 > 0.5 - 1e-6
            if bandas_ok and not bandas_ok(w0, w1):
                continue
            wc = (w0 + w1) / 2
            for i in range(len(Q) - 1):
                A = [Q[i] + N[i] * w0, Q[i] + N[i] * w1]
                B = [Q[i + 1] + N[i + 1] * w0, Q[i + 1] + N[i + 1] * w1]
                ma, mb = Q[i] + N[i] * wc, Q[i + 1] + N[i + 1] * wc
                ha, hb = alto(ma), alto(mb)
                trozos = [(0.0, 1.0, ha)]
                if ha != hb:                          # corte exacto en el canto del peldano
                    lo_, hi_ = 0.0, 1.0
                    for _ in range(14):
                        mid = (lo_ + hi_) / 2
                        if alto(ma + (mb - ma) * mid) == ha:
                            lo_ = mid
                        else:
                            hi_ = mid
                    trozos = [(0.0, lo_, ha), (lo_, 1.0, hb)]
                for f0, f1, h in trozos:
                    q = ma + (mb - ma) * ((f0 + f1) / 2)
                    if abs(q.x) < G["WALK_HALF"] + 0.15 and q.y > G["STAIR_END"] - 0.2:
                        continue
                    zz = h + (0.016 if filo else 0.012)
                    l0 = [A[j] + (B[j] - A[j]) * f0 for j in (0, 1)]
                    l1 = [A[j] + (B[j] - A[j]) * f1 for j in (0, 1)]
                    cs = [l0[0], l1[0], l1[1], l0[1]]
                    (av if filo else g).cara([(c.x, c.y, zz) for c in cs], None if filo else [(c.x, c.y) for c in cs])

    CAM = G["CAMINO"]
    for sx in (-1, 1):
        P = [Vector((x * sx, y)) for x, y in CAM[:-1]] + [Vector((W * sx, CAM[-1][1]))]
        cinta(redondea(P, 1.1, 10))
    # calle central: de la cinta de las ramas a la puerta de la isla
    y0 = CAM[-1][1] - W
    y1 = G["ISLAND_FRONT"] + 0.6
    yf = CAM[-1][1] + W                               # donde acaban los filos de las ramas
    for x0, x1, ya, yb, filo in ((-W, W, y0 + 0.1, yf, False), (-W + 0.1, W - 0.1, yf, y1, False), (-W, W, y0, y0 + 0.1, True),
                                 (-W, -W + 0.1, yf, y1, True), (W - 0.1, W, yf, y1, True)):
        cs = [Vector((x0, ya)), Vector((x1, ya)), Vector((x1, yb)), Vector((x0, yb))]
        zz = alto(Vector((0, (ya + yb) / 2))) + (0.016 if filo else 0.012)
        (av if filo else g).cara([(c.x, c.y, zz) for c in cs], None if filo else [(c.x, c.y) for c in cs])
    g.objeto("puente_camino", [MATS["rejilla_puente"]], recalc=False)
    av.objeto("puente_camino_filo", [MATS["aviso"]], recalc=False)
    for nombre in ("puente_camino", "puente_camino_filo"):
        ob = bpy.data.objects[nombre]
        for c in list(ob.users_collection):
            c.objects.unlink(ob)
        bpy.data.collections["puente"].objects.link(ob)


# --- 6. goma-espuma en angulo recto en los bordes -----------------------------------------------------------------
def bordes(gm):
    z0 = OF_Z
    for i, (nombre, ya, yb, sx) in enumerate(ETAPAS):
        # cantos de la losa por debajo y de la viga de proa
        perfil_L(gm, (-sx - 0.05, ya - 0.05, z0 - LOSA - 0.25), (sx + 0.05, ya - 0.05, z0 - LOSA - 0.25), (0, -1, 0), (0, 0, -1), 0.08)
        for s in (-1, 1):
            perfil_L(gm, (s * sx, ya, z0 - LOSA), (s * sx, yb, z0 - LOSA), (s, 0, 0), (0, 0, -1), 0.08)
            # esquinas verticales de fuera de cada etapa
            perfil_L(gm, (s * (sx + 0.25), ya - (0.25 if i == 2 else 0.0), z0), (s * (sx + 0.25), ya - (0.25 if i == 2 else 0.0), z0 + ALTO), (s, 0, 0), (0, -1, 0), 0.08)
            # zocalos de dentro: esquinas del suelo con los muros
            perfil_L(gm, (s * sx, ya + 0.05, z0 + 1.0), (s * sx, yb - 0.05, z0 + 1.0), (-s, 0, 0), (0, 0, 1), 0.06)
        if i + 1 < len(ETAPAS):
            yb2 = ETAPAS[i + 1][2]
            for s in (-1, 1):                              # jambas de las puertas de las mamparas
                for sy in (-1, 1):
                    perfil_L(gm, (s * (PUERTA + 0.16), yb2 + sy * 0.2, z0), (s * (PUERTA + 0.16), yb2 + sy * 0.2, z0 + 2.75), (s, 0, 0), (0, sy, 0), 0.06)
                    perfil_L(gm, (s * PUERTA, yb2 + sy * 0.2, z0), (s * PUERTA, yb2 + sy * 0.2, z0 + 2.6), (-s, 0, 0), (0, sy, 0), 0.05)
                perfil_L(gm, (-PUERTA - 0.16, yb2 - 0.2, z0 + 2.8), (PUERTA + 0.16, yb2 - 0.2, z0 + 2.8), (0, 0, 1), (0, -1, 0), 0.06)
                # cantos de arriba del zocalo de la mampara
                xa, xb = sorted((s * (PUERTA + 0.16), s * ETAPAS[i + 1][3]))
                for sy in (-1, 1):
                    perfil_L(gm, (xa, yb2 + sy * 0.12, z0 + 0.9), (xb, yb2 + sy * 0.12, z0 + 0.9), (0, 0, 1), (0, sy, 0), 0.05)
    # frente del capitan: alfeizar y jambas de las dos puertas
    ya3, sx3 = ETAPAS[2][1], ETAPAS[2][3]
    for s in (1,):
        for xp in (-ESC_HW - 0.08, ESC_HW + 0.08):
            for sy in (-1, 1):
                perfil_L(gm, (xp, ya3 - 0.125 + sy * 0.175, z0), (xp, ya3 - 0.125 + sy * 0.175, z0 + ALTO), (1 if xp > 0 else -1, 0, 0), (0, sy, 0), 0.06)
        # escalera de la isla: canto de cada peldano con goma
        x0, x1 = -ESC_HW + 0.11, ESC_HW - 0.11
        n = 15
        rise = (OF_Z - RING_TOP) / n
        run = (ya3 - 0.25 - ESC_Y1) / n
        for k in range(n):
            yb = ya3 - 1.0 - run * k
            z = OF_Z - rise * (k + 1)
            perfil_L(gm, (x0, yb - run - 0.03, z), (x1, yb - run - 0.03, z), (0, -1, 0), (0, 0, 1), 0.035)
    for xa, xb in ((-sx3, -ESC_HW - 0.08), (ESC_HW + 0.08, sx3)):
        perfil_L(gm, (xa, ya3 - 0.25, z0 + 0.7), (xb, ya3 - 0.25, z0 + 0.7), (0, -1, 0), (0, 0, 1), 0.06)
    # escaleras de popa: canto de cada peldano
    nn = 30
    for s in (-1, 1):
        run = (LAT_X1 - LAT_X0) / nn
        for k in range(nn):
            x = s * (LAT_X0 + run * k)
            z = OF_Z - (OF_Z / nn) * k
            perfil_L(gm, (x, LAT_Y0 + 0.05, z), (x, LAT_Y1 - 0.05, z), (-s, 0, 0) if True else None, (0, 0, 1), 0.035)
    # consolas de la oficina: cantos del tablero y esquinas del cuerpo
    for c, t, n, h, largo in CONSOLAS:
        M = Matrix.Translation(c + Vector((0, 0, h))) @ Matrix((t, n, Vector((0, 0, 1)))).transposed().to_4x4()
        D = 0.9
        for s in (-1, 1):
            perfil_L(gm, M @ Vector((s * (largo * 0.5 + 0.005), -D * 0.5, 0.66)), M @ Vector((s * (largo * 0.5 + 0.005), D * 0.5, 0.66)),
                     M.to_3x3() @ Vector((s, 0, 0)), (0, 0, -1), 0.04)
        perfil_L(gm, M @ Vector((-largo * 0.5, D * 0.5 + 0.005, 0.77)), M @ Vector((largo * 0.5, D * 0.5 + 0.005, 0.77)),
                 M.to_3x3() @ Vector((0, 1, 0)), (0, 0, 1), 0.045)
    # la isla: cantos de arriba de la corona de los artilleros y del hexagono de la silla
    for r, z in ((G["RING_R"], RING_TOP), (G["CAP_R"], CAP_TOP)):
        poly = G["hex_poly"](PLATFORM_Z, r)
        for k in range(6):
            p, q = Vector((*poly[k], z)), Vector((*poly[(k + 1) % 6], z))
            mid = (p + q) / 2
            fuera = Vector((mid.x, mid.y - PLATFORM_Z, 0)).normalized()
            perfil_L(gm, p, q, fuera, (0, 0, 1), 0.07)
            perfil_L(gm, p, Vector((p.x, p.y, z - (0.6 if r == G["RING_R"] else 0.35))), Vector((p.x, p.y - PLATFORM_Z, 0)).normalized(),
                     Vector((p.y - PLATFORM_Z, -p.x, 0)).normalized(), 0.05)


def torre_secciones(rv):
    """Lineas de division de secciones en las seis caras de la torre de la isla: juntas verticales cada ~1,1 m y una
    horizontal a 1 m, como paneles atornillados, y juntas verticales en el faldon. Libra la puerta y la escalera."""
    R0, R1 = G["RING_R"] - 0.3, G["RING_R"]
    poly0, poly1 = G["hex_poly"](PLATFORM_Z, R0), G["hex_poly"](PLATFORM_Z, R1)
    for k in range(6):
        a, b = Vector((*poly0[k], 0)), Vector((*poly0[(k + 1) % 6], 0))
        t = (b - a).normalized()
        mid = (a + b) / 2
        fuera = Vector((mid.x, mid.y - PLATFORM_Z, 0)).normalized()
        L = (b - a).length
        def libre(p):
            return not (abs(p.x) < 1.6 and abs(p.y - PLATFORM_Z) > R0 * 0.8)
        m = max(2, round(L / 1.1))
        for j in range(1, m):
            p = a + t * (L * j / m) + fuera * 0.004
            if libre(p):
                q0, q1 = p - t * 0.012, p + t * 0.012
                rv.solido([q0 + Vector((0, 0, 0.05)), q1 + Vector((0, 0, 0.05)), q1 + Vector((0, 0, 1.95)), q0 + Vector((0, 0, 1.95))],
                          [c + fuera * 0.012 for c in (q0 + Vector((0, 0, 0.05)), q1 + Vector((0, 0, 0.05)), q1 + Vector((0, 0, 1.95)), q0 + Vector((0, 0, 1.95)))], 0)
            for dz in (0.25, 1.75):                    # tornillos a cada lado de la junta
                for dt in (-0.06, 0.06):
                    c = p + t * dt + Vector((0, 0, dz))
                    if libre(c):
                        rv.cilindro(c, c + fuera * 0.015, 0.014, 6)
        for z in (1.0,):
            for j in range(m):
                u0, u1 = L * j / m + 0.03, L * (j + 1) / m - 0.03
                p0, p1 = a + t * u0 + fuera * 0.004, a + t * u1 + fuera * 0.004
                if libre(p0) and libre(p1):
                    rv.solido([p0 + Vector((0, 0, z - 0.012)), p1 + Vector((0, 0, z - 0.012)), p1 + Vector((0, 0, z + 0.012)), p0 + Vector((0, 0, z + 0.012))],
                              [c + fuera * 0.012 for c in (p0 + Vector((0, 0, z - 0.012)), p1 + Vector((0, 0, z - 0.012)), p1 + Vector((0, 0, z + 0.012)), p0 + Vector((0, 0, z + 0.012)))], 0)
        # faldon (de 2,7 a RING_TOP, ya en el radio de fuera)
        a1, b1 = Vector((*poly1[k], 0)), Vector((*poly1[(k + 1) % 6], 0))
        L1 = (b1 - a1).length
        t1 = (b1 - a1).normalized()
        m1 = max(2, round(L1 / 1.1))
        for j in range(1, m1):
            p = a1 + t1 * (L1 * j / m1) + fuera * 0.004
            q0, q1 = p - t1 * 0.012, p + t1 * 0.012
            pts = [q0 + Vector((0, 0, 2.72)), q1 + Vector((0, 0, 2.72)), q1 + Vector((0, 0, RING_TOP - 0.03)), q0 + Vector((0, 0, RING_TOP - 0.03))]
            rv.solido(pts, [c + fuera * 0.012 for c in pts], 0)


def panelar(rv, tr, o, u, n, U, z0, z1, paso=1.2, molduras=True, media=True):
    """Lineas de piezas en una franja de fachada: o es la esquina de abajo, u el eje horizontal (unitario), n la normal
    hacia fuera, U el largo. Juntas verticales cada ~paso, una horizontal a media altura si cabe, tornillos junto a las
    juntas y, arriba y abajo, molduras salientes con bisel (en tr, que lleva el bisel grueso)."""
    o, u, n = Vector(o), Vector(u).normalized(), Vector(n).normalized()
    up = Vector((0, 0, 1))
    def placa(m, ua, ub, za, zb, d0, d1):
        pts = [o + u * ua + up * za, o + u * ub + up * za, o + u * ub + up * zb, o + u * ua + up * zb]
        m.solido([p + n * d0 for p in pts], [p + n * d1 for p in pts], 0)
    h = z1 - z0
    k = max(1, round(U / paso))
    for j in range(1, k):
        uj = U * j / k
        placa(rv, uj - 0.012, uj + 0.012, z0 + 0.03, z1 - 0.03, 0.0, 0.01)
        for zz in (z0 + min(0.12, h * 0.25), z1 - min(0.12, h * 0.25)):
            for du in (-0.05, 0.05):
                c = o + u * (uj + du) + up * zz
                rv.cilindro(c, c + n * 0.016, 0.013, 6)
    if media and h > 0.6:
        for j in range(k):
            placa(rv, U * j / k + 0.03, U * (j + 1) / k - 0.03, z0 + h / 2 - 0.01, z0 + h / 2 + 0.01, 0.0, 0.01)
    if molduras and h > 0.25:
        placa(tr, 0.0, U, z1 - 0.07, z1, 0.0, 0.035)
        placa(tr, 0.0, U, z0, z0 + 0.06, 0.0, 0.03)


def rejilla_vent(gr, tr, o, u, n, uc, zc, w=0.7, h=0.32):
    """Rejilla de ventilacion: hueco de fondo negro hundido en la fachada, marco biselado y lamas inclinadas."""
    o, u, n = Vector(o), Vector(u).normalized(), Vector(n).normalized()
    up = Vector((0, 0, 1))
    c = o + u * uc + up * zc
    def caja(m, du0, du1, dz0, dz1, d0, d1):
        pts = [c + u * du0 + up * dz0, c + u * du1 + up * dz0, c + u * du1 + up * dz1, c + u * du0 + up * dz1]
        m.solido([p + n * d0 for p in pts], [p + n * d1 for p in pts], 0)
    caja(gr, -w / 2, w / 2, -h / 2, h / 2, 0.0, 0.012)                       # fondo oscuro
    for du0, du1, dz0, dz1 in ((-w / 2 - 0.05, w / 2 + 0.05, h / 2, h / 2 + 0.05), (-w / 2 - 0.05, w / 2 + 0.05, -h / 2 - 0.05, -h / 2),
                               (-w / 2 - 0.05, -w / 2, -h / 2, h / 2), (w / 2, w / 2 + 0.05, -h / 2, h / 2)):
        caja(tr, du0, du1, dz0, dz1, 0.0, 0.045)                               # marco
    k = max(3, int(h / 0.055))
    for j in range(k):
        z = -h / 2 + h * (j + 0.5) / k
        pa = [c + u * (-w / 2) + up * (z - 0.012) + n * 0.015, c + u * (w / 2) + up * (z - 0.012) + n * 0.015,
              c + u * (w / 2) + up * (z + 0.012) + n * 0.035, c + u * (-w / 2) + up * (z + 0.012) + n * 0.035]
        tr.solido(pa, [p + up * 0.008 for p in pa], 0)                         # lama inclinada


def fachada_oficina(rv, tr):
    """Fachadas de la oficina vistas desde el puente: zocalo, dintel y canto del techo de cada etapa, el canto de la losa
    y su viga, con lineas de piezas, tornillos y molduras biseladas."""
    z0 = OF_Z
    for i, (nombre, ya, yb, sx) in enumerate(ETAPAS):
        for s in (-1, 1):
            x = s * (sx + 0.25)
            o_y, uv = (yb, Vector((0, -1, 0))) if s > 0 else (ya, Vector((0, 1, 0)))
            tramos = [(ya, yb)]
            if nombre == "terminales":
                tramos = [(ya, YR - 1.8)]                 # la puerta del rellano
            for t0, t1 in tramos:
                oo = Vector((x, t1 if s > 0 else t0, 0))
                panelar(rv, tr, oo + Vector((0, 0, 0)), uv, (s, 0, 0), t1 - t0, z0, z0 + 1.0)
                L_ = t1 - t0
                kk = max(1, round(L_ / 1.2))
                for j in range(kk):
                    if j % 2 == 0:
                        rejilla_vent(GR, tr, oo + Vector((s * 0.002, 0, 0)), uv, (s, 0, 0), L_ * (j + 0.5) / kk, z0 + 0.3, min(0.7, L_ / kk - 0.3))
                panelar(rv, tr, oo, uv, (s, 0, 0), t1 - t0, z0 + 2.9, z0 + ALTO, media=False)
            # canto del techo y de la losa por los lados
            oo = Vector((s * sx, yb if s > 0 else ya, 0))
            panelar(rv, tr, oo, uv, (s, 0, 0), yb - ya, z0 + ALTO, z0 + ALTO + 0.3, paso=1.5, media=False)
            panelar(rv, tr, oo, uv, (s, 0, 0), yb - ya, z0 - LOSA, z0, paso=1.5, media=False)
        # frente: canto del techo, losa y viga de proa, a todo el ancho
        o = Vector((-sx, ya, 0))
        panelar(rv, tr, o, (1, 0, 0), (0, -1, 0), 2 * sx, z0 + ALTO, z0 + ALTO + 0.3, paso=1.5, media=False)
        panelar(rv, tr, o + Vector((0, -0.05, 0)), (1, 0, 0), (0, -1, 0), 2 * sx, z0 - LOSA - 0.25, z0 - LOSA, paso=1.5, media=False)
        panelar(rv, tr, o, (1, 0, 0), (0, -1, 0), 2 * sx, z0 - LOSA, z0, paso=1.5, media=False, molduras=False)
        # tramos de frente que sobresalen de la etapa siguiente
        if i + 1 < len(ETAPAS):
            sx2 = ETAPAS[i + 1][3]
            for s in (-1, 1):
                xa, xb = sorted((s * sx2, s * sx))
                o = Vector((xa, ya - 0.25, 0))
                panelar(rv, tr, o, (1, 0, 0), (0, -1, 0), xb - xa, z0, z0 + 1.0)
                rejilla_vent(GR, tr, o + Vector((0, -0.002, 0)), (1, 0, 0), (0, -1, 0), (xb - xa) / 2, z0 + 0.3, min(1.0, xb - xa - 0.5))
                panelar(rv, tr, o, (1, 0, 0), (0, -1, 0), xb - xa, z0 + 2.9, z0 + ALTO, media=False)
    # frente del capitan: zocalo bajo el cristal y dintel, entre las puertas
    ya3, sx3 = ETAPAS[2][1], ETAPAS[2][3]
    for xa, xb in ((-sx3, -ESC_HW - 0.08), (ESC_HW + 0.08, sx3)):
        o = Vector((xa, ya3 - 0.25, 0))
        panelar(rv, tr, o, (1, 0, 0), (0, -1, 0), xb - xa, z0, z0 + 0.7, media=False)
        if xb - xa > 1.2:
            rejilla_vent(GR, tr, o + Vector((0, -0.002, 0)), (1, 0, 0), (0, -1, 0), (xb - xa) / 2, z0 + 0.32, min(1.2, xb - xa - 0.6), 0.28)
        panelar(rv, tr, o, (1, 0, 0), (0, -1, 0), xb - xa, z0 + 3.1, z0 + ALTO, media=False)


def ventanales(gl, mt):
    """Cristal de los ventanales de los costados (los marcos los pone construir_puente.py), y barandilla en el lado de
    popa de la corona de los artilleros, que antes abria a la pasarela."""
    for s in (-1, 1):
        for b0, b1 in G["SIDE_BAYS"]:
            sill = G["SIDE_SILL"]
            if s > 0 and b1 > G["LOCK_DOOR0"] and b0 < G["LOCK_DOOR1"]:
                sill = max(sill, G["DOOR_H"] + 0.8)
            head = min(G["roof"](s * G["HALF"], b0), G["roof"](s * G["HALF"], b1)) - 0.5
            x0, x1 = sorted((s * (G["HALF"] + 0.12), s * (G["HALF"] + 0.16)))
            gl.caja((x0, b0, sill), (x1, b1, head), 0)
    # la cuna de proa abierta: cristal del alfeizar a la linea por la que llega el cristal curvo, con montantes y
    # alfeizar, para que la vista siga sin cortes del cristal de proa a los ventanales
    HALF, TOP, W = G["HALF"], G["TOP"], G["WALL"]
    yf, yt = G["glass_y"](HALF, 0.0), G["glass_y"](HALF, TOP)
    sill = G["SIDE_SILL"]
    zt = lambda y: (y - yf) / (yt - yf) * TOP + W
    y_ini = yf + (sill - W) / TOP * (yt - yf)          # donde la cuna pasa del alfeizar
    for s in (-1, 1):
        x0, x1 = sorted((s * (HALF + 0.12), s * (HALF + 0.16)))
        k = 12
        for i in range(k):
            ya_, yb_ = y_ini + (yt - y_ini) * i / k, y_ini + (yt - y_ini) * (i + 1) / k
            pts = [(ya_, sill), (yb_, sill), (yb_, zt(yb_) - 0.05), (ya_, max(sill + 0.01, zt(ya_) - 0.05))]
            gl.solido([(x0, y, z) for y, z in pts], [(x1, y, z) for y, z in pts], 0)
        # alfeizar con su luz en la cuna
        xa, xb = sorted((s * HALF, s * (HALF - 0.45)))
        mt.caja((xa, y_ini, sill - 0.12), (xb, yt, sill), 1)
        # reticula como la del ventanal de la nave por fuera: montantes cada ~4,2 m de la cuna a popa y un travesano a
        # 7,4 m (el alfeizar, a 3,4 m, hace del otro), con la misma seccion achaflanada que el marco
        y_fin = G["SIDE_BAYS"][-1][1]
        b0 = G["SIDE_BAYS"][0][0]
        xw = s * (HALF - 0.05)
        m = max(1, round((y_fin - y_ini) / 4.2))
        for j in range(1, m):
            y = y_ini + (y_fin - y_ini) * j / m
            if abs(y - b0) < 0.6:
                continue                                   # ahi ya esta el canto del marco del ventanal
            top = zt(y) - 0.05 if y < b0 else min(G["roof"](s * HALF, b0), G["roof"](s * HALF, y_fin)) - 0.5
            bajo = sill
            if s > 0 and G["LOCK_DOOR0"] - 0.3 < y < G["LOCK_DOOR1"] + 0.3:
                bajo = max(sill, G["DOOR_H"] + 0.8)
            mt.barrido([(xw, y, bajo), (xw, y, top)], G["chaflan"](0.22, 0.24, 0.05), up=(-s, 0, 0))
        zr = 7.4
        y_c = yf + (zr - W) / TOP * (yt - yf)              # donde el travesano corta el cristal curvo
        mt.barrido([(xw, y_c + 0.1, zr), (xw, y_fin, zr)], G["chaflan"](0.22, 0.24, 0.05), up=(-s, 0, 0))
    ring = G["hex_poly"](PLATFORM_Z, G["RING_R"])
    a = (ring[1][0] * 0.96, PLATFORM_Z + (ring[1][1] - PLATFORM_Z) * 0.96, RING_TOP)
    b = (ring[2][0] * 0.96, PLATFORM_Z + (ring[2][1] - PLATFORM_Z) * 0.96, RING_TOP)
    barandilla(mt, [a, b])
    solido((b[0], a[1] - 0.05, RING_TOP), (a[0], a[1] + 0.05, RING_TOP + 1.05))


def alas(su, mt, lz):
    """Las alas laterales (tier_h las levanta a WING_H): pasarelas sobre el foso desde la grada 4, barandillas en los
    bordes, una escalera a la zona de popa y una fila de consolas mirando al centro, con sus sillas."""
    CY, D0, GAP, YW, H = G["CY"], G["WING_D0"], G["WING_GAP"], G["WING_Y"], G["WING_H"]
    th = G["tier_h"]
    con, sil = Consolas(), Sillas()

    def cara(d, y, s):                                   # punto de la cara diagonal a distancia hexagonal d
        return Vector((s * (d - 0.5 * (y - CY)) / 0.8660254, y, 0))

    for s in (-1, 1):
        nrm = Vector((s * 0.8660254, 0.5, 0))           # hacia fuera, perpendicular a la cara
        tg = Vector((-nrm.y, nrm.x, 0)) * s               # a lo largo de la cara
        # pasarelas: de la grada 4 (d < 29) al ala, con chapa de rejilla, faldones, luz y barandillas
        pasos = []
        for y in (-517.0, -512.0):
            c = cara(D0 - GAP * 0.5, y, s)
            if th(*(c - nrm * (GAP * 0.5 + 0.6))[:2]) != H or th(*(c + nrm * (GAP * 0.5 + 0.6))[:2]) != H:
                continue
            pasos.append(c)
            a0, a1 = c - nrm * (GAP * 0.5 + 0.35), c + nrm * (GAP * 0.5 + 0.35)
            w = tg * 0.85
            top = [a0 - w, a1 - w, a1 + w, a0 + w]
            su.solido([(p.x, p.y, H - 0.12) for p in top], [(p.x, p.y, H) for p in top], 0)
            for e in (-1, 1):
                q0, q1 = a0 + tg * 0.85 * e, a1 + tg * 0.85 * e
                mt.solido([(p.x, p.y, z) for p, z in ((q0, H - 0.45), (q1, H - 0.45), (q1, H - 0.1), (q0, H - 0.1))],
                          [(p.x + tg.x * 0.06 * e, p.y + tg.y * 0.06 * e, z) for p, z in ((q0, H - 0.45), (q1, H - 0.45), (q1, H - 0.1), (q0, H - 0.1))], 0)
                barandilla(mt, [(q0.x - tg.x * 0.06 * e, q0.y - tg.y * 0.06 * e, H), (q1.x - tg.x * 0.06 * e, q1.y - tg.y * 0.06 * e, H)], paso=1.0)
                ql0, ql1 = a0 + tg * 0.75 * e, a1 + tg * 0.75 * e
                lz.solido([(ql0.x, ql0.y, H + 0.002), (ql1.x, ql1.y, H + 0.002), (ql1.x, ql1.y, H + 0.008), (ql0.x, ql0.y, H + 0.008)],
                          [(ql0.x - tg.x * 0.04 * e, ql0.y - tg.y * 0.04 * e, H + 0.002), (ql1.x - tg.x * 0.04 * e, ql1.y - tg.y * 0.04 * e, H + 0.002),
                           (ql1.x - tg.x * 0.04 * e, ql1.y - tg.y * 0.04 * e, H + 0.008), (ql0.x - tg.x * 0.04 * e, ql0.y - tg.y * 0.04 * e, H + 0.008)], 1)
            # mas luz: tira bajo el canto de la chapa (alumbra el foso), pasamanos con luz y balizas en las cuatro esquinas
            for e in (-1, 1):
                q0, q1 = a0 + tg * 0.8 * e, a1 + tg * 0.8 * e
                for z0_, z1_ in ((H - 0.2, H - 0.13), (H + 0.98, H + 1.0)):
                    lz.solido([(q0.x, q0.y, z0_), (q1.x, q1.y, z0_), (q1.x, q1.y, z1_), (q0.x, q0.y, z1_)],
                              [(q0.x + tg.x * 0.05 * e, q0.y + tg.y * 0.05 * e, z0_), (q1.x + tg.x * 0.05 * e, q1.y + tg.y * 0.05 * e, z0_),
                               (q1.x + tg.x * 0.05 * e, q1.y + tg.y * 0.05 * e, z1_), (q0.x + tg.x * 0.05 * e, q0.y + tg.y * 0.05 * e, z1_)], 1)
                for q in (q0, q1):
                    lz.caja((q.x - 0.06, q.y - 0.06, H), (q.x + 0.06, q.y + 0.06, H + 0.35), 0)
                    lz.caja((q.x - 0.05, q.y - 0.05, H + 0.35), (q.x + 0.05, q.y + 0.05, H + 0.5), 1)
            # tiras luminosas a lo largo de la chapa, en el centro
            for f in (-0.3, 0.3):
                p0, p1 = a0 + tg * f, a1 + tg * f
                lz.solido([(p0.x, p0.y, H + 0.002), (p1.x, p1.y, H + 0.002), (p1.x, p1.y, H + 0.008), (p0.x, p0.y, H + 0.008)],
                          [(p0.x + tg.x * 0.05, p0.y + tg.y * 0.05, H + 0.002), (p1.x + tg.x * 0.05, p1.y + tg.y * 0.05, H + 0.002),
                           (p1.x + tg.x * 0.05, p1.y + tg.y * 0.05, H + 0.008), (p0.x + tg.x * 0.05, p0.y + tg.y * 0.05, H + 0.008)], 1)
            print("pasarela del ala en", round(c.x, 2), round(c.y, 2))
            bx = [c + nrm * (GAP * 0.5 + 0.35) * i + tg * 0.85 * j for i in (-1, 1) for j in (-1, 1)]
            solido((min(p.x for p in bx), min(p.y for p in bx), H - 0.12), (max(p.x for p in bx), max(p.y for p in bx), H))
        # barandillas a los dos lados del foso, abiertas en las pasarelas
        for d in (D0 - GAP - 0.08, D0 + 0.08):
            ys = [y for y in [-524.0 + 0.5 * i for i in range(32)] if y < YW - 0.2]
            tramo = []
            for y in ys + [None]:
                ok = y is not None and th(*cara(d - 0.3 if d > D0 - GAP else d + 0.3, y, s)[:2]) == H \
                    and th(*cara(d + (0.3 if d > D0 - 0.5 else -0.3), y, s)[:2]) in (H, 0.0) \
                    and all(abs(y - p.y) > 1.1 for p in pasos)
                if ok:
                    tramo.append(cara(d, y, s))
                elif len(tramo) > 1:
                    barandilla(mt, [(p.x, p.y, H) for p in tramo], paso=1.4)
                    tramo = []
                else:
                    tramo = []
        # borde de popa del ala: barandilla y escalera de 16 peldanos a la zona de popa
        xs = [x for x in [s * (20.0 + 0.5 * i) for i in range(40)] if th(x, YW - 0.3) == H]
        if xs:
            x_esc = s * 33.0 if any(abs(abs(x) - 33.0) < 0.3 for x in xs) else xs[len(xs) // 2]
            tr = [x for x in xs if abs(x - x_esc) > 1.05]
            for grupo in ([x for x in tr if abs(x) < abs(x_esc)], [x for x in tr if abs(x) > abs(x_esc)]):
                if len(grupo) > 1:
                    barandilla(mt, [(x, YW - 0.08, H) for x in sorted(grupo)], paso=1.4)
            n = 16
            rise, run = H / n, 0.28
            for k in range(n):
                y0 = YW + run * k
                z = H - rise * (k + 1)
                su.caja((x_esc - 0.8, y0, z - 0.06), (x_esc + 0.8, y0 + run + 0.02, z), 0)
                lz.caja((x_esc - 0.7, y0 + 0.005, z - 0.012), (x_esc + 0.7, y0 + 0.012, z - 0.004), 1)
                solido((x_esc - 0.8, y0, 0.0), (x_esc + 0.8, y0 + run, z))
            yf = YW + run * n
            for xz in (x_esc - 0.86, x_esc + 0.8):
                zanca(mt, Vector((xz, YW, H)), Vector((xz, yf, 0.0)), Vector((0.06, 0, 0)), 0)
                pasamanos_escalera(mt, xz + 0.03, YW, H, yf, 0.0, alto=0.95, postes=5)
        # consolas: una fila a lo largo de la cara, con el puesto hacia fuera (se mira al centro y a proa)
        dm = D0 + 1.9
        for k in range(14):
            y = -524.0 + k * 1.2
            c = cara(dm, y, s)
            t3 = Vector((tg.x, tg.y, 0)).normalized()
            pts = [c + t3 * e + nrm * f for e in (-1.35, 0.0, 1.35) for f in (-0.5, 0.5)] + [c + nrm * 1.3, c + nrm * 1.7]
            if any(th(p.x, p.y) != H for p in pts) or any(p.y < G["glass_y"](p.x, H + 1.6) + 0.5 for p in pts):
                continue
            if any((Vector((p.x, p.y)) - Vector(q)).length < 2.4 for p in pts for q in G["PASARELAS"]):
                continue                                   # la llegada de las pasarelas queda libre
            if any(abs(c.y - q[1]) < 3.0 and abs(c.x - q[0]) < 3.0 for q in getattr(alas, "usados", [])):
                continue
            alas.usados = getattr(alas, "usados", []) + [(c.x, c.y)]
            con.consola((c.x, c.y, 0), t3, nrm, H)
            solido((c.x - 0.9, c.y - 0.9, H), (c.x + 0.9, c.y + 0.9, H + 1.0))
            ch = c + nrm * 1.15
            f = -nrm
            sil.silla((ch.x, ch.y, H), math.atan2(f.x, -f.y))
            G["SEATS"].append((ch.x, ch.y, H, math.atan2(f.x, f.y), 0))
    con.objetos("oscuro_alas_consolas")
    sil.objetos("oscuro_alas_sillas")


def detalles():
    ESP = nuevo_mat("goma_espuma", (0.035, 0.036, 0.04), 0.92)
    ESP_A = nuevo_mat("goma_espuma_ambar", (0.16, 0.07, 0.02), 0.9)        # algun cojin de otro tono
    ESP2 = nuevo_mat("goma_espuma_hex", (0.045, 0.05, 0.058), 0.95)
    SOP = nuevo_mat("soporte_pavonado", (0.04, 0.042, 0.046), 0.35, 0.9)
    desgaste(SOP, (0.04, 0.042, 0.046))
    CABLE = nuevo_mat("cable", (0.012, 0.012, 0.014), 0.6)
    es, rj, gm, gh, sp, cb, mt, lz, rv = (Malla() for _ in range(9))
    suelos(es, rj)
    paredes_hex(gh)
    soportes(mt, sp, cb, lz)
    luces(sp, lz)
    arcos(sp, rv, lz)
    bordes(gm)
    gv, bv = Malla(), Malla()
    ventanales(gv, bv)
    gv.objeto("oscuro_ventanales_cristal", [MATS["oficina_cristal"]])
    bv.objeto("oscuro_corona_barandilla", [MATS["metal"], MATS["rejilla"]])
    su, ma, la = Malla(), Malla(), Malla()
    alas(su, ma, la)
    su.objeto("oscuro_alas_pasarelas", [G["SUELO_T"]], 0.02, 2, uv=4.0)
    ma.objeto("oscuro_alas_barandillas", [MATS["metal"], MATS["rejilla"]], 0.01)
    la.objeto("oscuro_alas_luz", [MATS["metal"], G["LUZ_AZUL"]])
    torre_secciones(rv)
    tr = Malla()
    global GR
    GR = Malla()
    fachada_oficina(rv, tr)
    tr.objeto("oscuro_molduras_oficina", [MATS["oficina_blindaje"]], 0.012, 3)
    GR.objeto("oscuro_rejillas_fondo", [MATS["negro"]])
    camino_suave()
    es.objeto("oscuro_suelos_relieve", [MATS["oficina_blindaje"], MATS["chapa"]], uv=1.0)
    rj.objeto("oscuro_rejilla_popa", [MATS["rejilla"]])
    gh.objeto("oscuro_espuma_hex", [ESP2, ESP_A], recalc=False)
    gm.objeto("oscuro_espuma_bordes", [ESP], recalc=False)
    sp.objeto("oscuro_soportes_arcos", [SOP], 0.006, 1)
    cb.objeto("oscuro_cables", [CABLE], smooth=True)
    for p in bpy.data.objects["oscuro_cables"].data.polygons:
        p.use_smooth = True
    mt.objeto("oscuro_pernos", [MATS["metal"]])
    lz.objeto("oscuro_luces", [MATS["oficina_luz_ambar"], MATS["oficina_luz_roja"]])
    rv.objeto("oscuro_remaches", [MATS["perno"]])
