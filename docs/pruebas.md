# Pruebas de Epsilon Infinite

Todo lo que existe para probar el juego sin jugarlo a mano: compilar, las pruebas automáticas, las opciones del ejecutable y los comandos de la consola. Las órdenes de ejemplo se ejecutan desde `EpsilonEngine`, salvo que se diga otra cosa.

## 1. Compilar

| Preset | Qué compila | Para qué |
|---|---|---|
| `x64-debug` | Motor y lógica del juego, sin ventana | Pruebas con comprobaciones de depuración |
| `x64-release` | Lo mismo, optimizado | Pruebas rápidas |
| `x64-asan` | Lo mismo, con AddressSanitizer | Errores de memoria |
| `x64-sdl-debug` | Todo, con ventana y GPU | El juego en depuración |
| `x64-sdl-release` | Todo, optimizado | El juego de verdad y las capturas |

```bash
cmake --preset x64-sdl-release
```

```bash
cmake --build --preset x64-sdl-release
```

- Hay que compilar desde una consola de Visual Studio, o tras llamar a `vcvars64.bat`.
- **Tras tocar una cabecera `.h`**, añade `--clean-first`: Ninja a veces deja un `.obj` sin recompilar, y el fallo parece de lógica.
- **Si el juego está abierto**, el `.exe` está bloqueado y el enlazado falla. Ciérralo o renombra el `.exe` antes de compilar.

## 2. Pruebas automáticas

| Ejecutable | Qué prueba |
|---|---|
| `epsilon_tests.exe` | El motor: astrofísica, generación, órbitas, colisiones, cámara, comandos… |
| `epsilon_game_tests.exe` | El juego: motores, antimateria, estaciones, combate, escudos, calor, partidas guardadas (y el rechazo de las de otra versión), configuración, rutas, tutorial (cada paso señala algo que existe y el tutorial entero avanza cumpliendo sus condiciones, con su guía y sus motivos), escáner y eco frío (la primera estructura se encuentra desde la órbita de la estrella en seis semillas)… |

Están en `out\build\<preset>\`. Terminan con una línea como `12108 comprobaciones, 0 fallos`, y devuelven 0 si todo pasa y 1 si algo falla. Cada fallo se imprime como `FALLO archivo:línea: condición`. Antes de cada grupo escriben su nombre entre corchetes, como `[ Motores ]`, así que se ve dónde se colgó si algo se cuelga.

Necesitan las DLL de vcpkg en el `PATH`:

```bash
set PATH=%PATH%;%CD%\out\vcpkg_installed\x64-windows\bin
```

```bash
out\build\x64-sdl-release\epsilon_game_tests.exe
```

También se lanzan los dos con CTest:

```bash
ctest --preset x64-release
```

No hay forma de lanzar un solo grupo: siempre se ejecutan todos. El juego tarda unos 2 minutos y el motor algo menos.

**Partida dorada.** El primer grupo juega una partida corta a paso fijo (viajar, minar, maniobrar, desplegar una central, atracar y combatir) y compara su guardado final con `tests/data/partida_dorada.txt` (es un guardado, pero con extensión `.txt` porque los `.sav` no se suben), número a número con una tolerancia relativa de 10⁻⁶. Sirve para reorganizar el código sin cambiar el comportamiento (ver `docs/multijugador.md`). Si falla, imprime las primeras líneas distintas y deja la partida de ahora en `tests/data/partida_dorada.ahora.txt` (que no se sube). Si el cambio es querido, se regenera (solo ejecuta ese grupo, unos 15 segundos) y se sube el archivo nuevo:

```bash
out\build\x64-sdl-release\epsilon_game_tests.exe --regenerar-dorada
```

Para comprobar solo la dorada, sin el resto de grupos (lo rápido tras reorganizar código):

```bash
out\build\x64-sdl-release\epsilon_game_tests.exe --solo-dorada
```

## 3. Opciones del ejecutable del juego

`epsilon_game.exe` se ejecuta **desde su propia carpeta**, porque busca las fuentes en `fonts\`.

| Opción | Qué hace |
|---|---|
| `--frames N` | Termina tras N fotogramas e imprime `Fotogramas`, `Presentados` y `Media: X FPS`. Es lo que hace que una prueba sea repetible |
| `--screenshot a.png` | Guarda el último fotograma. Requiere `--frames`. La ventana no se muestra (la captura sale de la imagen interna): así una captura grande no tapa la pantalla |
| `--mostrar` | Con `--screenshot`, enseña la ventana igualmente |
| `--size W H` | Tamaño de la ventana. Por defecto, 1600 × 900 |
| `--no-vsync` | Sin sincronización vertical. **Imprescindible para medir FPS** |
| `--sin-hud` | Sin interfaz. Sirve para hornear el fondo del menú |
| `--nebulosa-viva` | El menú calcula la nebulosa (8 nubes volumétricas) en vez de usar `imagenes/menu_nebulosa.png`. Con `--sin-hud --size 1920 1080 --screenshot` se regenera esa imagen |
| `--diagnostico` | Informe de la máquina (hilos, memoria, tarjetas gráficas con su nivel de Direct3D 12 y de shaders y el controlador) y una prueba de 300 fotogramas en calidad Baja a 1280 × 720, que termina con los FPS y un veredicto. Lo que se pida a mano (`--quality`, `--size`, `--frames`) se respeta. Para pasárselo a un amigo, `diagnostico.bat` (junto al `.exe`) lo ejecuta y deja `diagnostico.txt` |
| `--host [puerto]` | Abre la partida a la red (puerto 27300 si no se dice). Juegas tú y pueden entrar otros. El servidor no se para aunque estés en pausa |
| `--connect lan` | Busca partidas abiertas en la red local, las lista en la salida y entra en la primera |
| `--connect ip[:puerto]` | Entra en la partida de otro. No carga ni guarda nada: la partida es del servidor. Si no puede entrar, lo dice y sale |
| `--join ship\|crew` | Con `--connect`: con nave propia junto a la del anfitrión (por defecto) o de tripulante en la suya |
| `--name Nombre` | Cómo te llamas en la partida. Con `--frames`, además hace de identificador, para poder probar con varios procesos |
| `--direct` | Sin servidor: la interfaz lee la partida directamente, como antes. No se puede abrir la partida a la red ni entrar en otra. Sirve para comparar si algo se ve distinto |
| `--loopback` | Ya es lo normal y no hace falta pasarla: la partida la simula un servidor a 1/60 s en este mismo proceso y lo que se ve es la réplica de un cliente (`docs/multijugador.md`, fase 5) |
| `--page 6` | Con el menú: empieza en la página «Partida en red» |
| `--fixed-step` | La partida avanza a pasos fijos de 1/60 s (`GameSession::StepFixed`), como lo hará el servidor. Por encima de 60 FPS hay fotogramas sin paso: aún no se interpola |
| `--mode N` | Salta el menú: 0 Pacífico, 1 Fácil, 2 Normal, 3 Difícil, 4 Realista |
| `--no-tutorial` | Sin diálogos |
| `--musica` | Con `--frames`, deja sonar la música (por defecto las pruebas van sin ella). Elige pista sola: menú, exploración o combate (`game/assets/audio/musica/`, hechas con `tools/musica_chiptune.py`); el volumen es «VOLUMEN DE LA MÚSICA» en ajustes (`volumen-musica` en `ajustes.txt`) |
| `--seed N` | Otra galaxia. Por defecto, 20261105. Con la de por defecto no hay mundos terrestres; usa `--seed 1` |
| `--cmd "texto"` | Ejecuta un comando de la consola al empezar. Se puede repetir; van en orden |
| `--cmd-at F "texto"` | Ejecuta ese comando en el fotograma F (se puede repetir). Con `--frames`, el juego también anota en la salida cada cambio de paso del tutorial y cada mensaje nuevo del registro, con el tiempo real: `[f5617, 40.3 s reales] ...`. Con `--load`, los `--cmd` corren **después** de cargar la partida |
| `--cursor` | Empieza con el cursor activo |
| `--click F X Y` | Clic simulado en el fotograma F, en esos píxeles. Se puede repetir |
| `--wheel` | Empieza con la rueda de opciones abierta |
| `--atlas` | Empieza con el mapa de sistemas abierto |
| `--atlas-astro` | El mapa, en la vista de un astro |
| `--atlas-tabla` | El mapa, en la tabla periódica |
| `--analysis` | Empieza con la ventana de análisis abierta |
| `--save a.sav` | Usa esa **carpeta** de partida: dentro van `mundo.sav` y `jugadores/<id>.sav`. Si queda un archivo `a.sav` de antes de la versión 13 con ese nombre, bórralo: no se puede crear la carpeta y el juego avisa de que no pudo guardar |
| `--load` | Carga la partida al empezar, sin pasar por el menú |
| `--variantes ruta` | Otro archivo de ajustes de las variantes de planetas. Sin ella, el del proyecto (`game/assets/variantes.txt`, si el juego se compiló aquí) o el que va junto al ejecutable. Se lee también con `--frames`; solo se escribe con `ajuste guardar` |
| `--quality N` | Calidad gráfica: 0 Mínima, 1 Baja, 2 Media, 3 Alta, 4 Ultra, 5 Cinemática (escena al 200 %, supermuestreo). Antes de Mínima, Ultra era el 3: las recetas viejas con `--quality 3` dan ahora Alta |
| `--restos S` | Con `--frames`: termina, y saca la captura, S segundos reales después de que la nave muera o se apague, aunque queden fotogramas. Sirve para capturar un instante exacto de la destrucción, vaya el juego a la velocidad que vaya (una nave que estalla deja de contar a los 7 s; una apagada sigue) |
| `--destruccion N` | Destrucción de naves: 0 Simple, 1 Detallada, 2 Máxima. Sin ella, la de la calidad (Simple hasta Media, Detallada en Alta, Máxima en Ultra) |
| `--page N` | Página del menú: 0 principal, 1 nueva partida, 2 configuración, 3 créditos, 4 gráficos, 5 elección de interfaz, 6 partida en red, 7 tripulante (el editor de aspecto) |
| `--look XXXX` | El aspecto a pie, en las 200 cifras hexadecimales (las 42 últimas, las 21 barras de los rasgos de la cara; las de 158 se siguen leyendo con la cara en medio) de la línea `aspecto` de `ajustes.txt` (`game/Avatar.h`): las 52 primeras son las de antes, las 36 siguientes las barras del cuerpo las 64 siguientes los cuatro mechones del pelo (8 cifras cada uno: punto, empuje, grosor y simetría) y las 6 últimas las pestañas (0 sin, 1 a 4), las arrugas (0 a 2) y las cejas (0 sin, 1 a 6). Las de 152, 88, 52 y 26 cifras se siguen leyendo, con lo que falte de serie. Sin ella, el de los ajustes; con `--frames`, el de serie |
| `--interfaz minimalista\|experta` | Modo de la interfaz. Sin esta opción y con `--frames`, el menú abre la elección de interfaz (aún no hay ninguna elegida) y la partida se ve en modo experto |
| `--tamano N` | Tamaño de la interfaz y de la letra: 100, 115 (de serie), 130 o 150 %. Crece solo hasta lo que cabe en la ventana |

Comandos de consola de la interfaz: `interfaz minimalista|experta [tamaño]` y `plegar N`, que pliega o despliega una ventana (0 nave, 1 bodega, 2 sensores, 3 objetivo, 4 radar, 5 estructura, 6 soles; en el modo minimalista, 7 nave, 8 señales, 9 objetivo, 10 detalles; 11 capitán y 12 capitán del minimalista, las dos plegadas de serie). Al desplegar la 11 se pliega la 1, y al desplegar la 12, la 7 (no caben abiertas a la vez), y al revés. En la partida, con el cursor (C), pulsar la cabecera de una ventana hace lo mismo.

```
epsilon_game.exe --frames 120 --mode 2 --no-tutorial --interfaz minimalista --save prueba.sav --screenshot mini.png --cmd revelar --cmd "plegar 10"
```
| `--debug` | Activa la capa de depuración de Direct3D 12 |

**Con `--frames` el juego no toca tus datos:** no lee ni escribe la partida de `%APPDATA%` (salvo que pases `--save`) ni `ajustes.txt`. Así una prueba no depende de lo que hayas jugado.

## 4. Comandos de la consola

Se escriben con F1 dentro del juego, o se pasan con `--cmd`. Cada uno deja su respuesta en el registro de la pantalla, y en la salida de la consola si viene de `--cmd`. `ayuda` los lista todos.

### Moverse y elegir

| Comando | Qué hace |
|---|---|
| `objetivo <tipo>` | Fija como objetivo lo más cercano de ese tipo: `planeta`, `campo`, `estrella`, `estacion`, `estructura`, `hostil`, `neutral`, `bastion`, `refugio`. No depende de cómo se llame cada cosa |
| `astro <n>` | Fija el astro número n de este sistema |
| `saltar <tipo> [km]` | Teletransporta la nave junto a lo más cercano de ese tipo, a esa distancia o a la de llegada |
| `viajar <sistema>` | Teletransporta a la estrella de otro sistema y lo marca como conocido |
| `buscar <clase> [n]` | Teletransporta junto al primer astro de una clase en toda la galaxia: `terrestre`, `hielo`, `lava`, `roca`, `mercurio`, `desierto`, `gaseoso`, `helado`, `caliente`, `luna`. También acepta una variante de aspecto (`variante lista`) o una familia de suelo de los sólidos sin hielo encima: `basalto`, `ferroso`, `silicato`, `carbonaceo`, `oxido`, `azufrado`. Los mundos de hielo sin variante, por el estilo que les da su composición (`IceStyleOf`): `hielo-pluton` (tolinas), `hielo-europa` y `hielo-sucio` (carbono). Y los astros con anillos: `anillos` (cualquiera), `anillos-hielo`, `anillos-estrechos` o `anillos-polvo` (salen de `ChooseRings`, en `PlanetColor.cpp`). Con n, el n-ésimo. Solo hay datos de los sistemas generados (en la práctica, el de partida): para otra muestra, cambia de `--seed` |
| `eclipse [km]` | Pone la nave en la sombra del planeta objetivo, de espaldas al sol, y dice a qué distancia quedan los dos. Para ver el eclipse: `--cmd "objetivo planeta" --cmd "eclipse 250000" --cmd "vista 0 6"`. Ojo: con menos km que el radio del planeta, la nave queda dentro |
| `foto [radios] [fase] [altura]` | Modo foto, sin interfaz, nave ni niebla, mirando al planeta objetivo (o al primero que haya), a `radios` radios de él (2,6) y con esa fase en grados (45). Con una estrella como objetivo (`objetivo estrella`) fotografía la estrella a 3,4 radios; la fase no se usa. La altura, en grados, saca la cámara del plano de la órbita (0): sirve para ver los anillos, que de canto son una raya. `foto no` lo apaga |
| `cine [si|no]` | Vista cine (tecla **P** en el juego; Esc también la quita): esconde la interfaz, la retícula y la propia nave sin mover nada ni quitar la niebla, y se sigue pilotando. Para capturar astros desde varios ángulos: `--cmd "saltar planeta 110000" --cmd "girar -8 -4" --cmd cine` |
| `ir` | Ruta asistida al objetivo |
| `orbitar` | Circulariza alrededor de lo que domina aquí |
| `girar <derecha> <abajo>` | Gira la nave de golpe, en grados |
| `vista <grados> [km] [elevación]` | Coloca la cámara alrededor de la nave. La elevación va en grados: con un valor positivo mira desde abajo, por ejemplo `vista 160 1.15 55` enseña la panza y la bahía de atraque |

### Motores y tiempo

| Comando | Qué hace |
|---|---|
| `motor <modo>` | `impulso`, `crucero`, `hibrida` o `hiper`. Los dos últimos hay que desbloquearlos: en una prueba, pon antes `creativo si`, o responde «No disponible». **Ojo: `curvatura` ya no existe y se convierte en impulso, sin avisar** |
| `mando <n>` | Mando de -100 a 100 |
| `frenar` | Como pulsar Espacio: mando a cero y la nave quieta |
| `tiempo <n>` | Segundos simulados por segundo real. Por defecto, 60 |

### La nave

| Comando | Qué hace |
|---|---|
| `casco <n>` | Fija el casco |
| `dano <zona> <casco>` | Golpea una zona del casco. Sin nada, lista las zonas |
| `blindaje <n>`, `maniobra <n>`, `computador <n>` | Fija ese nivel |
| `escaner` | Lanza un barrido. Con un número, fija su nivel |
| `siluetas` | Lista las siluetas al alcance: id, nombre, distancia, nitidez y si son débiles |
| `enfocar [id]` | Enfoca la silueta más cercana que se pueda (o esa), como un clic encima. `enfocar -1` cancela |
| `sondeo` | Radio del sistema, alcance y radio de eco del escáner, distancia en UA de la nave y de la estrella a cada anomalía fría del sistema (con su firma y si está revelada), y la pista del último barrido. Al empezar todavía no hay pista: los `--cmd` corren antes del primer barrido |
| `nivel <parte> <n>` | Fija un nivel: `escaner`, `blindaje`, `maniobra`, `computador`, `armas`, `enlace`, `arena`, `plasma`, `em`, `conos`, `amor`, `agua`, `hielo`, `nitrogeno`, `radiadores` |
| `emisores <n>` | Fija los emisores de energía negativa |
| `regalo [n]` | Suma emisores (2 por defecto), 2000 kt de metal y 800 kt de silicatos |
| `escudo [tipo]` | `arena`, `plasma`, `em`, `amor` o `no`. Sin nada, el siguiente |
| `calor [n]` | Muestra el calor; con un número, lo fija. 100 es el límite |
| `refrigerante <tipo> <si\|no>` | `agua`, `hielo`, `nitrogeno` o `radiadores` |
| `rig <off|reposo|saludo|caminar|ciclo|mezcla <0-1>|ik|noik|giro <rad>|distancia <m>|parar [s]|seguir>` | Maniquí de prueba de la piel por huesos delante de la cámara, en cualquier modo: clips hechos en código (`reposo`, `saludo`, `caminar`), fundido entre ellos (`ciclo`), mezcla fija de dos (`mezcla`) e IK de la mano izquierda y la pierna derecha (`ik`). Con `parar <s>` se congela en un instante para capturar. Detalle y recetas en [rig_avatar.md](rig_avatar.md) |
| `creativo [si\|no]` | Invulnerable, todo sin fin, todos los motores y todos los sistemas conocidos |
| `seguir` | Continúa tras perder la nave: reaparece atracada en la última estación propia donde atracó (o en el punto de partida). Hay que esperar a la pantalla final, unos 7 s reales tras `casco 0`; con `--cmd-at` |
| `modulo [ranura tipo]` | Monta un módulo (atracada o en creativo). Sin nada, lista tipos y ranuras. Las armas humanas son los tipos 10 a 23 y **no salen en el panel del taller**; piden plano, elementos y que la clase de la nave las admita (la fragata normal del jugador no monta pesadas) |
| `mover <de> <a>` | Cambia una bahía de drones de serie a otro hueco exterior vacío. No se pueden sacar de la nave |
| `plano [id]` | Fabrica el plano de un arma humana (0 a 9); solo atracada en la origami o en creativo. Sin nada, lista los planos |
| `misiles <ranura> [n]` | Fabrica misiles para una bahía (atracada): gasta energía, metal y Pt/Pd/Ir (nuclear: U/Th). Sin número, hasta llenarla |
| `puntual [n]` | Monta n puntos de defensa puntual (35 en la fragata normal del jugador). Las plataformas son el módulo 9 |
| `nave` | Lista las naves de la partida con su burbuja, su sistema y su fecha; la del asterisco es la que llevas |
| `nave nueva [km]` | Otra nave a tu costado (20 km si no se dice; nunca a menos de cuatro radios), parada, con su propio jugador. Queda como objetivo. La que salga del sistema se lleva su propia burbuja: otro mundo cargado, con su reloj |
| `nave ver <id>` | Pasas a llevar esa nave: la cámara, la interfaz y las órdenes son las suyas. En el juego, **F2** pasa a la siguiente |
| `nave <id> <orden...>` | Ejecuta cualquier comando con esa nave: `nave 2 motor crucero`, `nave 2 mando 40`, `nave 2 ir`. El objetivo es uno solo para toda la consola |
| `jugador` | Lista los jugadores con su nave, sus puestos y si van a pie; el del asterisco eres tú |
| `jugador nuevo [nombre]` | Otro jugador en tu nave. Con dos, el primero se queda con el pilotaje y el segundo con armas, escudos e ingeniería |
| `jugador ver <n>` | Pasas a ser ese jugador: su nave, sus puestos, su registro, su tutorial. En el juego, **F3** pasa al siguiente |
| `jugador <n> <orden...>` | Ejecuta cualquier comando como ese jugador: `jugador 2 escudo em`, `jugador 2 apie`. Si la orden pide un puesto que no lleva, se rechaza y se le dice por qué |
| `puesto` | Tus puestos. `puesto <pilotaje\|armas\|ingenieria>` ocupa uno libre; `puesto dejar <...>` lo suelta. Sin nadie en el pilotaje, la nave no obedece ningún mando |
| `ficha` | Tu ficha y la del sub capitán de la nave, con lo que sumaría cada una. `ficha <audacia\|tenacidad\|firmeza\|adaptabilidad\|todo> <0-100>` fija la tuya; con `ficha subcapitan <...> <0-100>`, la suya. Es la única forma de subirlas hasta que haya entrenamientos |
| `capitan` | Quién manda, quién es el dueño y quién va a bordo. El dueño: `capitan mio`, `capitan subcapitan` o `capitan <n>` (ofrece el mando al jugador n de esa lista). El otro: `capitan aceptar` o `capitan rechazar`. Nunca en combate. (`mando` son los gases del motor) |
| `necesidades` | Tu nutrición, tu descanso y el estado. `necesidades <nutricion\|descanso\|todo> <0-100>` los fija; `necesidades pasar <minutos>` deja correr ese tiempo jugado |
| `viveres` | Los víveres de la nave. `viveres <meses>` los fija |
| `comer`, `dormir` | Como la tecla E: dentro de la nave, ante la barra del comedor o junto a la cama de un camarote. Con `aqui`, desde cualquier punto del interior |
| `red` | El estado de la red y las partidas encontradas. `red abrir`, `red cerrar`, `red buscar`, `red entrar <n>` y `red volver` hacen lo mismo que los botones de la página «Partida en red». **Solo con `--cmd-at`**: se registra después de los `--cmd` de arranque |

| `pordentro` | Se levanta de los mandos y anda por dentro de la nave, también en vuelo (tecla I). La nave sigue con su rumbo |
| `pisar x z [grados] [altura]` | A pie: lleva al jugador a x z (m de la cubierta) mirando a esos grados (0 = hacia popa). Para capturas del interior. **En la nave la cubierta empieza en el puente grande**, tras el ventanal: el ventanal está en z ≈ −538, la plataforma del capitán en z ≈ −517, el pilotaje en z −531, la pared de popa del puente en z = −498 (los pasillos siguen hacia +z) y la esclusa triple a estribor en x 27,1 a 38, z = −505. El puente mide 54,2 m de ancho; las gradas hexagonales bajan de popa a proa y en cada puesto hay un tripulante (E junto a la silla lo releva y E otra vez levanta). Ejemplos: `--cmd pordentro --cmd "pisar 0 -525.5 180"` (el foso y los cristales holográficos del pilotaje), `--cmd "pisar 0 -499.5 180"` (el puente entero desde popa), `--cmd "pisar -14 -509.5 215"` (los puestos con sus tripulantes), `--cmd "pisar 0 -521 0"` (dentro de la sala de servidores de la isla), `--cmd "pisar 31 -505 90"` (dentro de la esclusa). Las coordenadas de las recetas antiguas (`pisar 0 -6 0`…) ya no caen donde estaban: súmales −498 en z. Detalle en `interior_ventanal.md` |
| `cabeza [grados] [grados]` | En la silla del capitán (modo realista): gira la cabeza, a la derecha y hacia arriba (negativos, al otro lado). Sin cifras, mira a proa. Llega a 150° de lado, 75° arriba y 69° abajo. Jugando: arrastrar con el botón derecho; V la centra |
| `consola` | Dentro de la nave: usa la consola o la esclusa que haya a mano (tecla E). La de pilotaje devuelve a los mandos; las de armas e ingeniería ocupan su puesto; la esclusa, atracada, baja a la estación |
| `aspecto` | Enseña el aspecto propio en cifras. `aspecto azar` pone uno al azar y `aspecto <200 cifras>`, ese. Se guarda en `ajustes.txt` y se manda al servidor |
| `raza <0-12> [género 0-100] [ropa 0-6]` | Cambia la raza, el género y la ropa de tu aspecto (0 humana; las demás, en el orden del editor; ropa 6, ropa interior) |
| `sinropa [si\|no] [grados]` | Prueba de la censura: dibuja a todos los tripulantes sin ropa, armadura ni mochila, siempre con la censura (desenfoque o, en las razas con pelaje, pelo tupido) en entrepierna y glúteos y, salvo con el género «Masculino», en el pecho (que entonces lleva los pezones pintados, `piel/areola.png`, o los de la piel fotográfica en la raza humana). Solo cambia lo que ve este equipo, no se guarda ni viaja por la red. Los grados dejan fija la figura del editor (0 de frente, 90 de perfil, 180 de espaldas) |
| `postura <rodillas\|sentado\|agachado\|zancada\|cadera\|brazos\|codos\|cintura\|cabeza\|no> [grados]` | Posa al tripulante del editor de aspecto (`--page 7`) con los pesos de `rig.bin`, para ver cómo se dobla; `grados` cambia el ángulo principal. Con `sinropa si 70` se ve de tres cuartos. No baja la cadera: sentado o agachado queda en el aire |
| `parpadeo <0-1\|no>` | Deja los párpados de todos los tripulantes fijos (0 abiertos, 1 cerrados, 0.5 a medias); `no` los deja parpadear solos (cada 2 a 6 s). Con `enfoque` sirve para revisar la forma `parpados_cerrados` de `avatar.blend` (`crear_parpados.py`) |
| `mirada <grados a los lados> <grados arriba> \| camara \| no` | El ojo vivo de todos los tripulantes humanos (`docs/diseno-ojos.md`, §7). Con dos números, mira fijo así: lo positivo a los lados es hacia +X de la malla, y hasta 40° a los lados y 30° arriba o abajo. Al mirar abajo baja el párpado. `camara`, a quien mira; `no`, sola: sacadas cada 0,5 a 2,5 s, el 60 % de los ratos a la cámara. Ej.: `--cmd "parpadeo 0" --cmd "mirada 20 0" --cmd "enfoque 15 1.678"` |
| `pupila <0-1\|no>` | La pupila del ojo vivo de todos: 0, cerrada (0,18 del iris); 1, abierta (0,50); `no`, la pone la luz que le llega (estrella, ambiente y lámparas), de 0,46 a oscuras a 0,20 a pleno sol |
| `humedad <0-1> [ya]` | Humedad del pelaje de los híbridos (0 seco, 1 empapado): más oscuro, en mechones, pegado a la piel y con brillo de agua. Llega poco a poco (0,5 por segundo); con `ya`, de golpe (para capturas). Diseño en `docs/diseno-herramienta-pelaje.md` §5 |
| `pelaje <largo> <masificación> <espesos> <canosos> <oscuros> [nitido\|difuminado\|0-100]` | El pelaje de tu aspecto (0-100; largo 0 es el 70 % del de la raza, 50 el de la raza, 100 el cuádruple). El último es el paso entre colores: `nitido` = 0, `difuminado` = 60, o un número de 0 (bordes de milímetros) a 100 (1,6 cm fuera del borde). Sin datos, dice cómo está. Diseño en `docs/diseno-herramienta-pelaje.md` §15 |
| `muestrapelo [no \| <giro> <inclinación>]` | En la vista del editor de aspecto, en vez del tripulante, un cuadrado plano de 45 cm con pelaje de tu aspecto: fondo corto (3 mm) y lomas de pelo largo (hasta 6 cm). Giro e inclinación en grados (0 0, de frente); `enfoque <aumento> 0` acerca. Para juzgar la calidad del pelaje desde varios ángulos. Ej.: `--cmd "tripulante 2 1 2" --cmd "muestrapelo 35 -30"` |
| `tarjeta [poner x y z [giro largo_mm ancho_mm opac% sep% caida% abomb%] \| tocar u v \| mover u v \| elegir id \| cambiar campo valor \| forma nombre \| copiar \| pegar \| quitar \| limpiar \| simetria si/no \| puntos si/no \| vista giro zoom altura \| guardar [ruta] \| cargar [ruta] \| lista]` | Editor de tarjetas de pelo (felino): pone y cambia mechones a mano. Para verlas aisladas, pelaje corto y la página TARJETAS: `--cmd "sinropa si 0" --cmd "tripulante 2 1 3" --cmd "pelaje 20 35 50 10 10 45" --cmd "tarjeta vista 25 6 0.92" --cmd-at 10 "tarjeta tocar 0.62 0.62"`. Campos de `cambiar`: largo, ancho, opacidad, giro, separacion, caida, abombado, variante, curva, ese, torsion, punta, afinado, imagen (0 mechones, 1 detallado). `forma` aplica una de partida: mejilla, pluma, flequillo, rizo, erizada, recto. Las órdenes que dependen del modelo (`tocar`) van con `--cmd-at 50`: en el fotograma 0 aún no hay piel. Con `--frames` no se guardan en `%APPDATA%`. Detalle en `diseno-herramienta-pelaje.md` |
| `imagenmechon ruta.png` | Guarda la imagen de mechones detallados (`MakeFurLockImage`) sobre gris, para mirarla |
| `marcas <0-8> [color 0-7 \| rrggbb] [grosor 0-100] [zona clara 0-100]` | Las marcas de tu aspecto: 0 ninguna, 1 rayas, 2 manchas, 3 antifaz, 4 degradado, 5 tribales, 6 luminiscentes, 7 tigre, 8 atigrado. El color, de la paleta de marcas o libre en hexadecimal (`marcas 7 1a1410`). Grosor 50 es el del dibujo (0 finas, 100 gruesas); zona clara 0 sin ella, 50 crema, 100 blanca. En el felino se pintan sobre el pelaje. Tigre de prueba: `marcas 7 0 50 90` |
| `brillopelo <0\|1\|2>` | Brillo del pelaje de los híbridos: 0 mate (de serie), 1 satinado, 2 brillante. Es la opción «BRILLO DEL PELAJE» de gráficos y se guarda en `ajustes.txt` (`pelaje-brillo`). Mojado brilla igual en las tres |
| `pelocuidado <si|no>` | Pelaje cuidado de los híbridos: los mechones cortos salen peinados y parejos (la variedad, suave entre zonas de unos 6 cm), más abombados, y los pelos sueltos claros y oscuros del aspecto se atenúan. Es el botón PELAJE CUIDADO de la página PELAJE y se guarda en `ajustes.txt` (`pelaje-cuidado`). Apagado (de serie), el pelaje sale idéntico al de siempre. Para compararlo: `--cmd "pelocuidado si"` |
| `pelotextura <si\|no> [capas] [aletas si\|no]` | Pelaje de textura: solo capas (de 6 a 24; de serie 10, con intermedias en el contorno donde el pelo es largo), sin mechones, tiras ni tarjetas. Las patillas, largas en capas (hasta 3,2 veces); mechones opacos que acaban en punta, también en el contorno (sin halo transparente); picos solo con `contornopelo picos` (de serie sí); masificación de 0,55 como mínimo, y los mechones pintados en las capas (raíz más oscura y punta más clara), que se ven también de lejos. El sí o no se guarda (`pelaje-estilo`); las capas y las aletas, no. Pide el pelaje semirrealista. Para compararlo: `--cmd "pelotextura si"`; para medir: `--cmd "pelotextura si 12 no"` |
| `contornopelo <suave\|picos>` | Pone el pelaje de textura y elige su contorno: `suave`, las puntas de los mechones de las capas; `picos`, mechones macizos en punta de color parejo, como en un dibujo. Se guarda (`pelaje-estilo` en `ajustes.txt`: 0 mechones, 1 textura, 2 picos); en el editor del tripulante, «Pelo y marcas» → «Pelaje» |
| `mechones3d <si\|interp\|no>` | Prototipo: los mechones largos (mejillas, gola, melena) salen como tubos 3D macizos y opacos que crecen desde la piel, con textura de surcos y el color de la piel de su raíz, en vez de tarjetas con transparencia. `si`: un guía y cuatro hijos por grupo, en tejas. `interp`: guías más separadas y, entre ellas, hijos más finos cuya forma mezcla la de sus tres guías más cercanas. No se guarda. Apagado (de serie), todo sale como siempre. Para compararlo: `--cmd "mechones3d interp"` |
| `capaspelo <0-12\|auto>` | Cuántas capas de pelaje se dibujan (12, 6, 3 o 0, solo la base); `auto` las elige por lo grande que se ve el tripulante (≥ 400 px/m todas, ≥ 160 la mitad, ≥ 60 un cuarto). Para comparar el aspecto y medir FPS |
| `enfoque <aumento> <altura en m>` | Acerca la vista del editor de aspecto: `enfoque 3.5 1.66` la deja en la cara. `enfoque 1 0` la devuelve a como estaba. Junto con `sinropa no 75` (figura de perfil) sirve para mirar la piel, los ojos y las orejas de cerca |

Receta (censura en el editor, de espaldas): `--frames 90 --size 1600 900 --page 7 --interfaz experta --cursor --cmd "sinropa si 180" --cmd "tripulante 0 1" --screenshot censura.png`.

Receta (censura a bordo): `--frames 120 --size 1600 900 --mode 2 --no-tutorial --interfaz experta --cmd "sinropa si" --cmd "jugador nuevo Ana" --cmd pordentro --cmd "jugador 2 pordentro" --cmd "pisar 0 -499.5 180" --cmd "jugador 2 pisar -1.5 -500 0" --screenshot abordo.png`. El último número gira a Ana (0 de frente, 90 de perfil, 180 de espaldas). Tapada por la barandilla de la escalera: `jugador 2 pisar -1.9 -505.2 0`.

Receta (ventana del capitán, con otro jugador a quien ceder el mando): `--frames 150 --mode 2 --no-tutorial --interfaz experta --cmd "jugador nuevo Ana" --cmd "ficha todo 60" --cmd "capitan 1" --cmd "plegar 11" --screenshot capitan.png`. En el modo minimalista, `--interfaz minimalista` y `plegar 12`.

Receta (barras de nutrición y descanso en vuelo): `--frames 150 --mode 2 --no-tutorial --interfaz experta --cmd "necesidades nutricion 25" --cmd "necesidades descanso 12" --cmd "plegar 11" --screenshot barras.png`.

Receta (recorrido al anillo, `game/Recorrido.h`): desde el piso de arriba de la sala en T sale un pasillo a los elevadores residenciales (suelo a 5 m). Para el pasillo, `--cmd pordentro --cmd "pisar 0 -485 180 5.01" --screenshot pasillo.png`. Para el vestíbulo, con «E ELEVADOR AL ANILLO» a mano, `--cmd pordentro --cmd "pisar -1.6 -474.4 0 5.01"`. Para bajar al anillo, añade `--cmd consola`, que hace lo mismo que E. Allí se anda, y `pisar` usa los ejes del anillo: `--cmd "pisar 9.35 32.2 180 3.01"` deja ante la puerta del apartamento y `--cmd "pisar 9.4 6 180 0.01"`, en la sala. Para volver al casco, `--cmd "pisar 14.77 38.86 270 3.01" --cmd consola`. Sin bajar, con la cámara fija del apartamento: la llegada se ve con `--cmd "apartamento_ver si 13.85 37 4.65 213 0"`, y el vestíbulo visto desde el recibidor, con `--cmd "apartamento_ver si 9.35 26.4 4.6 0 0"`. El recorrido solo se abre en las naves cuyos tramos caben debajo (la fragata de serie, sí).

Receta (comer y dormir en la nave de serie): `--frames 200 --mode 2 --no-tutorial --cmd "necesidades nutricion 25" --cmd pordentro --cmd "pisar 8.5 -465.6 90 0.01" --screenshot comedor.png` enseña «E COMER» ante la barra; añadiendo `--cmd comer` y con `--frames 300`, la ración a medias. Para dormir: `--frames 360 --cmd "necesidades descanso 12" --cmd pordentro --cmd "pisar 7.1 -475.1 90 0.01" --cmd dormir`. Sin la altura, `pisar` deja al jugador a la altura del puente y no hay nada a mano. Las coordenadas cambian con la clase de nave (`MakeShipDeck`).

Receta (aspecto e interior, sin manos): `--frames 150 --mode 2 --no-tutorial --interfaz experta --look 02c3050201c83c32c8c8cdff5a --cmd pordentro --screenshot interior.png` deja al jugador en el puente, de espaldas, con casco de cresta y tanques. El editor: `--frames 200 --page 7 --interfaz experta --cursor --screenshot tripulante.png`. Para otra pestaña o escenario: `--cmd "tripulante 3 1"` (pestaña 0 cuerpo, 1 cara, 2 pelo y marcas, 3 equipo, 4 colores; escenario 0 holograma, 1 puente; el 2, tormenta en un planeta, está cerrado hasta que se puedan pisar planetas). En la pestaña del cuerpo, un tercer número elige el apartado: `--cmd "tripulante 0 1 3"` (0 general, 1 torso, 2 piernas, 3 columna). Las barras se prueban sin manos con `--look` o pulsando sobre ellas con `--click`. `--cmd "armadura todas"` desbloquea las armaduras (se guarda en `ajustes.txt`, salvo con `--frames`).

Interior glTF: `assets/modelos/interior/construir_interior.py` genera `game/assets/modelos/interior.gltf` (puente, tramo, esclusa, ingeniería y las salas junto al pasillo: camarote, comedor, enfermería y almacén, modeladas a estribor y espejadas a babor). Las salas se alternan por tramo: camarote del capitán, comedor, camarote, enfermería, camarote, almacén. El mismo guion escribe `game/src/InteriorModulos.cpp` con las cajas de choque y los sitios con nombre (puestos, silla, aparición, esclusa, pantallas) de cada módulo, y `MakeShipDeck` monta la cubierta con esas tablas: lo que se ve y lo que choca salen de una sola fuente (detalle en `assets/modelos/interior/LEEME.md`). Sin el glTF se dibujan las cajas. Pasillo de cerca: `--cmd pordentro --cmd "pisar 0 -6 0"`; barandillas y artesonado del puente: `--cmd pordentro --cmd "pisar -4 -21.5 150"`. A bordo, el interior gira con la nave (`DeckRotation`) y el ventanal del puente y los ojos de buey están abiertos: se ve el espacio real, sin el propio casco. Con un planeta cerca: `--cmd "saltar planeta 30000" --cmd pordentro --cmd "pisar 0 -29.3 180"`. **Modo realista (un jugador), desde la silla del capitán:** a los mandos, la vista es la del puente; la interfaz de vuelo se dibuja en una textura (`SetOverlayToTexture`) que muestran los hologramas de cristal de la silla, y tres cámaras de la nave (babor, popa y estribor, `RenderView`, una por fotograma) salen en tres monitores pequeños colgados del borde del techo, donde empiezan las ventanas de arriba. Las cámaras se apagan en Ajustes → Gráficos → «Cámaras de la nave en el puente» (de serie apagadas en calidad Baja; `camaras 0` en `ajustes.txt`): no se dibuja ninguna vista y los monitores quedan en negro. La cabeza gira con el botón derecho (comando `cabeza`); el rumbo sigue siendo el de la proa. Con menú, cursor o consola abiertos, la interfaz vuelve a la pantalla. Receta: `--mode 4 --cmd "creativo si" --cmd "saltar planeta 30000" --screenshot cabina.png`. Para ver en grande lo que encuadra una cámara: variable de entorno `EPS_CAM_DEBUG=0` (1 popa, 2 estribor). El puente: foso, grada y tarima (`MakeShipDeck`, constantes `kPitEnd`… repetidas en `construir_interior.py`), parabrisas facetado tipo cabina de avión con ventanas de techo, y ventanales laterales inclinados. Pasillo hacia proa: `--cmd pordentro --cmd "pisar 0 -6 180"`.

Receta (el menú de red, sin manos): `--interfaz experta --page 6 --frames 300 --cmd-at 30 "red abrir" --screenshot red.png` enseña la página con la partida abierta. Con un `epsilon_server.exe` en otro proceso, `--mode 2 --no-tutorial --frames 700 --cmd-at 60 "red buscar" --cmd-at 70 "red entrar 1" --cmd-at 500 "red volver"` entra en él con el juego en marcha y vuelve.

Receta (dos procesos en red, en la misma máquina). En una terminal, el anfitrión; en otra, cuando ya esté abierto, el que entra:

```bash
epsilon_game.exe --host --mode 2 --no-tutorial --name Ana
```

```bash
epsilon_game.exe --connect 127.0.0.1 --name Eva
```

Sin manos, con `--frames` en los dos (más fotogramas en el anfitrión, para que siga abierto mientras el otro entra): `--host --frames 1700 --mode 2 --no-tutorial --name Ana --cmd-at 1650 nave` y `--connect 127.0.0.1 --name Eva --frames 600 --screenshot cliente.png`. Al salir el cliente, `nave` en el anfitrión enseña su nave como `ausente`.

**Servidor sin ventana.** `epsilon_server.exe` lleva la partida sin gráficos; se cierra con Ctrl+C, guardando antes:

```bash
epsilon_server.exe --world mi_partida --name "Nebulosa" --port 27300
```

| Opción | Qué hace |
|---|---|
| `--world carpeta` | La partida (`mundo.sav` y `jugadores/`). Si existe, la sigue. Sin esta opción, no se guarda |
| `--port N` | Puerto de juego (27300). El anuncio en la red local va siempre por el 27301 |
| `--name "texto"` | Cómo se anuncia |
| `--players N` | Conexiones a la vez (8) |
| `--mode N`, `--seed N`, `--no-tutorial` | Solo para una partida nueva. Los que entren tienen que usar la misma semilla |
| `--save-every S` | Segundos entre guardados (120) |
| `--seconds S` | Se cierra solo pasado ese tiempo: para pruebas |
| `--ranks archivo` | Categorías del personal. Por defecto, `rangos.txt` dentro de `--world` |
| `--no-console` | No lee la entrada estándar |

**Consola del servidor.** Lo que se escribe en su terminal (o se le pasa por una tubería) lo ejecuta el dueño: vale cualquier comando del juego (`saltar`, `creativo`, `nivel`, `aparecer`, `tiempo`…). Además: `ayuda`, `jugadores` (con id y categoría), `rangos`, `guardar`, `salir`, `rango <id> <jugador|moderador|administrador|dueño|desarrollador>` y `como <id> <orden…>`, que ejecuta la orden con la categoría de ese jugador. **Solo moderadores, administradores, dueños y desarrolladores pueden usar comandos**; un jugador sin categoría es rechazado sin que se ejecute nada. Receta: `"jugadores`ncomo local creativo si`nrango local moderador`ncomo local creativo si`nsalir`n" | epsilon_server.exe --seconds 10` (el primer `como` se rechaza y el segundo funciona).

Para probarlo sin manos: `epsilon_server.exe --world prueba.sav --seconds 22 --no-tutorial` en un proceso y, dos segundos después, `epsilon_game.exe --connect lan --name Eva --frames 500 --screenshot cliente.png` en otro. Lanzándolo dos veces seguidas con la misma carpeta, la segunda vez el servidor dice `Partida de prueba.sav` y el jugador recupera su nave.

Receta (dos naves en sistemas distintos): `--cmd "nave nueva" --cmd-at 60 "nave 2 viajar 3" --cmd-at 120 nave --cmd-at 140 "nave ver 2"` manda la segunda a SYS-3 y pasa a llevarla; la captura es ya la de su mundo. `nave` enseña que van en burbujas distintas.

Para medir lo que cuesta un motor por burbuja: `epsilon_game_tests.exe --medir-motor`.

Receta (dos naves a la vista): `--cmd "nave nueva 2.5" --cmd "plegar 0" --cmd "plegar 1" --cmd "plegar 2" --cmd "plegar 3"` deja la segunda a la derecha de la pantalla. Para verla moverse por su cuenta: `--cmd "nave 2 mando 40" --cmd-at 300 "nave 2 frenar"`.

Receta (armamento humano sin ir a ninguna estación): `--cmd creativo --cmd "plano 0" --cmd "modulo 2 10"` monta una coilgun ligera; `--cmd "modulo 3 16" --cmd "misiles 3"` una bahía de 10 llena. `FireAll` (el botón de fuego) dispara también estas armas.

### Astros, estaciones y alienígenas

| Comando | Qué hace |
|---|---|
| `revelar` | Da por analizado todo el sistema actual, sin barrido |
| `variante` | La variante de aspecto del astro objetivo (`docs/plan-variantes-planetas.md`) y los pesos de su suelo: hierro, silicato, carbono, óxido y azufre, de 0 a 1. `variante lista` da los nombres; `variante <nombre>` la impone (solo el aspecto: los materiales no cambian) y `variante ninguna` la quita. Sirve para capturas: `--cmd "buscar roca 2" --cmd "variante roca-oscura" --cmd "foto 2.6 20"`. Se aplica también al mundo que se dibuja con `--loopback`, aunque aún no esté cargado |
| `ajuste` | Afina las variantes sin compilar (`PlanetColor.h`, ajustes en vivo). `ajuste` las lista y dice qué archivo usa; `ajuste <variante>` da sus valores con lo que hace cada uno; `ajuste <variante> <parámetro> <valores>` cambia uno y se ve al momento. Parámetros: `colores` (oscuro, medio y claro en hexadecimal, sin `#`), `azar` (0 a 1), `laminar` y `anillos` (gaseosos) y los de forma de cada efecto (`oscuro`, `calles`, `mancha-borde`, `casquete`, `cara-oscura`, `crateres`, `arruga`, `grano`...). `ajuste guardar` escribe el archivo, `ajuste recargar` lo vuelve a leer y `ajuste original` vuelve a la tabla del código. **El archivo `game/assets/variantes.txt` se vuelve a leer solo al guardarlo**, con el juego abierto: se puede afinar un planeta editándolo. Receta: `--cmd "buscar hielo-acanalado 1" --cmd "ajuste hielo-acanalado oscuro 0.3" --cmd "foto 2.6 35 20"` |
| `horneado` | La superficie de los planetas solidos cercanos guardada en una textura (opcion «Planetas cercanos» del menu de graficos): al acercarse a menos de unos radios, se pinta una vez, en varios fotogramas, y despues se lee en vez de calcular el ruido. Cerca de una roca o una luna helada pasa de unos 25-40 FPS a 160-200. `horneado` da el estado (planetas horneados, trabajo en curso, filas pintadas); `horneado <no|1024|2048|4096> [radios]` lo cambia solo para esta partida. **Con `--frames` hay que darla con `--cmd-at 3`**: los ajustes del menu se aplican despues de los `--cmd` y la pisarian. Para comparar capturas con y sin horneado, `--fixed-step`: hornear cambia el tiempo de los fotogramas y, sin el, la camara acaba en otro sitio. Muy de cerca (un texel en mas de tres pixeles) se vuelve al calculo completo |
| `analisis` | Marca como usado el análisis del objetivo, para el tutorial |
| `principal` | La origami fabrica una estación principal (con su generador de antimateria) en la estrella objetivo; con la origami plegada a bordo usa la carga de la nave, y suelta, el material que se le entregó en ese sistema. `central` sigue funcionando como alias. |
| `drones`, `recoger-drones` | Manda los drones mineros al objetivo (un planeta o un campo analizado, a menos de 40 000 km) o los hace volver |
| `estacion` | Suelta la estación origami donde está la nave: dentro de un sistema, fuera de órbita, con el impulso y a menos de 2 km/s |
| `usar` | Recoge de una estación, entrega material a la origami o explora una estructura |
| `atracar [ya]` | Atraca en la estación objetivo. Con `ya`, sin esperar al haz |
| `soltar` | Suelta las amarras |
| `apie`, `abordo`, `vistapie` | Bajar a la cubierta, volver a la nave, cambiar de cámara a pie |
| `aparecer <tipo> [km] [n]` | Crea delante de la nave: `hostil`, `neutral`, `bastion`, `bastion1`…`bastion5` (con ese nivel), `estacion`, `estructura`, `capital` (capital suprema) o `coraza` (planeta coraza, a km de su superficie), a 2000 km por defecto, hasta 20. El último queda como objetivo |
| `alerta [sistema]` | Alerta de la especie en el sistema actual (o en otro), su región, si la flota está rendida y cuántas revanchas van |
| `destruir` | Destruye la anomalía objetivo |
| `disparar [arma]` | `torreta`, `espinal`, `misil` o `drones`. Sin nada, todo lo que esté listo |
| `apuntar [arma]` | Gira el rumbo a la solución de tiro |
| `alinear` | El rumbo sigue la solución del cañón espinal |
| `danar_enemigo [zona %]` | Golpe del jugador, sin escudos, en una zona del alienígena objetivo (o del más cercano): el % es de su casco entero. Sin nada, lista sus zonas con sus nombres (`cuchilla de babor`, `ojo`...) |
| `puertas_acero [si|no]` | Fuerza cerradas las puertas de acero exteriores (parachoques) de los ventanales del anillo. En partida se cierran solas mientras la nave está en combate (`GameSession::WindowShuttersClosed`). Receta: `--cmd "puertas_acero si" --cmd "vista 15 0.75 15"` |
| `apartamento [luz si|no] [persiana abierta|cerrada]` | Luz y persiana de tu apartamento: con luz y persiana abierta, su ventanal brilla más visto desde fuera |
| `apartamento_ver <si\|no> [x y z] [giro] [elevación]` | El apartamento A por dentro (`apartamento.gltf`), con el ventanal como cámara exterior a 6 fps y la luz de la estrella entrando por él. x a lo largo de la fachada (0-10), y profundidad desde el ventanal (0-30), z altura (m); giro 180 mira al ventanal. Sin argumentos dice si entra el sol. Variables de prueba: `EPS_APTO_FEED=1` pone en pantalla lo que ve la cámara del ventanal y `EPS_APTO_LOG=1` escribe cada fotograma si entra el sol y la dirección del haz. Receta con sol: `--cmd "saltar estrella" --cmd "girar 145 0" --cmd "apartamento_ver si 8 14 1.7 195 -8" --cmd cine` |
| `cinematica [si\|no]` | Modo cinemática, también con la **N**: tras cada impacto tuyo en un blanco, la cámara lo rodea mirando al golpe durante 6 s reales, con el tiempo a ×0,25 |

Receta (planeta coraza): `--frames 120 --cmd "creativo si" --cmd "aparecer coraza 150000" --cmd alerta` lo pone delante; dispara y avisa al entrar en su rango de percepción.

Receta (enemigo dañado, en cinemática): `--frames 90 --cmd "creativo si" --cmd "aparecer hostil 3" --cmd "cinematica si" --cmd "danar_enemigo 13 10" --cmd "danar_enemigo 9 34"` daña el cuerpo y arranca la cuchilla de babor. La toma dura 6 s reales: con más de unos 400 fotogramas ya ha terminado y vuelve la cámara de persecución.

### Interfaz

| Comando | Qué hace |
|---|---|
| `trayectoria` | Muestra u oculta la línea de la ruta |
| `radar <0..10>` | Alcance del radar |
| `tutorial [paso] [leer]` | Salta a ese paso del tutorial con su objetivo, su guía y sus motivos ya en pantalla. Con `leer`, empieza por sus líneas. Sin nada, dice en qué paso está. Si el paso ya está cumplido, pasa al siguiente en el primer fotograma |

Pasos del tutorial: 0 mando (R), 1 frenar (Espacio), 2 cursor (C), 3 escáner, 4 análisis, 5 drones, 6 estación origami (opcional), 7 central, 8 recoger, 9 estructura (`estructura`, con la pista exacta), 10 explorarla, 11 burbuja Híbrida, 12 despedida.

### Del motor

| Comando | Qué hace |
|---|---|
| `estado` | Qué funciones están activas |
| `activar <función>`, `desactivar <función>`, `alternar <función>` | Funciones: `cielo`, `nebulosa`, `asteroides`, `agujeros`, `modelos`, `orbitas`, `rutas`, `hud`, `bloom`, `vineta`, `aberracion`, `grano`, `streaming`, `descarte`, `colisiones`, o `todo` |
| `fijar [variable] [valor]` | Lista o cambia una variable: `bloom.fuerza`, `bloom.umbral`, `exposicion`, `vineta.fuerza`, `aberracion.fuerza`, `grano.fuerza`, `destello.fuerza` (destellos de cámara al mirar una estrella; 0 los quita), `detalle`, `colision.rocas` |
| `impactos` | Lista los choques pendientes y los últimos |
| `cargados` | Cuenta lo que hay en memoria |
| `ayuda` | Lista los comandos |

Alias en inglés: `on`, `off`, `toggle`, `set`, `help`, `status`.

## 5. Recetas fiables

Desde `out\build\x64-sdl-release`, con las DLL en el `PATH`.

**Rendimiento.** Siempre `--no-vsync`, sin tutorial, la misma semilla, varias repeticiones y la media:

```bash
epsilon_game.exe --frames 500 --no-vsync --mode 2 --no-tutorial --cmd "creativo si" --cmd "motor hibrida" --cmd "mando 100" --cmd "tiempo 300"
```

Comprueba en la salida que `motor hibrida` respondió «Híbrida». Si dice «No disponible», la prueba midió otra cosa.

**Destrucción de naves.** `dano 14 10000` revienta el núcleo (zona 14) y `dano 13 10000` parte la espina y apaga la nave (medio casco: con más, el casco llega a 0 y la nave estalla sin apagarse); `destruir` acaba con la anomalía objetivo. Con `--cmd-at` se elige el fotograma, y `--destruccion 0` a `2` fuerza el nivel sin cambiar la calidad:

```
epsilon_game.exe --frames 3000 --restos 3 --mode 2 --no-tutorial --quality 4 --cmd "vista 100 1.8 35" --cmd-at 60 "dano 14 10000" --screenshot nucleo.png
epsilon_game.exe --frames 3000 --restos 10.5 --mode 2 --no-tutorial --quality 4 --cmd-at 60 "dano 13 10000" --screenshot deriva.png
```

La primera captura cae 3 s después de la explosión; la segunda, 2,5 s después de que la nave apagada se parta (lo hace a los 8 s, con las cápsulas ya fuera). `--restos` fija el instante: el modo sin manos va entre 60 y 125 fotogramas por segundo según el momento, así que contar fotogramas no sirve. Repetir con `--quality 1`, `--quality 3` y `--destruccion 0` para comparar: la partida debe ser la misma y solo cambiar el dibujo.

**Rendimiento por calidad.** La misma orden con `--quality 0` a `--quality 5`. En un equipo donde el límite es el procesador, de Mínima a Ultra dan casi lo mismo; Cinemática pinta cuatro veces más píxeles.

**Rendimiento con menos núcleos.** Limita el juego a unos pocos núcleos: `55` son 4 núcleos sin hyperthreading en un Xeon de 28 hilos.

```bash
start "" /B /WAIT /AFFINITY 55 epsilon_game.exe --frames 500 --no-vsync --mode 2 --no-tutorial
```

**Captura junto a un planeta:**

```bash
epsilon_game.exe --frames 200 --mode 2 --no-tutorial --save prueba.sav --screenshot planeta.png --cmd revelar --cmd "objetivo planeta" --cmd "saltar planeta 30000"
```

**Captura de un mundo concreto:**

```bash
epsilon_game.exe --frames 200 --seed 1 --mode 2 --no-tutorial --save prueba.sav --screenshot terrestre.png --cmd creativo --cmd "buscar terrestre" --atlas-astro
```

**Combate:**

```bash
epsilon_game.exe --frames 300 --mode 2 --no-tutorial --save prueba.sav --screenshot combate.png --cmd "aparecer hostil 3000" --cmd "disparar"
```

**Estación origami.** El despliegue va en segundos reales: unos 90 fotogramas por segundo en este equipo, con vsync a 60. A 330 fotogramas se está abriendo alrededor de la nave, a 1000 se aparta a popa y a 1800 ya ha sacado los brazos. Con `atracar ya` la nave atraca en su esclusa:

```bash
epsilon_game.exe --frames 330 --mode 2 --no-tutorial --quality 4 --save prueba.sav --cmd estacion --cmd "vista 150 2.2 25" --screenshot abriendo.png
```

```bash
epsilon_game.exe --frames 2000 --mode 2 --no-tutorial --quality 4 --save prueba.sav --cmd estacion --cmd "objetivo estacion" --cmd "atracar ya" --cmd "vista 100 3.2 35" --screenshot atracada.png
```

**Drones mineros.** El panel de la bodega dice cuántos están fuera. A 60 veces el tiempo vuelan a 720 km/s reales, así que de lejos solo se ve el brillo de sus motores:

```bash
epsilon_game.exe --frames 420 --mode 2 --no-tutorial --save prueba.sav --cmd revelar --cmd "objetivo planeta" --cmd "saltar planeta 30000" --cmd drones --screenshot drones.png
```

**Menú:**

```bash
epsilon_game.exe --frames 300 --page 2 --save prueba.sav --screenshot configuracion.png
```

Sin `--interfaz experta` (o `minimalista`), un menú con `--frames` se queda en la elección de interfaz, porque no lee `ajustes.txt`.

**Escáner y eco frío.** El barrido dura 30 segundos **reales**: con `--no-vsync` este equipo va a unos 180 fotogramas por segundo, así que hacen falta unos 6500 fotogramas. El resultado sale en las líneas `Registro:` del final. Desde la salida, la estructura queda fuera del alcance pero dentro del eco: el barrido da la pista («Eco frío a ~15.1 UA (±8.0), rumbo 142°…») y la marca en pantalla:

```bash
epsilon_game.exe --frames 6500 --no-vsync --mode 2 --no-tutorial --save prueba.sav --screenshot eco.png --cmd sondeo --cmd escaner
```

Desde la órbita de la estrella la encuentra («1 anomalías nuevas»):

```bash
epsilon_game.exe --frames 6500 --no-vsync --mode 2 --no-tutorial --save prueba.sav --screenshot estructura.png --cmd "saltar estrella" --cmd enfocar
```

**Partida de una versión anterior.** El juego la rechaza y el menú lo dice en rojo bajo los botones. La versión actual es la 12 (el tutorial reorganizado). Para probarlo, copia una partida y cambia la cabecera a `EPSILON-NEBULOSA 11` recalculando la suma (FNV-1a de 64 bits de todo lo anterior a la línea `suma`); luego:

```bash
epsilon_game.exe --frames 150 --interfaz experta --save viejo.sav --screenshot menu_viejo.png
```

**Tutorial con su guía en pantalla.** `tutorial N` deja el paso N con su objetivo, el marco y la flecha hacia lo que hay que usar y los motivos por los que aún no avanza. Conviene `--mode 0` (pacífico) y probar también a 1280 × 720, la resolución más pequeña:

```bash
epsilon_game.exe --frames 200 --mode 0 --interfaz experta --save prueba.sav --screenshot frenar.png --cmd "tutorial 3" --cmd "mando 50"
```

Escáner con la nave en marcha: señala Espacio y dice «Mando a cero: no» y «Nave quieta: no, va a 33 km/s». Otras recetas:

| Qué se ve | Opciones |
|---|---|
| La opción Escáner, iluminada en la rueda | `--wheel --cmd "tutorial 3"` |
| La T con «T, y en la rueda: Ir» y la distancia que falta | `--cmd revelar --cmd "tutorial 5" --cmd "objetivo planeta"` |
| La burbuja Híbrida: su coste junto a la antimateria que hay | `--cmd "emisores 1" --cmd "tutorial 11"` |
| «OBJETIVO CUMPLIDO» y el destello (a los 60 fotogramas; dura unos 2,6 s) | `--frames 60 --cursor --cmd "tutorial 2"` |
| El modo minimalista, en el paso de la central | `--interfaz minimalista --cmd revelar --cmd "tutorial 7" --cmd "objetivo estrella"` |
| La pista de la estructura, marcada en el radar | `--frames 6500 --no-vsync --cmd "tutorial 9" --cmd escaner` |

**Tutorial entero sin modo creativo.** Una sola ejecución, con `--cmd-at` (cada paso nuevo empieza leyendo sus líneas: `tutorial N` las salta). Ritmo medido, a ×60, a ~140 FPS: R, 1 s; frenar, 8 s; barrido, 30 s; Ir al planeta, 45 s; Ir a la estrella, 60 s; Usar en la central, 20 s; enfoque de la silueta de la estructura, 3 s; Ir a la estructura, 50 s; explorarla, 120 s. El eco exacto del paso 9 sale en el primer barrido desde la órbita de la estrella. Un `escaner` mientras la ruta asistida sigue en curso falla: «El barrido exige la nave quieta». Para ver la Híbrida junto a la estructura: `--frames 2600 --cmd "tutorial 11" --cmd "emisores 1" --cmd "aparecer estructura 400000" --cmd ir`.

Para ver las líneas del diálogo, `tutorial N leer`. Cada línea necesita dos clics con `--cursor`: uno la completa y otro pasa a la siguiente. El cuadro está hacia (800, 570) a 1600 × 900.

**Reflejos del entorno.** La misma captura con y sin ellos (en PowerShell, `$env:EPS_SIN_ENTORNO=1` antes de la segunda y `Remove-Item Env:EPS_SIN_ENTORNO` después):

```
epsilon_game.exe --frames 200 --mode 2 --no-tutorial --quality 3 --save prueba.sav --cmd "creativo si" --cmd "vista 100 1.8 35" --screenshot entorno.png
epsilon_game.exe --frames 200 --mode 2 --no-tutorial --quality 3 --save prueba.sav --cmd "creativo si" --cmd "saltar planeta 30000" --cmd "vista 100 1.8 35" --screenshot entorno_planeta.png
```

Con `--quality 0` o `1` no hay reflejos del entorno.

**Suavizado temporal (TAA).** Las mismas capturas con y sin él (`$env:EPS_SIN_TAA=1`). Sin él se ven escalones en los bordes de los anillos y las tiras de luces cian salen a puntos; con él, lisos y continuos. Para buscar estelas, la nave girando 3° por fotograma en los últimos 40:

```
$giro = @(); foreach ($f in 160..199) { $giro += "--cmd-at"; $giro += "$f"; $giro += "girar 3 1" }
epsilon_game.exe --frames 200 --mode 2 --no-tutorial --quality 3 --save prueba.sav --cmd "creativo si" --cmd "saltar planeta 30000" --cmd "vista 100 1.8 35" @giro --screenshot taa_giro.png
```

Con `--quality 0` o `1` está apagado, y en `ajustes.txt` es `suavizado 0|1`.

**Oclusión ambiental (GTAO).** Se ve mejor dentro, que es una escena quieta: fuera, el anillo gira con el reloj y dos ejecuciones no salen iguales. La misma captura con y sin ella (`$env:EPS_SIN_AO=1`):

```
epsilon_game.exe --frames 200 --mode 2 --no-tutorial --quality 3 --save prueba.sav --cmd pordentro --cmd "pisar 0 -499.5 180" --screenshot oclusion.png
```

Con ella, el pie de cada escalón de las gradas se oscurece. `EPS_AO_VER=1` pinta la oclusión sola. Con `--quality 0` a `2` está apagada, y en `ajustes.txt` es `oclusion 0|1`.

### Consejos

- **Usa siempre `--save` con un archivo de prueba** cuando captures: así no se mezcla con tu partida.
- **Elige por tipo, no por nombre:** `objetivo planeta` sigue funcionando aunque cambie la galaxia.
- **Deja pasar fotogramas** después de un salto. Un sistema tarda unos fotogramas en cargarse: con menos de 60, la captura puede salir vacía.
- **La captura usa el último fotograma**, así que los efectos que tardan, como la burbuja de curvatura (unos 4 segundos reales), necesitan bastantes fotogramas.
- **No se puede pulsar Esc** desde la línea de órdenes, así que la pausa no se puede capturar.
