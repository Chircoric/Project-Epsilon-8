# Corveta humana

Ficha de diseño: [docs/naves/01-corveta.md](../../../docs/naves/01-corveta.md).

- `construir_corveta.py` es el **generador**: se edita el guion, no un `.blend`. Se ejecuta sin abrir Blender:

  ```
  "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" --background --factory-startup --python construir_corveta.py
  ```

  Escribe `corveta_ligera.gltf`, `corveta.gltf` y `corveta_pesada.gltf` (y sus `.bin`) en `game/assets/modelos`. Con `EPSILON_DESTINO` (otra carpeta) y `EPSILON_VARIANTES` (`normal`, `ligera,pesada`…) se prueba sin tocar el juego. Tras generarlos, copia los `.gltf` y `.bin` también a `out/build/x64-sdl-release/modelos` si el juego ya está compilado.
- Las **texturas** son las de la nave inicial: los glTF las nombran como `texturas/...` y ya están en `game/assets/modelos/texturas`. No se copia ninguna al exportar.
- Los materiales se cargan de `nave_epsilon.blend`; la geometría usa las funciones de `estacion_origami/construir_estacion.py`.

## Tabla de parámetros

| | Ligera | Normal | Pesada |
|---|---|---|---|
| Eslora (modelo) | 249,5 m | 299,4 m | 399,2 m |
| Radio de los anillos | 60 m | 66 m | 74 m |
| Ancho de anillos (babor, estribor) | 9 y 7 m | 10 y 8 m | 12 y 9 m |
| Paneles radiadores | ×0,7 | ×1 | ×1,4 |
| Anclajes `hp_torreta_N` | 2 | 2 | 3 (el 3.º en el núcleo) |
| Blindaje en cabeza y tanques | no | no | sí (`puente_blindaje_costillas`, `bodega_N_blindaje`) |
| Triángulos | ~6000 | ~6000 | ~6900 |

La nave inicial tiene ~392 000 triángulos: la corveta cabe de sobra en el presupuesto de «la cuarta parte» de la ficha.

## Piezas y zonas

Cada pieza lleva el nombre de su zona al principio (`ZoneOfPart`, `game/src/HullZones.cpp`). Hay 11 zonas con piezas; las bodegas 3 a 6 quedan vacías.

| Zona | Piezas |
|---|---|
| Proa | `proa_escudo`, `proa_emisor` |
| Puente | `puente_platillo`, `puente_cupula`, `puente_ventanal`, `puente_franja`, `puente_cuello`, `puente_ranura_torreta_N`, `puente_bahia_*` (atraque), `puente_luz_babor/estribor` y sus apoyos |
| Bodegas 1 y 2 | `bodega_N` (tanque), `_herrajes`, `_compuerta`, `_marco`, `_luces` |
| Anillo de curvatura | `rotor1_anillo_*` (babor, camarotes) y `rotor2_anillo_*` (estribor, invernadero): banda, luces, cubo, radios, uniones, balizas |
| Góndolas | `gondola_babor_*` y `gondola_estribor_*`: motor, tobera, escape |
| Radiadores | `radiador_babor*` y `radiador_estribor*`: panel, dorso, mástil, apoyo |
| Espina | `espina_central`, `espina_cojinete`, `espina_torre_sensores`, balizas |
| Núcleo | `nucleo_modulo_popa`, `nucleo_blindaje_popa`, `nucleo_motor_principal_*`, `nucleo_rcs`, `nucleo_antena` |

**Trampa:** el nombre decide el lado de los radiadores y góndolas, y `ZoneOfPart` busca «port» dentro de él: «soporte» lo contiene y cambiaría el lado. Se escribe «apoyo».

## Anclajes

Nodos vacíos con `+Z` hacia fuera del casco y los extras `tipo`, `ranura` y `base`:

- `hp_torreta_1` (arriba) y `hp_torreta_2` (abajo) en la cabeza; `hp_torreta_3` en el núcleo (pesada). Todos con `base: "ligera"`: el juego rechaza en ellos las armas pesadas (la corveta ya no las admite).
- `atraque`: collarín octogonal en la panza de la cabeza, con la normal hacia abajo.

## Pendiente de la ficha

- Las **torretas pequeñas** están hechas (`torretas_pequenas.gltf`, zócalo de 16 m, base de 10 m de radio): ver `assets/modelos/combate/construir_torretas_pequenas.py`. Falta verlas en el juego con una corveta como nave del foco.
- Ventanas de la cabeza (`puente_ventanas`), puente interior de 14 m (`puente_corveta/`), camarotes del anillo y recorrido a las cápsulas.
- La variante **minera** (`corveta_minera.gltf`).
- `hp_hangar` y bahías: solo la minera.
- Detalle fino al gusto del usuario (primera pasada: formas y proporciones de la ficha, sin texturas nuevas).
