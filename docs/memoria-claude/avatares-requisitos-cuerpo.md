---
name: avatares-requisitos-cuerpo
description: "Requisitos del usuario (2026-11-29) para el cuerpo de los híbridos: base censurada, ropa interior, volúmenes, postura por animal, músculo y skins de admin"
metadata:
  node_type: memory
  type: project
  originSessionId: 74e75349-cd8d-460b-a0ea-b332929f7438
  modified: 2026-12-01T21:19:29.332Z
---

Pedido por el usuario el 2026-11-29, además de [[avatares-jugador]]:

- Modelo base desnudo pero **censurado** en todo el cuerpo (nada de genitales ni parecido), solo para mecánicas como bañarse. En el editor lleva **ropa interior extendida**.
- La ropa es modificable: puede tapar manchas o pelaje, pero debe respetar los **volúmenes**.
- Cuerpos adaptados al animal: arco de columna y cuello, espalda, zona de la cola y «si acaso» las piernas.
- El género de los híbridos, parecido al del humano; una opción de **exceso de músculo** disponible para mujeres y hombres.
- **Skins especiales** concedidas por un administrador.
- Quiere un resultado semirrealista; preguntó si las texturas las hace mejor Claude o Tripo.

Después pidió que el jugador ajuste el cuerpo con **barras deslizables** (pechos, espalda, cintura, cadera, piernas, estatura…) y añadió **profundidad del cuerpo** y **forma de la columna** (2026-11-29). Las complexiones quedan como juegos de barras. Sin confirmar: si el sistema de cuidado (`docs/diseno-mantenimiento-avatar.md` §12) suma sobre las barras de músculo y grasa o si esas se eligen solo al crear el tripulante.

Las barras quedaron hechas y probadas el 2026-11-29, sin commit.

Censura borrosa: hecha (sin commit a 2026-12-01). El usuario pidió el 2026-12-01 **quitar la censura del pecho a «hombre»**: se aplicó solo a la categoría «Masculino» del género aparente (más de 80); con el resto el pecho sigue borroso, y la cadera (entrepierna y glúteos) con cualquiera. Interpretar «Más bien masculino» como cubierto fue decisión de Claude, sin confirmar. En «Masculino» sin ropa los pezones van **solo pintados** (areola.png, suave y apagada, sin relieve): el usuario pidió que fueran realistas y nada obscenos; quitar el alisado se descartó porque en el cuerpo femenino se vería a través del traje. El suavizado geométrico de `censura.py` sigue puesto (no quitarlo sin preguntar); sigue sin haber genitales en malla ni texturas.

Fallo previo visto el 2026-11-29, sin arreglar: la zona «manos» de `exportar_avatar.py` coge parte de los pies, y las manos salen pintadas como brazos (`zona_munecas_z` queda por debajo de las manos en pose A).

**Why:** definen el editor del tripulante y el montaje en Blender.
**How to apply:** el detalle y lo que aún es propuesta están en `EpsilonEngine/assets/modelos/avatar/referencias/PLAN_PROMPTS.md`; ver también [[modelos-tripo3d]].
