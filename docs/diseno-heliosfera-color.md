# Diseño: heliosfera en la nebulosa y color de los planetas

Implementado (2026-11-29): **H1** (radio de la heliosfera) y **C1** (pigmentos y vetas), solo en el motor y con pruebas; el juego todavía no usa ni enseña nada de ello. El resto está sin hacer. Las cifras con «(propuesta)» son de partida y se discuten; las marcadas «(realista)» salen de la astrofísica real (ver «Fuentes»). Las cifras de juego irán a [Balance.h](../game/include/game/Balance.h) cuando se implemente.

Dos mecánicas, independientes pero con el mismo hilo: **la nebulosa es un medio con presión, y los planetas enseñan por fuera lo que tienen por dentro**.

---

## 1. Heliosfera: una burbuja casi vacía dentro de la nebulosa

### La idea física

El viento de una estrella empuja contra el gas que la rodea. Donde su empuje iguala la presión del gas exterior se forma una burbuja: **la heliosfera** (en general, *astrosfera*). Dentro hay plasma estelar y casi nada más; fuera, la nebulosa.

Radio de la frontera (la «heliopausa»), por balance de presiones:

```
R = √( Ṁ · v / (4π · P_ext) )
```

- `Ṁ`: pérdida de masa del viento (kg/s). `v`: velocidad del viento (m/s). `P_ext`: presión total del gas exterior (Pa), térmica más cinética.
- **Comprobación con el Sol:** Ṁ = 2·10⁻¹⁴ M☉/año (1,3·10⁹ kg/s), v = 400 km/s y P_ext/k = 10⁴ K·cm⁻³ (medio interestelar local, 1,4·10⁻¹³ Pa) dan **114 UA**. Voyager 1 cruzó la heliopausa a 121,6 UA en 2012 (realista).
- **Choque de terminación:** el viento pasa de supersónico a subsónico a 0,77 R (94 UA frente a 121,6 UA en el Sol, realista; `kTerminationShock`).

El radio crece con √(Ṁ·v) y baja con √P. Por eso una enana en el corazón de una nebulosa densa queda con una burbuja diminuta, y una estrella O o B la tiene enorme.

### Qué aísla y qué no

| Cosa | ¿La detiene la burbuja? |
|---|---|
| Gas ionizado y plasma de la nebulosa | **Sí** |
| Polvo cargado y granos pequeños | **Sí, en buena parte** (Ulysses vio el polvo filtrado en la heliopausa) |
| Granos grandes de polvo | No: pasan |
| Átomos neutros | Pasan, con algo de pérdida |
| Rayos cósmicos | Se frenan parcialmente |
| **La luz** | **No.** El naranja de la nebulosa sigue entrando; la burbuja aísla la materia, no la vista |

La burbuja no es un vacío absoluto: el viento llena su interior de plasma tenue (en el Sol, unos 5 cm⁻³ a 1 UA). Es «vacío» respecto a la nebulosa, que ya es casi vacío para nuestra escala (10³–10⁴ cm⁻³ es mejor que un vacío de laboratorio común).

### Tabla de viento por clase de estrella

Un valor por clase (`WindOf`, en `Astro.cpp`). Dentro de una clase las estrellas reales varían mucho: en las B, más de mil veces entre las calientes y las frías.

| Clase | Ṁ (M☉/año) | v (km/s) | Radio vs. Sol | Apoyo |
|---|---|---|---|---|
| M | 1·10⁻¹⁴ | 400 | ×0,71 | Orden de magnitud. Wood y otros ven vientos débiles (Próxima: menos de 0,2 soles, discutido) |
| K | 1,5·10⁻¹⁴ | 400 | ×0,87 | De memoria |
| G | 2·10⁻¹⁴ | 400 | ×1 | De memoria; da la heliopausa del Sol con un 6 % de error |
| F | 1·10⁻¹³ | 500 | ×2,5 | De memoria |
| A | 1·10⁻¹³ | 800 | ×3,2 | Límite superior ≈ 10⁻¹⁰; Sirio A ≈ 10⁻¹³. La velocidad, de memoria |
| B | 1·10⁻¹⁰ | 1500 | ×137 | Las calientes llegan a 10⁻⁹; las frías, mil veces menos |
| O | 1·10⁻⁶ | 2500 | ×17 700 | Enanas OB: 10⁻⁷–10⁻⁶ y 1000–2000 km/s (queda en la parte alta) |
| Gigante roja | 3·10⁻¹⁰ | 30 | ×34 | Estrellas medidas: 10⁻¹¹–4·10⁻¹⁰ y 20–30 km/s |
| Supergigante roja | 2·10⁻⁶ | 15 | ×1940 | Betelgeuse: 1–4·10⁻⁶ y 9–17 km/s |
| Supergigante azul | 1·10⁻⁶ | 1500 | ×13 700 | De memoria |
| Enana blanca, estrella de neutrones, agujero negro | 0 | — | sin burbuja | Decisión de diseño |

Al cotejar (2026-11-29) cambiaron A (antes 10⁻¹²), B (10⁻⁹), gigante roja (5·10⁻⁷) y supergigante roja (10⁻⁵).

Una estrella múltiple suma los empujes (`WindThrust`) de las que formen una pareja cerrada; repartir burbujas por pareja es de H2.

### Presión de la nebulosa (propuesta)

La nebulosa del juego es hoy artística: «Densidad, forma y brillo son artísticos» (`astrofisica.md`). Para esta mecánica hace falta una **presión por posición**, `P_ext/k` en K·cm⁻³, sacada de la densidad que ya dibuja la nebulosa y **continua** (decidido): se interpola entre 10⁴ y 10⁸ según la densidad en ese punto, y la tabla da solo puntos de referencia:

| Zona | P_ext/k | Equivale a |
|---|---|---|
| Fuera de la nebulosa | 10⁴ | Medio interestelar local |
| Borde de la nebulosa | 10⁵ | |
| Nebulosa normal | 10⁶ | Región H II típica |
| Nebulosa densa | 10⁷ | |
| Núcleo | 10⁸ | Cerca del Trapecio de Orión |

Radio de la burbuja, en UA, según la zona (calculado con `HeliosphereRadius`):

| Clase | 10⁴ | 10⁶ | 10⁷ | 10⁸ |
|---|---|---|---|---|
| M | 81 | 8,1 | 2,5 | 0,81 |
| K | 99 | 9,9 | 3,1 | 0,99 |
| G (Sol) | 114 | 11 | 3,6 | 1,1 |
| F | 285 | 28 | 9,0 | 2,8 |
| A | 360 | 36 | 11 | 3,6 |
| B | 15 600 | 1560 | 490 | 156 |
| O | 2,0·10⁶ | 2,0·10⁵ | 6,4·10⁴ | 2,0·10⁴ |
| Gigante roja | 3800 | 380 | 121 | 38 |
| Supergigante roja | 2,2·10⁵ | 2,2·10⁴ | 7000 | 2200 |
| Supergigante azul | 1,6·10⁶ | 1,6·10⁵ | 4,9·10⁴ | 1,6·10⁴ |

(1 pc = 206 265 UA: una estrella O en nebulosa normal cierra casi 1 pc.)

**Consecuencia de juego:** una estrella tipo Sol en el interior de la nebulosa solo protege sus planetas interiores (entre 1 y 10 UA). Los planetas exteriores quedan *fuera de la burbuja*. Solo estrellas masivas dan sistemas enteros abrigados.

### Modelo estático

La realidad (Weaver et al., 1977) es una burbuja que **crece durante millones de años** y llega a decenas de pc en estrellas O/B y Wolf-Rayet (Roseta, NGC 7635, NGC 6888; la Burbuja Local mide ≈ 100 pc). El juego usa el **balance de presiones estático**: es determinista, barato y estable, y da el radio mínimo que sostiene la estrella. **Decidido:** además de la burbuja de cada estrella habrá **burbujas de cúmulo**: grupos de estrellas O/B suman sus vientos y abren cavidades de decenas de pc con varios sistemas dentro. Se calculan con el mismo balance de presiones sobre el empuje total del grupo (a diferencia de lo anterior, el radio puede pasar de 1 pc); la presión dentro de la cavidad baja a la del medio caliente y tenue (≈ 10³–10⁴ K·cm⁻³), y los sistemas dentro quedan con burbujas propias más grandes. Detalle de generación en H2.

**Múltiples (decidido):** una pareja cerrada tiene un solo viento sumado y una burbuja; una pareja abierta, una triple o una cuádruple tienen una burbuja por estrella o pareja, que se **fusionan** si se tocan.

### Efectos de juego (propuesta, a decidir)

| Zona | Efecto |
|---|---|
| **Dentro del choque de terminación** (≤ 0,78 R) | Sin polvo ni gas de nebulosa. Sensores a alcance completo, sin abrasión, visibilidad limpia. **Refugio.** |
| **Entre el choque y la heliopausa** (0,78 R – R) | Plasma turbulento: sensores ×0,75, sin abrasión. Es la zona de transición |
| **Fuera** (> R) | Medio de la nebulosa: polvo y gas. Sensores ×0,5, abrasión de casco a alta velocidad, y niebla visual |
| **Frontera** | Se ve: una capa tenue con un arco de choque; el HUD y el mapa muestran el radio |

**Decidido (2026-11-22):** fuera de la burbuja, la nebulosa reduce los sensores **y** abrasa el casco; ambos efectos van. Las cifras (×0,5, ×0,75, abrasión a alta velocidad) son de partida y se afinan jugando.

**Aspecto visual (decidido):** la burbuja se ve como un hueco **entre nubes opacas**. La nebulosa de fuera es dominantemente **gris y morada**, con secciones de **degradado del rojo, pasando por el naranja, hasta el amarillo intenso**. Dentro de la burbuja el aire se despeja y las nubes se abren; la frontera es una pared de nube más densa y brillante con el arco de choque. Esto cambia la paleta actual de la nebulosa (hoy rojo y verde azulado del hidrógeno y el oxígeno): hay que ajustarla en H3.

### Límites del modelo

- Un solo valor de presión por sistema (en el punto de la estrella). La presión no varía dentro del sistema.
- Sin movimiento relativo estrella–nebulosa (en la realidad, la burbuja es asimétrica con un arco de choque; aquí es una esfera).
- Sin variación temporal (ciclo solar, llamaradas).
- Sin efecto magnético detallado: el campo magnético solo se usa como motivo visual.

---

## 2. Color de los planetas = indicador de lo que se puede minar

### Qué existe hoy

- `Materials` (en `Astro.h`) lleva `rust`, `sulfur`, `carbon` y `methane` (de 0 a 1), y `DeriveAppearance` los convierte en colores: rojo de óxido de hierro, amarillo de azufre, oscuro de carbono, azul de metano.
- `ElementsOf` da **12 elementos principales**, y `AllElementsOf` los **118** con variación por semilla y **vetas** (1 de cada 30 elementos se enriquece de 8 a 28 veces).
- La ventana de análisis muestra los 118 elementos de un astro analizado (`Session::ElementSharesOf`), y los drones extraen el elegido (`ExtractElement`).

Lo que **falta**: la mayoría de los elementos mineros útiles (W, Re, Co, Nb, Pt, Pd, Ir, U, Th…) son trazas y **no se ven** en el color. El jugador no sabe adónde ir sin analizar cada astro.

### Regla central

> **El color se deriva de los mismos números que usa la minería.** Si el análisis dice «veta de cobre», el planeta tiene una mancha de color cobre, y al revés. No puede haber color sin elemento ni elemento sin color.

Así el color es una **pista**, y el análisis es la **confirmación**. No sustituye al análisis: lo hace útil.

### Dos capas de color

1. **Tono base:** los 12 principales y los `Materials` (ya existe). Dice *de qué está hecho* el planeta: hierro, silicatos, hielo, carbono, azufre, metano.
2. **Manchas de veta:** los elementos con enriquecimiento visible pintan manchas con su color de «pigmento». Dicen *dónde hay algo raro*.

#### Peso de una veta

Con `f = fracción del astro / fracción típica` (la que saldría sin variación ni veta):

```
peso = clamp( log10(f) / log10(30), 0, 1 )      si f ≥ umbral
umbral = 3 para Cr y Mn, 10 para los demás
```

**Decidido (2026-11-29):** el umbral general es **10** veces lo típico (antes 3). Queda por encima de la variación normal entre astros, así que solo se ve lo raro. El **cromo y el manganeso** se quedan en **3** (decidido el mismo día): son tan abundantes que casi nunca llegan a 10, y sus manchas pueden salir de la variación normal. El plomo, de la misma familia que el cromo, sigue en 10; la familia toma el elemento más enriquecido **de los que pasan su umbral**.

Una veta con umbral 10 pesa de 0,68 a 1 y cubre del 30 al 40 % del suelo; las de Cr y Mn empiezan en un peso de 0,32 (20 % del suelo).

El **cubrimiento de manchas** de la superficie es `0,1 + 0,3 · peso` (propuesta). Cada familia pesa lo que su elemento más enriquecido, y se pintan las **tres** familias de más peso.

La fracción típica la da `TypicalElementsOf`; la tabla, el peso y las vetas de un cuerpo están en `PlanetColor.h` (`Pigments`, `VeinsOfBody`, `VeinVisibility`). Los colores exactos y los patrones son los de la sección 5 de [plan-color-planetas.md](plan-color-planetas.md), que desarrolla la tabla de abajo.

La variación normal entre astros llega a ×5,6. Además, una veta no enriquece un elemento más allá del 0,5 % de la masa, así que en los abundantes se queda corta: en el cromo, f no pasa de 5,8, y en el manganeso, de 18,7.

#### Medido con la regla actual (2026-11-29, 10 565 cuerpos sólidos de 1500 sistemas)

Con alguna veta: **40 %** de los cuerpos (con umbral 3 para todo y los lantánidos en el violeta era el 87 %, y el violeta salía en el 61 %; con 10 para todo, el 35 %).

| Familia | Cuerpos con veta |
|---|---|
| Grupo del platino | 12,3 % |
| Wolframio y afines | 12,2 % |
| Oro y plata | 5,1 % |
| Uranio y torio | 5,0 % |
| Cromo y plomo | 5,2 % |
| Manganeso | 3,9 % |
| Cobre | 2,7 % |
| Cobalto | 1,1 % |
| Carbono y titanio (solo por el titanio) | 0,8 % |
| Hierro, azufre, níquel, magnesio, calcio y aluminio, silicio | 0 % |

Son las familias que se pintan (las tres de más peso). Solo el 0,1 % de las vetas pintadas está en un cuerpo con menos de ese elemento que el cuerpo mediano (0,5 % de las de cromo y plomo, 0,2 % de las de manganeso, ninguna del resto), así que la pista casi nunca engaña.

- **El violeta** depende solo del manganeso; con su umbral en 10 salía en el 0,01 %.
- **Seis familias no tienen vetas nunca:** son de los doce elementos principales, que el motor no hace variar. Salvo el **níquel**, se leen en el tono base; el verde del níquel hoy no aparece.

### Tabla de pigmentos (decisión de diseño con base mineral real)

No hay 118 colores distinguibles: se agrupan **familias**. El color de cada familia sale de un mineral real; si el elemento no es de color en la naturaleza (W, Re, Pt), el color es **una decisión de diseño** y se anota así.

| Color | Elementos | Base mineral real | ¿Real o diseño? |
|---|---|---|---|
| **Rojo óxido** | Fe | Hematites, Fe³⁺ (Marte) | Real |
| **Amarillo** | S | Azufre S₈ (Io, Venus) | Real |
| **Naranja** | Cr, Pb | Crocoíta | Real |
| **Gris muy oscuro / negro** | C, Ti | Grafito, tolinas, ilmenita (mares lunares) | Real |
| **Turquesa** | Cu | Malaquita, azurita | Real |
| **Verde manzana** | Ni | Garnierita | Real |
| **Azul** | Co | Azul de cobalto, esmalte | Real |
| **Violeta** | Mn (los lantánidos no tienen color) | Rodocrosita | Real |
| **Verde amarillento** | U, Th | Autunita y otros uranilos (fluorescentes) | Real para U; Th por diseño |
| **Dorado** | Au, Ag | Oro nativo | Real (Ag es plata; por diseño) |
| **Blanco plateado** | Pt, Pd, Ir, Rh, Os | Metales del grupo del platino | Diseño |
| **Gris acero azulado** | W, Re, Mo, Nb, Ta | Wolframita, molibdenita | Diseño |
| **Verde oliva** | Mg (con Fe) | Olivino | Real |
| **Blanco** | Ca, Al, hielos, carbonatos | Calcita, yeso, hielo de agua | Real |
| **Gris-beige (fondo)** | Si | Silicatos | Real |
| **Azul / cian** (atmósfera) | CH₄ | Urano, Neptuno | Real |

Las armas humanas piden W, Re, Co, Nb; el misil nuclear, Pt/Pd/Ir o U/Th (`diseno-economia-armamento`). **Todos esos elementos tienen color propio** en la tabla.

*Colisiones:* el verde de Ni, el turquesa de Cu y el verde amarillento de U son parecidos entre sí. Se separan por tono y por **textura de la mancha** (ver «Accesibilidad»).

### Gigantes: color de atmósfera, no de superficie

En los gigantes (`GasGiant`, `HotJupiter`, `IceGiant`) el color es de nubes, no de suelo. Ya existe (`GasColors`, clases de Sudarsky; `astrofisica.md`) y **se mantiene**. Se añade su lectura de **minería de gas**:

| Color | Qué se puede sacar |
|---|---|
| Crema y marrón (amoníaco) | N (y H) |
| Blanco (agua) | H, O |
| Azul (metano) | C, H |
| Ocre y rojizo (S, P, hidrocarburos) | S, P, C |
| Muy oscuro (alcalinos) | Na, K |
| Rojo anaranjado (silicatos, caliente) | Si, Mg |
| Gases nobles | Ne, Ar, Kr, Xe: **no tienen color**; solo se ven en el análisis (propuesta) |

**Cómo se mina (decidido 2026-11-22):**

1. **Gases ligeros:** se recolectan **cerca de la atmósfera** de un planeta gaseoso, con parte del sistema de elementos que ya hay (extracción selectiva, inventario por número atómico).
2. **Elementos más raros y pesados:** piden **sistemas especiales**, como extractores mineros de planetas, que dependen de la **habilidad del jugador** (se manejan, no se automatizan). Qué pide la habilidad (puntería, estabilidad, tiempos) queda por diseñar.
3. **Elementos no naturales** (Z ≥ 95 y los que el motor marca `Synthetic`): no se minan. Salen de un **acelerador de partículas** (módulo de estación), de **destruir alienígenas** o de **estructuras y naves destruidas**. El color no los indica, porque no están en ningún planeta.

### Qué impide ver el color

El color de una superficie sólida se ve **si la atmósfera lo permite**:

```
visibilidad = (1 − nubes) · (1 − min(1, presión / 10 bar))
```

Venus (nubes y 90 bar) no enseña su suelo desde lejos: hay que **bajar** u orbitar bajo, o **analizar**. Un planeta sin aire (Mercurio, Luna) enseña todo. Con hielo (`iceCap`) el casquete tapa lo que hay debajo. Las manchas de veta solo se pintan en el suelo visible.

### Cómo aparece en el juego

1. **Mapa y vista del sistema:** el color de cada planeta ya es su tono base, y las manchas se ven al acercarse.
2. **Ventana de análisis:** una **muestra de color** por elemento, junto a su símbolo y fracción. Dice «este elemento da ese color», sin necesidad de recordar la tabla.
3. **Tabla periódica del almacén** (si existe): cada casilla lleva su pigmento.
4. **Ayuda del juego:** una tabla de leyenda de colores. El tutorial puede enseñar tres: rojo = hierro, amarillo = azufre, oscuro = carbono.

### Luz de la nebulosa

La nebulosa (gris y morada, con degradados de rojo a amarillo) tiñe lo que se ve. El color de pigmento se define a **luz blanca**, y el sombreador aplica la luz real de la estrella más el tinte de la nebulosa. La **muestra de color del análisis** se muestra siempre a luz blanca, para no perder el dato.

### Accesibilidad

El color nunca es el único canal: cada familia lleva un **patrón de mancha** (puntos, vetas, bandas, motas) y el análisis nombra el elemento por escrito. **Decidido:** además hay una **paleta alternativa para daltonismo** en los ajustes. Ni, Cu y U, que se parecen, se **mantienen los tres** y se distinguen por tono exacto y por patrón.

**Distancia de lectura (decidido):** desde lejos se ve solo el tono base. Las manchas de veta aparecen **al acercarse** (órbita media o baja), así que explorar de cerca da información que el mapa no da.

---

## 3. Pruebas de aceptación (para `game_tests.cpp` y `engine_tests.cpp`)

**Heliosfera**
- El Sol (G, 2·10⁻¹⁴, 400 km/s) a 10⁴ K·cm⁻³ da **114 UA ± 1**.
- El radio **baja** al subir la presión y **sube** con Ṁ·v.
- Enana blanca, estrella de neutrones y agujero negro dan **radio 0**.
- Una estrella con radio < distancia a un planeta lo deja **fuera de la burbuja**.
- Misma estrella y misma presión dan el mismo radio (determinista).

**Color**
- Misma semilla, mismo color y mismas manchas.
- Un astro con veta de Cu (f ≥ 10) tiene el pigmento de Cu con peso ≥ 0,6.
- Un astro **sin vetas** no tiene manchas (solo tono base).
- Un cuerpo con `clouds = 1` tiene `visibilidad = 0` y ninguna mancha.
- El peso nunca pasa de 1 ni baja de 0.
- Todo elemento que pide un arma humana (W, Re, Co, Nb, Pt, Pd, Ir, U, Th) tiene un pigmento asignado.

## 4. Fases propuestas

| Fase | Qué | Dónde |
|---|---|---|
| **H1** (hecho) | `StellarWind` por clase y `HeliosphereRadius(StarData, presión)` | `Astro.h`, `Astro.cpp`, `engine_tests.cpp` |
| **H2** | Presión de la nebulosa por posición | Generación de galaxia y nebulosa |
| **H3** | Efectos de juego por zona y frontera visible | `Session`, `SdlGpuBackend`, `GameHud` |
| **C1** (hecho) | Tabla de pigmentos, fracción típica, vetas y visibilidad | `PlanetColor.h`, `PlanetColor.cpp`, `Astro.cpp`, `engine_tests.cpp` |
| **C2** | Manchas en `DeriveAppearance` y sombreadores | `Astro.cpp`, `SdlGpuBackend` |
| **C3** | Muestras de color en el análisis y la leyenda | `GameHud` |
| **V** | Capturas y comprobación en pantalla (`docs/pruebas.md`) | |

H y C son independientes: se pueden hacer en cualquier orden.

## 5. Decisiones (2026-11-22)

1. **Fuera de la burbuja:** sensores reducidos **y** abrasión del casco; la nebulosa es gris y morada con degradados de rojo a amarillo, y la burbuja es un hueco entre nubes opacas.
2. **Presión:** continua por posición, según la densidad dibujada.
3. **Cavidades gigantes:** sí, burbujas de cúmulo además de la de cada estrella (supernovas siguen fuera).
4. **Estrella múltiple:** pareja cerrada, un viento sumado; el resto, una burbuja por estrella o pareja, que se fusionan al tocarse.
5. **Accesibilidad:** patrón de mancha por familia y paleta alternativa para daltonismo.
6. **Gigantes:** gases ligeros por recolección cerca de la atmósfera, con el sistema de elementos actual; elementos pesados y raros con extractores que dependen de la habilidad del jugador; los no naturales, de acelerador, alienígenas o restos.
7. **Verdes:** se mantienen Ni, Cu y U.
8. **Manchas de veta:** solo al acercarse.

### Todavía abierto

- **Níquel** (antes de C2): no puede tener vetas sin cambiar lo que se mina.
- **Habilidad de los extractores:** qué mide (puntería, estabilidad, tiempos), cuántos tipos hay y qué elementos pide cada uno.
- **Generación de las burbujas de cúmulo:** cuántos grupos O/B por galaxia, cómo se reparten y cómo se guardan en la partida.
- **Paleta nueva de la nebulosa:** qué cambia en los sombreadores y cuánto afecta al resto de colores del juego.
- **Cifras de balance:** sensores ×0,5 y ×0,75, abrasión, cubrimiento de manchas, distancia de «cerca».
- **Acelerador de partículas:** ya es módulo de estación; falta qué elementos no naturales sale de producir y a qué ritmo.

## Fuentes

Las cifras de viento se cotejaron el 2026-11-29 con **resúmenes de una búsqueda web**, sin leer los artículos:

- Estrellas B: [arXiv 1401.5511](https://arxiv.org/pdf/1401.5511). Estrellas O y B: [arXiv astro-ph/0008183](https://arxiv.org/pdf/astro-ph/0008183).
- Estrellas A: [límites en A y F](https://experts.arizona.edu/en/publications/stringent-limits-on-the-ionized-mass-loss-from-a-and-f-dwarfs/); Sirio A, Michaud y otros (2011).
- Enanas M y K: Wood y otros, [arXiv 2105.00019](https://arxiv.org/pdf/2105.00019).
- Gigantes rojas: [arXiv 1811.10679](https://arxiv.org/pdf/1811.10679). Betelgeuse: [arXiv 2306.09449](https://arxiv.org/pdf/2306.09449).
- Heliopausa a 121,6 UA y choque de terminación a 94 UA: [nota del APL](https://www.jhuapl.edu/news/news-releases/130912-voyager-1-reaches-interstellar-space) y [revisión en Springer](https://link.springer.com/10.1007/s11214-022-00899-y). La presión de 10⁴ K·cm⁻³ no se pudo confirmar.

El resto, **de memoria y sin consultar**:

- Stone et al. (2013), *Science*: Voyager 1 cruza la heliopausa.
- Weaver et al. (1977), burbujas de viento estelar.
- Grün et al. (1993) y Ulysses: filtrado del polvo interestelar por la heliosfera.
- Lodders (2003): abundancias de condritas, ya usadas por el motor (`astrofisica.md`).
- Clases de Sudarsky: color de gigantes, ya usadas por el motor (`astrofisica.md`).
- Colores de minerales (malaquita, azurita, garnierita, hematites, crocoíta, autunita, olivino): conocimiento general de mineralogía; no hay una fuente concreta.
