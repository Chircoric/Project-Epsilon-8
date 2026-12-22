# Fragata humana: ligera y pesada

Ficha de diseño: [docs/naves/01b-fragata.md](../../../docs/naves/01b-fragata.md). La **normal** es la nave inicial (`../nave_epsilon/nave_epsilon.blend`, hecha a mano) y no se toca.

- `construir_fragata.py` es el **generador**. Abre `nave_epsilon.blend`, lo transforma en memoria y exporta, **sin guardarlo nunca**. Se ejecuta sin abrir Blender:

  ```
  "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" --background --python construir_fragata.py
  ```

  Escribe `fragata_ligera.gltf` y `fragata_pesada.gltf` (y sus `.bin`) en `game/assets/modelos`, donde el juego ya los busca (`HumanShipFile`). Con `EPSILON_DESTINO` (otra carpeta) y `EPSILON_VARIANTES` (`ligera` o `pesada`) se prueba sin tocar el juego. Tras generarlos, copia los `.gltf` y `.bin` también a `out/build/x64-sdl-release/modelos` si el juego ya está compilado.
- Las **texturas** son las de la nave inicial: el guion exporta a una carpeta temporal, copia solo el `.gltf` y el `.bin`, y avisa si alguna textura no está en `game/assets/modelos/texturas`.
- Cambio respecto a la ficha: en lugar de llamar a las funciones de `nave_lib`, el guion **reutiliza la geometría misma** de la nave inicial. Así las tres variantes comparten todo el detalle (unas 390 000 caras cada una) y cualquier arreglo del `.blend` pasa a las tres al volver a ejecutar el guion.

## Siluetas (2026-12-18)

Cada variante tiene su propia forma, para que se distingan de un vistazo:

- **Ligera, esbelta:** un solo anillo (se quitan el segundo rotor y sus cojinetes) y tres tanques en lugar de seis (1, 3 y 5, a 120°). La espina se adelgaza a ×0,72 y los tanques a ×0,8, y la cabeza se estrecha (×0,68 de ancho y ×0,8 de alto). Además, la cabeza avanza 90 m sobre un cuello largo y fino (×0,45 de grosor). Los parámetros están en `ESBELTA`.
- **Pesada, cabeza en herradura** (boceto del usuario del 2026-12-18, aún por cerrar): en el centro, la cabina, una cápsula de 55 m de radio que sigue al cuello y acaba en una nariz redonda con un aro metálico (`puente_cabina_casco`, `_nariz` y `_aro`); la cabina va dentro, sin cúpula de cristal. Alrededor va el parachoques (`puente_parachoques`): un arco de elipse de ±135° desde la proa, sin tramos rectos, con sección elíptica de 90 m de ancho y 56 m de alto, partido en 11 bloques y con las dos puntas cerradas en redondo. Entre los dos, la placa (`puente_placa`) mide 12 m en medio y engorda hasta 68 m junto a la cabina y 44 m junto al parachoques, así que se curva para unirse a los dos cuerpos. La placa se divide en dos franjas, la de la cabina y la del parachoques, separadas por un anillo abierto. Lo cruzan amortiguadores radiales cada 5° (51 en total), cada uno con camisa, vástago y collar, y en cada punta una bisagra con placa de apoyo, dos orejas, bulón y ojo. Arriba y abajo los tapan dos placas de blindaje que se solapan sin unirse: una sale de la cabina y otra del parachoques, para que el amortiguador pueda encogerse. Todo esto va en una sola pieza, `puente_amortiguadores` (parámetros en `HERRADURA["amortiguador"]`). En la franja del parachoques hay cinco bases hexagonales finas, cada una con una antena corta y tres filamentos. Al frente del parachoques hay cuatro antenas, cada una con un carenado en forma de gota (`puente_antenas`, parámetros en `HERRADURA["antenas"]`). La cola de cada pata del parachoques, la que mira hacia los anillos, está cortada en una cara plana con los cantos redondeados (perfil de superelipse). En cada cara hay una placa hexagonal alargada que copia la curva del casco (cada vértice se apoya en el parachoques), y sobre ella una esclusa y una rendija con lamas, cada una alineada con la superficie que tiene debajo (`puente_esclusas`, parámetros en `HERRADURA["esclusas"]`). Las torretas 1 a 4 van sobre el parachoques y la bahía bajo la cabina. Los parámetros están en `HERRADURA`.
- **Zócalos hexagonales:** bajo cada base de torreta va una placa hexagonal de acero con un reborde (`*_ranura_torreta_N_hexagono*`, `HEX_RADIO` y `HEX_GRUESO`).
- **Pesada, popa:** seis motores en hexágono. El principal y las dos góndolas se copian girados 180° (`*_2`, `gondola2_*`), se apartan a 92 m del eje y se achican a ×0,8. El carenado se ensancha ×1,15. Hay cuatro paneles radiadores en X a 45° (`radiador2_*` son las copias), que dejan libres arriba y abajo para las torretas 5 y 6. La ranura 9 pasa al costado de babor (−90°).

## Tabla de parámetros

| | Ligera | Normal (nave inicial) | Pesada |
|---|---|---|---|
| Escala de toda la nave | 1,2 ÷ 1,5 = 0,8 | 1 | 1,9 ÷ 1,5 = 1,267 |
| Eslora del modelo (con el mástil del deflector) | 1336 m | 1591 m | 2044 m |
| Ancho total | 552 m | 690 m | 874 m |
| Anillos (radio exterior) | 274 m | 343 m | 435 m |
| Paneles de popa | ×0,85 | ×1 | ×1,15 |
| Cúpula inferior de sensores | no | sí | sí |
| Anclajes `hp_torreta_N` | 6 | 6 (falta el 7.º) | 9 |
| Bases pesadas (`base = "pesada"`) | 0 | — (sin el extra) | 2: ranuras 5 y 6, barbetas de ×1,5 |
| Blindaje | no | no | costillas en los seis tanques (`bodega_N_costillas`) y faldón cerámico del platillo (`puente_blindaje_faldon`) |

Las esloras salen de escalar la nave inicial (1591 m para una clase de 1,5 km), así que guardan su misma proporción con la tabla de clases.

## Anclajes nuevos de la pesada

El guion busca la piel de la nave con un rayo desde fuera (`superficie`, con la pieza más exterior: la espina va forrada de `espina_ventanales`) y pone allí una copia de la base de la ranura 5, con su anclaje 2,6 m por encima:

| Ranura | Sitio (en medidas de la nave inicial) | Base |
|---|---|---|
| 7 | Espina, arriba, a y = −50 m (entre el primer anillo y la torre de sensores) | `espina_ranura_torreta_7`, ligera |
| 8 | Espina, abajo, a y = −50 m | `espina_ranura_torreta_8`, ligera |
| 9 | Módulo de popa, en el costado de babor (−90°), a y = −505 m, por encima de los radiadores | `nucleo_ranura_torreta_9`, ligera |

Todos los anclajes llevan los extras `tipo`, `ranura` y `base`.

## Pendiente

- **Ventanal de mando:** la pesada ya no tiene ventanal, solo la cabina, y en la ligera el puente es más estrecho. al escalar, el tramo del ventanal que enseña el puente por dentro (54,2 m en la normal) mide 43 m en la ligera y 69 m en la pesada. Si se camina por ellas, hay que rehacer ese tramo a la medida del puente o escalar el puente.
- **Desde cerca, en el juego:** a 3 km las dos se ven pequeñas; las formas se han comprobado en renders de Blender.
- **Anillos de la pesada** más anchos y con radios blindados, y motores mayores (ficha, apartado 4): de momento solo crecen con la escala.
- **Ligera:** tubos sencillos en lugar de los puentes de acceso acristalados, y radios más finos.
- **Séptimo anclaje de la normal** (`hp_torreta_7`, dorsal en la espina): va en `nave_epsilon.blend`, y la ligera no lo lleva (6 huecos).
- **La nave del foco** se dibuja siempre con `nave.gltf`: la ligera y la pesada solo se ven como naves de otros (`nave nueva <km> 2 0` o `nave nueva <km> 2 2`).
- La **minera** (`fragata_minera.gltf`), con el mismo guion.
- Peso: cada `.bin` pesa unos 22 MB, como `nave.bin`.


Bajo cada zócalo de torreta hay un carenado hexagonal (`*_carenado`) cuyas esquinas bajan cada una hasta el casco y se meten 2 m; el zócalo y su anclaje se alinean antes con la normal del casco bajo su centro.
