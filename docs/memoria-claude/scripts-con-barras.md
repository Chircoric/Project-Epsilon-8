---
name: scripts-con-barras
description: "En este equipo, los scripts con barras invertidas o \\n se escriben con Write, no con heredoc ni perl en línea"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 964e7086-2fa0-4566-b2be-76338cff2bb7
  modified: 2026-11-27T16:04:26.949Z
---

Las barras invertidas se pierden o se convierten en caracteres de control:
- En un heredoc del Bash tool, `\\` se reduce a `\`.
- En los reemplazos de perl en línea, `\\n` puede acabar como salto de línea real.
- En `re.sub` de Python, una cadena de reemplazo con `\a` o `\v` se interpreta como escape.
Con eso se estropearon rutas de Windows y cadenas de C++.

**Why:** con perl -0pi y una variable de shell sin exportar, un reemplazo dejó vacío un bloque entero de sphere.hlsl, y hubo que reconstruirlo.

**How to apply:**
- Para cambios con barras o saltos de línea literales, escribe el script con Write y ejecútalo después, o usa Edit.
- En Python, pasa el reemplazo como lambda.
- Antes de un reemplazo de bloque, comprueba que el texto nuevo no está vacío (`die unless length`).
- Relacionado: [[powershell-bloqueos-parciales]].
