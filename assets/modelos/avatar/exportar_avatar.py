# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# exportar_avatar.py - De avatar.blend a game/assets/modelos/avatar.bin, el formato que lee el juego
# (game/src/AvatarMesh.cpp). Se ejecuta tras editar avatar.blend:
#
#   blender --background avatar.blend --python exportar_avatar.py
#
# Cada malla es una pieza con su nombre. El cuerpo se parte en zonas (manos, botas, piernas,
# cinturon, torso, brazos y cuello) para que el juego pinte cada una del color de la ropa. Las piezas
# con formas (shape keys) llevan, por forma, cuanto se mueve cada vertice: el juego las mezcla.
# Lo que va puesto sobre el cuerpo (armaduras, prendas, mochila, cola) y no tiene formas propias las
# toma aqui del cuerpo que tiene debajo, para que siga a las barras del editor y a la columna.
# Las piezas con textura (la propiedad "textura" del objeto: los peinados, construir_pelo.py) llevan
# ademas sus coordenadas; un vertice con dos coordenadas distintas sale repetido.
#
# Ejes: Blender Z arriba y -Y delante; el juego, -Y arriba y +Z delante. Se pasa (x, y, z) a
# (-x, -z, -y), que conserva el giro de los triangulos.
#
# Formato (little endian): "EPAV", u32 version (3), u32 piezas; por pieza: u8 largo + nombre,
# u32 vertices, float[3] posiciones, float[3] normales, u32 indices, u32 indices[], u8 formas; por
# forma: u8 largo + nombre, float[3] desplazamientos. Despues, u8 atributos y los que digan sus bits:
# bit 0, u8 por vertice con el peso del desenfoque de la cadera (0 a 255; censura.py); bit 1, lo mismo
# para el del pecho; bit 2, u8 largo + imagen (ruta desde la carpeta de modelos) y float[2] por
# vertice con sus coordenadas, con la v hacia abajo; bit 3, u8 cuantas y u32 por cada una: los vertices
# de la pieza que son la punta de cada pecho (solo el torso; sobre ellos va la imagen de los pezones).
# El cuerpo y lo texturado de la cara (ojos, pestanas, cejas) llevan el bit 2 con la imagen vacia: sus
# coordenadas son las de la piel (generar_piel_mh.py) o las de su textura, y la imagen la elige el juego.

import os
import struct
import sys

import bpy
import numpy as np
from mathutils import Vector
from mathutils.kdtree import KDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from censura import PUNTAS, coords, pesos_desenfoque  # noqa: E402
from uv_pelaje import uv_caja  # noqa: E402

AQUI = os.path.dirname(os.path.abspath(bpy.data.filepath or __file__))
DESTINO = os.path.normpath(os.path.join(AQUI, "..", "..", "..", "game", "assets", "modelos", "avatar.bin"))


# Las complexiones fijas de antes: ahora son ajustes de las barras (Avatar.cpp).
SIN_USO = {"esbelta", "robusta", "atletica", "corpulenta"}


# Lo que se amolda al cuerpo vertice a vertice y lo que es rigido y solo se aparta o se acerca.
AMOLDADO = ("armadura_", "ropa_")
RIGIDO = ("mochila", "tanques", "cola_")
# Con textura (llevan su UV) y pegado a la cara: siguen todas las formas, tambien las de la cara y el craneo.
TEXTURADO = ("ojos", "iris", "pestanas_", "cejas_")
# Tiras de pelo largo (hair cards: gola, mejillas, punta de la cola; el LEEME.md dice como hacerlas): salen con su UV (el atlas
# lo pone el juego, imagen vacia) y siguen todas las formas del cuerpo, como lo texturado. Si el .bin trae alguna, el juego
# usa esas en lugar de las que genera solo (GameModels.cpp). Nombre: cards_gola, cards_mejillas, cards_cola...
CARDS = ("cards_",)
# Lo que lleva pelaje por capas (el juego dibuja capas de hebras sobre ellos): llevan una UV de caja (uv_pelaje.py).
PELUDO = ("cola_", "orejas_")
VECINOS = 24


def del_cuerpo(nombre):
    """Las formas que cambian el cuerpo (no las de la cara ni las del craneo)."""
    if nombre.startswith("rasgo_"):  # los rasgos de la cara: solo la cara y lo pegado a ella (TEXTURADO)
        return False
    return nombre in ("femenino", "masculino") or nombre.endswith(("_mas", "_menos", "_mas_f", "_mas_m", "_menos_f", "_menos_m"))


def cuantil(valores, q):
    v = sorted(valores)
    return v[min(len(v) - 1, int(q * len(v)))]


def heredar(nombre, pos_mundo, todas=False):
    """Las formas del cuerpo, llevadas a los vertices de una pieza puesta encima: cada uno se mueve
    como la piel que tiene mas cerca. Las rigidas se mueven enteras, apoyadas en lo que mas
    sobresale por detras."""
    cuerpo = bpy.data.objects["cuerpo"]
    mw = cuerpo.matrix_world
    giro = mw.to_3x3()
    claves = cuerpo.data.shape_keys.key_blocks
    base = claves[0]
    arbol = KDTree(len(base.data))
    for i, v in enumerate(base.data):
        arbol.insert(mw @ v.co, i)
    arbol.balance()
    cerca, contacto = [], []
    for j, p in enumerate(pos_mundo):
        vecinos = arbol.find_n(p, VECINOS)
        pesos = [(i, 1.0 / (dist + 0.012) ** 3) for _, i, dist in vecinos]
        total = sum(w for _, w in pesos)
        cerca.append([(i, w / total) for i, w in pesos])
        if vecinos[0][2] < 0.07:
            contacto.append(j)
    rigida = nombre.startswith(RIGIDO)
    formas = []
    for k in claves[1:]:
        if k.name in SIN_USO or not (todas or del_cuerpo(k.name)):
            continue
        delta = [giro @ (k.data[i].co - base.data[i].co) for i in range(len(base.data))]
        mueve = [sum((delta[i] * w for i, w in c), Vector()) for c in cerca]
        if rigida:
            apoyo = [mueve[j] for j in contacto] or mueve
            media = sum(apoyo, Vector()) / len(apoyo)
            media.y = cuantil([m.y for m in apoyo], 0.85)  # +Y es detras
            mueve = [media] * len(mueve)
        mueve = [eje(m) for m in mueve]
        if any(abs(c) > 2e-4 for d in mueve for c in d):
            formas.append((k.name, mueve))
    return formas


def eje(co):
    return (-co[0], -co[2], -co[1])


def zona_cuerpo(c, ob):
    """La zona de un triangulo del cuerpo por su centro (en Blender). El humano de MPFB guarda sus
    alturas en propiedades (construir_humano.py); el maniqui viejo usa las cifras fijas de abajo."""
    x, z = abs(c.x), c.z
    if "zona_cabeza" in ob:
        bx = ob["zona_brazo_x"]
        if z >= ob["zona_cabeza"]:
            return "cabeza"
        if z >= ob["zona_cuello"]:
            return "cuello"
        if x > bx and ob.get("zona_manos_min_z", -1.0) <= z < ob["zona_munecas_z"]:
            return "manos"
        if z < ob["zona_botas"]:
            return "botas"
        c0, c1 = ob["zona_cinturon"]
        if x < bx and c0 <= z < c1:
            return "cinturon"
        if z < ob["zona_piernas"] and x < bx:
            return "piernas"
        return "torso" if x < bx else "brazos"
    if x > 0.36 and z < 0.99:
        return "manos"
    if z < 0.16:
        return "botas"
    if z >= 1.47:
        return "cuello"
    if x < 0.215 and 0.80 <= z < 0.89:
        return "cinturon"
    if z < 0.86 and x < 0.215:
        return "piernas"
    if x < 0.215:
        return "torso"
    return "brazos"


# El orden del atributo "zona" que guarda construir_cuerpos_tripo.py.
NOMBRES_ZONA = ("cabeza", "cuello", "manos", "botas", "cinturon", "piernas", "torso", "brazos")
PEZONES = {}  # pieza del cuerpo -> indices (en la pieza) de las puntas del pecho, si las lleva


def pieza(nombre, ob, tris=None, borroso=None, con_uv=False):
    """Una pieza: los vertices que usan esos triangulos (todos si tris es None). borroso: los juegos de
    pesos del desenfoque (cadera, pecho), uno por vertice del objeto; la pieza lleva cada juego solo si
    alguno de los suyos no es cero. con_uv: lleva sus coordenadas aunque no tenga imagen propia."""
    me = ob.data
    me.calc_loop_triangles()
    lista = [t for t in me.loop_triangles] if tris is None else tris
    imagen = ob.get("textura") or ("" if con_uv else None)
    capa = me.uv_layers.active.data if imagen is not None else None
    usados, mapa = [], {}
    indices, uvs = [], []
    for t in lista:
        for vi, lazo in zip(t.vertices, t.loops):
            uv = (round(capa[lazo].uv[0], 6), round(1.0 - capa[lazo].uv[1], 6)) if capa is not None else None
            if (vi, uv) not in mapa:
                mapa[(vi, uv)] = len(usados)
                usados.append(vi)
                uvs.append(uv)
            indices.append(mapa[(vi, uv)])
    mw = ob.matrix_world
    giro = mw.to_3x3()
    pos = [eje(mw @ me.vertices[i].co) for i in usados]
    nor = [eje((giro @ me.vertices[i].normal).normalized()) for i in usados]
    formas = []
    if me.shape_keys:
        base = me.shape_keys.key_blocks[0]
        for k in me.shape_keys.key_blocks[1:]:
            if k.name in SIN_USO:
                continue
            mueve = [eje(giro @ (k.data[i].co - base.data[i].co)) for i in usados]
            # Una forma que no mueve esta pieza no ocupa sitio: el juego la da por quieta.
            if any(abs(c) > 2e-5 for d in mueve for c in d):
                formas.append((k.name, mueve))
    pesos = [None, None]  # cadera y pecho
    for j, juego in enumerate(borroso or ()):
        propios = bytes(int(round(float(juego[i]) * 255)) for i in usados)
        if any(propios):
            pesos[j] = propios
    if ob.name == "cuerpo" and not imagen:
        # Con la UV de la piel, un vertice de costura sale varias veces: vale el primero.
        primero = {}
        for (vi, _), k in mapa.items():
            primero.setdefault(vi, k)
        puntas = [primero.get(p) for p in PUNTAS]
        if None not in puntas:
            PEZONES[nombre] = puntas
    return nombre, pos, nor, indices, formas, pesos, (imagen, uvs) if imagen is not None else None


def escribir(piezas):
    def texto(s):
        b = s.encode("utf-8")
        return struct.pack("<B", len(b)) + b

    out = bytearray(b"EPAV" + struct.pack("<II", 3, len(piezas)))
    for nombre, pos, nor, idx, formas, pesos, textura in piezas:
        out += texto(nombre) + struct.pack("<I", len(pos))
        for p in pos:
            out += struct.pack("<3f", *p)
        for n in nor:
            out += struct.pack("<3f", *n)
        out += struct.pack("<I", len(idx)) + struct.pack(f"<{len(idx)}I", *idx)
        out += struct.pack("<B", len(formas))
        for fn, deltas in formas:
            out += texto(fn)
            for d in deltas:
                out += struct.pack("<3f", *d)
        cadera, pecho = pesos
        puntas = PEZONES.get(nombre)
        out += struct.pack("<B", (1 if cadera else 0) | (2 if pecho else 0) | (4 if textura else 0) | (8 if puntas else 0)) + (cadera or b"") + (pecho or b"")
        if textura:
            imagen, uvs = textura
            out += texto(imagen)
            for uv in uvs:
                out += struct.pack("<2f", *uv)
        if puntas:
            out += struct.pack("<B", len(puntas)) + struct.pack(f"<{len(puntas)}I", *puntas)
    os.makedirs(os.path.dirname(DESTINO), exist_ok=True)
    with open(DESTINO, "wb") as f:
        f.write(out)
    return len(out)


piezas = []
deps = bpy.context.evaluated_depsgraph_get()
for ob in sorted(bpy.data.objects, key=lambda o: o.name):
    if ob.type != "MESH":
        continue
    if ob.name == "cuerpo":
        me = ob.data
        me.calc_loop_triangles()
        zonas = {}
        for t in me.loop_triangles:
            zonas.setdefault(zona_cuerpo(t.center, ob), []).append(t)
        borroso = pesos_desenfoque(np.array(coords(me.shape_keys.key_blocks[0])) if me.shape_keys else np.array([v.co[:] for v in me.vertices]))
        for z, tris in sorted(zonas.items()):
            # La cabeza del humano de MPFB es parte del cuerpo: sale como la pieza "cabeza" de siempre.
            piezas.append(pieza("cabeza" if z == "cabeza" else "cuerpo_" + z, ob, tris, borroso, con_uv=True))
    elif ob.name.startswith("cuerpo_") and "zona_cabeza" in ob:
        # El cuerpo entero de una raza hecho en Tripo3D (construir_cuerpo_raza.py): una pieza fija, sin formas, que
        # se parte en las mismas zonas que el humano y lleva el mismo desenfoque. Sale como cuerpo_<zona>_<raza>
        # y cabeza_<raza>; el juego lo usa en lugar del cuerpo humano (GameModels.cpp).
        raza = ob.name.split("_", 1)[1]
        me = ob.data
        me.calc_loop_triangles()
        zonas = {}
        marcadas = me.attributes.get("zona")  # los de construir_cuerpos_tripo.py la traen por cara
        for t in me.loop_triangles:
            zonas.setdefault(NOMBRES_ZONA[marcadas.data[t.polygon_index].value] if marcadas else zona_cuerpo(t.center, ob), []).append(t)
        borroso = pesos_desenfoque(np.array([v.co[:] for v in me.vertices]))
        for z, tris in sorted(zonas.items()):
            piezas.append(pieza("cabeza_" + raza if z == "cabeza" else "cuerpo_" + z + "_" + raza, ob, tris, borroso, con_uv=True))
    elif ob.data.shape_keys:
        piezas.append(pieza(ob.name, ob))
    else:
        # Sin formas: la malla tal como queda, en coordenadas del mundo (el esqueleto no la mueve).
        ev = ob.evaluated_get(deps)
        tmp = bpy.data.meshes.new_from_object(ev)
        tmp.transform(ob.matrix_world)
        tmp_ob = bpy.data.objects.new("_tmp", tmp)
        con_uv = ob.name.startswith(TEXTURADO + PELUDO + CARDS)
        if ob.name.startswith(PELUDO):
            # Con la UV unica de la herramienta de cobertura (tools/cobertura/aplicar_atlas.py), esa: el juego lee con ella
            # los mapas de pelaje y repite las hebras sobre ella. Si no, la de caja de siempre.
            if "atlas" in tmp.uv_layers:
                tmp.uv_layers.active = tmp.uv_layers["atlas"]
            else:
                uv_caja(tmp)
        nombre, pos, nor, idx, formas, _, textura = pieza(ob.name, tmp_ob, con_uv=con_uv)
        if con_uv:
            # En el mismo orden que pieza(): un vertice por cada UV distinta.
            tmp.calc_loop_triangles()
            capa = tmp.uv_layers.active.data
            orden = list(dict.fromkeys((vi, (round(capa[lz].uv[0], 6), round(1.0 - capa[lz].uv[1], 6))) for t in tmp.loop_triangles for vi, lz in zip(t.vertices, t.loops)))
            posiciones = [tmp.vertices[vi].co.copy() for vi, _ in orden]
            formas = heredar(ob.name, posiciones, todas=True) if ob.name.startswith(TEXTURADO + CARDS) else heredar(ob.name, posiciones) if ob.name.startswith(RIGIDO) else []
            piezas.append((ob.name, pos, nor, idx, formas, [None, None], textura))
            bpy.data.objects.remove(tmp_ob)
            bpy.data.meshes.remove(tmp)
            continue
        if ob.name.startswith(AMOLDADO + RIGIDO):
            # En el mismo orden en que pieza() los ha tomado.
            tmp.calc_loop_triangles()
            orden = list(dict.fromkeys(vi for t in tmp.loop_triangles for vi in t.vertices))
            formas = heredar(ob.name, [tmp.vertices[i].co.copy() for i in orden])
        piezas.append((ob.name, pos, nor, idx, formas, [None, None], None))
        bpy.data.objects.remove(tmp_ob)
        bpy.data.meshes.remove(tmp)

tam = escribir(piezas)
print(f"Escrito {DESTINO}: {len(piezas)} piezas, {tam / 1024:.0f} KiB")
for n, pos, _, idx, formas, pesos, textura in piezas:
    borrosos = "".join(f"{zona} {sum(1 for p in juego if p)}  " for zona, juego in zip(("cadera", "pecho"), pesos) if juego)
    imagen = (textura[0] or "uv") + "  " if textura else ""
    print(f"  {n:24s} {len(pos):6d} v {len(idx) // 3:6d} t  {borrosos}{imagen}{[f[0] for f in formas] or ''}")
