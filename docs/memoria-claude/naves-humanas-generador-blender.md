---
name: naves-humanas-generador-blender
description: "Cómo se modelan los cascos humanos por clase: guion Python en Blender sin interfaz (no el MCP) y trampas de nombres de zona"
metadata:
  node_type: memory
  type: project
  originSessionId: 5591bf52-c71e-4b0d-9591-2fc5053203e9
  modified: 2026-12-10T03:08:10.964Z
---

Los cascos de las clases humanas se generan con un guion por clase (`assets/modelos/<clase>/construir_<clase>.py`, empezando por `corveta/`) que se ejecuta con `blender.exe --background --factory-startup --python ...` y exporta `.gltf` + `.bin` a `game/assets/modelos`. Reusa las funciones de `estacion_origami/construir_estacion.py` y los materiales de `nave_epsilon.blend`; las texturas son las de la nave inicial.

**Why:** el addon del MCP de Blender estaba desactualizado (protocolo 19) y no conectaba; el modo sin interfaz no necesita al usuario y es reproducible (se edita el guion, no el `.blend`).

**How to apply:** para la siguiente clase, copiar el guion de la corveta y su tabla de parámetros; borrar objetos y mallas tras cada variante (si no, los nombres salen con sufijo `.001`); exportar con `export_extras=True`. En los nombres de pieza evitar «port», «ring», «core», «bow», «engine» dentro de otras palabras (`soporte` cambia el lado de un radiador: escribir `apoyo`). Para ver el resultado sin el juego, renderizar con Workbench desde un guion aparte; en el juego, `nave nueva 0.6 <clase> <variante>`.

Relacionado: [[modelos-gltf-nebulosa]], [[pasillo-modulo-referencia]].
