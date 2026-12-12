# Guía de Tripo: cuerpo entero de cada especie (versión larga, respaldo)

Complementa a `GUIA_TRIPO_RAZAS.md` (que cubre solo los bustos). Los textos van en inglés porque Tripo los entiende mejor; las instrucciones, en español.

**Aviso de honestidad:** el texto exacto del prompt con el que salió bien la felina de cuerpo entero (`felino_Cuerpo_Completo_macho_v1.glb`) se generó en la web y no quedó guardado en el proyecto. Estos prompts están construidos con **lo que sí funcionó**: la estructura de los bustos (piel lisa, tono neutro, «sculpted 3D clay render», negativo, vistas con la de frente como referencia) más la plantilla de figura entera de `PLAN_PROMPTS.md` §5 y la plantilla «Arcilla de impresión» que usaste. Si conservas el prompt de la felina, compáralo con el de la sección 7 y, si difiere en algo, dime y ajusto los demás.

## 1. Especies

| # | Especie | Estado |
|---|---|---|
| 7 | Felina | macho hecho; falta hembra |
| 8 | Cánida (lobo) | pendiente |
| 9 | Vulpina (zorro) | pendiente |
| 10 | Sauria (gecko) | pendiente |
| 11 | Cérvida (ciervo) | pendiente |
| 12 | Lepórida (liebre) | pendiente |
| 13 | Aviar (halcón) | pendiente |
| 14 | **Úrsida** (oso pardo) | nueva |
| 15 | **Roedora ligera** (ardilla) | nueva |
| 16 | **Roedora robusta** (castor) | nueva |

Cada entrada lleva una línea de **variantes** para cambiar de animal sin reescribir el prompt (cánido: chacal o husky; úrsido: polar, panda o malayo; roedor: rata, capibara o hámster). Si quieres más de una variante por especie en el juego, se cuentan como razas distintas y suman 1 modelo de 45 créditos cada una.

## 2. Flujo (macho y hembra: dos veces cuatro imágenes y dos modelos)

**Por qué macho y hembra:** los modelos de imagen casi nunca dan un cuerpo andrógino de verdad (tiran hacia uno u otro, y cada vez a uno distinto). Es mejor pedir los dos extremos con claridad. El juego mezcla el género con una barra (0 femenino, 100 masculino); con los dos moldes se podrá proyectar el cuerpo del juego sobre cada uno y obtener las formas de género, igual que se hizo con los cráneos. Los dos modelos tienen distinta topología: no se mezclan directamente, hace falta esa proyección (por hacer).

**Orden:** primero el **macho** completo. Luego la **hembra**, cuyo frente se genera con el **frente macho elegido como referencia** para que sea la misma especie, cara, orejas y tono de piel.

1. **Frente** (pestaña **Imagen**, sin referencia). 4 resultados y eliges el mejor.
2. **Perfil izquierdo**, con el frente como referencia. **1 o 2 resultados bastan**: la referencia ya fija la cara.
3. **Perfil derecho**: no lo generes, **voltea el izquierdo en horizontal** (cualquier editor). Es simétrico y te ahorras una generación.
4. **Espalda**, con el frente como referencia. 1 o 2 resultados.
5. **Modelo 3D** (pestaña **Modelo**, multivista con las cuatro).
6. Revisar y exportar en GLB, guardar en `assets/modelos/avatar/referencias/<raza>_cuerpo_macho_v1.glb` y `<raza>_cuerpo_hembra_v1.glb`, y avisarme.

La hembra repite los pasos 1 a 6 con sus propios prompts (el de frente lleva la referencia del macho; los perfiles y la espalda, la de su propio frente).

## 3. Ajustes de la web

**Pestaña Imagen**

| Ajuste | Valor | Nota |
|---|---|---|
| Modelo | Nano Banana Pro | el mismo de los bustos |
| Relación de aspecto | **3:4** | vertical; en 1:1 la figura queda diminuta |
| Número de imágenes | 4 en el frente; **1 o 2** en perfil y espalda | ahorro |
| Resolución 4K | Apagada | no hace falta |
| Referencia | la imagen de frente elegida | en perfil y espalda |

**Pestaña Modelo → Modelo HD**

| Ajuste | Valor | Por qué |
|---|---|---|
| Entrada | Multivista: frente, izquierda, derecha y reverso | mejor volumen en las piernas y la espalda |
| IA del modelo | H3.1 – Preciso | la que dio la felina |
| Calidad de malla Ultra | Activada | |
| Topología | Triángulo | |
| Conteo de polígonos | **200000** | el juego reduce a ~33 000; más es desperdicio |
| Generar en Partes | Apagado | |
| Textura 8K | Apagada | |
| Textura | **2K** si quieres patrón de piel; **apagada** para una prueba de forma | ver sección 4 |
| PBR y Eliminar iluminación | Activados si hay textura | quita la luz pintada |

**Al exportar:** GLB, textura 2K, nombre sin espacios. No uses «Enviar a Blender».

## 4. Cómo gastar menos

- **La textura del cuerpo hoy no se usa**: el juego pone color liso y pinta el pelaje por capas (`LEEME.md`). Para una primera prueba de forma, **apaga textura y PBR**; solo activa 2K en el modelo definitivo si quieres el patrón de piel como referencia. Mira el coste en pantalla antes y después de apagarla: no tengo la cifra exacta de tu plan.
- **Prueba la forma barata**: si dudas de un animal (oso, castor), genera primero con menos polígonos (por ejemplo 50 000) y sin textura. Solo si la silueta es buena, repite con 200 000.
- **Imágenes**: 4 resultados solo en el frente; el resto, 1 o 2. Y el derecho, por volteo (cero créditos).
- **Elige bien el frente**: es lo que decide todo. Si las manos salen mal o las piernas cruzadas, regenera el frente, no lo arregles en 3D.
- **Reutiliza**: guarda las cuatro imágenes de cada raza por si hay que repetir el 3D.
- Cuenta de referencia: 45 créditos por modelo × 2 sexos × 9 especies pendientes = 810, más la hembra felina (45), unos 855 de tus 6000, aparte de las imágenes. Si hay que ahorrar, haz primero todos los machos (ya tienes un cuerpo jugable) y las hembras después.

## 5. Qué mirar antes de pasar al 3D

- Las cuatro imágenes son el **mismo personaje**: misma cabeza, mismas proporciones, misma ropa gris.
- **A-pose** de verdad: brazos separados del cuerpo, manos abiertas con cinco dedos, piernas algo abiertas, pies planos de **forma humana**.
- Cuerpo entero sin recortar (cabeza y pies dentro del encuadre).
- Piel lisa y mate, sin pelusa, sin plumas ni escamas dibujadas.
- Si Izquierda y Derecha salen cambiadas en el modelo, intercambia las casillas.

## 6. Retoques si algo falla

Se añaden **al final** del prompt, de uno en uno:

| Problema | Texto a añadir |
|---|---|
| Perfil de tres cuartos | `exactly 90 degrees, orthographic side view, only one eye visible` |
| Recorta cabeza o pies | `entire figure visible with margin above the head and below the feet` |
| Brazos pegados al cuerpo | `arms held away from the body at 45 degrees, clear gap between arms and torso` |
| Manos mal | `open relaxed hands, five separate fingers, human hands` |
| Piernas de animal (digitígradas) | `human legs with flat human feet, plantigrade` |
| Pelusa o mechas | `smooth sculpted skin like a mannequin, no fur texture` |
| Sale plano, como un dibujo | `sculpted 3D clay render, soft studio lighting, strong form shading` |
| Sale otro animal | repite el animal en los rasgos y añade el equivocado al negativo |

**Género:** la felina existente es macho; falta su hembra. Los prompts piden complexión atlética media, sin exceso de músculo: eso lo da la barra de músculo del juego. La ropa gris (top y pantalón corto) cubre lo que el juego censura; no pidas desnudo.

**Cola:** cola y orejas se recortan y van como piezas aparte. Si te estorban en el modelo (por ejemplo, el castor), quita la mención de la cola del prompt y se hace aparte.

## Los prompts

Cada prompt está listo para copiar y pegar tal cual.

## 7. Felina (lince o puma)

Archivos finales: `felino_cuerpo_macho_v1.glb` y `felino_cuerpo_hembra_v1.glb`. Estado: Hecha (`felino_Cuerpo_Completo_macho_v1.glb`). Sirve de patrón; solo hay que rehacerla si cambias de plantilla.

### MACHO

**1. Frente** (pestaña Imagen, sin referencia)

```
Semi-realistic anthropomorphic wildcat (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, round feline face, short muzzle, flat small nose, large forward-facing almond eyes, upright rounded ears with small tufts, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slightly forward neck, flexible arched lower back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente macho)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic wildcat humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, short muzzle with a flat small nose, upright rounded ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slightly forward neck, flexible arched lower back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente macho). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic wildcat humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, short muzzle with a flat small nose, upright rounded ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slightly forward neck, flexible arched lower back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente macho)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic wildcat humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two upright rounded ears seen from behind, round skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slightly forward neck, flexible arched lower back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

### HEMBRA

**1. Frente** (referencia: **el frente macho elegido**)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic wildcat (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, round feline face, short muzzle, flat small nose, large forward-facing almond eyes, upright rounded ears with small tufts, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slightly forward neck, flexible arched lower back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic wildcat humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, short muzzle with a flat small nose, upright rounded ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slightly forward neck, flexible arched lower back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente hembra). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic wildcat humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, short muzzle with a flat small nose, upright rounded ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slightly forward neck, flexible arched lower back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic wildcat humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two upright rounded ears seen from behind, round skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slightly forward neck, flexible arched lower back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los ocho, si hay campo)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, long muzzle, fox, wolf, dog
```


## 8. Cánida (lobo)

Archivos finales: `canido_cuerpo_macho_v1.glb` y `canido_cuerpo_hembra_v1.glb`. Estado: Pendiente. Variantes de `ANIMAL`: `jackal` (más fino, orejas más grandes) o `husky dog` (orejas rectas, hocico medio).

### MACHO

**1. Frente** (pestaña Imagen, sin referencia)

```
Semi-realistic anthropomorphic wolf (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, wolf face, long muzzle with a clear stop between the eyes, medium almond eyes, upright pointed ears, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, thick slightly forward neck, deep ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente macho)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic wolf humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, long straight muzzle with a clear stop between the eyes, pointed upright ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, thick slightly forward neck, deep ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente macho). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic wolf humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, long straight muzzle with a clear stop between the eyes, pointed upright ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, thick slightly forward neck, deep ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente macho)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic wolf humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two upright pointed ears seen from behind, narrow skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, thick slightly forward neck, deep ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

### HEMBRA

**1. Frente** (referencia: **el frente macho elegido**)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic wolf (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, wolf face, long muzzle with a clear stop between the eyes, medium almond eyes, upright pointed ears, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, thick slightly forward neck, deep ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic wolf humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, long straight muzzle with a clear stop between the eyes, pointed upright ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, thick slightly forward neck, deep ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente hembra). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic wolf humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, long straight muzzle with a clear stop between the eyes, pointed upright ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, thick slightly forward neck, deep ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic wolf humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two upright pointed ears seen from behind, narrow skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, thick slightly forward neck, deep ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los ocho, si hay campo)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, short muzzle, cat, fox, floppy ears
```


## 9. Vulpina (zorro)

Archivos finales: `vulpino_cuerpo_macho_v1.glb` y `vulpino_cuerpo_hembra_v1.glb`. Estado: Pendiente.

### MACHO

**1. Frente** (pestaña Imagen, sin referencia)

```
Semi-realistic anthropomorphic red fox (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, narrow triangular face, slender pointed muzzle, large upright pointed ears, almond eyes, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slender slightly forward neck, light frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente macho)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic red fox humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, slender pointed muzzle, large upright pointed ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slender slightly forward neck, light frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente macho). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic red fox humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, slender pointed muzzle, large upright pointed ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slender slightly forward neck, light frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente macho)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic red fox humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two very large upright pointed ears seen from behind, narrow skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slender slightly forward neck, light frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

### HEMBRA

**1. Frente** (referencia: **el frente macho elegido**)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic red fox (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, narrow triangular face, slender pointed muzzle, large upright pointed ears, almond eyes, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slender slightly forward neck, light frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic red fox humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, slender pointed muzzle, large upright pointed ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slender slightly forward neck, light frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente hembra). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic red fox humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, slender pointed muzzle, large upright pointed ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slender slightly forward neck, light frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic red fox humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two very large upright pointed ears seen from behind, narrow skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, slender slightly forward neck, light frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los ocho, si hay campo)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, wolf, dog, cat, round face, short muzzle
```


## 10. Sauria (gecko)

Archivos finales: `saurio_cuerpo_macho_v1.glb` y `saurio_cuerpo_hembra_v1.glb`. Estado: Pendiente. Sin escamas dibujadas: se pintan después (como el pelaje).

### MACHO

**1. Frente** (pestaña Imagen, sin referencia)

```
Semi-realistic anthropomorphic gecko lizard (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad flat snout, large round eyes with vertical slit pupils, no external ears, small smooth frills on the sides of the head, neutral expression, mouth closed, eyes open, smooth scaleless uniform surface with NO fur and NO hair anywhere, matte uniform neutral tan skin tone, thick neck flowing into a wide straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente macho)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic gecko lizard humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, broad flat snout, round eye with slit pupil, small frill on the side of the head, no ear, neutral expression, mouth closed, smooth scaleless uniform surface with NO fur and NO hair anywhere, matte uniform neutral tan skin tone, thick neck flowing into a wide straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente macho). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic gecko lizard humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, broad flat snout, round eye with slit pupil, small frill on the side of the head, no ear, neutral expression, mouth closed, smooth scaleless uniform surface with NO fur and NO hair anywhere, matte uniform neutral tan skin tone, thick neck flowing into a wide straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente macho)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic gecko lizard humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, smooth rounded skull with small frills on both sides, no ears, the face is NOT visible, smooth scaleless uniform surface with NO fur and NO hair anywhere, matte uniform neutral tan skin tone, thick neck flowing into a wide straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

### HEMBRA

**1. Frente** (referencia: **el frente macho elegido**)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic gecko lizard (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad flat snout, large round eyes with vertical slit pupils, no external ears, small smooth frills on the sides of the head, neutral expression, mouth closed, eyes open, smooth scaleless uniform surface with NO fur and NO hair anywhere, matte uniform neutral tan skin tone, thick neck flowing into a wide straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic gecko lizard humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, broad flat snout, round eye with slit pupil, small frill on the side of the head, no ear, neutral expression, mouth closed, smooth scaleless uniform surface with NO fur and NO hair anywhere, matte uniform neutral tan skin tone, thick neck flowing into a wide straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente hembra). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic gecko lizard humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, broad flat snout, round eye with slit pupil, small frill on the side of the head, no ear, neutral expression, mouth closed, smooth scaleless uniform surface with NO fur and NO hair anywhere, matte uniform neutral tan skin tone, thick neck flowing into a wide straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic gecko lizard humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, smooth rounded skull with small frills on both sides, no ears, the face is NOT visible, smooth scaleless uniform surface with NO fur and NO hair anywhere, matte uniform neutral tan skin tone, thick neck flowing into a wide straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los ocho, si hay campo)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, ears, fur, hair, scales, spikes, horns
```


## 11. Cérvida (ciervo)

Archivos finales: `cervido_cuerpo_macho_v1.glb` y `cervido_cuerpo_hembra_v1.glb`. Estado: Pendiente. Las cuernas van aparte.

### MACHO

**1. Frente** (pestaña Imagen, sin referencia)

```
Semi-realistic anthropomorphic deer (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, long narrow muzzle, large rounded ears pointing sideways, large dark almond eyes, NO antlers, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long upright neck, straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente macho)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic deer humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, long narrow muzzle, large rounded ear pointing sideways, no antlers, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long upright neck, straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente macho). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic deer humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, long narrow muzzle, large rounded ear pointing sideways, no antlers, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long upright neck, straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente macho)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic deer humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two large rounded ears pointing sideways seen from behind, no antlers, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long upright neck, straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

### HEMBRA

**1. Frente** (referencia: **el frente macho elegido**)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic deer (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, long narrow muzzle, large rounded ears pointing sideways, large dark almond eyes, NO antlers, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long upright neck, straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic deer humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, long narrow muzzle, large rounded ear pointing sideways, no antlers, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long upright neck, straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente hembra). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic deer humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, long narrow muzzle, large rounded ear pointing sideways, no antlers, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long upright neck, straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic deer humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two large rounded ears pointing sideways seen from behind, no antlers, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long upright neck, straight back, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los ocho, si hay campo)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, antlers, horns, horse, wolf, dog
```


## 12. Lepórida (liebre)

Archivos finales: `leporido_cuerpo_macho_v1.glb` y `leporido_cuerpo_hembra_v1.glb`. Estado: Pendiente.

### MACHO

**1. Frente** (pestaña Imagen, sin referencia)

```
Semi-realistic anthropomorphic hare (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, short muzzle with a split upper lip, very long ears pointing straight up, large round eyes set on the sides of the head, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short neck, rounded back, powerful hips and thighs, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente macho)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic hare humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, short muzzle with a split upper lip, very long ear pointing straight up, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short neck, rounded back, powerful hips and thighs, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente macho). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic hare humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, short muzzle with a split upper lip, very long ear pointing straight up, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short neck, rounded back, powerful hips and thighs, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente macho)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic hare humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two very long ears pointing straight up seen from behind, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short neck, rounded back, powerful hips and thighs, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

### HEMBRA

**1. Frente** (referencia: **el frente macho elegido**)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic hare (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, short muzzle with a split upper lip, very long ears pointing straight up, large round eyes set on the sides of the head, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short neck, rounded back, powerful hips and thighs, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic hare humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, short muzzle with a split upper lip, very long ear pointing straight up, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short neck, rounded back, powerful hips and thighs, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente hembra). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic hare humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, short muzzle with a split upper lip, very long ear pointing straight up, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short neck, rounded back, powerful hips and thighs, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic hare humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two very long ears pointing straight up seen from behind, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short neck, rounded back, powerful hips and thighs, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los ocho, si hay campo)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, short ears, floppy ears, cat, fox, visible teeth
```


## 13. Aviar (halcón)

Archivos finales: `aviar_cuerpo_macho_v1.glb` y `aviar_cuerpo_hembra_v1.glb`. Estado: Pendiente. Las plumas se añaden después, como el pelaje.

### MACHO

**1. Frente** (pestaña Imagen, sin referencia)

```
Semi-realistic anthropomorphic hawk (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, short curved closed beak, large forward-facing eyes, no crest, no feathers, neutral expression, mouth closed, eyes open, smooth uniform surface with NO feathers and NO fur and NO hair anywhere, matte uniform neutral tan skin tone, gently S-curved neck, prominent ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente macho)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic hawk humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, short curved closed beak, large round eye, no feathers, neutral expression, mouth closed, smooth uniform surface with NO feathers and NO fur and NO hair anywhere, matte uniform neutral tan skin tone, gently S-curved neck, prominent ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente macho). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic hawk humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, short curved closed beak, large round eye, no feathers, neutral expression, mouth closed, smooth uniform surface with NO feathers and NO fur and NO hair anywhere, matte uniform neutral tan skin tone, gently S-curved neck, prominent ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente macho)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic hawk humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, smooth rounded skull with no crest, no ears, the face is NOT visible, smooth uniform surface with NO feathers and NO fur and NO hair anywhere, matte uniform neutral tan skin tone, gently S-curved neck, prominent ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

### HEMBRA

**1. Frente** (referencia: **el frente macho elegido**)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic hawk (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, short curved closed beak, large forward-facing eyes, no crest, no feathers, neutral expression, mouth closed, eyes open, smooth uniform surface with NO feathers and NO fur and NO hair anywhere, matte uniform neutral tan skin tone, gently S-curved neck, prominent ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic hawk humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, short curved closed beak, large round eye, no feathers, neutral expression, mouth closed, smooth uniform surface with NO feathers and NO fur and NO hair anywhere, matte uniform neutral tan skin tone, gently S-curved neck, prominent ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente hembra). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic hawk humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, short curved closed beak, large round eye, no feathers, neutral expression, mouth closed, smooth uniform surface with NO feathers and NO fur and NO hair anywhere, matte uniform neutral tan skin tone, gently S-curved neck, prominent ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic hawk humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, smooth rounded skull with no crest, no ears, the face is NOT visible, smooth uniform surface with NO feathers and NO fur and NO hair anywhere, matte uniform neutral tan skin tone, gently S-curved neck, prominent ribcage, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los ocho, si hay campo)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, open beak, feathers, long beak, crest, ears
```


## 14. Úrsida (oso pardo) — NUEVA

Archivos finales: `ursido_cuerpo_macho_v1.glb` y `ursido_cuerpo_hembra_v1.glb`. Estado: Nueva. Variantes de `ANIMAL` (cambia también los rasgos en una línea): `polar bear` (cuello más largo, cabeza estrecha y hocico alargado), `giant panda` (cara redonda y ancha, orejas redondas, manchas oculares: aquí sí vale «dark eye patches»), `sun bear` (hocico corto, constitución ligera).

### MACHO

**1. Frente** (pestaña Imagen, sin referencia)

```
Semi-realistic anthropomorphic brown bear (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad rounded face, short broad muzzle with a large dark nose, small round ears set wide apart on the top of the head, small deep-set eyes, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck merging into heavy shoulders with a slight hump, deep barrel ribcage, broad strong frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente macho)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic brown bear humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, short broad muzzle with a large nose, small round ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck merging into heavy shoulders with a slight hump, deep barrel ribcage, broad strong frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente macho). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic brown bear humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, short broad muzzle with a large nose, small round ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck merging into heavy shoulders with a slight hump, deep barrel ribcage, broad strong frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente macho)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic brown bear humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two small round ears seen from behind, broad rounded skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck merging into heavy shoulders with a slight hump, deep barrel ribcage, broad strong frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

### HEMBRA

**1. Frente** (referencia: **el frente macho elegido**)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic brown bear (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad rounded face, short broad muzzle with a large dark nose, small round ears set wide apart on the top of the head, small deep-set eyes, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck merging into heavy shoulders with a slight hump, deep barrel ribcage, broad strong frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic brown bear humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, short broad muzzle with a large nose, small round ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck merging into heavy shoulders with a slight hump, deep barrel ribcage, broad strong frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente hembra). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic brown bear humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, short broad muzzle with a large nose, small round ear, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck merging into heavy shoulders with a slight hump, deep barrel ribcage, broad strong frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic brown bear humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two small round ears seen from behind, broad rounded skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck merging into heavy shoulders with a slight hump, deep barrel ribcage, broad strong frame, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los ocho, si hay campo)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, long muzzle, pointed ears, large ears, cat, wolf, dog
```


## 15. Felida mayor (tigre) — NUEVA

Archivos finales: `felido_mayor_cuerpo_macho_v1.glb` y `felido_mayor_cuerpo_hembra_v1.glb`.

### MACHO

**1. Frente**

```
Semi-realistic anthropomorphic tiger (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad powerful face, strong short broad muzzle, large wide nose, forward-facing amber eyes under a heavy brow, rounded ears set at the sides of the head, mouth closed so no teeth are visible, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, very thick powerful neck, broad heavy shoulders, deep ribcage, heavy muscular build, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo**

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic tiger humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, strong short broad muzzle with a large nose, rounded ear set at the side of the head, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, very thick powerful neck, broad heavy shoulders, deep ribcage, heavy muscular build, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho**

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic tiger humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, strong short broad muzzle with a large nose, rounded ear set at the side of the head, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, very thick powerful neck, broad heavy shoulders, deep ribcage, heavy muscular build, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda**

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic tiger humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two rounded ears seen from behind, broad powerful skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, very thick powerful neck, broad heavy shoulders, deep ribcage, heavy muscular build, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

### HEMBRA

**1. Frente**

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic tiger (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad powerful face, strong short broad muzzle, large wide nose, forward-facing amber eyes under a heavy brow, rounded ears set at the sides of the head, mouth closed so no teeth are visible, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, very thick powerful neck, broad heavy shoulders, deep ribcage, heavy muscular build, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo**

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic tiger humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, strong short broad muzzle with a large nose, rounded ear set at the side of the head, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, very thick powerful neck, broad heavy shoulders, deep ribcage, heavy muscular build, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho**

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic tiger humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, strong short broad muzzle with a large nose, rounded ear set at the side of the head, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, very thick powerful neck, broad heavy shoulders, deep ribcage, heavy muscular build, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda**

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic tiger humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two rounded ears seen from behind, broad powerful skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, very thick powerful neck, broad heavy shoulders, deep ribcage, heavy muscular build, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo**

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, ruff, mane, cheek fur, stripes, spots, long muzzle, thin face, wolf, dog, fox, domestic cat, visible teeth, open mouth
```

## 16. Roedora robusta (castor) — NUEVA

Archivos finales: `roedor_castor_cuerpo_macho_v1.glb` y `roedor_castor_cuerpo_hembra_v1.glb`. Estado: Nueva. Variantes de `ANIMAL`: `brown rat` (hocico largo y puntiagudo, orejas grandes y finas, cola larga y fina), `capybara` (hocico cuadrado y romo, orejas pequeñas, sin cola), `hamster` (cara redonda con mejillas, muy bajo y ancho).

### MACHO

**1. Frente** (pestaña Imagen, sin referencia)

```
Semi-realistic anthropomorphic beaver (furry humanoid), adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad blunt face, wide flat muzzle, small round ears set low on the sides of the head, small dark eyes, mouth closed so the front teeth are NOT visible, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck, stocky heavy build, wide hips, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente macho)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic beaver humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, wide blunt muzzle, small round ear set low, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck, stocky heavy build, wide hips, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente macho). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic beaver humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, wide blunt muzzle, small round ear set low, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck, stocky heavy build, wide hips, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente macho)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic beaver humanoid, adult male proportions, athletic average build, broad shoulders, narrow hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two small round ears seen from behind, broad rounded skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck, stocky heavy build, wide hips, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

### HEMBRA

**1. Frente** (referencia: **el frente macho elegido**)

```
Same character design as the reference image, same species, same head shape, ears, muzzle and skin tone, but a semi-realistic anthropomorphic beaver (furry humanoid), adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, front facing, broad blunt face, wide flat muzzle, small round ears set low on the sides of the head, small dark eyes, mouth closed so the front teeth are NOT visible, neutral expression, mouth closed, eyes open, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck, stocky heavy build, wide hips, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic beaver humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict left side view, camera looking at the character's left side, whole body turned 90 degrees to the left, wide blunt muzzle, small round ear set low, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck, stocky heavy build, wide hips, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente hembra). *Opcional: voltea la imagen izquierda en horizontal.*

```
Same character as the reference image, exactly the same face, ears, muzzle, body proportions and skin, semi-realistic anthropomorphic beaver humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict right side view, camera looking at the character's right side, whole body turned 90 degrees to the right, wide blunt muzzle, small round ear set low, neutral expression, mouth closed, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck, stocky heavy build, wide hips, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Espalda** (referencia: el frente hembra)

```
Same character as the reference image, exactly the same ears, head shape, body proportions and skin, semi-realistic anthropomorphic beaver humanoid, adult female proportions, athletic average build, narrower shoulders, defined waist, wider hips, full body from head to feet, A-pose with arms at 45 degrees and legs slightly apart, human hands with five fingers, plantigrade human feet, strict back view, seen from directly behind, two small round ears seen from behind, broad rounded skull, the face is NOT visible, smooth uniform surface with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, short thick neck, stocky heavy build, wide hips, a blank featureless clay art mannequin body with a perfectly smooth uniform surface and no surface details, NO tail anywhere, the lower back ends in a clean smooth rounded shape, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los ocho, si hay campo)

```
tail, tails, fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing details, accessories, text, shadows, cropped head, cropped feet, extra limbs, extra fingers, paws, hooves, digitigrade legs, visible teeth, buck teeth, long muzzle, pointed ears, round tail, bear, rabbit
```


## 17. Después, con Claude

1. El cuerpo se abre en Blender, se escala a 1,80 m y se apoya en el suelo (`construir_cuerpo_raza.py`).
2. Se alisa el relieve (abdominales, pezones, piernas) y se reduce a unos 33 000 triángulos en dos pasadas.
3. Se parte en las mismas zonas que el humano y se le ponen ojos, pelaje, orejas y cola como piezas.

## 18. Licencia

Lo generado con el plan de pago de Tripo3D es propio y va bajo **CC BY-SA 4.0**. Anótalo en `LICENCIAS.md` (Tripo3D, plan de pago) antes de subir archivos derivados al repositorio. Los `.glb` pesan mucho y `.gitignore` no los excluye: está pendiente decidir si van al repositorio.
