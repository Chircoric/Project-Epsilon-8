# Pasillo: prototipo de estilo y piezas modulares

`pasillo_prototipo.blend` es un tramo de pasillo de 12 m, hecho con piezas modulares, para fijar el estilo del interior humano. Se edita a mano.

**Estilo (v2):** pasillo de sección casi circular, inspirado en los pasillos acolchados de la ciencia ficción clásica del cine:

- **Paredes y techo:** cojines color carne suave, con los cantos redondeados como un colchón, un vivo de cuero más oscuro y una pequeña junta entre ellos. El acolchado es parte del realismo del juego: protege a la tripulación de los cambios bruscos de inercia.
- **Estructura:** cuadernas cálidas con su parachoques acolchado, de sección abombada como un cojín (una superelipse barrida a lo largo del arco), sin cantos rectos.
- **Luces:** cálidas, empotradas en el techo y bajo la rejilla.
- **Suelo:** pasarela de goma estriada con canto redondo, y dos franjas de rejilla a los lados sobre una zanja iluminada. Cada tramo de rejilla es una tapa de drenaje: marco de pletina cuadrado alrededor, un asa de levantar en cada extremo y un angular de asiento en la zanja (todo en `mod_rejilla`). Bajo cada cuaderna, la rejilla se corta: el parachoques apoya en una pletina atornillada con junta de goma a los dos lados (`mod_zanja_remate`). El zócalo acaba antes del parachoques, sin tocarlo.
- **Zócalo:** acolchado, con el canto de arriba y las puntas redondeados en un cuarto de círculo de 18 cm (bisel por pesos de arista) y su vivo en la cara de delante.
- **Mantenimiento:** trampillas acolchadas color terracota, con marco, asa, bisagras y rótulo ámbar.
- **Fondo:** mamparo con puerta redondeada y parachoques alrededor.

**Grosor del acolchado (pensado para impactos fuertes):**

- **Cojines de pared:** unos 22,5 cm, 2,5 veces los 9 de antes. Es el valor por defecto de `cojin_curvo` y `cojin_param`. Los cojines planos de las salas tienen 20 cm.
- **Biblioteca `modulos`:** `mod_cojines` y `mod_cojines_mant` se engordaron igual. Sus vivos van pegados a la superficie del cojín ya subdividida.
- **Parachoques de las cuadernas:** pasan de 14,6 a 30 cm de fondo, para que sigan sobresaliendo del cojín. `mod_cuaderna_parachoques` se ha rehecho como un barrido liso de la sección de cojín (superelipse de 35 × 30 cm) por la cara de la cuaderna. La línea está suavizada en la esquina de la pared baja, así que no hace rodilla, y las patas bajan rectas hasta el suelo. La cuaderna de acero no se ha movido. Lo mismo vale para la media cuaderna del cruce, el inglete de la esquina y el dintel del nicho.
- **Aristas del cruce:** su parachoques tiene 20 cm de radio.

Las pruebas al doble, a 2,5 veces y al cuádruple quedan en `pasillo_prototipo_cojines_x2.blend`, `_x25` y `_x4`, como referencia.

El estilo anterior (v1, industrial gris pistola) queda en `pasillo_prototipo_v1.blend`.

## Colecciones

| Colección | Qué es |
|---|---|
| `modulos` | La biblioteca de piezas, de Y = 0 a Y = 2 m, oculta en la vista. Editar una pieza aquí cambia todas sus copias. |
| `pasillo_prototipo` | El tramo montado: copias enlazadas de los módulos cada 2 m. Babor es el mismo módulo espejado (escala X = −1). |
| `choques` | Cajas de choque toscas, en alambre: una por pared, suelo, techo y puerta. No siguen la forma, solo ocupan su sitio, para ahorrar procesador. |

## Piezas (v1; las de la v2 llevan nombres parecidos: `mod_cojines`, `mod_trampilla`, `mod_pasarela`, `mod_rejilla`, `mod_zocalo`, `mod_cuaderna`, `mod_mamparo`...)

- `mod_pared_*`:
  - el casco curvo;
  - los paneles: faldón con lamas, panel enmarcado con rejilla y una caja de mando;
  - el piloto ámbar.
- `mod_canal`, `mod_canal_luz` y `mod_tuberias`: el chaflán de arriba, con su luz y tres tubos.
- `mod_cuaderna` y `mod_cuaderna_platabandas`: el arco que sobresale 0,24 m, con sus placas atornilladas.
- `mod_suelo`, `mod_zanja_rejilla`, `mod_zanja_tubos` y `mod_suelo_luz`: las planchas de la pasarela, la zanja con su rejilla y sus tubos, y la tira de luz del canto.
- `mod_techo_*`: la luz empotrada del canal central.
- `mod_puerta_*`:
  - el marco achaflanado;
  - las franjas de aviso;
  - las hojas entreabiertas;
  - los pistones;
  - el piloto.

## Cómo se hizo

`pasillo_lib.py` tiene las herramientas con las que se modelaron las piezas: perfiles con esquinas redondeadas, chapas con grosor, tubos y materiales de vista previa. Las piezas ya son mallas normales de Blender, así que no hace falta volver a ejecutarlo. Los cantos llevan biseles como modificadores vivos y normales ponderadas.

## Cruce en T

La colección `cruce_t` es el primer módulo hecho a partir del pasillo de referencia. Está pegado al principio del pasillo (y < 0) y lo genera `cruce_t.py`, que se ejecuta dentro de Blender con este archivo abierto. Volver a ejecutarlo rehace la colección y sus cajas de choque.

- **Nudo:** el tubo principal y el ramal (hacia +X, con el eje en y = −2,65) se cortan como dos bóvedas. Cojines, franjas de luz y casco se recortan en la arista donde se cortan.
- **Aristas:** cada una lleva un parachoques redondo que baja hasta el zócalo y sube hasta el techo.
- **Techo:** las aristas se juntan en un medallón acolchado redondo, con un difusor en el centro y un anillo de neón con grapas.
- **Babor:** media cuaderna acolchada en el centro de la pared, que también llega al medallón.
- **Suelo:**
  - pasarela en T, con las estrías del ramal giradas;
  - tapas de drenaje con su zanja y una pletina atornillada en cada esquina;
  - los zócalos doblan las esquinas con el mismo canto redondo, y el vivo sigue la curva.
- **Bocas:** tres cuadernas: la primera del pasillo, una al otro lado (y = −5,55) y la del ramal (x = 2,70). Entre cada boca y la arista quedan unos 40 cm de pared.
- **Tramos de muestra:** uno de pasillo y otro de ramal, copias enlazadas del módulo 0.
- **Colisión:** cajas `choque_cruce_*` en `choques`: suelo, techo, babor, dos trozos de estribor y las dos paredes del ramal.

Las cifras (radio del medallón, separación de las aristas, filas de cojines) están al principio de `cruce_t.py`.

Otros detalles del cruce:

- **Babor:** la media cuaderna tiene volumen, como las del pasillo: estructura de acero de 25 cm (`cruce_media_cuaderna`) y su parachoques.
- **Aristas:** los parachoques empiezan por encima del zócalo, con la punta redonda.
- **Suelo:** la goma va en una pieza por pasillo, con 4 mm de junta entre piezas. El canto de estribor dobla hacia el ramal con una curva, de una pieza (`cruce_cantos_estribor`).
- **Casco:** entra bajo las cuadernas, así que ya no queda rendija.
- **Lámparas:** todas, las del cruce y las de los módulos, llevan un marco de cuatro lados, como las tapas de rejilla. La franja de luz de `mod_luz_techo` acaba dentro del marco (y de 0,323 a 1,927), sin pisar los travesaños de sus extremos, para que no parpadee.

### Puerta: micromódulo `micro_puerta`

Las puertas ya no se colocan a mano. `puerta_t.py` (se ejecuta después de `cruce_t.py`) arma la puerta de doble cara como **micromódulo de 1 m** en la colección `micro_puerta`. Es una biblioteca en el origen, excluida de la vista. Se pone en **cualquier junta entre dos módulos** con una instancia de colección (un vacío con `instance_collection = micro_puerta`), y el módulo de después se aparta 1 m.

Qué lleva el micromódulo, a lo largo de y:

| Tramo | Qué hay |
|---|---|
| 0 a 0,25 | su propia cuaderna, con parachoques |
| 0,6 (centro de las hojas) | el mamparo con la puerta |
| todo el metro | relleno corto: casco, pasarela y zócalo (el módulo 0 encogido) |
| 0,25 a 1 | pletinas atornilladas sobre las zanjas: la rejilla se corta bajo el mamparo, como bajo las cuadernas |

El módulo siguiente pone su cuaderna en y = 1, así que el mamparo queda entre dos cuadernas sin tocarlas.

- **Hojas:** de 22 cm de grueso, con un cristal redondeado en medio de cada una (z de 1,70 a 2,36, por encima del rótulo del bolsillo). En las dos caras, el cristal lleva un marco de goma y, alrededor, un borde blindado: un aro de acero de 5 cm y 2,8 cm de grueso, remachado cada 8 cm (`micro_cristal_blindaje`, `micro_cristal_remaches`).
- **Seguros en las dos caras:** palanca en su bolsillo, lector de manos, piloto de estado, marco acolchado, neón y franjas de aviso. Las piezas de atrás son las de delante giradas 180°.
- **Compartido:** el mamparo, el riel con su sellado y la junta del centro.
- **Palancas:** `micro_palanca_b`, `micro_palanca_e` y sus `*_atras` tienen el origen en el eje.
- **Estado:** el piloto lleva la propiedad `estado`, pero en la biblioteca la comparten todas las instancias. El estado de cada puerta lo lleva el juego, por instancia.
- **Colisión:** las cajas `choque_micro_*` van dentro del micromódulo, así que cada instancia trae las suyas: suelo, hojas (el juego las quita al abrir), jambas y dintel. El juego tiene que leer también las cajas de las instancias.

Instancias en `puertas_t`:

| Instancia | Junta |
|---|---|
| `puerta_pasillo` | y = 2 (los módulos 1 a 5 del pasillo se apartaron 1 m) |
| `puerta_lejos` | y = −8,55, delante de la cuaderna de y = −7,55 |
| `puerta_ramal` | x = 4,70 (el ramal ya no lleva cuaderna al final) |
| `puerta_fondo` | y = 13, al final del pasillo |

La puerta del fondo que estaba hecha a mano ya no se ve. Sus piezas quedan en `puerta_fuente`, excluida de la vista, porque el kit sale de ellas: si se retoca una, hay que volver a ejecutar `puerta_t.py`. El apartado de 1 m del pasillo se hace una sola vez (lo marca la propiedad `micro_puerta_apartado` de la colección). Cámara de prueba: `micro_camara`.

## Esquinas

`esquina.py` genera dos esquinas hacia estribor. Volver a ejecutarlo las rehace, y también hay que ejecutarlo tras cambiar una pieza de `modulos`, porque sus mallas salen de ellas. Para babor, espejar el conjunto entero (escala X = −1).

### Codo redondo (`esquina_codo`, x = −14)

- **Arco:** `codo_arco` es un cuarto de círculo de 5,09 m de radio en el eje, para que mida justo 4 módulos (8 m). Lleva `tilt` de 90° en cada punto: sin él, el modificador Curve cambia X por Z y el pasillo queda tumbado.
- **Módulos doblados:** cada pieza del módulo 0, salvo las cuadernas, va con un modificador Curve (eje +Y). Las piezas de `modulos` tienen pocos vértices a lo largo y se doblarían a trozos rectos, así que el codo usa una copia densa de cada malla (`densa_<malla>`, partida cada 10 cm), compartida por todas sus copias. Por dentro las piezas quedan a un 52 % y por fuera a 1,48 veces.
- **Cuadernas:** también se doblan con el arco. Por fuera, la franja que cada módulo deja para su cuaderna se estira, y una cuaderna recta no la taparía: se vería el casco detrás. Usan la malla original, sin partir, porque son cortas y partidas saldrían estrías. Solo la última, la del tramo recto de después, va recta. Hay un tramo recto a cada lado. Cámara: `codo_camara`.
- **Colisión:** `choque_esquina_codo_*`: suelo, techo y dos paredes por cada metro de arco.

### Esquina en ángulo (`esquina_angulo`, x = −30)

- **Inglete:** los dos pasillos son el módulo 0 cortado por el plano del inglete (x + y = 0), en mallas `inglete_<objeto>`. Cada corte lleva su tapa, para que ninguna pieza se vea hueca.
- **Juntas:** los módulos van desplazados 1,1 m (`DESFASE`), para que ninguna junta caiga en una esquina: caen en y = −3,1, −1,1 y 0,9. En una esquina, la cuaderna del módulo quedaría pegada a la del inglete y solo dejaría trozos recortados. Así todas las cuadernas de los módulos están y solo se cortan arriba, contra la del inglete.
- **Cuaderna del inglete:** de acero, de 25 cm, con su parachoques acolchado. Recorre el inglete desde la arista de dentro, por el techo, hasta el rincón de fuera.
  - Su sección se dobla y abraza las dos paredes: un ala en cada una y, en medio, un chaflán redondo (`seccion()`).
  - En la arista de dentro el chaflán envuelve el canto.
  - En el rincón de fuera las alas empiezan donde se cortan sus caras, más 7 cm de redondo (`REDONDO`).
  - El pie apoya plano en la pletina del suelo.
- **Zócalos:** se cortan en perpendicular a su pared, contra el costado del parachoques. Acaban a 18 cm de la arista de dentro (`ZOC_DENTRO`) y a 57 cm del rincón de fuera (`ZOC_FUERA`).
- **Suelo:** una sola pletina de 62 cm, de pared a pared, al ras del suelo, con una junta de goma al ras a cada lado. Pasarela, cantos, rejillas y zanjas se recortan contra ella: no se monta sobre nada.
- **Cámara:** `ang_camara`.
- **Colisión:** `choque_esquina_ang_*`: suelos, techos, babor, el fondo y los dos trozos de estribor.

## Rampa

La colección `rampa` (x = 14) es un tramo que sube 1,2 m en 8 m, con dos caminos. Lo genera `rampa.py` (se ejecuta después de `esquina.py`, porque reutiliza sus mallas `densa_*`). Volver a ejecutarlo lo rehace.

- **Subida:** `rampa_curva` es el eje del suelo: 2 m de llano, 8 m de subida en coseno (la pendiente empieza y acaba en cero y llega como mucho a 13°) y 2 m de llano. Los seis módulos, cuadernas incluidas, se doblan sobre ella con un modificador Curve, como el codo.
- **Estribor, rampa libre:** es la pasarela doblada, con tiras de goma antideslizante cada 40 cm (`rampa_goma`).
- **Babor, escalera:** 8 peldaños de 15 cm, entre el canto de goma y la barandilla (x de −1,08 a −0,06). Cada peldaño:
  - apoya encima de la pasarela, con la base siguiendo la rampa, sin atravesarla;
  - tiene la huella llana, la tabica vertical y la nariz redondeada;
  - lleva cuatro estrías de goma en la huella y una luz cálida bajo la nariz (`rampa_peldanos_goma`, `rampa_peldanos_luz`).
- **Barandilla central (x = 0):** un pasamanos acolchado de un solo tramo a 95 cm, que baja en curva hasta el suelo en los dos extremos. Va sobre ocho postes, cada uno con su pie redondo atornillado, inclinado con el suelo.
- **Cifras:** `SUBIDA`, `LARGO_SUBIDA`, `N_PELDANOS` y `BARANDA_ALTO`, al principio del script. Cámara: `rampa_camara`.
- **Colisión:** `choque_rampa_*`: suelo, techo y paredes por tramos de 1 m girados con la pendiente, una caja por peldaño y otra para la barandilla.

### Rampa de un piso (`rampa_piso`, x = 42)

`rampa_piso.py` es la misma rampa con otras cifras: sube **4 m**, una cubierta entera (los 3,45 m del pasillo y 0,55 m de estructura entre cubiertas).

- **Largo:** 20 m de subida en planta y 2 m de llano a cada lado, en 12 módulos.
- **Pendiente:** como mucho 0,31 (17°), en el centro.
- **Escalera:** 22 peldaños de 18 cm. Las huellas miden unos 57 cm en el centro y se alargan hacia los extremos.
- **Barandilla:** postes cada 1,2 m más o menos.
- **Cámara:** `rampa_piso_camara`. **Colisión:** `choque_rampa_piso_*`.

`rampa.py` acepta estas cifras: si antes de ejecutarlo se define `PARAMS_RAMPA` (nombre, origen, subida, largo y peldaños), hace otra rampa con su propia colección y sus propias cajas.

## Nicho con consola

La colección `nicho` (x = 28) son tres módulos: uno normal, el del nicho y otro que lo cierra. La genera `nicho.py`, y volver a ejecutarlo la rehace.

- **Hueco:** ocupa el vano entero del módulo, a estribor, entre dos cuadernas que hacen de jambas.
  - Casco, cojines, vivos y zócalo de estribor se cortan detrás de la primera cuaderna (y = 0,15) y por debajo de 2,42 m, y cada corte lleva su tapa. Por encima, la pared sigue.
  - Un dintel acolchado (acero de 25 cm y parachoques, como una cuaderna tumbada) va por la pared de una cuaderna a la otra y tapa el corte de los cojines.
- **Cápsula:** un hueco de esquinas redondeadas (radio 14 cm) con el fondo en x = 2,90: unos 65 cm de fondo a media altura y 1,26 m junto al suelo. De lado va de la cara de acero de una cuaderna a la de la otra (`CAPSULA_Y`), sin rendija. No toca los parachoques, que empiezan 17 cm por delante de la pared. Su borde de delante sigue la curva de la pared, 15 cm por delante de ella, y queda escondido tras el acero de las cuadernas. Lleva suelo de goma estriada y, en el techo, una lámpara con marco de cuatro lados y una luz real cálida.
- **Consola**, como la de un ecógrafo:
  - **Pupitre:** redondeado, con la tapa inclinada hacia el pasillo. Los dos costados llevan el perfil entero, con rebaje para los pies; en medio solo está la tapa, y debajo queda el hueco de mantenimiento.
  - **Mandos de la tapa,** sobre una bandeja de plástico claro:
    - un teclado retroiluminado de 6 × 11 teclas;
    - una bola de seguimiento con su aro y ocho botones alrededor;
    - una fila de siete mandos giratorios;
    - ocho deslizadores en columna;
    - catorce botones en la nariz, algunos con luz.

    Encima de los mandos va la pantalla táctil, con su marco.
  - **Mantenimiento:** una trampilla terracota con marco, rejilla de ocho lamas, bisagras, tornillos de cuarto de vuelta y rótulo, con un zócalo oscuro debajo. Entre las lamas se ve el equipo, todo cableado y montado en un bastidor de acero (`nicho_rack`), así que nada flota. El bastidor tiene cuatro postes con pies atornillados al suelo, travesaños arriba, una placa trasera y dos bandejas atornilladas a los postes: una abajo, con labio, y otra a media altura para el audio. El equipo:
    - el PC, a la izquierda, sobre la bandeja de abajo y sujeto con dos flejes atornillados: carcasa de torre redondeada, con rejilla, bahía y piloto, y tres cables que suben a la tapa;
    - el disipador, en medio: base atornillada a la placa trasera del bastidor, aletas de 3 mm y tubos de calor de cobre hasta el PC;
    - la fuente de alimentación, a la derecha y abajo, con su ventilador de rejilla redonda, interruptor y piloto;
    - la caja de audio, en la bandeja de en medio, encima de la fuente, con cuatro mandos, tres conectores y un vúmetro de luces.
  - **Pantallas:** la táctil (`nicho_pantalla`) y la del fondo (`nicho_pantalla_fondo`) usan `pantalla_consola`, un cristal oscuro con brillo ámbar.
    - Cada una tiene una capa UV `pantalla` de 0 a 1, para que el juego ponga encima una imagen o un gif.
    - Cada una lleva tres propiedades que lee el juego: `pantalla_id` (`consola_tactil` o `consola_fondo`), `pantalla_gif` (la ruta del gif; vacía, solo el brillo) y `pantalla_anima`.
    - El juego tiene que congelar el gif cuando la opción gráfica de pantallas animadas esté desactivada. Esa opción del menú gráfico y su valor por calidad gráfica todavía no existen en el código.
- **Cifras:** `Z_DINTEL`, `FONDO_X` y `R_CAPSULA`, al principio del script. Cámara: `nicho_camara`.
- **Colisión:** `choque_nicho_*`: suelo, techo, fondo, los dos lados y la consola.

## Esclusa: micromódulo `micro_esclusa`

`esclusa.py` arma la esclusa como micromódulo, igual que la puerta: una biblioteca en el origen, excluida de la vista, que se pone en cualquier junta entre dos módulos con una instancia de colección. El módulo de después se aparta **3,93 m**. Hay una instancia de muestra en la colección `esclusa` (x = 56), entre dos módulos normales. Volver a ejecutar el script rehace las dos colecciones.

| Tramo (y) | Qué hay |
|---|---|
| 0 a 0,25 | su propia cuaderna |
| 0,30 a 0,90 | el mamparo exterior, con su puerta en la cara de la cámara |
| 1,25 a 3,25 | la cámara: un módulo entero |
| 3,27 a 3,87 | el mamparo interior, con su puerta en la cara de la cámara |

- **Mamparos de 60 cm:** dos chapas que llenan la sección. Entre ellas, el hueco cuadrado (1,5 × 2,0 m, esquinas de 10 cm, brazola de 20 cm) va forrado como un túnel. En la cara de fuera llevan un marco de acero, franjas de aviso y un panel (manómetro, ciclo, parada y piloto con la propiedad `estado`).
- **Puerta: dos hojas que se abren desde el centro,** en la cara de la cámara. Cada pieza tiene una función y está unida a la siguiente:
  - **Hojas** (`esclusa_hoja_<mamparo>_b` y `_e`): de 16 cm, con nervios, franjas de aviso en el canto del centro y un talón arriba en el centro. Llevan una mirilla con borde blindado en las dos caras: un marco grueso de cuatro piezas, remachado alrededor. Pisan 8 cm el marco del hueco y apoyan en una **junta de goma** alrededor de él.
  - **Carros:** cada hoja cuelga de dos. Cada carro es una placa atornillada a la hoja con dos ruedas, una sobre el **riel** y otra debajo. El riel va en la cara de una **viga** atornillada al mamparo.
  - **Tracción:** una **correa dentada** va entre dos **ruedas dentadas**. La de estribor la mueve el **motor** a través de una reductora: el piñón del motor engrana con una rueda grande montada en el mismo eje que la polea. El motor descansa en su bancada sobre tres columnas. El carro de dentro de cada hoja va enganchado con una **brida** a un tramo distinto de la correa (babor al de atrás, estribor al de delante), así que las dos hojas se separan a la vez. Cada una corre 0,80 m.
  - **Juntas:** cada hoja lleva una junta de goma de 6 mm en todo su contorno, también en el canto del centro, donde se cierran una contra otra.
  - **Refuerzos:** seis cartelas atornilladas bajo la viga, placas gruesas en sus extremos, nervios verticales en los cantos de fuera de cada hoja y filas de tornillos en los nervios horizontales. En la cara de fuera, el marco lleva escuadras remachadas en las cuatro esquinas.
  - **Cerrojo:** un **cilindro hidráulico** con dos puertos en su costado (bloque, tuerca y espiga), donde acaban los latiguillos, vertical, sujeto a la viga, baja una **cuña** sobre los dos talones y bloquea juntas las hojas cerradas.
  - **Hidráulica:** una **unidad hidráulica** atornillada al mamparo alimenta el cilindro con dos latiguillos. Lleva el depósito con dos abrazaderas, una tapa atornillada, una placa de servicio con nervios, un prensaestopas en cada salida de latiguillo o cable, un piloto y una micro pantalla (`pantalla_id` = `esclusa_hidraulica`, con UV para gif).
  - **Control:** la pantalla de estado, el controlador, está cableada al motor y a la unidad hidráulica.
  - **Abajo:** un **canal guía** con un **riel** dentro. Va sobre cuatro patas atornilladas a la pasarela, para pasar por encima del canto de goma del suelo sin tocarlo. Cada hoja corre sobre él con dos ruedas de garganta, cada una en su horquilla atornillada bajo la hoja.
  - El origen de cada hoja está en su centro, con la propiedad `desliza`: los metros que corre en X al abrirse (negativo la de babor). Los carros, las ruedas y la mirilla son hijos de la hoja.
- **Rejillas hexagonales:** en las dos paredes de la cámara (`esclusa_rejilla_e`, `esclusa_rejilla_b`). Son las que absorben y presurizan el aire. Cada una ocupa 1,10 × 1,35 m y está dividida en tres paneles. Cada panel tiene un marco de cuatro piezas atornillado (dos largueros y dos travesaños), y las celdas, de 1,8 cm, acaban 1 cm bajo él. Entre panel y panel hay un montante, y arriba y abajo un travesaño de base de lado a lado (`esclusa_rejilla_marcos_*`). Los paneles entran 1 cm bajo el marco acolchado, así que no queda rendija. En la cámara, los cojines de las dos paredes se rehacen alrededor de la rejilla (`cojines_camara()`, con `cojin_curvo`): las filas que la cruzan se parten en una tira a cada lado y cada cojín es entero, con su vivo cuadrado. La rejilla va de −20° a 21° sobre la pared (`REJILLA_TH`). Todo sigue la curva de la pared. Detrás hay un pleno que brilla, y un marco acolchado tapa el corte de casco y cojines.
- **Pantalla de estado:** sobre cada puerta, en la cara de la cámara, con capa UV `pantalla` y las propiedades `pantalla_id` (`esclusa_estado`), `pantalla_gif` y `pantalla_anima`. Al lado lleva una baliza ámbar.
- **Colisión:** las cajas `choque_esclusa_*` van dentro del micromódulo: suelo, techo, paredes, y en cada mamparo la brazola, las jambas, el dintel y las dos hojas. El juego quita las cajas de las hojas al abrirlas.
- **Cifras:** `LARGO`, `MAMPAROS`, `HUECO`, `DESLIZA`, `REJILLA_Y` y `REJILLA_Z`, al principio del script. Cámara: `esclusa_camara_vista`.

## Salas: `sala_lib.py`

Herramientas comunes de las salas (enfermería, zona de descanso, sala recreativa), con la misma forma que el apartamento tipo: muros con vanos redondeados y marco acolchado, cojines planos con vivo que saltan los muebles, zócalo, cornisa de luz cálida, puerta corredera de bolsillo con lector y piloto `estado`, y cajas de choque. Cada sala la carga con `exec`, después de `pasillo_lib.py`, y antes define `COL`, `ORIGEN`, `PREFIJO`, `ALTO`, `Z_COJIN` y `Z_CORNISA`.

- **Puerta de bolsillo:** el muro con `bolsillo` son dos pieles con una cavidad de 6 cm donde corre la hoja. Lleva una tapa en la jamba de cierre y cepillos de goma en los labios de la cavidad. La hoja tiene el origen en su centro y la propiedad `desliza`.

## Hospital modular

`hospital.py` arma el hospital como seis módulos que se enganchan a los pasillos, cada uno en su colección, en fila a partir de x = 150. Reutiliza las piezas de `enfermeria.py`, que se carga con `SOLO_HERRAMIENTAS` y ya no construye la sala suelta, y las de `sala_lib.py`. Volver a ejecutarlo rehace los cuatro.

- **Carcasa común:** sala de 8 × 7 m con el techo a 3,6 m y tres filas de cojines.
  - La entrada es una **boca con la sección exacta del pasillo**, en el muro de y = 0, con su aro acolchado sobre zapatas.
  - Por fuera empieza un tramo de pasillo (copia girada del módulo 0), con su cuaderna contra el muro. Así el módulo se engancha al final de cualquier pasillo o en una boca de las plazas.
  - Lleva cornisa de luz cálida y cajas de choque para jambas, dintel, muros, suelo, techo y cada mueble.

| Colección | x | Qué hay |
|---|---|---|
| `hosp_camillas` | 150 | tres camillas completas (monitor, panel de gases, cortina en U, luz fría de examen), tres armarios de suministros con la cruz verde, lavabo clínico |
| `hosp_diagnostico` | 162 | tomógrafo (TAC) de `maquinas_hospital.py`: gantry en tres cuerpos con juntas, embellecedor del túnel, pilotos, mandos con pantalla (`hospital_tac`, `hospital_tac_mando`), rejillas; camilla con pedestal, fuelle, franja gris, rieles y tablero móvil; inyector de contraste sobre pie de ruedas (`hospital_inyector`). Puesto de control (`hospital_diagnostico`) |
| `hosp_espera` | 174 | mostrador de recepción curvo, dos filas de cinco asientos acolchados sobre viga y patas, tres jardineras con plantas, pantalla de turnos (`hospital_turnos`); en el fondo del triaje, una segunda boca de pasillo (`carcasa(..., boca_fondo=-1.0)`, centrada en x = −1) con su aro, sus zapatas y un tramo de pasillo por fuera |
| `hosp_farmacia` | 186 | dos estanterías dobles y una contra el fondo con cajas de colores, dos neveras de fármacos con puerta de cristal y luz fría, mostrador con ventanilla |
| `hosp_pabellon` | 198 | zona de camillas: seis camillas completas, tres a cada lado (las de estribor son las de babor espejadas), con un pasillo de 3,3 m en medio |
| `hosp_cirugia` | 210 | quirófano: mesa quirúrgica de acero en tres tramos con colchón verde y apoyabrazos; dos lámparas de cúpula sobre un brazo colgado del techo, con su luz; máquina de anestesia sobre carro con monitor, tres botellas de gases y circuito hasta la mesa; dos mesas de instrumental de acero con bandejas; pantalla mural (`hospital_quirofano`); lavabo quirúrgico doble |
| `hosp_rayos` | 222 | partida por un muro plomado en y = 1,9: delante, sala de control (entrada del pasillo, mesa de mando bajo una ventana de vidrio plomado con marco de plomo, monitor `hospital_rayos_control`, generador y silla); detrás, la sala del equipo. Puerta corredera plomada, símbolos de radiación en las dos caras, rótulo y piloto rojo de disparo (`estado`). Equipo de `maquinas_hospital.py`: mesa de caja blanca con zócalo gris, juntas, botón rojo y avisos; columna portatubos sobre carril de suelo con brazo, tubo y colimador con pantalla (`hospital_rayos_colimador`) y asas; bucky mural de pie con detector, asas y barra de agarre |

Cámaras: `hcam_camara`, `hdia_camara`, `hesp_camara`, `hfar_camara`, `hpab_camara` y `hcir_camara`.

### Detalle del hospital (`hospital_detalle.py`)

`hospital.py` carga `hospital_detalle.py` justo después de `enfermeria.py`. Este archivo no se ejecuta solo.

- **Etiquetas:** `texturas/etiquetas_hospital.png` (2048 × 2048) se dibuja dentro de Blender con la fuente propia Epsilon Basics y contiene:
  - 24 etiquetas de fármacos con nombres inventados al azar (sílabas combinadas, semilla fija), dosis, forma, lote y código de barras;
  - 12 etiquetas de cajas de almacén;
  - los rótulos RAYOS X, QUIRÓFANO, ENFERMERÍA y TRIAJE.

  Se rehace si falta el archivo o si antes se define `REHACER_ETIQUETAS`. Lleva la misma licencia que los modelos.
- **Frascos de torno:** bote de pastillas, vial con cápsula, jarabe de vidrio ámbar y tarro, cada uno con su tapa y una etiqueta envolvente mapeada a una celda del atlas.
- **Sujeciones contra la inercia:**
  - los frascos van en collarines soldados a una pletina;
  - las baldas llevan una barandilla de tubo en cada cara;
  - las cajas, una cinta elástica roja enganchada a los costados.
- **Diagnóstico** (`hdia_`):
  - **Tomógrafo** (`tac()`): gantry redondeado con túnel de 0,40 m de radio, aro de luz, paneles de mandos, pantalla (`hospital_tac`) y láser de centrado.
  - **Camilla del tomógrafo:** pie, columna de fuelle, cuna con dos rieles y tablero de fibra (`hdia_tac_tablero`), con el colchón y las cinchas como hijos. El tablero tiene `desliza` = 1,3 m y la acción `tac_camilla_entra`: entra en el túnel entre los fotogramas 20 y 110 y vuelve en el 260. El juego la lanza cuando hay alguien tumbado.
  - **Sala de rayos X** en la esquina de delante a estribor (con `propia=True`, sola en `hosp_rayos`, sin tabiques ni percha):
    - tabiques de 3,28 m con falso techo y puerta de bolsillo, con rótulo luminoso;
    - mesa, tubo en rieles de techo con columna telescópica y colimador iluminado;
    - bucky de pared, percha con dos delantales plomados y mando de disparo fuera (`hospital_rayos`).
- **Espera** (`hesp_`):
  - Un tabique en y = 4,4 la parte en espera pública y triaje, con puerta de bolsillo entre las dos. El fondo tiene otra puerta de bolsillo (`hesp_puerta_enfermeria_hoja`) para llevar al paciente a la enfermería.
  - En la espera: asientos, recepción recta, máquina expendedora con espirales y productos detrás del cristal, dos papeleras de pedal, seis jardineras y dos macetas altas.
  - En el triaje: camilla de exploración, escritorio y silla.
- **Almacén** (`hfar_`): estanterías con sujeciones (las baldas alternan cajas y frascos). Pilas de cajas de plástico con tapa y etiqueta, sujetas por un bastidor de postes y barras atornillado al suelo y a la pared.
- **Quirófano** (`hcir_`):
  - **Tabique y antequirófano:** tabique en y = 2 con puertas dobles de vaivén (ojo de buey, placa de empuje, zócalo de acero). Cada hoja tiene el origen en sus bisagras y la propiedad `gira`. Delante queda el antequirófano: lavabo quirúrgico, autoclave, mesa de lavado y armario de acero.
  - **Robot quirúrgico** junto a la mesa: pie, base, brazo, antebrazo y herramienta, encadenados y cada uno con el origen en su articulación y la propiedad `eje`.
  - **Consola del cirujano:** visor bajo una capucha, mandos de mano, pedales, asiento y pantalla (`quirofano_robot`).
  - **Mesas:** de Mayo sobre los pies de la mesa, auxiliar grande y de lavado, todas con instrumental (bisturíes, pinzas, tijeras, separadores); también las dos mesas que ya había.
  - **Armario de acero** con frascos al fondo.
- **Camillas** (`camillas()` de `enfermeria.py`, en `hcam_` y `hpab_`):
  - ruedas giratorias con horquilla y pedal de freno;
  - colchón en dos tramos, con el respaldo levantado 30° sobre su placa y pistón;
  - cabecero, y piecero con asa y portapapeles;
  - gotero con bolsa de suero y vía hasta el colchón;
  - mando colgado de la barandilla y caudalímetro de oxígeno en el panel.
- Camillas (segunda versión), como una cama hospitalaria articulada:
  - chasis carenado sobre cuatro ruedas de 125 mm con horquilla y caja giratoria, y freno central con barra y pedales;
  - dos columnas telescópicas bajo un bastidor de largueros y travesaños con topes de goma en las esquinas;
  - somier en dos tramos: respaldo a 30° con su pistón;
  - colchón de 14 cm en dos bloques con vivo cosido, almohada y manta doblada a los pies;
  - cabecero y piecero moldeados con asidero, encajados en casquillos;
  - barandillas partidas: las de cabeza giran con el respaldo; la de pies de estribor lleva los mandos de enfermería.
- Boca de las salas: los cojines junto al aro recortan su canto siguiendo la curva del tubo (`cojin_plano(..., f0, f1)`
  y el sexto campo de `CARAS` en `sala_lib.cojines`), y la cornisa se abre sobre el aro y remata cada extremo
  menguando hasta el muro (`cornisa(..., hueco_boca)`).

`maquinas_hospital.py` (lo carga `hospital.py`) sustituye `tac()` y `sala_rayos_equipo()` de `hospital_detalle.py`. Las carcasas van en paneles separados por juntas de 6 mm con un fondo oscuro (`junta_oscura`) detrás, para que las líneas salgan en el horneado como geometría.

## Cafeteria

`cafeteria.py` (coleccion `cafeteria`, x = 290): cafeteria publica de 50 x 50 m con el techo a 6 m. Usa la carcasa de las salas del hospital (carga `hospital.py` con `SOLO_HOSPITAL`, que no rehace el hospital), con cuatro bocas de pasillo (`carcasa_cuatro_bocas`): centro de la entrada, fondo en x = -1,3 (`BOCA_FONDO`, entre el segundo y el tercer quiosco) y los dos costados en y = 25 (`boca_lado` arma la boca como la de la entrada y la gira 90 grados). La cornisa sube a 4,4 m para pasar por encima de los aros. Hay paso libre entre las mesas hacia cada boca.

- Cuatro quioscos contra el fondo (`KIOSCOS`). Cada uno lleva barra con frente acolchado en puertas con manija de acero, dos expendedoras gratuitas de raciones de pie en el suelo, con la espalda contra la pared del fondo a los lados de la barra trasera (1,15 x 0,78 x 2,15 m; latas a la izquierda y sobres a la derecha, salvo junto a la boca del fondo, donde las dos van del mismo lado, `maquinas_x`; los cojines del muro se quitan tras la barra trasera y las expendedoras, `huecos_fondo`). Cada una tiene seis menus de `MENUS_RACION`, va forrada de placas atornilladas con su junta en el frente y los costados, y lleva franja de colores, pantalla del juego `cafeteria_raciones` donde el juego pinta la carta, teclado de 1 a 9 con borrar (C), retroceso (<) y aceptar (OK), y abajo una banda transportadora que sale del hueco atravesando una cortina de lamas de plomo hasta una bandeja con rieles y tope, que queda vacia: el juego saca la racion de tamano MRE al pedirla en el vacio `*_entrega` (con `expende` y `catalogo`), barra trasera con cafetera de tres grupos, molinillo y tarros de especias (`ESPECIAS`) sujetos por dos aros de goma con brazo a la pared, encimeras con un perfil de goma negra en U que abraza el canto (`canto_goma`: por todo el contorno en la delantera, por delante y los extremos en la trasera y el dispensador), el mismo perfil en la balda, en el calientatazas, la bandeja de goteo y la base del molinillo de la cafetera, en los pozos y el hueco de cubiertos del dispensador (`hueco=True`), tazas huecas con fondo, y cantos de goma y en la bandeja de las expendedoras, tres pantallas de menu (`cafeteria_menu`) con marco forrado de goma por el canto y tres lamparas colgadas sobre la barra delantera, que esta 0,9 m mas hacia el comedor que al principio para dejar 1,4 m de paso.
- Detalle de la barra: paneles con junta en la pared detras de la barra trasera; cafetera con calientatazas y barandilla (sin tazas: salen del dispensador), gabinete trasero de cuatro puertas con manija vertical, bandeja de goteo con rejilla, tres grupos con portafiltro, picos y botonera (sin nada servido: comer y beber sera una mecanica del juego), dos manometros y dos lancetas de vapor; molinillo de espresso a demanda: bandeja de posos con rejilla, cuerpo negro con tapa de acero, rejillas de ventilacion, pantalla y tres botones, tobogan de salida, horquilla forrada de goma con un portafiltro vacio apoyado, camara de muelas con anillo de ajuste moleteado e indicador, compuerta y tolva de cristal pequena con granos y tapa con pomo. Mueble dispensador en la barra trasera (`dispensador`): pozos de platos, tazas y vasos con muelle que sube la pila al coger la pieza de arriba, boca de devolucion de trastes sucios con labio de goma y rejilla inclinada (`devolucion_rejilla`, `devolucion` = 1), y detras de los pozos un dispensador de cubiertos plano y opaco de tres columnas (tenedor, cuchillo, cuchara); cada una ensena su cubierto en el frente y deja uno con su forma en la bandejita, con boton y boca. Las piezas de arriba son objetos `dispensador_<tipo>_arriba` con `dispensador` (tipo) y `repone` = 1 para que el juego saque otra. Lamparas con foco (luz dirigida), bombilla y portalamparas, y base de metal atornillada a un taco de goma que atraviesa los cojines del techo.
- Nueve pilares acolchados de arriba abajo (`PILARES`): pie de cojin, cinco cojines redondos separados por rollos de cuero y capitel acolchado. El nucleo de acero queda dentro y no se ve.
- Pared acolchada hasta el techo (`pared_alta`): una fila por encima de los aros que se aparta de las bocas, otra hasta la cornisa y dos entre la cornisa y el techo. Techo de cojines de 2,5 m en rejilla centrada en los pilares (`techo_acolchado`).
- Pasamanos de goma por si falla la gravedad (`pasamanos`): postes del suelo al techo cada 3 m y dos barras por encima de la cabeza (2,2 y 3,0 m), por el pasillo central de la entrada al fondo y por un pasillo transversal en y = 25 hacia las bocas de los costados (sin mesas en esa franja).
- Redes de cuerda horizontales (`redes_cuerda`), paralelas al suelo y al techo, a 3,0 m (la barra de arriba de los pasamanos), por toda la sala menos la zona de los quioscos (y > 46,8, donde cuelgan las lamparas). Hay panos en el pasillo central, en el transversal y en los cuatro cuadrantes de mesas, hasta 40 cm de los muros. Los bordes que dan a una barra se atan a ella con ataduras de cuerda cada 45 cm, que abrazan la relinga y la barra, salvo donde pasa un poste. Los demas bordes (junto a los muros y delante de los quioscos) cuelgan del techo con tirantes de cuerda cada 1,5 m, con placa de anclaje de metal. Los panos grandes llevan ademas tirantes cada 4,5 m, atados a un nudo de la malla. La malla es en rombo de 25 cm, y alrededor de los pilares se abre con su relinga.
  - **Redes deformables:** para la mecanica de movimiento por impactos, el juego tiene que simularlas como cuerdas que ceden al chocar un jugador. El script escribe `cafeteria_redes.json`, en coordenadas de la sala (x = 290). Lleva la altura, el paso de la malla, el radio de la cuerda, cada pano con su rectangulo, sus bordes (`barra` = atado a la barra, `techo` = colgado) y sus agujeros, los tirantes al techo y unas cifras fisicas iniciales para probar: masa 0,03 kg/m, rigidez 4000 N/m, amortiguacion 0,08 y estiramiento maximo del 15 %. El objeto `caf_redes_cuerda` lleva `deformable` = 1 y `datos_red`. La malla de Blender es la de reposo; el juego debe generar su propia malla de nudos desde el JSON.
- Unas 115 mesas redondas en rejilla de 3,5 m, cada una con cuatro sillas y canto de cuero en el tablero, a los lados de un pasillo central flanqueado por jardineras.
- Macetas huecas de tres tipos (jardinera cuadrada, maceta alta de terracota sobre plato de metal, cuenco bajo), con la tierra hundida e irregular, con terrones. Llevan cuatro plantas con tallo: roseta de hojas anchas, ficus con tronco y ramas, lengua de suegra variegada y palmera areca de seis tallos. Se alternan maceta y planta para que no se repitan seguidas.
- Luz: 25 paneles hacia abajo, bajo los cojines del techo, y 25 hacia el techo, sin sombras, porque Eevee no da abasto con tantas.

### Animaciones de las maquinas (`cafeteria_anim.py`)

`cafeteria.py` lo ejecuta al final. Separa en objetos propios las piezas que se mueven, con el pivote donde giran o se apoyan: lamas de la cortina (`*_lama_NN`), pila, plataforma y muelle de cada pozo (`dispensador_<tipo>_pila`, `_plataforma`, `_muelle`), un cubierto por columna (`dispensador_<cubierto>_arriba`, con `dispensador` y `repone`) y su boton. Cada maquina tiene un clip en una pista NLA con su nombre (por quiosco, `caf_kN_...`), a 30 fps:

| Clip | Que pasa | Duracion |
|---|---|---|
| `expendedora_<tipo>_entregar` | La racion avanza por la banda a 0,25 m/s, levanta las lamas de plomo que toca (las de al lado se mueven un poco), que se balancean al volver, y queda en la bandeja | ~1,9 s |
| `molinillo_moler` | Cae el chorro de molido al portafiltro y crece el monton; al final se corta | 2,3 s |
| `cafetera_g<n>_extraer` | En el grupo n, la taza ya puesta se llena con dos chorros desde los picos, hasta la crema | 3,3 s |
| `dispensador_<tipo>_reponer` | Al coger la pieza de arriba, el muelle sube pila y plataforma un paso (22 mm platos y vasos, 65 mm tazas), con un pequeno rebote | 0,7 s |
| `dispensador_<cubierto>_dispensar` | Se hunde el boton y el cubierto sale por la boca y cae a la bandejita | 0,65 s |

Las pistas estan silenciadas para que la escena muestre el reposo; el exportador glTF en modo pistas NLA las activa una a una y saca una animacion por pista. Las piezas que solo existen durante el clip (racion, taza, cafe, molido y chorros) llevan `plantilla` = 1 y escala 0 en reposo; al terminar, el juego pone el objeto de verdad en su lugar.

## Zonas de elevadores (`elevadores.py`)

El script arma dos variantes (`VARIANTES`), cada una en su coleccion, con el mismo vestibulo:

| Variante | Coleccion y prefijo | x | Destinos | Cabina | Puerta | Rotulo |
|---|---|---|---|---|---|---|
| Residencial | `elevadores`, `elev_` | 400 | Eje y Anillo | 1,9 x 1,8 m, lambris de listones de bambu barnizado hasta 1,25 m y cojines encima | 1,4 m | ELEVADORES - RESIDENCIAL |
| Central (entre niveles de la zona central) | `elevadores_central`, `elevc_` | 430 | Nivel 1 a 4 | 2,3 x 2,1 m, toda acolchada | 1,7 m | ELEVADORES - NIVELES |

El vacio de cada cabina lleva `variante`, y `parada` empieza en el primer destino. En las dos, el pasamanos tiene esquinas redondeadas propias, y sus cinco soportes van del eje del tubo a la cara de la pared (bambu o cojin), con una roseta contra ella.

Vestibulo de 14 x 9 m con el techo a 3,6 m y cuatro elevadores. Usa la carcasa de las salas del hospital (carga `hospital.py` con `SOLO_HOSPITAL`): boca de pasillo en el muro de y = 0 con su tramo de pasillo fuera, muros y cojines, cornisa de luz y dos luces mas a los lados. Volver a ejecutarlo lo rehace.

- **Elevadores** en x = -4,8, -1,6, 1,6 y 4,8 (`ELEVADORES`), en el muro del fondo, con vanos de 1,4 x 2,4 m. Por el lado del vestibulo, cada uno tiene:
  - marco de acero con canto de goma y umbral con ranura;
  - dos hojas de rellano que se abren desde el centro por detras del muro (`elev_elevador_N_hoja_b` y `_e`, con `desliza` y `sentido`);
  - numero encima, pantalla de piso (`elevador_N`) con flechas ambar de subida y bajada;
  - botonera de llamada con dos botones y piloto `estado`;
  - franja de luz en el suelo delante.
- **Hueco** detras del muro: paredes de obra, guias de acero en T con escuadras y foso. Se prolonga 3 m por arriba y por abajo.
- **Cabina** de 1,9 x 1,8 m y 2,7 m de alto. Cuelga del vacio `elev_elevador_N` (`elevador`, `destinos` = "Eje,Anillo", `parada`), para que el juego la mueva entera con sus luces. Lleva:
  - cojines en dos filas con zocalo;
  - suelo de goma estriada;
  - pasamanos de goma en tres lados;
  - panel de luz en el techo y luz real;
  - botonera junto a la boca con pantalla (`elevador_N_cabina`), un boton por destino con rotulo, y abrir y cerrar.
  Sus cajas de choque (`choque_elev_elevador_N_cabina_*`) son las que el juego tiene que mover con ella.
- **Vestibulo:** techo de cojines de 2,5 m con tiras de 1,25 m junto a los muros (las luces quedan debajo), banco redondo acolchado alrededor de una columna forrada de aros de cojin con vivo y capitel de metal, con la pantalla de destinos (`elevadores_destinos`) por los dos lados, y el rotulo ELEVADORES entre los cojines y la cornisa del muro del fondo.
- **Puertas de la cabina:** son telescopicas, dos hojas por lado (`elevador_N_cabina_hoja_<b|e>_<rapida|lenta>`, con `desliza` y `sentido`) y cuelgan de la cabina. La rapida, junto al centro, corre AP; la lenta, la mitad. Abiertas quedan apiladas dentro del hueco. Llevan dintel con carril y umbral propio. Para dejarles sitio, la cabina empieza 16 cm detras del muro (`Y_CAB`). Las paredes del hueco empiezan 5 cm detras, y por delante corren las hojas del rellano.
- **Animaciones** (pistas NLA silenciadas, como las de la cafeteria, con `clip` de `cafeteria_anim.py`), a 30 fps:
  - `<prefijo>elevador_N_abrir` y `_cerrar` (0,8 s): mueven a la vez las hojas del rellano y las de la cabina.
  - `_llegar` (2 s): la cabina baja 1,5 m frenando hasta la parada. El resto del viaje lo lleva el juego, que mueve el vacio.

## Puerta de mantenimiento

`mantenimiento.py` crea el micromodulo `micro_mantenimiento` (1 m, como `micro_puerta`, y con sus mismas piezas de marco, casco, riel y neones) y la instancia de muestra `puerta_mantenimiento` en x = 246. La hoja no se abre (`bloqueada` = 1, piloto `estado` = 2): ventana tapiada con chapa remachada, franja de aviso amarilla y negra, senal de prohibido el paso, dos barras de cierre de jamba a jamba con candado y teclado con piloto rojo, en las dos caras.

## Plaza (nexo)

La colección `plaza` (x = 104) es el nexo que reparte a ocho pasillos, para entrar a varios cuartos de forma más abierta. La genera `plaza.py` (usa `sala_lib.py`), y volver a ejecutarlo la rehace.

- **Planta:** octogonal, de 6,3 m de apotema: unos 130 m², como dos salas. El techo está a 4,4 m.
- **Ocho bocas,** una por lado, con la sección del pasillo. Los muros llevan el hueco exacto y se juntan en inglete, sin cruzarse. Alrededor de cada boca hay un aro acolchado sobre dos zapatas.
- **Pasillos:** detrás de cada boca empieza un tramo de pasillo (copias enlazadas del módulo 0, cada 45°), con su cuaderna justo en la cara de fuera del muro y su luz de prueba.
- **Esquinas:** una pilastra acolchada con base y capitel tapa la junta de cada dos muros. Encima de cada boca hay dos paneles acolchados.
- **Centro:** dos pilares redondos (x = ±2,25), acolchados con dos filas de ocho cojines con vivo entre dos aros de acero, y con capitel abocinado. Cada uno sale de una jardinera redonda con borde acolchado, tierra y doce plantas modeladas aquí, con tallos y hojas arqueadas en dos verdes.
- **Bancos:** alrededor de cada jardinera, en dos tramos curvos, con paso hacia el otro pilar y hacia fuera. Llevan asiento y respaldo acolchados, contra la jardinera, y bastidor con patas y escuadras de acero.
- **Techo:** cornisa con franja de luz cálida por todo el perímetro, y un anillo de neón de 3,6 m de radio colgado con doce colgantes, cada uno con su roseta plana pegada al techo (en el hueco entre las dos coronas de cojines), un collar y cuatro tornillos de cabeza abombada. La plaza rectangular lleva las mismas. En el suelo, un anillo de goma.
  - **Cono recortado** en el centro, como el medallón del cruce. La losa del techo se abre en un hueco de 1,5 m de radio, con un collar acolchado en el borde, y desde ahí sube un cono truncado hasta 5,1 m (radio 0,75 arriba), forrado con doce cojines. Arriba lo cierra un medallón de seis cojines, con un difusor en el centro, un anillo de neón con grapas y su luz.
  - **Cojines del techo,** en dos coronas: una entre el cono y el neón, que se aparta de los capiteles y pasa por fuera de ellos, y otra de dieciséis cojines entre el neón y la cornisa. Todos con vivo.
- **Colisión:** `choque_plaza_*`: las dos jambas y el dintel de cada muro, suelo, techo, pilares con su jardinera y bancos.
- Cámara: `plaza_camara`.

### Plaza rectangular (`plaza_rect`, x = 126)

`plaza_rect.py` es la misma plaza con planta rectangular, de 15 × 9,6 m (unos 144 m²). Carga `plaza.py` sin construir la octogonal (`SOLO_HERRAMIENTAS`) y reutiliza sus pilares, jardineras, bancos y su techo con el cono.

- **Bocas:** seis, dos en cada lado largo (x = −4,8 y 4,8) y una en cada lado corto. En el centro de los lados largos no hay boca, para que las salas encajen mejor al lado. Cada una va en un panel de muro de 4,8 m con su hueco, su aro acolchado y dos cojines encima. Entre panel y panel hay muro liso, y detrás de cada boca empieza un tramo de pasillo.
- **Pilastras acolchadas:** en las cuatro esquinas y entre los paneles de los lados largos.
- **Pilares:** en x = ±2,6.
- **Techo:** la corona de fuera llega hasta 4,55 m, y en los dos extremos hay seis cojines rectangulares. La cornisa sigue el rectángulo.
- **Colisión:** cajas `choque_plazar_*`. Cámara: `plazar_camara`.

## Pendiente, si el estilo gusta

1. **Hornear:** sacar una versión ligera de cada pieza y hornear en texturas el relieve fino (mapa de normales, oclusión y desgaste), para que corra con pocos polígonos.
2. **Juego:** exportar las piezas al juego y leer las cajas de `choques` como cajas de choque.
3. **Más piezas:** ya están todas las de la lista: el cruce en T, las dos esquinas, las dos rampas con escalera, el nicho con consola, la puerta y la esclusa como micromódulos.

**Licencia:** obra original, CC BY-SA 4.0 (`assets/modelos`). Los scripts van bajo AGPL-3.0.

## Puerta de apertura manual (para la huida)

Las hojas de la puerta del fondo cierran en el centro, cada una con una junta de goma en su borde (`puerta_junta_centro`).

- **Palancas:** cada hoja lleva una palanca plegada en un bolsillo vertical hundido de 0,42 × 0,62 × 0,08 m, a la altura del pecho (`puerta_palanca_b` y `puerta_palanca_e`). El bolsillo empieza a 5 mm de la junta del centro (x = ±0,031), para que la palanca sacada no tope con el marco y la hoja pueda correr casi entera. Se parece a una manivela reforzada:
  - un eje vertical junto al borde del centro, que entra arriba y abajo en casquillos redondos de tres escalones (`puerta_palanca_*_casquillos`, fijos a la hoja);
  - dos brazos de pletina gruesa, con cartela en la raíz y ojos en las dos puntas, que van del eje hacia fuera;
  - el mango vertical, en el lado de fuera, con empuñadura de goma (`puerta_palanca_*_empunadura`, hija de la palanca);
  - un **tope** abajo del mango (`puerta_palanca_*_tope`, hijo de la palanca): un plato de acero con cara de goma.
- **Cómo se usa:** el jugador tira del mango y la palanca gira sobre su eje vertical hasta quedar perpendicular a la hoja. Su origen está en el eje: se gira en Z, −80° la de estribor y +80° la de babor. Después tira hacia su lado y la hoja corre desde el centro.
- **Bolsillo:** el contorno lleva franjas de aviso y un rótulo (`puerta_bolsillo_*`). Una flecha doble (`puerta_bolsillo_flecha_*`) señala hacia dónde corre la hoja.
- **Mecanismo:** en un extremo del eje hay un cubo dentado que engrana con el tubo de engranajes que mueve la hoja. Ese tubo va dentro de la hoja y no se ve.
- **Bajo la puerta:** el umbral se abre en el canal del riel (`puerta_riel_suelo`), con dos cepillos de sellado (`puerta_riel_sellado`). Cada hoja corre en él sobre un patín, 2 cm por encima del suelo.
- **Colisión:** `choque_puerta_hojas` es la caja de las hojas cerradas, que el juego quitará al abrir.
- **Marco:** el parachoques de la puerta apoya en el suelo sobre dos zapatas de acero (`puerta_marco_pie_*`).
- **Final de las zanjas:** la rejilla y su zanja acaban en una pletina atornillada (`pasillo_zanja_remate`), con una junta de goma delante (`pasillo_zanja_junta`). Sobre ella apoyan la última cuaderna y el mamparo.
- **Desbloqueo:** en la jamba de estribor está `puerta_desbloqueo`, un lector de manos con cristal oscuro, la silueta de la mano en línea de luz (`puerta_lector_mano`) y una raya de barrido (`puerta_lector_barrido`) que el juego puede mover mientras lee.
- **Piloto de estado:** encima del lector hay un piloto pequeño de poca luz (`puerta_estado_piloto`, con su luz real floja `puerta_estado_luz`). Su color sale de la propiedad `estado` del objeto:

  | `estado` | Puerta | Color |
  |---|---|---|
  | 0 | abierta | verde |
  | 1 | cerrada a mano (mecánica) | ámbar |
  | 2 | cerrada por el sistema (digital) | rojo |

  Para la luz real hay que cambiar también el color de `puerta_estado_luz`.

## Raciones (`raciones.py`, coleccion `raciones`, x = 350)

Catalogo de raciones de a bordo para las expendedoras de la cafeteria y una mecanica posterior. Esta previsto llegar a
100 tipos (`TOTAL_PREVISTO`, ids 1 a 100); por ahora estan modelados los 20 primeros de `RACIONES`. Cada entrada da
nombre, envase de tamano MRE (lata de 11 x 16 cm o sobre de pie de 18 x 25 x 5 cm), color del envase, recipiente (plato llano, cuenco o copa), la base de la comida y sus
trozos. Por racion hay `rac_NNN_envase` (con `_metal` o `_etiqueta`), `rac_NNN_plato` y `rac_NNN_comida`, todos con
`racion_id`, `racion` y `envase`. Rejilla de 5 x 4 con 0,6 m entre raciones; para anadir una nueva basta otra fila
en `RACIONES` (y colores nuevos en `C` si hacen falta).

### Plantas generadas (cafeteria)

Las cuatro plantas de maceta (roseta, arbolito, sansevieria y palmera, por turnos) salen de **Sapling Tree Gen**
(`planta_sapling` con los parametros de `SAPLING`, semilla = numero de sitio) y cada maceta cuadrada lleva una
**hiedra de Ivy Gen** colgando por un canto (`hiedra`). Las dos extensiones deben estar activas en Blender; el
resultado se convierte a malla (las hojas planas de las dos se cambian por hojas curvas con nervio y caida, `hojas_organicas`) y se une a `plantas` y `plantas_tallos`, asi que el modelo no depende de ellas. La sansevieria usa las ramas de Sapling como guia de hojas de espada (`hoja_espada`) y la palmera solo la curva de su tronco, que se reviste con un tubo propio (unos 10 cm de grosor en la base, cada vez más fino hacia arriba, con 22 anillos de corteza en relieve), con 13 frondas arqueadas propias (`fronda`, con raquis que adelgaza hacia la punta: `tubo_camino` acepta un radio en función del avance) que salen de la punta
despues.

## Apartamento A, maqueta (2026-12-01)

`apartamento_a.py` genera `apartamento_a.blend`, una volumetría sin detalle para aprobar la distribución. Es un dúplex de 10 × 30 m en una cubierta de 6 m del anillo, con el ventanal de popa de 8,4 × 3,9 m (doble altura).

- **Planta baja:** sala a doble altura, cocina y comedor, servicios y cuarto multiuso.
- **Entreplanta:** estudio, dos dormitorios (el principal con baño) y recibidor, junto a un pasillo lateral y una escalera abierta a la sala.

La entrada está en la entreplanta, desde la galería. Las vistas están en `docs/apto_a_*.png`.
- **Estilo (2026-12-02):** mezcla de acolchado y confort.
  - Hay zonas de cojines de color carne claro (`apto_cojin`) enmarcadas en madera barnizada (`apto_madera_barnizada`), con zócalo y remate. Están en la sala, en el antepecho del estudio, en la cocina y en los cabeceros.
  - El suelo, la escalera y el sofá siguen ese estilo.
  - La baranda de vidrio de la escalera es ahora una celosía de bambú de suelo a techo con enredaderas (`escalera_bambu` y `escalera_enredaderas`).
- **Detalle (2026-12-02):** `apartamento_a_detalle.py`, ejecutado desde `apartamento_a.py`, añade:
  - el ventanal: carpintería fina, travesaño a 3 m, cajón de persiana y poyete;
  - la sala: sofá en L acolchado, mesa baja, alfombra, aparador, planta y lámparas;
  - la escalera: peldaños gruesos con zanca;
  - la cocina: muebles con tiradores, isla con taburetes y comedor de seis sillas;
  - los servicios y el multiuso;
  - la planta alta: puertas con marco y manilla, estudio, dos dormitorios con mesillas y armarios, baño completo y recibidor;
  - luces emisivas en toda la casa.
  Sigue sin texturas (materiales lisos) y no está en el juego.
- **Acolchado plano (2026-12-02):** las paredes y techos del estudio, los dos dormitorios, el baño y el recibidor llevan paneles finos de 3 cm y ~1 m, con junta estrecha (`habitaciones_acolchado_plano`, material `apto_acolchado_plano`), más planos que los cojines.
- **Bambú orgánico (2026-12-02):** la celosía se sustituye por una jardinera de madera junto a la escalera (X 8,1-8,8, Y 3-9,5). Tiene 95 cañas en posiciones al azar, de 1,2 a 5 m, que se afinan e inclinan, con canutos, hojas arriba y enredaderas en algunas. Delante corre un río estrecho de agua brillante (`apto_agua`, emisiva) con cantos rodados. La maceta de la sala pasa a (7,0; 1,4).
- **Baranda de la escalera (2026-12-02):** vidrio inclinado de 12 mm, de 0,9 m sobre los peldaños, con cinco montantes metálicos y pasamanos de madera, entre la escalera y el bambú.

### Por qué hay bambú a bordo (justificación acordada, 2026-12-02)

1. **Especie de mata, no corredora** (como *Fargesia*). La jardinera lleva barrera antirraíces, así que no invade.
2. **El crecimiento lo frena el sistema.** La jardinera es hidropónica y el río es su riego, conectado al circuito de reciclaje de agua del anillo. La nave dosifica la luz y los nutrientes, y con eso limita la altura a la doble altura de la sala.
3. **Se poda y se cosecha.** La madera barnizada de muebles y tarimas es bambú cultivado a bordo, porque la madera de verdad sería un lujo imposible.
4. **Soporte vital.** Absorbe CO₂, da oxígeno y regula la humedad: cada apartamento es un trozo del sistema biológico de la nave.
- **Bambú sin cruces (2026-12-02):** cada caña se recorta a su techo: 5,15 m en la doble altura y 2,45 m bajo la entreplanta (Y > 7,65). Su inclinación se sortea de nuevo si la punta se saldría de la jardinera, del vidrio o de la losa, y se descartan las hojas cuya punta cruzaría el vidrio, la losa o el techo. Medido en el .blend: X máx. 8,78 (vidrio en 8,83), Z máx. 5,42 (techo 5,5) y, bajo la losa, Z máx. 2,70 (losa en 2,75).

### Texturas y ventanal seguro (2026-12-02)

- **Texturas:** `apartamento_a_texturas.py` sintetiza con numpy, sin fotos ni recursos de terceros, un color y un mapa de normales repetibles por material. Se guardan en `texturas/apto_*.png`, propias y bajo CC BY-SA 4.0. Son la tarima de bambú prensado barnizado, el tejido del sofá, la polipiel de los acolchados, el yeso, el cuarzo de la encimera, el acero cepillado, la alfombra y los cantos del río. Se proyectan con UV de caja en metros reales.
- **Ventanal seguro:**
  - paquete de tres hojas laminadas con filtro UV, IR y de radiación;
  - collar de acero atornillado y junta de EPDM;
  - guías de la persiana blindada interior de emergencia;
  - rejilla de aire templado contra la condensación;
  - panel de vigilancia con pantalla y LED: radiación, presión entre hojas y estado del blindaje.
- **Blindaje exterior:** la colección `Apartamento_A_blindaje_exterior` (oculta en las vistas) tiene la puerta de acero exterior y sus carriles.
- **Río serpenteado bajo el suelo (2026-12-02):** el río va hundido en el suelo de la sala, de Y 2 a 9,4, con un cauce en S (eje x = 7 + 0,45 sen(2π(y − 2)/3,7), 0,54 m de ancho). Encima lleva una tapa de vidrio a ras del suelo que se puede pisar, con marco de acero, y el cauce es estanco por si hay aceleraciones o falta gravedad. El lecho y los muros son de piedra. El agua va de −0,42 a −0,08 m, con 80 cantos y 18 nenúfares (algunos con flor de loto), todos dentro del cauce. Los 12 koi son piezas sueltas (`rio_pez_*`): el juego los hace nadar de punta a punta y volver, cada uno a su ritmo y profundidad (`ApartmentView::FishPose`, con su prueba). Captura: `docs/apto_a_rio_serpenteado.png`.
- **Texturas del río (2026-12-02):** el cauce (`apto_piedra`) es sillería de puente: hiladas de sillares a soga con junta de mortero, aristas gastadas y cara picada. Los cantos (`apto_canto`) son granito moteado y van más lisos (icosfera de 3 subdivisiones). Los nenúfares (`apto_nenufar`) llevan nervios, manchas, borde rojizo y ombligo, con UV de disco propia y 36 lados con el borde ondulado. Todo sale de `apartamento_a_texturas.py`, con el relieve horneado en el color porque el juego solo usa ese mapa. El agua es un poco más pequeña que el cauce para no parpadear con la piedra. Captura: `docs/apto_a_rio_texturas.png`.
- **En el juego (2026-12-02):** `apartamento_a_exportar.py`, lo último que ejecuta `apartamento_a.py`, escribe `game/assets/modelos/apartamento.gltf` con sus texturas en `modelos/texturas/apto_*`. Junta las piezas por material, deja sueltas las que brillan y el `ventanal`, y le da a este UV de 0 a 1. El juego lo carga en `GameAssets::apartment`, y la orden `apartamento_ver` lo muestra por dentro con los sombreadores del juego (`ApartmentView`):
  - El ventanal es una pantalla con la imagen de una cámara puesta justo por fuera del cristal, en el anillo que gira. Se refresca 6 veces por segundo (vista 4 de `RenderView`) y muestra la nave real desde donde está el apartamento en ese momento. Con las puertas de acero cerradas, enseña el acero.
  - Cuando la estrella cae del lado del ventanal entra su luz, con un haz de láminas que suman luz, motas de polvo y la mancha del ventanal en el suelo, que devuelve luz cálida. Todo barre la sala con el giro del anillo, una vuelta cada ~36 s.
  - Las lámparas (material `apto_luz`) son luces puntuales.
  - Capturas: `docs/apto_a_sol_ventanal.png` y `docs/apto_a_haz_lateral.png`.

## Recorrido del puente al apartamento A (`recorrido_residencial.py`, 2026-12-03)

Une el puente con el apartamento A usando las piezas del catálogo. Se ejecuta con `pasillo_prototipo.blend` abierto (`blender -b pasillo_prototipo.blend --python recorrido_residencial.py`) y rehace dos colecciones:

- **`recorrido_casco`** (x = 600 para verlo junto al catálogo; en los ejes del puente). Sale de la puerta nueva del piso de arriba de la sala en T (pared de popa, y = −489,6, suelo a 5 m; la abre `assets/modelos/puente/puerta_recorrido.py`). Lleva la `micro_puerta`, dos módulos del pasillo de referencia y el vestíbulo de `elevadores` con su tramo de pasillo. La boca del vestíbulo queda en y = −482.
- **`galeria_anillo`** (construida en x = 460). Es el vestíbulo de llegada, copia del de elevadores con la parada «Anillo», con puertas de bolsillo de apartamento en los muros de los lados (`puerta_bolsillo` de `sala_lib.py`). La de estribor (`gal_apto_1`) es la del apartamento A: abierta, piloto verde. Las dos de babor son de otros jugadores, cerradas por el sistema (`estado` = 2). Al exportar se lleva a los ejes del apartamento, con su vano sobre la puerta de entrada de la entreplanta (x 8,85 a 9,85, y = 30, z = 3).

Exporta `game/assets/modelos/recorrido_casco.gltf` y `galeria_anillo.gltf`, con sus cajas en `*_choques.txt`, y escribe `game/src/RecorridoChoques.cpp`: las cajas del casco y los cuatro sitios de llamada de los elevadores. En el juego (`game/Recorrido.h`):

- El recorrido del casco se dibuja con el puente. Las cajas y los sitios `SpotKind::Elevator` entran en la cubierta solo si el techo de los tramos de esa clase queda por debajo del suelo del recorrido (`DeckPlan::route`; la fragata sí, de destructor para arriba no). Si no cabe, la puerta queda cerrada.
- Ante un elevador sale «E ELEVADOR AL ANILLO». E lleva a la vista del apartamento (`ApartmentView`), de pie en el vestíbulo del anillo y de cara a la puerta del apartamento A. El vestíbulo se dibuja con el apartamento y se alumbra desde su cornisa.
- **Falta:** andar por el anillo y por el apartamento (allí todavía es una cámara fija, `apartamento_ver`) y volver al casco en el elevador.

Capturas: `docs/recorrido_pasillo.png`, `recorrido_elevadores.png`, `recorrido_anillo.png` y `recorrido_entrada.png`.

### Andar por el anillo

Desde el vestíbulo del casco, E ante un elevador baja al vestíbulo del anillo. Ahí se anda (WASD, ratón y salto, como en la nave) por el vestíbulo y por todo el apartamento A: la puerta de arriba, el pasillo de la entreplanta, la escalera y la sala. E ante un elevador del anillo devuelve al casco, junto al pasillo del puente.

- Las cajas de choque del apartamento salen de `apartamento_choques.py`, una caja por pieza de `apartamento_a.blend`. Se ejecuta sin ventana (`blender -b apartamento_a.blend --python apartamento_choques.py`) y escribe `game/assets/modelos/apartamento_choques.txt`.
- `anillo_choques.py` (Python normal) junta ese archivo con `galeria_anillo_choques.txt`, quita la hoja de la puerta A (está abierta) y cierra la boca del vestíbulo hacia el pasillo del anillo, que aún no existe. Escribe `game/src/AnilloChoques.cpp` con los elevadores de vuelta.
- Tras tocar el apartamento o la galería, hay que repetir los dos pasos y compilar.
- En el anillo, la vista es siempre en primera persona. El avatar va en los ejes del anillo: x es la X del apartamento, y va hacia arriba y z es la Y del apartamento.

![Llegada al anillo](../../../docs/anillo_llegada.png)
