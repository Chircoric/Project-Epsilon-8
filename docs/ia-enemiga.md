# IA enemiga: reglas de diseño y técnicas

Estado: **propuesta, sin código**. Escrito el 2026-11-20. Actualizado el 2026-12-16 por decisión de Coric: la adaptación enemiga sale de las **señales que emite la nave del jugador**, no de los combates (regla 3).

Planes que motivan este documento: combate en tierra y por abordaje, y enemigos que «recuerdan» al jugador (fama) y responden a su armamento (counter).

---

## Definiciones de Coric (2026-12-16)

Donde choquen con un apartado posterior, mandan estas.

1. **El enemigo alienígena nunca intenta comunicarse con el jugador: solo ataca.** Sin mensajes, amenazas, burlas ni diálogo.
2. **Solo se adapta por retroalimentación de datos, y los datos son las señales que emite la nave del jugador** (telemetría, firma de sus armas y escudos). Ningún combate, impacto ni nave destruida produce datos ni adelanta una captación. Un **reductor de señal** reduce el efecto: la **cantidad de características captadas** determina el nivel de adaptación o de interferencia.
3. **Solo hay enemigos personificados o individuales en el mundo escudo, la capital y la capital suprema.** El resto de las naves las controla una IA electrónica.
4. **Se puede escapar del asalto o de la defensa solo temporalmente.** Pasado un tiempo (por definir), los enemigos encuentran al jugador; depende del nivel de furtividad de su nave o flotilla.
5. **No quedan marcas de guerra en las naves enemigas:** todas se reparan mientras el jugador está alejado de ellas.

Las reglas de §1 siguen valiendo, también para los individuos del punto 3: sin rasgos ni historial que cambien según los encuentros con el jugador.

Por definir: cada cuánto capta la red las señales, cuántas características hay y cuántas quita cada reductor, el tiempo hasta que encuentran al jugador y cómo lo cambia la furtividad.

---

## 1. Reglas de diseño

La IA de Nebulosa sigue estas reglas:

1. **La memoria es de la raza**, no de individuos. No hay enemigos con nombre, rasgos generados ni historial propio que cambien por lo que pasó en un encuentro.
2. **La fama es un valor por raza y por región** (niveles discretos), como las reputaciones de Fallout, Skyrim o Elite Dangerous. Ya existe algo parecido en `SpeciesState` (alerta por sistema). La fama y la alerta **no cambian el equipamiento ni el comportamiento** de las naves: la doctrina no las lee.
3. **El counter se calcula con las señales captadas.** Cada cierto tiempo simulado, haya habido combate o no, la red de la raza toma una lectura de la firma de la nave del jugador (armas y escudos montados, según lo que deje pasar el reductor) y la aplica como **doctrina** a las naves que **aparezcan después** (equipamiento, escudos, composición de flota). No se registran disparos, daño ni resultados de combates.
4. **Ninguna reacción de «venganza»**: destruir una nave no cambia a ninguna otra, ni en el acto ni después. Las doctrinas cambian solo con las captaciones, y se aplican al aparecer flotas nuevas, con retraso (horas simuladas).
5. **Sin ascensos ni jerarquía individual**: un enemigo no sube de rango por derrotarte ni por huir tú. Las categorías son **clases fijas** de la tabla `kShipClasses`.
6. **Sin seguidores ni guardaespaldas personalizados** de un enemigo concreto.
7. Los jefes con nombre son **fijos y escritos a mano**; sus rasgos no evolucionan según tus encuentros con ellos.

La captación la hace la red de la raza, por reloj: nunca una nave que esté combatiendo ni a raíz de un combate.

---

## 2. Técnicas de IA de combate (ligeras, escalables, impredecibles)

Resumen de lo investigado (fuentes en el chat; la parte de costes y escalado es conocimiento general, no medición):

| Técnica | Coste | Impredecible | Control | Veredicto |
|---|---|---|---|---|
| Máquina de estados | Mínimo | No | Total | Sirve para el nivel más bajo (esquivar, orbitar) |
| Árbol de comportamiento | Bajo | Poco (rígido) | Alto | Útil como armazón y para jefes |
| **Utility AI** (puntuaciones y curvas) | Bajo | **Alto** | Medio | **Núcleo de la decisión táctica** |
| GOAP (planificación) | Alto | Medio | Medio | Solo para decisiones estratégicas poco frecuentes |

### Arquitectura propuesta: tres niveles

1. **Estrategia de la raza** (muy poco frecuente, minutos u horas simuladas). Lee la última lectura de señales del jugador y decide la **doctrina**: qué escudos y armas llevan las próximas flotas y qué clases mandan. Es una tabla pequeña, no una búsqueda.
2. **Táctica de la nave** (unos pocos hercios, fuera del bucle de física). **Utility AI**: cada acción (acercarse, mantener distancia, flanquear, disparar torretas, lanzar misil, huir, abordar) puntúa con curvas de respuesta sobre pocas entradas: distancia, casco propio, escudo del blanco, tipo de daño que le hace más, aliados cerca. Se elige con **softmax o top-k aleatorio**, no con el máximo, para que dos situaciones casi iguales no den siempre la misma respuesta.
3. **Control de bajo nivel** (cada fotograma, ya existe: el computador de puntería y la balística de `Combat.h`). Sin decisiones.

### Cómo se consigue la impredecibilidad sin mucho coste

- **Estrategia mixta** (como piedra-papel-tijera): contra el armamento dominante del jugador, la doctrina no pone siempre el mismo counter, sino una **mezcla** (por ejemplo 60/25/15 %). Un counter fijo se aprende y se evita; una mezcla, no.
- **Ruido acotado en las puntuaciones** (±10-15 %) y una **«paciencia» por nave** sorteada al aparecer (semilla de su `id`, nunca cambia): no genera historial individual, solo variedad.
- **Calidad de decisión variable**: la nave elige a veces la segunda mejor acción. Es el equivalente de la «racionalidad limitada» y evita el aspecto de máquina perfecta.
- **Rutas de aproximación y tiempos** con jitter, para que dos encuentros iguales no empiecen igual.
- **Contrapunto al counter**: la doctrina también tiene una probabilidad pequeña de **innovar** (probar algo que el jugador no ha visto), para que no sea siempre una reacción al pasado.

### Cómo se mantiene ligera y escalable

- **Presupuesto por fotograma**: se actualizan N naves por fotograma, repartidas con un contador (escalonado), no todas a la vez. Los hercios de decisión dependen de la distancia al jugador.
- **Nivel de detalle de IA**: lejos del jugador la flota se simula como una **unidad estadística** (posición, casco total, intención); solo al acercarse se «materializa» en naves con Utility AI. Encaja con las distancias de Nebulosa (cientos de miles de km de visibilidad).
- **Poca memoria por raza, no por nave**: la última lectura es un vector con un número por `DamageType` (armas y escudos captados). Cabe en `SaveGame` con un par de líneas más.
- **Determinismo**: la semilla de cada decisión sale de `id` de nave y del paso de reloj, no de un generador global. Es necesario para el multijugador (`docs/multijugador.md`) y para las pruebas (`game_tests.cpp`).
- **Datos, no código**: curvas, pesos y doctrinas viven en `Balance.h`, como el resto de cifras.

### Combate en tierra y abordaje

La misma Utility AI sirve a pie, con otro conjunto de acciones (cubrirse, avanzar, flanquear, lanzar granada, retirarse). La doctrina de raza decide qué tropas desembarcan (ligeras o pesadas), no su «memoria» de ti.

---

## 3. Qué falta

- Definir qué características capta la red (por `DamageType`: armas y escudos montados), cada cuánto, si la lectura es una por raza o por región y si la furtividad de la nave también reduce lo captado.
- **Reductor de señal (decidido el 2026-12-16):** baja la cantidad de características que la red capta (definición 2). Queda por confirmar si además alarga el tiempo entre captaciones, como proponía §5.
- Decidir las acciones y las curvas de la Utility AI y escribir pruebas deterministas en `game_tests.cpp`.
- Conectar la doctrina con las flotas que envían las estaciones de nivel 4 o más (fase F: «la alerta aún no tiene efecto en el combate»).

---

## 4. Puntería balística y maniobra táctica

### Lo que ya existe (revisado el 2026-11-20)

- **La puntería balística ya es simétrica.** `Solve()` ([Combat.cpp](../game/src/Combat.cpp)) calcula la intercepción con la velocidad del blanco y la del tirador, simula el vuelo con la gravedad que conoce y corrige la desviación. La usan el jugador (`Session.cpp:3081`), las naves hostiles (`FireAlien`), los hostiles contra estaciones (`FireAtStation`) y las torretas de estación (`StationVolley`).
- Cada tirador falla según el nivel de su computador (`AimError`, `Scatter`), y el escudo electromagnético lo confunde. Los haces viajan a c y los guiados corrigen su rumbo.
- **Límite conocido:** `Solve()` supone que el blanco mantiene **velocidad constante**. Es el fallo útil que explota la maniobra evasiva: quien cambia de rumbo después de disparar el otro, hace fallar el cálculo.
- **El movimiento hostil es muy simple** (`StepAnomaly`, [Anomalies.cpp](../game/src/Anomalies.cpp)): va en línea recta a `0,8 × alcance` y ahí se queda quieto, con la velocidad suavizada (constante de 4 s). No esquiva y no mantiene formación; sin separación, todas acaban en el mismo punto.

### Evasión: girar bruscamente

- Cada nave hostil tiene un **temporizador de esquiva** con intervalo aleatorio (semilla de su `id`, como el resto) y un impulso lateral, perpendicular a la línea de tiro, de dirección sorteada.
- El intervalo se ajusta al **tiempo de vuelo** de los proyectiles que le apuntan (`FiringSolution::flightTime`): lo que se esquiva es el cálculo de intercepción, así que conviene cambiar de velocidad **a mitad del vuelo**, no al azar.
- La agilidad (empuje lateral y cadencia de giros) sale de la **clase de nave** (`kShipClasses`): los drones y las corvetas giran mucho, las fragatas poco, la artillería casi nada.
- Contra un haz (`Spinal`, a c) no sirve esquivar: se usa **cobertura** (escudo, interponer otra nave o un astro).
- Se aplica **también al jugador** de forma natural: la física ya existe, y es el contrapeso de que los hostiles apunten bien. Opcional: un indicador de «solución de tiro» enemiga.

### Formaciones: amontonarse alrededor de la artillería

- **Roles fijos por clase**, nunca por historial: *Artillería* (lenta, mucho alcance, se queda atrás, apunta con todo el casco), *Pantalla* (escolta que se interpone), *Hostigador* (dron o corveta que esquiva y flanquea). Es una tabla en `Balance.h`.
- La pantalla usa **reglas de bandada** (Reynolds, 1986, ampliamente publicadas): separación, cohesión y alineación, más una **fuerza de ancla** hacia su nave de artillería.
- Cada escolta recibe un **hueco** en una cáscara esférica alrededor de la artillería (puntos de Fibonacci, calculados a partir del número de escoltas), con radio que crece con su eslora. Así «se amontonan» sin chocar y cubren los ángulos hacia el jugador, no solo su lado.
- Si cae la artillería, la pantalla pasa a hostigador: cambia el rol, no su memoria.
- Todo es **O(n) por flota** con vecinos cercanos por celdas. Se actualiza a baja frecuencia y se desactiva cuando la flota está lejos (simulación estadística, §2).

### Implementación sugerida (por fases)

1. `StepAnomaly`: añadir el temporizador de esquiva y la separación entre naves. Sin roles todavía.
2. Roles y ancla a la artillería, con pruebas deterministas en `game_tests.cpp`: misma semilla, misma formación.
3. Medir con `--cmd aparecer` y capturas (`docs/pruebas.md`): porcentaje de aciertos con y sin esquiva, por nivel de computador, para ajustar las cifras en `Balance.h`.
4. Opcional: que `Solve()` admita aceleración del blanco, para que un computador de nivel alto contrarreste una esquiva lenta.

---

## 5. Módulo de interferencia de comunicaciones (decidido el 2026-11-20)

Contrapeso del aprendizaje de la raza: el jugador sacrifica torretas para retrasar la adaptación enemiga a su armamento.

- **Módulo exterior**: ocupa una de las ranuras `hp_…` y compite con torretas, radiadores y antenas.
- **Detectable**: una interferencia activa la perciben los sensores enemigos y sube la alerta de la región. Se adapta menos, pero llegan antes.
- **Menos características captadas** (definición 2, 2026-12-16): sustituye a la regla anterior de «solo retraso». Sigue sin añadir ruido a lo que sí se capta.
- Por confirmar: si además alarga el intervalo entre captaciones. La fórmula siguiente era la propuesta para ese retraso.
- Rendimientos decrecientes (propuesta): `multiplicador_de_época = 1 + (MAX − 1)·(1 − r^n)`, con `MAX = 8` y `r = 0,6` (un módulo ≈ ×3,8, dos ≈ ×5,5, tres ≈ ×6,5).
- Coste en energía continua y elementos de comunicaciones (Ga, In, Te), a decidir. Distinto del escudo EM, que estropea la puntería enemiga y no su estrategia.
- **Módulos de sigilo: exclusivos de las naves de categoría prowler (sigilosa)**, cuyo sistema aún está por diseñar (`diseno-combate.md`, apartado 3). No se montan en otras clases.
- Cifras en `Balance.h`; todas son de partida.

## 6. Tablero de estrategias (propuesta)

Registro de nodos con puntuación por condiciones, elegido por flota al llegar y no por individuo:

- `StrategyNode`: id, nombre, `fit(FleetProfile, PlayerProfile)` (0 = no aplica), lista de órdenes sencillas (esquivar, orbitar, anclar a la artillería, cubrirse, salva), enfriamiento y `next` (grafo de transiciones por fase).
- `StrategyBoard::Choose` elige por softmax con semilla de flota y época; `Advance` sigue por `next`.
- Se añaden estrategias con una fila nueva. La lógica vive en `game/` (`Strategy.h/.cpp`); `main.cpp` solo aporta un comando de consola (`estrategia <nombre>`) para forzar un nodo en pruebas.
- Requiere un id de grupo `Anomaly::fleet`, guardado en `SaveGame`.
- El perfil del jugador es la **última lectura de sus señales** (regla 3), no una foto del armamento montado al llegar la flota ni un historial de combates.

Estrategias candidatas: saturación de defensa puntual, señuelos, sondeo de escudo, fuego concentrado por zona, supresión, cobertura planetaria, pinza, orbitar, ataque desde la estrella, kiting hacia un bastión, escalonado por alcance y llamada de refuerzos.
