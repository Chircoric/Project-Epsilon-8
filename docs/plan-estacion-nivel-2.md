# Plan: estación principal (nivel 2) y fin de las centrales

Estado: **solo planificado**. Se hará con Opus, porque incluye el modelo 3D y los interiores.

## Decisiones del usuario (2026-11-19)

- Las **centrales** (`StationKind::Power`) se quitan del juego, no solo se ocultan.
- La **estación principal (nivel 2)** la **fabrica la origami**. A diferencia de la origami, **la nave no puede llevarla**. Es **modular** y tiene más capacidades y herramientas.
- Los **generadores de antimateria** pasan a ser un **módulo** de esa estación.
- La energía sale de un **colector** (módulo) junto a una estrella o un agujero negro.
- (2026-11-29) Tendrá un módulo **Hábitat** para las necesidades básicas: zonas residenciales, gimnasios y comedores ([diseño](diseno-mantenimiento-avatar.md) §6).

## Propuesta inicial (cifras para probar, ajustables en `Balance.h`)

- Sitio: órbita de una estrella o agujero negro. Se queda donde se construye.
- 8 huecos de módulo.
- Módulos: colector, generador de antimateria, depósito, cuchara, acelerador de partículas (el de los misiles nucleares) y Hábitat.
- Herramientas extra: almacén grande, recarga de la nave y taller con más recetas.

## Trabajo

1. **Datos y reglas** (`Stations.h/.cpp`, `Balance.h`, `Economy.h`): nuevo `StationKind`, módulos nuevos, coste de fabricación en la origami, producción de antimateria por módulo. Los números de `StationKind` van al guardado: no reutilizar el 1.
2. **Quitar la central**: `StationKind::Power`, comando `central` (`Console.cpp`), opción de la rueda (`GameHud.cpp`), `DeployPower` (`Session.cpp`), maqueta (`GameModels.cpp`).
3. **Partidas guardadas** (`SaveGame.cpp`): subir la versión; las centrales viejas se pierden al cargar, como la mina.
4. **Tutorial** (`Tutorial.cpp`): pasos de «Central» y «Recoger» pasan a la origami y la estación.
5. **Modelo 3D en Blender** (con el MCP de Blender): estación modular con huecos visibles, licencia CC BY-SA 4.0 y su `LICENCIA*.txt`.
6. **Interior** de la estación (`OnFoot.cpp`, `MakeDeck`): cubierta propia, estilo humano como el puente.
7. **Interfaz**: panel de módulos, almacén y recarga.
8. **Pruebas**: actualizar `game_tests.cpp` y `docs/pruebas.md`; captura de la estación.

## Riesgos

- Mucho código toca la central (133 apariciones en `game/`).
- El tutorial depende de ella para el primer salto con antimateria.
- Falta definir el coste exacto de fabricarla y dónde se puede construir.
