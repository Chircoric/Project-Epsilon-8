---
name: antimateria-estacion-nivel-2
description: "Decisión (2026-11-19): quitar las centrales; la antimateria la hace un módulo generador de una estación principal nueva (nivel 2), fabricado por la origami"
metadata:
  node_type: memory
  type: project
  originSessionId: 69ca612d-d07e-475f-a554-07f22706ee4e
  modified: 2026-11-30T02:05:19.245Z
---

Decidido por el usuario, aún sin implementar:

- Las **centrales** (StationKind::Power) se quitan del juego (no solo ocultar): fuera el comando `central`, la rueda, el tutorial que la pide y el almacén de antimateria de la central.
- Los **generadores de antimateria** pasan a ser un **módulo** de una **estación principal nueva (nivel 2)**, aún sin definir; la **origami** solo fabrica el módulo.
- La energía del generador sale de un **colector** (de la estación, junto a estrella o agujero negro).

- Definición (2026-11-19): la estación nivel 2 **la fabrica la origami**, **no la puede llevar la nave** (a diferencia de la origami), **es modular** y tiene más capacidades y herramientas que la origami.

- (2026-11-29) La estación tendrá además un módulo **Hábitat** (zonas residenciales, gimnasios y comedores) para las [[necesidades-comer]].

**Why:** la antimateria deja de ser un edificio suelto y pasa a la progresión origami → estación principal.
**How to apply:** antes de tocar código, pedir la definición de la estación nivel 2 (huecos, coste, dónde se despliega). Hay que migrar partidas guardadas (SaveGame), tutorial, HUD y pruebas. Relacionado con [[diseno-economia-armamento]].
