# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# construir_craneos.py - Estructura craneal de cada raza, como forma de la cabeza, para esculpir.
#
#   blender --background avatar.blend --python construir_craneos.py
#
# Va despues de construir_razas.py y sustituye sus hocicos. Cada forma "craneo_<raza>" mueve la
# cabeza del humano de MPFB hacia las proporciones del craneo de ese animal: largo y anchura del
# hocico, mandibula, pomulos, frente, arcos de las cejas y caida del craneo. Es una base lisa: el
# detalle se esculpe a mano encima (ver LEEME.md, "Esculpir las razas"). Si ya se ha esculpido una
# forma, este script no la toca: solo crea las que faltan (o todas con REHACER = True).

import math

import bpy

REHACER = False

cuerpo = bpy.data.objects["cuerpo"]
me = cuerpo.data
basis = me.shape_keys.key_blocks["Basis"]
P = [k.co.copy() for k in basis.data]
ALTO = max(p.z for p in P)

# --- Puntos de la cara -----------------------------------------------------------------------
cab = [p for p in P if p.z > 0.875 * ALTO]
nariz = min((p for p in cab if abs(p.x) < 0.01), key=lambda p: p.y)
ojo_z = nariz.z + 0.037
frente_cara = [p for p in P if abs(p.x) < 0.008 and p.z > 0.83 * ALTO]
menton = min((p for p in frente_cara if p.y < nariz.y + 0.06), key=lambda p: p.z)
boca_z = nariz.z - 0.032
tope = max(p.z for p in cab)
fondo = nariz.y + 0.115  # hasta donde llega la cara por los lados (las orejas quedan detras)
print("nariz", nariz, "ojos", ojo_z, "menton", menton, "tope", tope)


def suave(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def ventana(z, z0, z1, borde):
    """1 entre z0 y z1, cayendo suave en borde a cada lado."""
    return suave((z - (z0 - borde)) / borde) * suave(((z1 + borde) - z) / borde)


def craneo(largo=0.0, ancho=0.03, mandibula=0.8, puente=0.6, estrecha=0.15, pomulos=0.0, nariz_atras=0.0,
           labios_atras=0.0, cejas=0.0, aplana_craneo=0.0, frente_alta=0.0, plano=0.0):
    """Una estructura craneal: cifras en metros (largo, cejas...) o fracciones (estrecha, aplana...).

    largo: cuanto avanza la punta del hocico. ancho: media anchura del hocico. mandibula: que parte
    de ese largo sigue la mandibula (1 = tanto como la nariz). puente: cuanto sube el hocico hacia la
    frente, entre los ojos (el «stop» de los perros). estrecha: cuanto se estrecha el hocico.
    pomulos: ensancha los pomulos. nariz_atras / labios_atras: aplanan la nariz y la boca (felinos,
    aves). cejas: adelanta los arcos de las cejas. aplana_craneo: baja la boveda. frente_alta: la sube.
    plano: aplana el hocico de arriba abajo (saurios)."""

    def f(p):
        if p.z < 0.83 * ALTO:
            return p.copy()
        q = p.copy()
        delante = suave((fondo - p.y) / (fondo - nariz.y))  # 1 en la punta, 0 en los lados de la cara
        lado = math.exp(-(p.x / ancho) ** 2)                # 1 en el centro, cae hacia los lados
        # Hocico: desde la barbilla hasta debajo de los ojos, mas cuanto mas adelante.
        alto = ventana(p.z, menton.z + 0.01, ojo_z - 0.018, 0.022)
        abajo = 1.0 - (1.0 - mandibula) * suave((boca_z + 0.005 - p.z) / 0.03)  # la mandibula avanza menos
        e = delante ** 1.3 * lado * alto * abajo
        # Puente: el hocico sube entre los ojos hasta la frente.
        e += puente * delante ** 1.5 * math.exp(-(p.x / (ancho * 0.55)) ** 2) * ventana(p.z, ojo_z - 0.02, ojo_z + 0.012, 0.02) * (1 - alto)
        q.y -= largo * e
        q.x *= 1.0 - estrecha * e
        if plano:
            q.z += (nariz.z - 0.012 - q.z) * plano * e
        # Pomulos: hacia fuera, a la altura de la nariz y a los lados.
        if pomulos:
            q.x *= 1.0 + pomulos * ventana(p.z, nariz.z - 0.015, nariz.z + 0.02, 0.02) * suave((abs(p.x) - 0.025) / 0.03) * delante
        # Nariz y labios hacia atras (cara plana).
        if nariz_atras:
            q.y += nariz_atras * math.exp(-(p.x / 0.018) ** 2) * ventana(p.z, nariz.z - 0.012, nariz.z + 0.02, 0.012) * delante ** 2
        if labios_atras:
            q.y += labios_atras * math.exp(-(p.x / 0.03) ** 2) * ventana(p.z, menton.z + 0.015, nariz.z - 0.014, 0.012) * delante ** 2
        # Arcos de las cejas.
        if cejas:
            q.y -= cejas * ventana(p.z, ojo_z + 0.01, ojo_z + 0.025, 0.012) * suave((0.055 - abs(p.x)) / 0.02) * delante
        # Boveda del craneo: por encima de las cejas.
        sobre = suave((p.z - (ojo_z + 0.02)) / 0.05)
        if aplana_craneo:
            q.z -= (p.z - (ojo_z + 0.02)) * aplana_craneo * sobre
        if frente_alta:
            q.z += frente_alta * sobre * delante
        return q
    return f


CRANEOS = {
    # Cara corta y ancha, pomulos marcados, nariz y boca planas, frente redonda.
    "craneo_felino": craneo(largo=0.022, ancho=0.03, mandibula=0.5, puente=0.25, estrecha=0.05, pomulos=0.10, nariz_atras=0.006, labios_atras=0.004),
    # Hocico largo y estrecho, con «stop» marcado y la mandibula siguiendolo.
    "craneo_canido": craneo(largo=0.075, ancho=0.028, mandibula=0.85, puente=0.55, estrecha=0.30, cejas=0.006),
    # Craneo plano, hocico ancho, largo y aplanado, arcos sobre los ojos.
    "craneo_saurio": craneo(largo=0.085, ancho=0.04, mandibula=0.95, puente=0.7, estrecha=0.15, cejas=0.012, aplana_craneo=0.35, plano=0.45),
    # Hocico largo y fino, frente alta.
    "craneo_cervido": craneo(largo=0.07, ancho=0.024, mandibula=0.75, puente=0.65, estrecha=0.35, frente_alta=0.012),
    # Hocico corto y redondeado, mejillas llenas.
    "craneo_leporido": craneo(largo=0.028, ancho=0.033, mandibula=0.55, puente=0.35, estrecha=0.0, pomulos=0.08),
    # Cara corta y frente alta: el pico (pieza aparte) sale de aqui; nariz y boca hacia atras.
    "craneo_aviar": craneo(largo=0.0, ancho=0.03, nariz_atras=0.012, labios_atras=0.012, frente_alta=0.01),
}

# Fuera los hocicos de antes (construir_razas.py): los sustituyen estas formas.
for k in list(me.shape_keys.key_blocks):
    if k.name.startswith("hocico_"):
        cuerpo.shape_key_remove(k)

for nombre, f in CRANEOS.items():
    k = me.shape_keys.key_blocks.get(nombre)
    if k and not REHACER:
        print("ya existe (esculpida o no), no se toca:", nombre)
        continue
    if not k:
        k = cuerpo.shape_key_add(name=nombre, from_mix=False)
    for i, p in enumerate(P):
        k.data[i].co = f(p)
    k.value = 0.0
    k.slider_min, k.slider_max = 0.0, 1.0

# --- Listo para esculpir ----------------------------------------------------------------------
me.use_mirror_x = True                    # simetria en X al esculpir
me.use_mirror_vertex_groups = True
cuerpo.use_shape_key_edit_mode = True     # ver la forma activa tambien al editar
cuerpo.show_only_shape_key = False
idx = list(me.shape_keys.key_blocks.keys()).index("craneo_felino")
cuerpo.active_shape_key_index = idx
me.shape_keys.key_blocks["craneo_felino"].value = 1.0
for ob in bpy.data.objects:
    if ob.type == "MESH" and ob is not cuerpo:
        ob.hide_set(True)
cuerpo.hide_set(False)
bpy.context.view_layer.objects.active = cuerpo
cuerpo.select_set(True)
bpy.ops.wm.save_mainfile()
print("Craneos:", [k.name for k in me.shape_keys.key_blocks if k.name.startswith("craneo_")])
