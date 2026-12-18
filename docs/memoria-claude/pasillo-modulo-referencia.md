---
name: pasillo-modulo-referencia
description: El pasillo acolchado de assets/modelos/pasillo/pasillo_prototipo.blend es el módulo de referencia aprobado para el resto de piezas del interior humano
metadata:
  node_type: memory
  type: project
  originSessionId: 5b9fbf42-f2ae-4fe1-8b9e-958a316ac8b5
  modified: 2026-11-19T11:30:57.400Z
---

El 2026-11-19 el usuario aprobó del todo («es perfecto, me encanta») el prototipo de pasillo `EpsilonEngine/assets/modelos/pasillo/pasillo_prototipo.blend` (v2 acolchado, color carne, luces cálidas). Es la referencia de estilo y de detalle para los demás módulos: cruce en T, esquina, rampa, escalera, puerta de esclusa, nicho con consola.

Rasgos que el usuario fue pidiendo y que deben repetirse:
- todo acolchado y de cantos redondos, nunca de caja: zócalo con canto de 18 cm, parachoques de cuaderna con sección de superelipse, sin piezas que se crucen;
- tuberías y vivos sin pellizcos (transporte paralelo y Chaikin, en `pasillo_lib.py`);
- luces en tubo de neón con sus uniones;
- cada pieza termina limpia contra la de al lado: pletinas bajo las cuadernas, rejillas como tapas de drenaje con marco y asiento, juntas de goma;
- puertas correderas con apertura manual: palanca de eje vertical en un bolsillo, mango hacia el centro con tope; lector de manos y piloto de estado (verde abierta, ámbar cerrada a mano, rojo cerrada por el sistema);
- colisiones toscas, una caja por pared u objeto, para ahorrar procesador.

**Why:** el usuario detesta los modelos que se ven cuadrados o low poly; este nivel de detalle es el mínimo.
**How to apply:** los módulos nuevos se modelan en Blender a partir de las piezas de la colección `modulos` y de `pasillo_lib.py`, y cada uno se enseña con un render antes de darlo por hecho. Relacionado: [[interior-estilo-humano]], [[interior-cabina-plan]].
