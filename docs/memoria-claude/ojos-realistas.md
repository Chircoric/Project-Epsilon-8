---
name: ojos-realistas
description: "Ojos del avatar realistas (cristalinos, con vida): investigación hecha el 2026-12-11, propuesta en docs/diseno-ojos.md, sin empezar"
metadata:
  node_type: memory
  type: project
  originSessionId: b4cc6de8-f6f5-4c0f-9141-59debdac3dcd
  modified: 2026-12-11T19:56:01.617Z
---

El 2026-12-11 el usuario pidió ojos mucho mejores para los avatares («realistas, cristalinos y con vida»); los actuales (iris de MakeHuman sin córnea en el humano, casquete liso en el felino) no le gustan. Propuesta en `EpsilonEngine/docs/diseno-ojos.md`: refracción de la córnea en el shader (una malla), córnea lisa con Fresnel, límbico, cáustica, pupila analítica dilatable, oclusión y menisco, sacadas y mirada, tabla por raza. Fases: prototipo Blender → shader → vida → razas.

Captura sin casco: `--look 02b4050300c83c32c8c8cdff5a --cmd "tripulante 1 1" --cmd "parpadeo 0" --cmd "enfoque 9 1.67"` (el byte 3 del aspecto es el casco; 3 = ninguno).

**Fase 1 hecha (2026-12-11), sin veredicto del usuario:** prototipo en `assets/modelos/avatar/ojo_prototipo/` (texturas por guion, render Cycles antes/después en `render/comparacion.png`). Resumen y lecciones en §5 del documento.

**Why:** forma parte del realismo pedido para [[avatares-jugador]] y [[piel-avatar-foto]].
**How to apply:** esperar a que el usuario elija la fase antes de empezar.
