---
name: powershell-codificacion-utf8
description: "No reescribir archivos del repo con Get-Content -Raw | Set-Content en PowerShell 5: estropea las tildes (mojibake) y añade BOM"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 48031a6e-a442-4526-a962-87c4ddff5de4
  modified: 2026-11-30T17:15:05.227Z
---

En Windows PowerShell 5.1, `(Get-Content f -Raw).Replace(...) | Set-Content f -Encoding utf8` lee el UTF-8 sin BOM como ANSI y lo guarda como UTF-8 con BOM: todas las tildes salen «Ã­», «Ã±»… Pasó con `sphere.hlsl` el 2026-11-30. Lo arreglé con un script de Python que vuelve a codificar en cp1252 y quita el BOM.

**Why:** los archivos del proyecto son UTF-8 sin BOM, con comentarios en español.

**How to apply:** para editar, usa Edit o `sed -i` en Bash. Si hace falta PowerShell, usa `[IO.File]::ReadAllText(f, [Text.UTF8Encoding]::new($false))` y `WriteAllText` con esa misma codificación. Relacionado: [[powershell-bloqueos-parciales]], [[scripts-con-barras]].
