# 07 · Capital humana

Ficha de la octava clase de la familia (ver `00-familia-humana.md`, `06-supercarguero.md` y `docs/plan-naves-humanas.md`). Las cifras son **propuestas iniciales para probar**; lo que ya existe en el código se cita con su archivo. Hereda lo decidido: tres cascos por clase, camarotes solo en el anillo, recorrido al anillo por clase, extra `base` en los anclajes, persianas de acero, torretas pequeñas propias, **interior por distritos** (estrenado en el supercarguero) y **puentes secundarios navegables** (decidido el 2026-12-09).

## 1. Papel en el juego

- **Buque insignia y nodriza de flota:** el casco de combate más grande que un jugador puede llevar. Mucha artillería, hangares de escoltas y una ciudad de servicios a bordo.
- **Jugador:** puede llevarla como nave propia (decidido el 2026-12-09). Es «clase carguero o superior» para el tope de **dos naves desplegadas** y para la penalización de flota.
- **Bodega:** normal **900 000 kt** (3000 kt × casco 300). Ligera 600 000 kt; pesada 1 350 000 kt.
- **Volumen económico:** 96 (frente a 15 del carguero normal, que es C): unos **6,4 C** (a decidir con el coste de nave).
- **Sin forma minera:** la tabla de mineras termina en el supercarguero (`diseno-combate.md`).
- **NPC:** buque insignia de una facción (pregunta 4).
- Tripulación en Internet: **30 o más** (las cifras por distrito, en §7).

## 2. Cifras (`kShipClasses`, `Balance.h`)

| | Ligera | Normal | Pesada |
|---|---|---|---|
| Eslora | 30 km | 40 km | 55 km |
| Casco (UF) | 200 | 300 | 450 |
| Escudo (UF) | 250 | 400 | 600 |
| Velocidad | 80 km/s | 65 km/s | 50 km/s |
| Huecos de armas | 250 | 350 | 450 |
| Armas pesadas | no | sí | sí |
| Defensa puntual (huecos × 5) | 1250 | 1750 | 2250 |
| Bodega | 600 000 kt | 900 000 kt | 1 350 000 kt |

- **Railgun espinal permitido** (`spinalClass`), como el crucero en adelante: es un cañón de 5 km, proporcionalmente corto (ver §3).
- Como el acorazado, el escudo supera al casco: aguanta mucho antes de que se vea daño.
- **Huecos de torreta:** la mayoría son torretas pequeñas de defensa y de batería; las pesadas (base pesada) son una fracción.

## 3. Silueta y referencias

**Idea:** un **portaaviones-fortaleza en forma de daga**. Mientras el supercarguero es una estantería angular, la capital tiene un **casco continuo y afilado**: una proa de cuña blindada, dos **cubiertas de vuelo** laterales abiertas hacia popa y una gran «isla» de mando sobre el lomo.

Proporciones propuestas para la normal (40 km, origen a media eslora):

| Parte | Medida | Notas |
|---|---|---|
| Proa | Cuña blindada de 6 km, con la **boca del cañón espinal** (5 km de largo) | Integrada, como en el acorazado |
| Isla de mando | Torre de 900 m de alto y 600 de ancho, sobre el lomo; ventanal de **140 m** con persianas | La cabeza pequeña desaparece: el puente es una torre |
| Casco central | Fuselaje de 24 km, 1800 m de alto, de **blindaje escalonado** | Sin celosía visible |
| Cubiertas de vuelo | **Dos** (babor y estribor), de 8 km, con luces de pista y pórticos de hangar | Alojan los **hangares de escoltas** |
| Bodegas | 6 bloques ventrales, 3 por banda, bajo el blindaje, con compuertas laterales | Menos visibles que en las cargueras |
| Anillos | Radio **8800 m**, dos contrarrotatorios, 16 pares de radios en V y cuatro puentes de acceso | Vuelta cada 190 s (1 g); a popa de las cubiertas |
| Núcleo | Reactor de 1,6 km y **motor central** | |
| Góndolas | 2, con **cuatro motores cada una**, más el central: **9 motores** | |
| Radiadores | Seis alas en abanico a popa | |
| Escudo y emisor | Escudo cerámico sobre la cuña | |

**Qué la distingue:** del acorazado, la **isla de mando** y las dos **cubiertas de vuelo**; del supercarguero, el casco liso y el cañón espinal.

Referencias (inspiración, no entran al repositorio): portaaviones y acorazados de la ciencia ficción de naves insignia.

## 4. Variantes

**Tres cascos distintos** (`capital_ligera.gltf`, `capital.gltf`, `capital_pesada.gltf`), con un solo guion y una tabla de parámetros.

- **Ligera (30 km):** una sola cubierta de vuelo grande; sin armas pesadas; 250 anclajes. «Portaaviones de línea».
- **Normal (40 km):** las dos cubiertas; 350 anclajes; referencia de la clase.
- **Pesada (55 km):** doble capa de blindaje, baterías de torretas a lo largo del lomo, cubiertas más largas; 450 anclajes y **dos bocas espinales paralelas**.
- **Base de las torretas:** ligera 0 de 250; normal **50 de 350**; pesada **80 de 450**.

## 5. Zonas del casco

Las **15 zonas**, todas con pieza:

| Zona | En la capital |
|---|---|
| Proa | Cuña, cañón espinal y escudo cerámico |
| Puente | Isla de mando. **Roja: apaga la nave** |
| Bodegas 1 a 3 / 4 a 6 | Bloques ventrales de babor / estribor |
| Anillo de curvatura | Los dos rotores |
| Góndolas | Los motores laterales |
| Radiadores | Las seis alas |
| Espina | El fuselaje y el recorrido de servicio. **Roja: apaga la nave** |
| Núcleo | Reactor y motor central. **Roja: estalla** |

A diferencia del carguero, aquí la **espina es blindada**: es más difícil de apagar que en el supercarguero. Las **cubiertas de vuelo** y las **bodegas** se pierden con su carga y sus escoltas.

## 6. Anclajes del modelo

- **`hp_torreta_N`:** N = 250, 350 o 450, por script sobre el lomo, las cubiertas y la cuña, con el extra `base`. Torretas pequeñas de `torretas_pequenas.gltf` en su mayoría; las de base pesada son las grandes de `torretas.gltf`.
- **Bases pesadas** (propuesta del 2026-12-17, `estadisticas-naves-humanas.pdf`, apartado 6): ligera 0 de 250; normal **90 de 350**; pesada **120 de 450**, una cuarta parte.
- **`hp_hangar_N`:** los hangares de las cubiertas (propuesta: 20 en la normal; pregunta 1).
- `atraque`: gran puerto ventral de 400 × 500 m. **Muelles de carga** (`atraque_carga_N`) en los seis bloques.
- Cañón espinal: ancla en la proa.
- `…_escape`: las rejillas de los 9 motores.

## 7. Interior (por distritos)

Hereda el esquema del supercarguero, con más piezas:

- **Distrito de mando** (la isla): puente principal, ingeniería de mando, comedor, enfermería, armería, zona recreativa con jardines, reposo temporal. 10 tramos de 12 m.
- **Puentes secundarios navegables** (decidido el 2026-12-09), cada uno con sus puestos y NPC:
  - **Artillería:** control de las baterías y del cañón espinal.
  - **Hangares:** control de las cubiertas de vuelo y de los escoltas.
  - **Ingeniería:** reactor, motores y daños.
  Los tres se enlazan con el principal por el **recorrido de servicio** (un pasillo de 24 km con relevos cada 500 m) y el **carro automático** del supercarguero.
- **Distritos de cubierta de vuelo (×2):** hangar interior con mecánicos NPC, sala de pilotos y una cápsula de lanzamiento.
- **Distrito de estiba (×6):** igual que en el supercarguero, uno por bloque ventral.
- **Enfermerías:** 3 en el distrito de mando, 1 por cubierta de vuelo y 1 por relevo mayor (9).
- **Cápsulas:** **24 de 2 plazas**, en seis grupos de 4.
- **Anillo (R 8800 m):** apartamento A y **39 camarotes** en seis galerías. **Seis ascensores** al anillo.
- **Techo:** 3,2 + 0,5 × 8 = **7,2 m**. Recorrido al anillo: por clase, piso de arriba a `up(4,4) + 0,12` ≈ 7,6 m, con escalera final.
- **Escape:** el temporizador ×0,80 alcanza el grupo de cápsulas más cercano; desde cada puente secundario, también (una prueba lo mide).
- Resto del casco, de mantenimiento: puertas bloqueadas.

## 8. Puente

- **Principal:** **140 m** de ancho, 24 m de fondo, techo de 7,2 m, **anfiteatro hexagonal de siete gradas**; niveles: ligera 3, normal 4, pesada 5 (más niveles cuanto más peso).
- **Persianas de acero** en el ventanal. Puestos de la inicial más **veintidós**, con NPC que se releva con E; un **puesto de carga** y un **mapa táctico**.
- **Tres puentes secundarios** (artillería, hangares, ingeniería): 40 m de ancho, un nivel, mismo estilo; los puestos propios de su especialidad.
- Parten de `puente.blend`: ensanchar, añadir niveles y reducir para los secundarios.

## 9. Plan de modelado

Carpeta `assets/modelos/capital/` con `LEEME.md` y guion `construir_capital.py`.

1. Casco central de blindaje escalonado por segmentos (instanciar).
2. Cuña de proa, cañón espinal y escudo.
3. Isla de mando y ventanal.
4. Dos cubiertas de vuelo con pórticos y luces de pista (instanciadas).
5. Seis bloques de bodega ventrales (módulos instanciados).
6. Anillos (R 8800 m), 16 radios y cuatro puentes de acceso.
7. Núcleo, 9 motores, góndolas y seis radiadores.
8. **Reparto de torretas por script** (250/350/450, extra `base`) y puerto de atraque.
9. Variantes con el mismo guion.
10. Interior: distritos, relevos, carro, tres puentes secundarios y el principal.

**Presupuesto de triángulos:** no más de 3,5 veces `nave.gltf` (a medir). Lo repetido, **instanciado**.

**Pruebas y capturas:**
- Eslora 40 000 m ±2 %; 15 zonas con pieza; 250/350/450 anclajes; 20 hangares.
- Recorrido: puente → carro hasta un relevo → puente de artillería → ascensor al anillo; a ×0,80 hasta una cápsula.
- Capturas desde proa, popa, perfil y planta; la isla de mando; una cubierta de vuelo; el anillo; los tres puentes secundarios.

## 10. Cambios en el código

- Los de las fichas anteriores (modelos por clase y variante, puente y recorrido por clase, `MakeShipDeck`, el extra `base`, persianas, botín de bodega).
- **Interior por distritos y carro:** compartido con el supercarguero.
- **Puentes secundarios:** cada uno, una escena de a pie con puestos y NPC propios; varios puentes por nave (`BridgeDeck.h`) y un menú para saltar entre ellos.
- **Hangares de escoltas:** ligar con el sistema de hangares de Armament/Session (los escoltas despegan y regresan).
- `kFleetClass` y `multijugador.md`: personas, coste y volumen.
- `ApartmentView`: periodo del anillo (190 s) y luz por clase.
- Pruebas: zonas, anclajes, bodega por variante (600 000, 900 000, 1 350 000 kt), recorrido y escape.

## 11. Preguntas abiertas

1. ~~Hangares de escoltas.~~ **Decidido (2026-12-09): 20 en la normal, 12 en la ligera y 28 en la pesada**, en las cubiertas de vuelo (cifras a probar).
2. ~~Cañón espinal.~~ **Decidido (2026-12-09): una boca en la ligera y la normal, y dos bocas paralelas en la pesada.** La pesada necesita dos anclajes espinales y la cuña de proa más ancha; el código admite hoy un solo espinal por nave, así que hay que ampliarlo (`spinalClass`, `Armament.h`).
3. ~~Lanzamiento a pie.~~ **Decidido (2026-12-09): sí**, desde la sala de pilotos de la cubierta de vuelo; la cápsula de lanzamiento es el punto de salida y el cambio de nave sigue al foco de flota.
4. ~~NPC.~~ **Decidido (2026-12-09): sí**, buque insignia de la flotilla NPC de **nivel 6**; `kFleetClass` pasa a 6 entradas y `multijugador.md` se actualiza.
5. ~~Silueta.~~ **Decidido (2026-12-09): portaaviones-daga**, como se describe en el apartado 3.
