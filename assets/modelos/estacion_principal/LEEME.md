# Estación principal (nivel 2)

Modelo de la estación modular que fabrica la origami y que la nave no puede llevar (plan en `docs/plan-estacion-nivel-2.md`). Estilo humano, mismos materiales que la nave. Modelo propio, CC BY-SA 4.0 (`game/assets/modelos/LICENCIA.txt`).

- `construir_estacion_principal.py`: genera todo en Blender (`exec(open(r"...", encoding="utf-8").read())`) y, si antes se define `DESTINO`, exporta `game/assets/modelos/estacion_principal.gltf` (glTF Separate, texturas en `texturas/`). Los cambios se hacen en el script.
- Eje Z en Blender (Y en glTF). 380 m de espina, anillo habitable de 105 m de radio, núcleo de 58 m.
- **Ocho huecos de módulo**, nodos vacíos `hueco_1`..`hueco_8` (marco octogonal de 22 m en el extremo de cada radio, cuatro a cada lado del núcleo; +Z local apunta hacia fuera). Están vacíos: el módulo que se instale se dibuja ahí.
- Nodo `atraque` en la esclusa de proa (+Z de la espina). Mástil de antenas a popa.
- En el juego se carga como `GameAssets::mainStation` (`LoadStationAndDrones`). Todavía no hay `StationKind` para dibujarla; se ve con `--nave <ruta absoluta>/estacion_principal.gltf` (ruta absoluta, o las texturas no se encuentran).
- Medidas y cifras de tamaño provisionales: ajustables en el script.
