# Herramienta de cobertura (pelaje, plumaje, escamas)

Diseño y decisiones: [`docs/diseno-herramienta-pelaje.md`](../../docs/diseno-herramienta-pelaje.md). Todo se ejecuta con Blender 5.2 en segundo plano; las rutas de abajo son desde `EpsilonEngine`. Los scripts son repetibles.

```
set B="C:\Program Files\Blender Foundation\Blender 5.2\blender.exe"
set C=assets\modelos\avatar\cobertura

:: 1. .blend de trabajo solo con cuerpo, cola y orejas de la raza (no toca avatar.blend)
%B% --background assets\modelos\avatar\avatar.blend --python tools\cobertura\preparar_trabajo.py -- felino %C%\pelaje_trabajo.blend

:: 2. UV unica "atlas" (sin solapes) + informe de comprobacion + dibujo de las islas
%B% --background %C%\pelaje_trabajo.blend --python tools\cobertura\uv_unico.py -- felino

:: 3. Mapas vacios (valores neutros) listos para pintar
%B% --background --factory-startup --python tools\cobertura\mapas.py -- felino %C%\felino

:: 4. Vistas con rejilla sobre la UV (para ver densidad y estiramientos)
%B% --background %C%\pelaje_trabajo.blend --python tools\cobertura\ver_uv.py -- felino %C%\felino\comprobacion

:: 5. Llevar la UV "atlas" a avatar.blend (activa) y reexportar avatar.bin (haz copia de los dos antes)
%B% --background assets\modelos\avatar\avatar.blend --python tools\cobertura\aplicar_atlas.py -- felino %C%\pelaje_trabajo.blend
cd assets\modelos\avatar && %B% --background avatar.blend --python exportar_avatar.py

:: 6. Los mapas que lee el juego: color_a y forma a game\assets\modelos\cobertura\
copy %C%\felino\felino_color_a.png game\assets\modelos\cobertura\
copy %C%\felino\felino_forma.png game\assets\modelos\cobertura\
```

Cómo los usa el juego (largo, densidad, humedad, capas por distancia): §15 de `docs/diseno-herramienta-pelaje.md`.

## Qué hace `uv_unico.py`

- Los cortes se deciden sobre una **copia suavizada** de la malla (Taubin, `EPS_SUAVE`, 25 pasadas): el relieve fino de Tripo partía la cara en jirones. La UV vale para la malla original (misma topología).
- Proyección por ángulo (`EPS_ANGULO`, 80°), misma densidad de texel en todas las islas, **cabeza y orejas ×1,5** y empaquetado conjunto del cuerpo, la cola y las orejas.
- Comprueba: texels disputados entre islas (debe ser 0), triángulos fuera de 0..1, aprovechamiento, densidad (px/m) y deformación por zona.
- No toca la capa `pelaje` (UV de caja de las hebras, `uv_pelaje.py`): la UV nueva es la capa `atlas`.

Resultado del felino (1024², 712 islas, con los cuerpos de macho `cuerpo_felino` y hembra `cuerpo_felino_h` en el mismo atlas): 0 texels disputados, 0 triángulos fuera, ~301 px/m en cuerpo y cola y ~431 en cabeza, aprovechamiento 41 %. Antes solo iba el macho (~440 px/m) y la hembra, con la UV de caja, sacaba las marcas a parches. La métrica «deformación > 2» sale alta (~35 %) porque se mide contra el relieve de la malla de Tripo, no contra una superficie lisa; la rejilla de `ver_uv.py` sale pareja.

## Mapas (`mapas.py`)

PNG de datos de 1024² (sin conversión de color): `color_a`, `color_b`, `forma`, `flujo`, `emision`. Canales en la cabecera del script y en §3 y §14 del diseño. En `forma`, R = 0,5 es el largo de la zona (0 sin pelo, 1 el doble).

## Pendiente (siguientes fases)

- El juego aún no lee `color_b`, `flujo` ni `emision`.
- Aprovechamiento del atlas: probar 2048² solo para la cabeza o menos margen.
- La UV está hecha sobre `pelaje_trabajo.blend`; si se rehace `cuerpo_felino` o `cuerpo_felino_h` en `avatar.blend`, repetir los pasos 1 y 2.
- El `rig.bin` sale de `referencias/rig_tripo/razas_pesos.blend` con la capa UV activa de cada cuerpo: tras el paso 5, copia también la capa `atlas` a sus `cuerpo_felino` y `cuerpo_felino_h` y vuelve a ejecutar `exportar_rig.py`, o el número de vértices no coincidirá con `avatar.bin` y la piel animada no se cargará.
