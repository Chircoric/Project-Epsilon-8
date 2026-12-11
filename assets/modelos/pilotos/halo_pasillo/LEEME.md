# Piloto de pasillo «de consola» y plan para llevarlo a los interiores

Archivo aparte: no toca `pasillo_prototipo.blend`, `interior.blend` ni nada del juego. Los interiores actuales **no se rehacen**; esto sirve para integrar la técnica en ellos.

## Qué hay aquí

| Archivo | Qué es |
|---|---|
| `pasillo_halo.py` | Genera todo sin abrir Blender: `blender.exe -b --python pasillo_halo.py -- [--rapido] [--cpu]` |
| `pasillo_halo_piloto.blend` / `.gltf` | Módulo de 2 m: 8 104 triángulos (la malla alta tiene 76 880) con color, normal y ORM horneados en un atlas de 2048 |
| `texturas/` | `halo_pasillo_{color,normal,orm}.png` y `halo_decales.png` (rótulos dibujados con una fuente de puntos propia) |
| `render_bajo_*.png`, `render_alto_*.png` | La baja horneada y la alta, desde la misma cámara |
| `comparativa_actual.py` | Renderiza el pasillo actual para comparar (abre el .blend en memoria, no lo guarda) |

El método: malla alta con paneles, bandejas, tornillos, rejillas y estrías → malla baja con biseles gruesos → hornear normal, oclusión, color (con desgaste en los cantos) y rugosidad/metal → empaquetar. Con Cycles sobre la RX 6600 (`HIP`) y Blender 5.2 va bien: el atlas de 2048 sale en pocos minutos.

## Lo que el motor ya tiene (hallazgo clave)

El motor **ya sabe leer un mapa horneado por módulo**, pero nadie lo produce ahora:

- `Mesh.h`: cada vértice lleva una segunda UV (`u2`, `v2`), sin repetir.
- `mesh.hlsl` (`ShadeMesh`, `gBakeMap`): **RG** = relieve en espacio tangente, **B** = oclusión, **A** = arista viva. La A gasta la pintura a desconchones, el B ensucia los rincones y el relieve se compone con el de la textura de material.
- `main.cpp` (≈ línea 512) carga solo `interior_horneado_<modulo>.png` junto a `interior.gltf`; `GameLayer.cpp:2142` se lo pasa a `BuildInteriorModel`, que lo pone en `ModelPart::bake`.
- `construir_interior.py`, función `hornear()`, lo genera, **pero `HORNEAR = {}`** («en pausa: el horneado de prueba quedó detenido»). No existe ningún `interior_horneado_*.png`. Hay que averiguar por qué se paró (rendimiento, calidad o tiempo de horneado) antes de reactivarlo.
- Ese horneado es *autohorneado*: un bisel de 8 mm por el truco del nodo Bevel, AO a 60 cm y una máscara de aristas. **No transfiere detalle de una malla alta**, que es lo que añade el piloto.

El resto del interior se texturiza así: `SurfaceMaterials.cpp` da a cada material una textura repetible por **nombre** (`SurfaceOf`), proyectada en metros; `interior.gltf` no trae UV de material, solo la del horneado. `apartamento.gltf` y `puente.gltf` van por su cuenta (UV propia, texturas `apto_*` y `texturas_puente/`); `pasillo/` (hospital, cafetería, elevadores, plaza, cruce, esclusa) vive solo en Blender y no se exporta al juego.

## Plan: tres pistas, de más barata a más cara

**A. Paredes y puertas del interior (barata: el motor ya está).** Hornear de alta a baja *en el mismo formato* (RG, B, A) y reactivar `HORNEAR`.
- La alta sale de la baja actual más una capa de detalle que no se exporta (juntas de paneles, tornillos, rejillas, estrías, cantos de goma); los cantos se miden de la alta, no del truco del bisel.
- Sin cambios de motor para normal, oclusión y desgaste. Resolución por módulo y por calidad gráfica.
- Puertas y mecanismos (`micro_puerta`, `micro_esclusa`: hojas, carros, correa, motor, cilindro): una malla por pieza móvil con el origen en su eje; el normal tangente aguanta el giro, la AO queda fija (aceptable). Las piezas pequeñas comparten atlas.

**B. Suelos, escalones y bordes (media): baldosas horneadas de una alta.** Sustituir las texturas procedimentales de `MakeSurfaceImages` (chapa del suelo, goma, rejilla…) por **baldosas repetibles horneadas de un parche de malla alta** (planchas con perno, estrías de goma, nariz del peldaño, junta de rejilla). Salen igual que hoy (color, normal, ORM): sin tocar el motor. El borde de cada peldaño y de cada plancha se gasta con la A del horneado de pista A.

**C. Muebles (la más cara, la que más luce).** Un atlas por *familia* (camillas, mesas, sillas, camas, expendedoras…), 1024 o 2048, con UV propia y color, normal y ORM horneados (cojines con costura, cuero, tornillería). Cada mueble sale como una `ImportedPart` con su textura. Hay que comprobar si `apartamento.gltf` y `puente.gltf` ya aceptan un mapa horneado (`ModelPart::bake` existe en `Models.h`, pero solo `BuildInteriorModel` lo rellena): si no, ampliar su carga.

## Qué ajustar del piloto antes de copiarlo

- Los contornos negros alrededor de cada panel salen «de dibujo animado»: bajar la mezcla de AO en el color y limitar la distancia del rayo.
- El desgaste en los cantos se ve poco: subir la mascara del nodo Bevel o sacarla de la curvatura de la alta.
- Rotular decales con la fuente propia funciona (LEVEL C-9, DANGER); los textos reales irían con Epsilon Basics.
- Generar a 2048 y comprobar los mips: a distancia el relieve de 8 bits se aplana.

## Riesgos y reglas

- Todo propio, sin nada de terceros (CC BY-SA 4.0, con `LICENCIA.txt` al lado) y los scripts con cabecera AGPL.
- Hornear siempre **sin abrir** la escena viva: Blender en `-b`. Hay un Blender abierto con el pasillo de 4 700 objetos; no se toca.
- Cada paso se comprueba en el juego con captura (`docs/pruebas.md`), antes y después, a calidad Alta y Ultra.
- Peso: cada atlas de 2048 son 2–8 MB; la lista de módulos horneados debe ser corta y por calidad.
