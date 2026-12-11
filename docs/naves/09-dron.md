# 09 · Dron humano (revisión)

Última ficha de la serie. A diferencia de las demás **no se modela nada nuevo**: el dron minero (`dron.gltf`, 34 m) y la bahía (`bahia_drones.gltf`) ya existen y están en el juego (`assets/modelos/drones/LEEME.md`). Esta ficha los **contrasta con la familia** (`00-familia-humana.md`) y deja anotado qué cambia, qué se queda y qué queda por decidir. Las cifras son las del código; lo nuevo, propuestas para probar.

## 1. Papel en el juego

- **Dron minero:** sale de una bahía (`hp_hangar_N` en las mineras, o una bahía de módulo en el resto), vuela a un planeta o campo de asteroides, mina hasta llenar la bodega y descarga en la nave madre (`Session.h`, `DroneRules`). Es el equivalente humano del dron alienígena más pequeño (`diseno-combate.md`).
- **Sin tripulación ni interior** (decidido el 2026-12-09, `00-familia-humana.md`): no tiene camarote, ni puesto a pie, ni puente. Lo único «de control» es el **puesto del jugador en la nave madre**, que da la orden desde el panel de drones.
- **Jugador:** nunca lo pilota; lo manda. La clase «dron» de `kShipClasses` es **el dron como casco**: sirve para su resistencia, su tamaño y su lugar en las tablas (flotas, defensa, daño).
- **NPC:** los mineros enemigos pueden ser un efecto visual sin lógica por dron (`diseno-combate.md`).

## 2. Cifras

`kShipClasses` (`Balance.h`), clase dron:

| | Ligera | Normal | Pesada |
|---|---|---|---|
| Eslora | 27 m | **34 m** (el modelo actual) | 45 m |
| Casco (UF) | 0,007 | 0,01 | 0,015 |
| Escudo (UF) | 0,007 | 0,01 | 0,015 |
| Velocidad (clase) | 600 km/s | 500 km/s | 420 km/s |
| Huecos de armas | 1 | 1 | 1 |
| Armas pesadas | no | no | no |

`DroneRules` (el dron minero en uso): 2 por bahía, **12 km/s** simulados, **20 kt** de mineral por viaje, **18 kt/h** con riqueza 1, alcance de 40 000 km al borde del astro y correa de 200 000 km.

Hay una **discrepancia que se documenta, no se corrige**: la velocidad de clase (500 km/s) es la de una nave de combate; la del dron minero real es 12 km/s (iónico ligero). La tabla de clase solo se usa para hostiles; el dron minero del jugador va por `DroneRules`. Pregunta 1.

## 3. Silueta (la que ya existe)

- **Cuerpo** de sección redondeada de 9,6 × 7,8 m y 34 m de largo; **tanque de mineral** dorado bajo el cuerpo; **corona portabrocas** de seis dientes con broca y dos brazos de láser de corte; **cuatro motores** en las esquinas de popa; **cuatro patas** con zapatas para posarse en un planeta; antena y dos paneles solares pequeños. Franja de aviso, focos de trabajo y baliza roja.
- **Contraste con la familia:** la familia humana es de **blanco, madera barnizada y celosía** con un anillo; el dron es **industrial amarillo y gris**, utilitario, sin anillo ni cúpula. **Es coherente**: es una herramienta, no una nave de pasaje. No se rehace.
- **Sin torreta:** el dron minero va **desarmado** (decidido el 2026-12-09); su hueco de arma en `kShipClasses` queda sin uso. Las torretas pequeñas propias solo las usa la corveta.

## 4. Variantes

- **Hoy hay un solo modelo** (34 m), usado para toda la clase.
- La regla de la familia (tres cascos distintos por clase) **no se aplica al dron minero**: es una pieza de producción, de la que hay decenas. **Decidido el 2026-12-09:** ligera y pesada son **la misma malla escalada** (27/34/45 m, ×0,79 y ×1,32), con la resistencia de su fila de `kShipClasses`.

## 5. Zonas del casco

La familia tiene 15 zonas; **el dron no las necesita** (`ZonePresent` permite zonas vacías). Propuesta de las que existen:

| Zona | En el dron |
|---|---|
| Puente | **Vacía** (sin puente) |
| Núcleo | El cuerpo; **roja: estalla** |
| Góndolas | Los cuatro motores de popa |
| Bodegas | **Una**: el tanque de mineral |
| Resto | Vacías |

Un dron con el núcleo destruido estalla y suelta su carga (botín, como el carguero). Sin zona roja de «apagado»: un dron con motores perdidos queda a la deriva.

## 6. Anclajes del modelo

Ya existen:

- `dron_1`, `dron_2` **en la bahía**: nodos vacíos donde se posa cada dron.
- Ejes del modelo: proa a +Y, arriba +Z en Blender (el motor: proa a +Z, −Y arriba).

Faltan para estar en línea con la familia:

- `…_escape` en las toberas, para el rastro del motor (el modelo tiene `dron_toberas` con el material `escape`, pero no el anclaje).

## 7. Interior

**Ninguno.** Sin salas, sin pasillo, sin cápsulas, sin anillo. Todo lo de §7 de `00-familia-humana.md` queda en blanco para el dron.

## 8. Puente

**Ninguno.** El panel de drones de `GameHud` es el puesto de mando.

## 9. Plan de modelado

No hay modelo nuevo; **ajustes menores**:

1. Añadir los anclajes `…_escape` al dron y reexportar `dron.gltf` desde `construir_drones.py`.
2. Escalar la misma malla para la ligera y la pesada (en el cargador, no un modelo nuevo).

**Pruebas:**
- El dron carga y se ve con `GameModels` (`LoadStationAndDrones`); la bahía acoge los dos drones en `dron_1`/`dron_2`.
- Captura del dron en vuelo, posado y minando.

## 10. Cambios en el código

- El dron minero no dispara (nada que hacer; solo que el dron del jugador no use el hueco de arma de su fila).
- `kShipClasses` y `DroneRules`: dejar claro en un comentario que la velocidad de clase no es la del dron minero (`Balance.h`).
- `MakeShipDeck`: sin interior para el dron (ya es así, pero hay que quitar el camarote de la tabla de salas que cita `diseno-mantenimiento-avatar.md`; ya anotado).
- Sin cambios en las bahías de drones: el modelo es compatible con todas las clases mineras (corveta, fragata, crucero, carguero, supercarguero).

## 11. Preguntas abiertas

1. ~~Velocidad.~~ **Decidido (2026-12-09): se deja y se documenta.** La velocidad de clase (500 km/s) vale solo para el dron hostil; el minero del jugador va por `DroneRules` (12 km/s). Se añade un comentario en `Balance.h`.
2. ~~Torreta propia.~~ **Decidido (2026-12-09): el dron minero va desarmado.** Sin `hp_torreta_1` ni torreta pequeña en el dron. El jugador debe **llevar escoltas o armas en los huecos libres de su propia nave** para protegerlo. El hueco de arma de la fila de la clase en `kShipClasses` solo cuenta para el dron hostil o de combate; el minero lo ignora.
3. ~~Variantes.~~ **Decidido (2026-12-09): ligera y pesada con la misma malla escalada** (27 y 45 m, ×0,79 y ×1,32).
4. ~~Dron de combate.~~ **Decidido (2026-12-09): modelo aparte**, un caza no tripulado propio para los hangares de escoltas de las capitales (`07-capital.md`, `08-capital-suprema.md`) y del supercarguero, con otra silueta. Documentado en [`09b-dron-combate.md`](09b-dron-combate.md): cifras, silueta y relación con la clase dron.
