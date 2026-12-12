---
name: medir-fps-planetas
description: "cómo medir FPS de planetas sin engañarse, y dónde está el cuello de botella (medido el 2026-11-27)"
metadata:
  node_type: memory
  type: project
  originSessionId: 37f70509-5a35-4409-9d42-0a73134f8f6e
  modified: 2026-11-27T18:32:43.192Z
---

Medido el 2026-11-27 (RX 6600): cerca de un planeta el límite es la **tarjeta**, no el procesador (los FPS escalan con la resolución); a 1600×900 y ~1,5 radios, 20-30 FPS. La nota de CLAUDE.md «el límite es el procesador» no vale ahí.

**Why:** `sphere.hlsl` calcula todo por píxel en cada fotograma, también la cara de noche; lo que más pesó: nubes en terrestres, y cráteres, hielo y relieve en rocosos y helados. Dos instancias del juego a la vez parten los FPS por la mitad.

**How to apply:** medir con `--no-vsync` y sin otras sesiones ejecutando el juego (comprobarlo con `Get-Process epsilon_game*`). Para probar cambios sin bloquear el `.exe` de otra sesión, copiar el código al scratchpad y compilar allí con `-DVCPKG_MANIFEST_INSTALL=OFF` apuntando a `out/vcpkg_installed`. Relacionado: [[compilar-nebulosa]].
