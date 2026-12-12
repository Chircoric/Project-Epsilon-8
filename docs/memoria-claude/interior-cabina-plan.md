---
name: interior-cabina-plan
description: "Rediseño acordado del interior (cabina de la nave de 1,5 km): puente de 40 m, zonas, estilo redondo y hexagonal"
metadata:
  node_type: memory
  type: project
  originSessionId: 51bf17c5-5644-4113-a187-c1b672abdd08
  modified: 2026-11-18T03:46:04.956Z
---

Pedido el 2026-11-17 (solo plan, sin empezar):
- Puente ~40 m de ancho y 4–5 m de alto. Su ventanal debe coincidir con el ventanal frontal de la cúpula de la nave (nave.gltf, 1,5 km); desde dentro se debe notar que se está en la nave.
- Sin camarotes ni zonas residenciales (están en los anillos, ~2 km de circunferencia). Zonas de la cabina, amplias porque la tripulación es grande: reposo temporal junto a la cabina, armería de emergencia, cápsulas ([[escape-capsulas]]), recreativa con jardines artificiales, soporte vital exclusivo de la cabina.
- Esclusas y compuertas en casi cada pasillo y sala; dos ascensores, escaleras y corredores. Casi todo lo demás es mantenimiento: puertas bloqueadas, sin interior por ahora.
- Estilo: más hexagonal y poligonal; pasillos redondeados al estilo de la ciencia ficción televisiva clásica. El suelo, con textura orgánica, no un patrón de placas repetido (las manchas actuales parecían de vaca).
- El usuario ve el interior actual caricaturesco frente al estilo semirrealista del juego; el horneado se dejó en pausa (HORNEAR = {} en construir_interior.py).

**Avance (2026-11-17/18):** el puente grande de 40 × 11,2 m y la esclusa triple a estribor ya están hechos por código (`game/src/BridgeDeck.cpp`, `docs/interior_ventanal.md`); la cubierta de la nave empieza ahora en el puente (`DeckPlan::origin`, z de cubierta = z del glTF). Falta abrir la esclusa y el paseo exterior con botas magnéticas (casco dibujado + rayo a `ModelPart::collision`), y las zonas del plan (armería, cápsulas, recreativa, ascensores) con estilo hexagonal. Ojo: las recetas `pisar` antiguas hay que desplazarlas −498 en z.

**Puente modelado (2026-11-18):** el puente ya no son cajas. Lo que se ve sale de `assets/modelos/puente/construir_puente.py` → `game/assets/modelos/puente.gltf`. Los choques siguen en `AddBridgeSolids`: el script repite sus cifras, y si se cambia una medida hay que cambiarla en los dos sitios. La esclusa sigue en código.
- Estilo pedido por el usuario: el puente del helicarrier, el centro de mando de NERV y el puente de la Forward Unto Dawn. Es decir, gradas escalonadas con luz azul, una torre hexagonal achaflanada y remachada, barandillas de celosía y franjas de aviso. Esas imágenes son solo referencia.
- El usuario pidió más visibilidad hacia arriba. Se hizo así: bóveda que sigue `puente_cupula` (tabla `DOME`) y un tragaluz de x ±17,4, z −519…−501. Por fuera lo lleva `nave.gltf`, generado con `assets/modelos/nave_epsilon/ventanal_techo.py`.

**Tercera versión (2026-11-19):**
- El puente mide 54,2 m (x ±27,1, montantes de la nave), para que su cristal coincida con el ventanal. Por fuera, el tramo `puente_ventanal_mando` enseña la sala: `ventanal_mando.py` en nave_epsilon.
- `construir_puente.py` genera también `PuenteChoques.cpp`: cajas de choque, sillas y sitios.
- Gradas en hexágono que baja de popa a proa. Sala de servidores dentro de la isla, con camino marcado.
- Sillas sin ruedas, que giran y se ponen el arnés, con un NPC por puesto que se releva con E. Viven en `GameLayerPuente.cpp` y en `GameSession::NearStation`.
- Pantallas animadas en Ultra, con 8 fotogramas.
- **Al usuario le gustó el interior («exactamente como lo pedí») y seguirá pidiendo cambios de detalle sobre esta base.**
- **Edición (2026-11-19):** el usuario quiere editar a mano en Blender, no a base de primitivos del guion.
  - `puente.blend` está ordenado en colecciones: `puente`, `choques` (cada trozo suelto es una caja), `sitios` (vacíos `asiento_NNN` y `sitio_*`) y `cortes`.
  - `exportar_puente.py` exporta el glTF y `PuenteChoques.cpp` desde el `.blend`.
  - `construir_puente.py` regenera desde cero y borra lo editado.
  - Sala en T de popa: `kBridgeVestibule` = 14,4.
  - Arnés hecho por el juego a la medida de cada personaje (`BuildSeatHarness`).
