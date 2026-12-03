# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Ventanales de los apartamentos en la cara de popa de los dos anillos (la que mira a -Y en Blender).
# Distribucion acordada: apartamentos duplex de 10 m de frente al final de una galeria; cada uno tiene un ventanal
# de 8,4 x 3,9 m que ocupa la doble altura de su sala. En la cara plana del anillo (r = 318 a 334 m) caben tres cubiertas de
# 6 m con ventanal (centros en r = 320, 326 y 332); la de dentro y la de fuera son servicios y blindaje.
#
# Matriz regular: 204 ventanales por fila (uno cada 1,765 grados, ~10 m a r = 326; 204 es multiplo de 3 y de 6,
# asi que la rejilla cae igual respecto a los tres puentes de acceso y los seis pares de radios).
# Sin marco: cada ventanal es un rectangulo liso, brillante o negro, a 5 cm de la cara. Unos estan encendidos y otros apagados, al azar pero con semilla fija:
#   rotorN_anillo_habitaculos            cristales encendidos (ventanal_liso, sin textura)
#   rotorN_anillo_habitaculos_apagados   cristales apagados (ventana_apagada)
#   rotorN_anillo_blindaje_ventanas      puertas de acero exteriores (parachoques); el juego solo las dibuja en
#                                        combate (GameSession::FocusInCombat)
#   rotor1_anillo_ventana_jugador_1..4   los ventanales de los apartamentos de los jugadores, junto al puente de
#                                        acceso 1; el juego sube o apaga su brillo segun la luz y la persiana
#                                        (GameLayer::SetApartmentWindow).
#
# Uso: blender --background nave_epsilon.blend --python ventanas_anillo.py -- [<destino.gltf>]
import sys
import math
import random
import bpy
import bmesh

N = 204
FILAS = (320.0, 326.0, 332.0)        # centro radial de cada ventanal
ANCHO, ALTO = 8.4, 3.9                # casi todo el frente de 10 m y la doble altura de la sala (suelo + 0,1 a 4,0 m)
MARCO, VUELO = 0.25, 0.35             # ancho del marco y cuanto sobresale de la cara
HUNDIDO = 0.05                        # el cristal queda 5 cm por fuera de la cara del anillo
ENCENDIDAS = 0.62
BL_HOLGURA, BL_GROSOR = 0.35, 0.3          # puerta de acero: separacion del cristal y grosor
JUGADORES = [(1, 1, k) for k in (1, 2, 3, 4)]    # (rotor, fila, columna) de cada jugador


def material(nombre, color, rough, metal=0.0, emision=0.0):
    m = bpy.data.materials.get(nombre)
    if m:
        return m
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1.0)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emision:
        b.inputs["Emission Color"].default_value = (*color, 1.0)
        b.inputs["Emission Strength"].default_value = emision
    return m


def punto(a, r, y):
    return (r * math.cos(a), y, r * math.sin(a))


def cristal(bm, uv, a, r, y):
    da = ANCHO / 2 / r
    esquinas = ((-1, -1), (1, -1), (1, 1), (-1, 1))
    vs = [bm.verts.new(punto(a + sa * da, r + sr * ALTO / 2, y)) for sa, sr in esquinas]
    f = bm.faces.new(vs)
    f.normal_update()
    if f.normal.y > 0:                     # que mire hacia fuera (-Y)
        f.normal_flip()
    uvs = {v: (0.5 + 0.5 * sa, 0.5 + 0.5 * sr) for v, (sa, sr) in zip(vs, esquinas)}
    for lp in f.loops:
        lp[uv].uv = uvs[lp.vert]


def marco(bm, a, r, y0):
    """Anillo rectangular de 8 x 2 vertices: borde del cristal y borde de fuera, en la cara y en su vuelo."""
    capas = []
    for y in (y0, y0 - VUELO):
        capa = []
        for m in (0.0, MARCO):
            hw, hh = ANCHO / 2 + m, ALTO / 2 + m
            da = hw / r
            capa.append([bm.verts.new(punto(a + sa * da, r + sr * hh, y)) for sa, sr in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
        capas.append(capa)
    (i0, o0), (i1, o1) = capas
    for k in range(4):
        k2 = (k + 1) % 4
        bm.faces.new((i1[k], i1[k2], o1[k2], o1[k]))       # cara de fuera
        bm.faces.new((o0[k], o0[k2], o1[k2], o1[k]))       # canto exterior
        bm.faces.new((i0[k], i1[k], i1[k2], i0[k2]))       # canto interior (hacia el cristal)


def blindaje(bm, a, r, y0):
    """Puerta de acero que cubre el ventanal por fuera (parachoques): placa de 0,3 m y dos nervios horizontales."""
    def placa(hw, h0, h1, ya, yb):
        da = hw / r
        vs = [bm.verts.new(punto(a + sa * da, r + rr, y)) for y in (ya, yb) for sa, rr in ((-1, h0), (1, h0), (1, h1), (-1, h1))]
        for q in ((0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)):
            bm.faces.new([vs[i] for i in q])
    hw, hh = ANCHO / 2 + 0.3, ALTO / 2 + 0.3
    placa(hw, -hh, hh, y0 - BL_HOLGURA, y0 - BL_HOLGURA - BL_GROSOR)
    for rr in (-hh * 0.5, hh * 0.5):
        placa(hw - 0.1, rr - 0.08, rr + 0.08, y0 - BL_HOLGURA - BL_GROSOR, y0 - BL_HOLGURA - BL_GROSOR - 0.15)


def pieza(nombre, bm, mat, padre, coleccion):
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me)
    bm.free()
    viejo = bpy.data.objects.get(nombre)
    if viejo:
        bpy.data.objects.remove(viejo)
    o = bpy.data.objects.new(nombre, me)
    coleccion.objects.link(o)
    o.parent = padre
    o.matrix_parent_inverse = padre.matrix_world.inverted()
    me.materials.append(mat)
    for p in me.polygons:
        p.use_smooth = False
    return o


luz = material("ventanal_liso", (1.0, 0.84, 0.62), 0.3, 0.0, 4.0)   # sin textura: un rectangulo de luz liso
apagada = material("ventana_apagada", (0.02, 0.025, 0.03), 0.08, 0.0)
acero = material("acero_blindaje", (0.42, 0.44, 0.47), 0.4, 0.9)
metal = bpy.data.materials.get("metal_gris") or material("metal_gris", (0.5, 0.52, 0.55), 0.35, 0.9)
col = bpy.data.collections["Nave_Epsilon"]
random.seed(7)
for rotor in (1, 2):
    banda = bpy.data.objects["rotor%d_anillo_banda" % rotor]
    padre = bpy.data.objects["rotor%d_anillo_habitaculos" % rotor].parent
    cara = min((banda.matrix_world @ v.co).y for v in banda.data.vertices)
    bl, ba, bmar, bbl = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()
    uvl, uva = bl.loops.layers.uv.new("UVMap"), ba.loops.layers.uv.new("UVMap")
    jug = {}
    for fi, r in enumerate(FILAS):
        for k in range(N):
            a = 2 * math.pi * k / N
            clave = (rotor, fi, k)
            blindaje(bbl, a, r, cara)
            if clave in JUGADORES:
                bj = bmesh.new()
                cristal(bj, bj.loops.layers.uv.new("UVMap"), a, r, cara - HUNDIDO)
                jug[JUGADORES.index(clave) + 1] = bj
            elif random.random() < ENCENDIDAS:
                cristal(bl, uvl, a, r, cara - HUNDIDO)
            else:
                cristal(ba, uva, a, r, cara - HUNDIDO)
    pieza("rotor%d_anillo_habitaculos" % rotor, bl, luz, padre, col)
    pieza("rotor%d_anillo_habitaculos_apagados" % rotor, ba, apagada, padre, col)
    bmesh.ops.recalc_face_normals(bbl, faces=bbl.faces)
    pieza("rotor%d_anillo_blindaje_ventanas" % rotor, bbl, acero, padre, col)   # el juego lo muestra solo en combate
    bmar.free()
    viejo = bpy.data.objects.get("rotor%d_anillo_habitaculos_marcos" % rotor)
    if viejo:
        bpy.data.objects.remove(viejo)
    for n, bj in jug.items():
        o = pieza("rotor%d_anillo_ventana_jugador_%d" % (rotor, n), bj, luz, padre, col)
        o["apartamento"] = n

bpy.ops.wm.save_mainfile()
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if argv:
    bpy.ops.object.select_all(action="DESELECT")
    for ob in col.all_objects:
        ob.select_set(True)
    bpy.ops.export_scene.gltf(filepath=argv[0], export_format="GLTF_SEPARATE", export_texture_dir="texturas",
                              use_selection=True, export_apply=True, export_yup=True, export_tangents=True,
                              export_extras=True)
print("ventanales listos")
