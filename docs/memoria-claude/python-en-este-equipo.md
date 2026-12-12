---
name: python-en-este-equipo
description: Este equipo no tiene Python en el PATH; hay un intérprete de Ansys sin numpy ni Pillow
metadata:
  node_type: memory
  type: reference
  originSessionId: 4dbb5106-84b7-4e1c-ac39-789f5ef839c2
  modified: 2026-11-07T05:03:42.194Z
---

`python` en el PATH es solo el alias de la Microsoft Store. Hay Python 3.10 con la biblioteca estándar en `C:\Program Files\Ansys Inc\v261\Scade One Student\commonfiles\CPython\3_10\winx64\Release\python\python.exe`, sin numpy, Pillow ni perlin_noise. Sirve para ejecutar `EpsilonEngine/tools/generar_modelos.py`, que solo usa la biblioteca estándar.

Tampoco hay poppler ni pypdf, así que Read no abre PDF. Los exportados de Google Docs (Skia) se leen con un script propio de zlib y ToUnicode.
