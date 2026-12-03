# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# generar_piel_mh.py - La textura de piel del tripulante humano a partir de una piel fotografica de
# MakeHuman (CC0, de la extension MPFB 2; ver LICENCIAS.md):
#
#   blender --factory-startup --background avatar.blend --python generar_piel_mh.py -- <piel> <salida>
#
# <piel> es la carpeta de data/skins de MPFB y <salida>, el nombre: piel_color_<salida>.png. El juego usa
# seis: clara_0..2 (young/middleage/old_caucasian_female) y oscura_0..2 (young/middleage/old_african_female),
# donde el numero son las arrugas. El cuerpo es la malla hm08 de MakeHuman con su UV, asi que la foto cae
# en su sitio sin hornear de una malla a otra.
#
# Escribe piel_color_<salida>.png, piel_normal.png y piel_orm.png en game/assets/modelos/piel. El color se
# convierte en DETALLE: la foto dividida por su tono medio (media MEDIA, que el juego compensa), con el
# color de las zonas (labios, mejillas, parpados) suavizado, para que multiplique el tono que elige el
# editor. Se borra lo que no debe salir: la franja de la cadera (la zona de la censura que vale para todos),
# el pelo rapado del craneo y las patillas y los ojos pintados pasan a piel lisa con un grano tenue.

import os
import struct
import sys
import zlib

import bpy
import numpy as np

AQUI = os.path.dirname(os.path.abspath(bpy.data.filepath or __file__))
sys.path.insert(0, AQUI)
from censura import pesos_desenfoque  # noqa: E402

DESTINO = os.path.normpath(os.path.join(AQUI, "..", "..", "..", "game", "assets", "modelos", "piel"))
LADO = 2048
MEDIA = 0.72  # la misma cifra que kSkinTextureMean (AvatarMesh.h)
COLOR_ZONAS = 1.0  # cuanto color propio de la foto se conserva (0: solo luces y sombras)
RELIEVE_FOTO = 0.0  # m de altura por unidad de luz de la foto (paso alto)

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
PIEL = args[0] if args else "young_caucasian_female"
SALIDA = args[1] if len(args) > 1 else ""  # piel_color_<SALIDA>.png; sin ella, piel_color.png
carpeta = os.path.join(os.environ["APPDATA"], "Blender Foundation", "Blender", "5.2", "extensions", ".user", "blender_org", "mpfb", "data", "skins", PIEL)
mhmat = [f for f in os.listdir(carpeta) if f.endswith(".mhmat")][0]
with open(os.path.join(carpeta, mhmat), encoding="utf-8") as f:
    texto = f.read()
assert "released as CC0" in texto, "la piel no declara CC0"
difusa = next(l.split(None, 1)[1].strip() for l in texto.splitlines() if l.startswith("diffuseTexture"))
print("piel", PIEL, difusa)


def png(ruta, rgb):
    alto, ancho, canales = rgb.shape
    filas = np.concatenate([np.zeros((alto, 1), np.uint8), rgb.reshape(alto, ancho * canales)], axis=1).tobytes()

    def bloque(tipo, datos):
        return struct.pack(">I", len(datos)) + tipo + datos + struct.pack(">I", zlib.crc32(tipo + datos))

    with open(ruta, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + bloque(b"IHDR", struct.pack(">IIBBBBB", ancho, alto, 8, 6 if canales == 4 else 2, 0, 0, 0)))
        f.write(bloque(b"IDAT", zlib.compress(filas, 7)) + bloque(b"IEND", b""))


def azar(ix, iy, iz, semilla):
    h = (ix.astype(np.uint32) * np.uint32(73856093)) ^ (iy.astype(np.uint32) * np.uint32(19349663)) ^ (iz.astype(np.uint32) * np.uint32(83492791))
    h = (h ^ np.uint32(semilla * 2654435761 & 0xFFFFFFFF)) * np.uint32(2246822519)
    h ^= h >> np.uint32(15)
    h *= np.uint32(3266489917)
    h ^= h >> np.uint32(16)
    return (h >> np.uint32(8)).astype(np.float32) / 16777215.0


def ruido(P, frecuencia, semilla):
    q = P * frecuencia
    base = np.floor(q)
    t = q - base
    t = t * t * (3 - 2 * t)
    i = base.astype(np.int64)
    suma = 0.0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = (t[:, 0] if dx else 1 - t[:, 0]) * (t[:, 1] if dy else 1 - t[:, 1]) * (t[:, 2] if dz else 1 - t[:, 2])
                suma = suma + w * azar(i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz, semilla)
    return suma * 2 - 1


def celdas(P, frecuencia, semilla):
    q = P * frecuencia
    i = np.floor(q).astype(np.int64)
    cerca = np.full(len(P), 9.0, np.float32)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                x, y, z = i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz
                d = (x + azar(x, y, z, semilla) - q[:, 0]) ** 2
                d += (y + azar(x, y, z, semilla + 1) - q[:, 1]) ** 2
                d += (z + azar(x, y, z, semilla + 2) - q[:, 2]) ** 2
                np.minimum(cerca, d.astype(np.float32), out=cerca)
    return np.sqrt(cerca)


def suave(a, b, v):
    t = np.clip((v - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def mancha(P, centro, radios):
    q = P.copy()
    if centro[0] != 0:
        q[:, 0] = np.abs(q[:, 0])
    d = np.linalg.norm((q - np.array(centro, np.float32)) / np.array(radios, np.float32), axis=1)
    return 1.0 - suave(0.35, 1.0, d)


GRANO = 0.3  # fuerza del poro y el grano propios; a 1 se veian como puntos, a 0 la piel parecia plastico


def grano(P):
    """La altura del grano propio, en metros (mas suave que en la muestra de ruido: la foto pone el resto)."""
    poro = 1.0 - suave(0.08, 0.42, celdas(P, 420.0, 11))
    return GRANO * (0.00012 * ruido(P, 90.0, 3) + 0.00007 * ruido(P, 240.0, 4) + 0.00004 * ruido(P, 520.0, 5) - 0.00006 * poro)


def hornear():
    """Por cada texel de la piel: su posicion en la forma base y hacia donde crecen U y V."""
    ob = bpy.data.objects["cuerpo"]
    me = ob.data
    me.calc_loop_triangles()
    base = me.shape_keys.key_blocks[0].data
    co = np.array([v.co[:] for v in base], np.float32)
    uv = np.array([me.uv_layers.active.uv[i].vector[:] for i in range(len(me.loops))], np.float32)
    pos = np.zeros((LADO, LADO, 3), np.float32)
    tu = np.zeros((LADO, LADO, 3), np.float32)
    tv = np.zeros((LADO, LADO, 3), np.float32)
    lleno = np.zeros((LADO, LADO), bool)
    for t in me.loop_triangles:
        p = co[list(t.vertices)]
        q = uv[list(t.loops)]
        s = np.stack([q[:, 0] * LADO - 0.5, (1.0 - q[:, 1]) * LADO - 0.5], axis=1)
        e1, e2 = s[1] - s[0], s[2] - s[0]
        det = e1[0] * e2[1] - e1[1] * e2[0]
        d1, d2 = q[1] - q[0], q[2] - q[0]
        duv = d1[0] * d2[1] - d1[1] * d2[0]
        if abs(det) < 1e-9 or abs(duv) < 1e-14:
            continue
        lo = np.maximum(np.floor(s.min(axis=0) - 1).astype(int), 0)
        hi = np.minimum(np.ceil(s.max(axis=0) + 1).astype(int), LADO - 1)
        gx, gy = np.meshgrid(np.arange(lo[0], hi[0] + 1), np.arange(lo[1], hi[1] + 1))
        rx, ry = gx - s[0, 0], gy - s[0, 1]
        a = (rx * e2[1] - ry * e2[0]) / det
        b = (ry * e1[0] - rx * e1[1]) / det
        margen = 0.75 / max(np.sqrt(abs(det)), 1.0)
        dentro = (a >= -margen) & (b >= -margen) & (a + b <= 1 + margen)
        if not dentro.any():
            continue
        x, y, a, b = gx[dentro], gy[dentro], a[dentro], b[dentro]
        pos[y, x] = p[0] + a[:, None] * (p[1] - p[0]) + b[:, None] * (p[2] - p[0])
        du = ((p[1] - p[0]) * d2[1] - (p[2] - p[0]) * d1[1]) / duv
        dv = ((p[2] - p[0]) * d1[0] - (p[1] - p[0]) * d2[0]) / duv
        tu[y, x] = du / max(np.linalg.norm(du), 1e-9)
        tv[y, x] = dv / max(np.linalg.norm(dv), 1e-9)
        lleno[y, x] = True
    return pos, tu, tv, lleno


def extender(img, lleno, vueltas):
    img, lleno = img.copy(), lleno.copy()
    for _ in range(vueltas):
        for eje, paso in ((0, 1), (0, -1), (1, 1), (1, -1)):
            otro, hay = np.roll(img, paso, eje), np.roll(lleno, paso, eje)
            nuevo = ~lleno & hay
            img[nuevo] = otro[nuevo]
            lleno |= nuevo
    return img


def caja(img, r):
    """Desenfoque de radio r (texeles), separable, con bordes repetidos: tres cajas de radio r/2 seguidas,
    que se parecen a una campana (una sola caja deja bordes rectos y se ve cuadriculado)."""
    r = max(1, r // 2)
    for _ in range(3):
        for eje in (0, 1):
            pad = [(0, 0)] * img.ndim
            pad[eje] = (r + 1, r)
            c = np.cumsum(np.pad(img, pad, mode="edge"), axis=eje, dtype=np.float64)
            n = img.shape[eje]
            img = ((np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis=eje) - np.take(c, np.arange(0, n), axis=eje)) / (2 * r + 1)).astype(np.float32)
    return img


def borroso(img, lleno, r):
    """Desenfoque que solo promedia texeles de piel (el fondo de la UV no se cuela)."""
    peso = caja(lleno.astype(np.float32), r)
    suma = caja(img * lleno[..., None], r) if img.ndim == 3 else caja(img * lleno, r)
    peso = np.maximum(peso, 1e-6)
    return suma / (peso[..., None] if img.ndim == 3 else peso)


# La foto, con la fila 0 arriba (Blender guarda las filas de abajo arriba).
imagen = bpy.data.images.load(os.path.join(carpeta, difusa))
ancho, alto = imagen.size
assert (ancho, alto) == (LADO, LADO), "la piel no es de %d px" % LADO
px = np.empty(ancho * alto * 4, np.float32)
imagen.pixels.foreach_get(px)
foto = px.reshape(alto, ancho, 4)[::-1, :, :3].copy()

pos, tu, tv, lleno = hornear()
print("texeles de piel", int(lleno.sum()))
P = pos[lleno]

# Lo que se borra: la zona de la censura de la cadera (con margen) y el pelo rapado del craneo, por encima de una
# linea que va de la frente (1,755 m) a la nuca (1,615 m), sin las orejas.
# Solo la franja de la cadera: el pecho de la foto se queda, porque a «Masculino» sin ropa no se le
# desenfoca y asi lleva sus pezones de verdad (a los demas el juego se lo desenfoca igual).
cadera, _pecho = pesos_desenfoque(P.astype(np.float64))
censura = np.clip(cadera.astype(np.float32) * 1.6, 0, 1)
frente = np.clip((P[:, 1] + 0.12) / 0.13, 0, 1)  # 0 delante (frente, y -0,12), 1 detras (nuca, y +0,01)
# De la frente (1,755 m) baja por las sienes y, detras de las orejas, hasta la nuca (1,52 m): hay fotos
# (la oscura) con el pelo hasta el cuello.
linea = 1.755 - 0.235 * frente ** 1.6 - 0.03 * suave(0.045, 0.075, np.abs(P[:, 0])) * (1.0 - frente)
craneo = suave(linea - 0.012, linea + 0.010, P[:, 2]) * suave(1.44, 1.50, P[:, 2])
# La oreja (medida en el cuerpo): lo que sobresale del craneo, que a esa altura mide 0,073 m de ancho.
oreja = np.maximum(suave(0.075, 0.079, np.abs(P[:, 0])) * suave(-0.095, -0.085, P[:, 1]) * (1.0 - suave(-0.025, -0.015, P[:, 1])) * suave(1.595, 1.605, P[:, 2]) * (1.0 - suave(1.705, 1.715, P[:, 2])),
                   mancha(P, (0.084, -0.055, 1.655), (0.022, 0.030, 0.042)))
craneo *= 1.0 - oreja
# Los ojos pintados de la foto asoman por la cuenca (el ojo del juego es una pieza aparte): fuera.
ojos = mancha(P, (0.034, -0.140, 1.681), (0.017, 0.016, 0.0085))
borrar = np.maximum(np.maximum(censura, craneo), 0.95 * ojos)

# El borde del pelo rapado (sienes, patillas) no sigue una linea: en la cabeza, lo que es claramente mas
# oscuro que la frente tambien se borra, con un desenfoque para que el paso sea suave.
color_foto = foto[lleno]
luz0 = color_foto @ np.array([0.2126, 0.7152, 0.0722], np.float32)
frente_piel = mancha(P, (0.0, -0.140, 1.725), (0.040, 0.050, 0.020)) > 0.5
ref = np.median(luz0[frente_piel])
# Solo en una franja junto a la linea del craneo (unos 3 cm): asi no toca ojos, nariz ni boca.
cerca = np.zeros((LADO, LADO), np.float32)
cerca[lleno] = craneo
cerca = borroso(cerca, lleno, 40)[lleno]
cabeza = suave(0.01, 0.06, cerca) * suave(1.50, 1.54, P[:, 2])
# Y las patillas, delante de la oreja, que en algunas fotos bajan mas que la linea.
patilla = suave(0.055, 0.065, np.abs(P[:, 0])) * suave(-0.120, -0.110, P[:, 1]) * (1.0 - suave(-0.065, -0.055, P[:, 1])) * suave(1.60, 1.61, P[:, 2]) * (1.0 - suave(1.73, 1.74, P[:, 2]))
cabeza = np.maximum(cabeza, patilla)
cabeza *= 1.0 - oreja
oscuro = np.zeros((LADO, LADO), np.float32)
# Lo mas oscuro que la frente, y tambien lo mas gris (en la foto oscura, el pelo rapado es mas claro y
# apagado que la piel): la saturacion, comparada con la de la frente.
sat0 = (color_foto.max(axis=1) - color_foto.min(axis=1)) / np.maximum(color_foto.max(axis=1), 1e-4)
sat_ref = np.median(sat0[frente_piel])
oscuro[lleno] = cabeza * np.maximum(suave(0.93, 0.80, luz0 / ref), suave(0.82, 0.65, sat0 / sat_ref))
oscuro = np.clip(borroso(oscuro, lleno, 5)[lleno] * 1.8, 0, 1) * (cabeza > 0.01)
print("pelo rapado por color: %d texeles" % int((oscuro > 0.5).sum()))
borrar = np.maximum(borrar, oscuro)
# La patilla, entera: ahi el pelo es tan corto que el color queda en el limite y el borrado por color deja
# motas (se veia como una mancha delante de la oreja).
patilla_entera = suave(0.058, 0.068, np.abs(P[:, 0])) * suave(-0.125, -0.108, P[:, 1]) * (1.0 - suave(-0.060, -0.050, P[:, 1])) * suave(1.595, 1.615, P[:, 2]) * (1.0 - suave(1.75, 1.76, P[:, 2]))
borrar = np.maximum(borrar, patilla_entera * (1.0 - oreja))

# Detalle: la foto entre su tono medio (sin las zonas borradas), con el color propio suavizado.
limpio = borrar < 0.05
tono = color_foto[limpio].mean(axis=0)
detalle = color_foto / tono
luz = detalle @ np.array([0.2126, 0.7152, 0.0722], np.float32)
detalle = luz[:, None] * (1.0 + COLOR_ZONAS * (detalle / np.maximum(luz[:, None], 1e-4) - 1.0))
# Lo borrado: piel lisa, del detalle medio, con un grano tenue.
img = np.ones((LADO, LADO, 3), np.float32)
img[lleno] = np.where(limpio[:, None], detalle, 1.0)
fondo = np.zeros((LADO, LADO), bool)
fondo[lleno] = limpio
# (Antes: el promedio de alrededor en la textura; a cada lado de una costura de la UV salia distinto y se
# veia la linea. Ahora: detalle neutro con un grano calculado en el cuerpo, que no tiene costuras.)

liso = np.ones((len(P), 3), np.float32) * detalle[limpio].mean(axis=0)
liso *= (1.0 + 0.025 * ruido(P, 300.0, 7) + 0.03 * ruido(P, 40.0, 8))[:, None]
color = detalle * (1 - borrar[:, None]) + liso * borrar[:, None]
color = color * (MEDIA / color.mean())
print("color: minimo %.3f media %.3f recortado %.2f %%" % (color.min(), color.mean(), 100 * (color > 1).mean()))
print("  percentiles de la luz 1/5/25/50/75/95/99:", np.percentile(color.mean(axis=1), [1, 5, 25, 50, 75, 95, 99]).round(3))
print("  por canal:", color.mean(axis=0).round(3), " foto tono:", tono.round(3))

# Relieve: el paso alto de la luz de la foto (lo oscuro, hundido) mas el grano propio.
L = np.zeros((LADO, LADO), np.float32)
L[lleno] = luz * (1 - borrar)
L[lleno] += borrar * luz[limpio].mean()
alto_foto = L - borroso(L, lleno, 6)
alto_foto = np.clip(alto_foto, -0.25, 0.25) * RELIEVE_FOTO
alto_foto[~lleno] = 0
# Pendiente en la imagen (por texel) pasada a metros con el tamano del texel en la piel.
gx = (np.roll(alto_foto, -1, 1) - np.roll(alto_foto, 1, 1)) * 0.5
gy = -(np.roll(alto_foto, -1, 0) - np.roll(alto_foto, 1, 0)) * 0.5  # V crece hacia arriba
texel_u = np.linalg.norm(np.roll(pos, -1, 1) - pos, axis=2)
texel_v = np.linalg.norm(np.roll(pos, -1, 0) - pos, axis=2)
texel_u = np.clip(np.where(texel_u > 0.01, 0.0008, texel_u), 0.0002, 0.003)
texel_v = np.clip(np.where(texel_v > 0.01, 0.0008, texel_v), 0.0002, 0.003)
su_foto = (gx / texel_u)[lleno]
sv_foto = (gy / texel_v)[lleno]

Tu, Tv = tu[lleno], tv[lleno]
paso = 0.0006
h = grano(P)
su = (grano(P + Tu * paso) - h) / paso + su_foto
sv = (grano(P + Tv * paso) - h) / paso + sv_foto
n = np.stack([-su, -sv, np.ones_like(su)], axis=1)
n /= np.linalg.norm(n, axis=1)[:, None]

poro = 1.0 - suave(0.08, 0.40, celdas(P, 420.0, 11))
labios = mancha(P, (0.0, -0.160, 1.6035), (0.030, 0.030, 0.0155))
nariz = mancha(P, (0.0, -0.165, 1.642), (0.028, 0.040, 0.026))
codos = mancha(P, (0.385, 0.020, 1.195), (0.060, 0.075, 0.060))
rodillas = mancha(P, (0.152, -0.085, 0.505), (0.065, 0.065, 0.070))
aspereza = 0.60 + 0.05 * ruido(P, 70.0, 51) + 0.08 * GRANO / 0.3 * poro + 0.25 * np.clip(-alto_foto[lleno] / max(RELIEVE_FOTO, 1e-9), 0, 0.2)
aspereza -= 0.14 * np.clip(nariz + mancha(P, (0.0, -0.140, 1.735), (0.065, 0.050, 0.035)), 0, 1)
aspereza -= 0.20 * suave(0.05, 0.75, labios)
aspereza += 0.14 * np.clip(codos + rodillas, 0, 1)
oclusion = np.clip(1.0 - 1.2 * np.clip(-alto_foto[lleno] / max(RELIEVE_FOTO, 1e-9), 0, 0.25), 0.6, 1.0)
# La oclusion horneada (hornear_oclusion.py): cuencas, pliegues, comisuras, detras de la oreja. Se marca
# algo mas que la de Cycles, que en una cara casi convexa queda muy tenue.
ruta_ao = os.path.join(AQUI, "oclusion_piel.png")
if os.path.exists(ruta_ao):
    ao_img = bpy.data.images.load(ruta_ao)
    assert tuple(ao_img.size) == (LADO, LADO), "oclusion_piel.png no es de %d px" % LADO
    ao_px = np.empty(LADO * LADO * 4, np.float32)
    ao_img.pixels.foreach_get(ao_px)
    ao = np.clip(ao_px.reshape(LADO, LADO, 4)[::-1, :, 0][lleno], 0.0, 1.0)
    oclusion = oclusion * ao ** 2.5
    # Y el color: en los huecos la piel se ve mas oscura tambien con luz directa (la que rebota dentro se
    # pierde). Tras normalizar la media, lo plano queda casi igual y lo hundido, hasta un 35 % mas oscuro.
    color = color * (0.65 + 0.35 * ao ** 1.5)[:, None]
    color = color * (MEDIA / color.mean())
    print("oclusion horneada: media %.3f, minimo %.3f" % (oclusion.mean(), oclusion.min()))
else:
    print("Aviso: sin oclusion_piel.png (hornear_oclusion.py): la piel va sin oclusion")
# Las zonas de color de una cara real, que la foto (tenida a un solo tono por el editor) trae muy apagadas:
# mas sangre en mejillas, nariz, orejas y labios; un velo azulado donde crece la barba y bajo los ojos; y la
# frente algo mas amarilla. Son factores por canal (el editor multiplica el tono), suaves y con ruido grande
# para que no parezcan maquillaje.
def tinte(peso, rgb):
    return 1.0 + peso[:, None] * (np.array(rgb, np.float32) - 1.0)


varia = 0.8 + 0.4 * ruido(P, 25.0, 61)
mejillas = mancha(P, (0.046, -0.128, 1.632), (0.026, 0.030, 0.024))
orejas = mancha(P, (0.084, -0.055, 1.655), (0.020, 0.030, 0.040))
punta_nariz = mancha(P, (0.0, -0.170, 1.640), (0.016, 0.025, 0.016))
barba = np.clip(mancha(P, (0.0, -0.150, 1.585), (0.050, 0.050, 0.040)) + mancha(P, (0.040, -0.120, 1.595), (0.025, 0.040, 0.035)), 0, 1)
barba *= 1.0 - suave(0.05, 0.6, labios)
ojeras = mancha(P, (0.034, -0.146, 1.664), (0.018, 0.016, 0.009))
frente_amarilla = mancha(P, (0.0, -0.135, 1.730), (0.060, 0.050, 0.035))
color = color * tinte(np.clip(mejillas * varia, 0, 1), (1.10, 0.93, 0.92))
color = color * tinte(np.clip((orejas + punta_nariz) * varia, 0, 1), (1.09, 0.93, 0.93))
color = color * tinte(suave(0.05, 0.75, labios), (1.08, 0.90, 0.94))
color = color * tinte(barba * varia, (0.95, 0.97, 1.03))
color = color * tinte(ojeras, (0.93, 0.91, 0.97))
color = color * tinte(frente_amarilla * varia, (1.02, 1.01, 0.94))
color = color * (MEDIA / color.mean())

# Brillo: la zona T (frente, nariz, barbilla) y los labios brillan; mejillas y cuello son mas mates.
aspereza += 0.08 * mejillas - 0.08 * mancha(P, (0.0, -0.150, 1.575), (0.025, 0.030, 0.020)) - 0.06 * frente_amarilla
orm = np.stack([oclusion, np.clip(aspereza, 0.05, 1.0), np.zeros_like(aspereza)], axis=1)


def guardar(nombre, valores, fondo_color, alfa=None):
    img = np.empty((LADO, LADO, 3), np.float32)
    img[:] = fondo_color
    img[lleno] = valores
    img = extender(img, lleno, 12)
    if alfa is not None:
        img = np.concatenate([img, np.full((LADO, LADO, 1), alfa, np.float32)], axis=2)
    png(os.path.join(DESTINO, nombre), np.clip(img * 255 + 0.5, 0, 255).astype(np.uint8))
    print("escrito", nombre)


guardar("piel_color_%s.png" % SALIDA if SALIDA else "piel_color.png", color, (MEDIA, MEDIA, MEDIA))
guardar("piel_normal.png", n * 0.5 + 0.5, (0.5, 0.5, 1.0))
# Alfa 0: es piel (mesh.hlsl la sombrea como piel: luz que se cuela bajo ella y sin desgaste de chapa).
guardar("piel_orm.png", orm, (1.0, 0.60, 0.0), alfa=0.0)
# Para revisar: lo que se ha borrado (rojo) sobre la foto, en la carpeta temporal de Blender.
rev = foto.copy()
m = np.zeros((LADO, LADO), np.float32)
m[lleno] = borrar
rev = rev * (1 - 0.6 * m[..., None]) + np.array([0.9, 0.1, 0.1], np.float32) * 0.6 * m[..., None]
png(os.path.join(bpy.app.tempdir or AQUI, "_revision_borrado.png"), np.clip(rev[::2, ::2] * 255 + 0.5, 0, 255).astype(np.uint8))
