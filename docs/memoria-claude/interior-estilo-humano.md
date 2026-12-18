---
name: interior-estilo-humano
description: el interior y el puente actuales de la nave inicial son el estilo humano; habrá otros estilos más adelante
metadata:
  node_type: memory
  type: project
  originSessionId: 51bf17c5-5644-4113-a187-c1b672abdd08
  modified: 2026-11-17T18:03:48.517Z
---

El interior glTF y el puente escalonado (parabrisas tipo cabina de avión, silla del capitán, hologramas, monitores de cámara) de la nave inicial son **el estilo humano**. El usuario dijo (2026-11-17) que habrá otros estilos (probablemente alienígenas) y que por ahora solo hay que trabajar sobre esta nave.

Desde el 2026-11-17 las cajas de choque y los marcadores (puestos, silla, pantallas) también salen de `construir_interior.py`, que genera `game/src/InteriorModulos.cpp`. `MakeShipDeck` ya no lleva cajas a mano. Cada facción será otro `ESTILO` con sus módulos.

El usuario pasó como inspiración paquetes de Sketchfab (sala de control «Spaceship 003», kits modulares de Rejala y de noahm1216). Están en `Downloads\sonidos engineeer genesis`. Son **CC BY 4.0**: solo sirven de referencia visual y nunca entran al repositorio. Lo que se tomó de ellos: pasillos achaflanados, cuadernas, consolas metidas en la pared, artesonado y barandillas.

**Why:** se quiere cerrar bien un estilo antes de generalizar a otras clases o especies.
**How to apply:** no adaptar el puente a otras clases de nave ni generalizar el generador hasta que se pida; al hablar de estilos de interior, nombrar este como «humano». Relacionado: [[modelos-gltf-nebulosa]], [[diseno-economia-armamento]].
