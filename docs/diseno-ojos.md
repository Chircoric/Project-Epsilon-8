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

## 6. Fase 2 hecha (2026-12-12): el ojo vivo en el juego

Solo en la raza humana. Comparación en `ojo_vivo_juego.png`. Arriba están las tres filas de antes y después, de frente, a 15° y a 345°. Abajo, el iris azul y el gris.

**Malla** (`BuildLivingEyes`, en `game/src/AvatarMesh.cpp`). No hace falta rehacer `avatar.bin`:
- Al montar el aspecto (`GameModels.cpp`), a cada lado de la malla «ojos» de MakeHuman, ya mezclada, se le ajusta una esfera por mínimos cuadrados.
- En su lugar se genera un globo de 44 anillos y 56 segmentos con la córnea abombada. Las medidas, en radios del globo, son las del prototipo.
- Los huesos se copian del vértice viejo más cercano y la pieza «iris» ya no se dibuja.
- Las coordenadas llevan el marco del ojo: `uv` = (x, y) y `u2` = z, en radios. La x apunta a la nariz y la y hacia arriba. En `v2` va el lado: +1 si la nariz queda hacia +X de la malla.
- Trampa: `toMesh` refleja la y y, en un lado, también la x. Por eso el giro de los triángulos depende del lado: con una reflexión se invierte y con dos se conserva. Si se equivoca, ese ojo se ve blanco, porque se dibuja por dentro.

**Texturas** (`game/assets/modelos/ojos/`, generadas con `texturas_ojo.py --juego`, bajo CC BY-SA):
- `ojo_esclerotica.png` va en el color.
- `ojo_iris.png` va en el hueco del relieve: R gris, G collar, B altura, A fibras.
- `ojo_vivo_orm.png` es un ORM liso con alfa 0,60. Es la marca del material en `mesh.hlsl`, en el rango de 0,55 a 0,75. El `ojo_orm.png` de MakeHuman lleva 0,50, y con el umbral en 0,50 el ojo viejo caía en este material y salía blanco.
- Si falta `ojo_esclerotica.png`, el juego vuelve al ojo de MakeHuman. Así se sacan las capturas del «antes»: se aparta ese archivo de la carpeta de compilación.

**Sombreado** (`ShadeLivingEye` en `engine/shaders/mesh.hlsl`):
- El vertex shader pasa, con los huesos, los ejes X y Z de la malla (`axisX`, `axisZ`) y de ellos sale el marco del ojo en la vista.
- En la córnea, el rayo de la vista se refracta con índice 1,376 y baja hasta el cono del iris en dos pasos. El iris se ve hundido y, de lado, la pupila sale ovalada.
- Iris: el tono del aspecto fuera y un collar más cálido dentro, el gris dividido por 0,72, fibras claras, criptas en sombra y una cáustica en el lado contrario a la estrella.
- Pupila analítica: su radio se estira sobre la imagen. En esta fase es fija (0,30 del iris).
- La esclerótica es equirrectangular y la costura de la sien está corregida en las derivadas.
- Normal de la córnea o del globo, lisa. Rugosidad 0,035 en la córnea y 0,12 en la esclerótica.
- Oclusión analítica de los párpados: el superior, ancho; las comisuras y el inferior, menos. Lo demás (reflejo de entorno, luz de relleno del ojo mojado, lámparas) lo pone el camino común de `ShadeMesh`.

Pendiente:
- La oclusión es analítica y no sigue la forma de los párpados de cada aspecto. Si hace falta, se puede hornear por vértice.
- No hay menisco: el borde del párpado lo dejan las pestañas.
- Pupila y mirada fijas: es la fase 3.
- Las razas siguen con su `globo_`/`retina_`/`pupila_`: es la fase 4.

## 7. Fase 3 hecha (2026-12-12): la vida del ojo

Montaje en `ojo_vivo_vida.png`: mirada fija a un lado y abajo (el párpado acompaña), la cabeza girada 20° mirando al frente y mirando a la cámara, y la pupila cerrada y abierta.

**Mirada** (`EyeGaze` en `engine/src/Models.cpp`, por tripulante y sin red):
- Cada tramo de 1,5 s trae una sacada en un momento al azar, así que salen de 0,5 a 2,5 s entre una y otra. Dura de 30 a 60 ms, según lo que salte.
- Cada destino: el 60 % de las veces, a quien mira, con un desvío de hasta 1,5°. Si no, a otra parte: hasta 12° a los lados y 7° arriba o abajo, con algo de sesgo hacia abajo.
- Siempre hay una deriva de un cuarto de grado.
- La mitad de las sacadas grandes (más de 8°, o cambiar de a quién mira) traen un parpadeo.
- La semilla es la del parpadeo (`blinkSeed`; `MeshInstance::eyeSeed` en el ojo), así que ojos y párpados de un tripulante van juntos.
- El backend pone cada fotograma, en `surfaceB` del ojo: giro, inclinación, pupila fijada y cuánto mira a la cámara.

**Ojo girado sin mover la malla** (`ShadeLivingEye`):
- El globo es una esfera; al girar, solo cambia de sitio la córnea.
- El shader traza el ojo girado a lo largo del rayo de la vista que pasa por el píxel: primer corte con la esfera o, por delante del limbo, con la esfera de la córnea, en el marco girado.
- A partir de ese punto todo sale como en la fase 2: refracción, iris, esclerótica que gira con el ojo y normal. La sombra de los párpados se queda en el marco de la cabeza.
- Mirar a la cámara: la dirección sale del rayo de vista de ese píxel, hasta 30° del frente. Cada ojo usa la suya, así que convergen solos.

**Párpados:** al mirar abajo baja el de arriba, hasta un 30 % del cierre del parpadeo (`LidFollow` en `Mesh.h`). Va con la forma `parpados_cerrados` que ya existía.

**Pupila:** sale de la luz que llega al ojo, la de la estrella y el ambiente más las lámparas cercanas, en la dirección de la mirada. Va de 0,46 del iris a oscuras a 0,20 a pleno sol. Cambia al momento, sin adaptación.

**Órdenes:** `mirada <x> <y> | camara | no` y `pupila <0-1 | no>` (`docs/pruebas.md`).

Pendiente:
- La pupila no se adapta poco a poco (haría falta guardar estado por tripulante).
- «A quien mira» es siempre la cámara: en partida no mira aún a la consola más cercana ni a otros tripulantes.
- Al mirar arriba el párpado no se levanta.
- Las razas siguen sin el ojo vivo: es la fase 4.

## 8. Fase 4 EN CURSO (parada el 2026-12-12): el ojo vivo en las razas

### Lo hecho, compilado y sin verificar del todo

- **Tabla por raza:** `LivingEyeFor(race)` en `game/src/AvatarMesh.cpp`, con la estructura `LivingEyeLook` en `AvatarMesh.h`. Fija la pupila (0 redonda, 1 ranura, 2 barra), el tamaño del iris (`irisScale`, 1 = humano), el tapetum (0 sin, 1 verde dorado, 2 azul verdoso, 3 rojizo) y el tono del blanco. Son cifras iniciales para probar.
- **Montaje** (`GameModels.cpp`):
  - `globo_<raza>` se cambia por `BuildLivingEyes(globo, &retina, irisScale)` y ya no se dibujan `retina_` ni `pupila_`.
  - `Builder::LivingEye(LivingEyeLook)` guarda en `ModelPart::eyeShape` y `ModelPart::eyeSclera` lo de la raza.
  - `GameLayer.cpp` y `main.cpp` lo pasan a `surfaceC.yzw` (pupila, iris, tapetum) y a `surfaceA.yzw` (blanco). En los dos, el `.x` va a 0 para no activar ni pelaje ni asteroide.
- **`BuildLivingEyes`, dos modos:**
  - *Globo* (humano y felino, que sí tienen esferas): ajuste de esfera como en la fase 2. El eje de reposo va hacia el centro de la retina vieja y la córnea crece con `irisScale`.
  - *Ventana* (las demás razas): sus ojos son casquetes pegados a la cabeza esculpida (`construir_cuerpos_tripo.py`, función `ojos`), no globos. Se distinguen porque en un casquete hay puntos cerca de su centro de masas y en un globo no. El casquete se queda como ventana y detrás va un globo virtual de 1,1 veces su semiancho, con el frente justo detrás de ella. El eje de reposo es la normal media del casquete.
  - En los dos modos, el eje de reposo viaja en `v2`: |v2| = 1 + a + 128 b, con a y b los grados de giro e inclinación más 64.
- **Shader** (`ShadeLivingEye`):
  - Descodifica el eje de reposo, que sustituye al frente como base de la mirada, y limita la mirada a la cámara a 30° de ese eje.
  - Escala iris, limbo, córnea y raíz con `irisScale`.
  - Pupila en ranura vertical, que de noche se abre casi a un círculo, o en barra horizontal. Con esas formas, la imagen del iris se lleva fuera de su pupila redonda.
  - Tapetum: brillo dentro de la pupila cuando la luz llega de cerca de quien mira.
  - Tinte del blanco.
  - El trazado admite el globo hasta un radio detrás del píxel (`clamp(t, -0.3, 1.0)`).

### Dónde quedó

1. **Probado y bien:** felino (globo, ranura) y vulpino (ranura) de frente, con `raza 1` y `raza 3`.
2. **Fallo encontrado:** en el cánido y el leporino no se veía la pupila y el iris salía en vetas radiales; con `pupila 1`, toda la ventana negra. Causa: algunos puntos del casquete caen lejos (en el conejo, los rayos del guion de Blender dan en las orejas o la cara) y el radio del globo salía de 8 cm.
3. **Arreglo aplicado y compilado, sin mirar en pantalla:** en el modo ventana se descartan los puntos a más de 2,5 veces la mediana de distancia y el semiancho sale de la mediana de las distancias en el plano dividida por 0,58 (los anillos son iguales). Los primeros números ya salen razonables: el cérvido (raza 8) da un radio de 1,19 cm y mira 26° hacia fuera.
4. **Queda en el código una línea de depuración** (`EPS_OJO_DEPURA`, marcada con `// DEPURA` en `AvatarMesh.cpp`, junto con `#include <cstdio>`). Imprime centro, radio y eje de cada ventana. **Hay que quitarla** al cerrar la fase.

### Plan para seguir

1. Compilar limpio (`--clean-first`: se tocaron cabeceras) y pasar las pruebas. Antes de esta fase, `epsilon_game_tests` daba un solo fallo, ajeno a los ojos: «Puente modelado en Blender», en `game_tests.cpp:9004`.
2. Sacar las 12 razas de frente y mirarlas, con `raza N`, `mirada camara`, `sinropa no 0` y `enfoque 11 1.69`. Con `EPS_OJO_DEPURA=1` en el entorno, el juego escribe en la salida de error el radio y el eje de cada ventana: deben salir entre 1 y 2 cm.
3. Si alguna raza sigue mal (pupila invisible, vetas radiales), mirar su eje de reposo. Si queda casi de canto a la cámara, el iris se ve rasante: limitar la mirada a la cámara o mezclar el eje con el frente.
4. **Pelo sobre el ojo:** en las razas de ventana, el casquete está 1,2 mm sobre la piel y el pelaje de la cara asoma por encima. La pupila vieja iba a 2,6 mm. Opción: subir la ventana un 8 % de su semiancho a lo largo de su normal, en `BuildLivingEyes`, modo ventana.
5. Afinar `LivingEyeFor`: tamaño del iris, para que se vea poco blanco; tonos; y que la ranura cerrada de día no quede demasiado fina.
6. Probar el tapetum: necesita una luz cerca de la cámara (en el editor, mirar con la estrella detrás de quien mira).
7. Comparar antes y después: el «antes» sale apartando `out/build/x64-sdl-release/modelos/ojos/ojo_esclerotica.png`.
8. Quitar la depuración, documentar aquí la fase cerrada (tabla final, capturas en `docs/`) y actualizar la memoria.

**Herramientas de captura** (`assets/modelos/avatar/ojo_prototipo/capturas/`):
- `captura_ojo.sh <nombre> <grados> [órdenes…]`, desde `EpsilonEngine`, con `CAPTURAS=<carpeta>`.
- `montar.py`: recorta y junta capturas por parejas. Se lanza con `blender --background --factory-startup --python montar.py -- salida.png x0 y0 ancho alto escala a1 b1 [a2 b2 …]`. El recuadro del editor a 1600 × 900 es x 104, ancho 416; los ojos de cerca, y 395, alto 140.

## Fuentes

- Unity HDRP, Eye Shader y Understand eyes: https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@14.0/manual/eye-shader.html y https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.0/manual/understand-eyes.html
- CryEngine, Eye Shader (paralaje del iris, malla de humedad): https://www.cryengine.com/docs/static/engines/cryengine-3/categories/1114113/pages/15728675
- Reallusion, Eyes and Eye Occlusion (oclusión y línea de lágrima): https://manual.reallusion.com/CC_and_IC_Auto_Setup_Plugin/ENU/CC_and_iC_Auto_Setup/1.2/02_for_Unreal/Eye-and-Eye-Occlusion.htm
- Foro de Unreal, paralaje del iris: https://forums.unrealengine.com/t/eye-shader-iris-parallax-effect/2364
- Blender Artists, ojo físicamente correcto (IOR 1,376 de la córnea, 1,336 del humor acuoso): https://blenderartists.org/t/modeling-a-physically-correct-human-eye/620146
- Informe de Blender sobre la refracción en EEVEE (hacerla en el sombreador): https://developer.blender.org/T60008
