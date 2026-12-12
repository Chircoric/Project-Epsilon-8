---
name: empaquetado-distribucion
description: "Cómo se empaqueta Nebulosa para repartirla (tools/empaquetar.ps1), decisiones tomadas y pendientes de publicación"
metadata:
  node_type: memory
  type: project
  originSessionId: cd18f9c4-9016-4e43-8ee5-bd7b299cbb31
  modified: 2026-11-21T22:37:59.466Z
---

`tools/empaquetar.ps1` genera `out\paquete\Nebulosa\` y el .zip (versión = vcpkg.json + commit, `-modificado` si el árbol está sucio). Guía y lista de comprobación en `docs/distribucion.md`.

- Runtime de VC++: DLL junto al .exe (vcruntime140, vcruntime140_1, msvcp140 de VC\Redist), no `/MT`: el juego es `/MD` y SDL3.dll de vcpkg también lo pide.
- Shaders van incrustados (DXIL en cabeceras); Bahnschrift solo la usa SciFiHud del demo `epsilon_window`, no el juego.
- El formato de guardado es el 14 (el usuario dijo 13); solo carga la versión actual.
- Sin Direct3D 12 el juego muestra una ventana de error, guarda `diagnostico.txt` y sale con código 1 (leído del código, no probado en un equipo sin D3D12).

**Why:** el usuario quiere publicar fuera de Steam (itch.io / GitHub Releases) y dejar lista la base para Steam; no se ha hecho commit ni push.
**How to apply:** antes de empaquetar para publicar, el árbol debe estar confirmado; el paquete de prueba salió `-modificado`. Pendientes: firmar el .exe, probar en Windows limpio, marca «Epsilon», sacar el PDF personal del repo (está versionado), los créditos del juego no coinciden con el nombre de la licencia. Ver [[compilar-nebulosa]].
