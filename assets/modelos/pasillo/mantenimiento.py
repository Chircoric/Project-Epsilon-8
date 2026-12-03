# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Micromodulo `micro_mantenimiento`: puerta de zona de mantenimiento que no se abre. Va, como micro_puerta, entre
dos modulos de pasillo (1 m de largo), con una instancia de muestra `puerta_mantenimiento` en x = 246.

Reutiliza el marco, el casco, la cuaderna, el riel, los neones y el piloto de micro_puerta (copias enlazadas, sin las
palancas, el lector de manos, los rotulos del bolsillo ni el cristal). En las dos caras:
- la hoja con la ventana tapiada por una chapa remachada;
- franja de aviso amarilla y negra abajo y senal de prohibido el paso;
- dos barras de cierre atravesadas de jamba a jamba sobre soportes, con candado en la de arriba;
- teclado con piloto rojo en la jamba. El piloto de estado queda en rojo (`estado` = 2).
La hoja lleva `bloqueada` = 1: el juego no debe abrirla.
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

SOLO_HOSPITAL = True
_H = bpy.path.abspath("//hospital.py")
exec(compile(open(_H, encoding="utf-8").read(), _H, "exec"))

FUERA = ("hojas", "cristal", "palanca", "bolsillo", "lector", "junta_centro")
Y_DEL, Y_DET = 0.48, 0.72          # caras de la hoja
Y_JAMBA = (0.45, 0.75)             # caras de las jambas


def recorta_x(poly, xa, xb):
    for lim, lado in ((xa, 1), (xb, -1)):
        out = []
        for i in range(len(poly)):
            p, q = poly[i], poly[(i + 1) % len(poly)]
            dp, dq = (p[0] - lim) * lado, (q[0] - lim) * lado
            if dp >= 0:
                out.append(p)
            if dp * dq < 0:
                t = dp / (dp - dq)
                out.append((p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t))
        poly = out
        if not poly:
            break
    return poly


def cara(y, sg, b):
    """Detalle de una cara de la hoja en el plano y, que mira hacia sg*y. b: dict de mallas."""
    f = lambda x, z, t: (x, y + sg * t, z)
    # ventana tapiada: chapa remachada sobre el hueco del cristal
    prisma(b["chapa"], rect_redondo(-0.9, 0.9, 1.6, 2.46, 0.06), f, 0.0, 0.012)
    for x in [-0.84 + 0.168 * k for k in range(11)]:
        for z in (1.65, 2.41):
            tubo(b["remache"], (x, y + sg * 0.012, z), (x, y + sg * 0.02, z), 0.011, 10)
    for z in [1.65 + 0.152 * k for k in range(1, 5)]:
        for x in (-0.86, 0.86):
            tubo(b["remache"], (x, y + sg * 0.012, z), (x, y + sg * 0.02, z), 0.011, 10)
    # franja de aviso: fondo negro y rayas amarillas a 45 grados recortadas al ancho
    xa, xb = -0.98, 0.98
    prisma(b["negro"], rect_redondo(xa, xb, 0.15, 0.55, 0.02), f, 0.0, 0.006)
    w = 0.1
    x = xa - 0.4
    while x < xb:
        poly = recorta_x([(x, 0.15), (x + w, 0.15), (x + w + 0.4, 0.55), (x + 0.4, 0.55)], xa, xb)
        if len(poly) >= 3:
            prisma(b["amarillo"], poly, f, 0.006, 0.008)
        x += 2 * w
    # senal de prohibido el paso: disco blanco, aro rojo y barra
    c = Vector((0.0, 1.2))
    circ = lambda r: [(c.x + r * math.cos(2 * math.pi * k / 40), c.y + r * math.sin(2 * math.pi * k / 40)) for k in range(40)]
    prisma(b["blanco"], circ(0.17), f, 0.0, 0.006)
    bmesh.ops.create_circle(b["rojo"], segments=1, radius=0.0)
    for k in range(40):
        a0, a1 = 2 * math.pi * k / 40, 2 * math.pi * (k + 1) / 40
        q = [(c.x + r * math.cos(a), c.y + r * math.sin(a)) for (r, a) in ((0.12, a0), (0.16, a0), (0.16, a1), (0.12, a1))]
        prisma(b["rojo"], q if sg > 0 else list(reversed(q)), f, 0.006, 0.008)
    d = Vector((math.cos(math.radians(-45)), math.sin(math.radians(-45))))
    n = Vector((-d.y, d.x))
    barra_ = [c - d * 0.125 - n * 0.02, c + d * 0.125 - n * 0.02, c + d * 0.125 + n * 0.02, c - d * 0.125 + n * 0.02]
    prisma(b["rojo"], [tuple(p) for p in barra_], f, 0.006, 0.008)
    # barras de cierre de jamba a jamba, soportes atornillados a las jambas y al centro de la hoja, candado
    yj = Y_JAMBA[0] if sg < 0 else Y_JAMBA[1]
    yb = yj + sg * 0.045
    for z in (0.78, 1.62):
        tubo(b["barra"], (-1.3, yb, z), (1.3, yb, z), 0.026, 20)
        for xs in (-1.22, 1.22):
            caja(b["soporte"], (xs - 0.06, min(yj, yj + sg * 0.075), z - 0.065), (xs + 0.06, max(yj, yj + sg * 0.075), z + 0.065))
            for dz in (-0.04, 0.04):
                tubo(b["remache"], (xs, yj + sg * 0.075, z + dz), (xs, yj + sg * 0.083, z + dz), 0.012, 8)
        caja(b["soporte"], (-0.07, min(y, yb + sg * 0.03), z - 0.05), (0.07, max(y, yb + sg * 0.03), z + 0.05))
    zc = 1.62
    caja(b["candado"], (0.12, yb + sg * 0.03 - 0.02, zc - 0.17), (0.24, yb + sg * 0.03 + 0.02, zc - 0.07))
    tubo(b["barra"], (0.14, yb + sg * 0.03, zc - 0.07), (0.14, yb + sg * 0.03, zc + 0.03), 0.008, 8)
    tubo(b["barra"], (0.22, yb + sg * 0.03, zc - 0.07), (0.22, yb + sg * 0.03, zc + 0.03), 0.008, 8)
    tubo(b["barra"], (0.14, yb + sg * 0.03, zc + 0.03), (0.22, yb + sg * 0.03, zc + 0.03), 0.008, 8)
    # teclado en la jamba (a la derecha de quien mira la cara)
    xk = 1.36 * (-sg) * -1 if sg < 0 else -1.36
    xk = 1.36 if sg < 0 else -1.36
    caja(b["teclado"], (xk - 0.08, min(yj, yj + sg * 0.03), 1.0), (xk + 0.08, max(yj, yj + sg * 0.03), 1.36))
    for i in range(3):
        for j in range(4):
            tubo(b["tecla"], (xk - 0.045 + 0.045 * i, yj + sg * 0.03, 1.06 + 0.055 * j), (xk - 0.045 + 0.045 * i, yj + sg * 0.036, 1.06 + 0.055 * j), 0.016, 10)
    tubo(b["led"], (xk, yj + sg * 0.03, 1.31), (xk, yj + sg * 0.035, 1.31), 0.01, 12)


def main_mantenimiento():
    global COL, ORIGEN, PREFIJO
    src = bpy.data.collections["micro_puerta"]
    modulo("micro_mantenimiento", "mant_", 0.0)
    for o in list(src.objects):
        if o.name.startswith("choque_") and "hojas" not in o.name:
            c = o.copy()
            c.name = o.name.replace("choque_micro_", "choque_mant_")
            COL.objects.link(c)
            continue
        if any(k in o.name for k in FUERA) or o.name.startswith("choque_") or o.parent:
            continue
        c = o.copy()
        c.name = o.name.replace("micro_", "mant_", 1)
        COL.objects.link(c)
    # la hoja: misma malla que la de micro_puerta, quieta y bloqueada
    h = bpy.data.objects["micro_hojas"].copy()
    h.name = "mant_hoja"
    COL.objects.link(h)
    h["bloqueada"] = 1
    h.id_properties_ui("bloqueada").update(description="1 = la puerta no se abre (zona de mantenimiento)")
    for k in ("desliza", "anima"):
        if k in h.keys():
            del h[k]
    M = mats_maquina()
    b = {k: bmesh.new() for k in ("chapa", "remache", "negro", "amarillo", "blanco", "rojo", "barra", "soporte", "candado", "teclado", "tecla", "led")}
    for y, sg in ((Y_DEL, -1), (Y_DET, 1)):
        cara(y, sg, b)
    ACERO = mat("acero_pavonado", (0.22, 0.23, 0.25), 0.4, metal=1.0)
    ROJO = mat("rojo_senal", (0.75, 0.05, 0.04), 0.4)
    pieza("ventana_tapiada", b["chapa"], ACERO, bisel=0.004, seg=1)
    pieza("remaches", b["remache"], MT["metal"])
    pieza("aviso_negro", b["negro"], M["junta"], suave=False)
    pieza("aviso_amarillo", b["amarillo"], M["aviso"], suave=False)
    pieza("senal_blanco", b["blanco"], M["blanco"], suave=False)
    pieza("senal_rojo", b["rojo"], ROJO, suave=False)
    pieza("barras_cierre", b["barra"], M["aviso"], bisel=0.0)
    pieza("soportes", b["soporte"], ACERO, bisel=0.008, seg=2)
    pieza("candado", b["candado"], MT["metal"], bisel=0.01, seg=2)
    pieza("teclado", b["teclado"], M["gris"], bisel=0.008, seg=2)
    pieza("teclas", b["tecla"], MT["goma"])
    pieza("teclado_led", b["led"], M["led_r"], suave=False)
    # las cajas de choque van dentro del micromodulo, como en micro_puerta
    for o in list(bpy.data.collections["choques"].objects):
        if o.name.startswith("choque_mant_"):
            bpy.data.objects.remove(o)
    ch = bpy.data.objects.get("choque_micro_hojas")
    if ch:
        c = ch.copy()
        c.name = "choque_mant_hoja"
        COL.objects.link(c)
    bpy.context.view_layer.layer_collection.children["micro_mantenimiento"].exclude = True
    # instancia de muestra
    ins = bpy.data.objects.get("puerta_mantenimiento")
    if not ins:
        ins = bpy.data.objects.new("puerta_mantenimiento", None)
        bpy.context.scene.collection.objects.link(ins)
    ins.instance_type = "COLLECTION"
    ins.instance_collection = COL
    ins.location = (246.0, 0.0, 0.0)


main_mantenimiento()
