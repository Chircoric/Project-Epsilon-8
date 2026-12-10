# Puente oscuro con oficina de mando

El puente grande de `../puente`, con el mismo trazado: anfiteatro hexagonal de 54,2 m, isla y silla del capitán. Cambia en dos cosas:

- **Oscuro y sobredetallado.** Grafito, acero pavonado y cuero oscuro, con el **desgaste en los cantos** del piloto `../pilotos/halo_pasillo`:
  - el nodo Bevel encuentra los cantos y deja ver acero gastado;
  - la oclusión oscurece las juntas.

  Las luces blancas pasan a cian y la sala se alumbra sobre todo con sus pantallas y sus filos ámbar.
- **Oficina de mando** en un altillo sobre la zona de popa, detrás de la silla del capitán.

`construir_puente_oscuro.py` construye la sala con `../puente/construir_puente.py`, en un Blender sin escena. Luego oscurece los materiales, añade la oficina y guarda `puente_oscuro.blend`. **No toca `puente.blend`.**

    blender -b --python construir_puente_oscuro.py -- [--rapido] [--sin-vistas] [--toma=capitan,mesa]

Las vistas, en Cycles, quedan en `vistas/`.

## La oficina

El suelo está a `OF_Z` = 6 m, con una losa de 0,4 m. Debajo quedan 5,6 m libres, así que el pasillo que sube de popa a la isla (hasta 3,15 m) pasa por debajo. La sostienen pilares que salen de las gradas o del suelo.

Hay tres etapas, de popa a proa. Cada una está detrás de una mampara de cristal con puerta de dos hojas y lector: piloto cian para sub-capitán y rojo para capitán.

| Etapa | y (m) | Ancho | Qué hay |
|---|---|---|---|
| 1. Terminales de bajo nivel | −502,4 a −498,4 | ±13 m | 4 puestos de una pantalla mirando a popa, 4 paneles en la pared de popa |
| 2. Sub-capitanes | −506,4 a −502,4 | ±10 m | 4 puestos de doble pantalla, paneles de mando en los muros |
| 3. Capitán | −510 a −506,4 | ±7 m | Mesa holográfica, escritorio con 3 pantallas y silla de capitán, sofá, armarios bajos de bambú oscuro, alfombra |

**Accesos:**

- **Desde el suelo del puente:** dos escaleras de 30 peldanos, una por banda, pegadas a la pared de popa (x de 21,6 a 13,2). Suben a un rellano con puerta lateral a la etapa 1.
- **A la silla del capitán:** el frente de la etapa 3 es de cristal inclinado sobre el puente, con dos puertas en x = ±2,6. De ellas bajan dos escaleras de 15 peldanos hasta la corona de los artilleros (3,15 m), junto a la silla.

**Mesa holográfica** (`holo_mapa_*`, que el juego dibujaría sumando luz, como los hologramas del pilotaje):

- un pie hexagonal y un tablero de cristal negro con anillo de luz y 12 proyectores;
- encima, el mapa 3D del sistema: la estrella, la eclíptica en rejilla, cinco órbitas inclinadas con su planeta, su marca y su línea hasta la eclíptica;
- más arriba, una nube de sistemas vecinos unidos por rutas;
- un haz muy tenue, del tablero al mapa.

**En el `.blend`:**

- Las cajas de choque de la oficina se añaden a la malla `choques`.
- Hay dos sitios nuevos: `sitio_oficina` y `sitio_oficina_capitan`.

## Detalles (`detalles.py`)

El guion carga `detalles.py` y lo ejecuta después de la oficina. Mientras se construye, guarda dónde quedan las pantallas y las consolas para colgarles los soportes y los cables.

- **Suelos con relieve:**
  - En la oficina, placas de chapa estriada de 1,2 m, en espiga.
  - En la zona de popa, placas de 1,5 m con relieve de lágrimas y una calle de rejilla de pletinas.
- **Gomaespuma hexagonal:** cojines de poco detalle, con algún tono ámbar suelto, en:
  - la pared de popa;
  - los costados, por encima de las gradas;
  - el zócalo de los muros de la oficina.

  Respeta la puerta, la esclusa y las escaleras.
- **Pantallas:**
  - Las de pared llevan placa con 4 pernos, brazo articulado, placa VESA y una canaleta con piloto hasta el zócalo, adonde caen sus cables.
  - Las de escritorio llevan pie atornillado y brazo con codo.
  - Las consolas llevan un mazo de cables a una caja de registro.
  - Las tres pantallas grandes del techo cuelgan de tirantes con abrazaderas, con un mazo de cables trenzado.
- **Luces:** apliques bajos en los muros de la oficina y una tira bajo el canto de cada consola.
- **Cabina ensanchada:** `HALF` pasa de 27,1 a 38 m (76 m de ancho). El cristal curvo es la misma elipse que el ventanal de la nave por fuera (`glass_y`), y ahora envuelve hasta los costados. En las caras diagonales del anfiteatro, pasado un foso de 1,4 m, hay un **ala** a cada lado a la altura de la grada 4 (`WING_*`, en `tier_h`) que llega al cristal. Se cruza por dos pasarelas con barandillas, baja a la zona de popa por una escalera de 16 peldanos y lleva una fila de consolas con sillas mirando al centro (`detalles.alas`). Los cantos con luz de las gradas se cortan bajo las pasarelas (`PASARELAS`) y las consolas dejan libre su llegada. Pendiente al llevarlo al juego: `BridgeDeck.cpp` y el tramo `ventanal_mando.py` de la nave siguen con ±27,1.
- **Traseras de pantallas** (`traseras.py`, inyectado en `construir_puente.py`): toda tapa de consola y todo monitor lleva por detrás una tapa escalonada en dos losas achaflanadas, juntas, rejilla con lamas sobre fondo negro, placa de anclaje con cuatro tornillos, caja de conexiones con su cable, asas y placa de datos.
- **Accesos (cambian respecto a `../puente`):**
  - Ya no está la escalera con pasarela que subía de la zona de popa a la corona por detrás de la silla (`quitar_pasarela`, que también quita sus cajas de choque). La corona lleva barandilla también en su lado de popa.
  - Detrás de la silla, una sola escalera central de 15 peldanos sube de la corona a una puerta central en el frente de la oficina del capitán. Sustituye a las dos de x = ±2,6.
  - De la oficina al resto de la nave se baja por las dos escaleras de la pared de popa, que llegan junto a la puerta de salida.
- **Ventanales en los costados:** un ventanal corrido por banda (`SIDE_BAYS` = (−510,4, −498,6)) con la retícula del ventanal de la nave por fuera: montantes cada ~4,2 m desde la cuña hasta popa y travesaño a 7,4 m (el alféizar, a 3,4 m, hace de travesaño bajo). Va de 3,4 m hasta 0,5 m bajo la bóveda, con cristal y los marcos de `construir_puente.py`. La pared en cuña de proa, la que sube con el cristal curvo, ahora solo llega al alféizar. Por encima lleva cristal hasta la línea por la que llega el cristal curvo, con alféizar y montantes cada ~2 m, así que la vista sigue sin cortes de proa a los costados.
- **Isla:**
  - Las consolas y los asientos de los artilleros van 0,4 m más adentro que en `../puente`: la consola a 5,0 m del centro y el asiento a 4,2 m. Con 5,4 m, el canto de las consolas atravesaba la barandilla de la corona.
  - Las caras de la torre llevan juntas de sección (verticales cada ~1,1 m y una horizontal a 1 m) con tornillos, y juntas en el faldón.
- **Fachadas de la oficina:**
  - Llevan líneas de piezas (`panelar`) en el zócalo, los dinteles, el canto del techo, el canto de la losa y la viga de proa: juntas cada 1,2–1,5 m con tornillos y una junta a media altura en los zócalos.
  - Molduras salientes biseladas arriba y abajo de cada franja.
  - Rejillas de ventilación de fondo negro con marco y lamas inclinadas (`rejilla_vent`).
  - La estructura lleva un bisel de 4,5 cm en 4 segmentos, así que sus bordes son redondeados.
- **Zancas de las cuatro escaleras:** partidas en secciones con junta de 1,5 cm, cada una con su bisel, y una pletina de refuerzo en el canto de abajo.
- **Bajo la zona del capitán**, de pilar a pilar, todo es recto y sin diagonales, como un marco de mamparo. Los pilares siguen en ángulo recto los cantos escalonados de las losas de la oficina, y cada pared queda justo bajo el canto de su techo. Los marcos llevan un bisel recto de 3 cm.
  - **Dos pórticos de paso**, donde cruza el camino (x de ±3,6 a ±6,6). Llevan:
    - jambas y dintel en cuatro capas, cada una más adentro en el hueco y menos gruesa;
    - paneles hundidos y atornillados con tiras de luz verticales;
    - un dintel de estrías;
    - un **bloque de luz escalonado** en cada cara: tres escalones con chaflán recto y grueso, y la luz hundida en el último.
  - **Paso del pasillo de la isla**, en el centro: pared con el hueco a 3,15 m, enmarcado como una puerta de emergencia abierta, con la hoja recogida bajo el dintel.
  - **El resto, pared maciza.** Sigue las gradas en tiras de 0,25 m y lleva pilastras, zócalo y estrías. Cada tramo de más de 2,8 m tiene una **puerta de emergencia** donde el suelo es llano, con:
    - marco de mamparo en capas;
    - hoja con cuarterones y franjas de aviso al pie;
    - palanca manual y mirilla;
    - rótulo de salida con luz roja;
    - lector con luz de estado.
- **Líneas guía del camino** (`camino_suave`): sustituyen a las de `construir_puente.py`.
  - La cinta de rejilla y sus filos amarillos siguen un trazado continuo con curvas de 1,1 m de radio, sin solapes ni huecos en los giros.
  - Las dos ramas entran por los lados en la calle central, y los filos de la calle empiezan justo donde acaban los de las ramas.
  - Cada trozo se corta exactamente en el canto de su peldaño.
- **Gomaespuma en ángulo recto** (perfil en L) en:
  - los cantos de las losas y las esquinas de la oficina;
  - las jambas de las puertas y los zócalos;
  - cada peldaño de las cuatro escaleras;
  - los tableros de las consolas;
  - los cantos de la corona y del hexágono de la isla.

## Pendiente

- **Llevarlo al juego.** El desgaste es de Cycles. Para el juego hay que hornearlo como en `pilotos/halo_pasillo`: hojas de detalle de pared, suelo y consolas que se repiten. Después hay que exportar con `exportar_puente.py`.
- **El mapa holográfico es fijo.** El juego tendría que generarlo con los datos del sistema y de la galaxia, y animarlo.
- **Las puertas de las etapas están cerradas.** Faltan sus clips de animación y la lógica de autorización.
