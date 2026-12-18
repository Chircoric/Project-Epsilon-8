# 08 · Capital suprema humana

Ficha de la última clase de la familia (ver `00-familia-humana.md`, `07-capital.md` y `docs/plan-naves-humanas.md`). Las cifras son **propuestas iniciales para probar**; lo que ya existe en el código se cita con su archivo. Hereda todo lo decidido: tres cascos por clase, camarotes solo en el anillo, recorrido al anillo por clase, extra `base`, persianas, torretas pequeñas propias, interior por distritos con recorrido de servicio y carro, puentes secundarios navegables, lanzamiento a pie desde la sala de pilotos y botín de bodega suelta. Es la nave más grande del juego: casi una ciudad, y la que más depende de instanciar y de repartir por script.

## 1. Papel en el juego

- **Ciudad-nave de una facción o de un gremio:** el buque más grande que existe; mueve una población, no solo una tripulación. Su fuerza es la **resistencia** (casco y escudo enormes) y la logística, no la maniobra (la más lenta de la familia).
- **Jugador:** puede llevarla como nave propia (decidido el 2026-12-09 para capitales y supercargueros). Es «clase carguero o superior» para el tope de **dos naves desplegadas** y para la penalización de flota. En la práctica, un jugador o un gremio llega a una capital suprema al final de la progresión.
- **Bodega:** normal **9 000 000 kt** (3000 kt × casco 3000). Ligera 6 000 000 kt; pesada 13 500 000 kt.
- **Volumen económico:** 600 (frente a 15 del carguero normal, que es C): unos **40 C** (a decidir con el coste de nave).
- **Sin forma minera** (la tabla de mineras termina en el supercarguero).
- **NPC:** buque insignia de la flotilla de nivel 6 o nodriza de facción (pregunta 3).
- Tripulación en Internet: **30 o más**; la nave admite muchas más personas en LAN, sin tope.

## 2. Cifras (`kShipClasses`, `Balance.h`)

| | Ligera | Normal | Pesada |
|---|---|---|---|
| Eslora | 90 km | 120 km | 170 km |
| Casco (UF) | 2000 | 3000 | 4500 |
| Escudo (UF) | 2500 | 4000 | 6500 |
| Velocidad | 60 km/s | 50 km/s | 40 km/s |
| Huecos de armas | 450 | 600 | 800 |
| Armas pesadas | no | sí | sí |
| Defensa puntual (huecos × 5) | 2250 | 3000 | 4000 |
| Bodega | 6 000 000 kt | 9 000 000 kt | 13 500 000 kt |

- **Railgun espinal permitido**; en la pesada, dos bocas paralelas, como la capital.
- El escudo supera al casco con holgura: se destruye por el casco, pero nunca de un par de golpes.

## 3. Silueta y referencias

**Idea:** una **ciudad-arca**: un cilindro central colosal rodeado de **cuatro anillos habitables**, coronado por una gran **aguja de mando**. Frente al portaaviones-daga de la capital, es **simétrica y vertical**: una torre apilada en niveles que se lee a distancia como un «chapitel» con cuatro coronas.

Proporciones propuestas para la normal (120 km, origen a media eslora):

| Parte | Medida | Notas |
|---|---|---|
| Aguja de mando | 6 km de alto y 1 km de ancho, en la proa, con el ventanal de **200 m** y persianas de acero | El puente es la cima |
| Casco central | Cilindro de 90 km y 8 km de diámetro, con **terrazas** blindadas | Escalonado en 12 niveles |
| Cuerpo de bodegas | **6 bloques** de 600 módulos cada uno, en torno al cilindro, tres por banda | Compuertas en la cara exterior |
| Hangares | Dos «muelles-pórtico» en la mitad del casco | Alojan las escoltas |
| Anillos | **Cuatro anillos de 26 km de radio** (dos pares contrarrotatorios), con 24 pares de radios en V y ocho puentes de acceso | Vuelta cada 330 s (1 g); el apartamento A va en uno |
| Núcleo | Reactor de 6 km y motor central | |
| Góndolas | 4, con **tres motores cada una**, más el central: **13 motores** | Motores enormes en abanico |
| Radiadores | Doce alas en dos coronas a popa | |
| Escudo y emisor | Gran escudo cerámico en la proa, bajo la aguja | |

**Qué la distingue:** de la capital, la **verticalidad** y los **cuatro anillos**; del supercarguero, el casco **continuo y escalonado** en lugar de una rejilla.

Referencias (inspiración, no entran al repositorio): arcas generacionales y habitats cilíndricos de la ciencia ficción.

## 4. Variantes

**Tres cascos distintos** (`capital_suprema_ligera.gltf`, `capital_suprema.gltf`, `capital_suprema_pesada.gltf`), con un solo guion y una tabla de parámetros.

- **Ligera (90 km):** tres terrazas menos, **dos anillos** en lugar de cuatro, sin armas pesadas; 450 anclajes.
- **Normal (120 km):** la descrita; 600 anclajes; referencia de la clase.
- **Pesada (170 km):** doble blindaje, dos bocas espinales, terrazas con baterías; 800 anclajes.
- **Base de las torretas:** ligera 0 de 450; normal **90 de 600**; pesada **150 de 800**.

## 5. Zonas del casco

Las **15 zonas**, todas con pieza:

| Zona | En la capital suprema |
|---|---|
| Proa | Escudo cerámico y emisor |
| Puente | La aguja de mando. **Roja: apaga la nave** |
| Bodegas 1 a 3 / 4 a 6 | Bloques de babor / estribor |
| Anillo de curvatura | Los cuatro rotores |
| Góndolas | Los motores laterales |
| Radiadores | Las coronas de popa |
| Espina | El casco central y el recorrido de servicio. **Roja: apaga la nave** |
| Núcleo | Reactor y motor central. **Roja: estalla** |

Es difícil de apagar: el casco central es el más grueso de la familia y el puente está en una aguja separada, con **puentes secundarios** de reserva (§8).

## 6. Anclajes del modelo

- **`hp_torreta_N`:** N = 450, 600 o 800, por script sobre las terrazas, la aguja y los pórticos, con el extra `base`. Las **torretas pequeñas** son la inmensa mayoría; las de base pesada, las grandes.
- **Bases pesadas** (propuesta del 2026-12-17, `estadisticas-naves-humanas.pdf`, apartado 6): ligera 0 de 450; normal **150 de 600**; pesada **200 de 800**, una cuarta parte.
- **`hp_hangar_N`:** los hangares de escoltas (propuesta: 40 en la normal; pregunta 2).
- `atraque`: gran puerto ventral. **Muelles de carga** (`atraque_carga_N`) en los seis bloques.
- Cañón espinal: una boca en la proa de la aguja (dos en la pesada).
- `…_escape`: las rejillas de los 13 motores.

## 7. Interior (por distritos)

Hereda el esquema de la capital con una escala más grande:

- **Distrito de mando** (la aguja): puente principal, ingeniería de mando, comedor, enfermería, armería, zona recreativa con jardines, reposo temporal. 12 tramos de 12 m.
- **Puentes secundarios navegables** (decidido el 2026-12-09): artillería, hangares, ingeniería y, nuevo en esta clase, **logística y población** (administración de la ciudad). Cuatro en total.
- **Recorrido de servicio:** un pasillo de 90 km con relevos cada 500 m, recorrido por el **carro automático** (hereda del supercarguero y la capital), con **estaciones de intercambio** a un tercio y a dos tercios del casco.
- **Distritos de hangar (×2), de estiba (×6)** y, nuevo, **distrito de población:** un anillo de **mercado y zona común** con cafetería, jardines, sala de reuniones y un gran invernadero de bambú. Sin generación de NPC: personal fijo de mantenimiento.
- **Enfermerías:** 3 en el distrito de mando, 1 por distrito de hangar y por relevo mayor (14).
- **Cápsulas:** **48 de 2 plazas**, en doce grupos de 4.
- **Anillos (R 26 km):** el anillo del apartamento A tiene además **59 camarotes** repartidos en cuatro galerías. **Ocho ascensores**.
- **Techo:** 3,2 + 0,5 × 9 = **7,7 m** (tope 8 m). **Recorrido al anillo:** por clase, piso de arriba a `up(4,4) + 0,12` ≈ 7,6 m, con escalera final (como el supercarguero y la capital).
- **Escape:** el temporizador ×0,80 alcanza el grupo de cápsulas más cercano; desde cada puente secundario, también (una prueba lo mide).
- Resto del casco, de mantenimiento: puertas bloqueadas.

## 8. Puente

- **Principal:** **200 m** de ancho, 30 m de fondo, techo de 7,7 m, **anfiteatro hexagonal de ocho gradas**; niveles: ligera 4, normal 5, pesada 6 (más niveles cuanto más peso).
- **Persianas de acero** en el ventanal. Puestos de la inicial más **treinta**, con NPC que se releva con E; **puesto de carga** y **mapa táctico**.
- **Cuatro puentes secundarios** (artillería, hangares, ingeniería, logística y población): 50 m de ancho, un nivel, mismo estilo.
- Parten de `puente.blend`: ensanchar, añadir niveles y reducir para los secundarios.

## 9. Plan de modelado

Carpeta `assets/modelos/capital_suprema/` con `LEEME.md` y guion `construir_capital_suprema.py`.

1. Casco central en terrazas (12 niveles instanciados).
2. Aguja de mando, ventanal y escudo.
3. Seis bloques de bodega (módulos instanciados).
4. Dos muelles-pórtico de hangar.
5. **Cuatro anillos** (R 26 km), 24 radios y ocho puentes de acceso.
6. Núcleo, 13 motores, góndolas y radiadores.
7. **Reparto de torretas por script** (450/600/800, extra `base`) y puerto de atraque.
8. Variantes con el mismo guion (ligera con dos anillos; pesada con dos bocas).
9. Interior: distritos, relevos, carro, cuatro puentes secundarios y el principal.

**Presupuesto de triángulos:** no más de 4 veces `nave.gltf` (a medir). **Todo lo repetido, instanciado**; esta nave no puede ser una malla única de millones de triángulos.

**Pruebas y capturas:**
- Eslora 120 000 m ±2 %; 15 zonas con pieza; 450/600/800 anclajes; 40 hangares.
- Recorrido: puente → carro hasta un relevo → puente de logística → ascensor al anillo; a ×0,80 hasta una cápsula.
- Capturas desde proa, popa, perfil y planta; la aguja de mando; un muelle de hangar; los cuatro anillos; los cuatro puentes secundarios.

## 10. Cambios en el código

- Los de las fichas anteriores (modelos por clase y variante, puente y recorrido por clase, `MakeShipDeck`, el extra `base`, persianas, botín de bodega, interior por distritos y carro, puentes secundarios, hangares de escoltas, doble espinal).
- **Cuatro anillos:** hoy el juego supone **dos** anillos contrarrotatorios; hay que generalizar a N (`ApartmentView`, `Ship`, rotación y par).
- **Distrito de población:** un interior grande de uso común, sin NPC residentes; ligado a cafetería y jardines.
- **Escala numérica:** una nave de 120 km (más que el radio de algunos sistemas) necesita comprobar la precisión flotante del origen, el culling y la luz; ver `Units.h` y el trabajo de escala de `RenderView`.
- `kFleetClass` (nivel 6) y `multijugador.md`: personas, coste y volumen.
- Pruebas: zonas, anclajes, bodega por variante (6 000 000, 9 000 000, 13 500 000 kt), recorrido y escape.

## 11. Preguntas abiertas

1. ~~Anillos.~~ **Decidido (2026-12-09): cuatro en la normal y la pesada, dos en la ligera.** Hay que generalizar el código de dos anillos a N.
2. ~~Hangares de escoltas.~~ **Decidido (2026-12-09): 40 en la normal, 24 en la ligera y 56 en la pesada** (cifras a probar).
3. ~~NPC.~~ **Decidido (2026-12-09): nodriza NPC de nivel 6, y además puede haber una por grupo o facción, de coste extremadamente alto** (el coste exacto se decide al implementar el coste de nave; ver `multijugador.md`, regla del gremio).
4. ~~Distrito de población.~~ **Decidido (2026-12-09): zona común con mercado**, cafetería, jardines y sala de reuniones abiertos a todos.
5. ~~Precisión numérica.~~ **Decidido (2026-12-09): escenas nave a nave por ahora**: la capital suprema se limita a espacio abierto, sin planetas en el mismo render, hasta resolver origen flotante y culling.
