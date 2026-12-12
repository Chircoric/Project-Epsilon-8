---
name: modelos-gltf-nebulosa
description: "Dónde viven los modelos glTF del juego, cómo se nombran las piezas para el sistema de daño y cómo probarlos"
metadata:
  node_type: memory
  type: project
  originSessionId: 39601369-be82-432f-b515-cb303b5330ce
  modified: 2026-11-12T16:11:03.866Z
---

Los modelos del juego se hacen en Blender con el addon MCP. La nave inicial (desde el 2026-11-08) tiene dos copias:
- La fuente, en `EpsilonEngine/assets/modelos/nave_epsilon/` (`.blend` + LEEME.md).
- La versión de juego, en `EpsilonEngine/game/assets/modelos/nave.gltf`, exportada como GLTF_SEPARATE con las texturas en `texturas/`. CMake la copia junto al exe.

Convenciones:
- Metros reales, proa +Y en Blender y origen a media eslora.
- El prefijo del nombre del nodo decide la zona del casco (`proa_`, `puente_`, `bodega_N_`, `gondola_babor_`, `radiador_estribor_`, `espina_`, `nucleo_`). El orden de búsqueda importa: «brazo» manda al anillo y «ventanas» al puente.
- `rotorN_` gira sobre el eje. Todo nodo vacío `hp_…` es una ranura exterior de módulo (ShipModules.h, `BuildShipDesign`); el módulo cuelga de la pieza más cercana, así que conviene poner el anclaje justo encima de su base.
- Las formas de las zonas salen del modelo (`BuildZoneLayout`/`SetZoneLayout`).

- El juego descarta las caras traseras: toda pieza de casco debe ser una malla cerrada (`cap_open` en el texto `nave_lib`), o se ve hueca.
- Solo las piezas `…_escape` deben llevar «escape» en el nombre: el juego saca una estela de cada una.
- Texturas PBR generadas con numpy desde el texto `nave_texturas` del `.blend` (`todo()`); el juego carga `x_normal.png` y `x_orm.png` junto a `x_color.png`.
- Si el addon MCP no responde, Blender 5.2 funciona sin ventana: `"C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" --background archivo.blend --python script.py`.
- Tras exportar, CMake solo copia `game/assets/modelos` al compilar: para probar sin compilar, copiar a mano a `out\build\x64-sdl-release\modelos`.
- Vistas útiles: `vista 0 1.3` es desde popa, `vista 125 1.7` de costado, `vista 160 1.15 55` desde abajo (la panza y la bahía). La elevación positiva mira desde abajo.
- El nodo vacío `atraque` (bahía bajo el puente) fija la compuerta y su dirección (`ShipDesign::dockNormal`). La nave atraca tumbada, con la panza hacia la estación.
- En Blender, `look` con un objetivo pequeño o vacío sale cortado. Para los primeros planos se coloca la cámara `Camara` y se usa `mode camera`.
- Al crear una malla desde otra con `matrix_world` justo después de mover el objeto, la matriz aún no se ha actualizado (las `bodega_N_blindaje` acabaron en el eje). Hay que llamar a `view_layer.update()` antes.
- Para buscar piezas que flotan está `flotantes()` en `bpy.app.driver_namespace`, pero se pierde al reiniciar Blender: separa cada malla en trozos sueltos con BVH y marca los que no tienen otra superficie a menos de 1 m. Da falsos positivos con lo que está metido más de 1 m dentro del casco.
- Una placa plana sobre un cilindro deja los bordes en el aire: para bridas sobre cilindros, `saddle()` de `nave_lib`.
- Las lámparas se reconocen por el nombre (`GameLayer::LampOfPart`: «baliza», «luz_babor/estribor», «*_luces»); sus soportes llevan «soporte», «mastil» o «base».
- La otra sesión puede tener `epsilon_game_tests.exe` en marcha: esperar con `Wait-Process` antes de enlazar, y no usar `--clean-first` mientras otra sesión compila.

**Why:** el usuario quiere naves que se dañen, pierdan piezas y tengan sitio para torretas. El sistema de daño (cráteres en Ultra, zonas que se sueltan) ya existía y es de otras sesiones.
**How to apply:**
- Antes de exportar, comprobar con una réplica de `ZoneOfPart` que las 15 zonas tienen piezas.
- Para probar: `epsilon_game.exe --mode 2 --no-tutorial --quality 3 --frames 240 --cmd "vista 125 2.3" --cmd "disparo dx dy dz px py pz casco" --screenshot a.png`. `dano` usa puntos de casco (1000), no fracciones.
- Otras sesiones editan a la vez GameLayer, HullZones, Session y main: releer antes de editar.

- Estación origami de nivel 1 (2026-11-11): `EpsilonEngine/assets/modelos/estacion_origami/`, generada entera por `construir_estacion.py` (se edita el script, no el .blend). El juego la carga (`LoadStationAndDrones`) con su animación (`LoadGltfAnimation` del motor, que da un `PartMotion` por parte). Va montada en la nave a −90° sobre X y 135,5 m a popa (constantes repetidas en el script, GameLayer y Session: cambiarlas a la vez). Las piezas `cuna_` van siempre con la nave.
- Drones mineros: `assets/modelos/drones/construir_drones.py` reutiliza las funciones del script de la estación con `SOLO_FUNCIONES = True`. Cualquier modelo nuevo que no sea la nave se carga con `LoadGltfModel`.
- Torretas humanas y naves alienígenas (fase E, 2026-11-12): `assets/modelos/combate/construir_combate.py` (+ `combate.blend`, LEEME). Exportar con `EXPORTAR=True, DESTINO=<scratchpad>` y copiar solo `.gltf/.bin`, para no reescribir las texturas compartidas. Las torretas van todas en `torretas.gltf`, separadas por prefijo (`TurretModelName`). En las alienígenas, el nombre de pieza decide la zona (`AlienZoneOfPart`): cuidado con subcadenas como «ojo» en «rojo» o «aro». Para verlas en el juego: `--cmd "aparecer hostil 8" --cmd "cinematica si" --cmd "danar_enemigo 13 3"` (la clase va por id % 3: 110 fragata, 111 dron, 112 corveta). Las torretas 1 a 4 están en el puente: `vista 160 0.6 25`.
- Para probar un modelo cualquiera en el motor sin código: `--nave ruta.gltf` (lo trata como la nave).
- El exportador glTF toma la pose de reposo del fotograma inicial, no del actual, cuando hay pistas NLA: para exportar otra pose, silenciar las pistas y fijar `matrix_basis` a mano. Para juntar varias acciones en una sola animación: pistas NLA con el mismo nombre y `export_animation_mode='NLA_TRACKS'` (en modo SCENE sale una animación por objeto).
- El espacio de nombres de `execute_blender_code` no se conserva entre llamadas: redefinir variables y funciones en cada una.

Relacionado: [[compilar-nebulosa]].
