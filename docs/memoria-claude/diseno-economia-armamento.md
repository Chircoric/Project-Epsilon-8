---
name: diseno-economia-armamento
description: "Decisiones de diseño del usuario (2026-11-12) sobre economía de materiales, elementos raros, planos alienígenas y armamento humano/alienígena de Nebulosa"
metadata:
  node_type: memory
  type: project
  originSessionId: 571b32d6-e5db-4f31-adcf-2c8d056f17d4
  modified: 2026-11-12T16:01:40.940Z
---

Decisiones del usuario, aún sin implementar (solo hablado):

- Estación de minería eliminada del código (hecho 2026-11-12); minan solo los drones. Objetivo: ~10 kt/h por dron.
- Materiales a granel (metal, silicato, hielo, gas) **baratos**, con coste = masa real de la pieza. Lo escaso son los **elementos raros** (tabla periódica de 118, ya generada por `AllElementsOf` en el motor, con vetas). Armas humanas piden solo elementos raros; armas de otros diseños piden **planos de tecnología alienígena** + elementos (Z ≥ 95 no existen en la naturaleza).
- Los elementos se muestran en la unidad más cercana (mg/g/kg/t/kt/Mt) y en el panel de almacén va al lado un diagrama de prefijos del SI para distinguir.
- Depósitos en órbita: fabricados por la estación origami y anclados a la nave.
- Armamento humano: torretas cuadradas, estilo industrial rígido. Coilgun (débil, alta cadencia), railgun (más potente pero más lenta que la coilgun), bahías de misiles (explosivo clásico, derribables), y un misil nuclear por torreta (caro, derribable, un solo uso). Cada arma tiene versión ligera y pesada; las pesadas son solo de naves mucho más grandes y poderosas. Railgun espinal (fija al eje, fuerte) y railgun 360 (móvil, mucho más débil y lenta). Los misiles son un tipo de daño nuevo. Habrá defensa puntual.
- Armamento alienígena: láseres de pulso, armas de plasma, torpedos de antimateria, railguns relativistas, cortadores de partículas, etc.
- Escala de combate: naves hostiles con casco y escudo ~20 veces los actuales (el daño del jugador, 20 por 3 s, es muy poco).
- Clases de nave alienígena (designación humana), de menor a mayor: dron, corveta, fragata, crucero, destructor, acorazado, carguero, supercarguero, capital, capital suprema. Cada una en versión ligera, normal y pesada (cambia tamaño, velocidad máxima, nivel de armamento y resistencia). La nave del jugador equivale a una **fragata ligera** y no está hecha para pelear con alienígenas.
- Armas pesadas: solo en naves de la categoría pesada. Railgun espinal: no instalable en todas las naves, obliga a girar la nave entera hacia el blanco, buena a distancia y malísima de cerca; la railgun 360 es peor en todo pero móvil. Defensa puntual: módulos aparte de las torretas, y además plataformas de defensa puntual montables en huecos de torreta clásica.
- Misiles: cuestan energía y materiales al fabricarse; bahías pequeñas 10, medianas 25, grandes 50 misiles.
- Estaciones enemigas: hasta ×30 de vida. Pedido: modo cinemática para ver el daño al oponente; los oponentes deben tener el mismo sistema de zonas vulnerables/prescindibles que la nave humana.
- 6 niveles de estaciones alienígenas: 1 drones de defensa (sencilla), 2 defensa industrial ligera, 3 urbana, 4 instalación de hangares militares, 5 instalación acorazada de defensa suprema, 6 planeta coraza. Idea: dar retos y castigar atacar a la especie enemiga aunque se decida pelear con ella (represalia/escalada).
- Estación de nivel 2 = ×30 de vida de la nave (fragata ligera), de enorme tamaño. Alerta de la especie por región de sistemas (grupos de 4 o 10); destruir un hangar militar la extiende hasta 20 sistemas. Destruir planeta coraza o capital suprema: rendición temporal y luego +50 % en casi todas las estadísticas. Planeta coraza = easter egg raro, no se mueve, jefe final tras los Unicornos (más difícil que la capital suprema); el jugador debe huir de su rango de percepción. Todo documentado en `docs/diseno-combate.md` del repositorio.
- Planeta coraza = tamaño Júpiter. El jugador podrá usar armas pesadas con naves pesadas más adelante. Diseños humanos: sin tecnología alienígena, pero con planos fabricados en la origami y muchos recursos. Acelerador de partículas = módulo de la origami. Fragata ligera inicial: 6 torretas normales y ~30 puntos de defensa (ojo: 2 huecos de torreta los ocupan hoy las bahías de drones); ~100 huecos de armas en supercargueros y ~600 en capitales supremas. Naves sigilosas: sistema pendiente.
- Las bahías de drones mineros son las 2 primeras "torretas" de inicio (de las 6): se pueden cambiar de hueco pero no sacar del inventario de la nave. Naves sigilosas (sistema pendiente): algunos modelos alienígenas podrán cambiar varias armas ligeras por una pesada o por misiles de antimateria o nucleares.
- Misil nuclear: elementos radiactivos naturales + otros hechos en un acelerador de partículas, que es un módulo de estación y pide más elementos radiactivos naturales. Los elementos que pide cada arma humana (W, Re, Co, Nb...) están aprobados.
- Naves mineras alienígenas (2026-11-12): sin variante ligera/pesada, una forma por clase (corveta, fragata, crucero, carguero, supercarguero) con la fila «normal» de `kShipClasses`. Hangares son un tipo de hueco propio. Drones: 2, 6, 12, 24, 60 (rebalance de un amigo, aceptado), 10 kt/h por dron, 2 por bahía. Lag: tope de drones simulados por nave (~24), el resto cuenta como ritmo. Detalle en `docs/diseno-combate.md`, apartado 3.

**Why:** el usuario quiere que la minería sea dinámica por la búsqueda de elementos y planos (exploración), no por el volumen de mineral.
**How to apply:** al tocar costes, armas o inventario, seguir este modelo; "abatible" se interpretó como derribable por defensa puntual (confirmar). Relacionado con [[compilar-nebulosa]].
