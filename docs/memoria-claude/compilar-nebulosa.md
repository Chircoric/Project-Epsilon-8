---
name: compilar-nebulosa
description: "Cómo compilar y capturar Nebulosa en este equipo, y por qué conviene reconstruir limpio tras tocar cabeceras"
metadata:
  node_type: memory
  type: reference
  originSessionId: 3469e37a-bc8c-48d6-a542-7e278eb0a91d
  modified: 2026-11-30T03:58:16.530Z
---

Compilar desde la raíz del proyecto, con VS 18: `cmd /c "<VS>\VC\Auxiliary\Build\vcvars64.bat >nul && cmake --build EpsilonEngine\out\build\x64-sdl-release --clean-first --target epsilon_game epsilon_game_tests"`, con `<VS>` = `C:\Program Files\Microsoft Visual Studio\18\Community`. El aviso de `vswhere.exe` es inofensivo.

Ninja dejó una vez `Tutorial.cpp.obj` sin recompilar tras cambiar `Session.h`, y el fallo parecía de lógica: leía `ship_` con el diseño antiguo. Tras tocar cabeceras, usar `--clean-first`. Tarda unos 3 minutos, y las pruebas unos 2.

Si una captura no refleja un cambio de `.hlsl`, comprobar que `epsilon_game.exe` es posterior a `generated/shaders/ps_*.h`: antes del 2026-11-07 el backend no dependía de esas cabeceras y el exe llevaba el shader anterior. Ya se añadió `OBJECT_DEPENDS` en CMakeLists.txt. Si el usuario tiene el juego abierto, el exe está bloqueado: renombrarlo (`epsilon_game_oldN.exe`) y avisar.

Si `cl` falla con C1060 («espacio de montón insuficiente»), falta memoria, no hay error en el código: repetir con `-j 2`. El 2026-11-29 lo causaba un Blender abierto desde hacía días que ocupaba unos 48 GB. `--clean-first` con `--target` borra también los demás ejecutables: hay que compilar después todo. Desde Bash, escribir el `.bat` de compilación con la herramienta Write (`printf` rompe las rutas con `\U`).

Para capturar un planeta concreto: `--seed 1 --cmd "creativo" --cmd "buscar terrestre"` (con la semilla por defecto no hay mundos terrestres); añadir `--atlas-astro` para verlo en el mapa.

Se puede ver el juego sin manos: `epsilon_game.exe --mode 2 --no-tutorial --frames N --size 1600 900 --save b.sav --screenshot a.png --cmd "..."`, ejecutado desde la carpeta del .exe (por las fuentes). `--wheel`, `--atlas`, `--atlas-astro` y `--click F X Y` abren y pulsan la interfaz. Relacionado: [[python-en-este-equipo]].
