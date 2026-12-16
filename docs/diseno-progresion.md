# Diseño: progresión por tecnología, especies y grupos económicos

Cómo mejora el jugador sus naves y su tecnología. Lo que está en el apartado 1 lo decidió el usuario el 16 de diciembre de 2026; su texto original va al final, en el apartado 7. Todo lo demás es **propuesta** para discutir: las estructuras, los nombres nuevos y las cifras marcadas «(propuesta)» no son decisiones suyas. Las cifras de juego, cuando las haya, vivirán en [Balance.h](../game/include/game/Balance.h).

Relacionado: [diseno-combate.md](diseno-combate.md) (economía de elementos, planos y clases de nave), [multijugador.md](multijugador.md) (facción reguladora y fama), las fichas de [naves](naves/) y, en la rama `ccr-9bef205f-t5gqfm`, `docs/ia-enemiga.md` (reglas sobre jefes y memoria de la raza).

## 1. Lo decidido

### Tres caminos de tecnología

| Camino | Qué da | Qué pide |
|---|---|---|
| **Humano** | Naves y tecnologías de diseño humano | Solo **investigación en un módulo de estación**, que produce los **planos**, y **materiales** |
| **Alienígena** | Naves y tecnologías con **mejores estadísticas que las humanas**, pero **enfocadas en un ámbito concreto**, descuidando un poco las demás | **Piezas de tecnología** que se investigan, **materiales minables** y **materiales que sueltan las estructuras anómalas y los navíos destruidos de esa especie** |
| **Hostil** | La única facción **superior en todo en combate** | Su tecnología **solo se consigue destruyendo sus naves**. La tecnología **relevante** exige vencer **jefes o minijefes**: naves de categoría alta para su tipo de flota |

### Dos ejes en las facciones alienígenas

- **La especie decide el enfoque**: en qué estadísticas destaca su tecnología y cuáles descuida.
- **El grupo económico decide el nivel**: cuánto valen esas estadísticas.

Así, dos naves de la misma especie y de grupos económicos distintos tienen el mismo perfil y distinta fuerza; dos del mismo grupo y de especies distintas tienen la misma fuerza repartida de otra manera.

## 2. Qué hay ya en el código

Revisado en `main` (fbaf257, 9-12-2026) y en `trabajo-pc2` (61285f7, 12-12-2026).

| Pieza del diseño | Qué existe | Dónde | Qué falta |
|---|---|---|---|
| Planos humanos | Sí, para las armas. Un plano por tipo y tamaño (10 en total), se «fabrica» atracada en la origami con energía y metal, sin tiempo de espera | `Session.cpp`, `FabricateBlueprint`; `Armament.h`; `ArmamentRules` | Que sea **investigación** (con tiempo) en un **módulo**; planos de naves enteras y de motores, escudos o sensores |
| Módulo de estación para investigar | No. La origami no es modular; el plan de la estación de nivel 2 prevé 8 huecos (colector, antimateria, depósito, cuchara, acelerador, hábitat), sin laboratorio | [plan-estacion-nivel-2.md](plan-estacion-nivel-2.md) | El módulo de investigación y dónde va |
| Materiales humanos | Sí. A granel (metal, silicato, hielo, gas, materia estelar) y 118 elementos por número atómico, con extracción selectiva por los drones | `Economy.h` (`Inventory`, `ElementStock`) | Nada para lo humano; las recetas de cada pieza (la de las armas ya pide W, Re, Co, Nb…) |
| Construir naves | No. La origami recibe metal y silicato «para construir naves», pero no construye nada | README, «Estaciones» | Todo: astillero, receta por clase y variante, segunda nave del jugador |
| Especies alienígenas | No. Hay **una sola especie** hostil (`SpeciesState`: alerta por sistema, rendición y revancha) y neutrales genéricas. Los Unicornios solo aparecen como dueños del Campo de Amor | `Anomalies.h`, `Defense.h` | Lista de especies, su perfil y a qué bando pertenece cada una |
| Grupos económicos | No existen | — | Todo |
| Estadísticas de naves alienígenas | Salen de la clase y la variante (`kShipClasses`: casco, escudo, velocidad, huecos) y de `boost` tras una revancha | `Balance.h` | Un multiplicador por especie (enfoque) y otro por grupo (nivel) |
| Botín al destruir | Solo metal: 12 kt una nave, 90 kt una estación, sea cual sea | `Session.cpp`, `DamageAnomaly`; `AnomalyRules::shipLoot` | Botín por especie, clase y nivel: materiales de especie, piezas de tecnología, componentes hostiles |
| Estructuras | Las abandonadas guardan un emisor de energía negativa (2 h de extracción) y no se pueden destruir. No tienen especie | `Anomalies.h` (`Derelict`) | Estructuras de cada especie que suelten materiales y piezas |
| Jefes | La capital suprema y el planeta coraza son jefes finales; destruirlos causa la rendición temporal | `Anomalies.cpp`, [diseno-combate.md](diseno-combate.md) §4 | Minijefes y jefes por tipo de flota, y que suelten la tecnología hostil relevante |
| Niveles de la nave | Escáner, armas, blindaje, maniobra, computador, escudos y refrigerantes tienen nivel, pero **solo suben por consola** (`nivel`) | `Ship.h`; README, «Falta por decidir» 1 y 3 | Este documento es la propuesta para que suban jugando |

Lo que **no** toca este documento: la ficha del capitán (sube con entrenamientos, [diseno-mantenimiento-avatar.md](diseno-mantenimiento-avatar.md)) y las razas del avatar, que son tripulantes y no facciones.

## 3. Propuesta: cómo se combinan especie y grupo

Todo este apartado es propuesta. Las cifras son de ejemplo, para ver la forma.

### 3.1 Las estadísticas que cuentan

Se propone repartir la tecnología en **ámbitos**, cada uno con las estadísticas que ya existen en el juego:

| Ámbito | Estadísticas de hoy |
|---|---|
| Ataque | Daño y recarga de las armas, alcance |
| Defensa | Casco por zonas, aguante de las zonas, escudos |
| Movilidad | Velocidad de impulso, aceleración, giro, curvatura |
| Sensores | Alcance del escáner y del eco, puntería del computador |
| Industria | Minería de los drones, bodega, antimateria |

### 3.2 Especie: el reparto

Cada especie tiene un **perfil**: un multiplicador por ámbito. Su ámbito fuerte sube mucho, alguno baja un poco, y el resto queda cerca de lo humano. Ejemplo (propuesta):

| Especie de ejemplo | Ataque | Defensa | Movilidad | Sensores | Industria |
|---|---:|---:|---:|---:|---:|
| Humana (referencia) | ×1 | ×1 | ×1 | ×1 | ×1 |
| Especie A, de asalto | ×1,6 | ×0,9 | ×1,1 | ×1 | ×0,9 |
| Especie B, de coraza | ×0,9 | ×1,7 | ×0,85 | ×1 | ×1 |
| Especie C, exploradora | ×0,9 | ×0,9 | ×1,5 | ×1,5 | ×1 |
| Especie D, industrial | ×0,85 | ×1,1 | ×1 | ×1 | ×1,8 |

La regla que se propone: **la media del perfil queda por encima de 1** (por eso es «mejor que la humana») pero **cada especie tiene al menos un ámbito por debajo o igual a 1** (lo que «descuida»). Hay que decidir si lo descuidado puede quedar por debajo de lo humano (decisión 3).

### 3.3 Grupo económico: el nivel

Cada grupo económico tiene un **nivel** que multiplica el perfil entero de su especie. Ejemplo (propuesta), con cinco grupos:

| Grupo de ejemplo | Nivel |
|---|---:|
| Colonos | ×0,8 |
| Gremio menor | ×1 |
| Consorcio | ×1,25 |
| Corporación | ×1,5 |
| Hegemonía | ×2 |

La estadística final de una pieza alienígena sería: **base humana × perfil de la especie × nivel del grupo**. Una pieza de la especie B del grupo Corporación daría ×1,7 × 1,5 = ×2,55 en defensa y ×0,85 × 1,5 = ×1,28 en movilidad.

Encaja con lo que hay: las clases de `kShipClasses` siguen diciendo el tamaño y los huecos, y especie y grupo solo multiplican. El grupo también podría decidir **qué clases de nave tiene** (los colonos, hasta fragata; la hegemonía, hasta capital), lo que lo ata a las flotillas por nivel que ya existen (`kFleetClass`).

### 3.4 La facción hostil

Por encima de todo en combate: **ataque, defensa, movilidad y sensores por encima de cualquier especie del mismo nivel**. Se propone que su perfil no tenga ámbito débil en combate y que su punto flaco, si tiene alguno, esté en industria. Hoy la especie hostil es la que tiene alerta, flotas, estaciones de seis niveles, rendición y revancha; todo eso se queda.

## 4. Propuesta: qué pide cada cosa

### 4.1 Humano

1. **Investigar** el plano en el módulo de investigación de una estación propia: pide energía y tiempo (propuesta: de minutos a horas simuladas según la pieza; hoy es instantáneo).
2. **Fabricar** con materiales: metal y silicato a granel con la masa real de la pieza, y elementos escasos de la tabla, como ya pide el armamento ([diseno-combate.md](diseno-combate.md) §1).

No hace falta nada de los alienígenas. Es el camino seguro y el más débil.

### 4.2 Alienígena

1. **Conseguir una pieza de tecnología** de esa especie. Sale de sus estructuras anómalas y de sus navíos destruidos (§5).
2. **Investigarla**: la pieza, estudiada en el módulo de investigación, da el **plano alienígena** de esa especie. Encaja con lo que ya pedía [diseno-combate.md](diseno-combate.md): «un plano alienígena, único por diseño, de estructuras y restos».
3. **Fabricar** con **materiales minables** (a granel y elementos, también los de Z ≥ 95 del acelerador) y con **materiales de esa especie**, que solo sueltan sus estructuras y sus navíos.

Se propone que el nivel de la pieza fabricada sea el del **grupo económico del que salió la pieza investigada**: piezas de una corporación dan planos de corporación. Así el grupo económico también marca la dificultad de conseguirla (decisión 5).

### 4.3 Hostil

1. **Destruir naves hostiles**: sueltan **componentes hostiles** de su clase.
2. Las tecnologías **menores** (propuesta: mejoras de nivel de armas, escudos o computador) se investigan con los componentes de naves corrientes.
3. Las tecnologías **relevantes** (propuesta: armas pesadas propias, escudos superiores, motores) piden un **componente de jefe o minijefe**.

Propuesta de jefes por tipo de flota, apoyada en las clases y variantes que ya existen:

| Rango | Qué nave es | Ejemplo |
|---|---|---|
| Minijefe | La variante **pesada** de la clase más alta de una flotilla | En una flotilla de cruceros, un crucero pesado |
| Jefe | Una clase **por encima** de su flotilla, o la nave insignia de una estación de nivel 4 o 5 | Un acorazado al mando de destructores |
| Jefe final | Ya existen: capital suprema y planeta coraza | — |

`docs/ia-enemiga.md` (rama `ccr-9bef205f-t5gqfm`) pide que los jefes con nombre sean **fijos y escritos a mano** y que ningún enemigo suba de rango por derrotar al jugador. Esta propuesta lo cumple: el rango sale de la clase y la variante, no de lo que haya pasado en combate.

## 5. Propuesta: de dónde sale cada cosa

| Fuente | Qué suelta | Qué hay hoy |
|---|---|---|
| Asteroides y planetas (drones) | Materiales minables y elementos | Ya funciona |
| Estructuras anómalas de una especie | Materiales de la especie y piezas de tecnología; sacarlas lleva tiempo, como el emisor | Solo las abandonadas, sin especie, con un emisor |
| Navío destruido de una especie | Materiales de la especie según su clase; a veces una pieza de tecnología | Solo metal (12 kt) |
| Estación destruida de una especie | Más materiales y más probabilidad de pieza, según su nivel (1 a 6) | Solo metal (90 kt) |
| Nave hostil corriente | Componentes hostiles de su clase | Solo metal |
| Minijefe y jefe hostil | El componente que abre la tecnología relevante | No existen |

**Para que sea dinámico** (el objetivo de esta etapa): cada camino lleva a un sitio distinto del mapa. El humano lleva a minar y volver a la estación; el alienígena, a buscar las estructuras y las naves de la especie que interesa, con el escáner; el hostil, al combate y a cazar jefes. El jugador elige especie según el ámbito que quiere mejorar, y eso da un motivo para explorar sistemas nuevos en vez de repetir el mismo. Si los neutrales se pueden atacar para sacar sus piezas, eso sube la alerta y los vuelve hostiles, así que también hay un precio (decisión 6).

## 6. Decisiones abiertas

1. **¿Qué especies hay y cuántas?** ¿Los Unicornios son una de ellas? ¿Cada especie es neutral u hostil, o una especie puede tener grupos de los dos bandos?
2. **La facción hostil, ¿es una especie con sus grupos económicos, o está aparte de ese sistema?** El texto dice que es la única superior en todo en combate; falta saber si dentro de ella también hay grupos más fuertes y más débiles.
3. **Lo que una especie «descuida», ¿puede quedar por debajo de lo humano**, o solo mejora menos?
4. **¿Qué ámbitos cuentan?** Los cinco del apartado 3.1 son una propuesta.
5. **¿El nivel de lo fabricado lo decide el grupo de la pieza investigada**, o el jugador elige el nivel pagando más materiales?
6. **¿Se puede sacar tecnología de los neutrales** atacándolos, o solo de sus estructuras? Hoy atacar una neutral la vuelve hostil.
7. **«Estructuras anómalas»:** ¿son las estructuras abandonadas de hoy (con emisor) a las que se les da especie, o una clase nueva, propia de cada especie?
8. **¿Comercio?** README, «Falta por decidir» 3, deja abierto comerciar con los neutrales: podría ser otra forma de conseguir piezas o materiales de especie.
9. **¿Dónde va el módulo de investigación?** En la estación de nivel 2 (8 huecos, aún sin hacer) o en la origami (que hoy fabrica los planos).
10. **¿Las naves enteras alienígenas se construyen** con su plano, o solo los módulos y armas? ¿Se pueden mezclar piezas de varias especies en una nave?

## 7. Texto original del usuario (16-12-2026)

> En el caso de la progresión, tengo planeado que las mejoras tengan varios matices, las naves o tecnologías humanas no ocupan más que investigación en un módulo de estación (para hacer planos) y materiales.
>
> En el caso de naves y tecnologías alienígenas, estas tienen mejores estadísticas que las humanas pero enfocadas a un ámbito en específico y descuidando un poco otras estadísticas. La única facción superior en todo en combate es la hostil. Las tecnologías y naves alienígenas reuqieren piezas de tecnología que se investigan y materiales que sueltan las estructuras anonalas y los navios destruidos de estas. La tecnología de las naves hostiles solo se consigue destruyendo estas, siendo que las tecnologías relevantes requieren de vencer jefes o minijefes que son naves de altas categorías para su tipo de flota.
>
> Algo importante es recordar que hay especies que determinan el tipo de focalización de stats y los grupos económicos que son los que determinan el nivel de stats.
>
> Las naves de tecnologías alienígenas también requieren materiales minables y materiales que ofrecen estructuras o navios destruidos de dichas esoecies.
