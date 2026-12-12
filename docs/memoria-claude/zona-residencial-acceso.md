---
name: zona-residencial-acceso
description: "Zona residencial de la nave solo accesible en parte: un apartamento por jugador junto a los elevadores del centro al anillo; puertas de emergencia lejanas cerradas"
metadata:
  node_type: memory
  type: project
  originSessionId: 02355bea-9cc9-4153-9a6b-4997c3d6157c
  modified: 2026-11-20T06:53:08.797Z
---

Idea del usuario (2026-11-20): la zona residencial de la nave se ve grande pero solo se puede entrar en unos cuartos cercanos al elevador. Las puertas de emergencia lejos del elevador no se abren (estado 2, cerradas por el sistema). Se genera un apartamento similar por jugador, dentro de la nave, cerca de los elevadores que van del centro (eje) al anillo.

**Why:** dar acceso a lo residencial sin modelar ni cargar todos los camarotes.

**How to apply:** al modelar lo residencial, hacer el elevador (centro → anillo), un pasillo residencial con puertas de cuartos y un apartamento tipo que se repite por jugador. Las puertas del resto, con `estado` = 2. La lógica de qué puertas abren va en el juego. Relacionado: [[interior-cabina-plan]], [[pasillo-modulo-referencia]], [[avatares-jugador]].
