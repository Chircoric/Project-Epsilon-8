# 06 · Supercarguero humano

Ficha de la séptima clase de la familia (ver `00-familia-humana.md`, `05-carguero.md` y `docs/plan-naves-humanas.md`). Las cifras son **propuestas iniciales para probar**; lo que ya existe en el código se cita con su archivo. Hereda lo decidido: tres cascos por clase, camarotes solo en el anillo, recorrido al anillo por clase, extra `base` en los anclajes, persianas de acero, torretas de `torretas.gltf`, mineras como cuarta forma propia y botín de carga al soltarse una bodega. Es la primera clase con **interior por distritos** y la primera cuyo modelo **se genera casi entero por script**.

## 1. Papel en el juego

- **Casi una estación con motores:** mueve la carga de una flota o de un gremio. No es una nave de línea: su fuerza es el volumen, no el armamento por hueco.
- **Jugador:** puede llevarlo como nave propia (decidido el 2026-12-09 para supercargueros y capitales). Cuenta como nave grande en la penalización de flota. Coste de referencia: unos **2,7 C** (volumen 40 frente a 15 del carguero normal, que es C; `multijugador.md`, tabla de la línea 743). Un primer borrador decía «40 C» por confundir volumen con coste; corregido. Cuenta como «clase carguero o superior» para el tope de **dos naves desplegadas** (regla 19).
- **Bodega:** normal **300 000 kt** (3000 kt × casco relativo 100). Ligera 210 000 kt; pesada 450 000 kt.
- **Minería:** el supercarguero minero tiene **60 drones, 30 hangares y 600 kt/h** (`diseno-combate.md`, rebalance aceptado). Hay una **forma minera propia** (propuesta; pregunta 1).
- **NPC:** convoyes de gremio y buques nodriza de facción (pregunta 4).
- Tripulación en Internet: **30 personas o más**.

## 2. Cifras (`kShipClasses`, `Balance.h`)

| | Ligera | Normal | Pesada |
|---|---|---|---|
| Eslora | 15,0 km | 20,0 km | 28,0 km |
| Casco (UF) | 12 | 18 | 27 |
| Escudo (UF) | 10 | 15 | 22 |
| Velocidad | 100 km/s | 80 km/s | 65 km/s |
| Huecos de armas | 70 | 100 | 130 |
| Armas pesadas | no | sí | sí |
| Defensa puntual (huecos × 5) | 350 | 500 | 650 |
| Bodega (fija) | 210 000 kt | 300 000 kt | 450 000 kt |

- **Resistencia (cambio del 2026-12-17):** cerca del acorazado y un poco por debajo (14 / 20 / 30 UF); antes tenía 70 / 100 / 150 UF de casco y 60 / 90 / 140 de escudo. El escudo sigue por debajo del casco, como en el carguero. La **bodega es fija** y no sale del casco. Tabla completa en `estadisticas-naves-humanas.pdf`.
- **No admite railgun espinal.**
- La mayoría de los huecos son **torretas pequeñas de defensa** (ver §6); las pesadas son pocas y de base pesada.
- La minera toma la fila normal y lleva 40 armas pesadas (pregunta 2).

## 3. Silueta y referencias

**Idea:** una **ciudad de contenedores en rejilla**. Frente al carguero (celosía con seis tanques), el supercarguero es una **malla tridimensional de módulos de bodega** ensamblados en bloques, con una espina central de servicios. Se lee a distancia como una «estantería» enorme, **más angular** que cualquier otra nave humana.

Proporciones propuestas para la normal (20 km, origen a media eslora):

| Parte | Medida | Notas |
|---|---|---|
| Cabeza (puente) | Plataforma de 600 m de ancho, 120 m de grosor | Proporcionalmente diminuta (3 % de la eslora) |
| Cúpula de mando | 90 m, con ventanal de 90 m y persianas de acero | |
| Espina | Viga hueca de 15 km, 400 m de ancho, con el recorrido de servicio | Vertebra la rejilla |
| Rejilla de bodegas | **6 bloques** (3 por banda) de **48 módulos** (6 × 4 × 2) de 500 × 260 × 260 m | Cada módulo, un contenedor mayor con compuertas; todos con luces de estiba |
| Anillos | Radio **4400 m**, dos contrarrotatorios, **12 pares de radios en V** y cuatro puentes de acceso | Vuelta cada 134 s (1 g); a popa de la rejilla |
| Núcleo | Reactor de 900 m, sin motor central | |
| Góndolas | 2, **cuatro motores cada una: 8 motores** | |
| Radiadores | Cuatro alas de paneles enormes | |
| Proa | Escudo cerámico y emisor de curvatura | |

Referencias (inspiración, no entran al repositorio): puertos de contenedores y estructuras de celosía modulares.

## 4. Variantes

**Tres cascos distintos**, con un solo guion y una tabla de parámetros (`supercarguero_ligera.gltf`, `supercarguero.gltf`, `supercarguero_pesada.gltf`).

- **Ligera (15 km):** bloques de 32 módulos (4 × 4 × 2); 70 anclajes; sin armas pesadas.
- **Normal (20 km):** 48 módulos por bloque; 100 anclajes. Referencia económica de la clase.
- **Pesada (28 km):** bloques de **72 módulos** (6 × 6 × 2), blindaje en las caras exteriores y baterías de torretas a lo largo de la espina; 130 anclajes.
- **Minera (20 km):** cuarta forma propia (pregunta 1) con la fila normal: tres de los seis bloques son **muelles de drones** con **30 hangares** (`hp_hangar_N`), 60 drones, 600 kt/h.
- **Base de las torretas:** ligera 0 de 70; normal **20 de 100**; pesada **32 de 130**; minera: 40 pesadas, todas de base pesada (pregunta 2).

## 5. Zonas del casco

El motor limita a **6 zonas de bodega**: cada una cubre **un bloque entero** de módulos (los 48 módulos de un bloque se sueltan o se pierden con su zona; el daño individual a un módulo se modela como pieza suelta, ver §10). Las **15 zonas**, todas con pieza:

| Zona | En el supercarguero |
|---|---|
| Proa | Escudo cerámico y emisor |
| Puente | Cabeza y cúpula. **Roja: apaga la nave** |
| Bodegas 1 a 3 | Bloques de babor |
| Bodegas 4 a 6 | Bloques de estribor |
| Anillo de curvatura | Los dos rotores |
| Góndolas | Los cuatro motores de cada lado |
| Radiadores | Las cuatro alas |
| Espina | Viga central y recorrido de servicio. **Roja: apaga la nave** |
| Núcleo | Reactor. **Roja: estalla** |

La espina de 15 km es la gran debilidad. Un bloque suelto deja **botín de carga** (decisión del carguero): aquí vale muchísimo más y atrae saqueadores.

## 6. Anclajes del modelo

- **`hp_torreta_N`:** N = 70, 100 o 130, repartidos **por script** sobre la rejilla y la espina, con el extra `base`. La mayoría son **torretas pequeñas** (`torretas_pequenas.gltf`); las de base pesada usan las torretas grandes de `torretas.gltf`.
- **`hp_hangar_N`** en la minera (30).
- `atraque`: gran puerto bajo la cabeza de 250 × 320 m. **Muelles de carga** (`atraque_carga_N`) en la cara de cada bloque (6), como en el carguero.
- Un **hangar de escoltas** propuesto en la espina: no cuenta como hangar de drones mineros (pregunta 3).
- `…_escape`: las rejillas de los 8 motores.

## 7. Interior (por distritos)

Hoy `MakeShipDeck` hace tramos de 12 m (hasta 10), insuficiente: **una nave de 20 km con 30 tripulantes necesita distritos**. Propuesta:

- **Distrito de mando** (en la cabeza): puente, ingeniería de mando, comedor, enfermería, armería de emergencia, **zona recreativa con jardines**, reposo temporal. 8 tramos de 12 m.
- **Distrito de servicios** (en la espina, **el recorrido de servicio**): un pasillo largo de varios km con **estaciones de relevo** cada 500 m: almacén, enfermería, estiba, comedor. Se recorre en **carro automático** (a pie sería inviable) desde cualquier relevo.
- **Distrito de estiba** (por bloque): **6 zonas de estiba**, una por bloque, módulos de acceso con grúa interior, y **oficina de carga** principal junto a la cabeza.
- **Enfermerías:** 3 en el distrito de mando y una por relevo mayor (total 7).
- **Cápsulas:** **16 de 2 plazas**, en cuatro grupos de 4: dos en la cabeza, dos a popa, junto al núcleo.
- **Anillo (R 4400 m):** apartamento A y **29 camarotes** en cuatro galerías. **Cuatro ascensores** al anillo desde el distrito de servicios.
- El resto del casco, de mantenimiento: puertas bloqueadas; los módulos de bodega no se visitan a pie.
- **Techo:** 3,2 + 0,5 × 7 = 6,7 m (tope 8 m). **Recorrido al anillo:** por clase, con el piso de arriba a `up(4,4) + 0,12` ≈ 7,6 m, más alto que el techo; **el ascensor sube de 8 m**, así que se mantiene con un tramo de escalera final.
- **Escape:** el temporizador a ×0,80 desde el puente alcanza el grupo de cápsulas de la cabeza; desde el servicio, se cuenta con el **carro hasta el grupo más cercano** (una prueba lo mide).

## 8. Puente

- **90 m de ancho**, 18 m de fondo, techo de 6,7 m; **anfiteatro hexagonal** de **seis gradas**. **Tres niveles** en la normal, 2 en la ligera y 4 en la pesada (los de más peso más niveles, como el destructor y el acorazado).
- **Puentes secundarios navegables:** no aplican aquí (empiezan en la capital); el supercarguero tiene el **puesto de carga** principal en el puente.
- **Persianas de acero** en el ventanal. Estilo del puente de la inicial.
- Puestos: los de la inicial más **catorce**, con NPC que se releva con E; un **puesto de carga** con pantallas de manifiesto y un panel de **estado de bloques**.
- Parte de `puente.blend`: copiar, ensanchar y añadir niveles.

## 9. Plan de modelado

Carpeta `assets/modelos/supercarguero/` con `LEEME.md` y guion `construir_supercarguero.py`.

1. **Módulo de bodega** instanciable (un contenedor mayor con compuertas y luces); **cada bloque, una malla con instancias**, no 48 copias.
2. Espina de viga hueca con marcas de recorrido de servicio.
3. Cabeza, cúpula y ventanal.
4. Anillos (R 4400 m), 12 radios en V y cuatro puentes de acceso.
5. Núcleo, 8 motores, góndolas y radiadores.
6. **Reparto de torretas por script** (70/100/130, extra `base`).
7. Muelles de carga y puerto de atraque.
8. Variantes: ligera y pesada con el mismo guion; minera con tres bloques convertidos en muelles de drones.
9. Interior: distritos de mando y estiba, relevos y carro de servicio; puente de 90 m con tres niveles.

**Presupuesto de triángulos:** no más de 3 veces `nave.gltf` (a medir). Todo lo repetido (módulos, vigas, torretas) **debe instanciarse**.

**Pruebas y capturas:**
- Eslora 20 000 m ±2 %; 15 zonas con pieza; 70/100/130 anclajes; 30 + 6 muelles en la minera.
- Recorrido: puente → enfermería → carro hasta un relevo → ascensor al anillo, y a ×0,80 hasta una cápsula.
- Capturas desde proa, popa, perfil y planta; rejilla de bodegas de cerca; el anillo; el puente con persianas.

## 10. Cambios en el código

- Los de las fichas anteriores (modelos por clase y variante, puente y recorrido por clase, `MakeShipDeck` sin camarotes, el extra `base`, persianas, botín de bodega suelta).
- **Interior por distritos:** `MakeShipDeck` hoy llega a 10 tramos; hay que añadir **segmentos de recorrido de servicio** y un **carro automático** (desplazamiento a velocidad fija entre relevos).
- **Zonas de bodega = bloques:** el motor admite 6 zonas; un módulo suelto es una **pieza** de la zona (`DesignPiece`), con daño individual (a ver con el límite de piezas del diseño).
- **Instanciación** de módulos y vigas en el cargador (compartida con el carguero).
- **Tope de drones simulados** (~24 por nave, `diseno-combate.md`): con 60 drones, el resto cuenta solo como ritmo.
- `kFleetClass` y `multijugador.md`: tablas de personas, coste y volumen.
- `ApartmentView`: periodo del anillo (134 s) y luz por clase.
- Pruebas: zonas, anclajes, bodega por variante (210 000, 300 000, 450 000 kt), recorrido y escape.

## 11. Preguntas abiertas

1. ~~Supercarguero minero propio.~~ **Decidido (2026-12-09): sí**, cuarta forma con tres bloques como muelles de drones (30 hangares, 60 drones, 600 kt/h).
2. ~~Armas de la minera.~~ **Decidido (2026-12-09): 40 pesadas**, todas de base pesada; el resto de huecos, para hangares.
3. ~~Hangar de escoltas.~~ **Decidido (2026-12-09): sí**, uno en la espina con 4 plazas (cifra a probar).
4. ~~NPC.~~ **Decidido (2026-12-09): sí**, convoyes de gremio y nodriza de facción; el diseño va aparte, en la economía.
5. ~~Coste en C.~~ **Corregido:** unos 2,7 C (volumen 40 / 15), no 40 C; se decide empíricamente al implementar el coste de nave.
