---
name: ropa-en-blender
description: "Ropa moderna generada en Blender desde la superficie del cuerpo (sin créditos de Tripo); dónde está, cómo se lanza y qué falta (2026-12-11)"
metadata:
  node_type: memory
  type: project
  originSessionId: 7b33166e-07e9-4abf-8981-2065663ac453
  modified: 2026-12-11T07:50:17.863Z
---

El usuario delegó la ropa a Claude (2026-12-11) y pidió ahorrar créditos de Tripo y cuidar que otra sesión puede estar usando Blender. Lote 1 hecho en `assets/modelos/ropa/` (9 prendas: camiseta, camisa, sudadera, vaqueros, cargo, shorts, falda, vestido, mono), con `construir_ropa.py`; salida `ropa.blend` y hojas de capturas. Detalle y pendientes en `ropa/LEEME.md`.

**Why:** Tripo solo para piezas con mucho detalle (gabardina, parka, armaduras, botas); lo demás desde el propio cuerpo comparte formas y pesos, y sale gratis.
**How to apply:** el guion solo LEE `avatar/avatar.blend` (no lo guarda); si otra sesión lo está escribiendo, usar una copia. `avatar.blend` guarda todas las formas con valor 1: ponerlas a 0 para ver el cuerpo neutro. Falta integrar en el juego (exportador, `AvatarOutfit`, textura/tinte, pesos de hueso). No lanzar tareas de Tripo sin preguntar. Ver [[modelos-tripo3d]] y [[armaduras-modulares]].
