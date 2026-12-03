# Plan de razas híbridas del tripulante (Tripo3D + Blender)

Revisado el 2026-11-29. **Decidido** es lo que se ha pedido; **propuesta** es lo que aún hay que confirmar o probar.

## 1. Requisitos (decididos)

1. **Modelo base desnudo pero censurado** en todo el cuerpo: sin genitales ni nada parecido. Solo se ve en mecánicas como bañarse.
2. **En el editor**, el modelo base lleva **ropa interior extendida**.
3. **La ropa es modificable.** Una prenda puede tapar manchas, piel o pelaje, pero tiene que respetar los volúmenes.
4. **Cuerpos adaptados al animal**: arco de la columna y del cuello, tipo de espalda, zona de la cola y, si acaso, las piernas.
5. **Género** de los híbridos parecido al del humano.
6. **Exceso de músculo**: una opción disponible tanto para mujeres como para hombres.
7. **Skins especiales** que concede un administrador.

Los personajes son siempre adultos: la edad de MPFB queda fija en la del adulto (0,5; por debajo mezcla la forma infantil), no hay control de edad y la altura mínima sigue en 160 cm.

## 2. Para qué sirve cada modelo de Tripo

Los modelos de Tripo no entran tal cual en el juego:

- **Busto**: es el **molde** de la cabeza (forma `craneo_<raza>`) y la fuente de la textura de cabeza y cuello. Las orejas, cuernas, cresta y pico se recortan y van como piezas aparte.
- **Figura entera**: **solo referencia** de proporciones, postura (cuello, espalda, cola, piernas) y patrón de piel.
- **Textura del cuerpo**: se prueba a pintarla sobre **nuestra propia malla** (sección 9).

## 3. Reglas comunes de las imágenes

- Figura entera en **A-pose** (brazos a 45°, piernas algo abiertas). Para la postura de la espalda y la cola hace falta también la vista **de perfil**.
- Expresión neutra, **boca cerrada**, ojos abiertos.
- **Sin** pelo largo, collares, armas, gafas ni accesorios.
- Figura entera con **top deportivo sin mangas y pantalón corto**, lisos y grises. Un traje completo taparía el patrón de piel; lo que quede cubierto lo completo yo siguiendo el patrón.
- Pedir siempre un personaje **adulto** y **andrógino**: el género lo pone el juego, y un molde ya femenino o masculino lo metería dentro del cráneo de la raza.
- Fondo liso, luz uniforme y sin sombras. Estilo semirrealista y la misma plantilla para todas las razas.

## 4. Flujo de imágenes

1. **Figura entera** (frente), en la web de Tripo o en el generador que uses. 2 o 3 intentos y quedarse con el mejor.
2. **Primer plano de la cabeza, generado aparte y en grande**, usando la figura como referencia. **No recortar** la cabeza de la figura entera: queda con muy poca resolución.
3. De cada imagen se sacan las vistas de frente, lados y espalda (multivista).
4. Las imágenes generadas se **descargan y se vuelven a subir** antes de pasar a 3D por el conector.

## 5. Plantillas

**Figura entera:**

> Semi-realistic anthropomorphic **{ANIMAL}** humanoid, adult, androgynous, athletic average build, full body, A-pose, front view, neutral expression, mouth closed, human hands with five fingers, **{PIEL}**, **{CUERPO}**, wearing a plain grey sleeveless sports top and plain grey shorts, no hair, no accessories, plain white background, even lighting, no shadows, game character, symmetrical

**Cabeza (para el busto):**

> Semi-realistic anthropomorphic **{ANIMAL}** head and neck bust, adult, androgynous, front facing, neutral expression, mouth closed, eyes open, **{PIEL}**, same character as the reference, no hair, no accessories, plain white background, even lighting, no shadows, symmetrical, game character

Para la hoja de vistas, añadir: `character turnaround sheet, front view, side view, back view`.

## 6. Las siete razas

El juego tiene siete híbridas. En `{ANIMAL}` se pone **un solo** animal, sin barras.

| Archivo | {ANIMAL} | {PIEL} | Cuidado con |
|---|---|---|---|
| `felino` | lynx | short dense fur, spotted pattern, lighter muzzle and chest | hocico corto, nariz plana, orejas con pincel |
| `canido` | wolf | short thick fur, darker back, light cheeks, throat and belly | hocico largo, «stop» marcado entre los ojos |
| `vulpino` | red fox | short fur, orange with white muzzle and chest, dark ear tips | hocico más fino que el lobo, orejas grandes |
| `saurio` | gecko lizard | fine scales, larger scales on top of head, smooth lighter belly scales | sin orejas externas; aletas o placas a los lados |
| `cervido` | deer | short smooth fur, light muzzle and throat, faint spots | **sin cuernas** (van aparte) |
| `leporido` | hare | soft short fur, lighter muzzle, cheeks and belly | orejas **rectas hacia arriba** |
| `aviar` | hawk | short smooth feathers, layered feather pattern on head | pico **cerrado**, sin plumas largas sueltas |

El vulpino usa hoy el cráneo del cánido al 85 % (`AvatarMesh.cpp`). Con molde propio necesita la forma `craneo_vulpino` y cambiar esa línea.

## 7. Cuerpos adaptados (propuesta)

Cada raza tendrá una forma `cuerpo_<raza>` sobre la misma malla, que se suma al género, la complexión y el músculo, igual que `craneo_<raza>`.

| Raza | Cuello | Espalda | Cola | {CUERPO} (prompt) |
|---|---|---|---|---|
| felino | algo adelantado | flexible, curva lumbar marcada | larga, fina, desde el sacro | slightly forward neck, flexible arched lower back, long tail |
| cánido | adelantado y grueso | pecho profundo | tupida y caída | thick forward neck, deep chest, bushy tail |
| vulpino | adelantado, más fino | ligera | muy grande | slender forward neck, light frame, very large bushy tail |
| saurio | grueso, continúa la espalda | recta y ancha, placas | base ancha desde la pelvis | thick neck flowing into the back, wide tail base, heavy tail |
| cérvido | largo y erguido | recta | corta | long upright neck, straight back, short tail |
| lepórido | corto | curvada, cadera y muslos potentes | pompón | rounded back, powerful hips and thighs, short fluffy tail |
| aviar | en S suave | pecho saliente | abanico de plumas | gently S-curved neck, prominent chest, fan of tail feathers |

**Piernas, en una segunda fase.** Primero plantígradas (pie humano) con cambios de proporción. Las digitígradas cambian el pie, las botas, las armaduras y el esqueleto. Hay que decidirlo **antes de hacer el esqueleto de animación**, que aún no existe (sentado, el juego usa las piezas viejas de cajas).

## 8. Base, ropa, género y músculo

**Base censurada**
- Revisar la malla de MPFB y alisar pezones y entrepierna, aplicando el mismo cambio a todas las formas. No se usa ningún objetivo `genitals/`.
- Las texturas tampoco dibujan anatomía.

**Ropa interior extendida** (propuesta: top o camiseta sin mangas y pantalón corto a medio muslo, la misma pieza para cualquier género). Se quita solo en las mecánicas que lo pidan.

**Ropa y volúmenes**
- Cada prenda es una capa sacada de la superficie del cuerpo, con las **mismas formas** (género, barras del cuerpo, raza). Así se deforma sola, porque el juego mezcla las formas por nombre. Las piezas sueltas (armaduras, mochila, colas) las heredan al exportar (`exportar_avatar.py`).
- Los triángulos del cuerpo cubiertos se ocultan para que no atraviesen la tela.
- Por raza: holgura según el pelaje, escamas o plumas; abertura para la cola; y variantes de cascos y sombreros para orejas, cuernas o cresta.
- Sustituye al traje pintado sobre el cuerpo.

**Género**: el mismo control continuo del humano (0 femenino, 100 masculino) para todas las razas.

**Músculo y cuerpo** (hecho): barras en el editor para musculatura, grasa, profundidad, torso, cadera, piernas y columna (`construir_barras.py`). Músculo, grasa y pecho tienen una forma por género.

**Hecho (2026-11-29):** base censurada, ropa interior («Ropa interior» en el juego, teñida con el color de detalles) y barras del cuerpo. Faltan las texturas y las formas de raza.

## 9. Texturas

Reparto propuesto: **Tripo** para el aspecto orgánico (pelaje, escamas, plumas); **Claude** para pasarlo al juego.

| Paso | Quién |
|---|---|
| Textura de la cabeza (viene con el busto) | Tripo |
| Textura del cuerpo sobre nuestra malla: importar con `use_original_uv` y retexturizar | Tripo (**prueba pendiente**: confirmar que respeta las UV y la calidad) |
| Pasar a las UV del avatar y fundir la costura del cuello | Claude |
| Separar detalle (claroscuro), relieve y **máscaras** por zonas para poder teñir | Claude |
| Patrones del editor (rayas, manchas, antifaz, degradado, tribal, brillo) como máscaras | Claude, por código |
| Telas y armaduras | Claude, por código |

- No hornear a todo color: un zorro naranja no se puede teñir de blanco. El color lo ponen el tono de piel y el color de marcas del editor.
- Si la prueba de Tripo sobre nuestra malla falla, el cuerpo se pinta por código con el busto como muestra (quedará más plano).
- En el motor: `avatar.bin` necesita una versión nueva con UV (la malla ya tiene `UVMap`) y el material del avatar, textura con teñido por máscaras.

## 10. Skins especiales (propuesta)

- Una skin es un juego de texturas y, si quiere, piezas propias. **Va incluida en los archivos del juego**; el administrador solo decide quién la puede usar.
- `AvatarLook` gana un campo `especial` (0 = ninguna).
- El **servidor** guarda las concesiones en un archivo, como las categorías (`RankBook`), y quita del aspecto cualquier skin no concedida. No copiar el desbloqueo de armaduras, que hoy se guarda en el cliente.
- Órdenes `skin dar <jugador> <skin>` y `skin quitar <jugador> <skin>`, solo para categoría **administrador o superior** (un moderador no).
- Añadir campos a `AvatarLook` cambia los mensajes de red y la línea guardada: hay que mantener la lectura de aspectos antiguos.
- Mismas reglas de licencia: propias o CC0.

## 11. Ajustes de Tripo

### Busto (el que importa)

| Ajuste | Valor | Por qué |
|---|---|---|
| Modelo | **H3.1** | La mejor forma |
| Entrada | **Multivista** (H3.1 la admite) | El hocico sale mucho mejor |
| Calidad de geometría | **Detallada** | Hocico, cejas y pómulos nítidos |
| Quad | Desactivada | Solo es molde |
| Límite de caras | 100 000 a 300 000 | De sobra para proyectar |
| Textura y PBR | Activadas, textura **detallada (4K)** | Fuente de la textura de la cabeza |
| **Delight** | **Activado** | Quita la luz pintada; el juego pone la suya |
| Generar por partes | Desactivado | No admite textura |

La simetría no está disponible en H3.1 por el conector: se iguala en Blender.

### Figura entera (referencia)

H3.1, geometría estándar, 50 000 a 100 000 caras, textura y PBR activadas, delight activado.

### Cómo generar

- **En la web de Tripo**: para las imágenes y el primer busto.
- **Conector directo de Tripo Studio** (Claude): permite elegir modelo, caras, calidad y multivista, y sacar vistas de una imagen. **No crea imágenes desde texto.** Cada generación gasta créditos: se pide permiso antes.
- El generador Tripo del complemento de Blender está apagado.

### Créditos

Plan con 6000. Las fuentes públicas no coinciden en los precios; un busto detallado con textura 4K ronda 50 a 60 según la documentación de la API. **Mirar el coste en pantalla antes de cada generación** y anotarlo con la primera raza para calcular las demás.

## 12. Montaje en Blender y en el juego (Claude)

1. **Proyección de la cabeza**: partir de la forma `craneo_*` actual, ajustar por puntos de referencia (punta de la nariz, comisuras, barbilla, ojos, raíz de las orejas) y proyectar al final con suavizado. Proyectar directamente deformaría labios, nariz y párpados en los hocicos largos.
2. Antes, **recortar** del molde las orejas, cuernas, cresta y pico.
3. **Ojos, orejas, pico y demás piezas de cabeza** no tienen formas: solo siguen el desplazamiento medio de la cabeza (`GameModels.cpp`, `MakeOrganicAvatar`). Darles formas `craneo_*` y `cuerpo_*` (el cuello arqueado las mueve y las gira); una pieza con formas ya no se desplaza además.
4. Ajustar la **cámara en primera persona** a la postura de cada raza.
5. Al esculpir o rehacer el cuerpo, respetar las reglas de `../LEEME.md`: no añadir ni borrar vértices.

## 13. Archivos y licencias

- Nombres: `<raza>_busto.glb` y `<raza>_cuerpo.glb`, en esta carpeta.
- Anotar lo generado en `LICENCIAS.md` (Tripo3D, plan de pago, CC BY-SA 4.0).
- **Pendiente de decidir**: si los `.glb` van al repositorio. Pesan mucho y hoy `.gitignore` no los excluye.
- Descargas en `Descargas\modelos cabezas animales` (fuera del proyecto). Confirmar la licencia en su página y anotarla **antes** de copiarlas:
  - `golden-eagle.zip`: probablemente [Golden eagle, Museos Virtuales de Małopolska](https://sketchfab.com/3d-models/golden-eagle-dd0552b1f93b441cbdd626a5b2abebbf), CC0 según la búsqueda; coinciden los triángulos (unos 181 000). Referencia para el aviar.
  - `cc0-forest-green-tree-frog.zip`: el archivo declara autoría `ffish.asia | floraZia.com`, sin licencia dentro. No corresponde a ninguna raza actual.

## 14. Orden de trabajo

1. **Felina**: imágenes, busto y figura. Proyección, textura y unión del cuello, vistas en Blender y en el juego.
2. Prueba de textura del cuerpo sobre nuestra malla.
3. **Cánida** (busto): comprueba la proyección de un hocico largo.
4. Corregir plantillas y proceso.
5. Las otras cinco.
6. Después: ropa por capas, skins especiales y, por último, las piernas digitígradas si se quieren.

La base censurada y la ropa interior van en el paso 1, porque la textura del cuerpo se pinta sobre ellas.

## 15. Peinados (prueba de dos, 2026-12-01)

Primero dos; si encajan, el lote (coleta, cresta, largo, moño, rastas y trenzas). El rapado va pintado en la piel. **Generados el 2026-12-01**, en `peinados/<nombre>/`; sin montar en el juego.

**Resultado**
- Los dos salen **con una cabeza y un cuello pegados**, pese a las exclusiones, en una sola malla cerrada: el interior no queda hueco. Corto: 3402 vértices, 7008 triángulos. Melena: 3687 y 7478. Sin láminas sueltas.
- La orientación cambia entre generaciones: la melena hay que girarla −90°.
- Blender 5.2 abre el GLB tal cual (`EXT_meshopt_compression`).
- Recorte de prueba, sin créditos: ajustar el busto a nuestra cabeza por la cara (separación mediana de 0,9 y 2,4 mm), borrar cara, orejas y cuello, y sacar por encima del cráneo lo que quede dentro. El **corto** queda bien, con restos bajo la oreja. La **melena** se sostiene de frente, pero deja huecos en las sienes y la coronilla, que queda aplastada.
- Para el lote, probar antes **imagen a 3D** con una referencia de peluca sin cabeza, o generar **por partes** para que el pelo salga separado.

**Ajustes del conector:** texto a 3D, familia `hd`, `v3.1-20260211`, geometría estándar, `face_limit` 8000, **sin textura** (el juego tiñe el pelo). Referencia de precio de la [API de Tripo](https://developers.tripo3d.com/en/models/v3-1): texto a 3D sin textura, ¥0,70 (unos 10 créditos). Tripo Studio puede cobrar distinto: mirar el saldo antes y después.

**Exclusiones (iguales para todos):**

> head, face, mannequin, bust, neck, shoulders, body, skin, eyes, ears, nose, mouth, stand, hat, hair accessories, thin loose strands

**Corto** (`pelo_corto_tripo.glb`):

> Short hairstyle wig, hair only, short textured crop with a slight side parting, tapered sides and nape, clean natural hairline, hollow inside shaped to fit a human head, thick solid sculpted hair clumps, semi-realistic game character hair, front facing

**Melena** (`pelo_melena_tripo.glb`):

> Shoulder-length hairstyle wig, hair only, straight hair with ends slightly curved inward, open face with a side parting, hollow inside shaped to fit a human head, thick solid sculpted hair clumps, semi-realistic game character hair, front facing

**Se acepta si:** sale solo el pelo, el interior deja sitio a la cabeza, no hay láminas sueltas y los mechones largos tienen vértices repartidos para poder deformarlos.
