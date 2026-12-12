---
name: modelos-tripo3d
description: "Modelos generados con Tripo3D (plan Pro, de pago) cuentan como propios; uso como molde para las cabezas de raza del avatar"
metadata:
  node_type: memory
  type: project
  originSessionId: 940aaf34-edce-4a1a-ae12-dfaaab45b055
  modified: 2026-12-08T07:05:06.722Z
---

El 2026-11-29 el usuario compró el plan Pro de Tripo3D (6000 créditos). Revisó su plan y confirma que no pone «non-commercial» ni «educational use only»: en los planes de pago el copyright de lo generado es del usuario (los modelos del plan gratuito son CC BY 4.0 y no valen aquí). Decidimos seguir adelante.

El plan de trabajo está en `EpsilonEngine/assets/modelos/avatar/referencias/PLAN_PROMPTS.md`. A 2026-11-29 hay un conector MCP directo de Tripo Studio (con él se eligen modelo, caras, calidad y multivista; no genera imágenes desde texto), mientras que el generador Tripo del complemento de Blender está apagado. La cuenta conectada aún no tenía ningún modelo.

**Why:** las reglas del proyecto solo admiten recursos propios (CC BY-SA 4.0) o CC0 de terceros. La licencia Free Standard de Sketchfab y la «gratis para uso comercial» están prohibidas.
**How to apply:** trata lo generado con Tripo como recurso propio bajo CC BY-SA 4.0 y anótalo en `LICENCIAS.md` como generado con Tripo3D en plan de pago. Las cabezas de animal se usan de **molde**: se proyecta la cabeza humana de MPFB sobre ellas (Shrinkwrap/Surface Deform) para crear las formas `craneo_*` sin cambiar la malla, y las orejas y cuernas se separan como piezas. Ver [[avatares-jugador]].

**2026-12-02, felina hecha:** el usuario genera en la web de Tripo (la imagen desde texto con Nano Banana Pro; las otras 3 vistas, una a una con la de frente como referencia) y yo no puedo hacer imágenes desde texto por el conector. Ajustes buenos del modelo: H3.1, malla Ultra, textura 2K, PBR y delight, triángulos, 200 000 caras (45 créditos). Con «wildcat» y piel lisa sale un puma bien (`referencias/felino_busto_v2.glb`, 194 k triángulos, 62 islas, cuello en tubo abierto por detrás); con solo texto salió un zorro. Hay que dar cuatro vistas coherentes (frente, izquierda, derecha, nuca). Falta proyectarlo sobre la cabeza del juego (`craneo_felino`) y las otras seis razas.

**Cabeza entera (felina, 2026-12-02):** `assets/modelos/avatar/construir_cabeza_raza.py` mete `cabeza_<raza>` en avatar.blend (escala unica 0.29, ojos a z 1.679, 20k tris, formas heredadas). El cuello de Tripo es una lamina hueca y rompe al ajustarlo: se corta en z 1.563 y el cuello del cuerpo sube hasta ahi (forma `cabeza_oculta` = tubo radial de 5 cm desde z 1.505). Extruir el borde NO funciona (la malla decimada tiene miles de bordes abiertos). Pendiente: textura gris teñida, ojos, juego (saltar zona `cabeza`, ojos y orejas placeholder), exportador, tests.

**Macho y hembra (2026-12-02):** el usuario decidió generar cada especie en macho y hembra (el andrógino no sale de verdad). Guía con los prompts de 10 especies (añadidas úrsida y dos roedoras): `referencias/GUIA_TRIPO_CUERPOS.md`. La hembra se genera con el frente macho como referencia. Falta la hembra felina y proyectar el cuerpo del juego sobre ambos moldes para las formas de género.

**Modelos completos (2026-12-08):** 23 cuerpos en `referencias/` (12 especies; cocodrilo sin género; añadidas úrsida, roedora, tigre, león, cocodrilo). Revisión y pendientes en `referencias/REVISION_MODELOS.md`; las modificaciones van en otra sesión. 647 MB de glb sin excluir en .gitignore: no subirlos.

**Formas del cuerpo híbrido (2026-12-02):** el usuario mantiene macho y hembra por especie y pidió que las deformaciones de los híbridos se vean bien. `formas_cuerpo_raza.py` transfiere las formas humanas (barras, género, columna) a `cuerpo_<raza>`; probado en felino, pero el usuario dijo que se veía muy mal y **se restauró** avatar.blend y avatar.bin (2026-12-03); el script queda sin aplicar. El usuario está haciendo una herramienta nueva para las deformaciones y se integrará cuando esté terminada: no volver a aplicar esta transferencia. Mientras, su prioridad es generar los modelos en Tripo (guía corta y `asistente_tripo.html` en `referencias/`). Las otras 6 razas siguen con cuerpo humano + cráneo propio.

**Cuerpo entero (2026-12-03):** el usuario genera en la web de Tripo (plantilla «Arcilla de impresión» → vistas con Nano Banana Pro 3:4 → multivista). `construir_cuerpo_raza.py` lo mete como `cuerpo_felino` (33k tris, sin costuras al reducir en dos pasadas con grupo de vértices; `modifier_apply` falla con grupos, usar copia evaluada). El juego lo usa para la raza felina; faltan ojos, pelo, barras y género. El usuario prefiere generar él mismo en la web (control de calidad): no lanzar tareas de Tripo sin preguntar.
