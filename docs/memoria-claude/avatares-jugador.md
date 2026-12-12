---
name: avatares-jugador
description: "Avatar del jugador modular (humanos e híbridos con animales), visible en 1.ª, 2.ª y 3.ª persona, con género aparente y detalles estéticos elegibles"
metadata:
  node_type: memory
  type: project
  originSessionId: 940aaf34-edce-4a1a-ae12-dfaaab45b055
  modified: 2026-11-30T02:23:04.910Z
---

El jugador es un avatar modular personalizable, al estilo de ARK y juegos parecidos: humanos e híbridos humano-animal (para llegar a más comunidad), con género aparente elegible y detalles estéticos (cara, pelo, piel, orejas, cola...). Tiene que verse bien en primera, segunda y tercera persona. Va a escala con el interior ([[interior-cabina-plan]], [[interior-estilo-humano]]).

**Why:** el usuario lo pidió el 2026-11-19 y quiere que lo abarque desde el principio. El 2026-11-29 confirmó que debe ser **altamente modificable** y que las razas híbridas (humano-animal o humanoides) son *fan service* deliberado: no se justifican por realismo y no hace falta explicarlas en el lore.
**Estado (2026-11-29):** el cuerpo sale de MPFB/MakeHuman (CC0, anotado en LICENCIAS.md) con `assets/modelos/avatar/construir_humano.py` y después `construir_razas.py`, sin ventana. Luego `exportar_avatar.py` escribe `game/assets/modelos/avatar.bin`, y `AvatarMesh.cpp` mezcla las formas en el juego. Al usuario no le gustaron las figuras toscas: todo debe verse realista. `construir_base.py` censura la base y crea la ropa interior (ropa «Ropa interior» en el editor), la primera prenda sacada de la superficie del cuerpo. Pendiente: las demás prendas y armaduras como capas así (los otros trajes van pintados sobre el cuerpo), y rehacer pelo, sombreros y cascos.
**How to apply:** modela con un esqueleto común y piezas intercambiables (cabeza, torso, brazos, piernas, extras de animal) y deformaciones (shape keys) para el género aparente y las proporciones. Trabaja en una escena aparte del mismo Blender, sin tocar la escena de los interiores, que puede estar usando otra sesión.
