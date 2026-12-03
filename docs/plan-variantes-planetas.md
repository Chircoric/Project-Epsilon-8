# Plan: 29 variantes nuevas de planetas

Escrito el 2026-11-26 para ejecutarlo con **Claude Opus**. Nada está implementado. Amplía [plan-color-planetas.md](plan-color-planetas.md): sus reglas de trabajo (sección 0), su método de medida (3) y su arquitectura (6) valen también aquí.

**24 variantes (grupos A y B) salen de los datos que el generador ya produce.** Las 5 del grupo C exigen cambiar el generador y solo se hacen con el visto bueno del usuario.

## 1. Lo que el generador produce hoy (comprobado en el código)

Las condiciones de las variantes tienen que caer dentro de esto.

| Dato | Límite | Dónde |
|---|---|---|
| Temperatura máxima de un planeta (una estrella) | ~1040 K: borde interior `0,05·√L` UA y primer planeta a ≥ 1,2 veces | `Astro.cpp:374`, `:515`, `:743` |
| Gigantes gaseosos | Solo más allá de la línea de nieve: ≤ ~155 K | `Astro.cpp:242` |
| Júpiter caliente | A menos de 0,15 UA, estrella > 0,5 masas solares, 8 %: de ~350 a ~1040 K | `Astro.cpp:252` |
| Terrestre: `ocean` | 0,29–0,90 | `Astro.cpp:127` |
| Terrestre: `iceCap` | 0–0,33 (nunca bola de nieve) | `Astro.cpp:173` |
| Desierto: `pressure` | ≤ 2 bar (nunca un Venus) | `Astro.cpp:116` |
| Lunas | Temperatura de su planeta; `pressure` = 0; `radius` 150–2600 km junto a un gigante | `Astro.cpp:178`, `:329` |
| Asteroides | Tres composiciones: carbonosa, metálica y rocosa | `Asteroids.cpp:98` |
| Acoplados por marea | Planetas no gaseosos a menos de `0,4·∛M` UA, Júpiter calientes y lunas | `Astro.cpp:514`, `:555` |

Consecuencia para el plan de color: de las clases de Sudarsky solo se ven hoy la **I, la III y la IV** (la II casi nunca; la V nunca).

## 2. Cómo se integra (rápido y sin romper nada)

- `enum class PlanetVariant` en `PlanetColor.h` y **una sola tabla** con nombre, condición, tres colores, parámetros y efecto de sombreador.
- `PlanetVariant ChooseVariant(const BodyData&, const StarData& anfitrion, std::uint32_t semilla)`: función pura, **primera regla que se cumple**, en el orden de las tablas (lo raro antes que lo común). Si ninguna se cumple, mandan las familias de [plan-color-planetas.md](plan-color-planetas.md).
- **No consumir el `std::mt19937` del generador**: movería todo el universo. El azar de una variante (columna «azar») sale de un hash propio de la semilla de elementos (apartado 6.5 del plan de color).
- **No cambiar `Materials`**: la minería y las partidas guardadas quedan igual. La variante es solo aspecto.
- `DeriveAppearance` necesita la estrella anfitriona: actualizar sus llamadas (`LookFromMaterials`, `Universe.cpp:359`, `:546`, `:835`).
- A la tarjeta: el identificador de variante y dos parámetros en el `float4` nuevo; en `sphere.hlsl`, una función por efecto del grupo B.
- Variantes heladas de lunas: fuerzan el hielo completo **en el aspecto** (el sombreador solo lo activa con `iceCap` ≥ 0,8).
- Nombre de la variante en la ficha del astro (`SciFiHud.cpp`).
- Órdenes de prueba nuevas: `variante <nombre>` (la impone al astro apuntado, para capturas) y que `buscar` acepte nombres de variante. Documentarlas en [pruebas.md](pruebas.md).

## 3. Variantes

Colores: oscuro · medio · claro, valores de pantalla. **Son decisiones de diseño inspiradas en el ejemplo real**, no mediciones.

### Grupo A: paleta y parámetros que ya existen (13)

| N.º | Variante (ejemplo) | Condición | Colores | Parámetros y notas |
|---|---|---|---|---|
| 1 | Océano global | Terrestre, `ocean` ≥ 0,82 | `#0F2F6E` `#5F7A4A` `#8E9478` | Solo islas; nubes ≥ 0,5. En terrestres los colores son mar, tierra y cumbres |
| 2 | Mundo árido | Terrestre, `ocean` ≤ 0,40 | `#1F4A6B` `#A9825A` `#C9B08A` | Poca vegetación |
| 3 | Vegetación de enana roja | Terrestre con vida, estrella < 4000 K | `#12243F` `#6A2C44` `#8A7466` | Tierra firme granate o púrpura (especulativo) |
| 4 | Desierto salino | Desierto, `rust` < 0,62 y `water` ≥ 0,008 (2 % de los desiertos) | `#B9A995` `#E3DACB` `#F7F3EA` | Llanuras claras |
| 5 | Desierto basáltico | Desierto, `iron` ≥ 0,58 y `rust` < 0,58 (13 %; con 0,42 y 0,65 era el 41 %) | `#1E1B1A` `#3E3631` `#8A6A4E` | Arena ocre en lo alto |
| 6 | Roca desnuda oscura (LHS 3844 b) | Roca acoplada, `pressure` = 0, `carbon` < 0,15, `iron` < 0,45 | `#262422` `#44403B` `#6A645C` | Sin polvo ni mares marcados |
| 7 | Lava de carbono | Lava, `carbon` ≥ 0,42 (17 %; con 0,30 era el 40 %) | `#0D0C0D` `#242021` `#C23A10` | Corteza negra, grietas rojo profundo |
| 8 | Saturno pálido | Gaseoso, < 150 masas terrestres | `#A8895F` `#DEC493` `#F3E6C4` | Bandas suaves |
| 9 | Gigante joven magenta (GJ 504 b) | Gaseoso, > 1000 masas terrestres y < 90 K | `#3A1830` `#7C3560` `#B86A8E` | El color real es una estimación |
| 10 | Júpiter negro (TrES-2 b) | Júpiter caliente ≥ 900 K y `carbon` ≥ 0,5 | `#08060A` `#161016` `#3A1C18` | Brillo rojo tenue propio. El real está más caliente |
| 11 | Subneptuno brumoso (GJ 1214 b) | Gigante helado, < 12 masas terrestres | `#8E9A94` `#B7BEB2` `#D8D6C6` | Casi sin bandas ni tormentas |
| 12 | Enano pardo rojizo (Makemake) | Hielo, < 0,06 masas y `methane` ≥ 0,25 | `#6E3E2A` `#A8694A` `#D9B49A` | |
| 13 | Enano muy rojo (Sedna) | Hielo, < 0,2 masas y < 45 K | `#3A120C` `#7A2A18` `#A84A2E` | Va antes que la 12 |

### Grupo B: un efecto nuevo en el sombreador (11)

| N.º | Variante (ejemplo) | Condición | Colores | Efecto |
|---|---|---|---|---|
| 14 | Planeta ojo | Terrestre o Hielo acoplado; azar 1/2 | `#1E4F8A` `#7C8A66` `#DCE6EE` | Mar bajo la estrella (`sunBody`), anillo de tierra y hielo en el resto |
| 15 | Océano de magma | Lava ≥ 1000 K, licencia de juego (19 % de las lavas; con 970 K era el 39 %: casi ninguna pasa de 1050 K) | `#1A0A06` `#F0701E` `#FFC75A` | Poca corteza, más fundido en la cara diurna |
| 16 | Enano de la mancha roja (Haumea) | Hielo, < 0,06 masas; azar 1/3 | `#B8C0C6` `#E8ECEF` `#8E3B2A` | Una mancha grande. Sin forma alargada: el motor no la tiene |
| 17 | Hielo acanalado (Ganimedes) | Luna helada, radio > 1800 km; azar 1/2 (3,7 % de las lunas) | `#5E544A` `#A79C8E` `#D8D4CC` | Bandas de surcos paralelos, cráteres claros |
| 18 | Luna blanca (Encélado) | Luna helada, radio < 350 km; azar 2/5 (6,4 %) | `#C9DCE4` `#E9EEF2` `#8FC4D6` | Rayas azuladas en el polo sur; muy brillante |
| 19 | Casquete rosa (Tritón) | Luna helada < 55 K; azar 1/4 (3,8 %; con < 70 K y sin azar era el 21 %) | `#9AA89A` `#CFC8C0` `#D9A89A` | Casquete polar rosado y terreno de «piel de melón» |
| 20 | Dos caras (Jápeto) | Luna helada, `carbon` ≥ 0,30, radio 500–1500 km; azar 1/2 (2,7 %) | `#2A1E17` `#6A5A4C` `#CFC9BE` | Un hemisferio oscuro y otro claro, borde irregular |
| 21 | Júpiter de dos caras (HD 189733 b) | Júpiter caliente < 900 K, o ≥ 900 K con `carbon` < 0,5 (82 % de los júpiteres calientes) | `#0C1024` `#1C3F8C` `#8A2A10` | Azul brumoso; resplandor en la cara diurna al pasar de 900 K |
| 22 | Asteroide metálico (Psique) | Asteroide, `iron` ≥ 0,8 (8 % de los asteroides con nombre) | `#4A4744` `#77716A` `#B4ACA0` | Brillo especular |
| 23 | Asteroide basáltico (Vesta) | Asteroide, `iron` < 0,8 y `carbon` < 0,3; azar 0,3 (16 %; sin azar era el 52 %) | `#55504A` `#8F877C` `#C9BFB0` | Parches pardo anaranjados `#A0714A`, gran contraste de brillo |
| 24 | Asteroide de sales (Ceres) | Asteroide, `carbon` ≥ 0,6; azar 1/4 (10 %) | `#2E2C2B` `#4A4743` `#E8EEF0` | Puñado de manchas muy blancas en un cráter |

Los asteroides con nombre, de cerca, son una malla: su superficie la pinta `mesh.hlsl` (`AsteroidSurface`) con los colores y parámetros de la variante, que `FrameBuilder` pasa en `MeshInstance::surfaceA/B/C`. Las rocas sin nombre del cinturón no tienen variante en pantalla (solo en la miniatura).

### Grupo C: requieren cambiar el generador (preguntar antes) (5)

| N.º | Variante | Qué falta | Colores |
|---|---|---|---|
| 25 | Invernadero (Venus) | Desiertos o rocas con decenas de bares | `#C9B079` `#E8D9A8` `#F7F0D2`, nubes sin rasgos |
| 26 | Bola de nieve | Terrestres con `iceCap` > 0,8 | `#B9CBD8` `#E6EEF3` `#FFFFFF` |
| 27 | Luna con bruma (Titán) | Lunas con atmósfera | `#8A5A1E` `#C8892E` `#E0A850`, borde azulado `#7C9CC8` |
| 28 | Gigante templado (clases II y III) | Gigantes migrados hacia dentro | Paletas II y III del plan de color |
| 29 | Júpiter ultracaliente (> 2200 K) | Permitir órbitas más cercanas | Cara diurna incandescente `#FFB25A` |

Cualquier cambio del generador usa un azar aparte para no mover los universos existentes, y se avisa de que cambia `Materials` (y con él la minería) en esos astros.

## 4. Lotes

| Lote | Qué | Listo cuando |
|---|---|---|
| 0 | Base: `PlanetColor` y sólidos por composición (paso 1 del plan de color), tabla de variantes, `ChooseVariant`, órdenes de prueba | Pruebas en verde y una variante impuesta se ve |
| 1 | Grupo A (1–13) | Mosaico de las 13, aprobado |
| 2 | Lunas y enanos (16–20) | Mosaico aprobado |
| 3 | Terrestre, lava y gigante (14, 15, 21) | Mosaico aprobado |
| 4 | Asteroides (22–24) | Mosaico aprobado |
| 5 | Resto del plan de color (hielos, gigantes, tono lejano, vetas, interfaz) | Según sus pasos |
| 6 | Grupo C | Solo si el usuario lo pide |

Tras cada lote: compilar, pruebas, capturas en un mosaico, preguntar si está bien o hay que pulirlo y esperar.

Los puntos de la sección 9 del plan de color siguen sin decidir: preguntarlos al llegar.

## 5. Pruebas

- `ChooseVariant` es determinista y no altera `Materials` ni el universo generado (comparar con el de antes).
- Generando muchos sistemas (varios miles de semillas), **cada variante A y B aparece al menos una vez**; imprimir la frecuencia de cada una. Si una no sale o sale casi siempre, ajustar el umbral y decirlo.
- Colores de variantes de una misma clase: ΔE2000 de los tonos medios ≥ 8.
- Las pruebas actuales siguen pasando (`game_tests.cpp:7515` ya fallaba).

## 6. Respaldo real y sus límites

Consultado mediante **resúmenes de búsqueda web**, sin leer los artículos completos:

- HD 189733 b es azul intenso: [arXiv 1307.3239](https://arxiv.org/abs/1307.3239).
- TrES-2 b refleja menos del 1 % de la luz: [Harvard Gazette](https://news.harvard.edu/gazette/story/2011/08/alien-world-is-blacker-than-coal).
- GJ 504 b, magenta apagado estimado: [NASA](https://science.nasa.gov/exoplanet-catalog/gj-504-b/).
- GJ 1214 b tiene una capa de bruma muy reflectante: [arXiv 2305.06240](https://arxiv.org/abs/2305.06240).
- LHS 3844 b, roca oscura sin aire: [arXiv 2605.00100](https://arxiv.org/pdf/2605.00100).
- Titán se ve naranja con bruma azulada: [NASA/JPL](https://www.jpl.nasa.gov/images/pia06230-cassinis-view-of-titan-natural-color-composite/).
- Casquete rosado de Tritón (mosaico de color sintetizado): [NASA/JPL](https://www.jpl.nasa.gov/images/pia00317-global-color-mosaic-of-triton/).
- Mancha roja de Haumea, deducida de su curva de luz: [arXiv 0911.0009](https://arxiv.org/abs/0911.0009).
- Manchas claras de Ceres: [NASA/JPL](https://www.jpl.nasa.gov/news/dawns-ceres-color-map-reveals-surface-diversity/).
- Albedo muy variable de Vesta: [Dawn](https://experts.arizona.edu/en/publications/color-and-albedo-heterogeneity-of-vesta-from-dawn/).
- Brillo de Encélado y contraste de Jápeto (0,4 y 0,04): [apuntes del MIT](https://ocw.mit.edu/courses/12-400-the-solar-system-spring-2006/f7654a41d734cdb6131c95387528efc0_icy_satellites.pdf).
- Planeta ojo y pigmentos púrpura son **hipótesis**: [Wikipedia](https://en.wikipedia.org/wiki/Eyeball_planet), [arXiv 2404.10105](https://arxiv.org/pdf/2404.10105).

Sin dato de color encontrado para Psique ni confirmación primaria de Ganimedes: sus paletas son invención razonada.
