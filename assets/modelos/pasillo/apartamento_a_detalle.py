# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Detalle del apartamento A: muebles, cocina, bano, puertas, carpinteria del ventanal y luces.
# Lo ejecuta apartamento_a.py despues de levantar la envolvente (usa sus colecciones, materiales y medidas).
import math
import bmesh
from mathutils import Matrix

TELA = mat("apto_tela_sofa", (0.90, 0.74, 0.63), 0.9)
METAL = mat("apto_metal_oscuro", (0.12, 0.12, 0.13), 0.35)
ENCIMERA = mat("apto_encimera", (0.93, 0.92, 0.89), 0.25)
FRENTE = mat("apto_frente_cocina", (0.96, 0.93, 0.88), 0.4)
CERAMICA = mat("apto_ceramica", (0.97, 0.97, 0.97), 0.15)
ALFOMBRA = mat("apto_alfombra", (0.62, 0.55, 0.50), 1.0)
COLCHON = mat("apto_colchon", (0.95, 0.94, 0.92), 0.8)
MANTA = mat("apto_manta", (0.70, 0.36, 0.24), 0.9)
LUZ = mat("apto_luz", (1.0, 0.88, 0.72), 0.5, 6.0)
VIDRIO = BARANDA
PLANTA = HOJA


def bloque(nombre, x0, x1, y0, y1, z0, z1, m, bisel=0.015, c=None, liso=False):
    """Caja con aristas redondeadas (bisel en metros)."""
    bm = bmesh.new()
    g = bmesh.ops.create_cube(bm, size=1.0)["verts"]
    for v in g:
        v.co.x = (x0 + x1) / 2 + v.co.x * (x1 - x0)
        v.co.y = (y0 + y1) / 2 + v.co.y * (y1 - y0)
        v.co.z = (z0 + z1) / 2 + v.co.z * (z1 - z0)
    b = min(bisel, (x1 - x0) / 2.1, (y1 - y0) / 2.1, (z1 - z0) / 2.1)
    if b > 0.001:
        bmesh.ops.bevel(bm, geom=list(bm.verts) + list(bm.edges), offset=b, segments=3 if liso else 2, affect="EDGES")
    o = malla(nombre, bm, m, c)
    if liso:
        for p in o.data.polygons:
            p.use_smooth = True
    return o


def cilindro(nombre, x, y, z0, z1, r, m, ejes="z", seg=16, c=None):
    bm = bmesh.new()
    rot = {"z": Matrix.Identity(4), "x": Matrix.Rotation(math.pi / 2, 4, "Y"), "y": Matrix.Rotation(math.pi / 2, 4, "X")}[ejes]
    if ejes == "z":
        t = (x, y, (z0 + z1) / 2)
    elif ejes == "x":
        t = ((z0 + z1) / 2, y, x)                 # en eje x: z0..z1 son las x, (y, x) es (y, z)
    else:
        t = (x, (z0 + z1) / 2, y)                 # en eje y: (x, y) es (x, z)
    bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r, radius2=r, depth=abs(z1 - z0),
                          matrix=Matrix.Translation(t) @ rot)
    o = malla(nombre, bm, m, c)
    for p in o.data.polygons:
        p.use_smooth = True
    return o


def patas(nombre, x0, x1, y0, y1, z1, r=0.025, m=None, d=0.06):
    for i, (x, y) in enumerate(((x0 + d, y0 + d), (x1 - d, y0 + d), (x0 + d, y1 - d), (x1 - d, y1 - d))):
        cilindro("%s_pata%d" % (nombre, i), x, y, 0 if z1 < 3 else ALTA, z1, r, m or MADERA, seg=10)


# ---------------- ventanal: carpinteria fina, travesano a la cota de la entreplanta y persiana enrollable ----------------
for i, x in enumerate((0.8, 3.6, 6.4, 9.2)):
    bloque("ventanal_montante_%d" % i, x - 0.04, x + 0.04, -0.22, -0.12, 0.1, 4.0, METAL, 0.01)
for i, z in enumerate((0.1, 3.0, 4.0)):
    bloque("ventanal_travesano_%d" % i, 0.8, 9.2, -0.22, -0.12, z - 0.04, z + 0.04, METAL, 0.01)
bloque("persiana_cajon", 0.6, 9.4, -0.2, 0.12, 4.05, 4.32, MADERA, 0.02)
bloque("ventanal_poyete", 0.6, 9.4, -0.2, 0.35, 0.0, 0.12, MADERA, 0.01)

# ---------------- sala ----------------
bloque("alfombra", 1.4, 5.8, 1.4, 5.9, 0.0, 0.015, ALFOMBRA, 0.005)
# sofa en L: zocalo de madera, asientos, respaldos y brazos acolchados
bloque("sofa_zocalo", 1.0, 5.0, 4.5, 5.4, 0.0, 0.12, MADERA, 0.01)
bloque("sofa_zocalo_l", 1.0, 1.9, 2.0, 4.5, 0.0, 0.12, MADERA, 0.01)
bloque("sofa_base", 1.0, 5.0, 4.5, 5.4, 0.12, 0.36, TELA, 0.04, liso=True)
bloque("sofa_base_l", 1.0, 1.9, 2.0, 4.5, 0.12, 0.36, TELA, 0.04, liso=True)
for i in range(3):                                   # asientos del tramo largo
    x = 1.9 + i * 1.03
    bloque("sofa_asiento_%d" % i, x + 0.01, x + 1.02, 4.5, 5.15, 0.36, 0.5, TELA, 0.06, liso=True)
    bloque("sofa_respaldo_%d" % i, x + 0.02, x + 1.01, 5.12, 5.38, 0.4, 0.9, TELA, 0.08, liso=True)
for i in range(3):                                   # chaise del tramo corto, incluida la esquina
    y = 2.0 + i * 0.95
    bloque("sofa_l_asiento_%d" % i, 1.25, 1.9, y + 0.01, y + 0.94, 0.36, 0.5, TELA, 0.06, liso=True)
bloque("sofa_esquina_asiento", 1.25, 1.9, 4.86, 5.15, 0.36, 0.5, TELA, 0.06, liso=True)
bloque("sofa_l_respaldo", 1.02, 1.28, 2.0, 5.38, 0.4, 0.9, TELA, 0.08, liso=True)
bloque("sofa_brazo", 4.82, 5.02, 4.5, 5.4, 0.36, 0.68, TELA, 0.08, liso=True)
bloque("sofa_brazo_l", 1.0, 1.9, 1.98, 2.18, 0.36, 0.68, TELA, 0.08, liso=True)
for i, (x, y, rz) in enumerate(((2.3, 5.05, 0), (4.3, 5.05, 0), (1.45, 2.6, 1))):
    cx = bloque("sofa_cojin_%d" % i, -0.24, 0.24, -0.07, 0.07, -0.22, 0.22, COJIN, 0.07, liso=True)
    cx.location = (x, y, 0.72)
    cx.rotation_euler = (0.25 if not rz else 0, -0.25 if rz else 0, math.pi / 2 if rz else 0)
# mesa baja de madera con balda
bloque("mesa_baja_tapa", 2.6, 4.2, 2.6, 3.6, 0.36, 0.42, MADERA, 0.02)
bloque("mesa_baja_balda", 2.7, 4.1, 2.7, 3.5, 0.1, 0.13, MADERA, 0.01)
patas("mesa_baja", 2.6, 4.2, 2.6, 3.6, 0.36, 0.022)
bloque("mesa_baja_libro", 2.9, 3.3, 2.85, 3.15, 0.42, 0.46, MANTA, 0.005)
# mueble bajo bajo el ventanal y maceta grande junto a la escalera
bloque("sala_aparador", 5.6, 8.4, 0.35, 0.8, 0.12, 0.6, MADERA, 0.02)
cilindro("maceta", 7.0, 1.4, 0.0, 0.55, 0.24, CERAMICA)
for i in range(7):
    a = i * 0.9
    h = bloque("maceta_hoja_%d" % i, -0.05, 0.05, -0.02, 0.02, 0.0, 0.9, PLANTA, 0.01)
    h.location = (7.0, 1.4, 0.5)
    h.rotation_euler = (0.35 + (i % 3) * 0.12, 0, a)
# lamparas lineales del techo de la sala (doble altura) y de pie junto al sofa
for i, y in enumerate((2.0, 4.5, 7.0)):
    bloque("sala_lampara_%d" % i, 1.5, 8.0, y - 0.05, y + 0.05, H - 0.08, H - 0.02, LUZ, 0.01, techo_col)
cilindro("lampara_pie_poste", 5.4, 5.6, 0.0, 1.55, 0.015, METAL)
cilindro("lampara_pie_base", 5.4, 5.6, 0.0, 0.03, 0.16, METAL)
cilindro("lampara_pie_pantalla", 5.4, 5.6, 1.4, 1.7, 0.2, LUZ)

# ---------------- escalera: peldanos gruesos de madera y zanca metalica ----------------
PASOS = 16
for i in range(PASOS):
    z = ALTA - (i + 1) * ALTA / PASOS
    y = 9.5 - (i + 1) * (5.5 / PASOS)
    bloque("peldano_%02d" % i, 8.87, 9.95, y - 0.02, y + 5.5 / PASOS + 0.02, z - 0.03, z + 0.03, MADERA, 0.008)
zanca = bloque("escalera_zanca", -0.04, 0.04, -3.1, 3.1, -0.08, 0.08, METAL, 0.005)
zanca.location = (9.95 - 0.04, 9.5 - 2.75, ALTA / 2 - 0.05)
zanca.rotation_euler = (math.atan2(ALTA, 5.5), 0, 0)
bloque("pasamanos", 9.86, 9.92, 3.6, 9.5, 0.0, 0.04, MADERA, 0.015).location = (0, 0, 0)

# ---------------- cocina-comedor (bajo la entreplanta, techo a 2,75 m) ----------------
TE = ALTA - LOSA
for i in range(7):                                   # modulos bajos de 0,6 m con zocalo, frente y tirador
    y = 11.5 + i * 0.6
    bloque("cocina_bajo_%d" % i, 0.05, 0.62, y + 0.005, y + 0.595, 0.1, 0.88, FRENTE, 0.006)
    bloque("cocina_tirador_%d" % i, 0.62, 0.64, y + 0.15, y + 0.45, 0.8, 0.82, METAL, 0.005)
    bloque("cocina_alto_%d" % i, 0.05, 0.4, y + 0.005, y + 0.595, 1.6, 2.4, FRENTE, 0.006)
    bloque("cocina_alto_tirador_%d" % i, 0.4, 0.42, y + 0.25, y + 0.35, 1.62, 1.64, METAL, 0.005)
bloque("cocina_zocalo", 0.1, 0.58, 11.5, 15.7, 0.0, 0.1, MADERA, 0.0)
bloque("cocina_encimera", 0.0, 0.68, 11.48, 15.72, 0.88, 0.92, ENCIMERA, 0.008)
bloque("cocina_fregadero", 0.12, 0.52, 12.2, 12.9, 0.80, 0.921, METAL, 0.02)
cilindro("cocina_grifo", 0.08, 12.55, 0.92, 1.2, 0.012, METAL)
bloque("cocina_placa", 0.1, 0.56, 14.0, 14.8, 0.92, 0.93, METAL, 0.005)
for i, (dy, dx) in enumerate(((0.2, 0.2), (0.6, 0.2), (0.2, 0.44), (0.6, 0.44))):
    cilindro("cocina_fuego_%d" % i, 0.1 + dx, 14.0 + dy, 0.93, 0.932, 0.08, LUZ, seg=20)
bloque("cocina_campana", 0.0, 0.5, 14.05, 14.75, 2.3, TE, METAL, 0.01)
bloque("cocina_luz_bajo_alto", 0.36, 0.4, 11.55, 15.65, 1.57, 1.6, LUZ, 0.0)
# isla con encimera volada y tres taburetes
bloque("isla_cuerpo", 3.05, 5.95, 13.2, 13.95, 0.1, 0.88, FRENTE, 0.01)
bloque("isla_zocalo", 3.1, 5.9, 13.25, 13.9, 0.0, 0.1, MADERA, 0.0)
bloque("isla_encimera", 3.0, 6.0, 12.85, 14.0, 0.88, 0.93, ENCIMERA, 0.01)
for i, x in enumerate((3.6, 4.5, 5.4)):
    cilindro("taburete_%d_asiento" % i, x, 12.5, 0.7, 0.76, 0.18, COJIN)
    cilindro("taburete_%d_poste" % i, x, 12.5, 0.05, 0.7, 0.025, METAL)
    cilindro("taburete_%d_base" % i, x, 12.5, 0.0, 0.05, 0.2, METAL)
# mesa de comedor de madera maciza y seis sillas acolchadas
bloque("comedor_tapa", 1.5, 4.5, 10.0, 11.2, 0.72, 0.76, MADERA, 0.015)
patas("comedor", 1.5, 4.5, 10.0, 11.2, 0.72, 0.03, d=0.12)
for i, (x, y, lado) in enumerate([(x, 9.55, -1) for x in (2.0, 3.0, 4.0)] + [(x, 11.65, 1) for x in (2.0, 3.0, 4.0)]):
    bloque("silla_%d_asiento" % i, x - 0.22, x + 0.22, y - 0.21, y + 0.21, 0.42, 0.48, COJIN, 0.03, liso=True)
    yr = y + lado * 0.2
    bloque("silla_%d_respaldo" % i, x - 0.21, x + 0.21, yr - 0.03, yr + 0.03, 0.5, 0.9, COJIN, 0.025, liso=True)
    patas("silla_%d" % i, x - 0.21, x + 0.21, y - 0.2, y + 0.2, 0.42, 0.014, d=0.03)
for i, y in enumerate((10.3, 10.9)):
    cilindro("comedor_lampara_%d" % i, 3.0, y, TE - 0.6, TE - 0.45, 0.17, LUZ)
    cilindro("comedor_cable_%d" % i, 3.0, y, TE - 0.45, TE, 0.004, METAL)
for i, (x, y) in enumerate(((2.0, 13.5), (7.0, 12.0), (7.0, 15.0), (5.0, 10.6))):
    cilindro("downlight_%d" % i, x, y, TE - 0.01, TE, 0.07, LUZ)

# ---------------- servicios planta baja: aseo, despensa, lavanderia y multiuso ----------------
bloque("aseo_inodoro", 0.3, 0.75, 18.6, 19.0, 0.0, 0.42, CERAMICA, 0.08, liso=True)
bloque("aseo_cisterna", 0.05, 0.25, 18.55, 19.05, 0.42, 0.85, CERAMICA, 0.04, liso=True)
bloque("aseo_lavabo", 0.05, 0.5, 20.6, 21.3, 0.8, 0.88, CERAMICA, 0.03, liso=True)
bloque("aseo_espejo", 0.03, 0.05, 20.65, 21.25, 1.1, 1.8, VIDRIO, 0.0)
for i in range(4):
    bloque("despensa_balda_%d" % i, 4.1, 9.9, 16.1, 16.5, 0.4 + i * 0.5, 0.43 + i * 0.5, MADERA, 0.005)
bloque("lavadora_cuerpo", 6.0, 6.6, 21.25, 21.9, 0.0, 0.85, CERAMICA, 0.02)
cilindro("lavadora_puerta", 6.3, 0.45, 21.24, 21.25, 0.17, VIDRIO, ejes="y")
bloque("secadora_cuerpo", 6.7, 7.3, 21.25, 21.9, 0.0, 0.85, CERAMICA, 0.02)
bloque("lavanderia_encimera", 5.9, 9.9, 21.2, 21.94, 0.85, 0.89, MADERA, 0.008)
bloque("multiuso_banco", 1.0, 3.0, 26.0, 28.0, 0.0, 0.12, MADERA, 0.01)
bloque("multiuso_colchoneta", 1.05, 2.95, 26.05, 27.95, 0.12, 0.45, COJIN, 0.06, liso=True)
bloque("multiuso_estanteria", 6.0, 9.9, 29.6, 29.94, 0.0, 2.2, MADERA, 0.01)
for i in range(4):
    bloque("multiuso_estante_%d" % i, 6.05, 9.85, 29.55, 29.94, 0.45 + i * 0.5, 0.48 + i * 0.5, MADERA, 0.005)

# ---------------- planta alta ----------------
Z1 = ALTA
bloque("entreplanta_tarima", 0, 8.74, 8.06, 30, Z1, Z1 + 0.012, MADERA, 0.0)
bloque("pasillo_tarima", 8.86, 10, 9.5, 30, Z1, Z1 + 0.012, MADERA, 0.0)
# puertas de las habitaciones: hoja de madera, marco y manilla (en la pared del pasillo X = 8,8)
for i, (a, b) in enumerate(((10.5, 11.4), (15.0, 15.9), (20.0, 20.9))):
    bloque("puerta_hab_%d" % i, 8.78, 8.82, a + 0.02, b - 0.02, Z1, Z1 + 2.08, MADERA, 0.005)
    bloque("puerta_hab_%d_marco_a" % i, 8.72, 8.88, a - 0.06, a, Z1, Z1 + 2.16, FRENTE, 0.005)
    bloque("puerta_hab_%d_marco_b" % i, 8.72, 8.88, b, b + 0.06, Z1, Z1 + 2.16, FRENTE, 0.005)
    bloque("puerta_hab_%d_marco_c" % i, 8.72, 8.88, a - 0.06, b + 0.06, Z1 + 2.1, Z1 + 2.16, FRENTE, 0.005)
    cilindro("puerta_hab_%d_manilla" % i, Z1 + 1.0, b - 0.1, 8.82, 8.94, 0.012, METAL, ejes="x", seg=8)
# estudio: mesa, silla, estanteria y flexo
bloque("estudio_tapa", 0.3, 3.3, 9.0, 9.8, Z1 + 0.72, Z1 + 0.76, MADERA, 0.01)
bloque("estudio_cajonera", 2.8, 3.25, 9.05, 9.75, Z1, Z1 + 0.72, FRENTE, 0.01)
patas("estudio", 0.3, 1.0, 9.0, 9.8, Z1 + 0.72, 0.02)
bloque("estudio_pantalla", 1.2, 2.2, 9.6, 9.63, Z1 + 0.9, Z1 + 1.5, METAL, 0.005)
bloque("estudio_silla", 1.4, 1.95, 8.35, 8.85, Z1 + 0.42, Z1 + 0.5, COJIN, 0.04, liso=True)
cilindro("estudio_silla_poste", 1.67, 8.6, Z1, Z1 + 0.42, 0.025, METAL)
bloque("estudio_estanteria", 0.05, 0.4, 10.0, 12.9, Z1, Z1 + 2.2, MADERA, 0.01)
# dormitorio 2: cama con cabecero en X = 0, mesilla y lampara
bloque("dorm2_somier", 0.15, 2.25, 14.6, 16.5, Z1, Z1 + 0.3, MADERA, 0.02)
bloque("dorm2_colchon", 0.2, 2.2, 14.65, 16.45, Z1 + 0.3, Z1 + 0.52, COLCHON, 0.05, liso=True)
bloque("dorm2_manta", 0.9, 2.25, 14.6, 16.5, Z1 + 0.5, Z1 + 0.56, MANTA, 0.03, liso=True)
bloque("dorm2_almohada", 0.25, 0.7, 14.8, 16.3, Z1 + 0.52, Z1 + 0.66, COLCHON, 0.06, liso=True)
bloque("dorm2_mesilla", 0.1, 0.55, 16.6, 17.05, Z1, Z1 + 0.5, MADERA, 0.015)
cilindro("dorm2_lampara", 0.32, 16.82, Z1 + 0.5, Z1 + 0.75, 0.1, LUZ)
bloque("dorm2_armario", 6.6, 8.7, 17.2, 18.9, Z1, Z1 + 2.3, FRENTE, 0.01)
# dormitorio principal: cama doble con cabecero acolchado en Y = 19, dos mesillas, banco a los pies
bloque("principal_somier", 4.55, 6.55, 19.1, 21.25, Z1, Z1 + 0.3, MADERA, 0.02)
bloque("principal_colchon", 4.6, 6.5, 19.15, 21.2, Z1 + 0.3, Z1 + 0.54, COLCHON, 0.05, liso=True)
bloque("principal_manta", 4.55, 6.55, 20.0, 21.25, Z1 + 0.52, Z1 + 0.58, MANTA, 0.03, liso=True)
for i, x in enumerate((5.05, 6.05)):
    bloque("principal_almohada_%d" % i, x - 0.4, x + 0.4, 19.2, 19.6, Z1 + 0.54, Z1 + 0.7, COLCHON, 0.06, liso=True)
for i, x in enumerate((3.8, 6.85)):
    bloque("principal_mesilla_%d" % i, x, x + 0.45, 19.1, 19.55, Z1, Z1 + 0.5, MADERA, 0.015)
    cilindro("principal_lampara_%d" % i, x + 0.22, 19.32, Z1 + 0.5, Z1 + 0.75, 0.1, LUZ)
bloque("principal_banco", 4.7, 6.4, 21.4, 21.8, Z1, Z1 + 0.45, COJIN, 0.05, liso=True)
bloque("principal_armario", 6.9, 8.7, 22.5, 25.9, Z1, Z1 + 2.3, FRENTE, 0.01)
# bano: ducha con mampara, lavabo con espejo, inodoro
bloque("bano_plato", 0.15, 1.6, 19.15, 20.6, Z1, Z1 + 0.06, CERAMICA, 0.02)
bloque("bano_mampara", 1.6, 1.62, 19.15, 20.6, Z1 + 0.06, Z1 + 2.0, VIDRIO, 0.0)
cilindro("bano_rociador", 0.4, 19.9, Z1 + 2.1, Z1 + 2.12, 0.12, METAL)
bloque("bano_mueble_lavabo", 0.05, 0.55, 22.9, 24.3, Z1 + 0.35, Z1 + 0.85, MADERA, 0.015)
bloque("bano_lavabo", 0.08, 0.5, 23.2, 24.0, Z1 + 0.85, Z1 + 0.92, CERAMICA, 0.03, liso=True)
bloque("bano_espejo", 0.03, 0.05, 22.95, 24.25, Z1 + 1.1, Z1 + 1.9, VIDRIO, 0.0)
bloque("bano_inodoro", 0.3, 0.75, 25.0, 25.4, Z1, Z1 + 0.42, CERAMICA, 0.08, liso=True)
bloque("bano_cisterna", 0.05, 0.25, 24.95, 25.45, Z1 + 0.42, Z1 + 0.85, CERAMICA, 0.04, liso=True)
# recibidor: armario empotrado, banco y perchero
bloque("recibidor_armario", 0.05, 0.7, 26.4, 29.6, Z1, Z1 + 2.3, FRENTE, 0.01)
bloque("recibidor_banco", 7.6, 8.7, 28.6, 29.9, Z1, Z1 + 0.45, COJIN, 0.05, liso=True)
for i, y in enumerate((26.6, 27.2, 27.8)):
    cilindro("recibidor_percha_%d" % i, Z1 + 1.7, y, 8.5, 8.7, 0.015, METAL, ejes="x", seg=8)
# luces del pasillo superior y de las habitaciones
for i, y in enumerate((11.0, 15.5, 20.5, 24.0, 28.0)):
    cilindro("pasillo_luz_%d" % i, 9.4, y, H - 0.01, H, 0.07, LUZ, c=techo_col)
for i, (x, y) in enumerate(((2.0, 10.6), (4.4, 16.0), (5.5, 22.5), (1.6, 22.5), (4.4, 28.0))):
    cilindro("hab_luz_%d" % i, x, y, H - 0.06, H - 0.03, 0.22, LUZ, c=techo_col)

# ---------------- acolchado plano de seguridad en paredes y techos de las habitaciones ----------------
# Distinto de los cojines: paneles finos (3 cm) y grandes, con junta estrecha, como un tapizado continuo.
PLANO = mat("apto_acolchado_plano", (0.95, 0.84, 0.75), 0.85)
_bm_plano = bmesh.new()


def _panel(cx, cy, cz, sx, sy, sz):
    g = bmesh.ops.create_cube(_bm_plano, size=1.0)["verts"]
    for v in g:
        v.co.x, v.co.y, v.co.z = cx + v.co.x * sx, cy + v.co.y * sy, cz + v.co.z * sz


def acolchar(eje, fijo, lado, a0, a1, z0, z1, huecos=(), tam=1.0, fondo=0.03, junta=0.012):
    """Pared de X = fijo (eje 'x') o Y = fijo (eje 'y'), o techo (eje 'z': fijo = cota, a = X, z = Y)."""
    tramos, a = [], a0
    for h0, h1 in huecos:                      # puertas: tramo partido y panel sobre el dintel
        tramos.append((a, h0, z0, z1))
        tramos.append((h0, h1, Z1 + 2.1, z1))
        a = h1
    tramos.append((a, a1, z0, z1))
    for t0, t1, u0, u1 in tramos:
        if t1 - t0 < 0.05 or u1 - u0 < 0.05:
            continue
        na, nu = max(1, round((t1 - t0) / tam)), max(1, round((u1 - u0) / tam))
        da, du = (t1 - t0) / na, (u1 - u0) / nu
        for i in range(na):
            for j in range(nu):
                ca, cu = t0 + (i + 0.5) * da, u0 + (j + 0.5) * du
                sa, su = da - junta, du - junta
                c = fijo + lado * fondo / 2
                if eje == "x":
                    _panel(c, ca, cu, fondo, sa, su)
                elif eje == "y":
                    _panel(ca, c, cu, sa, fondo, su)
                else:
                    _panel(ca, cu, c, sa, su, fondo)


E = 0.06                                         # medio grosor de los tabiques
ZT = H                                           # cara inferior del techo
# (x0, x1, y0, y1, huecos en X = x0, en X = x1, en Y = y0, en Y = y1, altura de arranque en Y = y0)
habitaciones = {
    "estudio":   (0.0, 8.8 - E, 8.06 + E, 13 - E, (), [(10.5, 11.4)], (), (), 1.0),   # se asoma a la sala
    "dorm2":     (0.0, 8.8 - E, 13 + E, 19 - E, (), [(15.0, 15.9)], (), (), 0.0),
    "principal": (3.2 + E, 8.8 - E, 19 + E, 26 - E, [(22.0, 22.8)], [(20.0, 20.9)], (), [(6.0, 7.0)], 0.0),
    "bano":      (0.0, 3.2 - E, 19 + E, 26 - E, (), [(22.0, 22.8)], (), (), 0.0),
    "recibidor": (0.0, 8.8 - E, 26 + E, 30 - E, (), [(27.0, 28.0)], [(6.0, 7.0)], (), 0.0),
}
for n, (x0, x1, y0, y1, hx0, hx1, hy0, hy1, zy0) in habitaciones.items():
    acolchar("x", x0, 1, y0, y1, Z1, ZT, hx0)
    acolchar("x", x1, -1, y0, y1, Z1, ZT, hx1)
    acolchar("y", y0, 1, x0, x1, Z1 + zy0, ZT, hy0)
    acolchar("y", y1, -1, x0, x1, Z1, ZT, hy1)
    acolchar("z", ZT, -1, x0, x1, y0, y1, tam=1.2)
bmesh.ops.bevel(_bm_plano, geom=list(_bm_plano.verts) + list(_bm_plano.edges), offset=0.008, segments=2, affect="EDGES")
_o = malla("habitaciones_acolchado_plano", _bm_plano, PLANO, techo_col)

# ---------------- baranda de seguridad de la escalera (lado del bambu): vidrio inclinado y pasamanos de madera ----------------
XB = 8.84
bv = bmesh.new()
for dx in (-0.006, 0.006):                       # vidrio de 12 mm, dos caras
    vs = [bv.verts.new(p) for p in ((XB + dx, 4.0, 0.05), (XB + dx, 9.5, ALTA + 0.05), (XB + dx, 9.5, ALTA + 0.95), (XB + dx, 4.0, 0.95))]
    bv.faces.new(vs if dx > 0 else vs[::-1])
malla("escalera_baranda_vidrio", bv, VIDRIO)
largo = math.hypot(5.5, ALTA)
incl = math.atan2(ALTA, 5.5)
bp = bmesh.new()
bmesh.ops.create_cone(bp, cap_ends=True, segments=12, radius1=0.025, radius2=0.025, depth=largo,
                      matrix=Matrix.Translation((XB, 6.75, ALTA / 2 + 1.0)) @ Matrix.Rotation(-(math.pi / 2 - incl), 4, "X"))
o = malla("escalera_baranda_pasamanos", bp, MADERA)
for p in o.data.polygons:
    p.use_smooth = True
for i in range(5):                               # montantes metalicos que sujetan el vidrio
    y = 4.1 + i * (5.3 / 4)
    z = (y - 4.0) * ALTA / 5.5
    bloque("escalera_baranda_montante_%d" % i, XB - 0.02, XB + 0.02, y - 0.02, y + 0.02, z, z + 1.0, METAL, 0.005)

# ---------------- ventanal seguro: lo que evita que sea nocivo ----------------
# 1. Paquete de vidrio de 10 cm: tres hojas laminadas (la de fuera con filtro UV/IR y capa de oxido de indio
#    contra radiacion), camaras con gas y sensor de presion entre hojas.
for i, (y, a) in enumerate(((-0.20, 0.0), (-0.15, 0.0), (-0.11, 0.0))):
    bloque("ventanal_hoja_%d" % i, 0.84, 9.16, y - 0.006, y + 0.006, 0.14, 3.96, mat("apto_vidrio_filtro", (0.75, 0.82, 0.78), 0.03, 0.0, 0.07), 0.0)
# 2. Collar estructural de acero alrededor del hueco, atornillado al casco, con junta de EPDM negra
ACERO = mat("apto_acero_blindaje", (0.42, 0.44, 0.47), 0.4)
JUNTA = mat("apto_junta_epdm", (0.03, 0.03, 0.03), 0.9)
for n, (x0, x1, z0, z1) in {"izq": (0.5, 0.8, 0.0, 4.3), "der": (9.2, 9.5, 0.0, 4.3), "sup": (0.5, 9.5, 4.0, 4.3)}.items():
    bloque("collar_" + n, x0, x1, -0.12, 0.06, z0, z1, ACERO, 0.02)
for n, (x0, x1, z0, z1) in {"izq": (0.76, 0.8, 0.1, 4.0), "der": (9.2, 9.24, 0.1, 4.0), "sup": (0.8, 9.2, 3.96, 4.0), "inf": (0.8, 9.2, 0.1, 0.14)}.items():
    bloque("junta_" + n, x0, x1, -0.1, -0.06, z0, z1, JUNTA, 0.005)
pernos = []
for z in [0.25 + i * 0.4 for i in range(10)]:
    pernos += [(0.65, z), (9.35, z)]
pernos += [(0.9 + i * 0.4, 4.15) for i in range(21)]
for i, (x, z) in enumerate(pernos):
    cilindro("collar_perno_%02d" % i, x, z, 0.06, 0.085, 0.022, METAL, ejes="y", seg=6)
# 3. Persiana blindada de emergencia interior: guias laterales de acero (la lama baja del cajon superior)
for i, x in enumerate((0.62, 9.38)):
    bloque("persiana_guia_%d" % i, x - 0.05, x + 0.05, 0.06, 0.16, 0.0, 4.05, ACERO, 0.01)
# 4. Rejilla de aire templado bajo el poyete: evita la condensacion y el frio del vidrio
for i in range(28):
    x = 0.9 + i * 0.295
    bloque("rejilla_lama_%02d" % i, x, x + 0.2, 0.355, 0.36, 0.02, 0.1, METAL, 0.0)
# 5. Panel de vigilancia junto al ventanal: radiacion, presion entre hojas y estado del blindaje exterior
bloque("panel_ventanal", 9.55, 9.98, 0.3, 0.33, 1.2, 1.75, METAL, 0.01)
bloque("panel_ventanal_pantalla", 9.6, 9.93, 0.33, 0.335, 1.35, 1.7, mat("apto_pantalla", (0.25, 0.75, 0.9), 0.2, 1.5), 0.0)
for i, cz in enumerate((1.24, 1.29)):
    for j in range(3):
        bloque("panel_ventanal_led_%d_%d" % (i, j), 9.62 + j * 0.1, 9.66 + j * 0.1, 0.33, 0.338, cz, cz + 0.025,
               mat("apto_led_verde", (0.2, 1.0, 0.3), 0.3, 4.0) if i == 0 else mat("apto_led_ambar", (1.0, 0.6, 0.1), 0.3, 2.0), 0.0)

# ---------------- puerta de acero exterior (parachoques): solo se cierra en combate ----------------
# Coleccion aparte y oculta en las vistas; en el juego son las piezas rotorN_anillo_blindaje de la nave.
blind = bpy.data.collections.new("Apartamento_A_blindaje_exterior")
esc.collection.children.link(blind)
bloque("blindaje_puerta", 0.4, 9.6, -0.75, -0.45, -0.1, 4.4, ACERO, 0.04, c=blind)
for i, z in enumerate((0.6, 1.6, 2.6, 3.6)):
    bloque("blindaje_nervio_%d" % i, 0.5, 9.5, -0.9, -0.75, z - 0.08, z + 0.08, ACERO, 0.02, c=blind)
for i, x in enumerate((0.25, 9.75)):
    bloque("blindaje_carril_%d" % i, x - 0.12, x + 0.12, -0.8, -0.4, -0.3, 8.8, ACERO, 0.02, c=blind)
blind.hide_render = True
