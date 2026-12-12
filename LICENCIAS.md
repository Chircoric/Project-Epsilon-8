# Licencias

Copyright (C) 2026 Chircoric.

Epsilon Infinite (el motor y el juego Nebulosa) usa tres licencias, según lo que sea cada cosa.

| Qué | Licencia | Texto |
|---|---|---|
| **Código**: `engine/`, `game/src`, `game/include`, `tests/`, `demo/`, `tools/`, shaders `.hlsl`, `CMakeLists.txt`, `cmake/` y los scripts `construir_*.py` | **GNU AGPL v3** (`AGPL-3.0-only`) | [LICENSE](LICENSE) |
| **Recursos propios**: modelos (`.gltf`, `.bin`, `.blend`), texturas, sprites, sonidos y capturas, más la documentación de `docs/` | **CC BY-SA 4.0** (`CC-BY-SA-4.0`) | [LICENSES/CC-BY-SA-4.0.txt](LICENSES/CC-BY-SA-4.0.txt) |
| **Fuentes tipográficas** de `game/assets/fonts/`: **Epsilon Basics** (`tools/fuente_epsilon.py`), **Epsilon Holo** y **Epsilon Xeno** (`tools/fuentes_holograma.py`), las tres propias | **SIL OFL 1.1**; cada una con su `OFL-*.txt` | `game/assets/fonts/` |

Cada archivo de código lleva su cabecera `SPDX-License-Identifier`.

## Recursos propios (CC BY-SA 4.0)

Los modelos, texturas y sonidos son obra original, hecha para el juego, salvo lo CC0 de terceros que se anota más abajo:

- **Modelos**: hechos en Blender y exportados a glTF. Los fuentes `.blend` y los scripts que los construyen están en `assets/modelos/`.
- **Texturas PBR** (`color`, `normal` y `orm`): generadas por código con numpy desde el texto `nave_texturas` del `.blend` de la nave, y las de `franja_aviso`, `compuerta_carga` y `montaje_torreta` con scripts propios. No hay texturas de bancos externos (ambientCG, Poly Haven y similares).
- **Sonidos**: sintetizados con `tools/sfx_ui.py`, sin muestras de terceros. Ver `game/assets/audio/ui/LICENCIA-audio.txt`.
- **Música**: compuesta por el autor. Los temas generados con `tools/musica_chiptune.py` (estilo arcade/chiptune) no llevan muestras ni melodías de terceros. Los temas hechos en Cakewalk Sonar con sus instrumentos incluidos siguen la excepción de la sección «Excepción: instrumentos de Cakewalk Sonar». Ver `game/assets/audio/musica/LICENCIA-musica.txt`.
- **Sprites de planetas** de `assets/modelos/*.png`: generados con `tools/generar_modelos.py`.
- **Cuerpos de las razas híbridas** (`assets/modelos/avatar/referencias/*.glb`, y de ellos `avatar.blend` y `avatar.bin`): generados por el autor con Tripo3D en un plan de pago; propios, CC BY-SA 4.0 (2026-12-08).
- **Peinados de prueba** de `assets/modelos/avatar/referencias/peinados/`: generados a partir de descripciones propias con Tripo3D, en un plan de pago (2026-12-01).
- **Armaduras, trajes, rig y pruebas** de `assets/modelos/avatar/referencias/armaduras/` y `rig_tripo/`: modelos generados por el autor con Tripo3D en un plan de pago, y capturas y guiones propios; CC BY-SA 4.0. `referencias/muestra-piel-foto/` es un prototipo propio sobre las pieles, ojos y pestañas CC0 de MakeHuman de la tabla de abajo.
- **Humanos y lote de ropa originales** de `assets/modelos/avatar/referencias/humanos/`: modelos detallados generados por el autor con Tripo3D en un plan de pago; propios, CC BY-SA 4.0.

Para reutilizarlos hay que dar crédito, indicar los cambios y compartir lo derivado con la misma licencia. Crédito sugerido:

> Nebulosa (Epsilon Infinite), de Chircoric, bajo CC BY-SA 4.0: <https://github.com/Chircoric/Project-Epsilon-8>

## Recursos de terceros: solo CC0

**Antes de añadir un recurso nuevo**: tiene que ser propio o **CC0** (dominio público). Se admiten modelos, texturas y sonidos CC0 de terceros, por ejemplo los de MakeHuman/MPFB. **No se admite nada que exija crédito o comparta igual**: ni CC BY, ni CC BY-SA, ni GPL/AGPL, ni licencias propias de una web («gratis para uso comercial» tampoco vale).

Cada recurso CC0 de terceros se anota en esta tabla **antes** de subirlo, con su autor, su origen y la línea de licencia que declara el propio archivo (en MakeHuman, el campo `license` de su `.mhclo`). Hay que comprobar la licencia de **cada pieza**: en MakeHuman los recursos del sistema son CC0, pero los de la comunidad pueden ser de otro tipo.

| Archivo | Autor y origen | Licencia declarada | Fecha |
|---|---|---|---|
| Malla base `hm08` de MakeHuman (`data/3dobjs/base.obj` de la extensión MPFB 2, compilación 20261010) y sus deformaciones del sistema (`data/targets/`), de las que sale el cuerpo de `assets/modelos/avatar/avatar.blend` | Data Collection AB, Joel Palmius y Jonas Hauquier; makehumancommunity.org, vía la extensión MPFB de extensions.blender.org | `base.obj`: «This asset was explicitly released as CC0 in september 2020». Las deformaciones no llevan cabecera propia: son parte de los mismos recursos del sistema publicados como CC0. No se usan los pesos de esqueleto de MPFB; las texturas de piel, en la fila de abajo | 2026-11-29 |
| Diez peinados del sistema de MakeHuman (`data/hair/` de la extensión MPFB 2: `short01` a `short04`, `bob01`, `bob02`, `long01`, `ponytail01`, `braid01` y `afro01`; su malla, su `.mhclo` y su textura), de los que salen las piezas `pelo_*` de `avatar.blend` y `avatar.bin` y las imágenes de `game/assets/modelos/pelo/` (reducidas y pasadas a gris) | Data Collection AB, Joel Palmius y Jonas Hauquier; makehumancommunity.org, vía la extensión MPFB de extensions.blender.org | En cada `.mhclo` y `.mhmat`: «This asset was explicitly released as CC0 in september 2020» | 2026-12-01 |
| Seis pieles fotográficas del sistema de MakeHuman (`data/skins/` de la extensión MPFB 2: `young`, `middleage` y `old` de `caucasian_female` y de `african_female`), de las que salen `game/assets/modelos/piel/piel_color_*.png` (divididas por su tono medio, sin el pelo rapado ni la zona de la cadera; `assets/modelos/avatar/generar_piel_mh.py`) | Data Collection AB, Joel Palmius y Jonas Hauquier; makehumancommunity.org, vía la extensión MPFB de extensions.blender.org | En cada `.mhmat`: «This asset was explicitly released as CC0 in september 2020» | 2026-12-01 |
| Ojos `high-poly`, pestañas `eyelashes01` a `04` y cejas `eyebrow001`, `002`, `004`, `006`, `009` y `010` del sistema de MakeHuman (`data/eyes`, `data/eyelashes`, `data/eyebrows` de MPFB 2: malla, `.mhclo` y textura), de los que salen las piezas `ojos`, `iris`, `pestanas_*` y `cejas_*` de `avatar.blend` y las imágenes de `game/assets/modelos/ojos/` (`assets/modelos/avatar/construir_ojos.py`) | Data Collection AB, Joel Palmius y Jonas Hauquier; makehumancommunity.org, vía la extensión MPFB de extensions.blender.org | En cada `.mhclo` y `.mhmat`: «This asset was explicitly released as CC0 in september 2020» | 2026-12-01 |

La imagen `game/assets/modelos/piel/areola.png` (los pezones masculinos) no es de terceros: la dibuja `assets/modelos/avatar/generar_areola.py` desde cero y va bajo CC BY-SA 4.0, con su `LICENCIA-piel.txt` al lado.

Lo CC0 sigue siendo CC0: tu parte derivada (caras, horneados, cortes) va bajo CC BY-SA 4.0, pero el material base no queda restringido.

## Excepción: instrumentos de Cakewalk Sonar (solo música ya mezclada)

Esta es la **única excepción** a «de terceros solo CC0», y solo para la música. Se anota el 2026-12-11 por decisión del autor.

- **Qué es:** el contenido instrumental (muestras, sonidos y patrones) que se instala con Cakewalk Sonar. Es del fabricante y se licencia, no se vende.
- **Qué permite su acuerdo de licencia** (cláusulas 3.2 y 3.3): modificar el contenido instrumental y usarlo con fines comerciales **dentro de composiciones musicales**. Prohíbe vender, alquilar, prestar, relicenciar o transferir los sonidos, tal cual o modificados, y usarlos en productos de la competencia.
- **Cómo se aplica aquí:** solo se publican **temas completos y mezclados**. La CC BY-SA 4.0 cubre la **composición** (melodías, armonías, arreglos y la grabación mezclada que hace el autor); **no** relicencia los sonidos de Sonar, que siguen bajo la licencia del fabricante.
- **Qué no se sube nunca al repositorio ni al juego:**
  - pistas sueltas (*stems*) de un instrumento;
  - notas, bucles o muestras extraídas del contenido de Sonar;
  - bancos de sonido hechos con él;
  - pasajes largos con un solo instrumento al descubierto.
- **Cada tema hecho con Sonar** se anota en `game/assets/audio/musica/LICENCIA-musica.txt` y se publica junto a su **partitura/MIDI**, que es solo del autor, va bajo CC BY-SA 4.0 y no lleva sonidos de terceros.
- **Se prefiere** lo propio o CC0 siempre que se pueda (por ejemplo, el sintetizador del propio juego o bibliotecas CC0 que declaren su licencia). Esta excepción no se extiende a nada más: otro programa o biblioteca de terceros con licencia propia necesita su propia anotación aquí antes de usarse.
- **No es asesoría legal.** Si el acuerdo de Sonar cambia en una versión nueva, hay que releerlo antes de publicar música nueva.

## Librerías de terceros

Se instalan con vcpkg y no se incluyen en el repositorio. Todas permiten usarlas en un programa AGPL.

| Librería | Licencia |
|---|---|
| SDL3 | zlib |
| Dear ImGui | MIT |
| cgltf | MIT |
| ENet | MIT |

## Si lo modificas y lo pones en línea

La AGPL (sección 13) obliga a que, si ejecutas una versión modificada como servicio de red (por ejemplo, el servidor de partidas de `game/src/server_main.cpp`), ofrezcas el código fuente de tu versión a quienes se conecten. Si solo lo usas o lo distribuyes sin modificar, basta con conservar los avisos.

## Sin licencia

`Evidencia de originalidad de documentos.pdf` es un documento personal, no un recurso del juego, y no está cubierto por ninguna de estas licencias.

## Historial

Hasta el 16 de noviembre de 2026 el repositorio no tenía licencia. Ese día se purgaron del historial los `.rar` de Epsilon 0, `musica_fondo.OGG` y un sonido derivado de Pixabay, y se pasó todo a las licencias de arriba.
