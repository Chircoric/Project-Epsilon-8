# 04 · Acorazado humano

Ficha de la quinta clase de la familia (ver `00-familia-humana.md`, `01-corveta.md`, `02-crucero.md`, `03-destructor.md` y `docs/plan-naves-humanas.md`). Las cifras son **propuestas iniciales para probar**; lo que ya existe en el código se cita con su archivo. Hereda lo decidido: tres cascos por clase, camarotes solo en el anillo, recorrido al anillo por clase, torretas de `torretas.gltf` de la fragata en adelante.

## 1. Papel en el juego

- **La nave de línea pesada:** la primera clase que no es una escolta ni un buque de batería, sino una **fortaleza blindada** que aguanta. Es la nave de combate más grande que un jugador puede llevar de forma realista como principal.
- **Jugador:** flota propia, con penalización de flota del 4 % por acorazado (`multijugador.md`, regla 19) y tope de 30 por clase (bajo el carguero).
- **Facción NPC:** **flotilla de nivel 5** (decidido el 2026-12-09): un quinto nivel con acorazados. `kFleetClass` solo llega hoy al destructor (4 entradas): hay que ampliarlo a 5, y `multijugador.md` (tablas de flotilla de la facción) con el nivel 5. Propuesta de cantidad: **2 acorazados ±25 %**; también pueden aparecer como jefes y escoltas de estación.
- **Sin forma minera:** la tabla de mineras no incluye al acorazado.
- Tripulación en Internet: **12 personas**.

## 2. Cifras (`kShipClasses`, `Balance.h`)

| | Ligera | Normal | Pesada |
|---|---|---|---|
| Eslora | 5,0 km | 6,5 km | 8,5 km |
| Casco (UF) | 14 | 20 | 30 |
| Escudo (UF) | 15 | 22 | 34 |
| Velocidad | 180 km/s | 150 km/s | 120 km/s |
| Huecos de armas | 25 | 32 | 42 |
| Armas pesadas | no | **sí** | **sí** |
| Defensa puntual (huecos × 5) | 125 | 160 | 210 |

- Bodega: 3000 kt × casco relativo → 60 000 kt en la normal.
- Admite la **railgun espinal** (una sola; `spinalClass`).
- **Novedad:** la normal ya admite armas pesadas (el crucero y el destructor solo en la pesada). Por eso las bases de torreta del acorazado deben poder alojar torretas de 58 m (ver §6).
- Es la clase más lenta de las de combate: 150 km/s frente a los 200 del destructor.

## 3. Silueta y referencias

**Idea:** una **fortaleza**. Lo que la separa del destructor (esbelto, en batería) es la **masa**: la cabeza se hunde en una **ciudadela blindada**, la espina es gruesa y la nave entera va cubierta de una **capa de blindaje en tejas** que oculta casi todo. Las bodegas no se ven como tanques: van **bajo blindaje**, en una cuna ventral.

Proporciones propuestas para la normal (6500 m, origen a media eslora):

| Parte | Medida | Notas |
|---|---|---|
| Ciudadela (proa) | 1000 m de largo, 460 m de ancho, 170 m de alto | Bloque blindado achaflanado, de placas en tejas; la cabeza queda **hundida** en la parte superior |
| Cúpula de mando | 100 m de diámetro, enrasada con la ciudadela | Ventanal de mando de **80 m** con **persianas de acero** (ver §8) |
| Espina | 3800 m de largo y 220 m de diámetro, con cinco collares | Con capa de blindaje de 12 m en tejas |
| Bodegas | 6 tanques de 170 m, en una **cuna ventral** blindada: dos filas de tres bajo la espina | Se ven solo las compuertas; el resto, bajo placas |
| Anillos | Radio **1430 m**, dos contrarrotatorios, con 8 pares de radios en V y tres puentes de acceso a 120° | Vuelta cada 76 s; 1 g. Los radios llevan blindaje |
| Núcleo | 500 m, con **un motor central** | |
| Góndolas | 2, con **cuatro motores cada una** (2 × 2) + el central: **9 motores** | Popa cuadrada de «matriz» |
| Radiadores | Tres alas plegables por banda, con blindaje solar | |
| Boca espinal | Integrada en la proa de la ciudadela, **sin raíl visible** | Distinto del destructor, que la lleva a la vista |

**Qué la distingue:** del destructor, la masa, la ciudadela con la cabeza hundida y el blindaje en tejas; de la pesada del destructor (4,6 km, cerca del acorazado ligero de 5,0 km), el volumen: el acorazado ligero es el doble de ancho. A distancia: «un bloque con un anillo enorme a popa».

Referencias visuales (solo inspiración, no entran en el repositorio): acorazados de la ciencia ficción televisiva y la estrategia espacial; la ciudadela del helicarrier del plan del puente.

## 4. Variantes

**Tres cascos distintos**: `acorazado_ligera.gltf`, `acorazado.gltf` y `acorazado_pesada.gltf`, con un solo guion y una tabla de parámetros.

- **Ligera (5,0 km):** ciudadela corta, blindaje en una capa, sin armas pesadas; 25 anclajes. Parece una «cañonera acorazada».
- **Normal (6,5 km):** la del apartado 3; 32 anclajes, con barbetas para armas pesadas.
- **Pesada (8,5 km):** ciudadela doble (dos bloques), dos capas de blindaje, barbetas dobles y anillos más gruesos; 42 anclajes.
- **Sin minera.**

## 5. Zonas del casco

Las **15 zonas**, todas con pieza:

| Zona | En el acorazado |
|---|---|
| Proa | Glacis cerámico de la ciudadela con la boca espinal |
| Puente | Cabeza hundida y cúpula. **Roja: apaga la nave** |
| Bodegas 1 a 3 | Fila de la cuna ventral, a proa |
| Bodegas 4 a 6 | Fila de la cuna ventral, a popa |
| Anillo de curvatura | Los dos rotores |
| Góndolas | Los cuatro motores de cada lado |
| Radiadores | Las tres alas de cada banda |
| Espina | Eje, cojinetes, blindaje en tejas y torres. **Roja: apaga la nave** |
| Núcleo | Módulo de popa y motor central. **Roja: la hace estallar** |

La capa de blindaje en tejas va **sobre** las piezas de zona (en el modelo, `espina_blindaje_*` y `proa_blindaje_*` en la ciudadela). Sirve como pieza que se desprende antes que la zona, y se relaciona con el módulo `ArmorPlate`.

## 6. Anclajes del modelo

- **`hp_torreta_1` a `hp_torreta_N`**, con N = 25 (ligera), 32 (normal) o 42 (pesada). Desde el acorazado, **los coloca un script** en filas sobre la ciudadela, la espina y la cuna, y se retocan a mano.
- **Barbetas para las pesadas:** las bases de la ciudadela y de la espina deben alojar la **torreta pesada de 58 m**; las pequeñas (36 m) caben en cualquiera. Reparto propuesto de bases pesadas: ligera, 0 de 25; normal, **12 de 32**; pesada, **18 de 42** (las de la ciudadela y la espina). **Decidido:** cada anclaje lleva el extra `base = "ligera"` o `base = "pesada"`, y el juego solo deja montar un arma pesada en un anclaje `base = "pesada"` (hoy `MountAllowed` mira solo la clase y la variante).
- **Espinal:** boca en la proa de la ciudadela, integrada, con sitio para el raíl interior (el modelo la dibuja como un ánima corta).
- `atraque`: collarín octogonal bajo la ciudadela, de 130 × 160 m, normal hacia abajo.
- `…_escape`: las rejillas de los 9 motores.
- Luces, texturas y balizas: las de la nave, más focos blindados.

## 7. Interior

Hoy (`MakeShipDeck`, clase 5): puente → esclusa → **6 tramos de 12 m** → ingeniería, techo de **5,7 m**. El generador por tramos ya se queda corto para 12 personas, y esta clase es donde el plan de la familia pedía **distritos**.

**Propuesta: dos cubiertas** unidas por ascensores, en lugar de un solo pasillo largo:

| Cubierta | Contenido |
|---|---|
| **Superior (mando)** | Puente, esclusa, armería de emergencia, **3 enfermerías** (babor, estribor y torso) y sala de oficiales con mesa holográfica |
| **Inferior (servicios)** | 2 comedores, 2 almacenes, reposo temporal ×2, zona recreativa con jardines e ingeniería |
| Cápsulas | **6 de 2 plazas**, en la cubierta superior, a popa |
| Anillo | Apartamento A y **11 camarotes** para la tripulación, en dos galerías |

- Cada cubierta es un pasillo de 6 tramos de 12 m; el módulo «tramo» y las salas se reutilizan, y la cubierta inferior es una copia con otras salas.
- Dos ascensores entre cubiertas y dos al anillo.
- **Recorrido al anillo:** por clase, con el piso de arriba a `up(4,4) + 0,12` = **6,9 m** (techo de 5,7 m).
- **Escape en cápsulas:** del puente a la cápsula más lejana, 72 m de pasillo en la cubierta superior; cabe en el temporizador a ×0,80 sin errores (una prueba lo mide). La cubierta inferior queda a un ascensor de las cápsulas: es el caso peor y se mide.
- El resto del casco, de mantenimiento: puertas bloqueadas.

## 8. Puente

- **80 m de ancho**, 17 m de fondo, techo de 5,7 m; **anfiteatro hexagonal** con seis gradas, foso de pilotaje, calle central, sala de servidores y **mirador** con mesa holográfica (como el del destructor).
- **Varios niveles, según la variante** (decidido el 2026-12-09), con el mirador y la mesa holográfica del destructor. Propuesta: **ligera 3 niveles**, **normal 4** y **pesada 5**, uno más que el destructor de su misma variante. Es el único cambio del interior entre variantes.
- **Persianas de acero en el ventanal de mando**: con la cabeza hundida en la ciudadela, el ventanal es una **tronera blindada**. Se cierra en combate y entonces la vista exterior pasa a cámaras; reutiliza el sistema `puertas_acero` de los ventanales de los apartamentos (ver `nave_epsilon/LEEME.md`). Vale para **todas las clases con ventanal de mando**.
- Estilo aprobado del puente de la inicial: parabrisas curvo, techo hexagonal artesonado, luz azul, remaches y celosía; más blindado y oscuro.
- Puestos: los de la inicial más **ocho**, para los 12 tripulantes, con NPC que se releva con E.
- **Sin tragaluz**: el puente es interior a la ciudadela.
- Parte del puente del destructor y se ensancha; el guion saca un puente por variante.

## 9. Plan de modelado

Carpeta `assets/modelos/acorazado/` con `LEEME.md` y guion `construir_acorazado.py`.

1. Ciudadela con cabeza hundida y glacis; capa de blindaje en tejas (función nueva de «tejas»).
2. Espina gruesa, collares y cojinetes.
3. Cuna ventral con las 6 bodegas y sus compuertas.
4. Anillos blindados, radios y puentes de acceso (radio 1430 m).
5. Núcleo y los 9 motores; góndolas; radiadores.
6. Barbetas y bases de torreta (42 en la pesada, 32 en la normal, 25 en la ligera) con un script de reparto.
7. Boca espinal, bahía de atraque y luces.
8. Variantes: ligera y pesada con el mismo guion; exportar los tres archivos.
9. Puente de 80 m (a partir del del destructor), las dos cubiertas y el recorrido a 6,9 m.

**Presupuesto de triángulos:** no más de 2 veces `nave.gltf` (a medir): es un caso único en pantalla, no una flotilla.

**Pruebas y capturas que lo dan por bueno:**
- Eslora 6500 m ±2 %; 15 zonas con pieza; 32 anclajes en la normal, 25 en la ligera y 42 en la pesada.
- Recorrido a pie: puente → enfermería → cápsulas → ascensor al anillo, con la cubierta inferior incluida y el temporizador a ×0,80.
- Capturas desde proa, popa, perfil y planta; el puente con las persianas abiertas y cerradas; el anillo; la cuna de bodegas.

## 10. Cambios en el código

- Los de la corveta, el crucero y el destructor (registro de modelos por **clase y variante**, puente y recorrido por clase, `MakeShipDeck` sin camarotes).
- `MakeShipDeck`: **dos cubiertas** y ascensores entre ellas; un `DeckPlan` por cubierta, o uno con dos pisos.
- `MountAllowed` y los anclajes: el extra `base` (`ligera` o `pesada`): `LoadGltfMarkers`/`BuildShipDesign` lo leen y `ModuleSlot` lo guarda; `MountAllowed` rechaza un arma pesada en un anclaje de base ligera.
- Persianas del ventanal de mando: reutilizar `puertas_acero` y la cámara de `RenderView` del apartamento.
- `ApartmentView`: periodo del anillo (76 s) y luz del ventanal por clase.
- Script de reparto de torretas en filas (`nave_lib`), con la función de barbetas.
- `docs/pruebas.md`: una receta para sacar un acorazado y fotografiarlo.
- Pruebas: zonas, anclajes por variante, recorrido y escape en las dos cubiertas.

## 11. Preguntas abiertas

1. ~~Bases para armas pesadas.~~ **Decidido (2026-12-09): se acepta el extra `base`** (`"ligera"` o `"pesada"`) en los anclajes, y el juego solo deja montar un arma pesada en un anclaje `base = "pesada"`. Vale para toda la familia (apartado 5 de `00-familia-humana.md`).
2. ~~Persianas en combate.~~ **Decidido (2026-12-09): en todas las clases con ventanal de mando** (regla 7 de `00-familia-humana.md`).
3. ~~Dos cubiertas.~~ **Decidido (2026-12-09): dos cubiertas con ascensores.**
4. ~~Nueve motores.~~ **Decidido (2026-12-09): 9** (2 × 2 por góndola más el central).
5. ~~Quién lleva acorazados.~~ **Decidido (2026-12-09): también una flotilla NPC de nivel 5** (apartado 1).
6. ~~Armería y recreativa.~~ **Decidido (2026-12-09): las construye antes la fragata.**
