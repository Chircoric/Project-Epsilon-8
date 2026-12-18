# Diseño: piel adaptable y censura borrosa

**Propuesta del 2026-11-29.** Las cifras son de partida.

**Estado a 2026-11-30:**

- **Censura con pelaje (2026-12-10): hecha.** Las razas con pelaje («Semirrealista») cubren las zonas censuradas con pelo en vez de desenfoque: 6 cm de largo, todas las hebras y mechones macizos (`Pending::furCover`, GameModels.cpp); fuera de la zona se acorta poco a poco hasta 20 cm (hacia abajo, hasta unos 40: `coverAt`). La pieza sigue pidiendo desenfoque (`censorBlur`); solo se quita si quien la dibuja pone `MeshInstance::furCovered`, cosa que hace mientras enseña al menos la mitad de las capas. Lo que no lo ponga, desenfoca: ante la duda, se censura. Sin pezones pintados en razas con pelaje.
- **Censura borrosa (§3): hecha** (opción A). Cambio del 2026-12-01: en la categoría «Masculino» el pecho ya no se desenfoca y lleva los pezones solo pintados (`game/assets/modelos/piel/areola.png`, sin relieve: quitar el alisado se descartó porque en el cuerpo femenino se marcaría a través del traje). El alisado de `censura.py` sigue puesto; quitarlo está sin decidir. Como el desenfoque respeta la silueta, sin el alisado los relieves se verían de perfil, y la ropa pintada sobre el cuerpo los marcaría: por eso conviene dejarlo.
- **Piel (§2): solo una muestra fuera del proyecto**, pendiente de aprobación. La malla ya tiene UV sin solapes (14 517 vértices al partir las costuras), así que la muestra usa una sola textura de detalle compartida (color, relieve y rugosidad, 2048²) que multiplica el tono elegido, sin componer una textura por jugador ni tocar el sombreador. Las capas por jugador de abajo (patrones, marcas) irían después.

La tabla de §1 describe lo que había al escribir la propuesta.

## 1. Qué hay hoy

| Pieza | Estado |
|---|---|
| Color de la piel | Un color liso para todo el cuerpo: 8 tonos por raza (`SkinTone`) |
| Texturas del avatar | Ninguna. `avatar.bin` (versión 1) no guarda UV, aunque la malla de Blender sí las tiene |
| «Marcas de piel» y su color en el editor | **No cambian la figura 3D.** Solo los usa el dibujo 2D de respaldo; en 3D, el color de marcas tiñe las aletas del saurio |
| Motor | Ya dibuja mallas con textura, relieve y mapa de oclusión, rugosidad y metal, y crea texturas desde memoria (`CreateTexture`). No he visto cómo liberarlas |
| Censura | `censura.py` alisa la geometría de la base (pecho y entrepierna) en todas las formas |

## 2. Piel adaptable

### Cómo

**Capas que el juego junta en una textura al cambiar el aspecto**, en el procesador. No hace falta un sombreador nuevo y cada jugador ve a los demás igual, porque por la red solo viajan los ajustes.

| Capa, de abajo arriba | Qué elige el jugador |
|---|---|
| Tono base | cualquier color (tono y claridad), con las 8 muestras de ahora como atajos |
| Zonas de contraste (vientre, hocico, extremidades) | segundo color e intensidad |
| Patrón (rayas, manchas, antifaz, degradado, tribal) | cuál, color, intensidad y tamaño |
| Detalles (pecas, cicatrices, tatuajes propios) | cuáles y cuánto se notan |
| Acabado por raza (piel, pelaje, escamas, plumas) | lo pone la raza; brillo más o menos mate |

- **Patrones sin costuras:** se calculan a partir de un mapa de posiciones del cuerpo hecho una vez en Blender, no sobre las UV desplegadas. Así el tamaño se puede cambiar en el juego y las rayas no se cortan.
- **El detalle no lleva color:** va en gris (poros, pelo, escamas) y se multiplica. Un zorro naranja se puede teñir de blanco.
- **Nunca dibujan anatomía.**
- **Tamaño:** 1024 × 1024 por aspecto distinto son unos 5,3 MB con sus reducciones. Hay que liberar o reutilizar las texturas que dejen de usarse. El tiempo de composición está sin medir.
- **Marcas luminiscentes:** necesitan una máscara de brillo; hoy el brillo es uno por pieza. Se resuelve con una pieza aparte o tocando el sombreador, y se deja para el final.

### Tripo o código

Con las capas por código ya se ven los tonos y los patrones, sin gastar créditos. Tripo aporta después el detalle y el relieve de cada raza, según [su plan](../assets/modelos/avatar/referencias/PLAN_PROMPTS.md) (§9), con la prueba de textura sobre nuestra malla todavía pendiente.

### Fases

| Fase | Contenido | Se da por buena cuando |
|---|---|---|
| P1 | `avatar.bin` versión 2 con UV, mapa de posiciones y composición de tono y patrones | las marcas del editor se ven en la figura 3D |
| P2 | Color libre, intensidad y tamaño en el editor; guardado y red | el aspecto vuelve igual al cargar y lo ve otro jugador |
| P3 | Detalle y relieve por raza | capturas de cerca de las 8 razas |
| P4 | Pecas, cicatrices, tatuajes y brillo | capturas |

P2 añade unos 8 bytes a `AvatarLook` (y sube el protocolo). Va **después** de las barras del cuerpo, que también lo están ampliando.

## 3. Censura borrosa

**Pedido:** que la censura sea solo que las zonas sensibles se vean muy borrosas.

- **Zonas:** pecho, entrepierna y glúteos, en cualquier género. Se marcan con un peso por vértice en Blender, así que siguen a todas las formas y barras.
- **Cuándo se ve:** solo con la base sin ropa. La ropa interior las tapa y las mecánicas que la quiten (bañarse) aún no existen.
- **Dónde:** en el juego, en el editor, en las cámaras del puente y en las capturas. Sin opción para quitarla.

### Técnica

| Opción | Cómo | A favor | En contra |
|---|---|---|---|
| **A (recomendada)** | la malla escribe una máscara y un paso final cambia esos píxeles por una copia muy desenfocada | sigue la silueta y respeta lo que haya delante | toca `mesh.hlsl`, `post.hlsl` y `SdlGpuBackend.cpp` |
| B | óvalos borrosos en pantalla sobre cada zona | menos código | desenfoca también lo que pase por delante |

Desenfoque de partida: radio de un 12 % de la altura de la figura en pantalla, para que no se distinga ninguna forma.

### La geometría

Con el desenfoque, el alisado de `censura.py` sobra: **propongo quitarlo** y dejar el cuerpo natural bajo el desenfoque. El modelo sigue sin genitales, ni en la malla ni en las texturas.

Hasta que el desenfoque funcione, el alisado se queda puesto.

## 4. Orden

1. Terminar las barras del cuerpo (en marcha en otra sesión, que toca el avatar, el editor y `censura.py`).
2. Censura borrosa, y quitar el alisado.
3. Piel, P1 a P4.
