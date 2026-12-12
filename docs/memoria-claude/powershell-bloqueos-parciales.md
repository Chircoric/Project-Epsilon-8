---
name: powershell-bloqueos-parciales
description: Una orden de PowerShell rechazada puede haber ejecutado parte del script; comprobar antes de repetirla
metadata:
  node_type: memory
  type: feedback
  originSessionId: 4dbb5106-84b7-4e1c-ac39-789f5ef839c2
  modified: 2026-11-06T07:20:54.672Z
---

En este equipo, el aviso "Remove-Item on system path '//' is blocked" apareció en un script largo que usaba `.Remove(...)` sobre cadenas, y parte del script ya se había aplicado a los archivos.

**Why:** repetir el script tal cual duplicó líneas en una cabecera, porque las sustituciones se aplicaron dos veces.

**How to apply:** tras un rechazo así, revisar los archivos antes de repetir. Para ediciones largas, escribir el script con Write en el scratchpad y ejecutarlo. Sin BOM, PowerShell 5.1 lee mal los acentos, así que los textos con tildes se editan con Edit. Relacionado: [[python-en-este-equipo]].
