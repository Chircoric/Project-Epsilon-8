# 00 · Familia humana: decisiones comunes a todas las naves

Documento previo a las fichas por clase (`docs/naves/<clase>.md`, ver `docs/plan-naves-humanas.md`). Fija lo que **todas** las naves de diseño humano comparten, para no repetirlo ni contradecirse. Las cifras son **cifras iniciales para probar**: el balance es empírico y se ajusta jugando (`Balance.h`).

Fuentes: `assets/modelos/nave_epsilon/LEEME.md` (la nave inicial), `game/include/game/HullZones.h`, `Balance.h` (`kShipClasses`), `docs/diseno-combate.md` y `assets/modelos/interior/LEEME.md`.

## 1. La nave inicial es el patrón

La nave inicial (`nave.gltf`) es la referencia. Mide **1591 m** de proa a popa (contando el mástil del deflector), con anillos de **690 m** de diámetro y origen a media eslora. Su anatomía, que la familia hereda:

| Parte | En la nave inicial |
|---|---|
| Cabeza | Platillo en forma de gota con cúpula de mando y cúpula inferior de sensores; ventanal corrido y bahía de atraque en la panza |
| Proa | Escudo de losetas cerámicas ablativas y emisor |
| Espina | Eje central con cojinetes, torres de sensores, cápsulas y balizas |
| Bodegas | Seis tanques alrededor del núcleo, cada 60°, con compuerta curva y grúa |
| Anillos | Dos rotores que giran en sentido contrario, 1 g en la cara interior, una vuelta cada ~36 s, con tres puentes de acceso a 120° |
| Popa | Módulo de popa con tres motores iónicos de rejilla en triángulo y radiadores de paneles solares |
| Ranuras | Nodos vacíos `hp_torreta_N` sobre bases de 26 m con franjas de aviso |

**Lectura de la familia:** una nave humana es siempre *cabeza de mando → espina → núcleo con motores*, con **anillos giratorios** que dan gravedad, **tanques de carga** alrededor del eje y **torretas cuadradas** sobre bases de aviso. Blanco mate, cerámica en el borde de ataque, ventanas encendidas, nada de formas orgánicas.

## 2. Lenguaje de silueta

**Qué comparten todas las clases (y las distingue de la alienígena):**

- Acabado de chapa blanca mate con juntas biseladas, remaches, escotillas y franjas de aviso amarillas y negras.
- Geometría rígida e industrial: cilindros, vigas de celosía triangular, bases macizas redondeadas. La alienígena es continua y sin aristas rectas.
- Cabeza con cúpula de cristal y ventanal; ventanitas encendidas en filas.
- Balizas blancas de doble destello, luz roja a babor y verde a estribor.
- Torretas cuadradas de `torretas.gltf`.
- Ninguna viga ni lámpara flota: todo lleva base, brida o soporte (regla del modelado de la nave inicial).

**Qué cambia con la clase** (la ficha de cada nave lo concreta):

| Clase | Rasgo que la define |
|---|---|
| Dron | Sin cabeza ni anillo: un cuerpo funcional con el módulo de trabajo |
| Corveta | La anatomía entera, compacta; un solo anillo pequeño |
| Fragata | La inicial: cabeza, seis bodegas, dos anillos |
| Crucero | Más espina y más torres; cabeza proporcionalmente menor; blindaje lateral |
| Destructor | Casco más largo y estrecho, torretas en filas, bodegas pegadas al eje |
| Acorazado | Capa de blindaje exterior, torres pesadas, cabeza hundida en el casco |
| Carguero | Las bodegas son el volumen dominante; hangares de dron; cabeza pequeña a proa |
| Supercarguero | Módulos de bodega en rejilla generados por script; casi una estación |
| Capital | Varias cabezas o torres de mando; distritos habitados en los anillos |
| Capital suprema | Estructura de ciudad: varios anillos dobles y espinas múltiples |

Regla: **cada clase debe poder reconocerse por la silueta a distancia**, sin leer el nombre. Si dos fichas se parecen demasiado, se cambia una.

## 3. Variantes: ligera, normal y pesada

**Decidido (2026-12-09): tres cascos distintos por clase.** Cada variante es su propio modelo, con su silueta, su eslora de `kShipClasses` y sus anclajes. No hay piezas `var_*` ni extras `desde`.

- **Archivos:** `game/assets/modelos/<clase>_ligera.gltf`, `<clase>.gltf` (normal) y `<clase>_pesada.gltf`. Un solo guion de Blender por clase (`construir_<clase>.py`) con una tabla de parámetros por variante y funciones comunes, para no triplicar el trabajo a mano; cada variante puede además llevar piezas propias.
- **Qué los distingue:** no basta con escalar. La ligera es más fina y aligerada; la pesada, más ancha, con blindaje y torres pesadas. Cada ficha describe las tres siluetas.
- **Anclajes:** cada modelo lleva exactamente `weaponSlots` anclajes `hp_torreta_N` de su variante (corveta 2/2/3, crucero 10/12/16…). Sin extras de variante.
- **Interior:** es **común a las tres variantes** de una clase (las medidas de a pie no se escalan); cambia solo el exterior. El interior de a pie sale de la clase, no de la variante.
- **Puente: excepción desde el destructor.** El puente del destructor y el del acorazado tienen **más niveles cuanto más pesada es la variante** (destructor 2/3/4, acorazado 3/4/5); el de la corveta, la fragata y el crucero es el mismo en las tres. Hay que sacar un puente por variante en esas dos clases.
- **Qué cambia en cifras:** tamaño, velocidad, armamento y resistencia, como ya recoge la tabla. Nada de mecánicas nuevas por variante.
- **Coste:** cada ficha de clase debe describir tres cascos, y el registro de modelos del juego es por **clase y variante**, no solo por clase (ver `01-corveta.md`, apartado 10).

## 4. Zonas del casco: las 15 de siempre

El motor tiene una lista cerrada de **15 zonas** (`HullZone`): proa, puente, seis bodegas, anillo de curvatura, góndola de babor y de estribor, radiador de babor y de estribor, espina y núcleo. Cada zona sostiene un sistema (las góndolas empujan, el anillo curva el espacio, los radiadores enfrían, el puente apunta, el núcleo alimenta el reactor) y `docs/diseno-combate.md` pide que **los enemigos usen el mismo sistema**. Decisión:

- **Toda nave humana define las 15 zonas.** El nombre de cada pieza del modelo empieza por el de su zona (`proa_`, `puente_`, `bodega_N_`, `rotor1_anillo_`, `gondola_babor_`, `radiador_babor`, `espina_`, `nucleo_`…), igual que en la inicial, y `ZoneOfPart` las reparte solas.
- **Zonas rojas:** el puente y la espina apagan la nave al caer; el núcleo la hace estallar. Se mantiene en todas las clases.
- **Lo que no tiene sentido en una clase** (una corveta con seis bodegas) se resuelve **dejando la zona vacía y sin pieza**, no cambiando la lista. Una zona sin piezas cuenta como un sistema ausente. *A confirmar en el código al documentar la corveta.*
- **Bodegas:** el motor limita a **6**. Propuesta: dron 0; corveta 2; de fragata en adelante, 6, que crecen en tamaño con la clase. En los supercargueros y capitales, cada «bodega» es un grupo de módulos (el script los genera).
- Para el panel Estructura, cada modelo da su `ZoneLayout` (bolas por zona, planta, `ringRadius`, `extent`), calculado al cargar.

## 5. Anclajes del modelo

Todos los modelos de la familia usan los mismos nombres:

| Nodo | Qué es |
|---|---|
| `hp_torreta_N` | Ranura exterior de módulo: torreta, radiador, sensor o blindaje. +Y local hacia fuera del casco; extras `tipo = "torreta"` y `ranura = N` |
| `hp_hangar_N` | Bahía de drones (nombre previsto en `diseno-combate.md`) |
| `atraque` | Centro del collarín de la bahía de atraque; +Y local hacia abajo. Lo usa `ShipDesign::dockNormal` |
| `…_escape` (en el nombre de la pieza) | Rejillas de los motores; el juego saca una estela de cada una |
| Luces | Por nombre: «baliza», «luz_babor», «luz_estribor» o acabado en «_luces»; «soporte», «mastil» y «base» no son lámparas |
| `giro_anillo_1` y `_2` | Animaciones del anillo; el juego gira las piezas `rotorN_` por el prefijo |

Reglas:

- **Una ranura por hueco.** Fragata ligera: 6; pesada: 9 (con pesadas). Hasta el crucero y el destructor se colocan a mano; de acorazado en adelante (25 a 800 huecos) **las coloca un script** en una rejilla o en filas.
- Las ranuras deben cubrir el casco: arriba, abajo y a los lados, para que el arco de fuego no deje ciegos.
- Las bases de torreta llevan siempre el pozo, el pivote y las franjas de aviso de la inicial.
- **Extra `base` (decidido el 2026-12-09):** cada `hp_torreta_N` lleva `base = "ligera"` (zócalo de 36 m) o `base = "pesada"` (barbeta que aloja la torreta pesada de 58 m). **El juego solo deja montar un arma pesada en un anclaje de base pesada.** En las clases sin armas pesadas (todas las ligeras, y la normal hasta el destructor) todas las bases son ligeras; en las demás, cada modelo decide cuáles son pesadas. La nave inicial (fragata normal, sin pesadas) las lleva todas ligeras. Un anclaje sin el extra cuenta como `base = "ligera"`.
- Los hangares sustituyen a huecos no pesados (corveta, fragata y crucero mineros) o a todos (carguero y supercarguero).
- **Texturas:** PBR con `_color`, `_orm` y `_normal`, generadas con numpy desde un guion de la nave; mallas cerradas (el juego descarta caras traseras).

## 6. La escala: lo que crece y lo que no

**Anillos.** Regla: **radio del anillo = 0,22 × eslora** (la inicial: 345 / 1591 = 0,217), con la vuelta que da 1 g: `T = 2π·√(R/g)`.

| Clase (normal) | Eslora | Radio del anillo | Vuelta |
|---|---|---|---|
| Corveta | 0,30 km | 66 m | 16 s |
| Fragata | 1,5 km | 330 m | 36 s |
| Crucero | 2,8 km | 616 m | 49 s |
| Destructor | 3,8 km | 836 m | 58 s |
| Acorazado | 6,5 km | 1,4 km | 76 s |
| Carguero | 8 km | 1,8 km | 85 s |
| Supercarguero | 20 km | 4,4 km | 134 s |
| Capital | 40 km | 8,8 km | 190 s |
| Capital suprema | 120 km | 26 km | 330 s |

La corveta gira a ~3,7 vueltas por minuto, el límite razonable para una vuelta que no maree. El dron no lleva anillo. En cada clase se decide cuántos anillos hay (dos en sentido contrario, como la inicial, o más en las capitales).

**Puentes.** El puente de 54,2 m de la inicial es el patrón, y su ventanal debe coincidir con el de la cúpula por fuera. Cifras iniciales de ancho útil:

| Clase | Puente | Nota |
|---|---|---|
| Dron | — | Sin puente; solo el puesto de control |
| Corveta | 14 m | Un solo nivel |
| Fragata | 54 m | El actual |
| Crucero | 62 m | |
| Destructor | 70 m | |
| Acorazado | 80 m | |
| Carguero | 60 m | Cabeza pequeña: la nave es carga |
| Supercarguero | 90 m | |
| Capital | 140 m | Más puentes secundarios |
| Capital suprema | 200 m | Más puentes secundarios |

El puente crece despacio (la tripulación no crece en proporción a la nave) y las clases grandes añaden **puentes secundarios** (artillería, hangares, ingeniería) en lugar de ensanchar el principal.

**Interior por clase** (`MakeShipDeck`): pasillos de 12 m por tramo, hasta 10; techo de 3,2 m más 0,5 m por clase, tope de 8 m. Se mantiene: el interior sigue en el **estilo humano** de `construir_interior.py` con el pasillo de referencia aprobado. A partir del acorazado los tramos no bastan y la ficha propondrá **distritos**.

## 7. Qué lleva cada nave por dentro

| Clase | Tripulación (Internet) | Salas | Cápsulas | Recorrido al anillo |
|---|---|---|---|---|
| Dron | 0 | — | — | — |
| Corveta | 2 | comedor (camarotes en el anillo) | sí | por hacer (ascensor corto al anillo de 66 m) |
| Fragata | 4 | comedor, enfermería y almacén (camarotes en el anillo) | sí | **hecho** (`Recorrido.h`) |
| Crucero | 6 | comedor, 3 enfermerías, almacén, armería, reposo temporal (camarotes en el anillo) | sí | **no cabe hoy** (por la fórmula de `OnFoot.cpp:176`; ver `02-crucero.md`) |
| Destructor | 8 | comedores ×2, 3 enfermerías, almacén, armería, reposo temporal, recreativa (camarotes en el anillo) | sí | **no cabe hoy**; se rehace por clase (ver `03-destructor.md`) |
| Acorazado | 12 | dos cubiertas (mando y servicios), 3 enfermerías, 2 comedores, armería, recreativa (camarotes en el anillo); ver `04-acorazado.md` | sí | por clase (6,9 m de suelo) |
| Carguero | 20 | 7 tramos: 3 enfermerías, 2 comedores, 2 almacenes, 2 zonas de estiba, armería, reposo, recreativa, oficina de carga (camarotes en el anillo); ver `05-carguero.md` | sí (10, en dos grupos) | por clase (7,6 m de suelo) |
| Supercarguero | 30 o más | por distritos (mando, servicios con carro, estiba); 7 enfermerías, 6 zonas de estiba; ver `06-supercarguero.md` | sí (16, en cuatro grupos) | por clase (ascensor y escalera final) |
| Capital | 30 o más | por distritos, 3 puentes secundarios navegables, 9 enfermerías; ver `07-capital.md` | sí (24, en seis grupos) | por clase (escalera final) |
| Capital suprema | 30 o más | por distritos, 4 puentes secundarios, distrito de población, 14 enfermerías; ver `08-capital-suprema.md` | sí (48, en doce grupos) | por clase (escalera final) |

Reglas comunes:

1. **Escape en cápsulas:** en toda clase con interior, el recorrido del puente a las cápsulas cabe en el temporizador **a velocidad ×0,80 y sin errores**. Una prueba lo comprueba (`docs/diseno-mantenimiento-avatar.md`).
2. **Esclusas y compuertas** en casi cada pasillo y sala; dos ascensores; lo demás es mantenimiento (puertas bloqueadas, sin interior).
3. **Zona residencial con acceso parcial** en los anillos: un apartamento por jugador junto a los elevadores centro→anillo; las puertas ajenas, cerradas. Hoy solo el apartamento A y solo en la nave inicial.
4. **El recorrido del casco al anillo** no cabe del **crucero** para arriba (el techo de los tramos supera el suelo del recorrido: `up(4,4) ≤ kRouteFloor − 0,12` falla con techo de 4,7 m). El `LEEME.md` del pasillo dice «destructor»; por la fórmula es el crucero, a confirmar con una prueba. **Decidido (2026-12-09): el recorrido se rehace por clase**, con el suelo del piso de arriba a `techo + 0,12 m`, en lugar de reutilizar el de la fragata.
5. **Bambú a bordo:** la madera barnizada de la nave es bambú cultivado, con plantas como soporte vital.
6. **Camarotes exclusivos del anillo (decidido el 2026-12-09, toda la familia).** Ninguna clase lleva camarotes ni camas en los tramos del casco: se duerme en el anillo (apartamento del jugador y camarotes de la tripulación). En el casco quedan comedor, enfermerías, almacén, armería, reposo temporal y cápsulas. Consecuencias:
   - Toda clase con tripulación necesita **anillo habitable y un recorrido hasta él** (la corveta incluida).
   - El dron no tiene anillo y **no tiene interior** (decidido el 2026-12-09): sin camarote ni puesto a pie. La línea de `diseno-mantenimiento-avatar.md` ya lo recoge.
   - `MakeShipDeck` deja de generar camarotes ni `SpotKind::Bed` en el casco; las camas pasan al anillo (y a la vista del apartamento).
   - Hay que revisar «dormir» (solo atracado y sin peligro) y «comer» en `diseno-mantenimiento-avatar.md`: el jugador duerme **en el anillo**, a donde llega por elevador, y no en la nave de estación.
   - El camarote colectivo del anillo es un módulo nuevo del estilo humano.
7. **Persianas de acero en el ventanal de mando (decidido el 2026-12-09, todas las clases).** Se cierran en combate y la vista exterior pasa a cámaras. Reutiliza `puertas_acero` y la cámara de `RenderView` del apartamento. Hay que añadirlas a la nave inicial y modelarlas en cada clase.

## 8. Qué se hace con las naves que ya existen

- **Nave inicial (fragata):** no se toca; es la referencia. Si cambian las decisiones de arriba, se anota la diferencia en su `LEEME.md` en lugar de rehacerla.
- **Dron minero (`dron.gltf`, 34 m):** se revisa al final, solo para contrastar con la familia.
- **Torretas cuadradas (`torretas.gltf`):** valen de la fragata en adelante; las pesadas solo en clases con `heavyWeapons`. La corveta usará torretas pequeñas propias (`torretas_pequenas.gltf`, por hacer); el dron minero va desarmado (decidido el 2026-12-09, ver `09-dron.md`).

## 9. Licencias y flujo

- Todo el código es AGPL-3.0-only, con cabecera `SPDX-License-Identifier` y `Copyright (C) 2026 Chircoric`.
- Los modelos, texturas y sonidos son **propios**, bajo **CC BY-SA 4.0**, con su `LICENCIA*.txt`. Las referencias visuales (helicóptero de combate, NERV, Forward Unto Dawn, paquetes de Sketchfab) sirven solo para inspirarse y no entran en el repositorio.
- Cada nave tendrá su carpeta `assets/modelos/<clase>/` con `LEEME.md`, guion de Blender como fuente única y exportación a `game/assets/modelos/`.

## Nave inicial = fragata normal (aplicado el 2026-12-09)

La nave inicial pasó de **fragata ligera a fragata normal**. La fragata ligera sigue siendo la **unidad de referencia** de todo el juego (`kReferenceHull` y `kReferenceShield`, «UF» en `multijugador.md`, vida de las estaciones, casco de los enemigos), pero ya no es la nave del jugador, que vale 1,4 UF.

Qué cambió en el código:

- `ShipRules::variant` = `Normal` y `hull` = `kFrigateNormalHull` (1,4 × `kReferenceHull`), en `Balance.h`.
- Huecos de armas del jugador: 6 → 7 (`kShipClasses`). Defensa puntual: 30 → 35 puntos. Las armas pesadas siguen sin montarse en la normal.
- La eslora de la tabla pasa a 1,5 km (afecta a `MakeShipDeck`, que sigue dando 3 tramos).
- La velocidad del jugador **no** sale de la tabla de clases (la tabla solo la usan los hostiles), así que no cambia.
- Los enemigos y las estaciones no cambian: siguen midiéndose en UF. Las fragatas hostiles siguen siendo ligeras.
- Pruebas: `TestShipClasses` comprueba clase, variante y casco del jugador, y `DefensePoints` normal = 35.

Queda por probar en juego: el jugador es un 40 % más duro, y las pruebas de combate se miden contra la referencia.

**Pendiente derivado (decidido el 2026-12-09):** la normal tiene 7 huecos de armas (`kShipClasses`), pero `nave.gltf` solo trae 6 anclajes `hp_torreta`. **Se añade `hp_torreta_7` al modelo** (propuesta: segunda ranura en el módulo de popa o en la espina); la tabla se queda en 7. Hasta entonces, el 7.º hueco solo cuenta para la defensa puntual (35 puntos).

**Hallazgos de la ficha de la corveta** (ver `01-corveta.md`):

- Las zonas vacías **ya funcionan**: `ZonePresent` y `WoundAnomaly` mandan el daño de una zona ausente a la de dentro. La pregunta 3 queda resuelta en el motor (los alienígenas ya lo usan); falta comprobarlo en la nave del jugador.
- Hoy todas las naves humanas usan **el mismo modelo** (`assets_.ship`) y la misma `ShipDesign`/`ZoneLayout`. Para tener modelos por clase hay que hacer un registro por clase; lo hace la primera nave que se modele.
- Las torretas (zócalo de 36 m, pesada de 58 m) son demasiado grandes para una nave de 300 m. **Decidido (2026-12-09): una familia de torretas pequeñas propias** (`torretas_pequenas.gltf`) para el dron y la corveta; de la fragata en adelante, las de `torretas.gltf`.
- El puente grande es una constante de la fragata (`BridgeDeck.h`): cada clase necesita el suyo.

## Decisiones tomadas en las fichas (2026-12-09) — segunda tanda

- **Persianas de acero** en el ventanal de mando, con la vista exterior pasando a cámaras en combate, en **todas las clases con ventanal de mando** (sistema `puertas_acero`). Regla 7 del apartado 7: la nave inicial y la corveta también las llevan.
- **Armería de emergencia y zona recreativa con jardines:** las construye **antes la fragata** (la nave inicial); crucero, destructor y acorazado las heredan. Pendiente en la nave inicial: reabrir su interior.
- **Puente por variante:** en destructor y acorazado el **puente** cambia de número de niveles con la variante (destructor 2/3/4, acorazado 3/4/5); el resto del interior sigue común.
- **Motores de popa:** crucero 5, destructor 7 y acorazado 9.
- **Esloras:** la pesada del destructor baja de 5,0 a **4,6 km** (`Balance.h`) para no coincidir con el acorazado ligero.
- **Destructor sin variante minera.** **Acorazados:** también una flotilla NPC de **nivel 5** (`kFleetClass` y `multijugador.md` por ampliar).
- **Acorazado:** interior en dos cubiertas con ascensores.

## Decisiones tomadas en las fichas (2026-12-09)

- **Variantes:** tres cascos distintos por clase (§3).
- **Mineras humanas:** corveta y crucero llevan una **cuarta forma minera propia**, sin ligera ni pesada, con las cifras de la fila «normal» y hangares integrados (`hp_hangar_N`). El **carguero** también (decidido el 2026-12-09). El **supercarguero** también (decidido el 2026-12-09). Solo falta la fragata, que se decide en su ficha.
- **Camarotes:** exclusivos del anillo **en toda la familia** (regla 6 del apartado 7). En el casco, el crucero lleva tres enfermerías (babor, estribor y torso).
- **Recorrido al anillo** por clase; **torretas pequeñas** propias para dron y corveta; **bodegas** del crucero en dos grupos; **apartamento A** tal cual en el crucero; **`hp_torreta_7`** en la nave inicial.

## 10. Preguntas abiertas

1. ~~¿La nave inicial es una fragata ligera o normal?~~ **Decidido (2026-12-09): es una fragata normal** (1,5 km en `kShipClasses`; el modelo mide 1591 m con el mástil del deflector). El modelo no se toca. Aplicado en el código; ver «Nave inicial = fragata normal» más abajo.
2. ~~¿La corveta lleva anillo propio?~~ **Decidido (2026-12-09): sí, de 66 m**, para mantener la gramática de la familia. La regla «radio = 0,22 × eslora» queda aprobada para todas las clases.
3. **Zonas vacías:** el motor ya las admite (ver los hallazgos de la corveta). ¿Se acepta dejar sin piezas las zonas que una clase no necesita? Propuesta: sí.
4. ~~Puentes secundarios de las capitales.~~ **Decidido (2026-12-09): navegables**, con puestos y NPC (artillería, hangares, ingeniería). Más trabajo en las fichas de la capital y la capital suprema.
5. ~~Variantes.~~ **Decidido (2026-12-09): tres cascos distintos por clase** (ver §3).
6. ~~Una nave por jugador en capitales y supercargueros.~~ **Decidido (2026-12-09): también el jugador** puede llevar una de 20 a 120 km. Consecuencias para las fichas de esas clases: interior jugable completo por distritos, tripulación de 30 o más, camarotes y apartamentos en los anillos y puentes secundarios navegables; y revisar `multijugador.md` (flota, coste y personas por nave).

## 11. Consumo de recursos por clase (aplicado el 2026-12-17)

Cuanto más grande es la nave, más recursos consume al moverse. Cada clase y variante tiene un **factor de masa M = (tamaño en UF)^0,8 ÷ 1,4^0,8**, con la nave inicial (fragata normal) en M = 1. El tamaño es el casco en UF, salvo en el carguero y el supercarguero, que usan el casco anterior a la revisión del 2026-12-17 (30 y 100 UF en la normal): su masa no bajó con su blindaje, igual que su volumen en hangar (`kVolumeUF`).

- M multiplica todas las cifras de propulsión de `DriveRules` y `ShipRules`: el gas iónico y el de maniobra, la energía de impulso y de crucero, y la antimateria para formar y mantener la burbuja.
- **La autonomía se conserva:** el depósito de antimateria, la reserva de energía, el reactor y la síntesis en parada crecen con el mismo M. Con el depósito lleno, toda clase forma unas 21 burbujas.
- Encima de M va el **multiplicador por carga** de `multijugador.md` (§8): ×(1 + (carga ÷ capacidad)²).
- Ejemplos con la variante normal: corveta M = 0,17; crucero 2,5; acorazado 8,4; carguero 11,6; capital 73; capital suprema 462.
- Tabla completa por clase y variante: `estadisticas-naves-humanas.pdf`, apartado 4.
- **En el código:** `ClassMass` y `ClassSize` (`Balance.h`; el campo `ShipClass::size` guarda el tamaño de las clases de carga), `ShipRules::classMass` y `ShipState::classMass`/`cargoFill`, y `ConsumptionFactor` (`Ship.cpp`). `RulesForClass` escala la reserva de energía, el depósito y la antimateria y el gas de salida con M, y la bodega con el tamaño. `FormationEnergy`, `MaintenancePower`, el gas de los iones y de maniobra y la energía de impulso y crucero se multiplican por `ConsumptionFactor`; el reactor, la recarga y la síntesis en parada, por M. `StepDrive` y `StepReactor` reciben las cifras de cada nave (`Vessel::rules`), no las de serie. Cada almacén suma un 10 % (`kStorageMoveCost`).
- **Bodega en el código:** crece en proporción al tamaño desde los 3000 kt de la nave inicial (capital suprema normal: 3000 × 3000 ÷ 1,4 ≈ 6,4 Mt). La tabla del PDF usa «3000 kt × casco», que daría 4200 kt a la fragata normal; se deja así para no cambiar la nave del jugador.
- **Efecto en la nave inicial:** solo el de la carga. Con la bodega casi vacía de salida, gasta lo mismo que antes; llena, el doble.
- Prueba: «Consumo por clase», junto a la tabla de clases, en `tests/game_tests.cpp`.

## 12. Maniobra, daño y mantenimiento por clase (aplicado el 2026-12-17)

Antes eran iguales para todas las naves. Ahora `RulesForClass` (`Ship.cpp`) las escala desde la nave inicial, con *r* = eslora ÷ 1,5 km:

| Cifra (`ShipRules`) | Regla |
|---|---|
| `turnRate` (giro máximo) | × r^−0,5 |
| `turnAccel` (aceleración de giro) | × r^−0,75 |
| `driftTime` (derrape) | × r^0,4 |
| `shatterSpeed` (choque que la deshace) | × r^−0,25 |
| `heatBurn` (quemadura junto a una estrella) | × casco relativo: todas aguantan el mismo tiempo |
| `repairPerHour` (reparación en órbita) | × (casco relativo)^0,8: las grandes tardan algo más |
| `startSilicate` (arena de salida) | × escudo relativo |

- La nave inicial no cambia. Tabla completa: `estadisticas-naves-humanas.pdf`, apartado 6.
- Prueba: «Maniobra, daño y mantenimiento por clase», dentro de «Consumo por clase», en `tests/game_tests.cpp`.

