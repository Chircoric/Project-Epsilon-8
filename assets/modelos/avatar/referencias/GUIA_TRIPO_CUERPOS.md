# Guía de Tripo: cuerpo entero de cada especie (versión corta)

Para copiar y pegar: **cinco textos por especie** (frente macho, frente hembra, perfil, espalda y negativo). También hay una página con botones de copiar y casillas: `asistente_tripo.html` (ábrela con doble clic). La versión larga, con todos los textos completos de cada vista, queda como respaldo en `GUIA_TRIPO_CUERPOS_LARGA.md`.

**Aviso:** el prompt exacto de la felina macho que salió bien no se guardó. Estos textos usan la estructura que funcionó en los bustos y la plantilla de figura entera de `PLAN_PROMPTS.md`. **Los perfiles y la espalda cortos son una prueba**: al llevar la imagen de referencia, no repiten los rasgos del animal. Empieza por la **hembra felina** (la única que falta de una especie ya hecha) para comprobar que las vistas cortas mantienen el personaje. Si se desvía, usa la versión larga de esa vista.

## 1. Hoja de ruta

Marca lo que vayas haciendo. Primero todos los machos (ya sirven para jugar) y luego las hembras.

| # | Especie | Macho | Hembra |
|---|---|---|---|
| 1 | Felina (puma) | hecho | ☐ |
| 2 | Cánida (lobo) | ☐ | ☐ |
| 3 | Vulpina (zorro) | ☐ | ☐ |
| 4 | Sauria (gecko) | ☐ | ☐ |
| 5 | Cérvida (ciervo) | ☐ | ☐ |
| 6 | Lepórida (liebre) | ☐ | ☐ |
| 7 | Aviar (halcón) | ☐ | ☐ |
| 8 | Úrsida (oso pardo), **nueva** | ☐ | ☐ |
| 9 | Felida mayor (tigre), **nueva** | ☐ | ☐ |
| 10 | Roedora robusta (castor), **nueva** | ☐ | ☐ |

Archivos finales, en `assets/modelos/avatar/referencias/`: `<especie>_cuerpo_macho_v1.glb` y `<especie>_cuerpo_hembra_v1.glb`.

## 2. Los cinco pasos de una especie

1. **Frente macho** (pestaña Imagen, sin referencia). 4 resultados; eliges el mejor.
2. **Perfil izquierdo** del macho: referencia = ese frente. 1 o 2 resultados.
3. **Espalda** del macho: referencia = ese frente. 1 o 2 resultados.
4. **Modelo macho**: pestaña Modelo → multivista con frente, perfil, el **perfil volteado** como derecha y espalda.
5. **Hembra**: repite con el **frente hembra** (referencia = el frente macho elegido, para que sea la misma especie y cara) y luego los **mismos textos** de perfil y espalda, pero con **su propio frente** como referencia.

**Perfil derecho: no se genera.** Voltea la imagen del perfil izquierdo en horizontal con cualquier editor.

## 3. Ajustes de la web (se fijan una vez)

**Pestaña Imagen:** Nano Banana Pro, relación **3:4**, 4K apagado, número de imágenes **4** en el frente y **1 o 2** en perfil y espalda.

**Pestaña Modelo → Modelo HD:**

| Ajuste | Valor |
|---|---|
| Entrada | Multivista (frente, izquierda, derecha, reverso) |
| IA del modelo | H3.1 – Preciso |
| Calidad de malla Ultra | Activada |
| Topología | Triángulo |
| Conteo de polígonos | 200000 (el juego reduce a unos 33 000) |
| Generar en Partes | Apagado |
| Textura 8K | Apagada |
| Textura | 2K si quieres patrón de piel; **apagada** para una prueba de forma |
| PBR y Eliminar iluminación | Activados si hay textura |

Exporta en GLB, nombre sin espacios, y **no uses «Enviar a Blender»**.

## 4. Comprobar antes de pasar al 3D

- Las vistas son el **mismo personaje** (cara, proporciones, cuerpo liso sin ropa).
- **A-pose**: brazos separados, manos con cinco dedos, pies planos humanos.
- Figura entera dentro del encuadre, piel lisa y mate, sin ropa ni pelusa ni plumas dibujadas, y sin cola (la cola se hará aparte).
- Si Izquierda y Derecha salen cambiadas en el modelo, intercambia las casillas.

## 5. Retoques, de uno en uno al final del prompt

| Problema | Texto a añadir |
|---|---|
| Perfil de tres cuartos | `exactly 90 degrees, orthographic side view, only one eye visible` |
| Recorta cabeza o pies | `entire figure visible with margin above the head and below the feet` |
| Brazos pegados | `arms held away from the body at 45 degrees, clear gap between arms and torso` |
| Manos mal | `open relaxed hands, five separate fingers, human hands` |
| Piernas de animal | `human legs with flat human feet, plantigrade` |
| Sale con cola | añade al final `NO tail anywhere, back view shows a smooth rounded lower back with no tail` y `tail` al negativo |
| Pelusa | `smooth sculpted skin like a mannequin, no fur texture` |
| Sale plano | `sculpted 3D clay render, soft studio lighting, strong form shading` |
| Sale otro animal | repite el animal en los rasgos y añade el equivocado al negativo |
| Tripo rechaza el texto o el modelo dibuja detalles de más | cambia la frase del maniquí por `smooth form-fitting grey shorts sculpted flat against the body, zero thickness, no folds, no seams, no cloth volume` |
| El perfil o la espalda se desvían de la referencia | usa la versión larga de esa vista (`GUIA_TRIPO_CUERPOS_LARGA.md`) |

## 6. Gastar menos

- La textura del cuerpo hoy no se usa (el juego pinta color liso y pelaje por capas): para pruebas de forma, sin textura ni PBR.
- Si dudas de un animal (oso, castor), prueba la forma con 50 000 polígonos y sin textura antes de pagar los 200 000.
- Perfil y espalda a 1 o 2 resultados y el derecho por volteo.
- Cuenta de referencia: 45 créditos por modelo × 2 sexos × 9 especies pendientes + la hembra felina = unos 855 de los 6000, aparte de las imágenes. Mira el coste en pantalla.

## 7. Prompts por especie

### 1. Felina (lince o puma)

Archivos: `felino_cuerpo_macho_v1.glb` y `felino_cuerpo_hembra_v1.glb`. Hecha (`felino_Cuerpo_Completo_macho_v1.glb`). Sirve de patrón; solo hay que rehacerla si cambias de plantilla.

**1. Frente macho** (Sin referencia)

```
Semi-realistic anthropomorphic wildcat (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, round feline face, short muzzle, flat small nose, large forward-facing almond eyes, upright rounded ears with small tufts, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slightly forward neck, flexible arched lower back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical face, ears, muzzle, body and skin, semi-realistic anthropomorphic wildcat humanoid. Strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, orthographic, full body from head to feet, A-pose, only one eye and one ear visible, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**3. Espalda (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical ears, head shape, body and skin, semi-realistic anthropomorphic wildcat humanoid. Strict back view, seen from directly behind, the face is NOT visible, full body from head to feet, A-pose, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**4. Frente hembra** (Referencia: el frente macho elegido)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic wildcat (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, round feline face, short muzzle, flat small nose, large forward-facing almond eyes, upright rounded ears with small tufts, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slightly forward neck, flexible arched lower back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**Negativo (en todos, si hay campo)** (Campo aparte, si existe)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, long muzzle, fox, wolf, dog
```


### 2. Cánida (lobo)

Archivos: `canido_cuerpo_macho_v1.glb` y `canido_cuerpo_hembra_v1.glb`. Pendiente. Variantes de `ANIMAL`: `jackal` (más fino, orejas más grandes) o `husky dog` (orejas rectas, hocico medio).

**1. Frente macho** (Sin referencia)

```
Semi-realistic anthropomorphic wolf (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, wolf face, long muzzle with a clear stop between the eyes, medium almond eyes, upright pointed ears, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, thick slightly forward neck, deep ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical face, ears, muzzle, body and skin, semi-realistic anthropomorphic wolf humanoid. Strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, orthographic, full body from head to feet, A-pose, only one eye and one ear visible, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**3. Espalda (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical ears, head shape, body and skin, semi-realistic anthropomorphic wolf humanoid. Strict back view, seen from directly behind, the face is NOT visible, full body from head to feet, A-pose, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**4. Frente hembra** (Referencia: el frente macho elegido)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic wolf (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, wolf face, long muzzle with a clear stop between the eyes, medium almond eyes, upright pointed ears, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, thick slightly forward neck, deep ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**Negativo (en todos, si hay campo)** (Campo aparte, si existe)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, short muzzle, cat, fox, floppy ears
```


### 3. Vulpina (zorro)

Archivos: `vulpino_cuerpo_macho_v1.glb` y `vulpino_cuerpo_hembra_v1.glb`. Pendiente.

**1. Frente macho** (Sin referencia)

```
Semi-realistic anthropomorphic red fox (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, narrow triangular face, slender pointed muzzle, large upright pointed ears, almond eyes, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slender slightly forward neck, light frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical face, ears, muzzle, body and skin, semi-realistic anthropomorphic red fox humanoid. Strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, orthographic, full body from head to feet, A-pose, only one eye and one ear visible, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**3. Espalda (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical ears, head shape, body and skin, semi-realistic anthropomorphic red fox humanoid. Strict back view, seen from directly behind, the face is NOT visible, full body from head to feet, A-pose, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**4. Frente hembra** (Referencia: el frente macho elegido)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic red fox (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, narrow triangular face, slender pointed muzzle, large upright pointed ears, almond eyes, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slender slightly forward neck, light frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**Negativo (en todos, si hay campo)** (Campo aparte, si existe)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, wolf, dog, cat, round face, short muzzle
```


### 4. Sauria (gecko)

Archivos: `saurio_cuerpo_macho_v1.glb` y `saurio_cuerpo_hembra_v1.glb`. Pendiente. Sin escamas dibujadas: se pintan después (como el pelaje).

**1. Frente macho** (Sin referencia)

```
Semi-realistic anthropomorphic gecko lizard (reptilian humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad flat snout, large round eyes with vertical slit pupils, no external ears, small smooth frills on the sides of the head, neutral expression, mouth closed, eyes open, smooth scaleless uniform surface with NO fur and NO hair anywhere, matte uniform neutral tan skin tone, thick neck flowing into a wide straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical face, ears, muzzle, body and skin, semi-realistic anthropomorphic gecko lizard humanoid. Strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, orthographic, full body from head to feet, A-pose, only one eye and one ear visible, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**3. Espalda (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical ears, head shape, body and skin, semi-realistic anthropomorphic gecko lizard humanoid. Strict back view, seen from directly behind, the face is NOT visible, full body from head to feet, A-pose, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**4. Frente hembra** (Referencia: el frente macho elegido)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic gecko lizard (reptilian humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad flat snout, large round eyes with vertical slit pupils, no external ears, small smooth frills on the sides of the head, neutral expression, mouth closed, eyes open, smooth scaleless uniform surface with NO fur and NO hair anywhere, matte uniform neutral tan skin tone, thick neck flowing into a wide straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**Negativo (en todos, si hay campo)** (Campo aparte, si existe)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, ears, fur, hair, scales, spikes, horns
```


### 5. Cérvida (ciervo)

Archivos: `cervido_cuerpo_macho_v1.glb` y `cervido_cuerpo_hembra_v1.glb`. Pendiente. Las cuernas van aparte.

**1. Frente macho** (Sin referencia)

```
Semi-realistic anthropomorphic deer (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, long narrow muzzle, large rounded ears pointing sideways, large dark almond eyes, NO antlers, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long upright neck, straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical face, ears, muzzle, body and skin, semi-realistic anthropomorphic deer humanoid. Strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, orthographic, full body from head to feet, A-pose, only one eye and one ear visible, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**3. Espalda (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical ears, head shape, body and skin, semi-realistic anthropomorphic deer humanoid. Strict back view, seen from directly behind, the face is NOT visible, full body from head to feet, A-pose, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**4. Frente hembra** (Referencia: el frente macho elegido)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic deer (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, long narrow muzzle, large rounded ears pointing sideways, large dark almond eyes, NO antlers, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long upright neck, straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**Negativo (en todos, si hay campo)** (Campo aparte, si existe)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, antlers, horns, horse, wolf, dog
```


### 6. Lepórida (liebre)

Archivos: `leporido_cuerpo_macho_v1.glb` y `leporido_cuerpo_hembra_v1.glb`. Pendiente.

**1. Frente macho** (Sin referencia)

```
Semi-realistic anthropomorphic hare (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, short muzzle with a split upper lip, very long ears pointing straight up, large round eyes set on the sides of the head, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short neck, rounded back, powerful hips and thighs, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical face, ears, muzzle, body and skin, semi-realistic anthropomorphic hare humanoid. Strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, orthographic, full body from head to feet, A-pose, only one eye and one ear visible, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**3. Espalda (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical ears, head shape, body and skin, semi-realistic anthropomorphic hare humanoid. Strict back view, seen from directly behind, the face is NOT visible, full body from head to feet, A-pose, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**4. Frente hembra** (Referencia: el frente macho elegido)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic hare (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, short muzzle with a split upper lip, very long ears pointing straight up, large round eyes set on the sides of the head, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short neck, rounded back, powerful hips and thighs, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**Negativo (en todos, si hay campo)** (Campo aparte, si existe)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, short ears, floppy ears, cat, fox, visible teeth
```


### 7. Aviar (halcón)

Archivos: `aviar_cuerpo_macho_v1.glb` y `aviar_cuerpo_hembra_v1.glb`. Pendiente. Las plumas se añaden después, como el pelaje.

**1. Frente macho** (Sin referencia)

```
Semi-realistic anthropomorphic hawk (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, short curved closed beak, large forward-facing eyes, no crest, no feathers, neutral expression, mouth closed, eyes open, smooth uniform surface with NO feathers and NO fur and NO hair anywhere, matte uniform neutral tan skin tone, gently S-curved neck, prominent ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical face, ears, muzzle, body and skin, semi-realistic anthropomorphic hawk humanoid. Strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, orthographic, full body from head to feet, A-pose, only one eye and one ear visible, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**3. Espalda (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical ears, head shape, body and skin, semi-realistic anthropomorphic hawk humanoid. Strict back view, seen from directly behind, the face is NOT visible, full body from head to feet, A-pose, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**4. Frente hembra** (Referencia: el frente macho elegido)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic hawk (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, short curved closed beak, large forward-facing eyes, no crest, no feathers, neutral expression, mouth closed, eyes open, smooth uniform surface with NO feathers and NO fur and NO hair anywhere, matte uniform neutral tan skin tone, gently S-curved neck, prominent ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**Negativo (en todos, si hay campo)** (Campo aparte, si existe)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, open beak, feathers, long beak, crest, ears
```


### 8. Úrsida (oso pardo) — NUEVA

Archivos: `ursido_cuerpo_macho_v1.glb` y `ursido_cuerpo_hembra_v1.glb`. Nueva. Variantes de `ANIMAL` (cambia también los rasgos en una línea): `polar bear` (cuello más largo, cabeza estrecha y hocico alargado), `giant panda` (cara redonda y ancha, orejas redondas, manchas oculares: aquí sí vale «dark eye patches»), `sun bear` (hocico corto, constitución ligera).

**1. Frente macho** (Sin referencia)

```
Semi-realistic anthropomorphic brown bear (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad rounded face, short broad muzzle with a large dark nose, small round ears set wide apart on the top of the head, small deep-set eyes, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck merging into heavy shoulders with a slight hump, deep barrel ribcage, broad strong frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical face, ears, muzzle, body and skin, semi-realistic anthropomorphic brown bear humanoid. Strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, orthographic, full body from head to feet, A-pose, only one eye and one ear visible, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**3. Espalda (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical ears, head shape, body and skin, semi-realistic anthropomorphic brown bear humanoid. Strict back view, seen from directly behind, the face is NOT visible, full body from head to feet, A-pose, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**4. Frente hembra** (Referencia: el frente macho elegido)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic brown bear (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad rounded face, short broad muzzle with a large dark nose, small round ears set wide apart on the top of the head, small deep-set eyes, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck merging into heavy shoulders with a slight hump, deep barrel ribcage, broad strong frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**Negativo (en todos, si hay campo)** (Campo aparte, si existe)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, long muzzle, pointed ears, large ears, cat, wolf, dog
```


### 9. Felida mayor (tigre) — NUEVA

Archivos: `felido_mayor_cuerpo_macho_v1.glb` y `felido_mayor_cuerpo_hembra_v1.glb`. Nueva. Es la felida de gran tamaño: se distingue de la Felina (puma o lince, más ligera) por la cara ancha y la complexión pesada. Variantes de `ANIMAL`: `lion` (sin melena: la melena la hará la herramienta de pelaje; añade `NO mane`), `jaguar` o `leopard` (cabeza algo más ligera), `puma` (ya es la Felina; solo si quieres otra versión).

**1. Frente macho** (Sin referencia)

```
Semi-realistic anthropomorphic tiger (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad powerful face, strong short broad muzzle, large wide nose, forward-facing amber eyes under a heavy brow, rounded ears set at the sides of the head, mouth closed so no teeth are visible, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, very thick powerful neck, broad heavy shoulders, deep ribcage, heavy muscular build, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical face, ears, muzzle, body and skin, semi-realistic anthropomorphic tiger humanoid. Strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, orthographic, full body from head to feet, A-pose, only one eye and one ear visible, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**3. Espalda (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical ears, head shape, body and skin, semi-realistic anthropomorphic tiger humanoid. Strict back view, seen from directly behind, the face is NOT visible, full body from head to feet, A-pose, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**4. Frente hembra** (Referencia: el frente macho elegido)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic tiger (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad powerful face, strong short broad muzzle, large wide nose, forward-facing amber eyes under a heavy brow, rounded ears set at the sides of the head, mouth closed so no teeth are visible, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, very thick powerful neck, broad heavy shoulders, deep ribcage, heavy muscular build, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**Negativo (en todos, si hay campo)** (Campo aparte, si existe)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, ruff, mane, cheek fur, stripes, spots, long muzzle, thin face, wolf, dog, fox, domestic cat, visible teeth, open mouth
```


### 10. Roedora robusta (castor) — NUEVA

Archivos: `roedor_castor_cuerpo_macho_v1.glb` y `roedor_castor_cuerpo_hembra_v1.glb`. Nueva. Variantes de `ANIMAL`: `brown rat` (hocico largo y puntiagudo, orejas grandes y finas, cola larga y fina), `capybara` (hocico cuadrado y romo, orejas pequeñas, sin cola), `hamster` (cara redonda con mejillas, muy bajo y ancho).

**1. Frente macho** (Sin referencia)

```
Semi-realistic anthropomorphic beaver (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad blunt face, wide flat muzzle, small round ears set low on the sides of the head, small dark eyes, mouth closed so the front teeth are NOT visible, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck, stocky heavy build, wide hips, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical face, ears, muzzle, body and skin, semi-realistic anthropomorphic beaver humanoid. Strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, orthographic, full body from head to feet, A-pose, only one eye and one ear visible, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**3. Espalda (macho y hembra)** (Referencia: el frente de ese sexo)

```
Same character as the reference image, identical ears, head shape, body and skin, semi-realistic anthropomorphic beaver humanoid. Strict back view, seen from directly behind, the face is NOT visible, full body from head to feet, A-pose, same plain grey background, same soft studio lighting, no shadows, NO tail, game character
```

**4. Frente hembra** (Referencia: el frente macho elegido)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic beaver (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad blunt face, wide flat muzzle, small round ears set low on the sides of the head, small dark eyes, mouth closed so the front teeth are NOT visible, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck, stocky heavy build, wide hips, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**Negativo (en todos, si hay campo)** (Campo aparte, si existe)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, visible teeth, buck teeth, long muzzle, pointed ears, round tail, bear, rabbit
```


## 17. Después, con Claude

1. El cuerpo se abre en Blender, se escala a 1,80 m y se apoya en el suelo (`construir_cuerpo_raza.py`).
2. Se alisa el relieve (abdominales, pezones, piernas) y se reduce a unos 33 000 triángulos en dos pasadas.
3. Se parte en las mismas zonas que el humano y se le ponen ojos, pelaje, orejas y cola como piezas.

## 18. Licencia

Lo generado con el plan de pago de Tripo3D es propio y va bajo **CC BY-SA 4.0**. Anótalo en `LICENCIAS.md` (Tripo3D, plan de pago) antes de subir archivos derivados al repositorio. Los `.glb` pesan mucho y `.gitignore` no los excluye: está pendiente decidir si van al repositorio.
