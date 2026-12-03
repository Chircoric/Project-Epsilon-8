# Plan: colores de los planetas y colorimetría

Escrito el 2026-11-26 para ejecutarlo con **Claude Opus**. Nada de este plan está implementado; lo único hecho es la herramienta de medida ([colorimetria.py](../tools/colorimetria.py)) y la medición de partida.

Desarrolla la parte de color de [diseno-heliosfera-color.md](diseno-heliosfera-color.md) (apartado 2 y fases C1–C3). **La heliosfera queda fuera.**

## 0. Reglas del trabajo

- Leer antes `CLAUDE.md` y el diseño citado. Responder y comentar en español.
- **Un cambio cada vez.** Tras cada paso: compilar, pasar pruebas, capturar antes y después, medir, enseñar las capturas y preguntar si está bien o hay que pulirlo. No empezar el siguiente sin el sí.
- **Las texturas ya están aprobadas** (continentes, nubes, rugosidad, cráteres, cañones, hielos, tormentas de los gigantes, lava, Sol). Se cambian **colores**, no formas, ruidos ni relieve. Donde este plan altere un aspecto aprobado pone **(pide visto bueno)**.
- Sin commit salvo que se pida. Código nuevo con la cabecera AGPL. Tras tocar una cabecera C++, `--clean-first`.

## 1. Cómo se colorea hoy

```
SampleMaterials (Astro.cpp:86)  →  Materials: iron, silicate, water, ices, gas, rust, sulfur, carbon, methane…
ElementsOf (Astro.cpp:799)      →  12 elementos          Mineral (Astro.cpp:200)  →  color del suelo
DeriveAppearance (Astro.cpp:1028) y GasColors (:220)  →  Appearance: a, b, c, atmósfera
LookFromMaterials (Universe.cpp:359)  →  SurfaceLook
addSphere (SdlGpuBackend.cpp:979)     →  GpuSphere, 208 bytes (SdlGpuBackend.h:199)
sphere.hlsl                           →  Terrestrial:273, GasGiant:468, Lava:654, Rock:883
```

**Espacio de color.** La escena es `R16G16B16A16_FLOAT` y el destino `R8G8B8A8_UNORM`, sin conversión sRGB: los valores de la paleta son **valores de pantalla**. La luz los multiplica (`PSSphere`), con el color de la estrella suavizado (`SoftColor`, Universe.cpp:182), y `ToneMap` (post.hlsl:116) comprime a partir de 0,6. **No añadir conversión a lineal**: cambiaría todo el juego.

**Colores fijos en el sombreador** (no salen de los materiales). Los números de línea son de hoy:

| Dónde (`sphere.hlsl`) | Qué fija | Consecuencia |
|---|---|---|
| 906–908 | Variante «Marte» si `Hash(semilla) < 0,55` o el mineral tira a rojo | Más de la mitad de las rocas salen oxidadas **por azar** |
| 915–919 | Óxido y marcas de basalto | Paleta única |
| 986–989 | Polvo cálido en lo hondo | Tiñe de rojizo **toda** roca |
| 1055–1070 | `dustTone (0,86 0,66 0,50)` y naranja intenso | Tiñe de rojizo **toda** roca |
| 928–951, 960, 1044 | Mercurial azul y oro | Todos iguales |
| 1101–1245 | Tres mundos de hielo elegidos por `Hash(semilla)` (1106) | El color no dice nada de la composición |
| 583–585, 616, 638 | Cremas de los gigantes | Los helados salen azul apagado con vetas pardas |
| 305–310, 360 | Biomas terrestres | Correcto, se queda |
| 671–672 | Calor de la lava | Correcto, se queda |

Además, `LookTint` (Universe.cpp:376) pinta de lejos y en el mapa con `(a + b) / 2`: **no coincide** con lo que se ve de cerca cuando el sombreador usa colores fijos (hielos, Mercurial, óxidos).

## 2. Medición de partida

Modo foto (`foto 2.6 20`), media del 75 % central del disco. Mosaico en [color_planetas_antes.png](color_planetas_antes.png): por filas, terrestre ×3 y roca ×3; desierto ×3 y luna ×3; hielo ×3 y mercurial ×3; lava ×3 y gaseoso ×3; helado ×3.

| Clase | Muestras (semilla:n) | L\* | C\* | h° | Observación |
|---|---|---|---|---|---|
| Terrestre | 1, 13, 16 | 55–62 | 0–2 | — | Bien: nubes, mar y tierra |
| Roca | 1:1, 1:2, 3:1 | 41–44 | 24–29 | 57–59 | **Igual que un desierto** |
| Desierto | 1:1, 8:2, 9:2 | 36–50 | 25–29 | 56–61 | |
| Luna rocosa | 1:1, 1:2 | 44–48 | 26 | 58–61 | **Igual que un desierto** |
| Luna helada | 1:3 | 52 | 3 | — | Banda oxidada sobre el hielo |
| Hielo claro | 1:1 | 89 | 5 | 65 | |
| Hielo azul | 5:2, 7:2 | 28 | 38–39 | 291 | Los dos casi idénticos |
| Mercurial | 6, 11, 20261105 | 43–46 | 6–11 | azul 291 y oro 77–88 | Los tres iguales |
| Lava | 3, 5, 7 | 26–35 | 18–21 | 59–64 | Bien |
| Gaseoso | 1:1, 1:2, 1:3 | 37–40 | 11–12 | 69–75 | Mucho más oscuro que Júpiter |
| Gigante helado | 2, 3, 4 | 29–32 | 10–14 | 274–302 | Lejos de Urano y Neptuno |
| Júpiter caliente | — | — | — | — | **Sin medir**: no salió ninguno en las semillas 1–45 |

**Diagnóstico:** el color de roca, desierto y luna no distingue la composición, así que hoy no puede servir de pista para minar. Es lo primero que hay que arreglar.

`buscar` solo ha encontrado astros del sistema de partida en cada semilla: para ver una clase se cambia de `--seed`.

## 3. Colorimetría

### Método

- Medida en CIELAB (L\* claridad, C\* saturación, h° tono), blanco D65. La media de píxeles se hace en luz lineal.
- Distancia entre colores: **ΔE2000**.
- Cada paleta se define bajo luz blanca. La estrella y la nebulosa la tiñen después.
- Objetivos sobre la **imagen renderizada** (`foto 2.6 20`), no sobre el hexadecimal: el sombreador multiplica y satura (`ground *= 1.45`, línea 903).

```
python -I tools/colorimetria.py captura.png
python -I tools/colorimetria.py --referencias
```

(En este equipo, con el Python de Ansys. No necesita numpy ni Pillow.)

### Referencias reales

Albedos geométricos B, V y Rc de Mallama, Krobusek y Pavlov (2017), tabla 7 ([arXiv 1609.05048](https://arxiv.org/abs/1609.05048)), leídos del PDF. Conversión **aproximada**: rojo = Rc, verde = V, azul = B, con el Sol como blanco y curva sRGB.

| Planeta | B | V | Rc | Tono (canal mayor = 1) | Con brillo (lineal × 1,3) | L\* C\* h° |
|---|---|---|---|---|---|---|
| Mercurio | 0,105 | 0,142 | 0,158 | `#FFF3D5` | `#7D7767` | 50 · 10 · 93 |
| Venus | 0,658 | 0,689 | 0,658 | `#FAFFFA` | `#EEF3EE` | 95 · 3 · — |
| Tierra | 0,512 | 0,434 | 0,392 | `#E3EDFF` | `#BDC6D5` | 80 · 9 · 270 |
| Marte | 0,088 | 0,170 | 0,250 | `#FFD7A0` | `#9A815F` | 56 · 23 · 79 |
| Júpiter | 0,443 | 0,538 | 0,513 | `#FAFFEA` | `#D5DAC8` | 86 · 10 · 120 |
| Saturno | 0,339 | 0,499 | 0,646 | `#FFE4C0` | `#ECD3B1` | 86 · 20 · 79 |
| Urano | 0,561 | 0,488 | 0,264 | `#B6F0FF` | `#9ED1DE` | 81 · 18 · 222 |
| Neptuno | 0,562 | 0,442 | 0,226 | `#AAE5FF` | `#93C8DE` | 78 · 20 · 235 |

Límites: son tres bandas, no una integración con las funciones del ojo (el tono puede fallar unos 15°), y son medias del disco entero, con nubes. Sirven para el **orden de claridad** y la **familia de tono**. Coinciden con Irwin y otros (2024, [nota de Oxford](https://www.ox.ac.uk/news/2024-01-05-new-images-reveal-what-neptune-and-uranus-really-look-0)): Urano y Neptuno son de un azul verdoso pálido parecido, Neptuno algo más azul.

No se han conseguido datos numéricos verificados de minerales, Ío, Europa, Plutón ni de las clases de Sudarsky: **esas paletas son decisiones de diseño**. El artículo [arXiv 2508.13368](https://arxiv.org/abs/2508.13368) da colores RGB del sistema solar (con Titán); no se pudo extraer su tabla y vale la pena cotejarla.

## 4. Colores típicos por tipo de planeta

### 4.1 Sólidos sin océano (roca, desierto, luna, asteroide)

El tipo sale de los **materiales**, con pesos continuos (nada de saltos). Base: gris basáltico; encima, en este orden:

| Peso | Fórmula de partida | Variante |
|---|---|---|
| `wFe` | `smoothstep(0,35, 0,55, iron)` | Ferroso |
| `wSi` | `smoothstep(0,25, 0,12, iron) · (1 − carbon/0,2)`, acotado a 0–1 | Silicato claro |
| `wC` | `smoothstep(0,12, 0,32, carbon)` | Carbonáceo |
| `wOx` | `smoothstep(0,18, 0,45, rust)` | Óxido |
| `wS` | `smoothstep(0,15, 0,50, sulfur)` | Azufrado |

Con los rangos del generador: la roca (`rust` 0–0,3) queda gris o parda, el desierto (`rust` 0,4–0,95) oxidado y las lunas pegadas a un gigante (a menos de 8 radios; `sulfur` 0,4–0,9) amarillas. El hierro de los rocosos baja con la distancia a la estrella (`RockyBulk`, Astro.cpp:72), así que los interiores tenderán a ferrosos y los exteriores a claros.

| Variante | Oscuro | Medio | Claro | L\* | C\* | h° |
|---|---|---|---|---|---|---|
| Gris basáltico (Luna), algo frío | `#353F44` | `#6C797F` | `#9CA9B0` | 42–52 | ≤ 7 | 220–250 |
| Ferroso, pardo rojizo | `#412D23` | `#715649` | `#9F8274` | 34–44 | 10–17 | 45–65 |
| Silicato claro, crema | `#726656` | `#AC9D88` | `#D9CAB4` | 55–68 | 5–13 | 70–95 |
| Carbonáceo, sepia | `#231C18` | `#413833` | `#635954` | 22–33 | ≤ 8 | 45–70 |
| Óxido (el actual) | `#4D2B1C` | `#A85730` | `#E69E66` | 38–52 | 24–32 | 52–66 |
| Azufrado (Ío) | `#7A5A1E` | `#CFA83A` | `#F0DE86` | 62–76 | 35–55 | 85–102 |

Los hexadecimales y los rangos son la **meta del suelo ya renderizado**; los colores de entrada (`a`, `b`, `c`) se ajustan midiendo, porque el sombreador los multiplica y satura (líneas 903 y 1049).

**Ojo: `mars` (línea 907) no es solo color.** También decide el cañón (908, 955–956, 1073–1078), la aspereza de los cráteres (910), la escala y altura del relieve (972–976), la densidad y las capas de cráteres (997, 1004–1008), los mares (960–961) y la saturación (1049). Por eso:

- **Color:** usa `wOx` continuo (915–921, 960–961, 1049). Los tintes cálidos de 988–989 y 1055–1070 se **multiplican por `wOx`**; en las demás variantes esos mismos campos de ruido modulan los tonos oscuro, medio y claro de su fila.
- **Forma:** usa un interruptor aparte, `marsShape = wOx > 0,5`, para que el aspecto rojizo aprobado (cañón, llanuras suaves, más cráteres) siga yendo con los mundos oxidados. Se quita el `Hash` de la línea 906. **(pide visto bueno)**: algunos mundos cambiarán de relieve entre las dos variantes ya aprobadas, sin que ninguna de las dos se modifique.

### 4.2 Hielo

Se conservan las tres variantes aprobadas; **las elige la composición**, no la semilla.

| Variante | Regla de partida | L\* · C\* · h° |
|---|---|---|
| Plutón (crema y tolinas) | `rust ≥ 0,12` | 60–78 · 10–24 · 50–80 |
| Océano helado azul | si no, `methane ≥ 0,25` | 25–35 · 30–42 · 280–295 |
| Europa (blanco con fracturas) | el resto | 80–92 · ≤ 10 · — |
| Hielo sucio (nueva, tipo Calisto) **(pide visto bueno)** | `carbon ≥ 0,2` y sin tolinas | 35–50 · ≤ 8 · — |

La variante gruesa va con `iceCap` alto; en un suelo con casquete parcial, el resto usa la tabla 4.1.

### 4.3 Mercurial **(pide visto bueno)**

Se mantiene el azul y oro (color realzado, elegido antes). Para que no sean iguales: la proporción de oro sube con `sulfur` (0–0,08) y la saturación del azul con `iron` (0,45–0,70). Objetivo: L\* 38–52 y diferencias visibles entre tres semillas (ΔE2000 de las medias ≥ 6).

### 4.4 Lava y terrestre

- **Lava:** solo la corteza: `carbon` la ennegrece, `sulfur` deja depósitos amarillo verdosos junto a las grietas. El calor sigue saliendo de la temperatura. L\* 22–36, C\* 15–24.
- **Terrestre:** sin cambios de paleta. La arena (`peak`) puede seguir a `rust`. L\* 50–65.

### 4.5 Gigantes gaseosos (clases de Sudarsky) **(pide visto bueno: cambia el aspecto aprobado)**

| Clase | T (K) | Oscuro | Medio | Claro | Objetivo L\* · C\* · h° | Hoy |
|---|---|---|---|---|---|---|
| I, amoníaco | < 150 | `#805433` | `#D9B380` | `#F5E8CC` | 55–68 · 10–22 · 65–90 | 37–40 |
| II, agua | 150–350 | `#8C8580` | `#D9D9D1` | `#FAFAF7` | 65–78 · ≤ 6 · — | sin medir |
| III, sin nubes | 350–900 | `#1A2E66` | `#3357A8` | `#668FDB` | 40–55 · 28–42 · 255–285 | sin medir |
| IV, alcalinos | 900–1400 | `#1A1214` | `#4D2E29` | `#85523D` | 14–26 · 6–15 · 25–55 | sin medir |
| V, silicatos | > 1400 | `#4D140A` | `#B34014` | `#FF9933` | 45–62 · 30–50 · 40–70 | sin medir |

Con el generador actual solo se ven las clases I, III y IV (la II casi nunca; la V nunca): ver la sección 1 de [plan-variantes-planetas.md](plan-variantes-planetas.md).

Los hexadecimales son los actuales de `GasColors`; lo que hay que subir en la clase I es la **claridad en pantalla** (mezclas de 584–590 y oscurecimiento de borde, línea 1729), no el tono. La clase decide el color; `sulfur` y `carbon` lo matizan como ahora (Astro.cpp:1067–1068).

### 4.6 Gigantes helados **(pide visto bueno)**

Azul verdoso pálido y **poco contraste**, con las mismas tormentas muy suaves.

| Metano | Oscuro | Medio | Claro | Objetivo L\* · C\* · h° |
|---|---|---|---|---|
| Poco (Urano) | `#7FBCC4` | `#A6D6DC` | `#CFEBEE` | 62–75 · 14–24 · 205–230 |
| Mucho (Neptuno) | `#5E96BE` | `#86B9DA` | `#B4D8EE` | 55–68 · 20–30 · 230–255 |

En el sombreador, los cremas fijos (583–585, 616, 638) deben salir de la paleta cuando el planeta es un gigante helado, y el contraste de estrías, marmoleado y tormentas se reduce a un tercio.

## 5. Pigmentos de los elementos (vetas)

Una sola tabla en la CPU. ΔE2000 mínimo entre dos familias: **14,8** (azufre y uranio).

| Familia | Elementos | sRGB | L\* · C\* · h° | Patrón |
|---|---|---|---|---|
| Hierro | Fe | `#A8492A` | 43 · 52 · 45 | grano |
| Azufre | S | `#EBE05A` | 88 · 66 · 101 | halos |
| Cromo y plomo | Cr, Pb | `#E8761C` | 62 · 75 · 58 | motas grandes |
| Carbono y titanio | C, Ti | `#2E2B29` | 18 · 2 · — | llanuras |
| Cobre | Cu | `#12998F` | 57 · 35 · 187 | vetas ramificadas |
| Níquel | Ni | `#4FA64C` | 61 · 59 · 139 | puntos |
| Cobalto | Co | `#2C4DB0` | 36 · 61 · 293 | bandas |
| Manganeso | Mn | `#8B4CA8` | 44 · 58 · 318 | nubes |
| Uranio y torio | U, Th | `#9FE330` | 83 · 87 · 122 | estrellas |
| Oro y plata | Au, Ag | `#BE8A1C` | 61 · 61 · 80 | hilos |
| Grupo del platino | Pt, Pd, Ir, Rh, Os | `#C6D6F0` | 85 · 15 · 270 | destellos |
| Wolframio y afines | W, Re, Mo, Nb, Ta | `#647A96` | 51 · 18 · 267 | rayas cruzadas |
| Magnesio (olivino) | Mg | `#6F7436` | 47 · 35 · 109 | grumos |
| Calcio, aluminio y hielos | Ca, Al | `#F4EDD6` | 94 · 12 · 97 | escarcha |
| Silicio | Si | `#9E9384` | 62 · 10 · 81 | fondo |
| Metano (atmósfera) | CH₄ | `#86D3E0` | 80 · 25 · 214 | — |

Con daltonismo simulado (Viénot y otros, 1999) varios pares caen a ΔE 2,5–5 (cromo/oro, hierro/magnesio, platino/metano, azufre/uranio, cobalto/manganeso). **El patrón es obligatorio** y la paleta alternativa debe separar esos pares por claridad (ΔE2000 ≥ 10 en deuteranopía y protanopía).

Fe, Mg, Si, Ca, Al, C y S son los que forman el **tono base** (sección 4); como veta solo aparecen si están enriquecidos.

**Veta** (del diseño): `f = fracción del astro / fracción típica`; si `f ≥ umbral` (decidido el 2026-11-29: 3 para Cr y Mn, 10 para los demás; antes 3 para todos), `peso = clamp(log10(f) / log10(30), 0, 1)`; cubrimiento `0,1 + 0,3 · peso`. Se pintan las **tres** de más peso. Ocultación: `visibilidad = (1 − nubes) · (1 − min(1, presión / 10 bar))`. Solo de cerca: aparecen entre unos 120 y 300 px de radio en pantalla.

**Hecho (2026-11-29), solo los datos:** la tabla, el peso, el cubrimiento, la visibilidad y `VeinsOfBody` en `PlanetColor`, y `TypicalElementsOf` (puntos 1 y 6 del apartado 6, en lo que toca a las vetas). Falta dibujarlas. Con esos umbrales y sin lantánidos, el 40 % de los sólidos tiene alguna; el manganeso, el 3,9 %, y el níquel nunca (medición y pendiente en [diseno-heliosfera-color.md](diseno-heliosfera-color.md)).

## 6. Cambios de arquitectura

1. **`PlanetColor.h` / `PlanetColor.cpp`** (motor): las paletas de la sección 4, los pigmentos de la 5, los pesos y las conversiones a CIELAB y ΔE2000 para las pruebas. `Mineral`, `GasColors` y `DeriveAppearance` la usan.
2. **Datos nuevos a la tarjeta:** campos explícitos en `Appearance`, `SurfaceLook` y `GpuSphere`: un `float4` de composición (`wOx`, `wS`, `wC`, variante de hielo) y, en el paso 5, tres `float4` de veta (rgb y peso). No reutilizar el alfa de `a`, `b`, `c`. Actualizar `kStride` en `sphere.hlsl` y comprobar el halo de estrellas y la miniatura. `DefaultLook` y `MoltenLook` deben inicializarlos.
3. **Pesos restantes** (`wFe`, `wSi`): ya mezclados en `a`, `b`, `c` desde la CPU.
4. **Tono lejano:** añadir `tint` a `SurfaceLook`, calculado en la CPU con la misma paleta; `LookTint` lo devuelve.
5. **Semilla de elementos:** hoy `Session.cpp:772` hace `sistema·1000 + índice + 1`. Pasarla a una función de `Astro.h` que usen el juego y `Universe.cpp`, **sin cambiar el valor** (las partidas guardadas y la minería dependen de él).
6. **Fracción típica:** `AllElementsOf` necesita un modo sin variación ni vetas para calcular `f`.

## 7. Pasos

| Paso | Qué | Listo cuando |
|---|---|---|
| 1 | `PlanetColor` y sólidos por composición (4.1) | Roca, desierto y luna azufrada se distinguen; medias dentro de su rango; cada mundo usa una de las dos formas de relieve actuales, sin retocarlas |
| 2 | Hielo y Mercurial por composición (4.2, 4.3); lava (4.4) | La variante coincide con la regla en tres semillas de cada una |
| 3 | Gigantes (4.5, 4.6) | Aprobado con antes y después; rangos cumplidos |
| 4 | Tono lejano coherente | El punto lejano y el mapa dan ΔE2000 ≤ 10 respecto a la media de cerca |
| 5 | Vetas (sección 5) y visibilidad | Un astro con veta de Cu enseña turquesa de cerca; con nubes totales, nada |
| 6 | Interfaz: muestra de color en el análisis, leyenda, patrones, daltonismo, ayuda de gases de los gigantes | Cada elemento con color tiene muestra a luz blanca |

Para medir las clases que faltan (II a V y Júpiter caliente), añadir en el paso 3 una orden de prueba que cambie los materiales y la temperatura del astro objetivo, y anotarla en [pruebas.md](pruebas.md) junto a `colorimetria.py` y la clase `mercurio` de `buscar`.

## 8. Pruebas

En `engine_tests.cpp`:

- Mismos materiales y semilla, mismo color y mismas vetas.
- Pesos siempre entre 0 y 1 y continuos (un paso de 0,01 en un material no mueve el color base más de ΔE 3).
- Cada variante, con materiales típicos, cae en su familia de tono; desierto y roca típicos distan ΔE2000 ≥ 12.
- Pigmentos: ΔE2000 ≥ 14 entre familias; W, Re, Co, Nb, Pt, Pd, Ir, U y Th tienen pigmento.
- Sin vetas, sin manchas; `clouds = 1` da visibilidad 0; veta con `f ≥ 10` da peso ≥ 0,6; Cr y Mn tienen veta desde `f ≥ 3`.

Deben seguir pasando las de color y aspecto que ya hay (`engine_tests.cpp` ~912–945; `game_tests.cpp` ~3230–3240: más hierro, más oscuro). `game_tests.cpp:7515` (puente modelado) ya fallaba antes.

En pantalla: capturar las semillas de la sección 2 y medir. Tolerancia sobre los rangos: L\* ±3, C\* ±3, h° ±6.

```
epsilon_game.exe --frames 100 --seed 1 --mode 2 --no-tutorial --save prueba.sav --cmd creativo --cmd revelar --cmd "buscar roca 1" --cmd "foto 2.6 20" --screenshot roca.png
```

## 9. Pendiente de decidir (preguntar al llegar)

- Hielo sucio como cuarta variante.
- Si los gigantes pasan a colores más claros y los helados a pálidos, o se quedan como están.
- Si Mercurial sigue en color realzado.
- Umbrales de los pesos y de «cerca»: cifras de partida, se afinan mirando.
