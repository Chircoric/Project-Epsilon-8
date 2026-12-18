# 05 · Carguero humano

Ficha de la sexta clase de la familia (ver `00-familia-humana.md` y las fichas anteriores, `01-corveta.md` a `04-acorazado.md`, y `docs/plan-naves-humanas.md`). Las cifras son **propuestas iniciales para probar**; lo que ya existe en el código se cita con su archivo. Hereda lo decidido: tres cascos por clase, camarotes solo en el anillo, recorrido al anillo por clase, extra `base` en los anclajes, persianas de acero en el ventanal de mando, torretas de `torretas.gltf`.

## 1. Papel en el juego

- **El carguero es la nave de la economía:** mucha bodega, poco escudo y una cabeza pequeña. Lo importante del casco son las **bodegas**, que son lo que se ve y lo que se defiende.
- **Unidad de coste:** `multijugador.md` mide todo en múltiplos de **C = el coste de un carguero normal** (flotillas, niveles de estación, piezas de gremio). El carguero normal es, por tanto, la clase de referencia para el balance económico: capacidad de bodega **90 000 kt** (3000 kt × casco relativo 30).
- **Jugador:** flota propia; cuenta como **nave grande** en la penalización de flota (20 %) y no tiene el tope de 30 por clase de las menores. Es la primera nave que muchos querrán para mover carga entre sistemas.
- **Minería:** la tabla de mineras (`diseno-combate.md`) incluye el carguero: 8 km, 24 drones, 12 hangares, 240 kt/h y 14 armas pesadas. Hay un **carguero minero propio** (decidido el 2026-12-09).
- **NPC:** convoyes comerciales (pregunta 4).
- Tripulación en Internet: **20 personas**.

## 2. Cifras (`kShipClasses`, `Balance.h`)

| | Ligera | Normal | Pesada |
|---|---|---|---|
| Eslora | 6,0 km | 8,0 km | 11,0 km |
| Casco (UF) | 4,0 | 6,0 | 9,0 |
| Escudo (UF) | 2,0 | 3,0 | 4,5 |
| Velocidad | 150 km/s | 120 km/s | 100 km/s |
| Huecos de armas | 20 | 26 | 34 |
| Armas pesadas | no | **sí** | **sí** |
| Defensa puntual (huecos × 5) | 100 | 130 | 170 |
| Bodega (fija) | 60 000 kt | 90 000 kt | 135 000 kt |

- **Resistencia (cambio del 2026-12-17):** igual o menor que la de un destructor (5 / 7 / 10,5 UF), por encima del crucero; antes tenía 20 / 30 / 45 UF de casco y 10 / 15 / 24 de escudo. **Conserva muchas armas**: más huecos que el destructor (14 / 18 / 24). La **bodega es fija**: ya no sale de «3000 kt × casco», que con el casco nuevo la dejaría en 18 000 kt. Tabla completa en `estadisticas-naves-humanas.pdf`.
- **No admite railgun espinal** (`spinalClass`): es una nave de carga, no de línea.
- El **escudo es la mitad del casco** (en el acorazado, el escudo es mayor que el casco): el carguero aguanta golpes pero se queda sin escudo antes, y por eso necesita escolta.
- Solapes de eslora: la ligera (6,0 km) y la normal (8,0 km) quedan cerca del acorazado normal (6,5 km) y pesado (8,5 km). La silueta tiene que diferenciarlos (ver §3).

## 3. Silueta y referencias

**Idea:** una **columna vertebral de celosía con tanques colosales**. Frente a la ciudadela del acorazado, el carguero es un casco **abierto y ligero**: una espina de celosía larguísima de la que cuelgan seis grandes tanques cilíndricos, con el aspecto de una «estructura que se ve a través». Lo que la distingue de todo lo anterior es que **las bodegas son el volumen dominante**.

Proporciones propuestas para la normal (8000 m, origen a media eslora):

| Parte | Medida | Notas |
|---|---|---|
| Cabeza (platillo en gota) | 260 m de ancho, 60 m de grosor | La más pequeña de la familia en proporción (3 % de la eslora) |
| Cúpula de mando | 60 m de diámetro | Ventanal de mando de **60 m**, con persianas de acero |
| Espina | Celosía de 5600 m, con cinco collares y cojinetes | Estructura abierta: vigas y nudos visibles |
| Bodegas | **6 tanques cilíndricos de 640 m de largo y 240 m de diámetro**, en dos filas de tres a los lados de la celosía | Compuerta curva y grúa de carga en cada uno; **contenedores** estibados en el exterior de cada tanque |
| Anillos | Radio **1760 m**, dos contrarrotatorios, con 8 pares de radios en V y tres puentes de acceso a 120° | Vuelta cada 84 s; 1 g. A popa de los tanques |
| Núcleo | Reactor de 480 m, **sin motor central** | La popa es de las góndolas |
| Góndolas | 2, con **tres motores en línea cada una**: **6 motores** | Motores enormes y lentos |
| Radiadores | Paneles solares de gran superficie en dos alas por banda | Los mayores de la familia |
| Proa | Escudo cerámico pequeño y emisor | |

**Qué la distingue:** a distancia, «una celosía con seis cilindros y un anillo enorme»; del acorazado, la **transparencia** (celosía, no blindaje) y la cabeza diminuta; del crucero, el tamaño de las bodegas.

Referencias visuales (solo inspiración, no entran en el repositorio): cargueros y remolcadores orbitales de la ciencia ficción realista, y las estructuras de celosía de las estaciones espaciales reales.

## 4. Variantes

**Tres cascos distintos**: `carguero_ligera.gltf`, `carguero.gltf` y `carguero_pesada.gltf`, con un solo guion y una tabla de parámetros.

- **Ligera (6,0 km):** tanques más cortos (440 m) y menos contenedores; sin armas pesadas; 20 anclajes. El «carguero de línea».
- **Normal (8,0 km):** la del apartado 3; 26 anclajes. Es **la nave de referencia del coste C**.
- **Pesada (11,0 km):** tanques de 880 m, doble capa de contenedores, blindaje en la celosía, dos baterías de torretas a lo largo de la espina y anillos más gruesos; 34 anclajes.
- **Minera (8,0 km):** una **cuarta forma propia** (decidido el 2026-12-09), con la fila «normal» de la tabla: sin ligera ni pesada, 24 drones, **12 hangares** y 14 armas pesadas, 240 kt/h. Los seis tanques son aquí **muelles de drones**: compuertas grandes, grúas de recogida y luces ámbar de minería.
- **Base de las torretas:** ligera, 0 de 20; normal, **10 de 26**; pesada, **14 de 34**; minera, **14 de 14** (todos los huecos de arma son pesados).

## 5. Zonas del casco

Las **15 zonas**, todas con pieza:

| Zona | En el carguero |
|---|---|
| Proa | Escudo cerámico pequeño y emisor |
| Puente | Cabeza y cúpula. **Roja: apaga la nave** |
| Bodegas 1 a 3 | Fila de babor |
| Bodegas 4 a 6 | Fila de estribor |
| Anillo de curvatura | Los dos rotores |
| Góndolas | Los tres motores de cada lado |
| Radiadores | Las alas de cada banda |
| Espina | **La celosía entera**, cojinetes y collares. **Roja: apaga la nave** |
| Núcleo | Reactor y módulo de popa. **Roja: la hace estallar** |

**Debilidad buscada:** la celosía es la espina, una zona roja muy larga: un golpe lateral en cualquier punto de los 5600 m puede dejar la nave sin mando. Los tanques, en cambio, **se sueltan con su carga** y sirven de blanco para el saqueo; al soltarse, la carga se pierde o se recoge (a diseñar en la economía).

## 6. Anclajes del modelo

- **`hp_torreta_1` a `hp_torreta_N`**, con N = 20 (ligera), 26 (normal) o 34 (pesada); colocados **por un script** en la celosía y los tanques, retocados a mano, con el extra `base` (apartado 4). En la **minera**, 14 `hp_torreta_N` (todos de base pesada) y **12 `hp_hangar_N`**.
- **Bases pesadas** (propuesta del 2026-12-17, `estadisticas-naves-humanas.pdf`, apartado 6): ligera 0 de 20; normal **8 de 26**; pesada **12 de 34**, una cuarta parte, en los anclajes de la espina.
- Las torretas van en la **celosía y las caras exteriores de los tanques**, para cubrir los cuatro cuadrantes sin tapar las compuertas.
- `atraque`: collarín octogonal bajo la cabeza, de 140 × 180 m, normal hacia abajo. **Además**, un **muelle de carga** en la cara de babor de cada fila de tanques (`atraque_carga_N`), donde se acoplan las estaciones para cargar y descargar (a verificar con `Stations.h` y `EstacionAtraque`).
- `…_escape`: las rejillas de los 6 motores.
- Luces, texturas y balizas: las de la nave, más focos sobre los contenedores.

## 7. Interior

Hoy (`MakeShipDeck`, clase 6): puente → esclusa → **7 tramos de 12 m** → ingeniería, techo de **6,2 m**, con 13 salas (7 camarotes, 3 comedores, 2 enfermerías, 1 almacén…). **Con la regla de camarotes solo en el anillo**, las salas del casco quedan así (propuesta):

| Zona | Notas |
|---|---|
| Puente | Ver §8 |
| 7 tramos de pasillo | 84 m, 13 salas |
| Enfermerías | **3**: babor, estribor y torso |
| Comedores | **2** |
| Almacenes | **2** |
| **Zona de estiba** | **2**; módulo nuevo del estilo humano: un cuarto de máquinas de carga con grúa interior y vista a una bodega. Es lo que hace carguero al carguero |
| Armería de emergencia | 1 (la hace antes la fragata) |
| Reposo temporal | 1 |
| Zona recreativa con jardines | 1 (la hace antes la fragata) |
| Oficina de carga | 1; módulo nuevo: manifiestos y pesaje; contiene el panel de inventario de la nave |
| Cápsulas | **10 de 2 plazas**, repartidas en **dos grupos de 5** (a proa y a popa de los tramos) |

Anillo (R 1760 m): el **apartamento A** del jugador y **19 camarotes** en tres galerías. Dos ascensores al anillo.

- **Una sola cubierta larga:** 84 m de pasillo basta para 20 personas con 13 salas; no hay segunda cubierta como en el acorazado. La **zona de estiba** es la parte «grande» del interior.
- **Recorrido al anillo:** por clase, con el piso de arriba a `up(4,4) + 0,12` = **7,6 m** (techo de 6,2 m). Es el más alto de la familia hasta ahora.
- **Escape en cápsulas:** con **dos grupos de 5 cápsulas**, nadie está a más de unos 40 m de una; el recorrido del puente a la cápsula más cercana cabe en el temporizador a ×0,80 sin errores (una prueba lo mide).
- El resto del casco, de mantenimiento: puertas bloqueadas.

## 8. Puente

- **60 m de ancho**, 14 m de fondo, techo de 6,2 m; **anfiteatro hexagonal** con cinco gradas, foso de pilotaje, calle central y sala de servidores en la isla. Puente de **un nivel**, igual en las tres variantes y en la minera.
- Es el puente **más pequeño en proporción** de la familia: la nave se gobierna con pocos puestos; casi toda la tripulación está en la estiba y los servicios.
- Estilo aprobado del puente de la inicial: parabrisas curvo, techo hexagonal artesonado, luz azul, remaches y celosía. **Persianas de acero** en el ventanal.
- Puestos: los de la inicial más **ocho** (de 20 tripulantes, los otros 12 están en estiba y servicios), con NPC que se releva con E; un **puesto de carga** con pantallas de manifiesto.
- **Sin tragaluz** (un tragaluz pequeño, opcional).
- Parte de `puente.blend`: copiar, ensanchar y añadir el puesto de carga.

## 9. Plan de modelado

Carpeta `assets/modelos/carguero/` con `LEEME.md` y guion `construir_carguero.py`.

1. Cabeza y cúpula (funciones de `nave_lib`).
2. **Celosía:** una función de **estructura de vigas** repetible (`tri_truss_snap` y `enrejado` de la inicial) para los 5600 m, con collares y cojinetes.
3. **Tanques cilíndricos** con compuertas, grúas y contenedores estibados (función nueva de «contenedor» instanciable).
4. Anillos, radios y puentes de acceso (radio 1760 m).
5. Núcleo/reactor, seis motores, góndolas y radiadores.
6. Bases de torreta (script de reparto; 34 en la pesada, 26 en la normal, 20 en la ligera) con el extra `base`.
7. Bahía de atraque, muelles de carga y luces.
8. Variantes: ligera y pesada con el mismo guion; exportar los tres archivos. Después, la **minera** (`carguero_minera.gltf`).
9. Puente de 60 m (a partir de `puente.blend`), la zona de estiba, la oficina de carga y el recorrido a 7,6 m.

**Presupuesto de triángulos:** no más de 2,5 veces `nave.gltf` (a medir). Los **contenedores y las vigas deben instanciarse** (una malla repetida) y no copiarse: es lo que más pesa.

**Pruebas y capturas que lo dan por bueno:**
- Eslora 8000 m ±2 %; 15 zonas con pieza; 26 anclajes en la normal, 20 en la ligera, 34 en la pesada y 14 + 12 en la minera.
- Recorrido a pie: puente → enfermería → estiba → cápsulas → ascensor al anillo, con el temporizador a ×0,80.
- Capturas desde proa, popa, perfil y planta; el puente con persianas; un tanque abierto; el anillo; los contenedores de cerca.

## 10. Cambios en el código

- Los de las fichas anteriores (modelos por **clase y variante**, puente y recorrido por clase, `MakeShipDeck` sin camarotes, el extra `base`, persianas).
- `MakeShipDeck`: una sola cubierta de 7 tramos con las salas nuevas (`estiba`, `oficina_carga`); hoy reparte camarotes en los tramos.
- **Muelles de carga** (`atraque_carga_N`) y sus puntos de acoplamiento: ligar con `Stations.h` y la bodega (`BalanceStationRules`).
- **Soltar un tanque con su carga:** hoy una bodega suelta se pierde; hay que decidir si la carga se puede recuperar (`Session.cpp`, `DetachPiece`).
- Instanciación de contenedores y vigas en el cargador (`BuildModel`/`GameModels`): una malla compartida con muchas matrices.
- `ApartmentView`: periodo del anillo (84 s) y luz del ventanal por clase.
- `docs/pruebas.md`: una receta para sacar un carguero y fotografiarlo.
- Pruebas: zonas, anclajes por variante, recorrido y escape; capacidad de bodega por variante (60 000, 90 000 y 135 000 kt).

## 11. Preguntas abiertas

1. ~~Carguero minero propio.~~ **Decidido (2026-12-09): sí, cuarta forma propia**, con los seis tanques convertidos en muelles de drones (12 hangares, 24 drones, 240 kt/h, 14 armas pesadas).
2. ~~Cápsulas.~~ **Decidido (2026-12-09): 10 de 2 plazas en dos grupos de 5**, a proa y a popa.
3. ~~Motores.~~ **Decidido (2026-12-09): 6 motores (3 por góndola) y núcleo sin motor central.**
4. ~~Convoyes NPC de comercio.~~ **Decidido (2026-12-09): sí**, cargueros mercantes de facción (ligera y normal) con escolta; el diseño de los convoyes va aparte, en la economía.
5. ~~Tanque suelto con carga.~~ **Decidido (2026-12-09): la carga queda flotando como botín**, recuperable con un dron; si nadie la recoge, se pierde pasado un tiempo (cifra a probar).
