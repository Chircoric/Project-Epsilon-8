# Rig del avatar: piel por huesos, animaciones e IK

Es la «primera tarea de código» de [plan_avatar_comer.md](plan_avatar_comer.md): el motor ya sabe mover una malla con
un esqueleto, mezclar clips y resolver la IK de una mano o una pierna. Todo vive en `engine/` (sin GPU en la parte de
datos) y se prueba con el maniquí de `game/` (`RigTest`).

| Qué | Dónde |
|---|---|
| Esqueleto, pesos, clips, mezcla, IK, tabla de nombres y archivo `rig.bin` | `engine/include/epsilon/Skeleton.h`, `engine/src/Skeleton.cpp` |
| Índices y pesos en el vértice, `BoneMatrix`, `kMaxSkinBones` | `Mesh.h` |
| Paleta de huesos por instancia | `RenderTypes.h` (`MeshInstance::boneFirst/boneCount`, `FramePacket::bones`) |
| Piel en la GPU | `SdlGpuBackend.cpp` (atributos 4 y 5, bloques de paleta) y `shaders/mesh.hlsl` (`VSMesh`) |
| Tabla editable de nombres de huesos | `game/assets/rig/mapa_huesos.txt` |
| Maniquí de prueba y orden `rig` | `game/include/game/RigTest.h`, `game/src/RigTest.cpp`, `main.cpp` |
| Pruebas | `tests/engine_tests.cpp` (`TestSkeleton`, `TestAnimation`, `TestIK`, `TestBoneMap`, `TestRigFile`) y `tests/game_tests.cpp` (`TestRigManiqui`) |

## Piel en la GPU

- `MeshVertex` lleva dos `u32` más (`boneIndices`, `boneWeights`): 4 huesos por vértice, un byte por índice y un byte
  por peso (suman 255). Con `boneWeights == 0` el vértice no lleva piel y no se mueve. La malla pasa de 40 a 48 bytes
  por vértice. Todos los pipelines de mallas (escena, sombra y máscara de la censura) declaran los dos atributos
  (`UBYTE4` y `UBYTE4_NORM`) y comparten `VSMesh`, así que la sombra y la censura siguen al cuerpo animado.
- La paleta es una `BoneMatrix` por hueso: tres filas de cuatro floats (hueso en el mundo × inversa de su pose de reposo;
  la fila de abajo, 0 0 0 1, no se manda). La instancia (`MeshInstance`) apunta a su tramo de `FramePacket::bones` con
  `boneFirst` y `boneCount` (hasta `kMaxSkinBones` = 128, que es también el tope de huesos del esqueleto).
- `BuildGpuData` copia la paleta detrás de las instancias, en bloques de 192 bytes (cuatro huesos), igual que los
  cráteres. No hizo falta cambiar el tamaño de la instancia: el alfa de `lightColor` (`base + 92`) dice dónde empieza la
  paleta y el de `light2Color` (`base + 124`) lleva **menos el número de huesos** (los cráteres lo llevan en positivo).
  **Consecuencia: una instancia con piel no lleva cráteres.**
- En `VSMesh` la piel se aplica al principio (después del parpadeo y del pelaje por capas, antes de los cráteres): el
  punto y la normal son la media ponderada de las matrices de sus huesos. El resto del sombreador (daño, iluminación) ve
  la posición ya animada.

### Convivencia con las formas del avatar

La piel no sustituye a nada de `AvatarMesh.cpp`: `BlendAvatarPart` sigue mezclando las formas del cuerpo, la cara y
las barras sobre la malla en reposo, y **después** se llama a `ApplySkin(mesh, skinPart)`, que solo escribe índices y
pesos (`SkinPart` = un `VertexSkin` por vértice **de la pieza, en el mismo orden que en `avatar.bin`**). Como la paleta
de la pose de reposo es la identidad, un cuerpo sin animar sale exactamente igual que antes. El parpadeo (`v2`), la
censura (`u2`) y el pelaje por capas no se tocan.

Pendiente, y es lo único que las formas del cuerpo le piden al rig: cuando una barra cambia las proporciones (brazos más
largos, cadera más ancha), los huesos deberían moverse con ella. Hoy, el esqueleto está en su reposo y la malla mezclada
se deforma sola, de modo que animar un cuerpo muy distinto del neutro deforma algo de más en las articulaciones. La
solución prevista es que el exportador de Blender escriba, para cada forma, el desplazamiento de las articulaciones, y
que el juego lo mezcle con los mismos pesos que las formas (`AvatarShapeWeights`) para obtener el reposo de ese cuerpo.
Las pistas de animación guardan posiciones locales absolutas; cuando llegue eso habrá que expresarlas como diferencia
respecto al reposo (o escalarlas con la altura). Hoy `kMaxSkinBones` y los clips del maniquí no lo necesitan.

## Esqueleto común

Un solo esqueleto para todos los cuerpos: unos 60 huesos de cuerpo, 30 de mano y los de la cara; solo los de deformación
se exportan. `Skeleton` guarda los huesos con el padre siempre antes que el hijo y su reposo **local** (posición,
cuaternión, escala); `Finalize()` calcula el reposo en el mundo y su inversa (la pose de enlace) y rechaza padres mal
ordenados, nombres repetidos y más de 128 huesos.

Nombres comunes (constantes `kCommon*` en `Skeleton.h`), estilo UE con sufijo `_l`/`_r`: `pelvis`, `spine_01..03`,
`neck_01`, `head`, `clavicle_`, `upperarm_`, `lowerarm_`, `hand_`, `thigh_`, `calf_`, `foot_`, `ball_`. Los dedos y la
cara seguirán la misma regla cuando el rig de Blender los exporte. `FindBodyIK` busca por ellos las cuatro cadenas.

### Tabla de nombres (sin depender de ningún preset)

El cargador **no sabe** de Mixamo, UE5, Unity, VRM ni ActorCore: traduce con una `BoneMap` leída de un texto que se
edita sin compilar (`game/assets/rig/mapa_huesos.txt`):

```
[Mixamo]
prefijo = mixamorig:
Hips = pelvis
LeftForeArm = lowerarm_l
```

Una sección por preset; las claves no distinguen mayúsculas; `prefijo` se quita antes de buscar; lo que no está en la
tabla conserva su nombre. `BoneMap::Rename(skeleton)` pone los nombres comunes a un esqueleto cargado (y lo
`Finalize`; -1 si dos huesos acaban con el mismo nombre). Están las cinco secciones con los 22 huesos del cuerpo; **los
nombres de ActorCore y UE5 están por documentación y sin comprobar** contra una exportación real de Tripo3D. Cuando llegue
el primer humano rigado, se comprueba (`Skeleton` leído del `.glb` + `BoneMap::Has` para cada hueso) y se ajusta la tabla.
Los pesos que Tripo calcule por hueso se transferirán después al esqueleto común (herramienta aparte); el cargador de
glTF de los trajes aún no existe y entrará con ese trabajo.

## Archivo `rig.bin`

**Dónde va:** `rig.bin` se deja junto a `avatar.bin` (`game/assets/modelos/`, que CMake copia al lado del ejecutable). `LoadAvatarRig` lo lee solo si existe: guarda el esqueleto, los pesos y los clips en `AvatarRig::motion` (`hasMotion`) y pone en cada `AvatarRigPart::skin` los pesos de la pieza del mismo nombre (`AttachAvatarMotion`). `BlendAvatarPart` escribe después índices y pesos en los vértices ya mezclados, y `ShowBothSides` los conserva. Sin `rig.bin` no pasa nada; si está roto o una pieza no tiene tantos vértices como pesos, el cuerpo sigue sin piel y el motivo va al registro de carga (`GameModels.cpp`).

Aparte de `avatar.bin`: ese lo escribe `assets/modelos/avatar/exportar_avatar.py` (otra sesión) y no se ha tocado. La
piel de una pieza es un `VertexSkin` por vértice **en el orden de la pieza en `avatar.bin`**, así que el exportador de
Blender puede escribir `rig.bin` en la misma pasada sin cambiar el otro formato. Little-endian, versión 1:

```
"EPRG"  u32 version = 1
u16 nHuesos, y por hueso:  str nombre | i16 padre | f32 pos[3] | f32 rot[4] (x y z w) | f32 escala[3]
u16 nPiezas, y por pieza:  str nombre | u32 nVertices | por vértice: u8 hueso[4] | u8 peso[4]   (pesos suman 255, o todos 0)
u16 nClips,  y por clip:   str nombre | f32 duracion | u8 bucle | u16 nPistas, y por pista:
                             u16 hueso | u32 n + n×(f32 t, f32 x y z)  posiciones
                                       | u32 n + n×(f32 t, f32 x y z w) rotaciones
                                       | u32 n + n×(f32 t, f32 x y z)  escalas
str = u8 longitud + bytes
```

`ParseRigFile` valida todo (magia, versión, cortes del archivo, que los pesos sumen 255, índices de hueso e índices de pista
dentro de rango) y llama a `Finalize`. `WriteRigFile` existe para las pruebas y para generar archivos desde herramientas en
C++. Una pista vacía deja ese canal del hueso como estaba en su base.

## Animación

- `AnimationClip`: pistas por hueso con claves de posición, rotación y escala (interpolación lineal; nlerp en las
  rotaciones). Con `loop` el tiempo da la vuelta; si no, se queda en el último fotograma. `Sample` sobreescribe en la pose
  solo los huesos con pista.
- `Animator`: capas con peso. `Play(clip, 0.2)` hace el fundido (el clip nuevo sube a 1 y el anterior baja a 0 en 0,2 s y
  se retira); `AddLayer` / `SetLayerWeight` dan la mezcla de dos o más clips a mano (andar + saludar, andar + correr).
  `Evaluate` normaliza los pesos y mezcla capa a capa; sin capas devuelve el reposo.
- Limitación conocida: no hay máscaras por hueso. Un gesto que solo toca un brazo, mezclado con caminar, se promedia con el
  reposo en todos los demás huesos de su capa. Las máscaras (y una capa aditiva) son lo siguiente si hacen falta para comer
  caminando.
- Salida: `SkinPalette(skeleton, pose, palette)` → `FramePacket::bones`. `SkinPoint` hace en la CPU lo mismo que el
  sombreador (para pruebas).

## IK de mano y pierna

`SolveTwoBoneIK(skeleton, pose, chain, target, pole, weight)`: cadena de tres huesos (hombro–codo–muñeca o
cadera–rodilla–tobillo), analítica. Pone las rotaciones locales de `root` y `mid` para que `tip` llegue al objetivo (en el
espacio de la malla), con el codo o la rodilla hacia el polo; fuera de alcance estira la cadena hacia el objetivo y
devuelve `false`. `weight` mezcla con la pose de partida. No toca posiciones ni la rotación de la mano o el pie (eso, el
agarre con orientación y el rig de control completo, viene después). La IK va **después** de la animación, sobre la pose
evaluada. Para los puntos de agarre del plan (`agarre_mano`) bastará con pasar su posición como objetivo.

## Ver el maniquí

El maniquí (`RigTest`) tiene 21 huesos con los nombres comunes, un cuerpo de tubos (≈ 2 000 vértices) pesado contra ellos
y tres clips hechos en código: `reposo` (respiración), `saludo` (brazo derecho en alto, antebrazo oscilando) y `caminar`.
Se dibuja delante de la cámara en cualquier modo (con la cámara a 3,2 m por defecto), así que sirve en pruebas sin manos.

Orden `rig` (consola o `--cmd`):

| Orden | Efecto |
|---|---|
| `rig reposo` · `rig saludo` · `rig caminar` | Enciende el maniquí con ese clip (cambiar de uno a otro hace el fundido de 0,2 s) |
| `rig ciclo` | Reposo → saludo → caminar, 2 s cada uno, con fundido |
| `rig mezcla <0-1>` | Mezcla fija: caminar (1 − x) + saludo (x) |
| `rig ik` / `rig noik` | La mano izquierda y la pierna derecha van a un objetivo que se mueve |
| `rig giro <rad>` · `rig distancia <m>` | Orientación y distancia a la cámara |
| `rig parar [s]` · `rig seguir` | Congela la animación (en el instante `s`) o la reanuda |
| `rig off` | Lo apaga |

Capturas sin manos (desde `out\build\x64-sdl-release`, con `--no-vsync` si se mide):

```
epsilon_game.exe --frames 120 --mode 2 --no-tutorial --save prueba.sav --screenshot rig_caminar.png --cmd "rig caminar" --cmd "rig parar 0.25"
epsilon_game.exe --frames 120 --mode 2 --no-tutorial --save prueba.sav --screenshot rig_mezcla.png --cmd "rig mezcla 0.5" --cmd "rig parar 0.25"
epsilon_game.exe --frames 120 --mode 2 --no-tutorial --save prueba.sav --screenshot rig_ik.png --cmd "rig reposo" --cmd "rig ik" --cmd "rig parar 1"
```

Las capturas de referencia están en `docs/rig_caminar.png`, `docs/rig_mezcla.png` y `docs/rig_ik.png`.

## Pruebas

`epsilon_tests` (motor): paleta identidad en reposo, esqueletos mal formados, 4 influencias normalizadas a 255, `ApplySkin`,
un punto del antebrazo que sigue al codo, muestreo y bucle de clips, mezcla de dos y tres, fundido con retirada, IK
(alcanza, polo a cada lado, fuera de alcance, peso), tabla de nombres con prefijos y secciones, ida y vuelta de `rig.bin` y
rechazo de archivos cortados o con pesos y huesos inválidos. `epsilon_game_tests`: el maniquí (pesos del tamaño de la malla,
reposo sin movimiento, bucle de `caminar`, IK) y que la tabla `mapa_huesos.txt` carga con sus cinco presets.

## Lo que falta

1. Que el exportador de Blender escriba `rig.bin` (esqueleto común, pesos por pieza, clips horneados desde el rig de control).
2. (Hecho: la carga de `rig.bin` y la piel en `BlendAvatarPart`.) Animar a los tripulantes (`GameModels.cpp`) con un `Animator` por persona y la paleta en `FramePacket::bones`.
3. Reposo adaptado a las formas del cuerpo (arriba).
4. Máscaras por hueso, rig de control completo (dedos, cara) y agarre con orientación.
5. Cargador de glTF con piel (`JOINTS_0`/`WEIGHTS_0`) para los trajes de Tripo3D, con la `BoneMap` y la transferencia de
   pesos al esqueleto común.
6. Piel y pelaje por capas: las capas de pelaje comparten la malla del cuerpo; cuando el cuerpo lleve piel, hay que darles
   los mismos pesos (`ApplySkin` sobre cada copia hinchada).

## Huesos accionados (rótula)

`Bone::drivenBy` / `drivenFactor`: un hueso que no se anima, sino que gira una fracción de lo que gira otro respecto a su
reposo (en el marco del padre común). `Skeleton::Finalize` los asigna por nombre (`kDrivenBones` en `Skeleton.cpp`):
`patella_l` y `patella_r` giran la mitad que `calf_l` y `calf_r`. `PoseToWorld` lo aplica, así que lo ven la paleta de piel,
las pruebas y cualquier sitio que use la pose. Los pesos de la rodilla (`assets/modelos/avatar/pulir_pesos.py`, `ROTULA`)
dan el máximo a la rótula en mitad de la rampa de la rodilla: el doblez se reparte en tres pasos y la rótula no se rasga.
Para verlo en Blender: `referencias/rig_tripo/pruebas_pesos/rotula_pose.py`.
