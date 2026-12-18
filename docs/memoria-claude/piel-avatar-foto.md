---
name: piel-avatar-foto
description: "Piel del avatar humano: fotos CC0 de MakeHuman teñidas por el editor, no ruido ni detalle gris; muestra pendiente de aprobar"
metadata:
  node_type: memory
  type: project
  originSessionId: c215e4d8-7957-4fcf-a40e-92d3c2c24a11
  modified: 2026-12-03T01:44:35.895Z
---

El 2026-12-01 el usuario rechazó la piel por ruido y la de «detalle gris + relieve sacado de la foto» (se veían granuladas) y propuso usar pieles como las de Engineer Genesis modificadas por el editor. La muestra hecha así (sin integrar) está en `Desktop\PROYECTO EPLSILON-0\muestra-piel-foto\` (`generar_piel_mh.py`, diff, texturas y capturas).

- El cuerpo del avatar es `hm08` de MakeHuman con su UV: las pieles de MPFB (`%APPDATA%\Blender Foundation\Blender\5.2\extensions\.user\blender_org\mpfb\data\skins`, CC0 según su `.mhmat`) encajan sin hornear.
- La foto se divide por su tono medio y el editor multiplica por el tono (media 0,72 = `kSkinTextureMean`). Sin relieve sacado de la foto: era la causa del grano.
- Se borran las zonas de la censura, el pelo rapado del cráneo y los ojos pintados.

- 2026-12-01, v2 (`muestra-piel-foto\v2-ojos-pestanas-arrugas\`): ojos y pestañas de MakeHuman (`construir_ojos.py`, ajuste .mhclo propio sobre el humano deformado; la córnea se quita), iris teñido por el editor, pestañas elegibles (4 + ninguna) y arrugas = fotos joven/mediana/mayor. `AvatarLook` crece 2 bytes (92 cifras) y el protocolo pasa a 9.
- La esfera `ojos` vieja quedaba metida en el cráneo; lo que se veía era piel dentro de la cuenca. En `avatar.blend` las formas del cuerpo están todas a 1: para renderizar, ponerlas a 0.

- v3 (`v3-brillo-cejas-piel\`): cejas elegibles (6 de MakeHuman), aspecto de 94 cifras; el alfa del mapa ORM marca materiales en `mesh.hlsl` (<0,25 piel: sin desgaste de chapa y luz que se cuela bajo la piel; 0,25-0,75 ojo mojado con reflejo propio). Las normales del iris se abomban en `GameModels.cpp`, porque MakeHuman lo hace cóncavo. En vista, -Y es arriba.
- Lo que más delata ahora es el pelo: piezas toscas del maniquí. MPFB trae 10 peinados CC0 (`data/hair`).

- v4 (`v4-costuras\`): las normales se igualan entre piezas del cuerpo y en las costuras de la UV (en `MakeOrganicAvatar`); eso quitaba los dientes de sierra de barbilla y cuello. Medidas del cuerpo base: oreja en (±0,084, −0,05, 1,655); la cabeza va de y −0,12 (frente) a +0,01 (nuca). Lo borrado de la foto es detalle neutro, no un promedio de la UV (que marcaba las costuras).
- v5 (`v5-patilla\`): la mancha delante de la oreja era la patilla de la foto, que el borrado por color dejaba a medias. Ahora se borra entera la caja |x| > 0,06, y de −0,12 a −0,055, z de 1,60 a 1,75 (sin la oreja). Solo cambian las texturas `piel_color_*`.
- 2026-12-01: INTEGRADO en la carpeta principal (sin commit). Pieles en `game/assets/modelos/piel/`, ojos, pestañas y cejas en `.../ojos/`. El aspecto pasa a 158 cifras (152 de los mechones + 6) y el protocolo a 11. En `avatar.bin`, el cuerpo y la cara van con el bit 2 (imagen vacía + UV). Ya no se borra el pecho de la foto, solo la cadera, para que «Masculino» sin ropa tenga pezones de verdad; con piel fotográfica, la areola pintada no se aplica. `muestra.diff` se hizo contra la carpeta principal de entonces, no contra la copia original: para mezclar, no se puede usar como base de tres vías.

- 2026-12-02: cejas y pestañas con mezcla suave (`MeshInstance::soft`, PSMeshSoft); color y brillo por zonas y poros suaves (`GRANO`) en `generar_piel_mh.py`; iris con fibras (`detalle_iris.py`). Parpadeo: forma `parpados_cerrados` en avatar.blend (`crear_parpados.py`: el canto se halla por visibilidad, porque la malla no tiene agujero en el ojo, y el párpado gira alrededor del globo con una placa rígida de 3,5 mm). Va empaquetada en v2 (dos medios flotantes) y la aplica mesh.hlsl con `MeshInstance::blinkSeed`; orden `parpadeo`. Las capturas con `--screenshot` ya no muestran la ventana (`--mostrar`).

**Why:** el usuario quiere piel realista como la de la tripulación de Engineer Genesis ([[avatares-jugador]], [[avatares-requisitos-cuerpo]]).
**How to apply:** partir de esta muestra. Falta que el usuario la apruebe y anotar las pieles en `LICENCIAS.md` antes de subirlas.
