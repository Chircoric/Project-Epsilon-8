# 01 · Corveta humana

Ficha de la segunda clase de la familia (ver `00-familia-humana.md` y `docs/plan-naves-humanas.md`). Todas las cifras son **propuestas iniciales para probar**; lo que ya existe en el código se cita con su archivo.

## 1. Papel en el juego

- **Escolta y patrulla rápida**, la clase más barata con tripulación e interior. Es el primer casco que se puede tener en flota además de la nave inicial.
- Quién la usa (según `multijugador.md`):
  - **Jugador:** flota propia; las corvetas tienen penalización de flota aparte (2 % cada una, máximo 30). Hasta 30 a la vez: **el modelo debe ser barato de dibujar**.
  - **Facción NPC:** la flotilla de nivel 1 son 3 corvetas (±25 % al azar); 2 corvetas por estación y día de invasión.
- No sirve para la minería pesada ni para el combate directo contra una fragata: casco 0,15 UF frente a 1,4 de la inicial.
- Tripulación en Internet: **2 personas**.

## 2. Cifras (`kShipClasses`, `Balance.h`)

| | Ligera | Normal | Pesada |
|---|---|---|---|
| Eslora | 250 m | 300 m | 400 m |
| Casco (UF) | 0,105 | 0,15 | 0,225 |
| Escudo (UF) | 0,105 | 0,15 | 0,25 |
| Velocidad | 450 km/s | 400 km/s | 340 km/s |
| Huecos de armas | 2 | 2 | 3 |
| Armas pesadas | no | no | no |
| Defensa puntual (huecos × 5) | 10 | 10 | 15 |

- Bodega: 3000 kt × casco relativo → ~450 kt en la normal (referencia de `multijugador.md`).
- La espinal (railgun espinal) **no** se monta en la corveta (`Armament`: «clase no admitida»); la 360 sí.
- La nave mide 300 m igual que `alien_corveta.gltf`: a distancia se verán del mismo tamaño y deben distinguirse por la silueta.

## 3. Silueta y referencias

**Idea:** la nave inicial a escala 1:5 **no** sirve: sería un juguete con anillos. La corveta conserva la gramática (cabeza → espina → núcleo con motores, anillo, tanques) pero **compacta y aerodinámica, de patrullera**: cabeza grande en proporción, espina corta, un solo tamaño de anillo.

Proporciones propuestas para la normal (300 m, proa hacia delante, origen a media eslora):

| Parte | Medida | Notas |
|---|---|---|
| Cabeza (platillo en gota) | 62 m de ancho, 20 m de grosor | Proporcionalmente un 40 % mayor que en la fragata, porque el puente no se reduce por debajo de lo habitable |
| Cúpula de mando | 18 m de diámetro | Ventanal frontal de 14 m × 4,5 m, curvo |
| Espina | 110 m | Con un cojinete central y una torre de sensores |
| Núcleo y popa | 70 m | Tres motores iónicos de rejilla en triángulo (zonas núcleo y góndolas), de 9 m |
| Anillos | Radio 66 m, dos anillos finos: el de babor de **10 m** de ancho (camarotes) y el de estribor de 8 m (invernadero) | Contrarrotatorios, para no dar par; vuelta cada 16 s (1 g). Dos pares de radios en V por anillo en lugar de seis |
| Bodegas | 2 tanques de 28 m | Opuestos (180°) para equilibrar; compuerta curva y grúa pequeñas |
| Radiadores | 2 paneles de 30 × 18 m a popa | Solares, igual que la inicial |
| Proa | Escudo cerámico y emisor | Cerámica blanca en el borde de ataque |

**Qué la distingue de la fragata a distancia:** un solo bulto compacto con los anillos asomando a los lados (el anillo es casi la mitad de la eslora), sin la espina larga ni las seis bodegas. **De la alienígena:** aristas rectas, anillos y torretas cuadradas.

Referencias visuales (solo inspiración, no entran en el repositorio): patrulleras y corbetas de la ciencia ficción televisiva clásica, y la cabeza de la propia nave inicial.

## 4. Variantes

**Tres cascos distintos** (decidido el 2026-12-09, `00-familia-humana.md` §3): `corveta_ligera.gltf`, `corveta.gltf` y `corveta_pesada.gltf`, hechos con un solo guion y una tabla de parámetros.

- **Ligera (250 m):** casco fino y aligerado, radios de anillo más delgados, paneles más pequeños, 2 anclajes. Más rápida y frágil: aspecto de exploradora.
- **Normal (300 m):** la descrita en el apartado 3, con 2 anclajes.
- **Pesada (400 m):** casco ancho con costillas de blindaje en la cabeza y los tanques, radiadores mayores, 3 anclajes (`hp_torreta_1` a `3`) y una silueta más maciza: aspecto de patrullera artillada.
- **Minera (300 m):** una **cuarta forma, propia** (decidido el 2026-12-09), sin ligera ni pesada, con las medidas y cifras de la fila «normal» (como las mineras alienígenas de `diseno-combate.md`): `corveta_minera.gltf`, **1 hangar** (`hp_hangar_1`, 2 drones, 20 kt/h) y **1 arma** (`hp_torreta_1`). Silueta de la normal, con un tanque sustituido por una bahía de drones de compuerta grande, grúa de recogida y luces ámbar. Interior y puente: los de la corveta.
- Las medidas de a pie (puente, pasillos) **no se escalan**: las tres variantes comparten el mismo interior.

## 5. Zonas del casco

Se definen las 15 zonas; **4 quedan vacías** (esto ya funciona: `ZonePresent` y `WoundAnomaly` en `Session.cpp` mandan el daño de una zona ausente a la de dentro).

| Zona | En la corveta |
|---|---|
| Proa | Escudo y emisor. Se suelta al llegar a 0 |
| Puente | Cabeza y cúpula. **Roja: apaga la nave** |
| Bodegas 1 y 2 | Los dos tanques. Se sueltan con su carga |
| Bodegas 3 a 6 | **Vacías** |
| Anillo de curvatura | Los dos rotores. Se sueltan juntos |
| Góndolas | Motores de babor y estribor (los dos de abajo del triángulo) |
| Radiadores | Paneles de babor y estribor |
| Espina | Eje y cojinete. **Roja: apaga la nave** |
| Núcleo | Módulo de popa y motor superior. **Roja: la hace estallar** |

Como el casco es una cuarta parte del de la inicial, conviene que las zonas pesen igual en proporción: una zona pequeña no debe caer de un solo disparo (`kZoneToughness` se aplica ya sobre el casco total). A comprobar jugando.

## 6. Anclajes del modelo

- `hp_torreta_1` y `hp_torreta_2`: en la cabeza, arriba y abajo, en la ligera y la normal. La pesada añade `hp_torreta_3`, en el núcleo.
- **Torretas pequeñas propias** (decidido el 2026-12-09): las de `torretas.gltf` miden 36 m de zócalo (la pesada, 58 m), enormes en una nave de 300 m. Se modela una **familia de torretas pequeñas** (`torretas_pequenas.gltf`) con los mismos tipos de arma que admite la corveta (coilgun, 360, bahías de misiles, nuclear y defensa puntual; sin espinal ni pesadas), con zócalo de unos **16 m** y la misma gramática cuadrada e industrial. Las bases `hp_torreta_N` de la corveta miden 10 m de radio. La usan el **dron y la corveta**; de la fragata en adelante vale `torretas.gltf`. **Hecho (2026-12-09):** `torretas_pequenas.gltf` (zócalo de 16 m, `assets/modelos/combate/construir_torretas_pequenas.py`) y `TurretModelFor`, que elige la pequeña para el dron y la corveta y la grande para el resto. Hoy solo se ve cuando el foco es una de esas clases: la nave del jugador sigue siendo la fragata.
- **Bahías de drones de serie:** no aplican; solo la nave inicial sale con ellas (`ShipLoadout::starter`). Con solo 2 huecos, una corveta con dos bahías se quedaría sin armas. Los hangares, solo en la variante minera (apartado 4).
- `atraque`: collarín octogonal en la panza de la cabeza, de 18 m, con compuerta y cuatro garras (el de la inicial mide 64 × 84 m). Normal hacia abajo.
- `…_escape`: las siete rejillas aceleradoras de cada motor, de 9 m.
- Luces: balizas dorsal y ventral, luz roja a babor y verde a estribor, focos de la espina, `bodega_N_luces`.
- Texturas: las mismas de la nave (`casco_blanco`, `anillo_blanco`, `casco_puente`, `ventanas`…), ya en `game/assets/modelos/texturas/`.

## 7. Interior

Hoy (`MakeShipDeck`, clase 1): puente → esclusa → tramo → ingeniería, con 3 salas: camarote, comedor y camarote. Altura del techo 3,7 m. **Cambio decidido el 2026-12-09:** los camarotes pasan al anillo (regla 6 del apartado 7 de `00-familia-humana.md`); en el casco queda el comedor.

Propuesta de recorrido (todo en metros, a pie):

| Zona | Dimensión | Notas |
|---|---|---|
| Puente | 14 m de ancho × 10 m de fondo, un solo nivel | Ver §8 |
| Esclusa | Triple, como la inicial | A estribor del primer tramo |
| 2 tramos de pasillo | 12 m cada uno | Con las salas a los lados |
| Comedor | Con barra | Única sala del casco con servicio |
| Ascensor al anillo | A popa del segundo tramo | Corto: el anillo es de 66 m |
| Camarotes ×2 (en el anillo) | Del pasillo de referencia | Uno por tripulante, en el anillo de babor |
| Ingeniería | Al final | Puertas de mantenimiento |
| Cápsulas | 2 plazas, a popa del segundo tramo | La más corta de la familia: el recorrido cabe en cualquier temporizador |

Decisiones de esta clase (propuestas):

1. **Sin enfermería ni almacén** (como hoy: la clase no los lleva).
2. **Anillo habitable, sin apartamento propio** (cambia respecto a la propuesta anterior): como se duerme en el anillo, la corveta lleva un recorrido corto del casco al anillo y **los dos camarotes en el anillo de babor** (uno por tripulante). El anillo de estribor lo ocupa el **invernadero de bambú y soporte vital**, en mantenimiento (puertas cerradas, sin interior por ahora). No hay apartamento de jugador en la corveta.
3. **Módulos nuevos del estilo humano:** el puente, el **camarote del anillo** (compacto, de la familia) y el recorrido corto al anillo. Se reutilizan el pasillo de referencia, el comedor, la esclusa, la ingeniería y la cápsula.
4. La gravedad a pie sigue como en la inicial (la cubierta va en el casco y se trata como 1 g). No se simula el giro del anillo dentro del casco.

## 8. Puente

- **14 m de ancho**, 10 m de fondo y 4,2 m de alto, **un solo nivel**: dos peldaños hexagonales que bajan hacia el ventanal en lugar de las cuatro gradas de la inicial.
- Estilo humano: parabrisas curvo tipo cabina de avión, techo artesonado hexagonal, franjas de aviso, barandilla de celosía, luz azul de las pantallas. Pantallas animadas en Ultra.
- Puestos (propuesta): silla del capitán (centro), pilotaje (babor) y armas (estribor). Con **2 personas** de tripulación, los tres puestos están ocupados por NPC cuando falta gente, y se relevan con E como en la inicial.
- **Sin sala de servidores en isla**: los armarios van en la pared de popa.
- Ventanal exterior (`puente_ventanal_*`) del mismo ancho que el puente, para que el cristal coincida por dentro y por fuera, como en la inicial.
- No hay tragaluz ni puentes secundarios.

## 9. Plan de modelado

Carpeta `assets/modelos/corveta/` con `LEEME.md`, igual que el resto. Orden:

1. `construir_corveta.py`: generador en Blender con las funciones de `nave_lib` (se edita el script, no el `.blend`). Piezas por el nombre de la zona, con los prefijos de la familia.
2. Cabeza, cúpula y ventanal; proa; espina y núcleo; motores; anillos y radios; tanques; radiadores; bases de torreta; bahía de atraque; luces y soportes.
3. Texturas: reutilizar las de la nave; generar solo lo que falte (ninguna prevista).
4. Exportación a `game/assets/modelos/corveta.gltf` (+ `.bin`).
5. Puente de 14 m: `assets/modelos/puente_corveta/` con el mismo flujo que `puente/` (guion, `.blend` editable, exportación del glTF y de las cajas de choque).
6. Variantes: la ligera y la pesada con el mismo guion y su tabla de parámetros; exportar los tres archivos. Después, la minera (`corveta_minera.gltf`).

**Presupuesto de triángulos:** a medir con `nave.gltf`; la corveta debe tener **la cuarta parte** o menos, porque puede haber hasta 30 en pantalla.

**Pruebas y capturas que lo dan por bueno:**
- El modelo carga, mide 300 m ±2 % (`kShipClasses`) y sus 11 zonas tienen piezas y las 4 vacías no.
- Hay exactamente 2 anclajes `hp_torreta_N` en la normal y 3 en la pesada.
- Capturas desde proa, popa, perfil y planta, y de cerca el puente por dentro y por fuera, con `--screenshot` (ver `docs/pruebas.md`).
- A pie: del puente a las cápsulas sin chocar y a velocidad ×0,80 dentro del temporizador.

## 10. Cambios en el código

Hallazgo importante: **hoy todas las naves humanas se dibujan con el mismo modelo** (`assets_.ship` en `GameLayer.cpp`, y una sola `ShipDesign`/`ZoneLayout` global). Una corveta de flota se ve igual que la fragata, a su escala. Para tener un modelo por clase hace falta:

- Un registro de modelos de nave humana por clase en `GameAssets` (`GameModels.h`), cargado con `LoadShipModel` junto a `nave.gltf`, con su `ShipDesign` (`BuildShipDesign`) y su `ZoneLayout` por modelo; `GameLayer` elige el de cada nave por su `ShipClassId` en lugar de `assets_.ship`.
- `partZones_` y `ZoneOfPart` por modelo, no globales (`GameLayer.cpp`, líneas citadas en el recorrido).
- Una familia de torretas pequeñas (`torretas_pequenas.gltf`, generada con `construir_combate.py`) y su selección por clase de nave en el montaje de módulos (`TurretModelName`/`GameModels`).
- El registro de modelos es **por clase y variante** (tres cascos por clase), no solo por clase.
- El puente es una constante de la fragata: `kBridgeRear`, `kBridgeHalfWidth` y `kBridgeVestibule` (`BridgeDeck.h`) y `AddBridgeSolids`. `MakeShipDeck` necesita un puente por clase.
- `docs/pruebas.md`: una orden para sacar naves de otra clase (`nave nueva` ya crea una; falta forzar la clase en la captura).
- Pruebas: el modelo y las zonas de la corveta, el recorrido a las cápsulas (clase 1) y el número de anclajes por variante.

Esto no es específico de la corveta: lo hace la primera nave que se modele, y las demás lo reutilizan.

## 11. Preguntas abiertas

1. ~~Un solo anillo o dos.~~ **Decidido (2026-12-09): dos anillos finos contrarrotatorios**; el de babor (camarotes) de **10 m** de ancho y el de estribor (invernadero) de 8 m.
2. ~~Anillo de 66 m a 3,7 vueltas por minuto.~~ **Decidido (2026-12-09): se mantiene la propuesta**: la corveta lleva anillo de 66 m, con una vuelta cada 16 s.
3. ~~Hangar de drones en la corveta.~~ **Decidido (2026-12-09): variante minera propia** (apartado 4).
4. ~~Torretas a escala 0,6.~~ **Decidido (2026-12-09): torretas pequeñas propias** (ver §6).
5. ~~Pesada con 3 huecos.~~ **Decidido (2026-12-09): la tercera base va en el núcleo** (`hp_torreta_3`).
6. ~~Cápsula de 2 plazas o dos de 1.~~ **Decidido (2026-12-09): se mantiene la propuesta**: una cápsula de 2 plazas a popa del segundo tramo.
7. ~~Nave inicial y la 7.ª ranura.~~ **Decidido (2026-12-09): se añade `hp_torreta_7` a `nave.gltf`** (pendiente de modelar; ver el anexo de `00-familia-humana.md`).
8. ~~Camarotes solo en el anillo.~~ **Decidido (2026-12-09): toda la familia.** Los dos camarotes de la corveta pasan al anillo de babor (apartado 7). **Decidido (2026-12-09): el anillo de babor sube a 10 m de ancho** para el camarote doble y un pasillo cómodo; el de estribor se queda en 8 m.
