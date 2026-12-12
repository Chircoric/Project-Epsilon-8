---
name: necesidades-comer
description: "Comer, beber y cuidarse es mecánica del juego; los modelos no traen nada servido; plan en docs/plan_avatar_comer.md"
metadata:
  node_type: memory
  type: project
  originSessionId: a7b95d28-40d6-40e9-abc8-a9cbb131f1f9
  modified: 2026-11-30T02:05:19.085Z
---

Desde el 2026-11-29, el jugador tiene que alimentarse y cuidarse continuamente, o sufre problemas y debuffs. Por eso los modelos no llevan comida ni bebida ya servidas: el juego saca las tazas, el café y las raciones al pedirlos (vacíos `*_entrega` en las expendedoras de la cafetería). El plan de los modelos y animaciones del avatar comiendo está en `EpsilonEngine/docs/plan_avatar_comer.md`; antes hay que hacer el modelo del jugador ([[avatares-jugador]]).

El 2026-11-29 planteó ampliarlo: ficha del avatar como la de los sub capitanes NPC (docs/multijugador.md §8, regla 21), con buffs y debuffs mayores y mantenimiento tipo misiones secundarias de RPG, simple y realista. El diseño (cifras para probar) está escrito en `EpsilonEngine/docs/diseno-mantenimiento-avatar.md`, sin código. Su §14 recoge las seis decisiones del usuario del 2026-11-29 (muerte definitiva en Realista, mando del dueño cedible, módulo Hábitat en la estación de nivel 2, suministros, trajes, armaduras) y lo que falta por decidir. Después pidió (mismo día): muerte con reaparición si se descuida todo; fallar en dormir y comer da alucinaciones, de distorsión visual a ataques falsos y psicosis; gimnasio, nutrición y sueño deciden la movilidad en planetas extremos y la agilidad al escapar de la nave ([[escape-capsulas]]), y se ven en músculo, grasa y mirada; y plazos largos, para no cuidarse varias veces en poco tiempo. Ojo: los sub capitanes los llama «comandantes» y solo están diseñados (constantes en Balance.h, sin lógica).

**Why:** el usuario lo decidió como nueva mecánica.
**How to apply:** no modeles comida servida en los interiores nuevos; deja puntos de entrega. Las cifras de necesidades se diseñan aparte ([[balance-cifras-iniciales]]).
