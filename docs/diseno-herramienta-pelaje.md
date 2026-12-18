# Herramienta de pelaje y plumaje para los híbridos (investigación, 2026-12-02 y 2026-12-03)

Estado: fases 0, 1 y 2 hechas (2026-12-03); lo que sigue es diseño. La tabla de §1 describe lo que había **antes** de la fase 2; lo que hace el juego ahora está en §15.

## 1. Lo que ya hay

| Pieza | Dónde | Límite actual |
|---|---|---|
| Pelaje por capas (*shell fur*) | `GameModels.cpp` (`MakeOrganicAvatar`) copia la malla 12 veces (3 en «texturizado») hinchada por la normal | 12× vértices; largo fijo por pieza (`furLength`: cola 24 mm, cuerpo 15 mm…) |
| Imágenes de hebras | `MakeFurImages` (`AvatarMesh.cpp`): 13 imágenes de 256², una por capa, generadas por código | misma rejilla para todas las razas y zonas; no hay color por zona |
| UV del pelaje | `uv_pelaje.py`: proyección de **caja**, baldosa de 10 cm | **se solapa y se repite: no se puede pintar encima** |
| Brillo | `HairShine` en `mesh.hlsl` (dos lóbulos tipo Kajiya-Kay) + fieltro y brillo de borde | la hebra siempre cae «hacia abajo» (gravedad), sin mapa de flujo |
| Material | alfa del mapa ORM entre 0,75 y 0,97 marca pelaje | sin parámetro de humedad |
| Mechones | tarjetas (`MakeFurCardImage`, 4 variantes) | pendientes: mejillas, gola, punta de cola |

Blender 5.2.3 LTS (el conectado, protocolo de addon 16 de 17): tiene *Principled Hair BSDF* (modelos Chiang y Huang; parametrización melanina / absorción / color), nodos de curvas (`DeformCurvesOnSurface`, `InterpolateCurves`, `ResampleCurve`, `TrimCurve`…), `sculpt_curves.brush_stroke`, `texture_paint`, `vertex_paint`, `weight_paint`, `Bake`, `UVUnwrap`. Python con **numpy**, sin PIL ni scipy. Ojo: en este momento `scene.render.engine` solo ofrece `BLENDER_EEVEE`; hay que comprobar que **Cycles** esté activado (el *Principled Hair* de referencia es de Cycles).

## 2. Qué pide el usuario y cómo se resuelve

| Petición | Solución |
|---|---|
| Largo por zona | Mapa de **largo** pintable (0 a 1 × largo máximo de la raza). En el juego la capa *t* se descarta si `t > largo` → recorta sola; las zonas con largo 0 no gastan relleno |
| Mechones por zona | Los mechones (tarjetas) se siembran con *geometry nodes* sobre el mapa de densidad/largo; salen como mallas `pelo_*` |
| Manchas y patrones realistas | Biblioteca de patrones (§4) que genera una máscara; se puede retocar a pincel |
| Pintar el pelo de un color con pincel de tamaño variable | Pintura de textura **nativa de Blender** (radio, fuerza, caída, simetría en X). Nuestra herramienta prepara las capas y las hornea. No hay que reinventar el pincel |
| Seco → mojado con transición suave | Un parámetro `humedad` 0..1 (§5), más una máscara pintable de dónde se moja |

## 3. Datos: cuatro mapas empaquetados por raza (BC7)

Imprescindible: **una UV única sin solapes** para el cuerpo (hoy solo hay la de caja). Sin ella no se puede pintar. Se hace con `UVUnwrap`/`smart_project` en el script y se reparte por islas con más resolución en cabeza, manos y cola. 1024² por mapa basta para un cuerpo (2048² solo cabeza).

| Mapa | R | G | B | A |
|---|---|---|---|---|
| **Color A** | color base | | | patrón (0 = color 1, 1 = color 2) |
| **Color B** | color de la punta (bandas agutí) | | | máscara de manchas |
| **Forma** | largo | densidad | rizado / desorden | grupo de mechón |
| **Flujo** | dirección en espacio tangente (XY) | | | humedad pintada (mancha fija) |

Los colores del jugador siguen mandando: el mapa guarda **pesos** (qué parte es color 1, color 2, punta, vientre), y el editor del tripulante los tiñe, igual que hoy con la piel. Así una raza no fija un color.

## 4. Patrones realistas (color)

El color real de un pelaje sale de pocas reglas, y conviene codificarlas, no pintar a ojo:

- **Dos pigmentos** (oscuro: eumelanina; claro/rojizo: feomelanina) y un patrón que decide dónde va cada uno.
- **Agutí**: cada pelo lleva bandas (raíz oscura, banda clara, punta oscura). Se resuelve en el shader con el parámetro «a lo largo de la hebra» que ya existe (`along`): sin textura extra.
- **Contrasombreado**: lomo oscuro, vientre claro. Máscara = `-dot(normal, arriba)` suavizada; casi gratis.
- **Rayas, manchas, rosetas**: *reacción-difusión* (Gray-Scott) calculada **sobre la malla** con numpy (sin scipy: Laplaciano con pesos uniformes o cotangentes en vectores), con difusión anisótropa para que las rayas sigan el cuerpo. Parámetros de tipo: rayas (tabby), manchas, rosetas (jaguar), moteado fino. Después se pasa a la UV y se puede retocar a pincel. Referencias: Turk, *Generating Textures on Arbitrary Surfaces Using Reaction-Diffusion*; rayas y curvatura en [arXiv 2312.00637](https://ar5iv.labs.arxiv.org/html/2312.00637).
- **Zonas fijas por especie** (con simetría): antifaz, patas «calcetín», punta de cola, pecho blanco, bicolor/«esmoquin». Son máscaras dibujadas por regiones del cuerpo, no ruido.
- Variación individual: ruido de baja frecuencia en tono y brillo (±5 %), que ya usamos en la piel (`GRANO`).

## 5. Seco → mojado (suave)

Un solo número `humedad` 0..1 por tripulante (y la máscara pintada de §3 para dónde empieza a mojarse; el agua escurre de arriba abajo). Todo se aplica en el shader, **sin texturas ni pasadas nuevas**:

1. **Albedo**: oscurece y satura (× 0,55 a 0,75): el pelo mojado se ve más oscuro y con más color.
2. **Aglomeración**: las hebras se pegan en mechones. Se muestrea el mapa de forma con coordenadas más gruesas (`uv` desplazada hacia el centro del mechón, mezcla por `humedad`), de modo que menos hebras, más gordas.
3. **Largo**: las capas se pegan a la piel (desplazamiento × `1 − 0,45·humedad`), el pelo «cae»; también el flujo se vuelve más pegado a la normal.
4. **Brillo**: `HairShine` con exponente más alto y más intensidad (hebra lisa) y una película de agua en la piel (`rough` baja, reflejo del entorno IBL que ya existe).
5. **Opacidad**: sube la oclusión entre mechones y baja la dispersión de la luz bajo el pelaje.

Cada paso es una interpolación con `smoothstep` de `humedad`: la transición es continua y se puede animar (salir del agua = bajar el valor con el tiempo).

## 6. Rendimiento (lo que más rinde, de más a menos)

1. **Una sola textura de hebras, no 13.** Guardar por hebra (altura, distancia radial al centro, tono) y decidir en el shader si la capa *t* la corta: `altura >= t` y `radial < r(t/altura)`. Es exactamente lo que `MakeFurImages` precalcula ahora. Quita 12 imágenes, y el largo por zona sale gratis (multiplicar *t* por el mapa).
2. **Capas por instancia**: dibujar la malla *N* veces con instancing y subir el vértice por la normal en el *vertex shader* (`SV_InstanceID`), en vez de 12 copias de la malla en memoria.
3. **Nivel de detalle por distancia y calidad**: 12 → 6 → 3 capas → solo base; el sistema de seis calidades ya existe (`FurQuality`). Lejos, la base con hebras pintadas basta.
4. **Descartar capas vacías**: si el mapa de largo es 0 en un triángulo, no pintar sus capas altas (se puede precalcular por pieza en la exportación).
5. **Recorte con alfa a cobertura** (*alpha-to-coverage*) en vez de `discard`, aprovechando el TAA ya hecho: bordes de hebra suaves sin ordenar.
6. **Aliasing**: una hebra más fina que un píxel parpadea (lo dice [NVIDIA, *Fur Shells and Fins*](https://developer.download.nvidia.com/SDK/10.5/direct3d/Source/Fur/doc/FurShellsAndFins.pdf)); lejos, mezclar al color medio con el tono de la banda (no con ruido).
7. **Tarjetas solo donde la silueta lo pide** (mejillas, gola, cola, orejas): las capas fallan de perfil, y las tarjetas son lo habitual en juegos aun en PC ([Frostbite](https://www.ea.com/frostbite/news/frostbite-hair-rendering-and-simulation-2)). Pelo en hebras sueltas (*strands*) a lo película queda descartado: es de personaje principal y mucho más caro.
8. **Brillo con anisotropía**: sustituir los dos lóbulos de `HairShine` por un modelo estilo Marschner simplificado (R, TT, TRT con desplazamientos de lóbulo). Es la familia 1 del plan de shaders. Coste: unas decenas de operaciones por píxel de pelo.
9. **Medir siempre con `--no-vsync`** y solo, sin otras sesiones (nota del proyecto sobre FPS).

Presupuesto inicial a probar: cuerpo + cabeza ≈ 33 mil triángulos × 12 capas ≈ 400 mil triángulos por tripulante en «Alta». Con varios tripulantes a la vista, el LOD (punto 3) es obligatorio.

## 7. Cómo se ve «como película» sin pagarlo en el juego

Blender renderiza una **referencia** con curvas reales (`DeformCurvesOnSurface` + *Principled Hair BSDF* de Cycles) a partir de los mismos mapas. Con ella:

- comparamos una captura del juego y una de Cycles de la misma pose y luz y ajustamos las cifras (largo, exponentes de brillo, oscurecimiento mojado);
- se hornean (*bake*) en la UV el **sombreado ambiental entre hebras** (oclusión de raíz) y la **dirección del flujo**, que luego solo se leen.

Cuanto más cara es una cosa (oclusión entre hebras, dispersión múltiple), más se hornea; el juego solo lee texturas.

## 8. Herramientas de terceros

Existen para Blender *FiberBake*, *Curve-BStrands* o *Facial Hair Toolkit*, **de pago y con licencia propia**: no encajan con la regla del proyecto (solo CC0 de terceros), así que **se escribe todo propio** (AGPL los scripts, CC BY-SA los mapas). Los nodos de Blender (GPL) se usan como programa, sin copiar sus archivos. Referencias de método: [Lengyel et al. 2001 (*Real-time fur over arbitrary surfaces*)](https://people.csail.mit.edu/ericchan/bib/pdf/p227-lengyel.pdf), [documentación de nodos de pelo de Blender](https://docs.blender.org/manual/en/dev/modeling/geometry_nodes/hair/index.html).

## 9. Fases y esfuerzo (tamaño relativo)

| Fase | Contenido | Esfuerzo |
|---|---|---|
| 0 | Activar Cycles, actualizar el addon de MCP (protocolo 17), .blend de trabajo aparte | pequeño — **hecho 2026-12-03** (Cycles funciona en Blender 5.2; el listado de motores del MCP solo enseña EEVEE; falta actualizar el addon del MCP, opcional) |
| 1 | UV única del cuerpo felino y de `cola_*`, `orejas_*`; cinco mapas vacíos y exportación a PNG (BC7 queda para el empaquetado) | medio — **hecho 2026-12-03**, ver `tools/cobertura/LEEME.md` |
| 2 | Shader: una textura de hebras, largo/densidad/flujo por mapa, `humedad`, LOD de capas | **grande** (C++ + HLSL + pruebas) — **hecho 2026-12-03** salvo el flujo por mapa (queda la gravedad), ver §15 |
| 3 | Patrones: reacción-difusión en malla, agutí, contrasombreado, zonas fijas | medio |
| 4 | Panel/addon de Blender: capas de pintura, pinceles preconfigurados, vista previa, exportar | medio |
| 5 | Mechones por *geometry nodes* → `pelo_*` y referencia en Cycles | medio |
| 6 | Anisotropía tipo Marschner (familia 1 de los shaders) | medio |
| 7 | Más razas (canino, zorro…) como recetas | pequeño por raza |
| 8 | Plumaje (avián): siembra de plumas, tarjetas instanciadas, iridiscencia | grande |
| 9 | Bioluminiscencia: quinto mapa, emisión por píxel, pulsos, luces cercanas, opción sin parpadeos | pequeño a medio; **independiente**: puede ir justo después de la fase 1 |
| 10 | Editor del jugador: pincel 3D, trazos, `UpdateTexture`, protocolo de red | grande |

Orden: 0 → 1 → 2 → 3 → 4, y solo entonces 5 y 6. La fase 2 es la que decide el rendimiento y conviene hacerla antes de pintar nada.

## 10. El jugador también pinta (decidido 2026-12-03)

El pincel es para nosotros en Blender **y** para el jugador en el editor del tripulante. Mismos mapas, mismas capas, dos orígenes:

- **Blender** (nosotros): pintura nativa, produce el pelaje/plumaje **de partida** de cada raza (los cuatro mapas de §3).
- **Juego** (jugador): pinta **encima**, con un pincel de tamaño ajustable, sobre las mismas capas (color, largo, mancha, dirección). No sustituye los mapas de la raza: los modifica.

### Cómo guardarlo y mandarlo por red

`AvatarLook` es una estructura copiable byte a byte que viaja en los mensajes de red (hoy 158 cifras, protocolo 11). Un mapa de píxeles por jugador no cabe. Propuesta: guardar **trazos**, no píxeles.

- Un trazo = punto en la UV (2 × 16 bits), radio (1 byte), dureza (1 byte), capa (1 byte) y color (3 bytes) ≈ **11 bytes**. Hasta **32 trazos** ≈ 350 bytes, parecido a como ya van los 4 mechones de `HairLock`.
- Más los parámetros del patrón de la raza (tipo, semilla, dos colores, humedad inicial): unos 12 bytes.
- Cada cliente **reproduce los trazos** sobre los mapas de la raza y obtiene el mismo resultado (determinista). Sin trazos, no gasta nada.
- Deshacer = quitar el último trazo. Al llegar a 32, el editor avisa («pincel agotado») o fusiona los más antiguos que se solapan.
- Los trazos son independientes de la resolución: 512² hoy, 1024² mañana.

### Pintar en 3D

1. Rayo desde el cursor contra la malla del tripulante (la malla ya existe en CPU en `AvatarMesh`) → triángulo y coordenadas baricéntricas → **UV única** (fase 1; sin ella no hay forma de pintar).
2. El trazo se añade a la lista y se pinta en una máscara de 256² a 512² en CPU (un círculo suave: trivial, microsegundos).
3. Se sube a la tarjeta. **Hoy el motor solo tiene `CreateTexture`/`UploadTexture` (crea una textura nueva) y no encontré liberar ni actualizar en sitio**: hace falta añadir `UpdateTexture` en `SdlGpuBackend` (copia a una textura existente) para no crear una por fotograma al arrastrar.
4. Simetría en X (como Blender) y borrador por zonas (cabeza, brazos, torso, cola).

Mientras arrastra, el editor previsualiza la capa; al soltar, el trazo queda en `AvatarLook` y viaja por red.

### Qué puede cambiar el jugador

| Capa | Pincel | Efecto |
|---|---|---|
| Color | color de la paleta o libre (la línea «color libre» pendiente de los peinados) + dureza | mezcla el color 1/2/punta en la zona |
| Largo | «peinar largo/corto» | multiplica el mapa de largo (capas recortadas, plumas más grandes) |
| Mancha | patrón o mancha suelta | máscara de manchas |
| Dirección | arrastre con flecha | flujo de las hebras o de las plumas |
| Humedad | gota | zona mojada fija (además del valor global) |

Límite de diseño: el jugador **no** edita geometría de tarjetas ni de plumas una a una; solo mapas y parámetros. Así el coste en el juego no depende de lo que pinte.

## 11. Plumajes: la misma herramienta con otro motor

`AvatarRace` ya incluye `Avian` («Plumaje» en `CoatName`) y `Saurian` (escamas). La herramienta se organiza como un sistema de **cobertura** con tres tipos que comparten UV, mapas, patrones, humedad, pincel, trazos y LOD, y solo cambian la forma de dibujar.

### Anatomía que hay que respetar

Los pájaros no tienen plumas repartidas por igual. Hay **vías de plumas** (pterilas) con zonas desnudas (apterias); las plumas de contorno se solapan como las tejas de un tejado, de la cola hacia la cabeza; y bajo ellas hay plumón aislante. Tipos: de contorno (cuerpo), de vuelo (remeras en el ala y timoneras en la cola), plumón y filoplumas finas ([All About Birds](https://academy.allaboutbirds.org/?p=722), [Feather Atlas del USFWS](https://www.fws.gov/lab/featheratlas/glossary.html)).

**Decidido 2026-12-03: los aviares no tienen alas** (añadirlas es muy complejo en esqueleto y animación, y además restaría realismo). El avián es un cuerpo humanoide con plumaje, cola y brazos normales; las plumas largas de vuelo (remeras) no existen. Zonas de partida:

| Zona | Tipo de pluma | Notas |
|---|---|---|
| Cabeza y cuello | contorno pequeñas, cortas | cresta opcional (plumas largas erectas) |
| Torso, vientre, espalda | contorno medias, en filas solapadas | contrasombreado lomo/vientre |
| Brazos | plumas de contorno cortas en el hombro y el brazo, y un **fleco** de plumas medias en el borde externo del antebrazo (como los «pantalones» del halcón, sin ala) | las manos quedan casi lisas para no estorbar el agarre y la animación |
| Cola | timoneras en abanico | largo = mapa de largo |
| Piernas | plumón corto («pantalones») y desnudo en el tarso | |
| Capa interior | plumón en capas finas (como el pelaje corto) | rellena huecos |

### Cómo se dibuja (distinto del pelo)

El pelo es fino y se aproxima bien con capas; una pluma es una **lámina plana, grande y con borde visible**. Las capas no sirven. Propuesta:

1. **Plumas como tarjetas instanciadas**: cada pluma es un quad curvado (4 a 8 triángulos; las remeras, 12 a 16 con una curva) con una textura de pluma (raquis + vexilo con líneas de bárbulas + muesca) y recorte por alfa. Se colocan con una lista de instancias horneada en Blender: posición sobre la superficie, orientación (flujo), tamaño, tipo, semilla y UV de raíz.
2. Cuerpo semirrealista: ~1.500 a 2.500 plumas pequeñas + ~30 grandes (cola y fleco de antebrazo) ≈ 12 a 20 mil triángulos. **Más barato que las 12 capas del pelaje** (12 × 33 mil).
3. **El color sale de los mismos mapas**: cada pluma lee el mapa de color de la raza en la UV de su raíz, de modo que el pincel del jugador y los trazos funcionan igual. El dibujo propio de cada pluma (barras, banda terminal, ribete) viene de la textura de pluma y se tiñe con esos colores.
4. **LOD**: lejos, la capa de plumas medias se sustituye por una malla con textura de plumas pintadas (la base), y las timoneras (cola) y el fleco se mantienen porque definen la silueta.
5. **Plumón**: capa corta con el mismo método de capas del pelaje (3 capas), de un largo que casi no asoma.
6. **Animación**: viento y movimiento con una flexión por vértice en el *vertex shader* (curvatura de la pluma según velocidad), sin simulación.

### Color realista de plumas

- **Melaninas** (marrones, negros, rojizos), **carotenoides** (rojos y amarillos; dependen de la dieta, enlaza con las necesidades de comer) y **color estructural** (azules y iridiscencias, sin pigmento: nanoestructuras de las bárbulas).
- Patrones por pluma: barrado, manchas, ribete y banda terminal; y a nivel de cuerpo: contrasombreado, antifaz, babero, collar. Los patrones de §4 se reutilizan; el barrado y la banda terminal son nuevos.
- **Iridiscencia**: modelo físico completo hecho para SIGGRAPH Asia 2024, pero solo en offline y reconocen que aún no está listo para juegos ([Cornell](https://www.news.cornell.edu/stories/2025/01/researchers-put-shine-digitally-rendered-feathers)). Aproximación barata para el juego: un matiz que cambia con el ángulo de vista (paleta coseno de Inigo Quilez, `a + b·cos(2π(c·t + d))`, con `t = dot(N, V)`), enmascarado por un canal «iridiscencia» del mapa de forma. Es lo establecido en tiempo real (texturas y consultas precalculadas, [artículo de 2009 sobre color estructural en tiempo real](https://dx.doi.org/10.1145/1643928.1643952)). Una pluma se puede dar de color azul o verde metálico sin pigmento.
- **Brillo**: el mismo anisótropo de §6 punto 8, pero con la dirección del raquis y de las bárbulas (más difuso que el del pelo).

### Seco → mojado en plumas

El mismo parámetro `humedad`:

- **Seco/esponjado**: plumas algo erguidas (ángulo mayor respecto a la superficie) y plumón visible; con frío o miedo se podría esponjar más (reutilizable en el sistema de estados).
- **Mojado**: plumas pegadas al cuerpo (ángulo → 0), vexilo oscurecido y más saturado, bárbulas pegadas en bandas con huecos finos entre ellas (recorte de alfa más estrecho), brillo agudo de superficie y desaparece casi todo el plumón.
- Transición continua con `smoothstep`, igual que el pelaje; coste cero en texturas.

### Escamas (`Saurian`)

Mismo sistema de instancias con placas en vez de plumas (las escamas ya son «Escamas» en `CoatName`). No se diseña ahora, pero la estructura de datos (lista de instancias + mapas) ya lo admite.

## 12. Arquitectura común

```
tools/cobertura/                (scripts de Blender, AGPL)
  uv_unico.py        UV sin solapes por raza
  mapas.py           cuatro mapas + exportación (PNG -> BC7)
  patrones.py        reaccion-difusion, agutí, barrado, contrasombreado
  siembra_pelo.py    mechones y tarjetas (geometry nodes)
  siembra_plumas.py  lista de instancias de plumas
  brillo.py          fotóforos, venas, fase de onda (mapa de emisión)
  referencia_cycles.py  render de referencia
  panel.py           addon: capas de pintura, pinceles, vista previa

game/
  Coat.h/.cpp        trazos, mapas reproducidos, parametros (humedad, semilla)
  mesh.hlsl          pelo en capas, plumas instanciadas, humedad, iridiscencia
```

| Parte | Pelo | Plumas | Escamas |
|---|---|---|---|
| Dibujo | capas + tarjetas en bordes | tarjetas instanciadas + plumón en capas | placas instanciadas |
| Mapas | los mismos cuatro | los mismos cuatro + iridiscencia | los mismos |
| Largo | recorte de capas | tamaño de pluma | tamaño de placa |
| Flujo | dirección de hebra | orientación del raquis | orientación de la placa |
| Humedad | aglomera y pega | pega y oscurece | brillo y color |

## 14. Bioluminiscencia (brillo en la oscuridad o en ciertos momentos)

### Qué es de verdad (para que sea creíble)

- **Bioluminiscencia**: el propio animal fabrica luz con una reacción química (luciferina + luciferasa) o con bacterias simbiontes. Es luz **fría** y casi siempre azul-verdosa en el mar; verde-amarilla en las luciérnagas; el rojo es rarísimo. Se usa para señal (cortejo, alarma), señuelo, defensa (destello que ciega) y **contrailuminación** (iluminar el vientre para igualar la luz de arriba y no hacer sombra). Se produce en órganos puntuales llamados **fotóforos**, a menudo alineados en filas ([Museums Victoria](https://museumsvictoria.com.au/article/glowing-animals-understanding-bioluminescence-and-biofluorescence/), [Aquarium de Nueva Inglaterra](https://www.neaq.org/illumination-under-the-ocean-understanding-bioluminescence-and-biofluorescence/)).
- **Biofluorescencia**: el animal **no produce luz**: absorbe luz azul o ultravioleta y la reemite verde, roja o naranja. Solo se ve si hay esa luz de fuera ([HunterLab](https://www.hunterlab.com/en/blog/biofluorescence-vs-bioluminescence/)). Encaja con la nebulosa: una estrella caliente o una lámpara UV de la nave la activaría, y a la luz naranja de la nebulosa no se vería.

Proponemos **dos modos** separados, porque se juegan distinto: *bioluminiscencia* (el híbrido decide) y *biofluorescencia* (depende de la luz que reciba).

### Cuándo brilla

| Disparador | Cómo |
|---|---|
| Oscuridad | La emisión se mezcla con la luz que recibe cada píxel: sube cuando `lit` es bajo y se apaga a plena luz. Sale del propio shader, sin que el juego mida nada |
| Estado | El juego da un nivel `brillo` 0..1 y un patrón de pulso: reposo (lento), miedo, cortejo, alarma, esfuerzo, hambre/necesidad |
| Evento | Un destello al recibir un golpe, al llamar a otro tripulante, al activar una habilidad |
| Biofluorescencia | Sube con la luz azul/UV de una fuente; con luz naranja, nada |

Pulsos: seno lento (respirar), latido (doble pico), parpadeo irregular (luciérnaga) y **onda que viaja por el cuerpo** (la fase sale de un mapa, por ejemplo la distancia desde la cabeza). **Límite de seguridad**: sin parpadeos de más de 3 Hz, y una opción «sin parpadeos» (reduce a brillo fijo) por si hay jugadores sensibles a la luz intermitente.

### Dónde brilla (capas y patrones)

Una **capa más** del mismo sistema de pintura (mismo pincel, mismos trazos del §10), con canales empaquetados en un quinto mapa de 512²–1024²:

| Canal | Contenido |
|---|---|
| R | intensidad pintable (0 apagado, 1 pleno) |
| G | posición en el espectro de la paleta de brillo (de un color a otro) |
| B | fase de la onda (distancia desde un punto raíz) |
| A | tipo: 0 difuso, 1 fotóforo |

Patrones que genera la herramienta (`brillo.py`): **fotóforos** (puntos en filas: línea lateral, vientre, cresta; muestreo de disco de Poisson sobre la malla), **venas** (reacción-difusión con otros parámetros), **manchas** del propio patrón del pelaje (las manchas oscuras brillan, por ejemplo), **puntas** de pelo o pluma (sin mapa: ver abajo) y **contorno** (brillo de borde). Todos retocables con el pincel.

### Cómo se ve y cuánto cuesta

1. **Emisión en HDR**: el color de emisión pasa de 1 (entre 2 y 6) y **el bloom que ya existe** (`ps_bloom_down/up`) hace el resplandor. Sin pasada nueva.
2. **El motor solo tiene `MeshInstance::emissive`, un número por instancia.** Hace falta una emisión por píxel: leer el quinto mapa en `mesh.hlsl` y sumar `emisión × color × nivel` a `lit`. Coste: una lectura de textura y unas pocas operaciones.
3. **Pelo**: la emisión crece con la posición a lo largo de la hebra (`along`): las **puntas brillan** como fibras ópticas, sin mapa. En cada capa suma poco, para no pasarse de brillo sumando 12 capas.
4. **Plumas**: el canal azul de la textura de pluma marca qué parte brilla (bárbulas del borde, barras, ojo de la pluma).
5. **Mojado**: las hebras pegadas concentran el brillo en mechones (usa la misma UV aglomerada). No hace falta código aparte.
6. **Luz sobre lo de alrededor**: 1 a 3 `PointLight` por híbrido luminoso, del color de su paleta y con alcance de 3 a 8 m, según su nivel. El motor admite 64 y usa las más cercanas. Sin sombras. Solo los híbridos más cercanos generan luz; los lejanos brillan solo por bloom. Habría que repartir esas 64 luces con las de la nave.
7. **Cálculo extra**: casi cero en la tarjeta. El coste real es de diseño: no más de unos 4 híbridos brillantes con luz propia a la vez.

### Qué guarda `AvatarLook`

- Modo (apagado, bioluminiscencia, biofluorescencia): 1 byte.
- Paleta de brillo: dos colores (6 bytes) o índices de una paleta de 8.
- Nivel base y patrón de pulso por defecto: 2 bytes.
- La capa de brillo pintada usa los mismos **trazos** (§10; campo «capa»): sin coste de red nuevo.
- El nivel dinámico (miedo, alarma, golpe) **no** va en el aspecto: es estado de juego y viaja con el estado del tripulante.

### Jugabilidad (decidido 2026-12-03)

**Brillar es solo estético**: sin coste de energía ni hambre, sin delatar al jugador, sin efecto sobre criaturas ni reglas. El nivel `brillo` lo controla el jugador (modo, color, pulso) y los eventos visuales; nada de `Session` depende de él.

## 13. Decisiones abiertas

- Largo máximo por raza y zona (cifras iniciales a probar, no cerradas).
- Resolución de los mapas (1024² propuesto), compresión BC7, y de la máscara de pintura del jugador (256² o 512²).
- Tope de trazos por jugador (32 propuesto) y si el editor fusiona o avisa al llegar.
- Bioluminiscencia: color y número de paletas de brillo y tope de fotóforos (§14). Ya decidido: solo estético.
- Orden de las razas: felino primero (decidido); si las plumas van antes o después del pelaje del lobo y el zorro.

## 15. Fase 2 hecha (2026-12-03): cómo funciona ahora

- **UV única en el juego**: `tools/cobertura/aplicar_atlas.py` copia la capa `atlas` de `pelaje_trabajo.blend` a `avatar.blend` y la deja activa; `exportar_avatar.py` la saca en `avatar.bin` (en `cola_*`/`orejas_*` la usa si existe, si no la de caja). El formato de `avatar.bin` no cambia: es la UV de siempre de la pieza. Solo cambian las 10 piezas del felino (mismos triángulos).
- **Mapas en el juego**: `game/assets/modelos/cobertura/felino_color_a.png` (a la GPU) y `felino_forma.png` (a memoria; `SDL_LoadPNG`). `CoatMaps` en `AvatarMesh.h`. Una unidad de UV mide `1024/440 ≈ 2,33 m` (densidad del atlas), así que la hebra (baldosa de 10 cm) se repite ~23 veces por unidad.
- **Forma**: R = largo, **0,5 = el de la zona** (cola 24 mm, cuerpo 15, cuello 12, cabeza y manos 6), 0 sin pelo, 1 el doble; G = densidad (quita hebras por su número). Se lee por vértice al montar las capas. Los triángulos sin largo o sin densidad no entran en ninguna capa. (Corregido de paso: las zonas del felino llevan sufijo, `cuerpo_manos_felino`, y antes salían todas con el largo del cuerpo.)
- **Una textura de hebras** (`MakeFurStrandImage`, 256²): R tono, G altura, B distancia al centro en la raíz, A número de hebra. `CoatStrand` en `mesh.hlsl` decide en cada capa. Quita 12 texturas.
- **`ModelPart::coat`** → `MeshInstance::surfaceC` (sin asteroide): tipo (1 capa, 2 con mapa de color en el hueco del horneado, 3 tira de pelo), altura de la capa, repeticiones y humedad. En las capas, `v2` lleva densidad y largo en dos medios flotantes (`PackHalves`).
- **Humedad** (`humedad <0-1> [ya]`, 0,5/s): el VS baja las capas hacia la piel (× 1 − 0,45·h); el PS repite menos la hebra (mechones más gordos), oscurece (× 0,58) y satura, cierra la raíz, baja la rugosidad (0,8 → 0,34) y estrecha y sube el brillo de hebra; menos fieltro. Las tiras se mojan igual (tipo 3).
- **LOD**: `FurLayersFor(px/m)`: ≥ 400 → 12 capas, ≥ 160 → 6, ≥ 60 → 3, si no solo la base (`GameLayer`); el editor dibuja todas. `capaspelo` lo fuerza.
- **Medidas** (editor, felino, 1600×900, `--no-vsync`, 600-900 fotogramas): antes 202-228 FPS; después 218-247 FPS, y con 12, 6, 3 o 0 capas la diferencia queda dentro del ruido (199-247). En el editor manda el procesador; la ganancia del LOD se notará con varios tripulantes a la vista, que falta medir en partida.
- Pendiente de fases siguientes: flujo por mapa (§3), máscara de humedad pintada, color B (puntas) y emisión en el shader, mapas en BC7.

### Ajuste tras la primera prueba (2026-12-03)

El pelaje se veía aceitoso, con ruido de píxeles de cerca, hebras gruesas y unas tiras de pelo caricaturescas que no casaban con las capas. Cambios:

- **Brillo del pelaje** (opción de gráficos «BRILLO DEL PELAJE»: mate, satinado, brillante; `pelaje-brillo` en `ajustes.txt`; orden `brillopelo <0|1|2>`). Va en `surfaceB.x` (0,15 / 0,45 / 1): escala el brillo de hebra y lleva la rugosidad hacia 1. Mate es lo de serie. Mojado brilla igual en las tres.
- **Hebras más finas**: 72 por lado de la textura (era 40; ~1,4 mm), textura de 512². Cuando caben más de ~0,6 hebras en un píxel (medido con la posición, no con la UV, por las costuras del atlas), el tono se acerca al medio: de lejos un color, no granulado.
- **Ruido en el color, no en la forma**: manchas anchas (~10 cm, ±25 %), finas (~3 cm) y un vaivén de tono cálido a frío, en metros de la malla.
- **Tiras de pelo**: 240 pelos finos por mechón (0,5 a 0,8 px de radio en una imagen de 1024²), raíces escalonadas y fundidas, siete grupos que convergen hacia la punta (mechas), un 12 % de pelos de guarda claros y largos pintados encima y un 8 % oscuros debajo. El tono de raíz a punta es el mismo que el de `CoatStrand`, para que casen. Se dibujan con la tubería suave (alfa fundido) y llevan el mismo brillo. Más tiras y más estrechas: gola 120, mejillas 24, cola 90 (en calidad alta).
- **Relieve suave de las tiras** (`GameModels.cpp`, `card`): ya no son láminas planas. Cada una tiene 7 tramos y 3 vértices de ancho, con el centro abombado hacia fuera (un mechón redondo). Gira poco a poco sobre su eje (hasta ±0,45 rad), se mece de lado, se estrecha un 45 % hacia la punta y la punta se separa algo del cuerpo, todo con azar por tira. La normal se redondea de lado a lado y pasa de la del cuerpo (en la raíz) a la de la tira (en la punta). En el shader, la raíz de la tira queda en sombra (oclusión de 0,55 a 1 por la `v`), y todo el pelo, capas y tiras, lleva luz envolvente: el paso de la luz a la sombra es blando.
- La mancha lisa del pecho y la entrepierna en las capturas con `sinropa si` es el desenfoque de la censura, no el pelaje.

### Pelaje del aspecto, zonas de color y pelo largo (2026-12-04)

Seis cifras nuevas en `AvatarLook` (aspecto de 212 cifras; los de 200 se siguen leyendo con el pelaje de serie; protocolo 14), en la pestaña del pelo, página **PELAJE** del editor, y en la orden `pelaje`:

| Cifra | De serie | Qué hace |
|---|---|---|
| `furLength` | 50 | Largo: × 2^((v − 50) / 25), de × 0,25 a × 4 (`CoatLengthFactor`). Alarga las capas y las tiras (× largo^0,8); el pelo largo se tumba más (inclinación 0,85 → 1,4) y cae más por su peso (0,25 → 0,70), y las tiras cuelgan más. |
| `furClump` | 30 | **Masificación**: las hebras se juntan en mechones. En cada capa, la hebra que nace en r está en c + (r − c)·(1 − k), con k = 0,6·masificación·t^0,8, hacia el centro c del mechón más cercano (Voronoi de 7 por baldosa, cada centro movido al azar, radio 0,62-0,80 casillas). Entre mechones queda la raya sin pelo; cada mechón, ±8 % de tono. El agua la sube (+0,5·humedad). En las tiras, las estrecha hasta un 30 %. |
| `furThick` | 25 | Pelos **espesos** (de guarda): hasta un 30 % de las hebras, 1,3 veces más largas, sin afinarse y un 10 % más claras. |
| `furGrizzle` | 0 | Pelos **canosos**: hasta un 45 %, con la punta casi blanca (del 40 % al 80 % de su largo). |
| `furDark` | 15 | Pelos **oscuros**: hasta un 40 %, al 45 % del tono. |
| `coatBlend` | 45 | **Paso entre colores**, graduable de 0 a 100: 0 **nítido** (1,5 mm), 100 **muy difuminado** (1,6 cm). En el shader, w = lerp(0,015, 0,16, v/100) y el paso va de 0,5 − w a 0,5 + 0,35·w sobre el mapa de zonas: más hacia fuera de la marca que hacia dentro. También en «Estilo y color», junto a las marcas. |

Las hebras distintas se eligen por el número de la hebra (siempre las mismas); de lejos se mezclan en su tono medio. En las tiras, cada columna de la imagen es un pelo con su suerte.

**Zonas de color** (`MakeCoatZoneImage`, en `AvatarMesh.cpp`): al cargar, por cada marca se pinta un mapa de 512² sobre la UV única del felino, rasterizando las piezas del rig en reposo y evaluando en cada texel su posición y su normal. R es la marca; G, la zona clara (delante del tronco y el cuello, bajo la barbilla y el hocico, cara interna de brazos y piernas, debajo de la cola y dentro de las orejas). Cada canal es un campo continuo con el borde en 0,5 (de 0 a 1 en unos 5 cm), con un poco de ruido para que el borde no sea una regla; el shader hace el paso nítido o difuminado con un `smoothstep` de ancho 0,03 o 0,40, sin otra imagen. Seis píxeles de relleno alrededor de cada isla.

- **Ninguna**: un color. **Rayas**: bandas por la altura (en la cola, por su eje) deformadas con ruido y cortadas, sin el vientre ni la cara interna; en la cabeza, las líneas de la frente y bandas solo por los lados. **Manchas**: Voronoi 3D (5 cm; 2,8 en la cabeza). **Antifaz**: banda de los ojos, dorso de las orejas, manos y anillos en la cola. **Degradado**: la zona clara, con el color de las marcas. **Tribales**: galones en uve en el tronco, anillos en brazos, piernas y cola, dos líneas por mejilla. **Luminiscentes**: líneas finas que además brillan (solo estético). **Tigre** y **Atigrado**: abajo, en «Rayas de tigre y de atigrado».
- En el shader (tipo 2): base = color del pelaje; la zona clara lo lleva a crema (lum + 0,25, mitad de saturación); la marca, al color de las marcas (`surfaceA.yzw`). Las tiras generadas guardan en la segunda UV la de su raíz y leen el mismo mapa (tipo 4): toman el color de donde nacen.
- `felino_color_a.png` ya no se usa para el color (se sigue cargando).

### Dirección del pelo, pelos distintivos y degradado graduable (2026-12-04)

Pedido con dos fotos de referencia: los pelos sueltos que marcan hacia dónde va el pelaje y el paso de color, suave o algo más notorio.

- **Mapa de flujo**: los canales B y A del mapa de zonas guardan hacia dónde va el pelo en la UV (0,5 + 0,5·dir; 0 y 0 donde no hay piel). Hacia abajo en el cuerpo; en la cabeza y las orejas, abajo y hacia atrás; en la cola, de la raíz a la punta. Se pasa a la UV por mínimos cuadrados con dP/du y dP/dv de cada triángulo y se suaviza en tres pasadas. Comprobado en capturas de espalda: los mechones acaban en punta hacia abajo.
- **Mechones en punta**: la masificación usa un Voronoi alargado a lo largo del flujo (×1,7). La punta del mechón se corre aguas abajo con la altura de la capa, así que cada mechón es una gota: redonda en la raíz y en punta abajo. La raya entre mechones se estrecha hacia la punta.
- **Pelos distintivos tumbados**: solo en tres capas, la 8, la 10 y la 12 de las 12, y cada pelo en una de ellas, elegida al azar. Con la mitad de capas (`FurLayersFor`) siguen las tres; con un cuarto, la 8 y la 12. Celdas de 9 mm con dos huecos. Cada pelo mide de 1 a 1,6 cm, sigue el flujo con ±0,15 rad y algo de curva, y nunca baja de 0,55 px de grosor. Casi todos son claros; algunos son oscuros o canosos. Su número sale de «Pelos espesos» y se apagan de lejos.
- **Paso entre colores** de 0 a 100 (antes, nítido o difuminado), en `coatBlend` y en la orden `pelaje … [nitido|difuminado|0-100]`. El mapa de zonas pasa de 0 a 1 en 10 cm (`kRamp` = 0,05 m a cada lado del borde). Con 100 llega a 1,6 cm fuera del borde y un tercio dentro. Se probó más: simétrico y ancho (±5 cm, luego ±3 cm) las rayas finas desaparecían; abierto solo hacia fuera, llenaban los huecos entre rayas.
- **Coste** (de cerca en el editor, «Pelos espesos» al 70 %): 104 FPS; sin los pelos distintivos, 112; con la barra a 0, 121 (las hebras espesas, más altas, dejan pasar más píxeles en las capas de arriba). En 9 capas, los pelos distintivos dejaban unos 100 FPS. El bucle va sin desenrollar: medido, rinde igual.

### Pelaje sin pixelado (2026-12-04)

- **Cobertura en vez de recorte**: cada píxel de una capa ya no se pinta o se quita. `CoatStrand` da como alfa cuánto del píxel cubre la hebra: el borde con lo que cambia B de un píxel al vecino (`fwidth`), y la punta desvanecida en un 5 % de su altura. La raya entre mechones y los pelos distintivos se funden igual, en un píxel. Las capas (`pelaje_N`) van por la tubería suave (`Soften`), que las dibuja en orden de malla, es decir, de dentro afuera como se crean; vistas por detrás no pintan.
- **Número y altura de la hebra sin filtrar**: se leen del texel más cercano (`Load`). Filtrados, la media de dos números era la de otra hebra, que salía oscura, espesa o canosa sin serlo: era la mayor parte del granulado.
- **Tono medio antes**: empieza con 0,3 hebras por píxel y es del todo con 1 (antes, de 0,6 a 1,4). De lejos el alfa pasa a la cobertura media de la capa (menos cuanto más arriba).
- **Coste**: de cerca, 100 FPS frente a 104; de cuerpo entero, 174.

### Pelos claros más claros y muestra de pelaje (2026-12-04)

- Pelos claros más claros: hebras espesas ×1,22 (antes ×1,10), pelos distintivos 1,10-1,50 del tono (antes 0,97-1,32), columnas claras de las tiras ×1,22 y pelos de guarda de la imagen de tiras de 1,22 a 1,32 (antes 1,12 a 1,22; las puntas se saturan en la textura).
- **Muestra** (`BuildFurSwatch`, orden `muestrapelo`): base y capas sobre un cuadrado plano de 45 cm. El largo es un relieve: fondo de 3 mm y cuatro lomas gaussianas, una redonda hasta 6 cm, una cresta alargada (4,6 cm), una media (2,6 cm) y una casi plana (1,7 cm). Lleva la masificación y los pelos distintos del aspecto, sin tiras ni mapa de zonas. La primera versión era un cilindro con el largo creciente de izquierda a derecha.
- **Lo que enseña la superficie plana**: de frente, las zonas largas y cortas casi no se distinguen. Mirando contra el pelo (desde abajo) cada hebra se ve como una serie de discos, «monedas», porque en el pelo largo las capas quedan muy separadas por la inclinación. En rasante las lomas no levantan nada: el contorno es plano.
- **Lo que enseña la muestra**: de frente y de cerca se leen bien los mechones en punta y los pelos claros. En el contorno y de lado el pelo no se ve: las capas, vistas de canto, parecen una superficie lisa. Incluso con 6 cm el borde apenas abulta. En la parte larga, de cerca, se nota el escalonado de las capas, como filas de tejas. Para el contorno harían falta **aletas** (tiras perpendiculares a la piel en la silueta) o tiras de pelo allí.

### Discos unidos y mechones sin monedas (2026-12-04)

- **Hebras continuas entre capas**: cada capa está corrida a favor del pelo respecto a la de debajo. En el pelo largo ese salto pasa del grueso de la hebra y la hebra se veía como discos sueltos. Ahora el vertex shader pasa el largo de la hebra (`strandLength`, un dato nuevo de `VsOut`). El pixel shader calcula el salto de una capa a la siguiente con la derivada del corrimiento de `GameModels.cpp`, en baldosas de textura y con el estiramiento del mechón. Cuando pasa de un tercio de hebra, prueba tres puntos más a lo largo del salto a favor del pelo y se queda con el que cae más dentro de una hebra que llega a esa altura. De cerca, el pelo largo se ve en trazos continuos.
- **Monedas de los mechones**: la superficie plana mostraba, contra el pelo y de lejos, discos de ~1,4 cm. No eran hebras sino mechones: con las hebras ya fundidas en su tono medio solo quedaban el borde liso de cada teja y el anillo oscuro de su base, que formaban una cúpula. Se confirmó con la masificación a 0. Ahora la raya va deshilachada por el número de cada hebra (±0,25 en el borde), y de lejos marca un 65 % menos y se funde más. El anillo de la base se atenúa un 80 % de lejos. De cerca los mechones siguen; de lejos se ven menos.
- **Coste**: en la superficie plana de cerca, 74-79 FPS (antes, 85). De lejos, igual.

### Aletas de la silueta (2026-12-04)

- **Qué son** (`AddFurFins`, `GameModels.cpp`): tiras de la imagen de mechones (la de las tiras) que salen de una de cada dos aristas de la piel con pelo de más de 2 mm. Están de pie sobre la piel y siguen la curva de las capas en tres filas: raíz, mitad y punta. La normal es la de la piel. u va a lo largo de la arista, una imagen cada 4 cm empezando al azar, y v de la raíz a la punta. La segunda UV es la de la piel en la raíz: con mapa de zonas toman el color de donde nacen (tipo 4); si no, son tipo 3. Pieza `pelaje_aletas`, tubería suave, solo con todas las capas («Semirrealista»). También en la muestra.
- **Solo en la silueta** (`mesh.hlsl`, `surfaceC.z = 1`): el alfa se multiplica por smoothstep(0,55, 0,85, 1 − |n·ojo|), es decir, solo donde la piel queda de canto. También por smoothstep(0,15, 0,45, |plano·ojo|), para que no se vean de canto (el plano sale de las derivadas). En la raíz se oscurecen menos que las tiras (0,85 frente a 0,55): de ellas se ve sobre todo lo que sobresale.
- **Resultado**: de perfil, la espalda del tripulante muestra un borde de pelo, aunque suave. En la muestra plana, en rasante, se ven mechones de pie y un borde algo velloso. El pelo largo sigue sobresaliendo poco de la silueta, porque se tumba mucho (inclinación 1,4 frente a 0,75 hacia fuera) y las puntas de capas y aletas son finas.
- **Coste**: con todas las aristas, el tripulante de cuerpo entero bajaba de ~147 a ~115 FPS. Con una de cada dos, 155 FPS: dentro del ruido de este equipo.
- La muestra lleva ahora una loma de 6 cm cortando cada borde, arriba y abajo, para ver la silueta en rasante desde los dos lados.

### Imagen de mechones nueva (2026-12-04, paso 1 de los sistemas por calidad)

- Plan acordado: el sistema de pelaje dependerá de la calidad gráfica, con valor de serie y elección del jugador. **Pintado** (Mínima), **3 capas** (Baja), **12 capas y aletas** (Media y Alta; luego, mechones tumbados: ver abajo), **capas y tarjetas que giran** hacia la cámara en la silueta (Ultra) y **Cine** (Cinemática: más tarjetas y capas; para el retrato y los primeros planos).
- `MakeFurCardImage`: 110 pelos por mechón (antes 240) de 3 a 6 px de grueso (antes 1 a 1,6), con 1,5 px de borde suave, en 5 grupos que se juntan más en punta (antes 7). En la tira la imagen se encoge decenas de veces: los pelos de 1 px se volvían un punteado.
- Tiras y aletas: la suerte de cada columna (oscura, espesa, canosa) se desvanece hacia su tono medio cuando caben varias columnas en un píxel. Era otra fuente de punteado.
- Aletas solo donde el pelo pasa de 12 mm (antes 2 mm): en la cabeza y las manos se veían como placas.
- **Resultado**: el punteado de las tiras baja, pero de cerca las aletas siguen viéndose como placas planas y algo vidriosas en los hombros. Sin aletas, esa zona se ve mejor, con mechones de las capas. En la frente y las orejas hay manchas brillantes también sin aletas: son de las capas y quedan por estudiar.

### Mechones tumbados en lugar de aletas (2026-12-04)

Las aletas salían de las aristas de la malla: su sitio y su tamaño eran los de los triángulos, no los del pelo, y de cerca se veían como un desorden de placas de vidrio. Se cambiaron por tarjetas como las del pelaje de animales en los juegos.

- **Qué dice la práctica** (Lengyel et al., 2001; NVIDIA, *Fur Shells and Fins*; guías de artistas de tarjetas de pelo):
  - las capas fallan en rasante y la silueta la dan otras piezas (aletas o tarjetas);
  - todas las tarjetas se peinan con un mismo campo de dirección;
  - se reparten sin montones, se solapan y varían de tamaño y giro;
  - la raíz se esconde bajo el pelaje.
- **Reparto** (`ScatterOnSkin`, `GameModels.cpp`): disco de Poisson sobre la piel. Son puntos al azar, pero ninguno queda a menos de su separación de otro. Antes eran vértices al azar, que se juntan donde la malla es más fina. La separación es ¾ del ancho del mechón, que es 0,6 del largo del pelo, entre 9 y 20 mm. Solo donde el pelo pasa de 12 mm. Donde la densidad del mapa de forma es menor hay menos mechones, y no van ni sobre la cara ni sobre lo que desenfoca la censura.
- **Forma** (`AddFurTufts`):
  - cuatro filas de tres vértices, abombado de lado a lado;
  - sale de la piel a unos 50° y se tumba hasta unos 12°, con algo de caída por su peso;
  - nace un 12 % antes y por debajo de la piel;
  - largo de 0,8 a 1,4 veces el del pelo, hasta 4 cm, y ancho de 0,75 a 1,25;
  - giro de ±9° sobre la piel;
  - la normal es casi la de la piel, redondeada, así que se ilumina como el pelaje de debajo.
- **Orden**: se dibujan de abajo arriba, a favor del pelo, así que la punta de cada uno tapa la raíz del siguiente, como tejas.
- **Piezas y color**: `pelaje_mechones` (sobre la UV única, tipo 4, color de su zona) y `pelaje_mechones_caja` (el resto, tipo 3). Llevan altura 1 en `coat`: `GameLayer` los quita cuando se ven menos de la mitad de las capas. Solo con todas las capas, como antes las aletas.
- **Flujo común** (`furFlow`): capas y mechones van abajo, y en la cabeza también atrás. Donde la piel mira arriba (lo alto de los hombros) o abajo (bajo los brazos) no hay hacia dónde tumbarse. Ahí van hacia fuera, hacia el brazo y la mano, y arriba también algo atrás. Antes las capas se apilaban rectas y, vistas de lado, se veían sus rayas.
- **Imagen nueva** (`MakeFurCardImage`):
  - subpelo poco opaco (35 %), corto y ondulado;
  - pelo principal que se junta tarde en 1, 2, 2 o 3 puntas según la variante;
  - cuatro pelos de guarda finos, rectos y claros (1,3 a 1,4) que pasan de la punta y marcan la dirección;
  - la raíz se funde hasta la mitad de la imagen;
  - el tono del pelo principal está cerca del de las capas (0,8 a 0,94), y el degradado es suave.
- **En rasante** (`mesh.hlsl`): al principio las capas se desvanecían donde la piel queda de canto; se quitó después (ver «Pelaje macizo y contorno mullido»).
- **Gola y cola**: las tiras de la gola, las mejillas y la punta de la cola también se reparten con disco de Poisson y se dibujan de abajo arriba, con menos giro y vaivén.
  - La gola solo va por delante y a los lados, cerca del eje del cuello. La pieza del cuello baja hasta las axilas y de ahí colgaban tiras de 8 cm como carámbanos; detrás formaban una cortina sobre la espalda.
  - Las de la cola son más cortas y van pegadas a ella: con la cola enroscada tras la espalda también asomaban colgando.
- **Errores por el camino**:
  - Con la cara de la tarjeta hacia dentro, cada mechón se sombreaba como visto por detrás y se veía como una mancha oscura.
  - Con la oclusión de la raíz y el subpelo oscuro, cada mechón era una gota oscura con la punta clara.
- **Resultado**:
  - espalda, brazos y piernas se ven peinados hacia abajo, con las rayas del mapa de zonas y pelos claros que marcan la dirección;
  - sin placas de vidrio ni carámbanos;
  - de cerca, en la espalda aún se distingue cada mechón como una gota con la raíz algo más oscura que la punta.
- **Coste**: más rápido que con las aletas. En las mismas cuatro vistas del editor, sin vsync:

  | Vista | Con aletas | Con mechones |
  |---|---|---|
  | Cuello | 101 FPS | 100 FPS |
  | Perfil | 99 FPS | 109 FPS |
  | Espalda | 98 FPS | 107 FPS |
  | Cola | 111 FPS | 118 FPS |
- Plan de sistemas por calidad: donde decía «12 capas y aletas» (Media y Alta), ahora son **12 capas y mechones tumbados**.

### Pelaje macizo y contorno mullido (2026-12-04)

El usuario vio el pelaje «muy transparentado» y el contorno exacto del modelo.

- **Causa principal** (`SdlGpuBackend.cpp`):
  - El editor pinta el tripulante sobre fondo transparente (alfa 0) y la interfaz lo pega encima con su alfa.
  - La mezcla alfa conservaba el alfa del destino.
  - Fuera del cuerpo opaco el alfa seguía en 0, así que todo pelo que sobresalía del contorno se borraba al pegar. Quedaba la silueta de la malla, cortada a cuchillo.
  - En partida no pasaba, porque allí el fondo es opaco.
- **Arreglo**:
  - Hay un modo de mezcla nuevo, `Blend::Cover`, que usa la tubería suave (pelaje, cejas, pelo). Hace que lo semitransparente también sume cobertura al alfa (uno / uno menos alfa). Sobre fondo opaco el alfa se queda en 1.
  - Sobre fondo transparente el color queda multiplicado por la cobertura, y pegado tal cual saldría un halo oscuro. Por eso `RenderView` pinta esas vistas en una textura aparte (`View::premultiplied`) y al final las divide por el alfa en la que se ve (`PSUnpremultiply`, `post.hlsl`).
- **Más macizo**:
  - Se quitó el desvanecido en rasante de las capas.
  - La imagen de los mechones es más opaca: subpelo al 60 %, pelo principal al 100 %.
- **Mechón en pie**: cada mechón lleva una segunda tarjeta, cruzada con la tumbada, que se levanta desde la piel. Va más estrecha hacia la punta y usa otra variante de la imagen.
  - Se dibuja por las dos caras (índices duplicados al revés). La cara trasera se descarta en el shader, porque `mesh.hlsl` oscurece las caras traseras y salían manchas negras.
  - Visto de canto, cada tarjeta se desvanece (alfa según el plano real del triángulo), para que no se vea como una línea.
- **Resultado**: en perfil y espalda, el borde es un fleco de pelo que rompe la silueta, y la gola se ve entera más allá del cuello. Lo censurado sigue liso, como debe.
- **Coste** (mismas vistas, sin vsync): cuello 96, perfil 101, espalda 98 y cola 111 FPS. Son un 7 % menos que solo con mechones tumbados, por la tarjeta en pie; el paso de división no se nota.

### Mechones de base maciza, anchos variables y sin puntos oscuros (2026-12-05)

El usuario pidió que la base de cada tarjeta fuese más opaca y se degradase hasta la transparencia de la punta. También quería quitar los «puntos gruesos de otro color», subir la densidad y usar anchos variables.

- **Base maciza** (`MakeFurCardImage`): bajo los pelos hay un manto opaco (97 %), de la raíz hasta la mitad del mechón. Se funde hasta los cuatro quintos, se estrecha hacia abajo y tiene los lados suaves. Solo cerca de la punta quedan pelos sueltos.
- **Luz que atraviesa** (`mesh.hlsl`): en los mechones, la luz envolvente y la de contraluz pasan solo cerca de la punta (del 15 % en la base al 100 % desde v = 0,95). Con la luz entera, la base se veía translúcida.
- **Anchos variables** (`AddFurTufts`):
  - Cada mechón mide de 0,55 a 1,8 veces el ancho de su largo. Casi todos son estrechos y algunos anchos, que rellenan con pocas tarjetas. El ancho de base es 0,75 l, de 11 a 25 mm.
  - El disco de Poisson reserva sitio a cada mechón según su ancho (`SkinSpot::gap`).
  - Hay 3 veces menos tarjetas que antes. En una prueba A/B en las mismas condiciones va un 5 % más rápido que con anchos fijos.
- **Color de la zona bajo cada vértice**: la segunda UV ya no es la de la raíz para todo el mechón. Es la de la raíz más lo que el vértice se aparta sobre el plano del triángulo, según cómo cambia allí la UV.
- **Los puntos oscuros** se aislaron por partes:
  - con y sin rayas: salían igual, así que no eran de color de zona;
  - con capas más claras: no cambiaba nada;
  - sin la tarjeta en pie: quedaba solo una mancha en la raíz de cada mechón tumbado.

  Eran los mechones, más oscuros que las puntas de las capas que tapan: la base de 0,77, el pelo de 0,80 a 0,94 y el subpelo de 0,78 a 0,90, frente a ~1,0 de las capas. Ahora la base va a 0,94, el pelo principal de 0,92 a 1,06 y el subpelo de 0,90 a 1,02. La raíz de las hebras de las capas pasó de 0,64 a 0,78, para que lo hondo del pelaje no asome tan oscuro.
- **Queda**:
  - con rayas, aún asoman bajo cada raya algunos mechones del color de la raya. En la depuración, el color de raya de los mechones cae medio mechón más abajo que el de las capas, y tomarlo aguas arriba no lo arregló;
  - algunas tarjetas en pie vistas casi de canto se ven algo más oscuras.
- **Coste**: no hay cifras comparables con las anteriores. Durante estas medidas el equipo tenía carga de fondo (25 % de procesador ocupado), y la misma vista bajó de 98 a ~70 FPS también con los anchos de antes. Con esa carga: cuello 64, perfil 65, espalda 69 y cola 77 FPS. Hay que volver a medir con el equipo en reposo.

### Mechones en dos pasadas y seis capas: más densos y más rápidos (2026-12-05)

El usuario quería más mechones sin perder rendimiento. Las medidas mostraban que el coste está en los píxeles, no en los vértices:
- con 3 veces menos tarjetas, las FPS apenas cambiaron;
- sin capas, la espalda iba a 137 FPS, y con capas y mechones, a 74.

- **Dos pasadas** (`SplitFurTuft` en `AvatarMesh.h`, `mesh.hlsl`), como el pelo en los juegos:
  - Cada pieza de mechones se dibuja dos veces. La maciza va con las piezas opacas (tubería opaca, que quita las caras traseras), solo donde el alfa llega a 0,9, y escribe profundidad.
  - La blanda va después, fundida, y descarta lo que pasa de 0,9 antes de calcular la luz.
  - Lo que queda detrás de la parte maciza (otro mechón o las capas) se rechaza por profundidad. Cada píxel calcula la luz una vez y no dos o tres.
  - Las marcas: altura 2,5 la maciza y 1,5 la blanda.
- **Seis capas con mechones** (`FurShellsShown`): con mechones a la vista basta la mitad de las capas, porque las de arriba quedan tapadas. Va así en el editor y en la partida (`GameLayer`).
- **Densidad**: la separación entre mechones bajó de 0,75 a 0,60 anchos.
- **Efecto visual**:
  - Antes los mechones se pintaban siempre encima de las capas. Ahora su parte maciza se ordena por profundidad con ellas: las capas tapan la raíz de cada mechón y asoma la mitad de fuera.
  - Las manchas de raíz desaparecieron y las rayas salen como bandas limpias.
- **Coste**: A/B en las mismas condiciones, con un 17-20 % de procesador ocupado por otras aplicaciones, sin vsync:

  | Vista | Antes (una pasada, 12 capas) | Dos pasadas, 6 capas | Y además más densos |
  |---|---|---|---|
  | Espalda | 76-83 FPS | 93-106 FPS | 98 FPS |
  | Cuello | 81 FPS | 140 FPS | 104 FPS |

  Las cuatro vistas de siempre, ya con más densidad: cuello 88, perfil 94, espalda 88 y cola 96 FPS.

### Zonas de pelo largo, pelaje parejo y pelos sueltos marcados (2026-12-05)

El usuario pidió tres cosas: zonas con mechones más largos que otras, homogeneizar las manchas en escama (más claras o más oscuras) y dejar como detalle los pelos gruesos sueltos, muy claros o muy oscuros. También pidió capturas desde ángulos que pudieran delatar fallos.

- **Largo por zona**:
  - El mapa `forma` ya lo preveía (R: 0,5 el largo de la zona, 1 el doble), pero el del felino está plano.
  - Encima va ahora `FelineLongFur` (`GameModels.cpp`): un multiplicador por posición en la figura de 1,80. La melena (nuca y lo alto de la espalda) llega a ×2,2 y la gola (pecho alto) a ×1,9, con bordes suaves. Afecta a capas y mechones.
  - Cuando se pinte el mapa en Blender, mandan los dos multiplicados.
- **Mechones largos**: el tope sube de 4 a 8,5 cm y el ancho máximo de 25 a 32 mm. De 3,5 a 7,5 cm el mechón se tumba hasta casi la mitad (`lying`), para que caiga sobre el pelaje y no cuelgue como una hoja.
- **Manchas en escama** (`mesh.hlsl`). Venían de las capas:
  - el tono de cada teja (mechón de las capas) baja de ±8 % a ±2 %;
  - la sombra de su base, de 10 % a 3 %;
  - la raya entre tejas solo quita el 45 % del alfa, porque entera dejaba asomar lo hondo;
  - el ruido de color ancho y fino baja de ±25 %/±9 % a ±8 %/±2,5 %.
- **Pelos sueltos marcados**:
  - Los distintivos de las capas (los «espesos») van de 1,4 a 1,9 de tono; los oscuros, a un cuarto.
  - En las tiras, los oscuros bajan a ×0,30 y los espesos suben a ×1,45.
  - Los de guarda de la imagen de mechones van de 1,55 a 1,75. `kFurCardImageScale` pasa de 1,25 a 1,8, porque con 1,25 se recortaban.
- **Ángulos difíciles** (`angulos.ps1` en el scratchpad: frente, axila, melena, gola, entrepierna, base de la cola, cabeza y hombro):
  - **Halo verdoso** junto al pecho censurado, visto de lado. El desenfoque de la censura sumaba color sin cobertura y la división de la vista lo amplificaba. Ahora usa `Blend::Cover`.
  - **Tiras de la gola, las mejillas y la cola**: de canto se veían como láminas de vidrio blancas. Ahora se desvanecen de canto (más suave que los mechones) y la luz las atraviesa sobre todo cerca de la punta. Aun así, de cerca siguen siendo lo más flojo: salen anchas, claras y lisas.
- **Coste** (sin vsync, 13 % de procesador ocupado): cuello 113, perfil 116, espalda 113 y cola 124 FPS. En los ángulos difíciles, de 90 a 113 FPS.

### Rejilla de prueba y pelaje muy corto (2026-12-05)

- **Rejilla de prueba**: con la variable de entorno `EPS_REJILLA`, las rayas (`marcas 1`) se cambian por una rejilla cada 8 cm (`MakeCoatZoneImage`). Las líneas horizontales salen con el color de las marcas y las verticales (planos x y z) claras. Sirve para ver cómo llega el color a capas y mechones. Se vio que los mechones arrastran las líneas hacia abajo y que las tiras antiguas no siguen el mapa.
- **Pelaje muy corto** (largo ×0,25), lo que se corrigió:
  - **Gola, mejillas y penacho**: con menos de ×0,45 del largo de la raza no se generan; por encima se estrechan con la raíz del largo. Antes quedaban como pinchos más anchos que largos.
  - **Hombros**: la zona clara del tronco y del cuello se cierra a unos 14 cm del centro, y la raya ya no se quita allí como si fuera vientre (deja de quitarse de 13 a 17 cm del centro). Antes, el hombro quedaba claro y sin raya y el brazo oscuro, con un corte dentado en la costura de las piezas.
  - **Lo corto llega al shader** en `surfaceB.w`, que ahora vale el paso entre colores + 2 si las marcas brillan + 4 × lo corto (0 desde ×1, 15 en ×0,25). Con el pelo corto, los pelos distintos son hasta un 60 % menos, un 55 % más cortos y apenas más claros que el resto (sobre la piel casi lisa brillaban como chispas). Cada hebra lleva además un tono propio de ±11 %, un grano mate de pelo raso que de lejos desaparece.
- **Manchas grises de la cara y el cuello**. La cara (hocico, mejillas y la garganta, que es la parte baja de la pieza de la cabeza) no llevaba capas, a la espera de que la cubrieran las tiras de las mejillas. Sin tiras se veía la piel, gris y con poros, en manchas de borde dentado. Ahora la cara lleva capas de un quinto del largo y solo queda sin pelo la punta de la nariz (lo más adelantado de la cabeza).
- **Chispas en la cara con el pelo largo**: al dar capas a la cara, los pelos distintos salían allí igual de largos y claros que en el cuerpo y parecían chispas de escoria. Ahora dependen también del largo del pelo en ese punto (`strandLength`): 1 − largo/1,5 cm, repartido en tres cuartos. Donde el pelo es corto salen hasta un 85 % menos, un 55 % más cortos y con solo un 20 % del brillo de más.
- **Patillas (prueba)**: `CheekRuff` (`GameModels.cpp`) da un campo de 0 a 1 para el pelo de la mejilla. Una banda que nace bajo y detrás del ojo, por delante de la oreja, y que baja en curva hacia la mandibula (cuanto más atrás, más abajo), con bordes suaves; solo por los lados de la cara. Las capas son un 90 % más largas en el centro. Las tiras de mejilla ya no salen de una franja con bordes duros: el disco de Poisson guarda de 1,25 a 0,55 veces la separación según el campo, miden de 4,5 a 9 cm (menos en el borde) y caen más hacia la mandibula que arriba.
- **Patillas: transición y color**: el largo de las tiras crece del borde al centro con c^1,4 (de 3 a 8,5 cm). `CheekRuff` tiene un parámetro `widen`: con 1 ensancha los bordes unos 4 cm y da una **corona** de tiras cortas y estrechas (de 1,4 a 3 cm de ancho) y muy juntas (0,9 de separación), que tapa la raíz de las largas. Los cortos se levantan algo más y asoman por delante de la raíz. Para el color, el crema de la zona clara cuenta un 62 % en tiras y mechones (tipo 4; salían más blancas que las capas). La garganta (piel que mira abajo) lleva el pelo casi entero en las capas.
- **Transición de la textura plana a los mechones**: el largo de la corona nace en ~1 cm (lo que las capas) y sube con la raíz del campo ensanchado y con c^1,3; el disco de Poisson guarda 0,55 veces la separación (antes 0,9): mucho más juntos. El ensanche hacia el ojo baja de 0,14 a 0,08 (las aletas del borde de arriba salían de ahí). Las tiras (gola, mejillas, cola) tienen la base al 30 % de opacidad, entera desde el 40 % del largo (`mesh.hlsl`): ya no se lee el desfase con las capas de debajo. Los mechones tumbados no cambian (necesitan su base maciza para la pasada opaca).
- **Curva exponencial** (`ExpRise` en `GameModels.cpp`): el largo sube desde la superficie con la curva 4^x normalizada, (4^x − 1)/3, y no con una rampa o una raíz. Arranca casi plana, pegada a la textura de las capas, y se empina hacia el centro. x es la media del campo de la corona (ensanchado) y el de la patilla. Se aplica al largo de las tiras (de 1 a 8,5 cm), a su ancho (de 1,1 a 3 cm) y al de las capas de la mejilla (hasta un 90 % más).
- **Integración de cortos y largos**: no hay una línea donde empiecen los mechones largos. (1) Los largos de las tiras se reparten en cada punto de 0,45 a 1,15 del máximo de allí, así que cortos y largos conviven en toda la banda. (2) Un relleno corto y muy junto (separación 0,45, de 0,8 a 3,5 cm, con la misma curva 4^x) cubre toda la corona y el interior de las patillas y tapa la raíz de los largos (`0x6011A006`). (3) Los mechones tumbados de `AddFurTufts` nacen al 50 % del largo en el umbral de 1,2 cm y suben al 100 % hacia 3 cm, para que no aparezcan de golpe.
- **Mechones más mates** (`mesh.hlsl`): brillo de hebra al 40 % en tiras y mechones (tipo 3 y 4), la luz que pasa por la punta, del 100 al 70 %, y el color un 12 % más apagado (las dos pasadas de los mechones por igual).
- **Color de las tiras (rehecho)**: se probó darle a cada vértice la UV de la piel que tiene debajo (`SkinFrame`); se quitó: la raya acababa en la punta y las tiras asomaban claras sobre la raya de las capas. Un pelo lleva el color de donde nace: otra vez la UV de la raíz para toda la tira. En su lugar, el brillo y la saturación se igualan con los de las capas (medido en captura: las tiras salían ~20 % más claras y amarillentas): en `mesh.hlsl`, tipos 3 y 4, saturación ×1,3 y brillo ×0,80, en las dos pasadas.
- **Pendiente (visto de cerca)**: en el borde bajo de una raya, mechones tumbados claros asoman dentro de la raya oscura. Los mechones (`AddFurTufts`) sí toman la UV de la piel bajo cada vértice (así se alinean con las capas, que se inclinan aguas abajo), y sus puntas caen fuera de la raya.
- **Variación de tono** (`mesh.hlsl`, tipos 3 y 4, las dos pasadas igual): ruido suave sobre la UV de la piel, de unos 2 cm: ±16 % de claro-oscuro y ±5 % de calido-frío. Con casillas de hash se leían como cuadros.
- **Pendiente**: aparecen trozos sueltos de raya sobre la zona crema (la UV extrapolada cae a veces sobre una raya vecina) y los mechones siguen viéndose algo separados en el borde bajo la boca.
- **Mechones más juntos**: separación de las tiras largas 0,42 (antes 0,55), relleno corto 0,34 (antes 0,45), garganta y barbilla 0,9 cm (antes 1,1). Coste: de 79–85 a 64–73 FPS con el pelo largo y de 96–106 a 83–96 con el medio (~20 %).
- **Patillas con los mechones tumbados (cambio de sistema)**: las tiras de mejilla, corona, relleno y barbilla se quitaron. Las patillas las hacen los mismos mechones que la espalda (`AddFurTufts`), con su propio largo por vértice (`Fur::tuftLength` = largo de las capas × (1 + 6·cheek), cheek = `ExpRise` de 1,3 × la media del campo de corona y de patilla). Las capas de la mejilla suben solo un 60 %. En `AddFurTufts`: tope 12 cm (antes 8,5), ancho máximo 4 cm (antes 3,2) y caída por peso hasta un 80 % mayor en los muy largos (`lying`). Motivo: la espalda se veía bien y las mejillas no porque las tiras eran otro material (pasada única, normales abombadas, luz distinta, salto de 3 a 5 veces de largo); ahora mejillas y espalda comparten forma, pasadas, luz y escala. Los 8-12 cm quedan como láminas rectas por el borde de la patilla. Coste: de 66–74 a 97–119 FPS (menos tiras solapadas).
- **Garganta**: la pieza del cuello mide solo unos 10 cm, así que los mechones cortos de la garganta (2,6 a 4,2 cm, `0x6011A004`) cubren toda su cara delantera, y otros cubren la piel bajo la barbilla (`0x6011A005`).
- **Pendiente**: con el largo medio queda un trozo de piel oscura con poros en la base del cuello, justo sobre el pecho.
- **Rayita naranja en la mejilla**: un pliegue de la malla (la almohadilla de los bigotes) cortaba la zona clara. En la cabeza, esa zona se calcula ahora con la normal suavizada hacia fuera del centro de la cabeza.

**Pelo de la cabeza (revisado)**: los 10 peinados de MakeHuman y los mechones (4 por jugador) funcionan en la raza humana. En el felino, `MakeOrganicAvatar` quita las piezas `pelo_*` porque están hechas para la cabeza humana y no encajan en la de Tripo: un felino no lleva peinado. Las tiras de pelaje (gola, mejillas, cola) sí cambian con el aspecto (largo, masificación, color de su zona).

## Editor de tarjetas de pelo (2026-12-05)

Petición del usuario: una interfaz pequeña para poner tarjetas de pelo a mano sobre el modelo, cambiar su dirección, largo, grosor, opacidad y demás, con modo simétrico y sin simetría, para experimentar con formas y encontrar las ideales (y pulir la herramienta para el resto de animales).

- **Dónde está**: editor de aspecto > PELO Y MARCAS > **TARJETAS** (`AvatarHairPage::Cards`). Solo cuenta para la raza felina por ahora. La cámara del editor se acerca a la cabeza en esa página; botones `< > + - ^ v CENTRAR` giran, acercan y suben la vista.
- **Cómo se usa**: un clic en la piel pone una tarjeta con los valores de las barras; un clic sobre un punto azul elige esa tarjeta (otro clic sobre ella, la suelta). Las barras cambian la elegida (o, sin ninguna, la plantilla de las siguientes): **Largo** (10 a 200 mm), **Ancho** (6 a 100 mm), **Opacidad** (10 a 100 %), **Dirección** (giro en grados sobre la piel; 0 = hacia abajo), **Separación** (de pegada a la piel a erguida), **Caída**, **Abombado** y **Variante** de la imagen (0 = al azar). **SIMETRÍA: SÍ** pone y cambia también la gemela reflejada en X (el giro se invierte); **PUNTOS** muestra u oculta los puntos; **QUITAR** y **LIMPIAR** borran. Se guardan solas en `%APPDATA%\Epsilon\Nebulosa\tarjetas_pelaje.txt` y valen para todos los felinos (se escalan con la altura).
- **Código**: `game/include/game/FurCards.h` y `game/src/FurCards.cpp` (datos con id y gemela, revisión que entra en `AvatarModelKey`, texto, estado del editor, apuntado con el rayo del ratón contra la piel). `GameModels.cpp`: `AddFurTufts` se partió y su emisor es ahora `EmitTuft(TuftShape)`, el mismo para los mechones generados y los manuales; `NearestSkinSpot` ancla cada tarjeta al punto más cercano de la piel (normal y UV de color de la pieza) y `ManualTuftShape` traduce los valores del editor. Las tarjetas opacas van con los mechones; las demás, en piezas `pelaje_mechones_op1..3` (75, 50 y 25 %) cuyo alfa de color multiplica el de la imagen (`mesh.hlsl`, solo en mechones; en las demás piezas vale 1). Si el editor está abierto, el modelo guarda la malla de la piel (`SetFurPickMesh`) para apuntar.
- **Órdenes de prueba** (sin ventana): `tarjeta poner x y z [giro largo_mm ancho_mm opac% sep% caida% abomb%]` (x y z en la figura de 1,80 m, -Y arriba, +Z delante; la tarjeta se ancla a la piel más cercana), `tarjeta tocar u v` (un clic en la vista, 0 a 1; solo con la página TARJETAS abierta: `--cmd "tripulante 2 1 3"`, y con `--cmd-at` tras el primer fotograma), `elegir id`, `cambiar <largo|ancho|opacidad|giro|separacion|caida|abombado|variante> valor`, `quitar`, `limpiar`, `simetria si|no`, `puntos si|no`, `vista giro zoom altura`, `guardar [ruta]`, `cargar [ruta]`, `lista`. Con `--click F X Y` se prueba el panel de verdad (la vista y las barras). La prueba `Tarjetas de pelo: simetria, edicion y guardado` cubre datos y apuntado.
- **Visto**: un clic en el modelo y el punto cae donde se pinchó (el rayo y la proyección coinciden); una tarjeta sobre la piel es una mecha que sale de ese punto y cuelga con la forma de los mechones. Con pelaje corto (para aislarlas) se ven bien; de lejos o con pelo largo se mezclan con los mechones generados.
- **Pendiente**: mover una tarjeta arrastrándola; copiar los valores de una a otra; formas en S, rizo o torsión (`TuftShape` solo tiene subida, caída y abombado); que los demás animales tengan su juego de tarjetas (hoy el archivo es uno, el del felino) y un botón de «probar con otro pelaje»; el color de las tarjetas con pelaje corto sale algo más oscuro que la piel de alrededor.

## Mechones detallados con forma orgánica (2026-12-09)

Petición del usuario: un mechón detallado para el pelo y el pelaje largo, con la transparencia de los mechones de las películas de animación (mejillas y parecidos), y un sistema para que tengan formas orgánicas y bonitas.

- **Imagen** (`MakeFurLockImage`, AvatarMesh.cpp, 1024 px, 4 variantes: una punta, otra más curva, dos y tres puntas). Cada punta se arma con 5 a 7 mechitas que se juntan desde la raíz (`gather`), cada una con su largo (las de los lados más cortas), su curva y su tono; un manto suave por mechita y unos 520-620 pelos encima: por debajo más gruesos y oscuros, los principales, un 6 % sueltos que se abren hacia fuera y unos pocos más claros. Raíz algo oscura y punta clara y fina, que se desvanece. Se mira con `imagenmechon`.
- **Malla** (`EmitLock`, GameModels.cpp): 9 filas × 5 columnas y su tarjeta de pie en cruz. El eje se integra en 32 pasos y, además de subir, tumbarse y caer, gira de lado (`curl`, en C), hace una S (`wave`), tuerce la cara sobre el eje (`twist`) y levanta la punta en la segunda mitad (`flick`); el ancho crece hasta un tercio y luego se estrecha según `taper`.
- **Generados**: los mechones de más de 4,5 cm (patillas, gola) salen con esta malla y la imagen detallada, curvados hacia fuera del centro del cuerpo, con algo de S y torsión al azar y más punta vuelta cuanto más largos. Rectos, eran losas planas.
- **Editor**: cada tarjeta lleva curva, ondulación, torsión, punta vuelta, afinado e imagen (MECHÓN o DETALLADO). El botón CURVAS muestra sus barras y una **Forma** de partida (Mejilla, Pluma, Flequillo, Rizo, Punta erizada, Recto) que cambia todo menos el sitio, la dirección y la opacidad. La gemela simétrica gira al otro lado. El archivo de tarjetas añade seis columnas al final; una línea antigua carga recta y con la imagen de mechones.
- Piezas: `pelaje_mechones[_caja][_detalle][_opN]`, con la textura de mechones o la detallada.

- **Suavizado, solo en los detallados** (2026-12-09): la imagen lleva dos pasadas de desenfoque de lado a lado y un manto de borde gradual; en `mesh.hlsl` (rama `detailLock`, marcada con `coat.b = 1` en las piezas `_detalle`) no llevan la suerte por columna, la parte maciza empieza en 0,995 de alfa, la raíz se funde hasta un tercio del largo, tienen sombra suave en la raíz y un borde de alfa sin escalón; en `EmitLock` la normal es casi la de la piel. Nada de esto toca los mechones cortos del cuerpo (`AddFurTufts`, `EmitTuft`): un intento de ordenar el azar de esos cambió todo el felino y el usuario pidió deshacerlo. Para comprobarlo: captura del cuerpo antes y después y `diferencia.py` (los píxeles que cambian deben estar solo en mejillas, gola, melena de los hombros y cola).

### Mechones largos ordenados y pelaje cuidado (2026-12-09)

Petición del usuario: que no haya mechones flotando y que el pelaje se vea estilizado, organizado y pomposo («venimos de un contexto civil y organizado»).

- **Mechones largos** (desde 4,5 cm, siempre): peinados justo a favor del pelo, todos de una zona con el mismo largo, anchos (1,3 veces) y abombados, de una punta, con la misma curva suave hacia fuera y la punta apenas vuelta. Su tarjeta de pie sube como mucho 0,6 anchos (con 1,05 sobresalía 4 cm y parecía flotar) y el eje no baja de 1/4 del largo del pelo (hasta 1 cm) sobre la piel. Gastan los mismos números al azar que antes: el resto del pelaje no cambia.
- **Pelaje cuidado** (opción, apagada de serie: botón en la página PELAJE, orden `pelocuidado`, `pelaje-cuidado` en `ajustes.txt`): en los mechones cortos, la variedad viene de un ruido suave en el espacio (celdas de 6 cm) con un 20 % de suerte propia; giro de ±3°, largo de 0,95 a 1,15, anchos de 0,8 a 1,4, más abombados; los pelos sueltos claros (`furThick`) quedan en un tercio y los oscuros (`furDark`) en tres quintos. Apagado, el cuerpo sale idéntico píxel a píxel. Un primer intento de ordenarlos sin opción cambió todo el felino y el usuario lo rechazó: por eso va aparte, para compararlo.

### Mechones 3D macizos (prototipo, 2026-12-09)

Al usuario el pelaje cuidado no le convenció y propuso una topología de crecimiento para mechones 3D, sin tarjetas 2D. Prototipo tras la orden `mechones3d si` (no se guarda; apagado, el cuerpo sale idéntico píxel a píxel):

- **Forma** (`GameModels.cpp`, `EmitSolidLock`): la curva de crecimiento de `EmitLock` (sale de la piel, se tumba, cae por su peso), con 0,62 de su largo, algo más levantada y la mitad de caída. Es un tubo de 10 anillos de 8 lados, de sección elíptica: 0,7 del ancho de la tarjeta, aplanado a 0,6 hacia la piel, más grueso hacia un quinto y afilado seguido hasta la punta. Normales a medias entre el tubo y la piel, para que se ilumine como un volumen de pelo.
- **Crecimiento** (`EmitSolidLockGroup`): cada mechón largo es un guía y dos hijos más cortos y finos a sus lados, que se abren un poco. Primero los hijos y luego el guía encima, como tejas. La suerte de los hijos sale de un hash del índice, así que no gasta la secuencia al azar del resto del pelaje.
- **Textura de surcos** (`MakeFurGrooveImage`, 256², 22 hebras alrededor): relieve suave, tono por hebra y cada hebra acabada en punta a su altura (de 0,72 a 0,99 del largo).
- **Shader** (`mesh.hlsl`, tipos 5 y 6 con el mapa de zonas): opaco, sin las rayas por columna ni el desvanecido de canto de las tarjetas. La punta se trama contra un gradiente entrelazado y el TAA la funde.
- **Lección:** el eje se muestrea en `kRows` filas sobre `kSteps` pasos. `kSteps` tiene que ser múltiplo de `kRows - 1` (hay un `static_assert`): con 10 y 40, ocho filas quedaban sin valor y salían cortinas.
- **Pulido** (escamas y plumas fuera):
  - Largo de 0,78 del de la tarjeta y medio ancho.
  - La raíz nace a 0,4 del ancho y la punta se afila seguida desde un cuarto del largo.
  - Cuatro hijos en vez de dos: los de fuera más cortos (0,66) y abiertos, los de dentro casi tan largos (0,86), con algo de ese y de torsión.
  - Las hebras de la textura se afilan desde casi la mitad y acaban entre 0,58 y 0,99.
  - La sombra de la raíz baja al 82 % en vez del 55 % (salían más oscuros que el pelaje).
- **Reparto y color parejos** (petición: posiciones homogéneas y el color de la superficie de donde nacen, pintable):
  - Con el modo, los mechones largos no salen del reparto de los cortos (separaciones de 0,55 a 1,8 anchos), sino de un disco de Poisson propio, con la separación fija para cada largo de pelo (0,5 anchos de tarjeta), otra semilla y otro generador. Los cortos no cambian (el cuerpo sale idéntico píxel a píxel con el modo apagado).
  - Su forma no lleva suerte: todos peinados a favor del pelo, con el largo de la zona.
  - Todo el mechón lleva en la segunda UV la de su raíz: toma el color de la piel de donde nace en el mapa de zonas (marcas, zona clara), parejo de la raíz a la punta. Si cambia lo pintado (otra marca), cambia con ello.
  - En el shader, los tipos 5 y 6 no llevan los retoques de las tarjetas (saturación +30 % y −20 %, manchas de ±16 % cada 2 cm, crema al 62 %).
  - Medido en captura: el mechón quedaba un 5 % más oscuro que la piel de alrededor; la textura de surcos sube de 0,82 a 0,87 en la raíz.
- **Hijos interpolados** (`mechones3d interp`, idea de los «Interpolated children» del pelo de Blender):
  - Las guías se reparten más separadas (1,3 anchos de tarjeta).
  - Un segundo reparto denso (0,32 anchos, otra semilla) pone hijos de 0,75 del ancho. Cada hijo mezcla la forma de sus tres guías más cercanas, con pesos por la inversa del cuadrado de la distancia: dirección (llevada a su piel), largo (±8 %), subida, caída, curva y punta.
  - Primero se ponen los hijos y luego las guías encima.
  - Resultado: el pelaje sigue de una pieza, sin las islas de un grupo por guía; las guías deciden el peinado y, más adelante, podrán venir peinadas de Blender o moverse con física.
- **Pendiente:** el veredicto del usuario. Si gusta, viene extenderlo al cuerpo, medir FPS contra las tarjetas y que el editor de tarjetas los coloque.

### Pelaje de textura (prototipo B, 2026-12-09)

Según una opinión externa, los mechones 3D macizos se veían muy mal. El usuario pidió un pelaje que se sienta como una textura bonita y orgánica. Entre las hebras tipo Unreal (A: TressFX, semanas de trabajo) y mejorar las capas (B), eligió empezar por B. Prototipo tras `pelotextura si` (no se guarda; apagado, el cuerpo sale idéntico píxel a píxel):

- **Solo capas:** sin mechones (`AddFurTufts`), sin tiras de gola y mejillas y sin tarjetas. 18 capas (`kTexturedFurLayers`) en vez de 12.
- **Patillas en capas:** el largo de las capas de las mejillas llega a 3,2 veces en vez de 1,6.
- **Aletas del contorno** (`pelaje_aletas`, tipo 7):
  - Una tira de pie por cada arista de la piel con pelo, a lo largo de la normal y peinada como las capas, con 0,9 del largo de la capa de arriba y la imagen de hebras de las tiras.
  - Toman el color del mapa de zonas en su raíz.
  - mesh.hlsl solo las deja ver donde la piel se ve de canto (|n·v| < 0,3), a la mitad de opacidad y fundidas en la raíz. Con 1,25 del largo y enteras, el contorno salía a pinchos claros y oscuros.
- **Mechones pintados:**
  - La masificación no baja de 0,55.
  - En la capa, cada mechón del dibujo va de 0,80 en la raíz a 1,10 en la punta, con su tono (±5 %) y el borde algo más oscuro.
  - Va en el color, así que de lejos, con las hebras ya fundidas, sigue viéndose el dibujo en vez de un terciopelo.
  - El modo llega al shader como +64 en `surfaceB.w`.
- **Coste:** en las capturas de 50 fotogramas, de 29 a 44 FPS frente a 46-52 con mechones. Pesan las 6 capas de más y las aletas, que van en la tubería suave. Está pendiente de optimizar: aletas solo en el contorno probable y menos capas de lejos.

#### Picos de dibujo, base y rendimiento (2026-12-09)

Petición: picos de pelaje como en un dibujo, a elegir por el usuario; que la base no se vea recortada y transparente de golpe, y revisar los FPS.

- **Estilo del contorno** (`contornopelo`, `AvatarFurOutline`):
  - `suave`: aletas de hebras, ahora al 70 % y fundidas solo en el 12 % de la raíz. Al 55 % y fundidas hasta un tercio, la base se veía cortada y medio transparente.
  - `picos`: cada aleta es un mechón en punta que dibuja mesh.hlsl: ancho en la base, en punta arriba y algo curvado, con el borde suavizado un píxel y el color de la piel, más claro hacia la punta. Mide de 1,3 a 2,2 veces de largo, va más tumbado a favor del pelo, con la base ensanchada media arista a cada lado, en el 60 % de las aristas. Solo se ve de canto (|n·v| < 0,28).
  - El estilo llega en `surfaceC.z` de la aleta.
- **Rendimiento** (cara de cerca, 300 fotogramas, sin vsync):

  | Variante | FPS |
  |---|---|
  | Mechones y tiras | 117-131 |
  | 18 capas, sin aletas | 81 |
  | 18 capas, con aletas | 74 |
  | 12 capas, sin aletas | 105 |
  | 12 capas, con aletas | 94 |

  Lo que pesa son las capas (unos 25 FPS por cada 6) y luego las aletas (unos 10). 14 capas se ven casi igual que 18: quedan de serie, con 84 FPS (picos 86). Las aletas se descartan en el shader antes de leer texturas cuando la piel no se ve de canto.
- **Pendiente:** las capas siguen siendo lo caro de cerca. Hay dos opciones: capas a la mitad donde el pelo es corto, o menos capas según la distancia, que ya existe (FurLayersFor). En la cola, los picos salen como astillas grandes.

#### Contorno opaco, sin halo (2026-12-10)

El usuario señaló un transparentado en la base de todo el modelo. La causa no eran las aletas: de lejos, cada capa era una lámina pareja con un alfa que baja con la altura. De frente se suman y tapan, pero en el contorno se veía el fondo a través de ellas.

- **Mechones macizos** (mesh.hlsl, solo con el pelaje de textura): el cuarto de abajo de las capas es opaco. De ahí arriba, cada mechón de la masificación es opaco y se estrecha hasta acabar en punta a su altura (0,72 a 1), con el borde deshilachado por sus hebras. El contorno son puntas de pelo.
- **Solo en el contorno:** se aplica donde la piel se ve de canto (|normal · vista| de 0,70 a 0,35). De frente, los mechones macizos parecían escamas.
- **Sin motas:** con menos de 0,28 de radio el mechón se corta (era más fino que el salto entre capas), y los pelos distintivos solo se pintan donde hay mechón.
- **Pelo muy corto** (menos de 4 mm, entero desde 1,1 cm; hocico y cara): como siempre, porque en mechones se veía empedrado.
- **Aletas:** solo con `contornopelo picos`. Con el contorno suave sobraban: ensuciaban el borde a franjas.
- **FPS** (cara de cerca, 300 fotogramas, con el equipo en uso): 96, frente a 84 con aletas y 131 con mechones y tiras.

#### Picos macizos y estilo en el editor (2026-12-10)

- **Conos en vez de aletas:** un pico plano por arista se veía de lado como una astilla. Ahora cada pico es un cono curvo de 20 triángulos, repartido con una separación mínima según el largo del pelo, con la normal y el color de su raíz. En la cola, al 60 % del largo.
- **Brillo:** el de borde va al 15 % y el de hebra al 25 % en los picos; enteros los dejaban amarillos.
- **Estilo:** el ajuste `pelaje-estilo` (0 mechones, 1 textura, 2 picos de dibujo) se elige con tres botones en «Pelo y marcas» → «Pelaje» y se guarda. Como el pelaje cuidado, es de quien mira: vale para todos los tripulantes y no viaja por la red. Los dos últimos piden el pelaje semirrealista.

#### Contorno sin escalones (2026-12-10)

El usuario prefiere el contorno opaco de las capas, por orgánico, y rechazó los picos por rígidos: se quedan solo como estilo aparte. Faltaba el escalonado, que venía de la separación entre capas (varios milímetros en las mejillas).

- **Capas intermedias:** una entre capa y capa donde el pelo pasa de 14 mm y tres desde 26 mm, solo con esos triángulos. mesh.hlsl las reconoce por el tipo + 0,25, las descarta donde la piel se ve de frente y pinta solo el mechón macizo. Desde lejos no se dibujan.
- **Capas enteras:** 10 de serie en vez de 14, porque se ve igual.
- **FPS** (cara de cerca, 300 fotogramas, la misma tanda): mechones y tiras 120; textura con 14 capas 66, con 12 capas 74, con 10 capas 84.
- **Frente y pelos sueltos:** el pelo de la frente va al 40 % del largo, y los pelos distintivos claros, algo más finos (0,0019 en vez de 0,0022) y apagados. Vale para todos los estilos.

#### Rayas del cuello y pelos sueltos (2026-12-10)

- **Rayas rectas del cuello:** eran hebras claras y oscuras que, en la gola (casi el doble de largo), se estiran rectas de capa en capa, todas paralelas. Se comprobó dejando un solo tono. Desde 22 mm de largo las hebras y el sombreado de los mechones se van igualando (entero a 38 mm); cada mechón se ladea un poco, el cuello lleva el largo del torso y, en el pelaje de textura, el flujo pasa de un lado al otro en 6 cm en vez de partirse en el centro.
- **Pelos distintivos:** casi justo a favor del pelo (desvío de 0,12 en vez de 0,30, y menos curvos), de 1,1 a 1,4 de tono y con un 75 % menos de brillo de hebra.

- **Línea horizontal de la garganta:** lo bajo de la cabeza mira al frente y contaba como cara (2 mm de pelo), pegado a los 27 mm del cuello. En el pelaje de textura, el largo de la cabeza pasa al del cuello en los 6 cm de la unión.
- **Dirección de los pelos distintivos:** el mapa de zonas (B y A) solo sabía «hacia abajo», y las capas se abren hacia fuera donde la piel mira arriba o abajo (pecho alto, hombros). Ahora lleva el mismo flujo que las capas, con el peso de la punta; el desvío al azar baja a 0,06.
- **Espalda como las mejillas** (pelaje de textura, felina): el torso y el cuello llevan una marca de espalda (lo que mira atrás por encima de la cintura, 0 a 1, en el byte alto de lo que era la densidad). Ahí el pelo mide hasta 1,7 veces más y los mechones macizos se pintan también de frente, al 72 %, más deshilachados y sin el alisado del pelo muy largo.
- **Cuña lisa junto a la axila:** la máscara de la censura (`PSCensorMask`) contaba la cara interior de las capas de pelo del pecho, que desde la espalda asomaban por el costado. Las capas vistas por detrás ya no cuentan; la piel y su zona censurada siguen igual.

#### El pelaje tapa lo de detrás (2026-12-10)

El pelaje de textura se transparentaba donde se cruzan dos partes (brazo y torso, cola y cadera). La tubería suave no escribe profundidad y las capas se dibujan por altura (todas las 1 del cuerpo, luego las 2…): las altas de lo que está detrás se pintaban encima de las bajas de lo que está delante. Ahora esas capas (`FurWritesDepth`, RenderTypes.h) van por `meshFurPipeline_`, igual que la suave pero escribiendo profundidad; en el contorno, lo que tiene menos del 35 % de alfa no se pinta, para que no deje un cerco. Cejas, pestañas, tiras y mechones siguen como estaban. La máscara de la censura se compara con esa profundidad, así que el pelo de delante también la tapa.

#### El estilo Mechones lleva las capas de textura (2026-12-11)

Mechones se veía granulado: repartía tarjetas cortas por todo el cuerpo, que en el vientre además salían naranjas sobre crema. Ahora los tres estilos usan las capas de textura y Mechones (`AvatarFurLocks`) le añade los mechones sueltos solo en las mejillas, acostados a favor del pelo y casi del largo de las capas: los del cuello, los hombros y el pecho nacían en la piel y asomaban despegados. El estilo de serie es Textura (`furStyle = 1`). `furTextured` sin capas de textura queda solo para las pruebas. Con pelaje de textura, los mechones no reducen a la mitad las capas.

#### Rayas de tigre y de atigrado (2026-12-11)

Primer cambio de los motivos ya hechos. La lista de marcas (`AvatarMarks`) sigue abierta: un motivo nuevo va al final del enum, con su nombre en `Name(AvatarMarks)` y su dibujo en `MakeCoatZoneImage` (`AvatarMesh.cpp`). El juego hace su mapa de zonas al arrancar, como los demás.

- **Cómo son** (lo investigado):
  - **Tigre:** rayas verticales de grosor y separación irregulares, muchas dobles, que bajan del lomo y se afilan antes del vientre. El vientre, la garganta, el hocico y una mancha encima de cada ojo son blancos. La cola lleva anillos y la punta negra.
  - **Atigrado caballa:** rayas finas y paralelas que bajan del lomo, una línea oscura por el espinazo, collares en el pecho, anillos en patas y cola, la «M» de la frente y una línea detrás de cada ojo.
- **Cómo se dibujan:**
  - Cada raya es una banda con su centro. El campo del mapa (R) es la distancia al centro menos el medio grosor, en metros.
  - Cada raya, por su número, tiene su grosor (±30 %). En el tigre, el 40 % salen dobles: dos finas con un hueco en medio.
  - La posición va torcida por ruido a dos escalas, así que la separación es irregular. En el tronco, la raya baja hacia delante, del espinazo al costado (`frontness`), y cada una se corta a su altura (`reach`).
  - En los brazos, las rayas cruzan el brazo en su postura de reposo, abierto unos 50°.
  - En la cabeza del tigre: líneas apiladas en la frente, tres rayas por mejilla solo por fuera del hocico, bandas en la nuca y blanco encima de los ojos y en las mejillas.
- **Se ajusta en vivo, sin rehacer el mapa:**
  - **Color libre** (`markRgb`): paleta y barras de tono, saturación y brillo.
  - **Grosor** (`markWidth`): corre el borde hasta 6 mm.
  - **Paso entre colores** (`coatBlend`, el de siempre).
  - **Zona clara** (`lightTone`): 0 sin ella, 50 crema, 100 casi blanca.
  - El grosor y la zona clara viajan empaquetados en `surfaceA.x`, por debajo de 0,5, que por encima sería un asteroide: `(1 + grosor + 101 × zona) / 10202 × 0,49`. `mesh.hlsl` los deshace.
- **Aspecto:** 5 bytes más (222 cifras). Los aspectos de antes toman el color de su paleta, con grosor y zona clara en 50. El protocolo de red pasa a 15.
- **Pendiente:**
  - El tamaño de las rayas y otra semilla de dibujo, que obligarían a rehacer el mapa.
  - Las mismas marcas en las demás razas, que necesitan su UV única.
  - Leopardo y lince (cambios 3 y 4).

