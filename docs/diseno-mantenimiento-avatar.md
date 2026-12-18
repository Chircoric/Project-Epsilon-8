# Diseño: mantenimiento del avatar

**Diseño del 2026-11-29. Hechas las fases F1** (ficha, efecto en la nave y cesión del mando, §3) **y F2** (nutrición, descanso y víveres, §4 y §7); lo demás, sin código. Todas las cifras son de partida, para probar y ajustar jugando, y van a [Balance.h](../game/include/game/Balance.h) según se implementa cada fase. Las decisiones tomadas y lo que falta por acordar están en el §14.

El avatar come, duerme y se entrena. Cuidarlo da ventajas en la nave y a pie, y se le nota en el cuerpo. Descuidarlo penaliza, produce alucinaciones y, en el peor caso, mata.

---

## 1. Qué hay hoy

| Pieza | Estado |
|---|---|
| Sub capitanes NPC (los «comandantes») | Diseñados en [multijugador.md](multijugador.md) §8, regla 21. Desde F1, **cada nave tiene uno** que aplica sus mejoras cuando manda (`Crew.h`). No hay reclutamiento ni subida de sus estadísticas |
| Salas de las naves en el juego (`MakeShipDeck`) | **Hoy:** dron, solo camarote; corveta, camarote y comedor; fragata en adelante, además enfermería y almacén según el tamaño. **Decidido el 2026-12-09** (`docs/naves/00-familia-humana.md`): el dron no tiene interior y los camarotes pasan al anillo en todas las clases; en el casco quedan comedor, enfermerías, almacén, armería y reposo temporal (pendiente en el código) |
| Salas en Blender, sin exportar al juego | Apartamento, cafetería con expendedoras animadas, hospital y raciones (`assets/modelos/pasillo`) |
| Gimnasio | No existe, ni en naves ni en estaciones |
| Estación principal (nivel 2) | Solo planificada ([plan](plan-estacion-nivel-2.md)) |
| Suministros de comida | Desde F2, la reserva de víveres de cada nave (§7). Las estaciones aún no gastan ni producen |
| Armaduras del avatar | Solo cambian el aspecto; se eligen en el editor entre las desbloqueadas |
| Animaciones de comer | Solo planificadas ([plan_avatar_comer.md](plan_avatar_comer.md)) |
| Cuerpo del avatar | Formas esbelta, atlética, robusta y corpulenta; el editor aplica una sola |
| Pisar planetas | No existe |
| Huida en cápsulas con temporizador | No existe; las cápsulas actuales son solo visuales |

## 2. Principios

- **Más premio que castigo:** el avatar va de −15 % a +20 % en modo Normal.
- **Poco tiempo:** una comida cada 2 o 3 horas jugadas y dormir cada 3 a 5. Lo obligatorio queda por debajo de 1 minuto por hora, sin contar el camino. Entrenar es voluntario.
- **Solo cuenta el tiempo real jugado.** No corre en pausa ni fuera de la partida, y no depende del reloj de la nave: en vuelo, 1 minuto es 1 hora de a bordo, y a pie ese reloj va a tiempo real.
- **Todo se avisa** antes de que cueste algo, y se puede remediar.
- **Nunca en pleno combate:** las barras se detienen mientras dura.
- **Usar lo aprendido cuenta:** combatir y pilotar también entrenan.
- **Realista pero simple:** dos barras de estado y cuatro estadísticas.

## 3. La ficha

El avatar usa las mismas cuatro estadísticas que los sub capitanes, de 0 a 100, y las mismas categorías según la media (Recluta por debajo de 30, Veterano desde 30, Élite desde 50, Leyenda por encima de 65).

| Estadística | En la nave | A pie | Se entrena en |
|---|---|---|---|
| Audacia | daño | — | simulador de tiro |
| Tenacidad | resistencia | velocidad y aguante | gimnasio |
| Firmeza | regeneración de escudos | — | simulacro de averías (ingeniería) |
| Adaptabilidad | manejo | — | circuito de vuelo (pilotaje) |

Un avatar nuevo empieza en 0.

**Multiplicador en la nave**, para cada estadística:

```
1 + 0,15 × valor / 100 + estado
```

- Entrenamiento: de 0 a +15 %.
- Estado (§4): el mismo para las cuatro, de −15 % a +5 % en Normal.
- El bonus por personas a bordo (regla 23) multiplica aparte.
- Por entrenamiento, un avatar recién empezado rinde **menos que un sub capitán medio** (4,6 %) hasta llegar a unos 31 en cada estadística. Es intencionado.
- Empieza con las barras llenas, y mientras las mantenga así el estado Óptimo (+5 %) le deja algo por encima de ese 4,6 %. Se acepta (decisión 7).

### Quién manda

En la nave donde va, **manda el avatar de su dueño**: sus mejoras sustituyen a las del sub capitán, sin sumarse. El dueño puede **ceder el mando** a un sub capitán NPC o a otro jugador. Las demás naves de la flota siguen con su sub capitán.

| Manda | Mejoras que se aplican |
|---|---|
| El dueño | su entrenamiento y su estado |
| Un sub capitán NPC | `1 % + 9 % × valor / 100`; no tiene estado |
| Otro jugador | el entrenamiento y el estado de ese jugador |

Reglas de la cesión:

- Se cede entero, a uno solo cada vez.
- El otro jugador tiene que ir a bordo y aceptar.
- Se cede, se acepta y se recupera solo fuera de combate. Rechazar se puede siempre.
- Si quien manda se desconecta o deja la nave, el mando vuelve al dueño. Si el dueño tampoco está, manda un sub capitán. Quien lo tiene cedido lo conserva aunque el dueño se desconecte.
- Ceder el mando cambia las mejoras de la nave, **no las necesidades del dueño**: sigue con sus barras, sus penalizaciones a pie, sus alucinaciones y su riesgo de muerte.

### Cómo está hecho (F1)

| Mejora | Dónde se aplica |
|---|---|
| Daño | el de cada proyectil de las armas de la nave, también las de módulos |
| Resistencia | el casco perdido por armas y por choques se divide por `1 + mejora`. No cuenta para el calor ni la presión de ariete |
| Escudos | la recarga del campo encendido. Los conos de proa no se recargan solos |
| Manejo | giro, empuje y respuesta de la burbuja |

- Cada nave tiene dueño, quien manda y un sub capitán que sale de la semilla de la galaxia (apellido y campana de Gauss, media 40 y desviación 18).
- La ficha se ve y el mando se cede en la ventana **Capitán** de la interfaz, plegada de serie en los dos modos.
- La ficha empieza a cero y **todavía no sube jugando**: los entrenamientos son de F4 y F5. Para probar, las órdenes `ficha` y `capitan` ([pruebas.md](pruebas.md)).
- El estado (nutrición y descanso, §4) entra en el multiplicador desde F2.
- Un sitio de la tripulación NPC de Internet (regla 21: varios tripulantes con nombre, bajas y reclutas) queda fuera.

## 4. Estado: nutrición y descanso

Dos barras de 0 a 100. **Nutrición** junta comida y agua.

| Barra | De llena a vacía | Cómo se llena (hasta 100) | Dónde |
|---|---|---|---|
| Nutrición | 4 h | una ración con su bebida | comedor de la nave o del módulo Hábitat (§6) |
| Descanso | 6 h | dormir | camarote de la nave o zona residencial del Hábitat |

Los trajes alargan estos tiempos (§8). Una nave sin la sala necesaria obliga a volver a la estación de nivel 2 (§6).

| Estado | Condición | Efecto |
|---|---|---|
| Óptimo | las dos por encima de 50 | +5 % |
| Normal | las dos en 30 o más, alguna en 50 o menos | 0 |
| Descuidado | alguna por debajo de 30 | −8 % |
| Crítico | alguna a 0 durante 30 min o más | −15 % |

Tiempo desde que se llenan:

| Marca | Nutrición | Descanso | Aviso |
|---|---|---|---|
| Baja a 50 (se pierde el óptimo) | 2 h | 3 h | discreto |
| Baja a 30 (descuidado) | 2 h 48 min | 4 h 12 min | claro |
| Baja a 15 | 3 h 24 min | 5 h 06 min | insistente |
| Llega a 0 | 4 h | 6 h | urgente |
| Crítico | 4 h 30 min | 6 h 30 min | urgente |

**Comer:** se pide en la expendedora. Con las cifras del plan de animaciones, de 3 a 5 bocados de 1,2 s y 4 s de bebida. La primera vez se ve entero y después se puede saltar.

**Dormir:** fundido de 10 a 20 s. Solo se permite atracado, con la nave detenida y sin peligro, o con otra persona a los mandos. No adelanta el reloj del mundo.

### Cómo está hecho (F2)

| Pieza | Cómo |
|---|---|
| Barras y estado | [Needs.h](../game/include/game/Needs.h), con las cifras en `NeedRules` y `SupplyRules` de `Balance.h`. Cuentan el tiempo real jugado: no corren desconectado, con la nave perdida ni en combate |
| Efecto | el estado de quien manda se suma a las cuatro mejoras de la nave. El sub capitán no tiene estado. El modo de juego solo cambia lo negativo (§13) |
| Comer | **E** ante la barra de un comedor: 8,8 s (4 bocados de 1,2 s y 4 s de bebida). Mientras, se mira pero no se anda. E lo deja y la barra no se llena |
| Dormir | **E** junto a la cama de un camarote: 15 s, con la pantalla fundida a negro. E levanta antes de tiempo |
| «Nave detenida» | sin piloto automático ni burbuja, y en órbita asistida o a menos de 1 km/s; «sin peligro», sin aviso de choque, fuera de la zona de calor y sin sobrecalentamiento |
| Interrupciones | si empieza un combate, la nave se pone en marcha sin nadie a los mandos o se acaban los víveres, se deja de dormir o de comer |
| Avisos | uno en el registro al cruzar cada marca; desde 15 se repite cada 5 min y, a cero, cada 2. En el centro de la pantalla desde 15 |
| Interfaz | las dos barras en la cabecera de la ventana **Capitán** (también plegada), con el estado y los víveres dentro; a pie, en la ventana de arriba a la izquierda |
| Víveres | cada nave gasta con su reloj. Avisa con menos de 3 meses, con menos de 1 y al acabarse |

Todavía sin animaciones: el avatar se queda de pie mientras come o duerme. En creativo los víveres no se gastan.

**Regla provisional:** como el módulo Hábitat no existe, atracar en **cualquier estación propia** repone la reserva entera, sin coste. Sin esto no habría forma de remediar la falta de víveres.

## 5. Entrenamiento

Sesiones de 2 o 3 minutos, como misiones secundarias. Cada una exige habilidad: una sesión fallida da la mitad.

| Valor actual | Puntos por sesión superada |
|---|---|
| Menos de 40 | +4 |
| De 40 a 69 | +2 |
| 70 o más | +1 |

- Cada estadística **puntúa una vez cada 2 h jugadas**. Se puede repetir por gusto, sin puntos.
- **Uso real:** unos 30 min de la actividad (combatir, pilotar, reparar) dan +1. Tenacidad solo sube en el gimnasio.
- **Oxidarse:** −1 punto por cada 3 h sin practicar esa estadística, nunca por debajo de la mitad del máximo alcanzado.

Solo con sesiones, una estadística llega a 30 en unas 16 h jugadas, a 50 en unas 30 h, a 70 en unas 50 h y a 100 en unas 110 h. Las cuatro se pueden entrenar a la vez.

El gimnasio está en el módulo Hábitat (§6): hasta tener la estación de nivel 2 no se puede subir la Tenacidad.

## 6. Instalaciones: el módulo Hábitat

Módulo nuevo de la **estación principal (nivel 2)** para las necesidades básicas.

| Zona | Para qué | Se puede aprovechar |
|---|---|---|
| Residencial | dormir | `apartamento.py` |
| Comedor | comer y beber; reponer suministros | `cafeteria.py` |
| Gimnasio | entrenar la Tenacidad | por modelar |

- En una nave **con** la sala necesaria se hace a bordo. En una **sin** ella hay que volver a la estación de nivel 2.
- Con los interiores actuales, solo el dron carece de comedor (y no lo maneja ningún usuario, regla 22) y ninguna nave tiene gimnasio.
- Cifra inicial: ocupa **1 de los 8 huecos** de la estación y cuesta `0,05 × C` (C = el coste de un carguero normal).

## 7. Suministros

Comer gasta suministros, muy pocos, según **la gente que haya** en la nave o la estación.

| Concepto | Cifra inicial |
|---|---|
| Consumo por persona y mes de juego (30 días) | 55 kg (unos 1,8 kg al día, con envase) |
| Personal de una nave | 1000 (regla 21 de [multijugador.md](multijugador.md)): 55 t al mes |
| Personal de una estación de nivel 2 | 100 por módulo: 5,5 t al mes y módulo |
| Reserva de una nave nueva | 12 meses (660 t) |

- Un mes son 12 h reales de vuelo a escala 60. Las naves lo cuentan con su reloj y las estaciones con el del sistema.
- Los jugadores no gastan aparte: van incluidos en el personal.
- Atracada en una estación con Hábitat, la nave repone su reserva.
- Sin suministros las expendedoras quedan vacías y no se puede llenar la nutrición allí. Los NPC no sufren penalización.

## 8. Trajes y armaduras

Las armaduras y los trajes potenciados mantienen el cuerpo en buen estado **más tiempo**, según su tipo y su clase económica. Mientras se llevan puestos, multiplican la duración de las dos barras y el plazo de oxidación del entrenamiento.

| Tipo | Económica | Media | Alta |
|---|---|---|---|
| Sin traje o chaleco ligero | ×1 | — | — |
| Armadura (asalto) | ×1,10 | ×1,15 | ×1,25 |
| Traje potenciado (exo, vacío) | ×1,25 | ×1,50 | ×2,00 |

- Con un traje potenciado de clase alta, la nutrición dura 8 h y el descanso 12 h.
- La armadura alienígena queda por definir.
- Para tener efecto, la armadura debe ser un **objeto que se consigue y se equipa** en la partida; elegir su aspecto en el editor no basta.

## 9. A pie, escape y planetas

La Tenacidad y el estado forman la condición física. Es siempre la del propio avatar, mande quien mande en la nave.

```
velocidad = 1 + 0,15 × Tenacidad / 100 + estado_velocidad     → de 0,80 a 1,20
aguante   = 1 + 0,25 × Tenacidad / 100 + estado_aguante       → de 0,70 a 1,30
```

| Estado | estado_velocidad | estado_aguante |
|---|---|---|
| Óptimo | +0,05 | +0,05 |
| Normal | 0 | 0 |
| Descuidado | −0,10 | −0,15 |
| Crítico | −0,20 | −0,30 |

- **Escape en cápsulas** (idea pendiente: huir con temporizador cuando la nave cae al 10 % de casco): en cada clase de nave con interior, el recorrido hasta las cápsulas debe caber en el temporizador **a velocidad ×0,80 y sin cometer errores**. Una prueba lo comprueba.
- **Planetas extremos:** la velocidad y el aguante deciden cuánto se corre, cuánto se resiste el viento antes de caer y cuánto se aguanta en una tormenta.
- **Heridas** (más adelante): escapar en cápsula puede dejar heridas que se curan en la enfermería.

## 10. Alucinaciones

Las gobierna el **descanso**. El hambre sola, con la nutrición a 0, debilita y estrecha la vista, sin fantasmas.

| Fase | Cuándo | Qué pasa |
|---|---|---|
| 1. Cansancio | descanso por debajo de 15 | visión borrosa a ratos, parpadeos largos |
| 2. Distorsión | descanso a 0 | la imagen ondula, sonidos y alarmas falsas |
| 3. Alucinaciones | 20 min a 0 | contactos fantasma en el radar, ataques y tripulantes que no existen |
| 4. Psicosis | 40 min a 0 | oleadas fantasma, instrumentos que mienten, mandos con 0,3 s de retraso |

Dormir devuelve todo a la normalidad.

Reglas para que sea justo:

- Los fantasmas **no dañan**, pero la munición y la energía gastadas contra ellos sí se pierden.
- Se pueden **descubrir**: no salen en las pantallas de las cámaras del puente y los compañeros no los ven.
- **Se añaden cosas falsas, nunca se ocultan las reales**: ni enemigos ni alarmas.
- Nunca se dibujan sobre una nave real, para no provocar fuego amigo.
- Un combate contra fantasmas **no cuenta como combate**: las barras siguen corriendo. En un combate real no aparecen fantasmas nuevos.
- Hay una **opción para reducir destellos y distorsión**, que los cambia por un velo fijo y un texto. El resto de la mecánica es igual.

El servidor decide la fase; cada cliente dibuja sus fantasmas.

## 11. Muerte por descuido

Ocurre con **las dos barras a 0 durante 1 h seguida** (colapso). Ignorándolo todo, llega como pronto a las 7 h jugadas. Avisa cuando quedan 30, 10 y 2 minutos. Comer o dormir reinicia la cuenta.

| Modo | Resultado |
|---|---|
| Pacífico | no hay muerte |
| Fácil | desmayo; despierta en la enfermería, sin pérdidas |
| Normal | reaparece en la enfermería; pierde el 10 % de cada estadística |
| Difícil | reaparece en la enfermería; las cuatro estadísticas vuelven a las del comienzo (0) |
| Realista | **muerte definitiva** |

- Reaparece en la enfermería de la nave en la que iba o, si no tiene, en la de su última estación. La nave queda detenida donde estaba. Si hay más gente a bordo, sigue en sus manos.
- Despierta con las dos barras en 60.
- La pérdida se aplica también al máximo alcanzado, para que el suelo de oxidación no la deshaga.

## 12. El cuerpo

La complexión y las barras elegidas en el editor son la base. El cuidado las modifica por encima y **no cambia el aspecto guardado**.

| Rasgo | Cómo cambia |
|---|---|
| Músculo (0 a 100) | sigue a la Tenacidad, como mucho 5 puntos por hora jugada |
| Grasa (0 a 100; empieza en 50) | +5 al comer con la nutrición por encima de 60 sin haber pasado por el gimnasio en 3 h; −5 por sesión de gimnasio; −5 por hora con la nutrición por debajo de 30. Por debajo de 20, demacrado |
| Mirada | sigue al descanso al momento: sobre 50, normal; de 30 a 50, ojeras suaves; menos de 30, ojeras y párpados caídos; a 0, ojos rojos y parpadeo lento |

- El cuerpo cambia en **5 escalones**, para no generar un modelo nuevo a cada momento (`LookKey`).
- El editor tiene barras de **Musculatura** y **Grasa** (formas `musculo_*` y `grasa_*`, mezcladas de forma continua, [AvatarMesh.cpp](../game/src/AvatarMesh.cpp)). **Por decidir:** si el cuidado suma sobre lo que elija el jugador o si esas dos barras solo se eligen al crear el tripulante.
- Faltan la forma demacrada, las ojeras y los párpados caídos, también en las razas híbridas.
- Armaduras, prendas y mochila ya toman las formas del cuerpo al exportar (`exportar_avatar.py`).
- Los cambios **no se pueden ocultar desde un menú**. Solo los tapan ciertas armaduras, por definir; esas no siguen las formas del cuerpo.

## 13. Dificultad, código y fases

| Modo | Penalizaciones en la nave | Penalizaciones a pie | Alucinaciones | Muerte |
|---|---|---|---|---|
| Pacífico | ×0 | ×0 | solo distorsión suave | no |
| Fácil | ×0,5 | ×0,5 | completas | desmayo |
| Normal | ×1 | ×1 | completas | sí |
| Difícil | ×1,5 | ×1 | completas | sí; estadísticas a 0 |
| Realista | ×1,5 | ×1 | completas | definitiva |

Las ventajas son iguales en todos los modos. A pie las penalizaciones no pasan de ×1, para que el escape siga siendo posible.

### Cambios en el código

| Archivo | Cambio |
|---|---|
| `Balance.h` | reglas nuevas con las cifras de este documento |
| `Session.h` / `.cpp` | en `PlayerState`: barras, máximos, cuerpo, fase y traje equipado (las estadísticas ya están); en cada nave: su reserva de suministros (quién manda ya está); el estado del cuerpo va aparte de `AvatarLook` |
| `Stations.h` / `.cpp` | módulo Hábitat de la estación de nivel 2 |
| `SaveGame.cpp` | lo del avatar, en `jugadores/<id>.sav`; lo de la nave, en `mundo.sav`. Como líneas opcionales (así F1): `kSaveVersion` no sube y las partidas anteriores se siguen cargando |
| `Net.cpp` | instantánea con estos datos; cada fase que cambie su forma sube `kProtocolVersion` (F1: 6; F2: 7) |
| `GameHud.cpp` | barras, avisos, ficha y opción de accesibilidad |
| `GameLayer*.cpp` | distorsión y fantasmas |
| `OnFoot.cpp` | velocidad y aguante |
| `AvatarMesh.cpp` y modelos | formas graduales y nuevas |
| `construir_interior.py` | gimnasio y puntos de entrega |
| `main.cpp` o `Console.cpp`, y [pruebas.md](pruebas.md) | órdenes para fijar barras y estadísticas |

### Fases

| Fase | Contenido | Se da por buena cuando |
|---|---|---|
| F1 (**hecha**) | Ficha de cuatro estadísticas, su efecto en la nave (avatar y sub capitanes) y cesión del mando | las pruebas comprueban los multiplicadores y la cesión |
| F2 (**hecha**) | Nutrición y descanso, comer y dormir a bordo (sin animaciones), suministros, avisos, guardado y red | las pruebas cubren la tabla de tiempos y el consumo, y una captura enseña las barras |
| F3 | Alucinaciones, accesibilidad y muerte | cada fase se fuerza por consola y se ve en una captura |
| F4 | Circuito de vuelo, el primer entrenamiento | jugándolo resulta divertido; si no, se rediseña antes de hacer los demás |
| F5 | Módulo Hábitat con gimnasio, resto de entrenamientos y cambios del cuerpo. **Necesita la estación de nivel 2** | capturas del módulo y del cuerpo en los 5 escalones |
| F6 | Trajes y armaduras equipables | las pruebas cubren los multiplicadores |
| F7 | Escape y planetas | cuando existan esos sistemas |

Las animaciones de comer siguen [su plan](plan_avatar_comer.md) y pueden avanzar a la vez.

## 14. Decisiones

### Tomadas (2026-11-29)

1. En **Realista** la muerte por descuido es definitiva; en **Difícil** las estadísticas vuelven a las del comienzo.
2. Manda el avatar del **dueño**, que puede ceder el mando a un sub capitán NPC o a otro jugador.
3. Un avatar nuevo es **peor** que un sub capitán medio.
4. Las naves sin las salas necesarias obligan a volver a la **estación de nivel 2**, que tendrá un módulo de zonas residenciales, gimnasios y comedores. Los trajes alargan el buen estado según tipo y clase económica.
5. La comida gasta **muy pocos suministros** al mes, según el personal.
6. Los cambios del cuerpo **solo** los ocultan ciertas armaduras.
7. **Óptimo se queda en +5 %**, aunque un avatar nuevo bien cuidado supere por poco al sub capitán medio.

### Por decidir

1. **Naves pequeñas:** hoy la corveta y las mayores tienen comedor y camarote. ¿Se quedan así, o alguna los pierde? Si la nave inicial los perdiera, un jugador sin estación de nivel 2 no tendría dónde comer ni dormir.
2. **Gimnasio a bordo:** ¿las naves grandes tendrán uno?
3. **Esquivar penalizaciones:** un dueño descuidado puede ceder el mando a un NPC y librar a la nave de su penalización. ¿Se acepta?
4. **Origen de los suministros:** ¿los produce el Hábitat, se fabrican con materiales o se compran?
5. **Armaduras:** cuáles ocultan el cuerpo, qué efecto tiene la alienígena y cómo se consigue cada clase económica.
