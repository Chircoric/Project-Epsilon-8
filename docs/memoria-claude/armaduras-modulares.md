---
name: armaduras-modulares
description: "Armaduras y cascos modulares: idea del usuario, flujo Tripo (lámina → malla → dividir) y primera prueba de ajuste humano/felino (2026-12-08)"
metadata:
  node_type: memory
  type: project
  originSessionId: 74ea150f-44f9-4ab7-8b15-581f69c897e2
  modified: 2026-12-08T23:30:13.248Z
---

Idea del usuario (2026-12-08): cascos casi universales que se deforman según la cabeza, cascos adaptados a una especie con bonus, y armaduras que sirven a casi todos los cuerpos. Las cifras del bonus son solo propuesta de Claude, sin aprobar.

Funcionó: una sola lámina con varias piezas en Tripo y «Dividir» las separa limpias (sale sin texturas; el color se da por partes). Guía en `assets/modelos/avatar/referencias/GUIA_TRIPO_ARMADURAS.md`; conjunto explorador y prueba de ajuste (pecho y casco sobre humano y felino) en `referencias/armaduras/` (`prueba/probar.py`, `deformar.py`). Aún no está en el juego. Pendiente: hombrera, muslo, bota, agujeros del antebrazo, visor, colores, barras del cuerpo, esqueleto.

Ver [[modelos-tripo3d]] y [[avatares-jugador]].

**Método modular (2026-12-08):** el usuario decidió que las piezas sueltas casi no se pueden generar en Tripo; se generan trajes enteros (soldado humano hombre, mujer y con hocico: `Descargas`, 5 M de triángulos cada uno, 3 vistas en un archivo) y se cortan con planos fijos en las articulaciones. Prueba en `referencias/armaduras/prueba_soldado/poc.py`: cortes limpios, 14 k triángulos con relieve horneado, bien. Falla: el soldado tiene los brazos rectos y el avatar los lleva ~45° hacia delante, así que el antebrazo queda suelto; **hay que generar los trajes en la pose del avatar**. Falta casco, manos, muslo, espejo para el lado izquierdo.

**Rig de Tripo (2026-12-08):** preset UE5 Mannequin; humanos hombre y mujer rigados en `referencias/rig_tripo/` (65-66 huesos, ~19 k caras, pesos sanos: sin vértices libres, ≤4 influencias). Los huesos de giro (twist) salen como nodos vacíos sin pesos y solo el antebrazo izquierdo tiene hueso: no sirven. Sin huesos de cara. Falta transferir pesos al cuerpo del avatar y a los trajes.

**Trajes rigados y texturizados (2026-12-08):** soldado hombre y hocico en `referencias/rig_tripo/trajes/` (≈20 k caras, UE5 Mannequin, albedo 4096 + normal, sin mapa metálico/rugosidad; una sola malla, casco y accesorios fusionados). Se deforman bien; la espalda sale más gris que el frente. Falta la mujer.

**Pesos al cuerpo del avatar (2026-12-08):** `assets/modelos/avatar/transferir_pesos.py` pasa los pesos de los humanos de Tripo (media hombre y mujer) al cuerpo y la ropa interior; no toca avatar.blend, guarda `referencias/rig_tripo/avatar_pesos.blend` (esqueleto en la pose del avatar, 53 huesos con peso). Probado en 4 poses sin roturas tras limpiar las axilas. Pendiente: razas (cuerpo_felino…), `rig.bin` (orden de piezas de `exportar_avatar.py`), huesos de giro y cara, dedos meñique/anular.

**Rig del felino (2026-12-09):** `transferir_pesos_razas.py` pasa los pesos del cuerpo humano a cuerpo_<raza> (alinea el brazo de la raza al humano antes de buscar el vecino; sin eso la hembra sacaba púas en las manos). Funciona con cualquier raza (argumentos); hecho felino y felino_h → `razas_pesos.blend`. `exportar_rig.py` se lanza sobre razas_pesos.blend y escribe también piezas de raza (rig.bin 25 piezas). Límite: cola/orejas/hocico sin huesos propios; esqueleto humano igual para todas.
