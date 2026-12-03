# Ventanal frontal de la cúpula y puente de 40 m

Medido sobre `game/assets/modelos/nave.gltf` (Blender I/O 5.2, 1 unidad = 1 m). Solo lectura: no se ha tocado código.
Piezas: `puente_ventanal` (cristal), `puente_ventanal_marco` (marco y montantes), `puente_ventanal_cornisa` (dintel) y `puente_ventanal_N_luces` (5 luces). Cuelgan de `Nave_Epsilon` sin transformar y van sobre `puente_platillo`.

## Ejes (importante)

| | glTF (modelo) | Motor | Cubierta (`DeckPlan`, metros) |
|---|---|---|---|
| Proa | −Z | +Z | −Z |
| Arriba | +Y | −Y | +Y |
| Estribor | +X | +X | −X |

- Motor = glTF con C = diag(1, −1, −1) (`Models.cpp:347`).
- `ShipDeckRotation` = orientación de la nave × giro de 180° en Y, y `DeckToWorld` invierte Y. Resultado: **x_cubierta = −x_glTF, z_cubierta = z_glTF, y_cubierta = y_glTF − y₀** (y₀ = altura de glTF del suelo).
- Las cifras de abajo van en ejes glTF.

## Cifras del ventanal

La banda **no es un anillo circular**: en planta es una **media elipse abierta por detrás**.

| Dato | Valor |
|---|---|
| Centro de la elipse (en el borde abierto) | x = 0, z ≈ −443 |
| Semiejes | a ≈ 50,8 m (X) y b ≈ 91 m (hacia proa, Z) |
| Punta de proa del cristal | z = −534,0 a y = 56,7; z = −538,6 en la base (y = 51,1) |
| Extremos abiertos | x = ±50,8, z ≈ −443 |
| Radio de curvatura en la punta | a²/b ≈ 28 m |
| Longitud de arco de toda la banda (y = 56,7) | ≈ 225 m |
| Altura de la banda (cristal) | y = 51,06 a 62,22: **11,2 m** (marco 47,4 a 64,0; cornisa 48,6 a 64,9) |
| Inclinación | el cristal **se inclina hacia dentro al subir**: en la punta, z pasa de −538,6 (y = 51,1) a −524,8 (y = 62,2): 13,8 m de retroceso en 11,2 m, unos **51° respecto a la vertical** |
| Altura sobre el casco | la cara superior del platillo bajo el ventanal está en y ≈ 48 a 50: la base del cristal queda ~1,5 m sobre el casco y el techo (62) ~13 m |
| Platillo en esa zona | y = −31 a 48,7 (≈ 80 m de grueso) |

**Montantes:** 18, cada uno con 4 piezas, de 13,5 a 15 m de alto. En x = ±6,4, ±17,4, ±27,1, ±34,5, ±39,7, ±43,8, ±47,1, ±49,4 y ±50,7. La **separación medida sobre el arco es de 12 a 14,6 m (≈ 13 m)**, casi uniforme. El paño central, entre x = ±6,4, mide 12,8 m de cuerda.

**Luces** (azules y ámbar, a y = 56): (0, −530,3), (±36,5, −495,6), (±45,5, −458,6).

### Arco de 40 m de cuerda, centrado en proa (y = 56,7)

| Cuerda | Arco real | Montantes dentro |
|---|---|---|
| ±20 m (40 m) | **40,5 m** | ±6,4 y ±17,4: 4 montantes, 5 paños, los de los lados cortados |
| ±17,4 m (34,8 m) | 36,6 m | acaba justo en un montante: 3 paños de ≈ 12,5 m |
| ±27,1 m (54,2 m) | 63,5 m | |

**Sagita:** la punta (z = −534,0) frente a x = ±20 (z = −525,8) hunde **8,2 m** a y = 56,7.

## Grosor del casco

El modelo es una **cáscara sin espesor**. Lo que hay es el marco: del cristal (z = −538,55) al borde exterior del marco (−540,38) son **1,8 m**, y la cornisa llega a −541,3 (**2,7 m**). Para el interior conviene suponer un **muro de ~2 m**.

## Cómo coloca el juego el interior

- `GameSession::InteriorOf` → `MakeShipDeck(clase, eslora)` (`OnFoot.cpp:83`): tramos de 12 m (1 + clase, hasta 10), puente de 18 m, ingeniería de 16 m, centrado con `shift = −(hallEnd + 16 − 18)/2`. **La cubierta se centra en el origen de la nave**: hoy el puente cae en z ≈ −60…0, unos **480–530 m detrás** del ventanal. Lo que pasa de 3 m se estira hasta el techo de la clase (3,2 + 0,5·clase, máx. 8).
- `Session.h:723-731`: `DeckOrigin() = ship.position`. El suelo de la cubierta (y_cubierta = 0) está a la altura del origen del modelo (y_glTF = 0), unos **51 m por debajo** del ventanal.
- El README dice que el origen del modelo está a media eslora, pero **no lo está**: el modelo va de z ≈ −917 (platillo) a ≈ +576 o más (radiadores). Por eso el ventanal está en z = −534.
- `WalkAboard` pone al jugador en `deck.spawn` mirando a proa (yaw π).

## ¿Se dibuja el exterior a pie (`pordentro`)?

- **El casco no.** En `GameLayer::Collect` (`GameLayer.cpp:2077-2078` y `2155`), con `OnFoot() && Aboard()` (o `cockpit_`), `inside = true` y se salta `DrawModel(*assets_.ship…)`, los módulos y la propulsión. Se dibuja el interior (`BuildInteriorModel` de `interior.gltf`, o las cajas de choque) y el resto del mundo: estrellas, atmósferas, nubes, polvo, otras naves y estaciones.
- Consecuencia: **por el ventanal se ve el espacio sin marco**. Ni el cristal, ni los montantes, ni la cornisa de `nave.gltf` salen desde dentro; hay que modelarlos en el interior.
- La cámara de la nave (`cameraPass_`) hace lo contrario: casco sí, interior no.

## Propuesta

Puente de **40 m de ancho y 4,5 m de alto**, con el ventanal en la proa de la elipse.

**Alturas (ejes glTF):**

- Suelo y₀ = **51,0** (la base del cristal) y techo en **55,5**. Un parapeto de ~0,9 m deja el cristal visible entre 51,9 y 55,5.
- Con el cristal inclinado ~51°, el techo queda **más a popa** que el suelo: en la punta, de z = −538,6 (suelo) a ≈ −534,3 (techo). La pared de proa es un plano inclinado, no vertical.
- Ojos a y ≈ 52,7. De la banda de 11,2 m el techo deja ver los 4,5 m de abajo; para ver la banda entera hay que subir el techo, o bien subir el suelo a y ≈ 54 (ojos a ≈ 55,7, cerca de la línea de luces).

**Planta (glTF; en la cubierta, X cambia de signo y Z se conserva):**

1. **Ventanal:** la cuerda de **x = ±20**, con 40,5 m de arco y 8,2 m de sagita. La punta cae en z = −538,6 (suelo) y −534,3 (techo); los extremos (x = ±20), en z ≈ −531,7 (suelo) y ≈ −526 (techo).
2. **Fondo:** 22–25 m hacia popa, hasta z ≈ −515. Cabe dentro del canopy, que se ensancha hasta ±50 m hacia popa, y no choca con el platillo (llega hasta z = −362).
3. **Montantes:** los de la nave, en x = ±6,4 y ±17,4, más uno de cierre en ±20. Alternativa: cuerda ±17,4 (34,8 m, 3 paños iguales de ≈ 12,5 m) y ensanchar la sala hasta 40 m con paredes detrás de cada esquina. Así lo que se ve desde fuera coincide con lo de dentro.
4. **Marco y cornisa:** ~2 m de muro, con dintel sobre el cristal.
5. Las 5 luces de la nave quedan fuera de la cabina (z = −458…−530, y = 56): se pueden repetir como tira empotrada en el parapeto.

**Colocación en el código** (no hecha): hay que desplazar la cubierta de la nave unos **480–540 m a proa** y **51 m hacia arriba**: un único desplazamiento en `DeckOrigin`/`ShipDeckPoint` (o un `origin` en `DeckPlan` que use `DeckToWorld`), para que puestos, cámaras y colisiones sigan en coordenadas de cubierta. Con el puente a z = −538,6 + fondo, los pasillos de tramos de 12 m seguirían hacia popa, bajo el platillo (y = −31 a 48), donde hay sitio.

**Por decidir antes de construir:** si se dibuja el cristal (y el marco de `nave.gltf`) desde dentro o se modela aparte; y la altura del suelo (51 con banda recortada, o 54 con ojos en la línea de luces).

---

## Hecho: puente de 40 × 11,2 m y esclusa triple

Código nuevo: [BridgeDeck.h](../game/include/game/BridgeDeck.h) y [BridgeDeck.cpp](../game/src/BridgeDeck.cpp). El puente es geometría hecha por código (no sale de `construir_interior.py`, que sigue siendo la fuente del resto del interior), y lo que se ve y lo que choca salen de las mismas cifras.

- **La cubierta ya no está en el centro del modelo.** `DeckPlan::origin` = (0, 51, 0) m: el origen de la cubierta (suelo del puente, x = 0, z = 0 de la cubierta) está a 51 m sobre el origen de `nave.gltf`. `GameSession::ShipDeckOrigin()` suma ese desplazamiento y lo usan `ShipDeckPoint`, `DeckPoint` a bordo y `GameLayer::Collect`; puestos, cámaras y choques siguen en coordenadas de cubierta. En la cubierta, **z = z del glTF** y x = −x del glTF; el ventanal está en z = −538,6 (punta, suelo) a −524,8 (punta, techo).
- **Puente.** 40 m de ancho (x = ±20), 11,2 m de alto y de z = −538,6 a −498 (pared de popa, con la salida al pasillo en x = ±2). Ventanal en media elipse (`BridgeGlassZ`), inclinado como el de la nave, con 4 montantes (x = ±6,4 y ±17,4, los de la nave), 2 travesaños y dintel; antepecho de 0,9 m con tira de luz azul y ámbar. **No hay cristal ni pantalla**: el interior se dibuja sin el casco, así que se ve el espacio real, también hacia arriba. El techo es plano a 11,2 m, con cinco tiras de luz.
- **Isla del capitán y puestos escalonados** (como el puente del helicóptero de la película): la silla va en lo alto de una **isla hexagonal a 3,5 m** (centro en z = −517), sobre seis pilares. Se llega por una **escalera de popa (9 peldaños de 35 cm, z −502 a −505,6) y una pasarela de 2,4 m con pasamanos** hasta la **losa de los artilleros (radio 7 m, a 3,15 m)**; el hexagono de la silla (radio 3,2 m) queda **un escalón (35 cm) por encima**. Seis **puestos de artillero** rodean la silla, de espaldas a ella, con asiento, pupitre y pantalla hacia fuera (la entrada de popa y el centro de proa quedan libres para no tapar el ventanal). A los lados, **tres terrazas más altas (1,05, 2,10 y 3,15 m, con dos peldaños de 35 cm antes de cada una)** con cuatro pupitres cada una, y el **pilotaje sobre un podio de 0,7 m** al pie del ventanal. **Todas las pantallas de cristal llevan detalles rojizos** (barras de datos, columnas, marco; pieza `puente_pantallas_detalle`) y los **hologramas de la interfaz del capitán son rojizos** (`DrawScreens`). Por popa queda libre el paso a la esclusa. Ya **no se usa el módulo «puente» de Blender**: todo son piezas hechas por código.
- **Puestos numerados:** `GetBridgeLayout()` da los sitios: pilotaje (seat 0) sobre el podio, armas y escudos (seat 1) en el primer nivel de babor (a 1,05 m); ingeniería sigue en su módulo. Se aparece junto al pilotaje; la silla está a 3,5 m y se llega andando por la escalera. Hologramas en arco ante la silla; las tres cámaras van en las paredes a 6 m. Todos los peldaños miden 35 cm (el máximo que se sube andando es 40).
- **Esclusa triple a estribor** (x de 20 a 38,6, en z = −505): puerta A (puente), cámara 1, puerta B, cámara 2 y puerta C, la compuerta exterior, que está **cerrada y es sólida** (hojas de A y B abiertas, pilotos verde y rojo, rayas de aviso). Queda 1,6 m dentro del casco de la cúpula a la altura del suelo, donde el flanco está a x ≈ ±38 a ±40.
- Pruebas: `tests/game_tests.cpp` comprueba el origen, el arco (punta, flecha de 8,2 m), que no se pasa el cristal ni las paredes, la salida y la compuerta cerrada. Capturas: `puente_ventanal.png` (desde el antepecho; del puente anterior), `puente_terrazas.png` (la escalera de popa, `pisar 0 -499.5 180`), `puente_silla.png` (desde la silla, con hologramas rojizos), `puente_isla.png` (la isla vista desde el pilotaje) y `puente_esclusa.png`. Para repetirlas: `--cmd pordentro --cmd "pisar 0 -533 180"`, `--cmd pordentro --cmd "pisar 31 -505 90"` y la receta del modo realista de `pruebas.md`.

## Paseo exterior: lo decidido y lo que falta

**Decisión: botas magnéticas, no gravedad 0.** En el vacío con gravedad 0 el jugador solo flota con la velocidad que ya llevaba (`Humanoid.h`): se alejaría de una nave de 1,5 km sin remedio y no habría cómo hacer reparaciones por pasos. Con botas magnéticas la «gravedad» es hacia la superficie que se pisa (la normal del casco bajo los pies), como en una nave de ciencia ficción, y se puede saltar un poco o soltarse con un propulsor de mochila más adelante. Las arandelas, placas y puntos de reparación se modelan sobre el casco en Blender y se enganchan al mismo sistema.

Lo que falta, y que ya tiene su gancho (`DeckPlan::eva`, la compuerta C y su caja sólida):

1. **Abrir la esclusa.** Estado de las tres puertas y del aire de las cámaras (A y B cierran antes de abrir C), con la interacción en `eva` y en cada puerta. Hoy A y B son marcos abiertos y C es una caja cerrada.
2. **Dibujar el casco.** En `GameLayer::Collect`, con `inside = true` el casco no se dibuja; fuera del puente (a pie y pasada la compuerta C) hay que dibujarlo (`DrawModel(*assets_.ship…)`) y quitar solo el interior.
3. **Colisión con el casco.** Las piezas de la nave ya guardan sus triángulos (`ModelPart::collision`, `RayHit`): un rayo desde los pies hacia abajo da la superficie y su normal, y ahí se pega el jugador. No hace falta una malla de choque aparte.
4. **Salida exacta.** La compuerta C está a x = ±38; el flanco de la cúpula no es plano (x ≈ 37,6 a 42,2 según z), así que conviene mover la compuerta hasta la superficie real con el mismo rayo.
5. **Misiones de reparación** (Fase 4): puntos de reparación en el casco, herramientas y tiempo de oxígeno.

## Puente modelado en Blender y tragaluz (2026-11-18)

Lo que se ve del puente ya no son las cajas de `MakeBridgeShell`: sale de `game/assets/modelos/puente.gltf`, que genera `assets/modelos/puente/construir_puente.py` (detalle en su `LEEME.md`). Los choques siguen en `AddBridgeSolids`, con las mismas cifras, y la esclusa sigue hecha por código. Sin el glTF se vuelve a las piezas de código.

- Estilo de sala de mando industrial y escalonada: gradas con luz azul bajo los cantos, isla como torre hexagonal achaflanada y remachada, barandillas de celosía, franjas de aviso, cuadernas y montantes de viga armada.
- El techo es una **bóveda** que sigue la cara de dentro de `puente_cupula`: sube de 11,2 m junto al ventanal a unos 19 m en popa.
- **Tragaluz** de 34,8 × 18 m sobre la isla (x ±17,4, z −519 a −501). Por fuera lo cierran `puente_ventanal_techo` (cristal) y `puente_ventanal_techo_marco` en `nave.gltf`, añadidos con `assets/modelos/nave_epsilon/ventanal_techo.py`.
- Capturas: `puente_modelado_popa.png` (`pisar 0 -499.5 180`), `puente_modelado_isla.png` (`pisar 0 -527 0`), `puente_modelado_terrazas.png` (`pisar 12 -509 140`), `puente_modelado_silla.png` y `puente_modelado_tragaluz.png` (modo realista, `cabeza 0 65`), y `cupula_tragaluz.png` (render de la nave en Blender).

## Tercera versión (2026-11-19)

Detalle en `assets/modelos/puente/LEEME.md`.

- **Anchura:** el puente mide 54,2 m (`kBridgeHalfWidth` = 27,1, los montantes de la nave). Su cristal sigue la banda hacia los lados y por fuera el tramo enseña la sala (`ventanal_mando.py`). Se quitaron los ventanales de los costados, porque detrás está el casco.
- **Choques generados:** lo que choca de los muebles lo escribe el guion en `PuenteChoques.cpp`.
- **Gradas:** anfiteatro hexagonal que baja de popa a proa.
- **Isla:** sala de servidores dentro, con puerta desde la calle, y camino marcado desde popa.
- **Puestos y pilotaje:** consolas tipo portátil con pads, cables y conductos. El pilotaje tiene cristal holográfico.
- **Sillas y tripulación:** las sillas giran y ponen el arnés. Hay un tripulante por puesto, que se releva con E.
- **Pantallas:** animadas en Ultra.

Capturas: `puente_v3_foso.png`, `puente_v3_puestos.png`, `puente_v3_popa.png` y `cupula_v3.png`.
