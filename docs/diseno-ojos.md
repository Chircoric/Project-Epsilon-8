# Ojos del tripulante: investigación y propuesta

Estado: propuesta, sin empezar (2026-12-11). Objetivo: ojos realistas, cristalinos y con vida en todas las razas.

## 1. Qué hay ahora y por qué se ve mal

Capturas del 2026-12-11 (editor, escenario puente, `enfoque 9 1.67`, `parpadeo 0`, casco quitado con `--look 02b4050300c83c32c8c8cdff5a`; felino con `raza 1`).

**Humano** (`construir_ojos.py`, `detalle_iris.py`): ojos «high-poly» de MakeHuman sin la córnea. El iris es una lámina pegada al globo, con las normales abombadas a mano en `GameModels.cpp` para fingir la córnea. El shader lo trata como «ojo mojado» (alfa ORM 0,25-0,75 en `mesh.hlsl`): rugosidad baja y un brillo de relleno fijo.

- **Sin profundidad:** el iris está pintado en la superficie. Visto de lado no se queda «dentro» del ojo y parece una pegatina.
- **Sin córnea de verdad:** el reflejo es un punto falso y no refleja el entorno. No hay cristal.
- **Esclerótica plana**, gris uniforme, sin el rosado de las esquinas ni venillas, y sin la sombra suave del párpado superior. Por eso el ojo flota en vez de asentarse en la cuenca.
- Faltan el **menisco de lágrima** (la línea húmeda del párpado inferior) y la **carúncula** (el bulto rosa del lagrimal).
- Está **quieto**: no mira, no hace sacadas y la pupila no cambia.

**Felino** (`construir_ojos_raza.py`): una esfera blanca, un casquete de color liso (rugosidad 0,12) y una ranura negra. No tiene textura, ni córnea, ni profundidad: parece una canica de plástico.

## 2. Cómo se hace en los motores de referencia

Unity HDRP, CryEngine, Unreal (MetaHuman) y Character Creator usan las mismas piezas:

| Pieza | Qué aporta |
|---|---|
| **Refracción de la córnea en el shader** (IOR ≈ 1,376) | El iris se ve detrás de una lente y se desplaza con el ángulo de vista. Es lo que más vende la profundidad. Se hace en el propio sombreador de una sola malla, no con una córnea transparente aparte: así no hay que ordenar transparencias ni dibujar dos pasadas. |
| **Paralaje del iris** (profundidad 2,5-3 mm) | Variante barata de lo anterior. CryEngine la usa por defecto. |
| **Córnea muy lisa con Fresnel** (rugosidad 0,02-0,05; F0 ≈ 0,025) | El aspecto cristalino: refleja las luces y el entorno, no un punto pintado. |
| **Anillo límbico** | El borde oscuro entre el iris y la esclerótica. Da definición y juventud. |
| **Esclerótica con dispersión** | El blanco no es blanco: es marfil, con luz que pasa por dentro, tono rojizo y venillas hacia las esquinas. |
| **Cáscara de oclusión del ojo** | Una malla fina sobre el globo que oscurece las comisuras y bajo el párpado superior, y difumina la unión con la piel. Es lo que asienta el ojo. |
| **Malla de lágrima (menisco)** | Una tira brillante en el borde del párpado inferior. Pide poco y aporta mucha vida. |
| **Cáustica en el iris** | La córnea concentra la luz en el lado del iris opuesto a la fuente. Es lo que hace que el iris «brille». |
| **Pupila dilatable** | Escala radial del iris en la textura según la luz. |

Para el render en Blender la receta clásica es otra: un globo con el iris hundido (cóncavo), una córnea abombada aparte con IOR 1,376 y esclerótica con dispersión. En EEVEE, la refracción entre dos mallas da problemas y se recomienda hacerla en el sombreador. **Para el juego da igual cómo se vea en Blender:** lo que se ve es `mesh.hlsl`. Blender sirve para hacer la malla y las texturas y para tener una imagen de referencia con Cycles.

## 3. Propuesta para Nebulosa

### 3.1 Malla: un generador único para todas las razas

`construir_ojo.py` (sustituye a los dos guiones actuales) crea un ojo paramétrico por raza:

- **Globo de una sola malla** con la córnea abombada: esfera de 12 mm de radio y casquete de 7,8 mm que sobresale unos 2,5 mm (escalados por raza). Lleva una UV común con el iris centrado, para compartir textura y shader entre razas.
- **Menisco de lágrima:** una tira de unos 1 mm a lo largo del borde del párpado inferior. Se busca por visibilidad, igual que el canto en `crear_parpados.py`.
- **Cáscara de oclusión:** una copia del globo a 0,3 mm, con una máscara degradada (comisuras y párpado superior) que se dibuja multiplicando.
- **Carúncula** en el lagrimal (humano y razas con lagrimal visible).
- **Pivote propio por ojo** (centro del globo), para que los ojos puedan girar (§3.4). Hoy van pegados a la piel como una malla más.

### 3.2 Texturas, generadas por guion (sin fotos de terceros)

Mejora de `detalle_iris.py`:

- **Iris** de 1024 px: fibras, criptas, collarete, anillo límbico y manchas. Gris neutro para que el editor lo tiña. Opción de **heterocromía central**: un segundo tono alrededor de la pupila, muy común en la realidad.
- **Altura del iris** en un canal: alimenta la refracción y el sombreado de las criptas.
- **Esclerótica:** marfil, más rosada hacia las comisuras, con venillas finas y casi nada en el centro.
- La pupila no va pintada: la pone el shader según su forma y su dilatación.

### 3.3 Sombreado: material «ojo» propio en `mesh.hlsl`

Se aparta del «ojo mojado» genérico, con un valor propio del alfa ORM o un tipo de pieza:

1. **Refracción:** el rayo de vista se refracta en la córnea (IOR 1,376) y se corta con el plano del iris a la profundidad de la cámara anterior. Eso da la UV desplazada del iris.
2. **Córnea:** especular GGX muy liso con Fresnel, sol y segunda luz y reflejo del entorno (`EnvironmentLight`). Los reflejos pasan a ser los de verdad.
3. **Iris:** difuso con cáustica (más luz en el lado opuesto a la fuente), anillo límbico ajustable y sombra de las criptas desde la altura.
4. **Pupila** analítica: redonda, ranura vertical (felinos), ranura horizontal (cabras y ovejas) o media luna (ajolote). Se dilata con la luz de la escena.
5. **Esclerótica:** luz envolvente con tinte rojizo, como la piel, y nunca blanco puro.
6. **Opcional por raza: tapetum lucidum.** En penumbra, los ojos de los animales nocturnos devuelven la luz verdosa o dorada. Es puramente estético.

Coste: una malla pequeña con un sombreador algo más largo que el de la piel. En pantalla ocupa pocos píxeles salvo en el editor, así que no debería notarse en FPS (comprobarlo con `--no-vsync`).

### 3.4 Vida: animación en el juego

- **Sacadas:** saltos de 2-10° cada 0,5-3 s, más microsacadas pequeñas. Los dos ojos se mueven a la vez, con convergencia hacia lo que miran.
- **Mirada:** en el editor, a la cámara de vez en cuando. En partida, al jugador o a la consola más cercana.
- **Párpados que siguen la mirada:** el superior baja al mirar abajo. Se puede reutilizar la forma `parpados_cerrados` con un peso pequeño.
- **Parpadeo** (ya existe): añadir uno al terminar una sacada grande, como en la realidad.
- **Pupila** que se cierra al pasar a una zona iluminada.

Todo esto va por tripulante y sin red: cada equipo lo anima por su cuenta, a partir de una semilla como la de `blinkSeed`.

### 3.5 Por raza

Parámetros en una tabla: tamaño del globo, cuánto blanco se ve (los animales casi no lo enseñan), color de la esclerótica, forma de pupila, profundidad del iris, tapetum sí/no y color. Las razas usan la misma malla y el mismo shader.

## 4. Fases

1. **Prototipo en Blender (humano):** guion del ojo, texturas nuevas y render de referencia con Cycles (córnea con IOR real), junto a la captura actual. Sirve para aprobar el aspecto antes de tocar el motor.
2. **Shader en el juego:** material «ojo» con refracción, córnea, límbico, cáustica, pupila, oclusión y menisco. Comparación antes/después en el editor desde frente, 45° y perfil.
3. **Vida:** pivote de giro, sacadas, mirada, párpados que acompañan y pupila. Órdenes de consola para probarlo sin manos (por ejemplo `mirada x y` y `pupila 0-1`).
4. **Razas:** la tabla de §3.5, empezando por el felino.

## 5. Fase 1 hecha (2026-12-11): prototipo en Blender

Carpeta `assets/modelos/avatar/ojo_prototipo/`. No toca `avatar.blend`:

- `texturas_ojo.py` genera `iris_gris.png`, `iris_mascara.png` y `esclerotica.png` (§3.2).
- `prototipo_ojo.py` monta el ojo en las cuencas medidas: centro (±0,0307, −0,1257, 1,680) y R = 15,8 mm. Con iris de 6,6 mm, limbo de 6,9 mm y córnea de 9 mm de curvatura, la córnea sobresale 1,64 mm del globo. Renderiza con Cycles el antes y el después:
  `blender --background ../avatar.blend --python prototipo_ojo.py -- render 160` (unos 7 min en la RX 6600). `prueba [sincornea]` hace una sola toma de frente.
- `montaje.py` junta todo en `render/comparacion.png`.

Lecciones:
- **Exposición:** con la escena sobreexpuesta, AgX aplasta los oscuros hacia el gris medio y el iris se ve lavado. Se renderiza a −0,6.
- **Fibras claras:** mezcladas en modo «trama» suman gris y lavan el iris. Se aclaran con «sobreexponer color» (DODGE), que conserva el tono.
- **Gris del iris:** el nuevo se lee como dato (media 0,72 lineal) y el viejo como color (0,48 lineal). Con el mismo tono, el nuevo refleja 1,5 veces más. Hay que tenerlo en cuenta al pasar `kEyeTextureMean` y la paleta al motor.

Pendiente o flojo: el borde del iris contra la esclerótica aún se ve algo nítido de frente; la sombra del párpado superior sobre el globo es débil; el menisco apenas se aprecia a esta distancia.

## Fuentes

- Unity HDRP, Eye Shader y Understand eyes: https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@14.0/manual/eye-shader.html y https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.0/manual/understand-eyes.html
- CryEngine, Eye Shader (paralaje del iris, malla de humedad): https://www.cryengine.com/docs/static/engines/cryengine-3/categories/1114113/pages/15728675
- Reallusion, Eyes and Eye Occlusion (oclusión y línea de lágrima): https://manual.reallusion.com/CC_and_IC_Auto_Setup_Plugin/ENU/CC_and_iC_Auto_Setup/1.2/02_for_Unreal/Eye-and-Eye-Occlusion.htm
- Foro de Unreal, paralaje del iris: https://forums.unrealengine.com/t/eye-shader-iris-parallax-effect/2364
- Blender Artists, ojo físicamente correcto (IOR 1,376 de la córnea, 1,336 del humor acuoso): https://blenderartists.org/t/modeling-a-physically-correct-human-eye/620146
- Informe de Blender sobre la refracción en EEVEE (hacerla en el sombreador): https://developer.blender.org/T60008
