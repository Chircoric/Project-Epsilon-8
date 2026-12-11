# 09b · Dron de combate humano

Ficha nueva, derivada de `09-dron.md` (pregunta 4, decidido el 2026-12-09): el **caza no tripulado** de los hangares de escoltas del **supercarguero** (4 plazas), la **capital** (12 / 20 / 28) y la **capital suprema** (24 / 40 / 56). Es un **modelo aparte** del dron minero. Las cifras son **propuestas iniciales para probar**; lo que ya existe en el código se cita con su archivo.

## 1. Papel en el juego

- **Escolta de bolsillo:** sale de un hangar de la nave madre, se pone a la orden del jugador y ataca o protege. Resuelve lo que decidimos en `09-dron.md`: **el dron minero va desarmado y necesita escoltas**.
- **Misma clase, otra misión:** la fila **Dron** de `kShipClasses` (500 km/s, 1 hueco de arma, 0,01 de casco) encaja mejor con un caza que con el minero (que va a 12 km/s por `DroneRules`). **Esta clase es el dron de combate**; el minero solo toma de ella el casco.
- **Jugador:** lo manda desde el panel de flota y, **desde la sala de pilotos de la cubierta de vuelo, puede lanzarse a pie al caza y tomar su mando** (decidido en `07-capital.md`). Sin interior: se maneja en vista exterior, como cualquier nave controlada por el foco de flota.
- **NPC:** los escoltas de las capitales y del supercarguero NPC aliados usan el mismo modelo. **No hay hostil humano de clase dron** (decidido el 2026-12-09): los enemigos de esa clase siguen siendo los alienígenas (`alien_dron.gltf`).
- Sin tripulación a bordo.

## 2. Cifras (`kShipClasses`, `Balance.h`)

| | Ligera | Normal | Pesada |
|---|---|---|---|
| Eslora | 27 m | 34 m | 45 m |
| Casco (UF) | 0,007 | 0,01 | 0,015 |
| Escudo (UF) | 0,007 | 0,01 | 0,015 |
| Velocidad | 600 km/s | 500 km/s | 420 km/s |
| Huecos de armas | 1 | 1 | 1 |
| Armas pesadas | no | no | no |

- Resistencia: del orden de 1 % de una fragata ligera. Un enjambre de 20 es 0,2 fragatas de casco: **su fuerza es el número, no cada uno**.
- **Arma única:** una torreta pequeña de base de 10 m (`torretas_pequenas.gltf`, la de la corveta) en el morro. Pesada: la misma torreta con más cadencia (cifra a probar).
- **Sin escudo propio relevante** (0,01): se protege del daño sostenido con **maniobra** y con la cobertura de la nave madre.

## 3. Silueta y referencias

**Idea:** un **caza ligero de líneas humanas**: fuselaje corto y afilado, un solo motor con tobera grande, dos alas pequeñas y la torreta de 10 m al frente. Se lee a distancia como una **flecha de cabeza ancha** y se distingue del dron alienígena (punta de flecha con cuchillas) y del minero (cuerpo redondeado con broca).

Proporciones propuestas para la normal (34 m, ejes del motor: proa a +Z, −Y arriba):

| Parte | Medida | Notas |
|---|---|---|
| Fuselaje | 34 × 6 × 5 m, de sección oval y proa en cuña | Blanco humano con franja de unidad |
| Torreta | Base de 10 m en el morro, un cañón | Del conjunto `torretas_pequenas` |
| Alas | 2 de 12 m de envergadura, con ligero diedro | Con los paneles de aviso de la familia |
| Motor | 1 tobera central de 4 m, con anillo de refrigeración | Rastro de la familia; anclaje `…_escape` |
| Cabina falsa | Ventanal oscuro de 5 m sobre el morro | Es una **sensor-cúpula**, no cabina: no hay piloto |
| Baliza y luces | Baliza ámbar de escolta, luces de posición verde y roja | |

**Qué la distingue:** del dron minero, el **morro armado y las alas**; del alienígena, las **líneas humanas** (blanco, franja, tobera).

Referencias (inspiración, no entran al repositorio): cazas y drones de combate de la ciencia ficción y la aviación actual.

## 4. Variantes

**Tres cascos distintos** (`dron_combate_ligera.gltf`, `dron_combate.gltf`, `dron_combate_pesada.gltf`), según la regla de la familia (a diferencia del minero, que escala una sola malla):

- **Ligera (27 m):** fuselaje y alas más cortas; rápida y frágil; 1 hueco, sin franja.
- **Normal (34 m):** la descrita.
- **Pesada (45 m):** doble motor, blindaje en el morro y una torreta con más cañón; 420 km/s.

## 5. Zonas del casco

Como el dron minero, **el dron de combate no usa las 15 zonas** (`ZonePresent`):

| Zona | En el caza |
|---|---|
| Núcleo | El fuselaje; **roja: estalla** |
| Góndolas | El motor (o los dos en la pesada) |
| Puente | **Vacía** (sin piloto) |
| Resto | Vacías |

Sin motor, queda a la deriva; sin núcleo, estalla.

## 6. Anclajes del modelo

- **`hp_torreta_1`**, en el morro, con el extra `base = "ligera"`.
- `…_escape` en la tobera.
- **`atraque`** de dron: collarín de 6 × 8 m bajo el vientre, para posarse en la rampa del hangar.
- Luces de posición y baliza ámbar (nodos de luz).

## 7. Interior

**Ninguno.** Es una nave no tripulada; el jugador la maneja desde la nave madre o lanzándose a ella desde la sala de pilotos.

## 8. Puente

**Ninguno.**

## 9. Plan de modelado

Carpeta `assets/modelos/dron_combate/` con `LEEME.md` y `construir_dron_combate.py`.

1. Fuselaje y cabina falsa (funciones de `nave_lib`).
2. Alas, motor y tobera.
3. Anclajes `hp_torreta_1`, `…_escape` y `atraque`.
4. Tres variantes con el mismo guion y una tabla de parámetros.
5. **Texturas:** reutilizar las de la nave y añadir franja de unidad y baliza.

**Presupuesto de triángulos:** menos de **1/30 de `nave.gltf`** por dron (a medir): **se dibujan por decenas**; lo mismo para la instanciación (una malla, muchas matrices).

**Pruebas y capturas:**
- Eslora 34 m ±2 %; un anclaje `hp_torreta_1`; carga en el juego.
- Capturas de proa, perfil y planta; el enjambre saliendo de un hangar.

## 10. Cambios en el código

- **Hangares de escoltas** (nuevo tipo de módulo o anclaje): `hp_hangar_N` hoy solo sirve a los drones mineros; hay que distinguir **hangar minero / hangar de escoltas** (`Armament.h`, `Session.h`, `ShipModules.h`).
- **Salida y regreso:** despegue desde el hangar, formación con la nave madre y reatraque.
- **Órdenes de escolta** en el panel de flota (atacar, proteger, regresar).
- **Control directo:** tomar el mando del caza desde la sala de pilotos (cambio de foco ya existente en `Session.h`).
- **Instanciación** y tope de simulados (~24 por nave, como en los mineros); el resto cuenta como ritmo de daño sin simularse.
- **Daño:** `WeaponKind::Drone` ya existe (solo en `Console.cpp:826` como etiqueta de arma); definir si el caza usa torreta propia o un arma de dron.
- `GameModels`: carga de `dron_combate*.gltf` en `GameAssets`.
- Pruebas: zonas, anclajes, hangar, despegue/regreso.

## 11. Preguntas abiertas

1. ~~Daño.~~ **Decidido (2026-12-09): torreta pequeña de la corveta** (cinética); no se crea otra arma.
2. ~~Hangar.~~ **Decidido (2026-12-09): módulo propio de escoltas**, con su anclaje y su modelo de rampa, distinto del hangar minero.
3. ~~Enjambre.~~ **Decidido (2026-12-09): tope de ~24 cazas simulados por nave madre**, como los mineros; el resto cuenta como ritmo de daño.
4. ~~Equivalente hostil.~~ **Decidido (2026-12-09): no.** El caza es solo escolta del jugador (y de sus naves NPC aliadas); los hostiles de clase dron siguen siendo los alienígenas. El dron humano de combate no aparece como enemigo, ni la franja de unidad hostil.
