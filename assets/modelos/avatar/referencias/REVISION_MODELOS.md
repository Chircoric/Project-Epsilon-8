# Revisión de los cuerpos de Tripo3D (2026-12-08)

23 modelos, 12 especies. Solo se revisaron: **no se modificó ningún `.glb`**. Las vistas están en `revision/<especie>_cuerpo.png` y `_cabeza.png` (izquierda macho, derecha hembra), las cifras en `revision/datos.json` y se repite con `blender --background --factory-startup --python revision/revisar.py`.

No se revisaron las texturas (las vistas son en gris) ni los dedos de cerca.

## Mallas (bien)

- Los 23 son **una sola pieza cerrada**: sin agujeros, sin trozos sueltos y sin aristas rotas.
- Todos miran hacia el mismo lado y traen textura de 2048.
- Casi todos tienen **960 000 a 1 000 000 de triángulos** (la felina macho, 299 000). El juego usa unos 33 000: la reducción pasa de 9 a 30 veces, y `construir_cuerpo_raza.py` hay que probarlo con ese tamaño.

## Para resolver en la próxima sesión

### Común

1. **Escala por la altura total.** `construir_cuerpo_raza.py` lleva a 1,80 m contando las orejas. La liebre quedaría con el cuerpo mucho más bajo que las demás (las orejas son cerca de un sexto de su altura). Escalar por la altura de ojos o de hombros.
2. **Brazos en ángulos distintos.** La aviar hembra los tiene casi pegados (ancho 0,39 de la altura); aviar macho, vulpina, lepórida y sauria hembra, bajos (0,53); cérvida, úrsida y cocodrilo, abiertos (0,66 a 0,76). Los cortes por zonas (`zona_brazo_x`) y la ropa necesitan ajuste por especie.
3. **Ropa interior esculpida.** Casi todas las hembras traen top y braga con tirantes en relieve; la felina hembra, solo la parte de abajo; los machos felino y león, la de abajo. Decidir: alisar, o usarla como forma de la prenda.
4. **Abdomen y pecho marcados** en casi todos (como la felina): alisado previo.
5. **Relieve granuloso** en un muslo o en las piernas (zorro, león, roedor, sauria): alisado suave.
6. **Ojos.** Unos traen párpados (felinos, cánido) y otros globos esculpidos (liebre, ciervo, sauria). `construir_ojos_raza.py` necesita medidas por especie.

### Por especie

| Especie | Estado | Detalle |
|---|---|---|
| Felina | bien | La hembra no trae top. |
| Cánida | bien | La más limpia. |
| Vulpina | bien | La hembra tiene pelo esculpido en la cara y el macho no. |
| Lepórida | revisar | La hembra tiene **cola** (pompón) y el macho no. Escala (punto 1). |
| Cérvida | bien | Orejas muy anchas: afectan a cascos. |
| Úrsida | bien | La cabeza de la hembra se parece a una felina. |
| Aviar | revisar | Plumas esculpidas que bajan hasta el pecho y la espalda: chocan con el sistema de cobertura y con la ropa. Brazos de la hembra (punto 2). |
| Sauria | decidir | Es un **ajolote**, no un gecko: branquias, ojos grandes, sonrisa y dedos con almohadillas; estilo más caricaturesco que el resto. |
| Roedora grande | bien | Parece capibara o castor; de lejos se acerca a la úrsida. |
| Tigre | bien | Sin el pelaje, la cabeza se parece a la felina; el macho se distingue por el volumen. |
| León | bien | Sin melena (irá aparte). Es el menos simétrico (hembra 3,4 %). |
| Cocodrilo | bien | Un solo cuerpo, sin género. El cuello grueso y la cabeza adelantada necesitan formas y ropa propias. |

## En el juego

- `AvatarRace` tiene 7 híbridas. Faltan **úrsida, roedora, tigre, león y cocodrilo**; van al final del enum (viaja por la red y se guarda).
- El cocodrilo necesita que el editor no le aplique el género.
- Nombres a unificar: `canino` (el juego usa `canido`), `sauria` (`saurio`) y la felina macho (`felino_Cuerpo_Completo_macho_v1.glb`).
- Las deformaciones esperan a la herramienta nueva; no usar `formas_cuerpo_raza.py`.

## Antes de subir al repositorio

- Los `.glb` suman **647 MB** y `.gitignore` no los excluye. No conviene subirlos tal cual.
- Anotar los modelos en `LICENCIAS.md` (Tripo3D, plan de pago, CC BY-SA 4.0).

## Decisiones y estado (2026-12-08)

- La sauria (ajolote) se queda como raza sauria; ropa interior esculpida, alisada; cola de liebre para los dos; plumas de la aviar alisadas también en el cuello.
- Los 23 cuerpos están montados (`../construir_cuerpos_tripo.py`) y las 5 razas nuevas, en el juego.
