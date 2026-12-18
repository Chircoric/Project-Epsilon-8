# Guía de Tripo: armadura de exploración (conjunto de prueba)

Objetivo: comprobar con **un solo conjunto**, en el humano y en el felino, que las piezas encajan antes de producir más. Los textos son nuevos y no están probados: si una pieza sale mal, ajusta su texto antes de seguir.

## 1. Orden y coste

| # | Pieza | Cuántas | Se refleja | Triángulos en el juego (inicial) | Hecha |
|---|---|---|---|---|---|
| 0 | Lámina del conjunto (solo imagen) | 1 | | | ☐ |
| 1 | Pecho y espalda | 1 | no | 6 000 | ☐ |
| 2 | Casco universal | 1 | no | 8 000 | ☐ |
| 3 | Hombrera | 1 | sí | 2 000 | ☐ |
| 4 | Antebrazo | 1 | sí | 2 000 | ☐ |
| 5 | Cinturón | 1 | no | 3 000 | ☐ |
| 6 | Muslo | 1 | sí | 2 000 | ☐ |
| 7 | Bota | 1 | sí | 4 000 | ☐ |

Siete modelos a 45 créditos son unos 315 (sin contar imágenes ni repeticiones). Haz primero la lámina, el pecho y el casco, y enséñamelos antes de seguir.

El traje interior (tela y juntas) **no se genera**: sale de la superficie de cada cuerpo.

## 2. Lámina del conjunto

Nano Banana Pro, formato 16:9. Guarda la que te guste: es la referencia de todas las piezas.

```
Concept sheet of a modular sci-fi space exploration suit. Seven separate parts laid out side by side, not worn: helmet, chest and back cuirass, one shoulder pad, one forearm guard, utility belt, one thigh plate, one boot. White ceramic composite panels, dark graphite joints, small burnt orange accents, rounded practical shapes, realistic hard-surface design, consistent style across all parts, soft even studio light, plain neutral grey background, no text, no labels, no person, no mannequin
```

## 3. Frente de cada pieza

Con la lámina como imagen de referencia, formato 1:1. Pega el texto de la pieza y, a continuación, el **final común**.

**Final común**

```
Same design, materials and colors as the reference sheet. Single object, centered, entire object in frame, front view, orthographic, hollow wearable armor with open openings, soft even light, no cast shadow, plain neutral grey background, no person, no mannequin, no stand, no text
```

**1. Pecho y espalda**

```
Only the chest and back cuirass of the suit, one rigid shell ending above the waist, wide round neck collar ring, wide open arm holes, no shoulder pads, no arms.
```

**2. Casco**

```
Only the helmet of the suit, large smooth dark glossy visor covering the front, rounded dome, flat circular neck ring at the bottom, no ears, no antennae.
```

**3. Hombrera**

```
Only one left shoulder pad of the suit, curved overlapping plates, open underneath.
```

**4. Antebrazo**

```
Only one left forearm guard of the suit, tapered tube open at both ends, from below the elbow to the wrist, small control panel on top, no hand, no glove.
```

**5. Cinturón**

```
Only the utility belt of the suit, closed ring around the waist with small pouches and hip plates, completely open in the center back with a reinforced round gap for a tail.
```

**6. Muslo**

```
Only one left thigh plate of the suit, curved plate covering the front and outer side of the thigh, open at the back, no knee, no leg.
```

**7. Bota**

```
Only one left boot of the suit, sturdy sole, reinforced toe, ankle joint, open top ending at mid calf, no leg.
```

## 4. Otras tres vistas

Una a una, siempre con el **frente de esa pieza** como referencia.

```
The exact same object seen from its left side, orthographic, same size and framing, same materials, same light, plain neutral grey background
```

```
The exact same object seen from its right side, orthographic, same size and framing, same materials, same light, plain neutral grey background
```

```
The exact same object seen from behind, orthographic, same size and framing, same materials, same light, plain neutral grey background
```

**Negativo** (donde la web lo permita):

```
person, body, head, face, mannequin, stand, multiple objects, text, logo, watermark, cropped, perspective distortion, strong shadows
```

Descarta la vista que cambie piezas de sitio o de color respecto al frente, y repítela.

## 5. Modelo

Los mismos ajustes que funcionaron con los cuerpos: multivista, H3.1, malla Ultra, textura 2K, PBR y delight, triángulos, 200 000 caras.

Guarda cada archivo en `referencias/armaduras/` con estos nombres: `explorador_pecho.glb`, `explorador_casco.glb`, `explorador_hombrera.glb`, `explorador_antebrazo.glb`, `explorador_cinturon.glb`, `explorador_muslo.glb`, `explorador_bota.glb`.

## 6. Qué revisar antes de dar una pieza por buena

- Es una sola pieza, sin maniquí ni restos de cuerpo.
- Es simétrica donde debe serlo (pecho, casco, cinturón).
- Las aberturas se distinguen. Es normal que Tripo las cierre o las deje poco profundas: se cortan en Blender.
- El visor se distingue del casco: se separa después como material aparte.

## 7. Después (en Blender)

Reducir polígonos, cortar aberturas, ajustar cada pieza al cuerpo humano, probarla en el felino, marcar las zonas de color teñibles y anotar los modelos en `LICENCIAS.md` (generados con Tripo3D en plan de pago, CC BY-SA 4.0).

El casco felino (módulos de orejas y hocico) se hace cuando el casco universal esté ajustado, para usar su mismo aro de cuello.
