# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# construir_ojos.py - Ojos y pestanas del tripulante, de los recursos de MakeHuman (CC0, extension MPFB 2;
# ver LICENCIAS.md):
#
#   blender --background avatar.blend --python construir_ojos.py
#
# Necesita la extension MPFB. Hace un humano de MPFB igual que el cuerpo (adulto, el mismo encaje que
# construir_barras.py), le pone los ojos "high-poly" y las pestanas eyelashes01..04 ajustados por MPFB y
# los pasa a avatar.blend:
#   - "ojos": el blanco de los dos ojos; "iris": el iris y la pupila (el juego le pone el color elegido).
#     Los dos llevan la UV de la textura de ojo (ojo.png, que sale de generar_ojos de este guion).
#   - "pestanas_1" a "pestanas_4": tarjetas con la UV de su textura (pestanas_N.png, con alfa), por las dos
#     caras para que no desaparezcan de lado.
#   - "cejas_1" a "cejas_6": igual, con cejas_N.png. Y ojo_orm.png: el brillo del ojo (rugosidad baja).
# Al exportar, se mueven con la piel de debajo (heredan las formas del cuerpo). Borra la esfera "ojos" vieja.

import os
import struct
import sys
import zlib

import addon_utils
import bmesh
import bpy
import numpy as np

addon_utils.enable("bl_ext.blender_org.mpfb", default_set=True)
from bl_ext.blender_org.mpfb.services.humanservice import HumanService  # noqa: E402

AQUI = os.path.dirname(os.path.abspath(bpy.data.filepath))
DESTINO = os.path.normpath(os.path.join(AQUI, "..", "..", "..", "game", "assets", "modelos"))
DATOS = os.path.join(os.environ["APPDATA"], "Blender Foundation", "Blender", "5.2", "extensions", ".user", "blender_org", "mpfb", "data")
ALTO = 1.80
NEUTRO = {"gender": 0.5, "age": 0.5, "muscle": 0.5, "weight": 0.5, "proportions": 0.6, "height": 0.5, "cupsize": 0.5, "firmness": 0.5,
          "race": {"asian": 0.33, "caucasian": 0.33, "african": 0.33}}
PESTANAS = ["eyelashes01", "eyelashes02", "eyelashes03", "eyelashes04"]
# Cejas: seis de las doce de MakeHuman (natural, arqueadas, rectas, finas, pobladas y suaves).
CEJAS = ["eyebrow001", "eyebrow002", "eyebrow004", "eyebrow006", "eyebrow009", "eyebrow010"]
OJO_IRIS = ((720, 300), (300, 715))  # centros del iris en la textura de 1024 (px, fila 0 arriba)
OJO_RADIO = 128


def cc0(ruta):
    with open(ruta, encoding="utf-8", errors="replace") as f:
        assert "released as CC0" in f.read(), ruta + " no declara CC0"


def png(ruta, img):
    alto, ancho, canales = img.shape
    filas = np.concatenate([np.zeros((alto, 1), np.uint8), img.reshape(alto, ancho * canales)], axis=1).tobytes()

    def bloque(tipo, datos):
        return struct.pack(">I", len(datos)) + tipo + datos + struct.pack(">I", zlib.crc32(tipo + datos))

    with open(ruta, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + bloque(b"IHDR", struct.pack(">IIBBBBB", ancho, alto, 8, 6 if canales == 4 else 2, 0, 0, 0)))
        f.write(bloque(b"IDAT", zlib.compress(filas, 7)) + bloque(b"IEND", b""))


def leer(ruta):
    im = bpy.data.images.load(ruta)
    w, h = im.size
    px = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(px)
    bpy.data.images.remove(im)
    return px.reshape(h, w, 4)[::-1].copy()  # fila 0 arriba


def humano(edad):
    d = {k: (dict(v) if isinstance(v, dict) else v) for k, v in NEUTRO.items()}
    d["age"] = edad
    return HumanService.create_human(mask_helpers=False, detailed_helpers=False, extra_vertex_groups=True, feet_on_ground=True, scale=0.1, macro_detail_dict=d)


def posiciones(ob):
    bpy.context.view_layer.update()
    ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
    me = bpy.data.meshes.new_from_object(ev)
    P = np.array([ob.matrix_world @ v.co for v in me.vertices], np.float64)
    return P, me


def quitar(ob):
    d = ob.data
    bpy.data.objects.remove(ob, do_unlink=True)
    if d and d.users == 0:
        bpy.data.meshes.remove(d)


# El encaje de construir_barras.py: la escala sale del neutro de edad 0,45 (con el que se hizo el cuerpo).
ref = humano(0.45)
R, me = posiciones(ref)
bpy.data.meshes.remove(me)
quitar(ref)
escala = ALTO / (R[:, 2].max() - R[:, 2].min())
suelo, altura = R[:, 2].min(), R[:, 2].max()

h = humano(0.5)
H, me = posiciones(h)
LOCAL_H = np.array([v.co[:] for v in me.vertices], np.float64)
bpy.data.meshes.remove(me)
cuerpo_idx = sorted(v.index for v in h.data.vertices if any(e.group == h.vertex_groups["body"].index and e.weight > 0.5 for e in v.groups))
cuerpo_mpfb = H[cuerpo_idx]
bajo, alto = cuerpo_mpfb[:, 2].min(), cuerpo_mpfb[:, 2].max()  # como encajar(): solo el cuerpo
k = (altura - suelo) / (alto - bajo)


def encajar(P):
    Q = P * k
    Q[:, 2] = (P[:, 2] - bajo) * k
    return Q * escala


cuerpo = bpy.data.objects["cuerpo"]
base = np.array([v.co[:] for v in cuerpo.data.shape_keys.key_blocks[0].data], np.float64)
cabeza = base[:, 2] > 1.55
dif = np.linalg.norm(encajar(cuerpo_mpfb)[cabeza] - base[cabeza], axis=1)
print("cabeza de MPFB frente al cuerpo: media %.2f mm, maxima %.2f mm, desvio medio %s mm" % (dif.mean() * 1000, dif.max() * 1000, ((base - encajar(cuerpo_mpfb))[cabeza].mean(axis=0) * 1000).round(2)))
assert dif.max() < 0.03, "el humano de MPFB no se parece al cuerpo"
# Lo que falte lo corrige la piel de alrededor: cada vertice se mueve como sus vecinos del cuerpo.
from mathutils.kdtree import KDTree  # noqa: E402

ajuste = base - encajar(cuerpo_mpfb)
arbol = KDTree(int(cabeza.sum()))
indices_cabeza = np.where(cabeza)[0]
for j, i in enumerate(indices_cabeza):
    arbol.insert(encajar(cuerpo_mpfb[i:i + 1])[0], j)
arbol.balance()


def corregir(Q):
    out = Q.copy()
    for n, q in enumerate(Q):
        vecinos = arbol.find_n(q, 8)
        w = np.array([1.0 / (d + 0.004) ** 2 for _, _, d in vecinos])
        out[n] += (w[:, None] * ajuste[indices_cabeza[[j for _, j, _ in vecinos]]]).sum(axis=0) / w.sum()
    return out

col = bpy.data.objects["ojos"].users_collection[0] if "ojos" in bpy.data.objects else bpy.context.scene.collection
mat = bpy.data.materials.get("equipo") or bpy.data.materials.new("equipo")


LOCAL = LOCAL_H  # el humano deformado, en sus coordenadas locales (las del .mhclo)


def ajustar(ruta):
    """El ajuste de un .mhclo (como ClothesService.fit_clothes_to_human de MPFB) sobre la malla ya
    deformada por las macros: cada vertice es una mezcla de tres del humano mas un desvio a escala.
    Devuelve las posiciones en el mundo (las mismas coordenadas que H)."""
    escalas, verts, leyendo = {}, [], False
    with open(ruta, encoding="utf-8", errors="replace") as f:
        for linea in f:
            w = linea.split()
            if not w or w[0].startswith("#"):
                continue
            if w[0] in ("x_scale", "y_scale", "z_scale"):
                escalas[w[0]] = (int(w[1]), int(w[2]), float(w[3]))
            elif w[0] == "verts":
                leyendo = True
            elif leyendo and len(w) == 1 and w[0].isdigit():
                verts.append(((int(w[0]),) * 3, (1.0, 0.0, 0.0), (0.0, 0.0, 0.0)))
            elif leyendo and len(w) >= 9:
                d0, d1, d2 = map(float, w[6:9])
                verts.append((tuple(map(int, w[0:3])), tuple(map(float, w[3:6])), (d0, -d2, d1)))
            elif w[0] in ("delete_verts", "end"):
                leyendo = False
    V = LOCAL
    a, b, s = escalas["x_scale"]; x = abs(V[a, 0] - V[b, 0]) / s
    a, b, s = escalas["y_scale"]; y = abs(V[a, 2] - V[b, 2]) / s
    a, b, s = escalas["z_scale"]; z = abs(V[a, 1] - V[b, 1]) / s
    out = np.array([sum(wi * V[vi] for vi, wi in zip(vs, ws)) + np.array([d[0] * x, d[1] * z, d[2] * y]) for vs, ws, d in verts])
    mw = np.array(h.matrix_world)
    return out @ mw[:3, :3].T + mw[:3, 3]


def asset(ruta, nombre, partir=None):
    """Ajusta un .mhclo al humano y lo copia a avatar.blend como objetos nuevos (con su UV)."""
    cc0(ruta)
    antes = set(bpy.data.objects)
    HumanService.add_mhclo_asset(ruta, h, asset_type="Eyes" if "eyes" in ruta else "Eyelashes", subdiv_levels=0, set_up_rigging=False,
                                 interpolate_weights=False, import_subrig=False, import_weights=False)
    nuevo = [o for o in bpy.data.objects if o not in antes and o.type == "MESH"][0]
    _, me = posiciones(nuevo)  # de MPFB solo se toman la malla y su UV: el ajuste se hace aqui
    P = ajustar(ruta)
    assert len(P) == len(me.vertices), "el .mhclo no casa con su malla"
    Q = corregir(encajar(P))
    for v, q in zip(me.vertices, Q):
        v.co = q
    quitar(nuevo)
    salen = []
    for nom, caras in (partir(me) if partir else [(nombre, None)]):
        m = me.copy()
        bm = bmesh.new()
        bm.from_mesh(m)
        if caras is not None:
            bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.index not in caras], context="FACES")
        bm.to_mesh(m)
        bm.free()
        for viejo in [o for o in bpy.data.objects if o.name == nom]:
            quitar(viejo)
        ob = bpy.data.objects.new(nom, m)
        m.name = nom
        m.materials.clear()
        m.materials.append(mat)
        col.objects.link(ob)
        salen.append(ob)
        print("hecho", nom, len(m.vertices), "vertices", len(m.polygons), "caras")
    bpy.data.meshes.remove(me)
    return salen


def partir_ojo(me):
    """Las caras del iris (su UV cae dentro del circulo del iris de la textura) y las del blanco. La
    cornea (la esfera de fuera, con la UV en el circulo negro de la esquina) se quita: en MakeHuman es
    transparente y aqui taparia el iris."""
    uv = me.uv_layers.active.data
    iris, cornea = set(), set()
    for p in me.polygons:
        u = sum(uv[i].uv[0] for i in p.loop_indices) / p.loop_total * 1024
        v = (1 - sum(uv[i].uv[1] for i in p.loop_indices) / p.loop_total) * 1024
        if u > 870 and v > 870:
            cornea.add(p.index)
        elif any((u - cx) ** 2 + (v - cy) ** 2 < (OJO_RADIO * 1.04) ** 2 for cx, cy in OJO_IRIS):
            iris.add(p.index)
    print("cornea quitada:", len(cornea), "caras")
    return [("ojos", set(range(len(me.polygons))) - iris - cornea), ("iris", iris)]


viejo = bpy.data.objects.get("ojos")
if viejo:
    quitar(viejo)
asset(os.path.join(DATOS, "eyes", "high-poly", "high-poly.mhclo"), "ojos", partir_ojo)
for i, nombre in enumerate(PESTANAS, 1):
    (ob,) = asset(os.path.join(DATOS, "eyelashes", nombre, nombre + ".mhclo"), "pestanas_%d" % i)
    # Por las dos caras: una copia de cada cara, vuelta del reves.
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    copia = bmesh.ops.duplicate(bm, geom=bm.faces[:])["geom"]
    bmesh.ops.reverse_faces(bm, faces=[g for g in copia if isinstance(g, bmesh.types.BMFace)])
    bm.to_mesh(ob.data)
    bm.free()

for i, nombre in enumerate(CEJAS, 1):
    asset(os.path.join(DATOS, "eyebrows", nombre, nombre + ".mhclo"), "cejas_%d" % i)

quitar(h)

# Texturas: el ojo, con el iris en gris (el juego lo tine) y el blanco tal cual; las pestanas, negras con alfa.
cc0(os.path.join(DATOS, "eyes", "materials", "grey.mhmat"))
ojo = leer(os.path.join(DATOS, "eyes", "materials", "grey_eye.png"))[:, :, :3]
yy, xx = np.mgrid[0:1024, 0:1024]
dentro = np.zeros((1024, 1024), np.float32)
for cx, cy in OJO_IRIS:
    d = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
    dentro = np.maximum(dentro, np.clip((OJO_RADIO * 1.06 - d) / (OJO_RADIO * 0.08), 0, 1))
luz = ojo @ np.array([0.2126, 0.7152, 0.0722], np.float32)
media_iris = luz[dentro > 0.5].mean()
gris = np.clip(luz / media_iris * 0.72, 0, 1)[..., None].repeat(3, axis=2)
# El blanco, algo mas claro: con la luz del juego quedaba gris.
ojo = np.clip(ojo * 1.10, 0, 1) * (1 - dentro[..., None]) + gris * dentro[..., None]
# El brillo: el ojo esta mojado. Rugosidad muy baja en el iris (la cornea) y baja en el blanco.
# Alfa 0,5: ojo mojado (mesh.hlsl le pone su reflejo aunque este en sombra).
orm = np.stack([np.ones_like(dentro), 0.18 - 0.08 * dentro, np.zeros_like(dentro), np.full_like(dentro, 0.5)], axis=2)
png(os.path.join(DESTINO, "ojo_orm.png"), np.clip(orm * 255 + 0.5, 0, 255).astype(np.uint8))
png(os.path.join(DESTINO, "ojo.png"), np.clip(ojo * 255 + 0.5, 0, 255).astype(np.uint8))
print("escrito ojo.png (iris gris, media %.2f)" % 0.72)
for i, nombre in enumerate(PESTANAS, 1):
    cc0(os.path.join(DATOS, "eyelashes", nombre, nombre + ".mhmat"))
    img = leer(os.path.join(DATOS, "eyelashes", nombre, nombre + ".png"))
    # El color lo pone el juego (multiplica): la textura, casi blanca donde hay pestana.
    rgba = np.concatenate([np.full(img.shape[:2] + (3,), 1.0, np.float32), img[:, :, 3:4]], axis=2)
    png(os.path.join(DESTINO, "pestanas_%d.png" % i), np.clip(rgba * 255 + 0.5, 0, 255).astype(np.uint8))
    print("escrito pestanas_%d.png" % i)

for i, nombre in enumerate(CEJAS, 1):
    cc0(os.path.join(DATOS, "eyebrows", nombre, nombre + ".mhmat"))
    img = leer(os.path.join(DATOS, "eyebrows", nombre, nombre + ".png"))
    rgba = np.concatenate([np.full(img.shape[:2] + (3,), 1.0, np.float32), img[:, :, 3:4]], axis=2)
    png(os.path.join(DESTINO, "cejas_%d.png" % i), np.clip(rgba * 255 + 0.5, 0, 255).astype(np.uint8))
    print("escrito cejas_%d.png" % i)

bpy.ops.wm.save_mainfile()
print("ojos y pestanas listos")
