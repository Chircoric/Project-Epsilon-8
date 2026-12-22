# 01b · Fragata humana (la nave inicial)

Ficha de la fragata, la clase entre la corveta y el crucero (ver `00-familia-humana.md` y `docs/plan-naves-humanas.md`). Es distinta de las demás: **la fragata normal ya existe**. Es la nave inicial (`nave.gltf`, `assets/modelos/nave_epsilon/LEEME.md`) y el patrón del estilo humano. Esta ficha recoge lo que ya hay, lo que falta en ella (decidido en las otras fichas) y lo que hay que crear: la ligera, la pesada y la minera. Las cifras nuevas son **propuestas iniciales para probar**; lo que ya existe se cita con su archivo.

## 1. Papel en el juego

- **La nave del jugador al empezar.** Desde el 2026-12-09 es una **fragata normal** (`ShipRules::variant`, `Balance.h`), con 1,4 UF de casco. Sale con dos bahías de drones mineros en sus huecos de arma (`ShipLoadout::starter`), que se pueden cambiar de hueco pero no sacar de la nave (`diseno-combate.md`).
- **La fragata ligera es la unidad de medida del juego** (UF): `kReferenceHull` y `kReferenceShield`. Con ella se miden el casco de las estaciones (30·n UF), el de los enemigos y la bodega. No la pilota el jugador.
- Quién más la usa (según `multijugador.md`):
  - **Facción NPC:** la flotilla de nivel 2 son 3 fragatas (±25 % al azar).
  - **Jugador:** fragatas de flota; penalización de flota del 1 % cada una (regla 19).
- **Admite la railgun espinal** (`spinalClass`, `Balance.h`): es la clase más pequeña que la monta.
- Tripulación en Internet: **4 personas**.

## 2. Cifras (`kShipClasses`, `Balance.h`)

| | Ligera | Normal (nave inicial) | Pesada |
|---|---|---|---|
| Eslora | 1,2 km | 1,5 km (el modelo mide 1591 m con el mástil del deflector) | 1,9 km |
| Casco (UF) | 1,0 | 1,4 | 2,1 |
| Escudo (UF) | 1,0 | 1,4 | 2,2 |
| Casco (puntos) | 20 000 | 28 000 | 42 000 |
| Velocidad (clase) | 300 km/s | 260 km/s | 220 km/s |
| Huecos de armas | 6 | 7 | 9 |
| Armas pesadas | no | no | **sí** |
| Defensa puntual (huecos × 5) | 30 | 35 | 45 |
| Bodega en el código (`RulesForClass`) | 2143 kt | **3000 kt** | 4500 kt |
| Factor de masa M (consumo) | 0,764 | **1** | 1,38 |

- **Velocidad:** la del jugador no sale de la tabla, sino de `DriveRules::impulseSpeed` (200 km/s) y su motor de impulso. La tabla vale para las fragatas de NPC.
- **Bodega:** en el código crece con el tamaño desde los 3000 kt del jugador. La tabla del PDF usa «3000 kt × casco», que daría 3000 / 4200 / 6300 kt; se deja así para no cambiar la nave del jugador (`00-familia-humana.md`, apartado 11).
- **Consumo** (apartado 11 de la familia): la normal es la referencia. Gas iónico a fondo 1,8 kt/h; burbuja 5,56 kt de antimateria; depósito de 120 kt (unas 21 burbujas); reserva de 1000 de energía; reactor de 2000 por hora. La ligera gasta ×0,764 y la pesada ×1,38, con depósito y reserva en la misma proporción.

## 3. Silueta y referencias

La normal está descrita pieza a pieza en `assets/modelos/nave_epsilon/LEEME.md`. En resumen:

| Parte | Normal (nave inicial) |
|---|---|
| Cabeza | Platillo en gota de 444 m de ancho que converge en la columna; cúpula de mando con ventanal corrido de 224 × 11 m y tragaluz de 34,8 × 18 m; cúpula inferior de sensores; bahía de atraque de 64 × 84 m en la panza |
| Proa | Escudo de losetas cerámicas ablativas y emisor con bulbo |
| Espina | Eje central con cojinetes, torres de sensores con bridas, cápsulas, balizas y ocho focos |
| Bodegas | Seis tanques a 150 m del eje, cada 60°, con compuerta curva de dos hojas, grúa y luces |
| Anillos | Dos rotores contrarrotatorios de 690 m de diámetro (radio interior 309 m), 1 g, una vuelta cada ~36 s; seis pares de radios en V y tres puentes de acceso a 120° cada uno; ventanales de los apartamentos en la cara de popa |
| Popa | Módulo de popa con carenado lobulado, tres motores iónicos de rejilla en triángulo y dos paneles solares de 21 × 16 módulos |
| Ranuras | Seis bases de torreta de 26 m de radio: cuatro en el platillo, dos en el módulo de popa |

**Qué la distingue a distancia:** de la corveta (300 m), la espina larga con las seis bodegas en corona y los dos anillos grandes; del crucero (2,8 km), la cabeza grande en proporción, las bodegas en un solo grupo alrededor del núcleo y la falta de placas laterales. **De la alienígena:** aristas rectas, anillos y torretas cuadradas.

## 4. Variantes

**Tres cascos distintos** (decidido el 2026-12-09, `00-familia-humana.md` §3). El juego ya busca `fragata_ligera.gltf` y `fragata_pesada.gltf`; la normal es `nave.gltf` (`HumanShipFile`, `GameModels.cpp`).

- **Ligera (1,2 km):** la nave de referencia, una **escolta esbelta**.
  - Platillo más estrecho (unos 360 m) y sin cúpula inferior de sensores; ventanal corrido más corto.
  - Seis bodegas más pequeñas y pegadas al eje.
  - Anillos de **264 m** de radio (0,22 × eslora), vuelta cada 33 s, con radios más finos y sin puentes de acceso acristalados (tubos sencillos).
  - Paneles de popa más pequeños, tres motores más pequeños.
  - **6 anclajes**, todos de base ligera.
- **Normal (1,5 km):** la nave inicial, sin cambios en la silueta. Le faltan las tareas del apartado 10.
- **Pesada (1,9 km):** una **fragata artillada**.
  - Faldón de blindaje cerámico alrededor del platillo y planchas sobre las bodegas.
  - Anillos de **418 m** de radio, vuelta cada 41 s, más anchos y con los radios blindados.
  - Tres motores mayores y radiadores más grandes.
  - **9 anclajes**: los 6 de siempre, más uno dorsal en la espina, uno ventral en la espina y uno lateral en el módulo de popa. **2 de ellos de base pesada** (barbetas para la torreta de 58 m) (**decidido el 2026-12-17**): las ranuras 5 y 6 del módulo de popa, que es lo único con anchura para ellas.
- **Minera (1,5 km):** **Decidido (2026-12-17):** una **cuarta forma propia**, como la corveta, el crucero, el carguero y el supercarguero, con la fila «normal» y sin ligera ni pesada (las cifras de la minera alienígena de `diseno-combate.md`):
  - **3 hangares** (`hp_hangar_1` a `3`), 6 drones, **60 kt/h** de minería, y **4 armas**.
  - Silueta de la normal; tres de las seis bodegas pasan a ser muelles de drones con compuerta grande, grúa de recogida y luces ámbar.
  - Interior y puente: los de la normal.
- Las medidas de a pie (puente, pasillos) **no se escalan**: las cuatro formas comparten el interior.

## 5. Zonas del casco

La fragata es la única clase que **usa las 15 zonas sin dejar ninguna vacía**, y la que las define (`HullZones.h`, `ZoneOfPart`). El reparto de piezas por zona está en `nave_epsilon/LEEME.md`.

| Zona | En la fragata |
|---|---|
| Proa | Escudo cerámico y emisor. Se suelta al llegar a 0 |
| Puente | Platillo, cúpulas, ventanal, bahía y ranuras 1 a 4. **Roja: apaga la nave** |
| Bodegas 1 a 6 | Los seis tanques. Cada uno se suelta con su carga |
| Anillo de curvatura | Los dos rotores. Se sueltan juntos |
| Góndolas | Los dos motores de abajo del triángulo |
| Radiadores | Los paneles de babor y estribor |
| Espina | Eje, cojinetes, torres y cápsulas. **Roja: apaga la nave** |
| Núcleo | Módulo de popa, motor superior y ranuras 5 y 6. **Roja: la hace estallar** |

Las variantes y la minera conservan las 15 zonas; en la minera, las bodegas convertidas en muelles siguen siendo zonas de bodega y se pierden con sus hangares.

## 6. Anclajes del modelo

- **`hp_torreta_1` a `6`** en la normal (`nave_epsilon/LEEME.md`, apartado Torretas): 1 y 2 arriba y 3 y 4 abajo en el platillo; 5 y 6 en el módulo de popa, arriba y abajo. Base de 26 m de radio con corona de franjas de aviso, pozo y pivote. Extras `tipo = "torreta"` y `ranura = N`.
- **Falta `hp_torreta_7`** (decidido el 2026-12-09): la normal tiene 7 huecos en la tabla y el modelo solo 6. Hasta que exista, el séptimo hueco solo cuenta para la defensa puntual. **Decidido (2026-12-17):** **dorsal en la espina**, entre la cabeza y el primer cojinete, donde el arco de fuego cubre la proa y los costados.
- **Falta el extra `base`** (decidido el 2026-12-09): la normal no admite armas pesadas, así que todos sus anclajes llevan `base = "ligera"`. El juego ya lo lee (`LoadGltfMarkers`, `ModuleSlot::heavyBase`). Sin el extra, el código trata el anclaje como **pesado** (`heavyBase = true`); en la normal no cambia nada, porque la clase ya impide las armas pesadas (`heavyWeapons`), pero en la pesada el extra decide qué ranuras las admiten. **Ojo:** `00-familia-humana.md` (§5) dice lo contrario, que sin el extra cuenta como ligera; manda el código hasta que se decida.
- **Torretas:** las de `torretas.gltf` (zócalo de 36 m, pesada de 58 m). La fragata es la primera clase con ellas (`TurretModelFor`).
- **Bahías de drones de serie:** las dos primeras «torretas» de la nave inicial (`starterBays`). No aplican a las fragatas de NPC ni a la ligera y la pesada.
- **`atraque`:** centro del collarín de la bahía de 64 × 84 m, +Y local hacia abajo (`ShipDesign::dockNormal`).
- **`…_escape`:** las siete rejillas de cada uno de los tres motores.
- **Luces:** balizas dorsal y ventral, balizas de los anillos, luces de navegación del platillo, focos de la espina y de la popa, luces de bodega y de bahía, y cinco focos tras el ventanal.
- **Railgun espinal:** propuesta de boca **bajo el emisor de proa**, con el cañón a lo largo de la espina por dentro. Hoy el modelo no tiene sitio marcado; la espinal se monta como módulo sin pieza propia.

## 7. Interior

Hoy (`MakeShipDeck`, clase 2, `OnFoot.cpp`): puente grande → sala en T de popa → **3 tramos de pasillo de 12 m** → ingeniería. Techo de 4,2 m. Las salas que salen hoy: camarote del capitán, comedor, camarote, enfermería y camarote. El **recorrido al anillo** cabe y está hecho (`Recorrido.h`): elevadores del centro al anillo y el **apartamento A** del jugador, el único que existe.

**Cambios decididos en las otras fichas**, que construye antes que nadie la fragata y heredan las demás clases:

- **Camarotes al anillo** (regla 6 del apartado 7 de la familia): `MakeShipDeck` deja de generar camarotes y camas en el casco. Se duerme en el apartamento del jugador y en el **camarote colectivo del anillo** (módulo nuevo).
- **Armería de emergencia** (decidido en la segunda tanda de la familia).
- **Zona recreativa con jardines**: el módulo ya está modelado en Blender (`assets/modelos/recreativa/`, 96 × 54 m, cuatro variantes de canchas). Falta llevarlo al juego (hornear los materiales y animar el agua por shader).
- **Persianas de acero** en el ventanal de mando (apartado 8).

**Decidido (2026-12-17):** reparto con los camarotes fuera del casco (las salas de los tres tramos):

| Tramo | Estribor | Babor |
|---|---|---|
| 1 | Armería de emergencia (junto al puente) | Esclusa |
| 2 | Comedor | Almacén |
| 3 | Enfermería | Reposo temporal |
| Fin | Ingeniería | — |

- **Cápsulas:** **2 de 2 plazas** para 4 tripulantes (**decidido el 2026-12-17**), a popa del tercer tramo. El trayecto del puente a la más lejana (36 m de pasillo más la sala en T) debe caber en el temporizador a ×0,80 y sin errores; una prueba lo mide (`diseno-mantenimiento-avatar.md`).
- **Anillo:** el anillo 1 lleva los apartamentos de los jugadores (hoy solo el A, junto al puente de acceso 1) y el camarote colectivo para la tripulación; el anillo 2, la **zona recreativa** (**decidido el 2026-12-17**: a lo largo de la galería; su bóveda de 13,5 m cabe en el grosor del anillo, de r = 309 a 345 m. Falta comprobar que la banda tiene anchura para sus 54 m; si no, se parte en dos salas).
- **Esclusas y compuertas** en cada tramo; dos ascensores al anillo; lo demás, mantenimiento con puertas bloqueadas.

## 8. Puente

El **puente grande** (`assets/modelos/puente/`, `BridgeDeck.h`), que es el patrón de la familia:

- **54,2 m de ancho**, con el cristal hasta los montantes de x = ±27,1 de la nave, de modo que el ventanal coincide por dentro y por fuera (`ventanal_mando.py`).
- **Anfiteatro hexagonal** de cuatro gradas que baja hasta el foso del pilotaje, con calle central hasta la sala de mantenimiento y servidores dentro de la isla.
- **Tragaluz** de 34,8 × 18 m sobre la sala, que coincide con el de la cúpula por fuera.
- **Silla del capitán** con hologramas; pilotaje con cristal holográfico; puestos de grada y de artilleros, cada uno con un tripulante NPC que el jugador releva con E.
- **Sala en T de popa**, de dos pisos, con la escalera de autorización y las esclusas laterales.
- **Persianas de acero** (decidido el 2026-12-09, todas las clases): se cierran en combate y la vista exterior pasa a cámaras. Reutilizan `puertas_acero` (las de los ventanales del anillo, que ya se dibujan en combate) y la cámara de `RenderView` del apartamento. **Decidido (2026-12-17):** cubren el **ventanal entero** de la cabina (224 m), no solo el tramo del puente, para que la nave cambie de aspecto en combate.
- **Puente oscuro** (`assets/modelos/puente_oscuro/`): una variante del mismo puente, oscura y sobredetallada, con oficina de mando y una cabina ensanchada a 76 m. Está solo en Blender. Si se adopta, el ventanal de la nave (±27,1) y `BridgeDeck.cpp` tienen que crecer con ella.
- Igual en las tres variantes y en la minera (el puente por variante solo cambia del destructor en adelante).

## 9. Plan de modelado

La normal ya existe y **no se rehace** (apartado 8 de la familia: si cambian las decisiones, se anota la diferencia en su `LEEME.md`). Lo que queda:

1. **En `nave_epsilon.blend`:** `hp_torreta_7` con su base, y el extra `base = "ligera"` en los siete anclajes. Exportar con los extras activados.
2. **Persianas de acero** del ventanal de la cabina, con un guion como `ventanal_mando.py` (piezas propias que el juego solo dibuja en combate).
3. **Ligera y pesada** (**decidido el 2026-12-17**): `assets/modelos/fragata/construir_fragata.py`, un guion sin interfaz que reutiliza las funciones de `nave_lib` (el texto interno de `nave_epsilon.blend`) con una tabla de parámetros por variante, como `construir_corveta.py`. Exporta `fragata_ligera.gltf` y `fragata_pesada.gltf` a `game/assets/modelos/`. Es la excepción a «un guion por clase»: la normal sigue siendo el `.blend` hecho a mano. **Primera pasada hecha (2026-12-17):** el guion reutiliza la geometría misma de la nave inicial (no solo `nave_lib`), escalada a 0,8 y 1,267, con lo propio de cada variante: la ligera sin cúpula inferior; la pesada con 9 anclajes, barbetas en las ranuras 5 y 6, costillas en los tanques y faldón cerámico. **Siluetas propias (2026-12-18):** la ligera, esbelta, con un anillo, tres tanques y cuello y cabeza finos; la pesada, con la cabeza en herradura (cabina central unida al cuello y parachoques en bloques, forma aún por cerrar), seis motores y cuatro radiadores en X (9 anclajes). Detalle y pendientes en `assets/modelos/fragata/LEEME.md`.
4. **Minera:** `fragata_minera.gltf`, con el mismo guion, tres muelles de drones y `hp_hangar_1` a `3`.
5. **Interior:** armería, almacén, reposo temporal y camarote colectivo como módulos de `construir_interior.py`, con el estilo del pasillo de referencia; cápsulas; la recreativa horneada para el juego.
6. Texturas: las de la nave (`casco_blanco`, `anillo_blanco`, `casco_puente`, `ventanas`…), ya en `game/assets/modelos/texturas/`.

**Pruebas y capturas que lo dan por bueno:**
- La ligera mide 1264 m y la pesada 2032 m (la nave inicial escalada: mide 1591 m para una clase de 1,5 km); las 15 zonas tienen piezas.
- Anclajes: 6 en la ligera, 7 en la normal, 9 en la pesada (2 de base pesada) y 3 hangares y 4 torretas en la minera.
- Capturas desde proa, popa, perfil y planta de cada variante, y del puente con las persianas cerradas, con `--screenshot` (ver `docs/pruebas.md`).
- A pie: del puente a las cápsulas sin chocar, a ×0,80, dentro del temporizador.

## 10. Cambios en el código

- **Hecho:** nave inicial = fragata normal (`ShipRules`, casco 1,4 UF, 7 huecos, 35 puntos de defensa; `TestShipClasses`); lectura del extra `base` (`LoadGltfMarkers`, `MountAllowed`); registro de modelos por clase y variante (`HumanShipFile`, `LoadHumanShipModels`, `HumanShipModel`); consumo por clase (`ClassMass`, `ConsumptionFactor`).
- **`MakeShipDeck`:** sin camarotes ni `SpotKind::Bed` en el casco; las salas del apartamento 7 (armería, almacén, reposo temporal); el camarote colectivo y las camas en el anillo; cápsulas.
- **Persianas:** dibujarlas en combate como `rotorN_anillo_blindaje_ventanas` y pasar la vista del puente a cámaras.
- **Minera:** el hueco de tipo «hangar» (`hp_hangar_N`, `diseno-combate.md`, fase E) y `kMiningShips` en `Balance.h`.
- **La nave del foco:** hoy sus zonas (`partZones_`), su diseño de módulos y su interior son siempre los de la nave inicial, aunque la nave sea de otra clase. Con la ligera y la pesada hechas, hay que sacarlos de su modelo.
- Pruebas: anclajes y eslora de las variantes, el séptimo anclaje y su base en `nave.gltf`, y el recorrido a las cápsulas de la clase 2.

## 11. Preguntas abiertas

1. ~~**Fragata minera:** ¿lleva una cuarta forma propia como las demás mineras?~~ **Decidido (2026-12-17): se aprueba la propuesta:** sí, con 3 hangares, 6 drones, 60 kt/h y 4 armas (apartado 4).
2. ~~**Cápsulas:** ¿2 cápsulas de 2 plazas a popa del tercer tramo?~~ **Decidido (2026-12-17): se aprueba la propuesta:** sí.
3. ~~**`hp_torreta_7`:** ¿dorsal en la espina o en el módulo de popa?~~ **Decidido (2026-12-17): se aprueba la propuesta:** en la espina, entre la cabeza y el primer cojinete.
4. ~~**Bases pesadas de la pesada:** ¿2 barbetas en el módulo de popa (ranuras 5 y 6)?~~ **Decidido (2026-12-17): se aprueba la propuesta:** sí.
5. ~~**Persianas:** ¿cubren el ventanal entero de la cabina o solo el tramo del puente?~~ **Decidido (2026-12-17): se aprueba la propuesta:** el entero.
6. ~~**Zona recreativa:** ¿en el anillo 2, a lo largo de la galería?~~ **Decidido (2026-12-17): se aprueba la propuesta:** sí.
7. ~~**Reparto de salas** del apartado 7 (armería junto al puente; comedor y almacén; enfermería y reposo temporal).~~ **Decidido (2026-12-17): se aprueba la propuesta:** el de la tabla.
8. ~~**Ligera y pesada con un guion** que reutiliza `nave_lib`, sin tocar el `.blend` de la normal.~~ **Decidido (2026-12-17): se aprueba la propuesta:** sí.

## Licencias

Todo propio: el modelo, sus texturas y los guiones de Blender, bajo **CC BY-SA 4.0** con su `LICENCIA*.txt`; el código, AGPL-3.0-only. Las referencias visuales solo sirven para inspirarse y no entran en el repositorio.
