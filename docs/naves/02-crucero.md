# 02 · Crucero humano

Ficha de la tercera clase de la familia (ver `00-familia-humana.md`, `01-corveta.md` y `docs/plan-naves-humanas.md`). Las cifras son **propuestas iniciales para probar**; lo que ya existe en el código se cita con su archivo.

## 1. Papel en el juego

- **Primer salto de escala tras la fragata:** la nave de línea de la facción y la primera que el jugador puede ver como «una nave grande» en flota.
- Quién la usa (según `multijugador.md` y `Balance.h`):
  - **Facción NPC:** la flotilla de nivel 3 son 4 cruceros (`kFleetClass`), con ±25 % al azar. Por tanto **se verán varios a la vez, a 2,8 km cada uno**.
  - **Jugador:** flota propia, con penalización de flota del 2 % por crucero y tope de 30 por clase (bajo el carguero).
  - **Minería:** habrá un **crucero minero humano** propio (decidido el 2026-12-09), con la misma tabla que el alienígena (`diseno-combate.md`): 12 drones, 6 hangares, 120 kt/h y 6 armas. Ver el apartado 4.
- Tripulación en Internet: **6 personas**.

## 2. Cifras (`kShipClasses`, `Balance.h`)

| | Ligera | Normal | Pesada |
|---|---|---|---|
| Eslora | 2,2 km | 2,8 km | 3,6 km |
| Casco (UF) | 3,0 | 4,3 | 6,5 |
| Escudo (UF) | 3,0 | 4,5 | 7,0 |
| Velocidad | 240 km/s | 210 km/s | 180 km/s |
| Huecos de armas | 10 | 12 | 16 |
| Armas pesadas | no | no | **sí** |
| Defensa puntual (huecos × 5) | 50 | 60 | 80 |

- Bodega: 3000 kt × casco relativo → ~12 900 kt en la normal.
- Admite la **railgun espinal** (una sola, fija al eje; `spinalClass`): la espina de la nave debe tener sitio para ella (ver §6).
- Una nave de 2,8 km frente a los 1,5 km de la inicial: cuatro veces el casco (4,3 frente a 1,4 UF).

## 3. Silueta y referencias

**Idea:** la gramática de la inicial (cabeza → espina → núcleo con motores, anillos, tanques) pero **más larga y más armada**: la espina se alarga, la cabeza se hace proporcionalmente menor y las bodegas, en lugar de rodear el núcleo, **se escalonan a lo largo de la espina en dos grupos de tres**. Esa es la marca que la distingue de la fragata a distancia.

Proporciones propuestas para la normal (2800 m, origen a media eslora):

| Parte | Medida | Notas |
|---|---|---|
| Cabeza (platillo en gota) | 300 m de ancho, 70 m de grosor | La fragata tiene 444 m sobre 1591: la del crucero pesa menos en proporción |
| Cúpula de mando | 70 m de diámetro | Ventanal de mando de **62 m** (el mismo ancho que el puente) |
| Espina | 1500 m, con tres collares y cojinetes | Lleva sensores, cápsulas y balizas; tiene el sitio de la espinal |
| Bodegas | 6 tanques de 110 m, en dos grupos de 3 (a 60°), uno a proa de los anillos y otro a popa | Compuerta curva y grúa en cada uno |
| Anillos | Radio **616 m**, dos contrarrotatorios, con 6 pares de radios en V cada uno y tres puentes de acceso a 120° | Vuelta cada 50 s; 1 g |
| Núcleo | 300 m, con un motor principal grande | |
| Góndolas | 2, con **dos motores cada una** (5 motores en total) | Más empuje en la silueta de popa |
| Radiadores | Paneles solares mayores, con dos alas a cada lado | Más área que la inicial |
| Blindaje lateral | Placas de casco en costillas a lo largo de la espina | Es lo que la hace parecer «de combate» |

**Qué la distingue:** de la fragata, la espina larga, las bodegas escalonadas y las placas laterales; del destructor (3,8 km, siguiente ficha), los anillos, que aquí son claramente protagonistas.

Referencias visuales (solo como inspiración): cruceros de la ciencia ficción televisiva y de los videojuegos de estrategia; la propia nave inicial.

## 4. Variantes

**Tres cascos distintos** (decidido el 2026-12-09): `crucero_ligera.gltf`, `crucero.gltf` y `crucero_pesada.gltf`, con un solo guion y una tabla de parámetros.

- **Ligera (2,2 km):** espina más corta y fina, placas laterales aligeradas, paneles más pequeños; 10 anclajes.
- **Normal (2,8 km):** la descrita en el apartado 3; 12 anclajes.
- **Pesada (3,6 km):** espina más gruesa, segunda capa de blindaje, torres pesadas (1,6 veces la ligera) y 16 anclajes; es la clase con más aspecto de «acorazado ligero».
- Los 10, 12 y 16 anclajes son los de cada modelo; no hay extras de variante.
- **Minera (2,8 km):** una **cuarta forma, propia** (decidido el 2026-12-09), con las medidas y cifras de la fila «normal» y sin ligera ni pesada, como las mineras alienígenas. `crucero_minera.gltf`. Lleva 12 anclajes: **6 `hp_hangar_N`** (bahías de drones, 2 drones cada una, 12 en total, 10 kt/h cada dron) y **6 `hp_torreta_N`** (armas ligeras, sin pesadas). Silueta: la del crucero normal, pero con las bodegas sustituidas por **seis bahías de drones** (compuertas grandes en los dos grupos de proa y popa), grúas de recogida y una cabina de control de drones junto a la cabeza. Se reconoce por las compuertas de bahía y por las luces ámbar de mineria. Interior y puente: los del crucero.

## 5. Zonas del casco

Las **15 zonas**, todas con pieza (es la primera clase que las usa todas):

| Zona | En el crucero |
|---|---|
| Proa | Escudo cerámico grande y emisor |
| Puente | Cabeza y cúpula. **Roja: apaga la nave** |
| Bodegas 1 a 3 | Grupo de proa |
| Bodegas 4 a 6 | Grupo de popa |
| Anillo de curvatura | Los dos rotores |
| Góndolas | Los dos motores de cada lado |
| Radiadores | Las alas de cada lado |
| Espina | Eje, cojinetes, torres y placas laterales. **Roja: apaga la nave** |
| Núcleo | Módulo de popa y motor principal. **Roja: la hace estallar** |

## 6. Anclajes del modelo

- **`hp_torreta_1` a `hp_torreta_16`**, colocados a mano. Cada modelo lleva solo los suyos: 10 (ligera), 12 (normal) o 16 (pesada).
- Reparto propuesto: 4 sobre la cabeza, 6 a lo largo de la espina (arriba y abajo) y 6 en el núcleo y las góndolas, para cubrir los cuatro cuadrantes.
- **La espinal:** una de las ranuras de la espina lleva un raíl fijo al eje, con sitio para los raíles de 72 m de `espinal_ligera` (116 m la pesada).
- **Torretas:** a escala 1,0 (la inicial ya usa los zócalos de 36 m). La pesada, los 58 m.
- **Extra `base`:** en la ligera y la normal, todas `base = "ligera"` (no montan pesadas). En la pesada, **6 de los 16 anclajes** (los de la espina y la cabeza) llevan `base = "pesada"`, con barbeta; el resto, `ligera`.
- `atraque`: collarín octogonal bajo la cabeza, de 90 × 120 m, normal hacia abajo.
- `…_escape`: las rejillas de los 5 motores.
- Luces: las mismas de la inicial, más focos a lo largo de la espina.
- Texturas: las de la nave.

## 7. Interior

Hoy (`MakeShipDeck`, clase 3): puente → esclusa → **4 tramos de 12 m** → ingeniería, techo de **4,7 m**. Las salas que salen hoy: 4 camarotes, comedor, enfermería y almacén.

**Decidido (2026-12-09): los camarotes son exclusivos del anillo.** En los tramos del casco no hay camarotes; en el crucero habrá **tres enfermerías**: una a cada lado del casco (babor y estribor) y una en el torso de la nave. **Confirmado (2026-12-09): dos (una a babor y otra a estribor) más una en el torso.**

Recorrido y servicios del casco (propuestas):

| Zona | Notas |
|---|---|
| Puente | Ver §8 |
| 4 tramos de pasillo | 48 m en total, con las 7 salas de abajo (la esclusa ocupa un lado del primero) |
| Enfermerías | **3**: babor, estribor y torso (tramo central) |
| Comedor | El de la fragata |
| Almacén | El de la fragata |
| Armería de emergencia | La hace antes la fragata (estilo humano; ver `interior-cabina-plan`); junto a la esclusa |
| Reposo temporal | Sala de descanso breve, sin cama de dormir (del plan de cabina); ocupa el hueco que dejan los camarotes |
| Cápsulas | **3 de 2 plazas**, a popa de los tramos |
| Zona recreativa con jardines | La hace antes la fragata; el crucero la hereda |

Donde se duerme: **el anillo**. Lleva el apartamento A del jugador y camarotes para el resto de la tripulación (módulo nuevo, de camarote colectivo, en la galería). Las camas del casco (`SpotKind::Bed` de `MakeShipDeck`) desaparecen, y no solo en esta clase: es regla de toda la familia.

**Problema conocido: el recorrido del casco al anillo no entra en el crucero.** `MakeShipDeck` solo lo crea si `up(4,4) ≤ kRouteFloor − 0,12` (`OnFoot.cpp:176`). Con techo de 4,2 m (fragata) cabe; con 4,7 m (crucero) la cuenta da 5,38 m frente a 4,88: la puerta quedaría cerrada. (El `LEEME.md` del pasillo dice «de destructor para arriba»: por la fórmula ya falla en el crucero. A confirmar con una prueba.) Propuesta: **rehacer el recorrido por clase**, con el suelo del piso de arriba a `techo + 0,12 m`, en lugar de reutilizar el de la fragata (`recorrido_residencial.py` ya es un guion: se parametriza la altura).

Más:

- **Apartamentos:** el crucero lleva la galería de anillo con las puertas de bolsillo (una del jugador, dos ajenas cerradas) y el **apartamento A tal cual** (decidido el 2026-12-09); el ventanal del apartamento muestra la nave, así que hay que adaptar el periodo del anillo (50 s) en `ApartmentView` (hoy una constante de ~36 s).
- **Esclusas y ascensores:** dos ascensores al anillo (en la fragata son cuatro llamadas).
- El resto del casco, de mantenimiento: puertas bloqueadas, sin interior por ahora.
- **Escape en cápsulas:** el recorrido del puente a la cápsula más lejana debe caber en el temporizador a velocidad ×0,80 y sin errores (apartado 9 de `diseno-mantenimiento-avatar.md`). Es 48 m de pasillo más la sala del puente: una prueba lo mide.

## 8. Puente

- **62 m de ancho** (la inicial: 54,2 m), unos 13 m de fondo, techo de 4,7 m y el mismo trazado: **anfiteatro hexagonal que baja de popa a proa**, con cinco gradas, foso de pilotaje, calle central y la sala de servidores en la isla.
- El estilo es el aprobado del puente de la inicial (`puente/LEEME.md`): parabrisas curvo, techo hexagonal artesonado, luz azul, remaches y celosía.
- Puestos: los de la inicial más **dos**, para los 6 tripulantes; los NPC releven con E.
- **Sin tragaluz** de la inicial: el crucero mira solo por el parabrisas (opción: un tragaluz pequeño).
- Reutiliza `puente.blend` como punto de partida: copiar, ensanchar y ajustar gradas y choques con `exportar_puente.py`.

## 9. Plan de modelado

Carpeta `assets/modelos/crucero/` con `LEEME.md` y guion de Blender (`construir_crucero.py`), igual que la corveta.

1. Cabeza y cúpula, a partir de las funciones de `nave_lib`.
2. Espina, collares y cojinetes; torres de sensores.
3. Los dos grupos de bodegas, con compuertas y grúas.
4. Anillos, radios en V y puentes de acceso (se rehacen con otro radio: 616 m).
5. Núcleo y los cinco motores; góndolas; radiadores.
6. Blindaje lateral y bases de torreta (16 en la pesada, 12 en la normal, 10 en la ligera).
7. Bahía de atraque y luces.
8. Variantes: ligera y pesada con el mismo guion; exportar los tres archivos. Después, la **minera** (`crucero_minera.gltf`): seis bahías de drones en lugar de las bodegas, 6 `hp_hangar_N` y 6 `hp_torreta_N`.
9. Puente de 62 m (a partir de `puente.blend`) y recorrido del casco al anillo.

**Presupuesto de triángulos:** no más de 1,3 veces `nave.gltf` (a medir), porque la flotilla de nivel 3 pone 4 cruceros a la vez.

**Pruebas y capturas que lo dan por bueno:**
- Eslora 2800 m ±2 %; 15 zonas con pieza; 12 anclajes en la normal, 10 en la ligera, 16 en la pesada y 12 (6 `hp_hangar` y 6 `hp_torreta`) en la minera.
- El recorrido a pie: puente → enfermería → cápsulas → ascensor al anillo, sin chocar y con el temporizador de escape a ×0,80.
- Capturas desde proa, popa, perfil y planta; el puente por dentro y por fuera; el anillo y el apartamento.

## 10. Cambios en el código

- Lo de la corveta: modelo, diseño y zonas por clase, torretas y puente por clase (`01-corveta.md`, apartado 10). El crucero es la primera clase que **necesita** todo esto y la segunda en llegar.
- `MakeShipDeck`: el recorrido del casco por clase (`OnFoot.cpp:176` y `Recorrido.h`); la nave del jugador sigue con el de la fragata.
- `ApartmentView`: el periodo del anillo y la luz del ventanal por clase.
- `GameModels`/`GameLayer`: el modelo, el diseño y las zonas se eligen por **clase y variante** (tres cascos por clase).
- Armería, reposo temporal y camarote colectivo del anillo: salas nuevas en `construir_interior.py` (estilo humano) y su entrada en `InteriorModulos`.
- `MakeShipDeck`: sin camarotes en los tramos de esta clase, tres enfermerías y las camas (`SpotKind::Bed`) en el anillo; hoy la clase 3 reparte camarotes en los tramos.
- La minera: hueco de tipo «hangar» y `hp_hangar_N` (`diseno-combate.md`, fase E), con 2 drones por bahía (`DroneRules::perBay`).
- `docs/pruebas.md`: una receta para sacar un crucero (`nave nueva` con clase) y fotografiarlo.
- Pruebas: zonas, anclajes por variante, recorrido y escape.

## 11. Preguntas abiertas

1. ~~Camarotes.~~ **Decidido (2026-12-09): los camarotes son exclusivos del anillo**; en el casco, tres enfermerías (babor, estribor y torso).
2. ~~Recorrido al anillo.~~ **Decidido (2026-12-09): se rehace por clase**, con el suelo del piso de arriba a `techo + 0,12 m` y `recorrido_residencial.py` parametrizado por altura.
3. ~~Bodegas.~~ **Decidido (2026-12-09): dos grupos de tres a lo largo de la espina.**
4. ~~Hangares y minería.~~ **Decidido (2026-12-09): crucero minero propio**, cuarta forma con 6 hangares (apartado 4).
5. ~~Armería y recreativa.~~ **Decidido (2026-12-09): las construye antes la fragata** (nave inicial); el crucero las hereda.
6. ~~Apartamentos.~~ **Decidido (2026-12-09): el apartamento A tal cual.**
7. ~~¿La regla «camarotes solo en el anillo» vale para toda la familia?~~ **Decidido (2026-12-09): sí, toda la familia** (regla 6 del apartado 7 de `00-familia-humana.md`). Hay que mover las camas de la nave inicial y de la corveta al anillo y revisar «dormir» y «comer» en `diseno-mantenimiento-avatar.md`.
8. ~~«Una enfermería por cada lado y una en el torso».~~ **Decidido (2026-12-09): tres** (babor, estribor y torso).
