# Estado del proyecto

Resumen de lo hecho hasta el **12 de diciembre de 2026**. Lo que falta está en [PENDIENTES.md](PENDIENTES.md). Las cifras de juego son provisionales: el balance es empírico y se ajusta probando.

## Qué es

**Epsilon Infinite** es un motor propio (C++20, SDL3 + SDL_GPU sobre Direct3D 12, Dear ImGui como lienzo) y el juego **Nebulosa**: una nave enorme atrapada en una nebulosa densa, con alienígenas hostiles y neutrales y estructuras abandonadas. Es la continuación de Epsilon 0 (Allegro 5).

## Para retomarlo en otra computadora

1. Instalar Visual Studio 18 con C++, CMake con Ninja, Git (con Git LFS), vcpkg y Blender 5.2.
2. Clonar la rama de trabajo (LFS baja los modelos grandes):

   ```powershell
   git clone -b trabajo-pc2 https://github.com/Chircoric/Project-Epsilon-8.git EpsilonEngine
   ```

3. Si algún `.glb` pesa solo unos bytes, ejecutar `git lfs pull`.
4. Compilar y probar como dice [CLAUDE.md](../CLAUDE.md). vcpkg instala SDL3, Dear ImGui, cgltf y ENet.
5. Memoria de Claude: copiar el contenido de [memoria-claude](memoria-claude/) a `~\.claude\projects\<proyecto>\memory` (la carpeta aparece al abrir el proyecto con Claude Code una vez).
6. No están en GitHub: las partidas y ajustes (`%APPDATA%\Epsilon\Nebulosa`), las copias `*.blend1` y lo compilado. Las partidas van en `memoria_y_partidas.zip`, hecho en el equipo original.

## Ramas

| Rama | Qué tiene |
|---|---|
| `trabajo-pc2` | Lo más reciente, con el código de Epsilon 0 en `epsilon0/`. **Todavía no está unida a `main`.** |
| `main` | Hasta el puente oscuro (9 de diciembre). |
| `ccr-9bef205f-t5gqfm` | Tres commits del 20 de noviembre sobre la IA enemiga (puntería, esquiva, formaciones, interferencia) que **no están en `main`**. |

## Lo hecho

### Motor
- Renderizador en SDL_GPU: planetas con superficie calculada y horneado, atmósferas, anillos, agujeros negros, nebulosa, TAA, oclusión ambiental (GTAO) y reflejo del entorno (IBL).
- Seis calidades gráficas: Mínima, Baja, Media, Alta, Ultra y Cinemática.
- glTF, animación por huesos con mezcla e IK, piel por huesos.
- Astrofísica y galaxia con unidades reales; vientos estelares y heliosfera (solo cálculo); tabla de pigmentos y vetas (solo cálculo).

### Juego
- Vuelo, motores (impulso, híbrida e hiper), mapa, radar, escáner, choques, calor y escudos.
- Casco por zonas, daño, cráteres y destrucción de naves; módulos y estaciones.
- Drones mineros, cinturones de asteroides, combate, defensa y anomalías.
- Clases y variantes de nave, con la corveta como primer casco generado; flota NPC.
- Comer y dormir a bordo (ficha de cuatro estadísticas, avatar y sub capitanes, cesión del mando).
- A pie por el interior: puente, elevadores, anillo y apartamento.
- Tutorial, menús, partidas guardadas y consola de órdenes.
- **Multijugador** (fases 0 a 8): servidor y cliente, LAN con ENet, servidor sin ventana y menú de partida en red. Solo probado en una máquina.

### Avatar del tripulante
- Cuerpo base de MakeHuman (CC0) con censura, ropa interior y barras de complexión y género aparente.
- Piel fotográfica teñida, ojos, pestañas, cejas, parpadeo, diez peinados y herramienta de mechones.
- 12 razas híbridas; 23 cuerpos generados con Tripo3D montados en el juego.
- Pelaje: UV única, mapas, shader con humedad y niveles de detalle, tarjetas, estilos (mechones, textura, picos) y editor. Fases 0 a 2 de la herramienta.
- Esqueleto y pesos transferidos al humano y al felino; rótula en las rodillas.
- Ropa: lote 1 de 9 prendas en Blender (todavía fuera del juego).
- Armaduras: prueba de ajuste y primeros trajes rigados de Tripo (todavía fuera del juego).
- Ojos realistas: fase 1, prototipo en Blender.

### Modelos y arte
- Nave inicial (1,5 km), corveta, estación origami, estación principal de nivel 2 (modelo sin lógica), drones, torretas y naves alienígenas.
- Interior: pasillo de referencia, cruce en T, puente de 54,2 m, puente oscuro de 76 m con oficina del capitán, elevadores, cafetería, apartamento A con río y koi, y zona recreativa (modelo sin juego).
- Fuentes propias (Epsilon Basics, Holo y Xeno), sonidos sintetizados y tres temas de música.

### Diseño escrito
Fichas de las naves humanas ([naves](naves/)), [combate](diseno-combate.md), [multijugador](multijugador.md), [heliosfera y color](diseno-heliosfera-color.md), [pelaje](diseno-herramienta-pelaje.md), [piel y censura](diseno-piel-y-censura.md), [ojos](diseno-ojos.md), [mantenimiento del avatar](diseno-mantenimiento-avatar.md), [estación de nivel 2](plan-estacion-nivel-2.md) y [distribución](distribucion.md).

## Historia en el repositorio

| Fecha (2026) | Hito |
|---|---|
| 7 nov | Epsilon-0 y los primeros motores 2D y 3D |
| 8 nov | Epsilon-Z: motor y juego Nebulosa, unidos al historial |
| 13 nov | Multijugador, fases 0 a 8 |
| 16 nov | Licencias AGPL y CC BY-SA; el juego pasa a llamarse Epsilon Infinite; fuentes propias |
| 18 nov | Réplica selectiva de red |
| 2 dic | Elevadores, apartamento A, ojos y rasgos por raza, altura del suelo |
| 8 dic | Piel por huesos, animación con mezcla e IK |
| 9 dic | Puente oscuro |
| 11-12 dic | Pelaje, razas, ropa, traslado a otra computadora (`trabajo-pc2`) |

## Licencias

Código AGPL-3.0-only; modelos, texturas, sonidos y documentos CC BY-SA 4.0; fuentes OFL 1.1; de terceros solo CC0. Detalle en [LICENCIAS.md](../LICENCIAS.md).
