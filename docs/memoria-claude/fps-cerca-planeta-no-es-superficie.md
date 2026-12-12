---
name: fps-cerca-planeta-no-es-superficie
description: "De muy cerca de un planeta (1,15 radios) los FPS caen igual con horneado o sin él; el cuello no es Rock/Terrestrial (medido 2026-11-29)"
metadata:
  node_type: memory
  type: project
  originSessionId: 48031a6e-a442-4526-a962-87c4ddff5de4
  modified: 2026-11-30T16:37:41.369Z
---

Medido el 2026-11-29 con Europa (semilla 6, `buscar hielo 1`, `foto 1.15 35 10`, `--no-vsync`): a 1600×900 va a ~8-10 FPS y a 800×450 a ~145. Es decir, 4× píxeles → ~20× más lento. Con `horneado no` y con `horneado 4096` da lo mismo, aunque el horneado está listo desde el fotograma 300. A 2,6 radios va a ~160 FPS.

**Why (resuelto el 2026-11-30):** el horneado solo se usa mientras `pixelRadius <= 1,25 · alto / π` (`SdlGpuBackend.cpp`, `sharpEnough`: con 4096, unos 815 px). Más cerca se vuelve a calcular la superficie en vivo, así que apagarlo o encenderlo no cambia nada. En Europa, `EuropaRoots` es casi todo el coste en vivo: de cerca, a 1600×900 en Ultra, va a 8 FPS con raíces y a 25 sin ellas. La calidad escala por la resolución de la escena (50/75/100 %).

**How to apply:** antes de optimizar sombreadores de planetas «porque de cerca va lento», perfilar la GPU. Otras trampas: `--size` lleva dos números (`--size 1600 900`); «1600x900» se come el siguiente argumento. Al comparar capturas de cerca entre dos `.exe` de velocidad distinta, la vista cambia (el planeta gira con el tiempo real); compara de lejos. Relacionado: [[medir-fps-planetas]].
