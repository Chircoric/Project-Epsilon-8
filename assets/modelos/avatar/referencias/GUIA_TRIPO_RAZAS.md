# Guía de Tripo: prompt por prompt de cada especie

Para copiar y pegar. Los textos van en inglés porque Tripo los entiende mejor; las instrucciones, en español.

**Qué buscamos de cada raza:** una **cabeza con cuello** de piel lisa y sin pelaje (el pelaje se añade luego con las mallas del juego). La cabeza de Tripo **se usa entera**: se retoca un poco para darle la forma ideal y se une al torso por el cuello. Por eso todos los textos piden un **cuello recto, de la mitad del ancho de la cabeza y cortado plano por abajo**, sin hombros: es lo más fácil de unir.

## 1. El flujo, en seis pasos

1. **Frente** (pestaña **Imagen**, sin referencia). Se generan 4 y se elige la mejor.
2. **Perfil izquierdo**, con la imagen de frente como referencia.
3. **Perfil derecho**, con la de frente como referencia.
4. **Nuca**, con la de frente como referencia.
5. **Modelo 3D** (pestaña **Modelo**, multivista, con las cuatro).
6. **Revisar y exportar** en GLB. Guardar en `assets/modelos/avatar/referencias/` como `<raza>_busto_v2.glb` y avisar a Claude.

Cada texto tiene su bloque de código: se copia entero y se pega tal cual. Si hay campo de **negativo**, se pega en su campo aparte.

## 2. Ajustes de la web

**Pestaña Imagen** (los cuatro pasos de imagen)

| Ajuste | Valor |
|---|---|
| Modelo | Nano Banana Pro |
| Relación de aspecto | 1:1 |
| Número de imágenes | 4 |
| Resolución 4K | Apagada |
| Referencia (perfiles y nuca) | La imagen de frente elegida |

**Pestaña Modelo → Modelo HD** (paso 5)

| Ajuste | Valor |
|---|---|
| Entrada | Multivista: frente, izquierda, derecha y reverso |
| IA del modelo | H3.1 – Preciso |
| Calidad de malla Ultra | Activada |
| Textura | Activada, 2K |
| Eliminar iluminación | Activado |
| PBR | Activado |
| Topología | Triángulo |
| Conteo de polígonos | 200000 |
| Generar en Partes | Apagado |
| Textura 8K | Apagada |

Coste: 45 créditos por modelo. **Al exportar:** GLB, textura 2k, nombre sin espacios. No uses «Enviar a Blender».

## 3. Qué mirar antes de pasar al siguiente paso

- **Imágenes:** las cuatro son la misma cara (mismo hocico, mismas orejas, misma forma de cabeza); piel lisa y mate, sin pelusa ni mechas; cuello recto y cortado plano.
- **Perfiles:** de lado de verdad (vale de tres cuartos si se ve un solo ojo y una oreja).
- **Modelo 3D:** se parece a **ese animal** y no a otro; boca cerrada y ojos abiertos; sin relieve de pelo; cuello sin hueco raro.
- Si Izquierda y Derecha salen cambiadas en el modelo, se intercambian las casillas.

## 4. Retoques si algo falla

Se añaden **al final** del prompt, de uno en uno:

| Problema | Texto a añadir |
|---|---|
| Perfil de tres cuartos | `exactly 90 degrees, orthographic side view, both ears aligned in one line, only one eye visible` |
| Cuello con hombros, hueco o torcido | `neck is a plain straight cylinder cut flat and horizontal at the bottom, no shoulders, no hollow, no open tube` |
| Sale con pelusa o mechas | `smooth sculpted skin like a mannequin, no fur texture` |
| Sale plano, como un dibujo | `sculpted 3D clay render, soft studio lighting, strong form shading` |
| Sale otro animal | Repite el animal en los rasgos y añade el animal equivocado al negativo |
| Ojos de colores o pintados | `plain sculpted eyes without painted colors` |

## 5. Felina (hecha)

Archivo final: `felino_busto_v2.glb`

**1. Frente** (sin referencia)

```
Semi-realistic anthropomorphic wildcat (furry humanoid) head and neck, adult, androgynous, front facing, round feline face, short muzzle, flat small nose, large forward-facing almond eyes, upright rounded ears with small tufts, neutral expression, mouth closed, eyes open, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic wildcat head and neck, strict left side profile view, camera looking at the character's left side, head turned 90 degrees to the left, short muzzle with a flat small nose, upright ear, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic wildcat head and neck, strict right side profile view, camera looking at the character's right side, head turned 90 degrees to the right, short muzzle with a flat small nose, upright ear, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Nuca** (referencia: el frente)

```
Same character as the reference image, exactly the same ears, head shape and skin, semi-realistic anthropomorphic wildcat head and neck, strict back view, seen from directly behind, back of the head and the nape of the neck, two upright rounded ears seen from behind, round skull, the face is NOT visible, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los cuatro, si hay campo)

```
fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing, accessories, text, shadows, hollow neck, open tube, long muzzle, fox, wolf, dog
```

## 6. Cánida (lobo)

Archivo final: `canido_busto_v2.glb`

**1. Frente** (sin referencia)

```
Semi-realistic anthropomorphic wolf (furry humanoid) head and neck, adult, androgynous, front facing, wolf face, long muzzle with a clear stop between the eyes, medium almond eyes, upright pointed ears, neutral expression, mouth closed, eyes open, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic wolf head and neck, strict left side profile view, camera looking at the character's left side, head turned 90 degrees to the left, long straight muzzle with a clear stop between the eyes, pointed upright ear, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic wolf head and neck, strict right side profile view, camera looking at the character's right side, head turned 90 degrees to the right, long straight muzzle with a clear stop between the eyes, pointed upright ear, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Nuca** (referencia: el frente)

```
Same character as the reference image, exactly the same ears, head shape and skin, semi-realistic anthropomorphic wolf head and neck, strict back view, seen from directly behind, back of the head and the nape of the neck, two upright pointed ears seen from behind, narrow skull, the face is NOT visible, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los cuatro, si hay campo)

```
fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing, accessories, text, shadows, hollow neck, open tube, short muzzle, cat, fox, dog breed, floppy ears
```

## 7. Vulpina (zorro)

Archivo final: `vulpino_busto_v2.glb`

**1. Frente** (sin referencia)

```
Semi-realistic anthropomorphic red fox (furry humanoid) head and neck, adult, androgynous, front facing, slender pointed muzzle, narrow triangular face, large upright pointed ears, almond eyes, neutral expression, mouth closed, eyes open, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic red fox head and neck, strict left side profile view, camera looking at the character's left side, head turned 90 degrees to the left, slender pointed muzzle, large upright pointed ear, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic red fox head and neck, strict right side profile view, camera looking at the character's right side, head turned 90 degrees to the right, slender pointed muzzle, large upright pointed ear, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Nuca** (referencia: el frente)

```
Same character as the reference image, exactly the same ears, head shape and skin, semi-realistic anthropomorphic red fox head and neck, strict back view, seen from directly behind, back of the head and the nape of the neck, two very large upright pointed ears seen from behind, narrow skull, the face is NOT visible, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los cuatro, si hay campo)

```
fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing, accessories, text, shadows, hollow neck, open tube, wolf, dog, cat, round face, short muzzle
```

## 8. Sauria (gecko)

Archivo final: `saurio_busto_v2.glb`

**1. Frente** (sin referencia)

```
Semi-realistic anthropomorphic gecko lizard (furry humanoid) head and neck, adult, androgynous, front facing, broad flat snout, large round eyes with vertical slit pupils, no external ears, small smooth frills on the sides of the head, smooth scaleless skin, neutral expression, mouth closed, eyes open, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic gecko lizard head and neck, strict left side profile view, camera looking at the character's left side, head turned 90 degrees to the left, broad flat snout, round eye with slit pupil, small frill on the side of the head, no ear, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic gecko lizard head and neck, strict right side profile view, camera looking at the character's right side, head turned 90 degrees to the right, broad flat snout, round eye with slit pupil, small frill on the side of the head, no ear, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Nuca** (referencia: el frente)

```
Same character as the reference image, exactly the same ears, head shape and skin, semi-realistic anthropomorphic gecko lizard head and neck, strict back view, seen from directly behind, back of the head and the nape of the neck, smooth rounded skull with small frills on both sides, no ears, the face is NOT visible, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los cuatro, si hay campo)

```
fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing, accessories, text, shadows, hollow neck, open tube, ears, fur, hair, scales, spikes, horns
```

## 9. Cérvida (ciervo)

Archivo final: `cervido_busto_v2.glb`

**1. Frente** (sin referencia)

```
Semi-realistic anthropomorphic deer (furry humanoid) head and neck, adult, androgynous, front facing, long narrow muzzle, large rounded ears pointing sideways, large dark almond eyes, NO antlers, neutral expression, mouth closed, eyes open, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic deer head and neck, strict left side profile view, camera looking at the character's left side, head turned 90 degrees to the left, long narrow muzzle, large rounded ear pointing sideways, no antlers, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic deer head and neck, strict right side profile view, camera looking at the character's right side, head turned 90 degrees to the right, long narrow muzzle, large rounded ear pointing sideways, no antlers, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Nuca** (referencia: el frente)

```
Same character as the reference image, exactly the same ears, head shape and skin, semi-realistic anthropomorphic deer head and neck, strict back view, seen from directly behind, back of the head and the nape of the neck, two large rounded ears pointing sideways seen from behind, no antlers, the face is NOT visible, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los cuatro, si hay campo)

```
fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing, accessories, text, shadows, hollow neck, open tube, antlers, horns, horse, wolf, dog
```

## 10. Lepórida (liebre)

Archivo final: `leporido_busto_v2.glb`

**1. Frente** (sin referencia)

```
Semi-realistic anthropomorphic hare (furry humanoid) head and neck, adult, androgynous, front facing, short muzzle with a split upper lip, very long ears pointing straight up, large round eyes set on the sides of the head, neutral expression, mouth closed, eyes open, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic hare head and neck, strict left side profile view, camera looking at the character's left side, head turned 90 degrees to the left, short muzzle with a split upper lip, very long ear pointing straight up, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic hare head and neck, strict right side profile view, camera looking at the character's right side, head turned 90 degrees to the right, short muzzle with a split upper lip, very long ear pointing straight up, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Nuca** (referencia: el frente)

```
Same character as the reference image, exactly the same ears, head shape and skin, semi-realistic anthropomorphic hare head and neck, strict back view, seen from directly behind, back of the head and the nape of the neck, two very long ears pointing straight up seen from behind, the face is NOT visible, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los cuatro, si hay campo)

```
fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing, accessories, text, shadows, hollow neck, open tube, short ears, floppy ears, cat, fox, visible teeth
```

## 11. Aviar (halcón)

Archivo final: `aviar_busto_v2.glb`

**1. Frente** (sin referencia)

```
Semi-realistic anthropomorphic hawk (furry humanoid) head and neck, adult, androgynous, front facing, short curved closed beak, large forward-facing eyes, smooth bare skin with no feathers, no crest, neutral expression, mouth closed, eyes open, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, symmetrical, sculpted 3D clay render, soft studio lighting, plain grey background, no shadows, no accessories, game character
```

**2. Perfil izquierdo** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic hawk head and neck, strict left side profile view, camera looking at the character's left side, head turned 90 degrees to the left, short curved closed beak, large round eye, no feathers, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**3. Perfil derecho** (referencia: el frente)

```
Same character as the reference image, exactly the same face, ears, muzzle and skin, semi-realistic anthropomorphic hawk head and neck, strict right side profile view, camera looking at the character's right side, head turned 90 degrees to the right, short curved closed beak, large round eye, no feathers, neutral expression, mouth closed, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**4. Nuca** (referencia: el frente)

```
Same character as the reference image, exactly the same ears, head shape and skin, semi-realistic anthropomorphic hawk head and neck, strict back view, seen from directly behind, back of the head and the nape of the neck, smooth rounded skull with no feathers, no crest, no ears, the face is NOT visible, smooth bare skin with NO fur and NO hair and NO whiskers anywhere, matte uniform neutral tan skin tone, long straight neck of about half the width of the head, cut flat and horizontal at the bottom, no shoulders, no chest, same grey background, same soft studio lighting, no shadows, no accessories, game character
```

**Negativo** (en los cuatro, si hay campo)

```
fur, hair, mane, whiskers, fluff, ruff, feathers, three-quarter view, different animal, clothing, accessories, text, shadows, hollow neck, open tube, open beak, feathers, hair, long beak, crest, ears
```

## 12. Después, con Claude

1. La cabeza de Tripo se abre en Blender y se mide.
2. Se reduce a unos 10 000 triángulos y se le quita el ruido de relieve.
3. Se modifica ligeramente: proporciones al tamaño de la cabeza del juego, cuello al grosor del cuello del cuerpo y unión limpia con el torso.
4. Se prueba en el editor con el pelo y el pelaje encima.

## 13. Licencia

Lo generado en el plan de pago de Tripo3D es propio y va bajo **CC BY-SA 4.0**. Hay que anotarlo en `LICENCIAS.md` (Tripo3D, plan de pago) antes de subir archivos derivados al repositorio. Los `.glb` pesan unos 8 MB y `.gitignore` no los excluye: está pendiente decidir si van al repositorio.
