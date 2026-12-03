# Interior de las naves (estilo humano)

`construir_interior.py` genera los módulos (puente, tramo, esclusa, ingeniería y las salas junto al pasillo:
camarote, comedor, enfermería y almacén) y es la **única fuente** del interior:

    blender --background --python construir_interior.py -- ..\..\..\game\assets\modelos\interior.gltf interior.blend

Al ejecutarlo escribe tres cosas:

- `game/assets/modelos/interior.gltf` (+ `.bin`): lo que se ve.
- `game/src/InteriorModulos.cpp`: lo que choca y los sitios con nombre de cada módulo. **No se edita a mano.**
  `MakeShipDeck` (OnFoot.cpp) coloca los módulos según la clase de nave y monta la cubierta con estas tablas,
  así que el servidor y las pruebas no necesitan el glTF.
- `interior.blend`, con las cajas de choque en alambre en la colección «choques» (no se exportan).

Se edita el script, no el .blend. Ejes: X = x de la cubierta, Y = z (proa hacia -Y), Z arriba; cada módulo
empieza en Y = 0 y mide 4 m de alto. El juego estira lo que pasa de 3 m hasta el techo de cada clase (las cajas
también). Las piezas «lampara» dan luz. Una lámpara mucho más larga que ancha (una tira) alumbra como
un tubo, igual a todo lo largo; las demás, como un punto.

En el script:

- `solido(p, centro, tamaño)`: caja de choque del módulo `p`, alineada con los ejes. Se pone junto a la pieza
  que se ve. Las paredes, suelos, techos y consolas ya apuntan la suya al crearse.
- `marca(p, nombre, sitio, …)`: `puesto_<asiento>_<Nombre>` (donde se pulsa E), `silla`, `aparecer`, `esclusa`,
  `camara_<k>` y `holograma_<i>` (pantallas vivas del puente).
- `lifted(z, …)` sube o baja también las cajas y las marcas de lo que crea.

Modelado: nada de vigas sueltas que no empalman.

- `tira(...)`: una pieza de una sola malla que sigue una polilínea, con las esquinas redondeadas. Se usa para
  marcos de puerta, la compuerta de la esclusa, cuadernas y el artesonado.
- `enrejado(...)`: marcos a partir de una rejilla de caras, con el modificador de alambre, que une los nudos sin
  costuras. Se usa para el parabrisas, las ventanas del techo y los ventanales del puente.
- `deck_plates(...)`: planchas del suelo en relieve (`PLATE` = 3 cm), con pernos o con chapa estriada donde más
  se pisa. Lo que va sobre el suelo (rejillas, avisos) empieza en `PLATE`.
- `Malla` junta piezas pequeñas (pernos, estrías) en un solo objeto.
- `anillo`, `abrazadera`, `brida`, `pasamuros` y `tuerca`: aros, abrazaderas partidas con sus pernos
  y su placa, uniones atornilladas de tubo, collarines donde un tubo atraviesa el chaflán y cabezas
  hexagonales. Un tubo nunca flota: siempre va sujeto a algo.
- Con bisel, los cantos se redondean (3 segmentos desde 2 cm) y las normales se endurecen.

Materiales: en calidad Alta y Ultra, el juego da a cada material una textura según su **nombre**
(`SurfaceOf` en `game/src/SurfaceMaterials.cpp`):
- pintura satinada: casco, panel, oscuro, válvula, extintor, tecla, blanco, caja, placa, etiqueta y magneto;
- pintura en polvo, más mate y con grano: carcasa y armario;
- metal cepillado: metal, perno, rejilla y cobre;
- chapa del suelo: chapa y suelo;
- goma: negro;
- tejido: tela, almohada y sábana;
- cristal: cristal y vaso.

Lo que brilla por sí mismo va liso. Un material nuevo con otro nombre se clasifica por su metal y su
rugosidad. Las UV no hacen falta: el juego las proyecta en metros.

Para la huida en cápsulas:

- Las piezas con `rompible` en el nombre son objetos sueltos que pueden saltar: planchas altas de las mamparas,
  ventilas, tuberías del techo y puertas de registro.
- Las marcas `explosion_<tipo>_<n>` (chispa, vapor, fuego o cortocircuito) dicen dónde revienta la nave. El
  chorro sale hacia (sin yaw, cos yaw).

Por ahora el juego junta las rompibles con las demás piezas e ignora las marcas de explosión.

Cada facción tendrá su estilo (`ESTILO`, que va en las tablas). Las referencias de otros autores que se miran
para inspirarse no entran en el repositorio: aquí solo hay geometría propia.

Licencia: LICENCIA.txt de `assets/modelos` (CC BY-SA 4.0; el script y el .cpp generado, AGPL).
