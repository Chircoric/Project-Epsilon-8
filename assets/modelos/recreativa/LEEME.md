# Zona recreativa

Módulo grande de 96 × 54 m, de estilo humano. Todo el suelo es jardín, salvo los paseos y dos huecos de cancha de 20 × 38 m, uno a cada lado. En el centro hay una cascada sintética. Cada cancha está cercada por una red alta con cuatro pasos y rodeada por un paseo: de 2,6 m del lado del jardín central y de los fondos, y de 5,9 m del lado de fuera, donde están las gradas. Alrededor hay más jardín: arriates entre la cancha y los muros, y pasos que van del paseo de cada cancha a las bocas y al jardín central. La bóveda sube de 8,5 m en los muros laterales a 13,5 m en el centro.

## Variantes

El jardín y la sala son siempre los mismos. Cambian las canchas, que son colecciones intercambiables (`cancha_<tipo>_i` a la izquierda, `cancha_<tipo>_d` a la derecha).

| Variante | Izquierda | Derecha |
|---|---|---|
| A | Fútbol sala (32 × 17 m) | Baloncesto (28 × 15 m) |
| B | Tenis (23,77 × 10,97 m) | Voleibol (18 × 9 m) |
| C | Piscina de 25 × 11 m, cinco calles | Gimnasio: rocódromo, ping-pong, pesas, cintas, sacos y calistenia |
| D | Multipista con todas las líneas | Multipista con todas las líneas |

En el .blend todas están guardadas y se ve la A. La lista está en `VARIANTES`, al principio del guion; cualquier tipo sirve en cualquier lado.

## Jardín

- **Cascada** de 6,3 m por las dos caras de la roca, con tres saltos. Lo sintético queda a la vista: vertedero y tubos de acero en lo alto, tira de luz y focos bajo el agua.
- **Estanque** de 12 × 19 m con puente curvo de bambú, nenúfares y paseo de losas alrededor.
- **Paseos**: el del estanque, uno de boca a boca a lo largo, un cruce de lado a lado del jardín central y el anillo de cada cancha, con pasos a las bocas de los costados y a los muros de los fondos. Están en `CAMINOS`: cada arriate se bordea solo donde da a un paseo.
- **Plantas**: árboles, palmeras, bambú, plataneras, monsteras, helechos, flores, enredaderas y hierba. Son copias enlazadas de unas pocas mallas (`plantas.py`).
- **Suelo**: las losas tienen el canto redondeado y desportillado, cada piedra a su altura y la junta hundida con musgo. La tierra tiene terrones en la malla y grava en el material. El bordillo de los arriates (`bordillo_gastado`) lleva desconchones en los cantos, golpes, rozaduras y tierra pegada abajo.
- **Hojas**: cada hoja lleva UV (U de canto a canto, V de la base a la punta). El material dibuja con ella el nervio central y los laterales (pinnados, paralelos o en raya), las manchas de clorofila, el canto más oscuro, la base amarillenta, el envés más claro y el brillo de cera. La monstera lleva además sus agujeros, por transparencia. Las palmeras llevan en el tronco los muñones de las ramas cortadas, en espiral y más grandes arriba.

## Agua animada

El agua se mueve con el fotograma: cada material de agua lleva un nodo de tiempo (driver `(frame - 1) / 24`, en segundos) que mueve ruido 4D.

- **Cascada**: no está centrada ni repetida. Cada cara lleva:
  - un chorro principal desplazado (`PRINCIPAL`) con su capa de detrás;
  - un hilillo;
  - un chorro secundario que nace en otro salto;
  - dedos sueltos que se escapan por los cantos en cada caída.

  El borde de cada salto es irregular. La segunda UV, `caida`, lleva la velocidad del agua: 0 en el borde y 1 tras metro y medio de caída. Con ella el material pasa de una lámina lisa y transparente (solo transparencia y reflejo, sin emisión) a vetas cada vez más largas, grumos de espuma y huecos que dejan ver la roca. Dos capas de vetas a la misma velocidad, mezcladas por la velocidad del agua, evitan que la textura se deforme con el tiempo.
- **Espuma**: bulle en el sitio. Donde rompe el chorro levanta una corona con bulto, y en el estanque salen ondas en círculo desde ese punto. Debajo hay burbujas.
- **Niebla**: tres volúmenes por cara (`niebla_cascada`), con ruido que sube y se mueve.
- **Estanque y piscina**: las ondas derivan despacio.
- **Salpicaduras**: muchas gotas pequeñas y estiradas, como se ven al caer rápido, en tres tandas que se turnan fotograma a fotograma.
- **Rocas de la cascada**: cortes más hondos, tamaños variados, regueros de escorrentía, algas en lo que siempre está mojado y musgo solo en lo seco.
- **Render**: con desenfoque de movimiento (obturador 0,5). Ojo: el desenfoque solo afecta a lo que se mueve de verdad, como la cámara; el agua se mueve en el material y no se emborrona.

`--animacion` graba 120 fotogramas (5 s) de un acercamiento a la cascada en `vistas/anim/`, y `hacer_video.py` los junta en `vistas/cascada_animada.mp4`. Con `--rapido` saca solo tres fotogramas de prueba. En el juego habrá que hacer lo mismo en el shader, desplazando las UV con el tiempo.

## Conexión con la nave

Hay cuatro bocas, una en el centro de cada muro, con el micromódulo de puerta del pasillo. Los vacíos `sitio_boca_*` marcan dónde empalma un pasillo.

El micromódulo se trae de `../pasillo/pasillo_prototipo.blend`. Allí, `micro_mamparo`, `micro_marco`, `micro_neon` y `micro_junta_centro` tienen la malla desplazada unos 12 m (la junta, 34 m) a lo largo del pasillo; el guion corrige **solo su copia**.

## Construir

    blender -b --python construir_recreativa.py -- [--rapido] [--sin-vistas] [--toma=cascada,futbol]

Toma la clase `Malla` de `../puente/construir_puente.py`. Escribe `recreativa.blend` y `vistas/`. Las luces de las vistas no se guardan en el .blend.

## Pendiente

- Llevarlo al juego: hornear los materiales, que son de nodos y no pasan a glTF, y animar el agua por shader.
- Aligerarlo: hay unos 9 500 objetos. Las plantas deben ir como instancias, y las redes (modificador de alambre) como textura con alfa.
- Las cajas de choque están en la colección `choques`, un objeto por cancha; solo debe cargarse el de la variante puesta.
