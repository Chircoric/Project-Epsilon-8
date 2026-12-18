# Tareas pendientes

Lista al **12 de diciembre de 2026**, reunida de las notas de trabajo y de los documentos de diseño. El estado de lo hecho está en [ESTADO.md](ESTADO.md). Las cifras que aparezcan son para probar.

## Primero

- [x] Compilar desde cero en la otra computadora y pasar las pruebas (16 de diciembre: motor y juego, 0 fallos).
- [x] Unir `trabajo-pc2` a `main` (16 de diciembre).
- [x] IA enemiga (16 de diciembre): se unió `ia-enemiga-ultimo-ataque`, que sustituye a `ccr-9bef205f-t5gqfm` (no se une). Plan en `ia-enemiga.md`.
- [x] La adaptación enemiga sale de las señales de la nave del jugador, no de los combates (16 de diciembre).
- [ ] Cerrar lo que queda «por definir» en `ia-enemiga.md`.
- [ ] Sacar del repositorio público `Evidencia de originalidad de documentos.pdf` (es un documento personal; para borrarlo del todo hay que reescribir el historial).

## Estado de la compilación

El 12 de diciembre, en `trabajo-pc2` y sin reconstruir desde cero: compila, las pruebas del motor pasan (378.078, 0 fallos) y las del juego pasan en la repetición (384.970, 0 fallos).

- [ ] Prueba intermitente: `tests/game_tests.cpp:7263` falló una vez de dos. Envía 40.000 bytes por el canal no fiable, que puede perderlos.

## Esperan tu veredicto

- [ ] Pelaje de textura y estilos (mechones, textura, picos).
- [ ] Editor de tarjetas y mechones detallados.
- [ ] Ojos realistas: elegir la fase siguiente tras el prototipo.
- [ ] Piel fotográfica del avatar (ya integrada).

## Avatar

- [ ] Cuerpo humano: el juego usa aún el de MakeHuman; los humanos detallados de Tripo (`assets/modelos/avatar/referencias/humanos/`) eran la referencia y solo se usaron para los pesos del esqueleto.
- [ ] Rayas y manchas prehechas del pelaje (tigre, atigrado, leopardo, lince), aprobando cambio por cambio.
- [ ] Después: cortes de pelo y melenas (el león no tiene melena). Placeholders Rapado, Cresta, Rastas y Moño; color libre.
- [ ] Ropa: integrar el lote 1 (exportador, `AvatarOutfit`, tinte, pesos), lanzarlo por raza, y hacer prendas clásicas, calzado y guantes.
- [ ] Armaduras: hombrera, muslo, bota, visor, colores y esqueleto; generar los trajes en la pose del avatar; traje de mujer.
- [ ] Razas: formas de complexión, pelo, sombreros y cascos en las cabezas; mapas de pelaje solo en el felino macho. La herramienta de deformaciones la prepara el autor: no aplicar `formas_cuerpo_raza.py`.
- [ ] Esqueleto: pesos de las razas, huesos de cola, orejas, hocico, cara y dedos; reposo adaptado a las formas; cargador de glTF con piel.
- [ ] Ojos: shader en el juego, vida (sacadas, mirada, pupila) y razas.
- [ ] Pelaje, fases 3 a 10: patrones, pincel en Blender y para el jugador, mechones, anisotropía, más razas, plumaje y bioluminiscencia.
- [ ] Piel y censura: fases P1 a P4 ([diseño](diseno-piel-y-censura.md)).
- [ ] Animaciones de comer ([plan](plan_avatar_comer.md)).
- [ ] Fallo conocido: la zona «manos» de `exportar_avatar.py` coge parte de los pies (visto el 29 de noviembre, sin comprobar desde entonces).

## Interiores

- [ ] Puente oscuro al juego: hornear el desgaste, `BridgeDeck.cpp` y `ventanal_mando.py` a ±38 m, mapa holográfico generado, animación de puertas.
- [ ] Horneado de interiores: paredes y puertas, suelos y muebles ([piloto](../assets/modelos/pilotos/halo_pasillo/LEEME.md)).
- [ ] Zona recreativa al juego: hornear materiales, agua animada, plantas instanciadas, choques por variante.
- [ ] Zonas del plan de la cabina: armería de emergencia, cápsulas de escape, soporte vital y más módulos de pasillo.
- [ ] Zona residencial: un apartamento por jugador junto a los elevadores; puertas lejanas cerradas.
- [ ] Paseo exterior con botas magnéticas ([detalle](interior_ventanal.md)).

## Juego

- [ ] Quitar las centrales y hacer la estación de nivel 2 con sus módulos ([plan](plan-estacion-nivel-2.md)).
- [ ] Escape en cápsulas al 10 % de casco, con consecuencias según la dificultad.
- [ ] Economía: elementos raros, planos alienígenas, almacén con unidades y diagrama del SI.
- [ ] Combate, fases A a F ([diseño](diseno-combate.md)): revisar qué está hecho; faltan por decidir el planeta coraza, los misiles, los huecos de las clases intermedias y las naves sigilosas.
- [ ] Mantenimiento del avatar, F3 a F7: alucinaciones y muerte, circuito de vuelo, gimnasio, armaduras, escape.
- [ ] Heliosfera (H2, H3) y color de planetas (C2, C3). Decidir antes el caso del níquel.
- [ ] Nave inicial: `hp_torreta_7` y base ligera, camarotes al anillo, persianas del ventanal.
- [ ] Naves humanas: cascos de las clases que faltan (hecha la corveta).
- [ ] Por decidir: mejoras de la nave, coste de los módulos, trato con los alienígenas y objetivo del juego.

## Multijugador

- [ ] Probarlo entre dos equipos de la LAN.
- [ ] Guardar en el cliente; aviso y reconexión si cae el servidor; echar jugadores y contraseña.
- [ ] Segundo mando físico; dos naves viajando juntas entre sistemas.
- [ ] Interpolación y predicción para jugar por Internet.

## Gráficos

- [ ] Familias de shaders que faltan: superficies PBR, sombras, planetas, nebulosa volumétrica, reflejos SSR, postproceso y cinemática.

## Antes de publicar ([lista completa](distribucion.md))

- [ ] Probar el paquete en un Windows limpio y en uno sin Direct3D 12.
- [ ] Firmar el `.exe`.
- [ ] Unificar los créditos del juego con el nombre de la licencia y añadir el enlace al código.
- [ ] Comprobar la marca «Epsilon».
- [ ] Decidir sobre mando e inglés.

## Para ordenar el repositorio

- [ ] `game/assets/modelos/avatar.bin` pasa de 50 MB; `avatar.blend` crece en cada commit. Valorar pasarlos a LFS.
- [ ] Vigilar la cuota de Git LFS de GitHub (los modelos de referencia ocupan cerca de 900 MB).
