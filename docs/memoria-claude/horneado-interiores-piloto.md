---
name: horneado-interiores-piloto
description: Decisión de no rehacer los interiores y de integrar el horneado alta→baja; el motor ya lee un mapa por módulo (uv2) pero HORNEAR está en pausa
metadata:
  node_type: memory
  type: project
  originSessionId: b0f8e5dd-9273-4219-8f42-5afd37443858
  modified: 2026-12-03T06:05:29.777Z
---

El usuario decidió (2026-12-03) **no cambiar los interiores actuales** (los considera muy superiores al piloto) y usar la técnica de horneado alta→baja para suelos, bordes de peldaños, paredes, puertas y mecanismos, y sobre todo muebles.

Hallazgo: el motor ya lee `interior_horneado_<modulo>.png` (RG relieve, B oclusión, A arista viva) en la segunda UV (`mesh.hlsl`, `main.cpp` ~512), pero `HORNEAR = {}` en `assets/modelos/interior/construir_interior.py` («en pausa»). Piloto y plan en `assets/modelos/pilotos/halo_pasillo/` (`LEEME.md`, `pasillo_halo.py`). Cycles en la RX 6600 funciona con `HIP`; los scripts se ejecutan en `blender -b` para no tocar el Blender abierto del usuario.

**Why:** el usuario quiere el nivel de detalle de Xbox 360/One sin subir polígonos; ya tenía medio hecho el camino en el motor.
**How to apply:** extender el horneado existente (pista A paredes/puertas, B baldosas de suelo, C muebles por familia) en vez de inventar otro formato. Ver [[interior-estilo-humano]] y [[pasillo-modulo-referencia]].
