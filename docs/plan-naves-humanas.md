# Plan: documentar las naves de diseño humano

Objetivo: dejar por escrito el diseño de cada clase de nave humana, una por una, antes de modelarla. Cada nave tendrá su propio documento `docs/naves/<clase>.md`, escrito en una sesión aparte (Opus), siguiendo la plantilla de abajo.

## Punto de partida (lo que ya existe)

- **Clases** (`Balance.h`, `kShipClasses`): dron, corveta, fragata, crucero, destructor, acorazado, carguero, supercarguero, capital, capital suprema; cada una en ligera, normal y pesada. Cifras y propuestas en `docs/diseno-combate.md` (apartado 3).
- **Hecha: la nave inicial** (fragata normal, `nave.gltf`, `assets/modelos/nave_epsilon/LEEME.md`), con puente, pasillo de referencia, apartamento y recorrido del casco. Es el **estilo humano** y la referencia de todo lo demás.
- **Hecho: el dron minero** (`dron.gltf`, 34 m) y las torretas cuadradas (`torretas.gltf`).
- **Sin modelo propio:** corveta, crucero, destructor, acorazado, carguero, supercarguero, capital y capital suprema humanos. Hoy sus interiores salen del mismo generador por tramos (`MakeShipDeck`, `construir_interior.py`) y solo cambian el número de tramos y la altura del techo.
- **Interior** (`MakeShipDeck`): dron solo camarote; corveta camarote y comedor; de fragata en adelante, enfermería, y almacén según el tamaño. Hasta 10 tramos de 12 m.
- **Recorrido del casco al anillo** (`Recorrido.h`): cabe en la fragata, **no de destructor para arriba**; ahí la puerta queda cerrada. Hay que decidir qué pasa.
- **Personas por nave** (`multijugador.md`): corveta 2, fragata 4, crucero 6, destructor 8, acorazado 12, carguero 20, supercarguero 30 o más.
- **Decidido (2026-12-09): la nave inicial es una fragata normal** (1,5 km). Aplicado en el código (`ShipRules`, casco 1,4 UF, 7 huecos); detalle en `naves/00-familia-humana.md`.

## Decisiones comunes (se toman una vez, antes de la primera nave)

Se cierran en un documento corto `docs/naves/00-familia-humana.md` para que no se repitan en cada nave:

1. **Lenguaje de silueta humana:** qué comparten todas (cúpula del puente tipo cabina, anillos giratorios, vigas, torretas cuadradas, estilo industrial rígido) y qué distingue a una clase de otra. Debe leerse distinta de la alienígena (formas continuas).
2. **Variantes ligera/normal/pesada:** si son el mismo casco escalado o piezas distintas (blindaje, torres extra, tanques). Propuesta: mismo casco base con módulos que se añaden.
3. **Anclajes de modelo:** nombres de `hp_torreta_N`, `hp_hangar_N`, zonas de casco (`HullZones`, máximo 6 de bodega), motores y luces, iguales en todas.
4. **Interior por clase:** qué salas lleva cada una y cuántas, y la regla del recorrido a cápsulas (a velocidad ×0,80 y sin errores, cabe en el temporizador; ver `docs/diseno-mantenimiento-avatar.md`).
5. **Anillos y residencia:** si cada clase lleva anillo giratorio, y en cuáles hay apartamentos (hoy solo la inicial) y zona residencial con acceso parcial.
6. **Qué cambia con la escala:** el puente de 54 m no puede repetirse en una corveta de 300 m ni crece en proporción en una capital de 120 km. Regla propuesta: el puente se escala por clase pero conserva el estilo; las clases mayores añaden puentes secundarios.

## Orden de trabajo (una nave por sesión)

De más cercana a la fragata a más lejana, para que cada una herede de la anterior:

| # | Clase | Eslora normal | Por qué en este orden |
|---|---|---|---|
| 0 | Familia humana (decisiones comunes) — **escrita**: [`naves/00-familia-humana.md`](naves/00-familia-humana.md), con 0 preguntas abiertas | — | Desbloquea todo lo demás |
| 1 | Corveta — **escrita**: [`naves/01-corveta.md`](naves/01-corveta.md), con 0 preguntas abiertas. **Casco modelado (2026-12-09, primera pasada):** `corveta_ligera/corveta/corveta_pesada.gltf` generados por `assets/modelos/corveta/construir_corveta.py` (ver su `LEEME.md`); **torretas pequeñas hechas** (`torretas_pequenas.gltf`, `TurretModelFor`); faltan puente interior, camarotes del anillo y la minera | 0,30 km | La más pequeña con interior; fija cómo se reduce el estilo |
| 1b | Fragata (la nave inicial) — **escrita**: [`naves/01b-fragata.md`](naves/01b-fragata.md), con 0 preguntas abiertas (aprobadas el 2026-12-17). La normal ya existe (`nave.gltf`); **ligera y pesada modeladas (2026-12-17, primera pasada):** `fragata_ligera/fragata_pesada.gltf` generados por `assets/modelos/fragata/construir_fragata.py`; faltan `hp_torreta_7` y el extra `base` en la normal, las persianas y la minera | 1,5 km | Es el patrón: se documenta lo que hay y lo que heredan las demás |
| 2 | Crucero — **escrita**: [`naves/02-crucero.md`](naves/02-crucero.md), con 0 preguntas abiertas | 2,8 km | Primer salto de escala; el siguiente peldaño tras la fragata |
| 3 | Destructor — **escrita**: [`naves/03-destructor.md`](naves/03-destructor.md), con 0 preguntas abiertas | 3,8 km | Aquí el recorrido del casco deja de caber: decidir la solución |
| 4 | Acorazado — **escrita**: [`naves/04-acorazado.md`](naves/04-acorazado.md), con 0 preguntas abiertas | 6,5 km | Primera clase de combate pesada; blindaje y torretas |
| 5 | Carguero — **escrita**: [`naves/05-carguero.md`](naves/05-carguero.md), con 0 preguntas abiertas | 8,0 km | Silueta propia (bodegas visibles, hangares de dron); enlaza con la economía |
| 6 | Supercarguero — **escrita**: [`naves/06-supercarguero.md`](naves/06-supercarguero.md), con 0 preguntas abiertas | 20 km | Generado por script; casi una estación |
| 7 | Capital — **escrita**: [`naves/07-capital.md`](naves/07-capital.md), con 0 preguntas abiertas | 40 km | Interior por distritos, no por tramos |
| 8 | Capital suprema — **escrita**: [`naves/08-capital-suprema.md`](naves/08-capital-suprema.md), con 0 preguntas abiertas | 120 km | La última; solo se documenta cuando las demás estén cerradas |
| 9 | Dron (revisión) — **escrita**: [`naves/09-dron.md`](naves/09-dron.md), con 0 preguntas abiertas; y su derivada [`naves/09b-dron-combate.md`](naves/09b-dron-combate.md) (caza no tripulado), con 0 preguntas abiertas | 0,034 km | Ya existe; solo se contrasta con el resto de la familia |

El orden se puede cambiar: lo único firme es que la 0 va primera.

## Pendiente en la nave inicial (fragata normal)

Decidido en las fichas, sin hacer todavía:

- **Hecho (2026-12-09): el extra `base` en el código.** `LoadGltfMarkers` lo lee de los extras del nodo (`"base": "ligera"`), `ModuleSlot::heavyBase` lo guarda y `MountAllowed` rechaza un arma pesada en una base ligera. Sin extra, la base es pesada: `nave.gltf` se comporta como hasta ahora.
- **Hecho (2026-12-09): registro mínimo de modelos por clase y variante.** `GameAssets::humanClassShips`, `HumanShipFile` (`corveta_ligera.gltf`, `corveta.gltf`, `corveta_pesada.gltf`…), `LoadHumanShipModels` y `HumanShipModel` (cae a la nave inicial si no hay archivo). Hoy solo lo usa el dibujo de las **otras naves de la flota**; la nave del foco, sus zonas (`partZones_`), el diseño de módulos y el interior siguen siendo los de la nave inicial hasta que haya modelos reales.
- `hp_torreta_7` en `nave.gltf` (7 huecos de arma) y el extra `base = "ligera"` en sus anclajes (hay que exportar desde Blender con los extras activados).
- **Armería de emergencia y zona recreativa con jardines**, que construye antes que nadie la fragata; las demás clases las heredan.
- **Camarotes y camas al anillo** (regla de la familia): `MakeShipDeck` deja de generarlos en el casco.
- **Persianas de acero** en el ventanal de mando.
- Código: registro de modelos por clase y variante, lectura de `base` en los anclajes, recorrido y puente por clase, flotilla NPC de nivel 5 (`kFleetClass`).

## Plantilla de cada documento `docs/naves/<clase>.md`

1. **Papel en el juego:** para qué sirve, quién la usa (jugador, NPC, facción), cuándo se consigue.
2. **Cifras:** copia de la fila de `kShipClasses` (ligera/normal/pesada), tripulación, huecos de armas, hangares, bodega, motores permitidos.
3. **Silueta y referencias:** descripción del casco por partes, qué la distingue de la clase anterior y de la siguiente, y las referencias visuales (solo como inspiración, nunca en el repositorio).
4. **Variantes:** qué cambia en ligera y pesada.
5. **Zonas del casco:** zonas vulnerables y prescindibles, qué se desprende al dañarse.
6. **Anclajes del modelo:** torretas, hangares, motores, luces, bahía de atraque, ventanal.
7. **Interior:** salas, recorrido del puente a las cápsulas, ascensores, esclusas, zonas bloqueadas por mantenimiento; qué se reutiliza del pasillo de referencia y qué módulos nuevos hacen falta.
8. **Puente:** tamaño, estilo, puestos y NPC; relación con el puente grande de la inicial.
9. **Plan de modelado:** archivos y scripts (`assets/modelos/<clase>/`), orden de construcción, pruebas y capturas que lo dan por bueno.
10. **Cambios en el código:** entradas de `GameModels`, `MakeShipDeck`, `HullZones`, pruebas y `docs/pruebas.md`.
11. **Preguntas abiertas** y **licencias** (todo propio, CC BY-SA 4.0).

## Cómo se ejecuta cada sesión

- Una sesión por nave, en Opus, con este plan y el documento de la familia como contexto.
- Cada sesión produce solo el documento (no modelo), salvo que se pida lo contrario, y propone cifras iniciales para probar, no cifras cerradas (el balance es empírico).
- Al cerrar una nave se actualiza la tabla de arriba y se anotan los hallazgos que afecten a las siguientes.
