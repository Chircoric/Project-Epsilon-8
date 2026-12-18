---
name: avatar-peinados
description: "Peinados del avatar (2026-12-01): diez CC0 de MakeHuman montados; ideas pendientes de editar forma y color"
metadata:
  node_type: memory
  type: project
  originSessionId: 74e75349-cd8d-460b-a0ea-b332929f7438
  modified: 2026-12-01T19:18:02.989Z
---

El 2026-12-01 el usuario aprobó montar los diez peinados CC0 del sistema de MakeHuman («Sí, los 10»). Quedaron en el juego y probados, sin commit; cómo funcionan está en `EpsilonEngine/assets/modelos/avatar/LEEME.md`.

Ideas del usuario sin aprobar todavía: que los jugadores muevan mechones y modifiquen la forma del pelo con una herramienta que deforme la malla, color libre, y más peinados. El paquete «Hair 01» de MakeHuman (CC0, 217 MB) no se aprobó descargarlo; los «Hair 02» y «Hair 03» son CC BY y no valen. Antes había preferido probar con Tripo (dos pruebas, ambas salieron con la cabeza fundida; ver [[modelos-tripo3d]]).

**Why:** el usuario quiere que cada jugador deje el pelo a su gusto.
**How to apply:** pedir permiso antes de descargar paquetes o gastar créditos; ver también [[avatares-jugador]].

**Actualización 2026-12-01:** hecha la herramienta de mechones (4 por jugador, punto + empuje + grosor + simetría, en el aspecto de 152 cifras, protocolo 10). Sin commit. La prueba del puente (`game_tests.cpp` ~8519) falla porque `puente_sala_*` queda fuera de sus límites: es de otro trabajo, no del pelo. Pendiente: color libre, placeholders Rapado/Cresta/Rastas/Moño.
