# 03 · Destructor humano

Ficha de la cuarta clase de la familia (ver `00-familia-humana.md`, `01-corveta.md`, `02-crucero.md` y `docs/plan-naves-humanas.md`). Las cifras son **propuestas iniciales para probar**; lo que ya existe en el código se cita con su archivo. Hereda las decisiones ya tomadas: tres cascos por clase, camarotes solo en el anillo, recorrido al anillo por clase, bodegas fuera del círculo de la inicial.

## 1. Papel en el juego

- **Nave de combate de la facción:** es el techo de la flotilla NPC. La flotilla de nivel 4 son **4 destructores** (`kFleetClass`), con ±25 % al azar: se verán varios a la vez, de 3,8 km cada uno.
- **Jugador:** flota propia, con penalización de flota del 4 % (clases de acorazado a fragata) y tope de 30 por clase (bajo el carguero). Es la primera clase que un jugador querrá como nave principal de combate.
- **Sin forma minera:** la tabla de mineras (`diseno-combate.md`) llega de la corveta al supercarguero **sin destructor**; no tiene variante minera, y sus huecos de arma no son hangares. (Se confirma en la pregunta 5.)
- Tripulación en Internet: **8 personas**.

## 2. Cifras (`kShipClasses`, `Balance.h`)

| | Ligera | Normal | Pesada |
|---|---|---|---|
| Eslora | 3,0 km | 3,8 km | **4,6 km** |
| Casco (UF) | 5,0 | 7,0 | 10,5 |
| Escudo (UF) | 5,0 | 7,5 | 11,0 |
| Velocidad | 230 km/s | 200 km/s | 170 km/s |
| Huecos de armas | 14 | 18 | 24 |
| Armas pesadas | no | no | **sí** |
| Defensa puntual (huecos × 5) | 70 | 90 | 120 |

- Bodega: 3000 kt × casco relativo → ~21 000 kt en la normal.
- Admite la **railgun espinal** (una sola; `spinalClass`). Es la primera clase donde la espinal es la **seña de identidad** del casco (ver §3 y §6).
- **Tabla ajustada (2026-12-09):** la pesada medía 5,0 km, igual que el acorazado ligero; ahora mide **4,6 km** (`kShipClasses`, `Balance.h`) para que no coincidan. La silueta aun así tiene que diferenciarlas (ver §3).

## 3. Silueta y referencias

**Idea:** un **buque de batería**. Lo que distingue al destructor del crucero es que el casco se organiza como un arma: la proa es una **cubierta de torretas en filas** y la espinal corre a lo largo del eje. Más largo y más estrecho que el crucero, con la cabeza proporcionalmente aún menor.

Proporciones propuestas para la normal (3800 m, origen a media eslora):

| Parte | Medida | Notas |
|---|---|---|
| Cabeza (platillo en gota) | 360 m de ancho, 85 m de grosor | Pequeña respecto a 3800 m (el crucero: 300 sobre 2800) |
| Cúpula de mando | 80 m de diámetro | Ventanal de mando de **70 m**, el mismo ancho que el puente |
| Espina | 2400 m, con cuatro collares y cojinetes | La mitad de proa es la **cubierta de batería**: torretas en tres filas (arriba, abajo y a los lados) |
| Raíl espinal | Un raíl de 250 m sobre el eje, de la cabeza a la cubierta de batería | La seña del casco; la única arma que apunta con la nave |
| Bodegas | 6 tanques de 130 m, **pegados al eje**: tres por banda (babor y estribor), en fila, en el tercio de popa | Distinto del crucero (dos grupos de tres alrededor de la espina) y de la fragata (anillo de seis) |
| Anillos | Radio **836 m**, dos contrarrotatorios, 6 pares de radios en V cada uno y tres puentes de acceso a 120° | Vuelta cada 58 s; 1 g. A popa de las bodegas |
| Núcleo | 420 m, con un motor central grande | |
| Góndolas | 2, con **tres motores cada una** + el motor central del núcleo: **7 motores** (hexágono con centro) | Marca de popa del destructor |
| Radiadores | Dos alas plegables por banda, de gran superficie | |
| Blindaje lateral | Placas finas en costillas a lo largo de la espina | Menos que el acorazado |

**Qué la distingue:** del crucero, la batería en filas, el raíl espinal y las bodegas pegadas al eje; del acorazado (siguiente ficha), la cabeza pequeña, el casco esbelto y el blindaje fino. A distancia: «una aguja con una fila de torretas y un anillo grande a popa».

Referencias visuales (solo inspiración): destructores de la ciencia ficción televisiva y de la estrategia espacial; la propia nave inicial.

## 4. Variantes

**Tres cascos distintos**: `destructor_ligera.gltf`, `destructor.gltf` y `destructor_pesada.gltf`, hechos con un solo guion y una tabla de parámetros.

- **Ligera (3,0 km):** casco más fino, una fila de torretas menos, placas laterales aligeradas, paneles pequeños; 14 anclajes.
- **Normal (3,8 km):** la descrita en el apartado 3; 18 anclajes.
- **Pesada (4,6 km):** casco grueso, segunda capa de blindaje, torres pesadas (1,6 veces la ligera), batería de **cuatro filas**, bodegas con blindaje y cabeza con visera; 24 anclajes. Por tamaño queda cerca del acorazado ligero (5,0 km): la **cabeza pequeña y la espina esbelta** la mantienen distinta.
- **Sin minera.**

## 5. Zonas del casco

Las **15 zonas**, todas con pieza:

| Zona | En el destructor |
|---|---|
| Proa | Escudo cerámico alargado y emisor |
| Puente | Cabeza y cúpula. **Roja: apaga la nave** |
| Bodegas 1 a 3 | Banda de babor |
| Bodegas 4 a 6 | Banda de estribor |
| Anillo de curvatura | Los dos rotores |
| Góndolas | Los tres motores de cada lado |
| Radiadores | Las alas de cada banda |
| Espina | Eje, cojinetes, cubierta de batería, raíl espinal y placas laterales. **Roja: apaga la nave** |
| Núcleo | Módulo de popa y motor central. **Roja: la hace estallar** |

Observación: casi toda la batería cuelga de la **espina**, una zona roja. Una zona de espina muy dañada deja la nave sin mando y sin las torretas de esa fila; es una debilidad buscada.

## 6. Anclajes del modelo

- **`hp_torreta_1` a `hp_torreta_N`**, con N = 14 (ligera), 18 (normal) o 24 (pesada). Cada modelo lleva solo los suyos. Se colocan **con una función que reparte filas** y se retocan a mano.
- Reparto propuesto para la normal (18): 4 sobre la cabeza, 12 en la batería (tres filas de cuatro: arriba, abajo y a un costado alternando) y 2 en el núcleo.
- **La espinal:** una de las ranuras del eje lleva el raíl fijo de 250 m, con sitio para los raíles de `espinal_ligera` (72 m) o `espinal_pesada` (116 m); el de la nave es mayor que el del modelo, así que la espinal se dibuja más corta que el raíl.
- **Torretas:** `torretas.gltf` a escala 1,0; las pesadas (solo en la pesada), 1,6 veces.
- **Extra `base`:** en la ligera y la normal, todas `base = "ligera"`. En la pesada, **8 de los 24 anclajes** (las filas de la batería) llevan `base = "pesada"`, con barbeta.
- `atraque`: collarín octogonal bajo la cabeza, de 100 × 130 m, normal hacia abajo.
- `…_escape`: las rejillas de los 7 motores.
- Luces, texturas y balizas: las de la nave, más focos a lo largo de la batería.

## 7. Interior

Hoy (`MakeShipDeck`, clase 4): puente → esclusa → **5 tramos de 12 m** → ingeniería, techo de **5,2 m**, con 9 salas (5 camarotes, 2 comedores, enfermería, almacén). **Con la regla de camarotes solo en el anillo**, las salas del casco quedan así (propuesta):

| Zona | Notas |
|---|---|
| Puente | Ver §8 |
| 5 tramos de pasillo | 60 m, 9 salas |
| Enfermerías | **3**, como en el crucero: babor, estribor y torso |
| Comedores | **2**, en tramos distintos |
| Almacén | 1 |
| Armería de emergencia | 1, junto a la esclusa (la hace antes la fragata) |
| Reposo temporal | 1 (sala de descanso sin cama) |
| Zona recreativa con jardines | 1; la hace antes la fragata, y el destructor la hereda |
| Cápsulas | **4 de 2 plazas**, a popa de los tramos |

El anillo (R 836 m): el **apartamento A** del jugador y **7 camarotes** para el resto de la tripulación (módulo del camarote colectivo, creado en el crucero). Dos ascensores al anillo.

**Recorrido del casco al anillo:** se rehace por clase (decidido el 2026-12-09). Con techo de 5,2 m, el piso de arriba va a `up(4,4) + 0,12` = **6,2 m**, no a los 5 m de la fragata; `recorrido_residencial.py` se parametriza por altura. Es la clase que más estira el recorrido: las escaleras son más largas.

**Escape en cápsulas:** el trayecto del puente a la cápsula más lejana (60 m de pasillo más el puente) debe caber en el temporizador a velocidad ×0,80 y sin errores. Una prueba lo mide.

El resto del casco, de mantenimiento: puertas bloqueadas, sin interior por ahora.

## 8. Puente

- **70 m de ancho**, 15 m de fondo, techo de 5,2 m; **anfiteatro hexagonal que baja de popa a proa**, con cinco gradas, foso de pilotaje, calle central y la sala de servidores en la isla.
- **Varios niveles, según la variante** (decidido el 2026-12-09: «puede haber más niveles según sea ligero, medio o pesado»). Propuesta: la **ligera, 2 niveles** (pilotaje abajo y un mirador arriba, sobre la sala de servidores, con una mesa holográfica de situación); la **normal, 3** (añade una galería de oficiales); la **pesada, 4** (añade un nivel de mando de combate). Es la primera clase donde el **puente cambia con la variante** (el resto del interior sigue común).
- **Persianas de acero** en el ventanal de mando, como en todas las clases con ventanal de mando (ver `00-familia-humana.md`).
- Estilo aprobado del puente de la inicial: parabrisas curvo, techo hexagonal artesonado, luz azul, remaches y celosía.
- Puestos: los de la inicial más **cuatro**, para los 8 tripulantes, con un NPC por puesto que se releva con E.
- **Tragaluz** de 50 × 25 m sobre el foso (más pequeño que el de la inicial).
- Parte de `puente.blend`: copiar, ensanchar y añadir el mirador; exportar choques con `exportar_puente.py`.

## 9. Plan de modelado

Carpeta `assets/modelos/destructor/` con `LEEME.md` y guion `construir_destructor.py`.

1. Cabeza y cúpula (funciones de `nave_lib`).
2. Espina, collares y cojinetes; cubierta de batería con su función de reparto de filas; raíl espinal.
3. Bodegas pegadas al eje (tres por banda), con compuertas y grúas.
4. Anillos, radios en V y puentes de acceso (radio 836 m).
5. Núcleo y los siete motores; góndolas; radiadores.
6. Blindaje lateral y bases de torreta (24 en la pesada, 18 en la normal, 14 en la ligera).
7. Bahía de atraque y luces.
8. Variantes: ligera y pesada con el mismo guion; exportar los tres archivos.
9. Puente de 70 m con mirador (a partir de `puente.blend`) y recorrido del casco al anillo a 6,2 m.

**Presupuesto de triángulos:** no más de 1,5 veces `nave.gltf` (a medir); la flotilla de nivel 4 pone 4 destructores a la vez.

**Pruebas y capturas que lo dan por bueno:**
- Eslora 3800 m ±2 %; 15 zonas con pieza; 18 anclajes en la normal, 14 en la ligera y 24 en la pesada.
- El recorrido a pie: puente → enfermería → cápsulas → ascensor al anillo, sin chocar y con el temporizador de escape a ×0,80.
- Capturas desde proa, popa, perfil y planta; el puente por dentro y por fuera con el mirador; el anillo y el apartamento; la batería en filas.

## 10. Cambios en el código

- Los de la corveta y el crucero (registro de modelos por **clase y variante**, puente y recorrido por clase, torretas pequeñas solo para el dron y la corveta; sin cambios de torreta para el destructor).
- `MakeShipDeck`: sin camarotes ni camas en el casco, tres enfermerías y las salas nuevas; `up(4,4)` ya no es una constante de la fragata.
- `GameModels`/`GameLayer`: el raíl espinal como pieza que se dibuja en la ranura del eje.
- `ApartmentView`: periodo del anillo (58 s) y luz del ventanal por clase.
- Puente de dos niveles: `BridgeDeck`/`construir_puente.py` con el mirador y sus cajas de choque.
- `docs/pruebas.md`: una receta para sacar un destructor y fotografiarlo.
- Pruebas: zonas, anclajes por variante, recorrido y escape.

## 11. Preguntas abiertas

1. ~~La espinal.~~ **Decidido (2026-12-09): raíl visible** sobre el eje, de la cabeza a la batería (apartados 3 y 6).
2. ~~Siete motores.~~ **Decidido (2026-12-09): 7** (hexágono con centro).
3. ~~Puente de dos niveles.~~ **Decidido (2026-12-09): varios niveles según la variante** (apartado 8): 2, 3 y 4.
4. ~~Pesada de 5,0 km frente al acorazado ligero.~~ **Decidido (2026-12-09): se ajusta la tabla**; la pesada pasa a 4,6 km (`Balance.h`).
5. ~~¿Habrá destructor minero?~~ **Decidido (2026-12-09): no.**
6. ~~Armería y recreativa.~~ **Decidido (2026-12-09): las construye antes la fragata.**
