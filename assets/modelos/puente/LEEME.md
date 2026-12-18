# Puente grande de la nave (estilo humano)

## Cómo se edita: a mano en `puente.blend`

`puente.blend` es la fuente que se edita, a mano, en Blender. Está ordenado en colecciones:

| Colección | Qué es | Al exportar |
|---|---|---|
| `puente` | Todas las mallas que se ven, con sus biseles como modificadores vivos | `game/assets/modelos/puente.gltf` |
| `choques` | Una malla en alambre (`choques`): **cada trozo suelto es una caja de choque**, su caja alineada. Se mueven, escalan, duplican o borran como cualquier malla | `game/src/PuenteChoques.cpp` |
| `sitios` | Vacíos `asiento_NNN` (cada silla de puesto: posición del pie y flecha hacia donde mira quien se sienta; propiedad `tipo` 0 puesto, 1 artillero) y `sitio_silla`, `sitio_aparecer`, `sitio_pilotaje`, `sitio_armas` | `PuenteChoques.cpp` |
| `cortes` | Los objetos de las booleanas (la sala de la isla y su puerta) | No se exporta |

**Para exportar** después de editar, se ejecuta `exportar_puente.py` desde la pestaña Scripting de Blender, o con `blender --background puente.blend --python exportar_puente.py`. Escribe el glTF, copia las texturas a `texturas_puente/` y escribe `PuenteChoques.cpp`. Después hay que compilar el juego.

`construir_puente.py` es el generador original y reconstruye todo desde cero:

    blender --background --python construir_puente.py -- ..\..\..\gamessets\modelos\puente.gltf puente.blend [carpeta_de_vistas]

**Volver a ejecutarlo borra lo editado a mano.** Sirve para empezar de nuevo o para cambios de trazado grandes: las gradas salen de una función (`tier_h`), igual que sus cajas de choque.

Las texturas las genera `texturas_puente.py` (numpy dentro de Blender) en `texturas/`:

- el atlas de pantallas, con 32 interfaces y 8 fotogramas que el juego cicla en Ultra;
- el teclado;
- el suelo, la rejilla, el techo hexagonal y la pared.

## Lo que queda en código

Las paredes, el suelo, el ventanal y la esclusa siguen en `game/src/BridgeDeck.cpp`, con las mismas cifras de arriba del guion: `HALF` = 27,1 m, `TOP`, `REAR` y la curva del cristal. Sin el glTF, el juego dibuja los muebles como sus propias cajas de choque.

## Trazado

- **Anchura:** 54,2 m. El cristal llega a los montantes de x = ±27,1 de la nave, así que se ve hacia los lados por el cristal curvo. No hay ventanales en los costados: detrás de ellos está el casco.
- **Anfiteatro hexagonal que baja de popa a proa:**
  - Desde la zona de popa (puerta y esclusa, a ras de suelo) se suben siete peldaños hasta la grada más alta.
  - Cuatro gradas de 0,7 a 2,8 m bajan en hexágonos concéntricos hasta el foso del pilotaje.
  - La función `tier_h(x, y)` da la altura en cada punto, y de ella salen a la vez la malla y las cajas de choque, en tiras de 0,25 m.
- **Calle central:** a ras de suelo, desde el foso hasta la **sala de mantenimiento y servidores**, dentro de la torre de la isla. Tiene puerta, armarios con pilotos, tuberías, rejilla y una escala hasta la trampilla que queda bajo la silla.
- **Camino marcado** (`CAMINO`) desde la escalera de popa hasta esa sala, por los dos lados de la isla: rejilla con filos amarillos. Entra en la calle por un peldaño a cada lado de la puerta, y sobre él no hay puestos.
- **Puestos:** consolas como portátiles gruesos. Tienen dos tapas con pantalla y teclado, pads táctiles a los lados y rejillas abajo. Por detrás, sus cables bajan a un conducto por fila, que acaba en una brida de la torre (la sala de servidores) o en una caja de registro.
- **Pilotaje:** pantallas de **cristal holográfico** (piezas `holo_*`), que el juego dibuja sumando su luz, de modo que el ventanal se ve a través.
- **Silla del capitán:** más grande, con un marco de acero en arco detrás que lleva amortiguadores, carretes del arnés y un proyector apuntado a cada holograma.

## Sillas de puesto

Las sillas de puesto no van en el interior fijo. Son la plantilla `silla_puesto_*` en el origen, que mira a −Y, y tiene tres partes:

- el pie fijo de columna, sin ruedas;
- el asiento giratorio;
- el arnés de cinco puntos.

El juego las pone en cada `BridgeSeat` (`GameLayerPuente.cpp`):

- **Vacía:** mira hacia fuera.
- **Al sentarse alguien:** gira hacia el pupitre, se mete 0,35 m bajo él y aparece el arnés.

En cada puesto hay un tripulante sentado. Un jugador lo releva con E junto a la silla (`GameSession::NearStation`); al levantarse, el tripulante vuelve a los 20 s.

## Ejes y materiales

**Ejes:** X = x de la cubierta (estribor +X), Y = z de la cubierta (proa hacia −Y) y Z arriba, con el suelo del puente en 0.

**Materiales:** el juego da textura según el nombre (`SurfaceOf`). Los que traen imagen conservan su UV del glTF; los demás llevan la de su superficie, proyectada en metros. Las piezas `lampara…` dan luz.

## La sala en T de popa

Tras la puerta de popa del puente hay una sala de dos pisos, de 24 × 8 m (`vestibulo()`). El pasillo de la nave empieza 14,4 m detrás de la pared de popa: `kBridgeVestibule` en `BridgeDeck.h`, y `VEST_LEN` en el guion. De la sala salen:

- por popa, el pasillo de la nave;
- una escalera de 14 peldaños con puerta de autorización y lector, hasta el piso de arriba;
- a cada lado, un túnel con ventanales hacia popa, puertas estancas en cada tramo y una esclusa con la compuerta de fuera cerrada.

Arriba hay dos puestos ante dos ventanas que dan al puente.

## Por fuera

`assets/modelos/nave_epsilon/ventanal_mando.py` hace que el tramo del ventanal de la nave entre x = ±27,1 enseñe este puente:

- una sola sala alta en lugar de cuatro cubiertas;
- el marco igual que el de dentro: montantes en ±6,4 y ±17,4, esquinas en ±27,1 y travesaños a 3,4 y 7,4 m;
- el tragaluz, que lo hace `ventanal_techo.py`.

**Licencia:** el modelo y las texturas son obra original, bajo CC BY-SA 4.0 (`game/assets/modelos/LICENCIA.txt` y `texturas_puente/LICENCIA.txt`). Los scripts son AGPL-3.0.

## Puerta del recorrido residencial (2026-12-03)

`puerta_recorrido.py` abre en `puente.blend` un vano de 2,2 × 2,8 m en la pared de popa del piso de arriba de la sala en T (x = 0, suelo a 5 m). Por ahí sale el recorrido a los elevadores del anillo (`assets/modelos/pasillo/recorrido_residencial.py`). El guion corta la malla de las paredes y parte en cuatro la caja de choque de esa pared; si se vuelve a ejecutar, no hace nada. Después hay que ejecutar `exportar_puente.py`. `construir_puente.py` no lo trae: si se rehace el puente desde cero, hay que volver a pasar `puerta_recorrido.py`.
