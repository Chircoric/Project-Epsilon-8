# Tripulante (avatar del jugador)

`avatar.blend` es la fuente del tripulante que se ve en el editor TRIPULANTE y a pie. El juego lee `game/assets/modelos/avatar.bin`, que sale de aquí con `exportar_avatar.py`, y mezcla sus formas según el aspecto elegido (`game/src/AvatarMesh.cpp`).

## Qué hay dentro

- **`cuerpo`**: humano de MakeHuman/MPFB (malla base `hm08`, CC0: ver `LICENCIAS.md`), de 1,80 m, de pie en el origen y mirando a -Y. Sus formas (shape keys):
  - Género aparente: `femenino`, `masculino`.
  - Barras del editor: `<barra>_mas` y `<barra>_menos` para `profundidad`, `hombros`, `espalda`, `brazos`, `cuello`, `cintura`, `abdomen`, `cadera`, `gluteos`, `piernas`, `muslos`, `pantorrillas` y las de la columna (`lumbar`, `dorsal`, `cuello_avance`). `musculo`, `grasa` y `pecho` tienen una por género (`_f` y `_m`). (`esbelta`, `robusta`, `atletica` y `corpulenta` son las complexiones antiguas: ya no se exportan.)
  - Cara: `redonda`, `alargada`, `angulosa`, `cuadrada`, `corazon`.
  - Rasgos de la cara (barras de la pestaña Cara, `construir_rasgos.py`, de los objetivos CC0 de MPFB): `rasgo_<barra>_mas` y `_menos` para frente, sienes, cejas, pómulos, mejillas, nariz, mandíbula, barbilla, labios, boca y orejas. Solo los heredan las piezas pegadas a la cara (ojos, pestañas y cejas), no la ropa.
  - Raza: `craneo_felino`, `craneo_canido` (lobo y zorro), `craneo_saurio`, `craneo_cervido`, `craneo_leporido`, `craneo_aviar`, y `orejas_ocultas` (recoge las orejas humanas bajo las de animal).
- **Colecciones `orejas`, `colas`, `rostro`**: orejas de animal, colas, cuernas, cresta y pico, medidas sobre el cuerpo.
- **Colección `equipo`**: ojos, cascos, pelo, sombreros, armaduras y prendas. Salvo los ojos, `ropa_interior` y los diez peinados de abajo, todavía son las piezas toscas del primer maniquí y hay que rehacerlas.
- La **base está censurada**: el cuerpo no marca anatomía, tampoco al mover las barras (`censura.py` alisa cada forma con la misma operación, para que las mezclas sigan lisas). En el juego, la ropa «Ropa interior» enseña la piel con `ropa_interior` encima.
- Al exportar, las armaduras, las prendas, la mochila, los tanques y las colas **heredan las formas del cuerpo** que tienen debajo (la mochila, los tanques y las colas se mueven enteros).

## Peinados

Diez peinados son del sistema de MakeHuman (CC0, ver `LICENCIAS.md`) y los pone `construir_pelo.py`. Los otros cuatro (`pelo_rapado`, `pelo_cresta`, `pelo_rastas` y `pelo_mono`) siguen siendo piezas lisas del maniquí.

| Pieza | En el juego | MakeHuman |
|---|---|---|
| `pelo_corto` | Corto | `short01` |
| `pelo_revuelto` | Revuelto | `short02` |
| `pelo_flequillo` | Flequillo | `short03` |
| `pelo_atras` | Hacia atrás | `short04` |
| `pelo_afro` | Afro | `afro01` |
| `pelo_melena` | Melena corta | `bob01` |
| `pelo_recto` | Melena recta | `bob02` |
| `pelo_largo` | Largo | `long01` |
| `pelo_coleta` | Coleta | `ponytail01` |
| `pelo_trenzas` | Trenza | `braid01` |

- Cada uno se coloca con su `.mhclo` sobre el humano neutro y **hereda las formas del cuerpo** de la piel cercana (barras, caras, columna y cráneos), sin quedar por debajo de ella. No toman `orejas_ocultas`.
- La forma `bajo_sombrero` aplasta la coronilla; el juego la pone con la gorra y el sombrero de ala.
- La textura (`game/assets/modelos/pelo/`) va en gris de 1024 px: el color elegido la tiñe (avivado por `kHairLift`, en `GameModels.cpp`) y lo transparente se recorta. Cada tira se dibuja por las dos caras (`ShowBothSides`).
- Para retocar uno a mano, ten en cuenta que volver a ejecutar `construir_pelo.py` lo rehace.

## Censura

Son dos cosas, las dos en `censura.py`, y de momento van juntas:

| Función | Quién la usa | Qué hace |
|---|---|---|
| `alisado` | `construir_barras.py` | Alisa la geometría (pezones y entrepierna) en todas las formas. Queda grabada en `avatar.blend` |
| `pesos_desenfoque` | `exportar_avatar.py` | Da a cada vértice dos pesos de 0 (nítido) a 1: el de la cadera (toda la franja, con entrepierna y glúteos, y el arranque del pliegue por detrás) y el del pecho por delante |

El de la cadera se aplica con cualquier género; el del pecho, con todos menos la categoría **Masculino** del género aparente (más de 80; `AvatarCensorsChest`). El juego desenfoca mucho los píxeles visibles según esos pesos cuando la piel está a la vista sin ropa (radio: el 12 % de la altura de la figura en pantalla, `kCensorBlurPerHeight` en `AvatarMesh.h`). Respeta la silueta y lo que haya delante, en el mundo, en el editor y en las cámaras de la nave. Hoy ninguna mecánica quita la ropa: se prueba con el comando `sinropa` (`docs/pruebas.md`).

Las zonas son cajas en las posiciones de la forma base (1,80 m, Z arriba, -Y delante), así que siguen a todas las formas y barras. Para cambiarlas se edita `pesos_desenfoque` y se vuelve a exportar; no hace falta tocar `avatar.blend`. Las pruebas del juego comprueban que el centro de las zonas va a peso 1.

**`avatar.bin`, versión 3:** tras las formas de cada pieza hay un byte de atributos; con el bit 0, sigue un byte por vértice con el peso de la cadera; con el bit 1, otro con el del pecho, con el bit 2, el nombre de la imagen de la pieza y dos decimales por vértice con sus coordenadas, y con el bit 3, un byte con cuántas y un `u32` por cada una: los vértices de la pieza que son las puntas del pecho (solo el torso). El juego aún lee las versiones 1 y 2.

**Pezones masculinos.** Con la categoría «Masculino» y sin ropa, el pecho no se desenfoca y lleva dos manchas suaves y apagadas de color, la areola y el pezón, pintadas sobre la piel: la malla sigue alisada, sin relieve. La imagen es `game/assets/modelos/piel/areola.png` (la dibuja `generar_areola.py`, a mano o con Python normal, sin Blender): blanca, con una mancha en cada punta del pecho, y **multiplica** el color de piel elegido, así que sirve para todos los tonos. El torso lleva en `avatar.bin` (bit 3) los dos vértices que son las puntas del pecho (`PUNTAS` en `censura.py`), y el juego reparte sus coordenadas con un plano visto de frente colocado sobre ellas (`ApplyNippleMap`): sigue al pecho en cualquier forma y la mancha crece con la separación de las puntas. Quitar el alisado no vale: de perfil se marcaría el relieve, y en el cuerpo femenino sobresale hasta 27 mm (se vería a través del traje).

Los genitales no existen ni en la malla ni en las texturas.

## Esculpir las razas

Las formas `craneo_*` son una **base lisa** con las proporciones del cráneo de cada animal. El detalle se esculpe a mano encima:

1. Abre `avatar.blend` y selecciona `cuerpo`.
2. En Propiedades → Datos de objeto (el triángulo verde) → **Shape Keys**, elige la forma de la raza, por ejemplo `craneo_felino`, y pon su **Value** a 1. Deja las demás formas a 0 para no mezclarlas.
3. Pasa al modo **Sculpt** (Ctrl+Tab o el menú de modos). Lo que esculpas se guarda en la forma activa.
4. La simetría en X ya está activada (botón de la mariposa, arriba a la derecha).
5. Pinceles útiles: **Clay Strips** para levantar volumen (hocico, pómulos, cejas), **Smooth** (Mayúsculas) para suavizar, **Grab** (G) para mover masas grandes, **Crease** para pliegues y **Inflate** para mejillas. Ctrl invierte el pincel (hunde en lugar de levantar).
6. Para aislar la cabeza: Alt+B y un rectángulo alrededor, o en Sculpt, **Ocultar** (H) lo que no sea cabeza.

**Reglas para que siga funcionando en el juego:**

- **No añadas ni borres vértices.** Esculpir sí; **Dyntopo**, **Remesh** y **Multires aplicado** no, porque rompen las formas.
- Esculpe solo la cabeza y el cuello; el resto del cuerpo debe quedar como está.
- Para comparar con la cara humana, baja el **Value** de la forma a 0 y vuelve a subirlo.
- Las orejas, los ojos y el pico son piezas aparte: si cambias mucho la cabeza, se pueden recolocar (pídemelo).

**Para verlo en el juego**, guarda y ejecuta (o pídemelo):

```
blender --background avatar.blend --python exportar_avatar.py
```

Después hay que compilar el juego, que copia `avatar.bin` junto al ejecutable. Para probar sin compilar, cópialo a mano a `out\build\x64-sdl-release\modelos\`.

## Rehacer desde cero

Los scripts, en orden, sin ventana (`blender --background avatar.blend --python ...`):

1. `construir_avatar.py`: el maniquí viejo y las piezas de equipo (machaca `avatar.blend`).
2. `construir_humano.py`: cambia el maniquí por el humano de MPFB (necesita la extensión MPFB) y recoloca las piezas.
3. `construir_razas.py`: orejas de animal, colas, cuernas, cresta, pico y ojos.
4. `construir_craneos.py`: las formas `craneo_*`. **No machaca las que ya existen** (lo esculpido se conserva), salvo con `REHACER = True`.
5. `construir_barras.py`: las formas de las barras del editor, desde las deformaciones de MPFB (necesita la extensión), y las de la columna, calculadas. La primera vez pasa el cuerpo a edad adulta plena y censura las formas anteriores. Se puede repetir: rehace solo las suyas. La intensidad de cada barra está en la tabla `FUERZA`.
6. `construir_base.py`: rehace la pieza `ropa_interior` con las formas del cuerpo.
7. `construir_pelo.py`: los diez peinados y sus texturas (necesita la extensión MPFB, que los trae). Sustituye los que ya estuvieran.
8. `construir_ojos.py`: los ojos (`ojos`, el blanco, e `iris`), las pestañas `pestanas_1` a `4` y las cejas `cejas_1` a `6` de MakeHuman, y sus texturas en `game/assets/modelos/ojos/` (necesita la extensión MPFB; sin `--factory-startup`). Sustituye los que ya estuvieran y quita la esfera `ojos` vieja.

La oclusión ambiental de la piel y de los ojos sale de `hornear_oclusion.py` (Cycles, cuerpo base sin pelo ni ropa, con los ojos puestos; `--factory-startup`, unos 40 s). Escribe `oclusion_piel.png` y `oclusion_ojo.png` aquí, y `generar_piel_mh.py` y `construir_ojos.py` las usan: oscurecen cuencas, pliegues, comisuras, orejas y el blanco del ojo bajo el párpado. Si cambias el cuerpo o los ojos, vuelve a hornearla antes de regenerar las pieles y los ojos.

Las pieles no son un paso de `avatar.blend`: `generar_piel_mh.py` hace cada `game/assets/modelos/piel/piel_color_*.png` desde una piel fotográfica de MPFB (`blender --factory-startup --background avatar.blend --python generar_piel_mh.py -- young_caucasian_female clara_0`; las seis órdenes, en su cabecera). El cuerpo y lo texturado de la cara salen en `avatar.bin` con sus coordenadas y la imagen vacía (bit 2): la textura la elige el juego según el aspecto (tono → foto clara u oscura, arrugas, pestañas y cejas).

Si se cambia alguna forma del cuerpo (por ejemplo, al añadir `cuerpo_<raza>`), vuelve a ejecutar `construir_base.py` y `construir_pelo.py` para que la ropa interior y el pelo la sigan; lo mismo tras esculpir un cráneo. Ni 5, ni 6, ni 7 tocan el cuerpo ni le añaden vértices (5 y 6 tampoco la cabeza).

**Cuidado:** los pasos 1 a 3 rehacen el cuerpo y borran lo esculpido. Cuando ya hayas esculpido, solo se ejecutan 5, 6 y 7 (si hace falta) y `exportar_avatar.py`.

## Mechones

En «Pelo y marcas → Mechones» cada jugador puede mover hasta cuatro mechones de los peinados de malla. Un mechón es un punto de la cabeza, una dirección de empuje, un grosor y, si se quiere, su reflejo al otro lado (`HairLock` en `Avatar.h`). `ApplyHairLocks` (`AvatarMesh.cpp`) empuja los vértices cercanos con una caída suave y rehace las normales; no hay formas ni datos nuevos en `avatar.bin`. Viaja con el aspecto (152 cifras; protocolo 10).

## Cuerpo entero de una raza (Tripo3D)

`construir_cuerpo_raza.py` mete en `avatar.blend` el cuerpo completo que Tripo hizo de una raza como el objeto `cuerpo_<raza>` (por ahora `cuerpo_felino`, macho, de `referencias/felino_Cuerpo_Completo_macho_v1.glb`):

```
blender --background avatar.blend --python construir_cuerpo_raza.py -- felino referencias/felino_Cuerpo_Completo_macho_v1.glb avatar.blend
blender --background avatar.blend --python exportar_avatar.py
```

- Se escala a 1,80 m, se apoya en el suelo y se pone donde está el torso del humano; no lleva formas ni esqueleto (pieza fija).
- Los abdominales, los pezones y el relieve granuloso de las piernas se alisan (Laplace con peso que baja en los bordes). Se reduce de 299 mil a ~33 mil triángulos en dos pasadas sobre la misma malla (cara y manos protegidas): reducir por trozos dejaba grietas.
- `exportar_avatar.py` lo parte en las mismas zonas que el humano (`cuerpo_<zona>_felino`, `cabeza_felino`) con el mismo desenfoque de cadera y pecho. Sin UV: color liso.
- `GameModels.cpp` (`MakeOrganicAvatar`) lo usa en lugar del humano cuando la raza es felina y quita lo pegado a la cabeza humana (ojos, cejas, pestañas, pelo, orejas, sombreros). **Pendiente:** ojos, pelo y sombreros para esa cabeza, barras de complexión y género (es un cuerpo masculino fijo), piel con textura.

### Formas del cuerpo de una raza (`formas_cuerpo_raza.py`, probado y descartado por ahora)

**Estado (2026-12-03): el resultado se veía mal y se restauró el `avatar.blend` y el `avatar.bin` anteriores; el script queda sin aplicar hasta que esté la herramienta nueva.** Sin formas, el cuerpo de Tripo era una pieza fija y las barras (musculatura, grasa, cadera, pecho, columna...) solo lo ensanchaban. `blender --background avatar.blend --python formas_cuerpo_raza.py -- felino` le da las mismas formas que tiene el humano (género, `<barra>_mas`/`_menos`, `_f`/`_m`, columna), y después `exportar_avatar.py`:

- Cada vértice toma el desplazamiento de la piel humana más cercana (punto más cercano de la superficie y pesos baricéntricos); lo que queda lejos (cola, orejas) se mueve cada vez menos (a 12 cm, nada), el campo se suaviza sobre la malla y de la cabeza hacia arriba todo se mueve igual.
- El cuerpo de Tripo es macho: la `Basis` pasa a ser el neutro (macho menos lo que suma `masculino`), de modo que con género 100 sale el cuerpo de Tripo tal cual y con 0 uno femenino. Las posiciones originales quedan en la propiedad `pos_macho` del objeto; el script es repetible.
- Cuando haya una hembra de Tripo, sus formas deben sustituir a las transferidas (`femenino`).
- Cada raza nueva: `construir_cuerpo_raza.py`, luego este script, `construir_ojos_raza.py` y `exportar_avatar.py`.

### Ojos de una raza (`construir_ojos_raza.py`)

Tripo esculpe los párpados pero no trae globos oculares. `blender --background avatar.blend --python construir_ojos_raza.py -- felino avatar.blend` crea `globo_felino` (blanco), `retina_felino` (iris, del color de ojos del jugador) y `pupila_felino` (ranura vertical), colocados en las cuencas medidas con rayos (`RAZAS` en el script). Luego `exportar_avatar.py`. El juego los dibuja con `AvatarPieces` (`AvatarMesh.cpp`) y se los salta si faltan en el `avatar.bin`. Pendiente: pelo, cejas y pestañas para esa cabeza.

### Pelaje por capas de los híbridos

`uv_pelaje.py` da a `cuerpo_<raza>` (al construirlo), a `cola_*` y a `orejas_*` (al exportar) una UV de caja con baldosa de 10 cm. El juego (`GameModels.cpp`, `MakeOrganicAvatar`) pinta sobre lo que va del color de la piel copias de la malla hinchadas a lo largo de la normal, con las texturas de hebras de `MakeFurImages` (`AvatarMesh.cpp`, sin archivos). Opción gráfica «Pelaje de los híbridos» (`pelaje 0|1` en `ajustes.txt`): 0 texturizado (base con hebras + 3 capas), 1 semirrealista (12 capas; por defecto de Alta arriba). Largo por pieza en `furLength`. Pendiente: mechones con las mallas `pelo_*` (mejillas, gola, punta de la cola) y dirección de las hebras.

## Los cuerpos de todas las razas (`construir_cuerpos_tripo.py`, 2026-12-08)

Las 12 razas híbridas llevan cuerpo entero de Tripo3D, de macho (`cuerpo_<raza>`) y de hembra (`cuerpo_<raza>_h`); el cocodrilo, uno solo. El juego elige el de hembra con el género aparente por debajo de 50 (`AvatarBodyId`).

```
blender --background avatar.blend --python construir_cuerpos_tripo.py -- avatar.blend [cuerpo ...]
blender --background avatar.blend --python exportar_avatar.py
```

- Escala por la altura de los ojos (1,685 m), no por la total: la liebre mide 2,1 m con orejas.
- Alisa la ropa interior esculpida, abdomen, pecho, entrepierna y piernas; en la aviar, las plumas del cuello y el pecho. El pompón de la liebre hembra pasa a ser `cola_leporida`, que llevan los dos.
- La zona de cada cara va en el atributo `zona`; los brazos se siguen desde los dedos, así que el ángulo del brazo da igual.
- Ojos pegados a la cuenca (`globo_`, `retina_`, `pupila_`) y ropa interior propia (`interior_<cuerpo>`).
- **El felino macho no se rehace** (lleva la UV única del pelaje); solo se le alisó la ropa interior sin tocar la topología. Sus mapas de cobertura y las tarjetas no se aplican a la hembra.
- Sauria, aviar y cocodrilo no llevan pelaje por capas.
- Siguen sin formas: las barras de complexión no cambian estos cuerpos. Sin pelo, sombreros ni cascos sobre sus cabezas.
