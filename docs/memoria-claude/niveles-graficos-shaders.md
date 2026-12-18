---
name: niveles-graficos-shaders
description: Seis calidades gráficas aprobadas (Mínima..Cinemática) y plan de 9 familias de shaders por nivel
metadata:
  node_type: memory
  type: project
  originSessionId: ca2ae7a7-b6c4-4944-a68a-3b44b7d86cbc
  modified: 2026-12-03T02:05:39.691Z
---

El 2026-12-02 el usuario aprobó **seis calidades gráficas**: Mínima, Baja, Media, Alta, Ultra, Cinemática. Ya están en el código (enum `GraphicsQuality`, `ajustes.txt` con `graficos 0..5`, `--quality 0..5`). Cinemática = escena al 200 % (supermuestreo). Mínima y Cinemática comparten por ahora los shaders de Baja y Ultra.

Plan acordado para después, por familias de shader: 1 superficies (Phong → PBR GGX → IBL → clearcoat/anisotropía), 2 sombras (PCF → PCSS, CSM en interior), 3 planetas (scattering simple → precalculado múltiple, nubes volumétricas), 4 nebulosa/volúmenes (ruido azul + reproyección, luz volumétrica), 5 AO (SSAO → GTAO), 6 reflejos (cubemap → SSR), 7 AA/escalado (FXAA → SMAA → TAA, escalador propio), 8 postproceso (ACES/AgX, DOF, motion blur), 9 cinemática (acumulación → path tracer en compute).

Hecho (2026-12-03): familia 1, reflejo del entorno (IBL). Cubemap de 128 por cara cada fotograma (`environment.hlsl`, `DrawEnvironment`): el encuadre sale de `scene_`/`depth_` del fotograma anterior, sin la nave (< 50 km), y fuera del encuadre el promedio con el brillo hacia la estrella; en mesh.hlsl `EnvironmentLight` con split-sum de Karis. Activo con luz ≥ 1; `EPS_SIN_ENTORNO=1` lo apaga. A contraluz el usuario la pidió algo más oscura: halo de estrella fuera del promedio y `kUnseen` 0,7 (anillo junto al planeta: 45 sin IBL, 100 primera versión, 73 ahora; en la nebulosa 74 / 91 / 63). Para medir brillo sin Pillow: un lector de PNG en Python puro (zlib).

Hecho (2026-12-02): familia 7, TAA (`taa.hlsl`, `SdlGpuBackend::DrawTaa`). Temblor Halton 8 en `frame.projection` (m[2][0], m[2][1]); reproyección con `FramePacket::cameraPosition` y `anchorPosition/Orientation` (la nave, la rellena main.cpp): < 50 km con la nave, lejos con la cámara. Historia ping-pong copiada de vuelta a `scene_` antes de destellos y bloom. Opción `suavizado`, de Media arriba; `EPS_SIN_TAA=1` lo apaga. Sin coste medible, sin estelas al girar 3°/fotograma; algo más blando que sin él en detalles de subpíxel.

Hecho (2026-12-02): familia 5, GTAO (`ao.hlsl`, `DrawAmbientOcclusion`), tras las mallas opacas y antes de la censura. mesh.hlsl escribe en el alfa de la escena la parte de luz que es ambiente (bandera `uLampInfo.z` +2; el fondo se limpia a alfa 0), y ao.hlsl solo apaga esa parte. No usar el alfa de mesh sin la bandera: RenderView lo necesita a 1 (editor del tripulante con fondo transparente). Opción `oclusion`, de Alta arriba; `EPS_SIN_AO`, `EPS_AO_VER`. Coste ~0,9 ms dentro. Fuera de la nave las capturas no son deterministas (el anillo gira con el reloj): comparar dentro.

**Why:** SDL_GPU no da DXR ni mesh shaders: lo realista sale de raster, raymarching, compute y acumulación temporal.
**How to apply:** variantes compiladas con `dxc -D CALIDAD=n` solo donde compense (mesh, sphere, nebula); orden propuesto 1 → 7 (TAA primero, lo necesitan 4-6) → 5/6 → 3/4 → 9. Escalador o SMAA de terceros (MIT/BSD) no está en LICENCIAS.md: escribirlos propios salvo que el usuario lo admita. Ver [[medir-fps-planetas]].
