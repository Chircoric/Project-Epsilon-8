# Plan: avatar del jugador y animaciones de comer

Comer y beber pasa a ser una mecánica del juego: el jugador tiene que alimentarse e hidratarse y descansar o
cuidarse, o sufre penalizaciones. Por eso la cafetería ya no tiene nada servido: las tazas, el café del
portafiltro y las raciones las saca el juego al pedirlas (vacíos `expendedora_*_entrega` y piezas `*_arriba`
de los dispensadores). Este documento solo planifica los modelos y las animaciones. La mecánica de necesidades
y penalizaciones está en [diseno-mantenimiento-avatar.md](diseno-mantenimiento-avatar.md).

Todo es obra propia (CC BY-SA 4.0, con su `LICENCIA*.txt`), modelado con scripts AGPL en Blender, sin
`generate_3d` ni recursos de terceros que no sean CC0.

## Fase 0: decisiones antes de modelar

| Pregunta | Propuesta inicial |
|---|---|
| Estilo | El del interior: formas suaves y acolchadas, realista pero sin hiperdetalle |
| Densidad | Unos 15 000 triángulos el cuerpo base; cabeza aparte, con unos 6 000 |
| Esqueleto | Uno común para todos: unos 60 huesos de cuerpo y 30 de mano; cara con huesos de mandíbula, labios, párpados, cejas y lengua |
| Formato | glTF 2.0 (`.glb`) con piel y animaciones, como los modelos actuales del juego |
| Escena | Una escena aparte en el mismo Blender (`avatar`), sin tocar la de los interiores |
| Motor | Hace falta piel en el motor (huesos por vértice y matrices en el sombreador), mezcla de animaciones y cinemática inversa (IK) de mano. Si aún no existe, es la primera tarea de código |

## Fase 1: modelo base del jugador

1. **Malla base neutra** (`avatar_base.py`): cuerpo humano con topología en bucles alrededor de las
   articulaciones, la boca y los ojos, para que deforme bien al masticar y doblar codos y dedos.
2. **Género aparente y proporciones** como shape keys sobre esa misma malla: masculino/femenino, altura,
   complexión, musculatura y peso. Así todas las variantes comparten esqueleto y animaciones.
3. **Piezas intercambiables** con los mismos pesos de piel: cabeza, manos, pies y extras híbridos (orejas,
   hocico, cola, pelaje y garras), según lo acordado para los avatares (modulares, humanos e híbridos). Cada extra que cambie la boca (hocico) tiene
   que traer su propia variante de la animación de masticar.
4. **Ropa de a bordo**: mono de tripulante con las mismas piezas y pesos y algo de holgura (sin simulación de
   tela).
5. **Esqueleto y pesado** (`avatar_rig.py`): huesos de deformación y un rig de control aparte con IK de
   brazos y piernas y controles de dedos y cara. Solo los huesos de deformación se exportan.
6. **Primera persona**: brazos y manos con el mismo esqueleto pero sin cabeza, con una cámara colocada en los
   ojos. Comer se verá sobre todo desde aquí.
7. **Prueba en el motor**: exportar, cargar en Nebulosa, ver la piel en una pose fija y medir FPS sin vsync.

## Fase 2: objetos de comer

Los que ya existen sirven de base (`raciones.py`, las tazas y los cubiertos del dispensador). Les falta lo
necesario para cogerlos y para animarlos:

- **Punto de agarre** (un vacío `agarre_mano`) en cada objeto: lata, sobre, taza, vaso, plato, tenedor,
  cuchillo y cuchara. Ahí se ancla la mano con IK.
- **Estados** como objetos o shape keys: lata cerrada y abierta (anilla), sobre entero y rasgado, taza llena
  y vacía, ración llena, a medias y vacía, y un bocado en el cubierto.
- **Un objeto de comida genérico por ración** (masa en el plato y bocados) para no modelar cada menú. El
  color sale de `MENUS_RACION`.

## Fase 3: animaciones

Cada acción se hace por partes enlazables, para que el juego pueda interrumpirla (por ejemplo, si salta una
alarma) y elegir la parte según el objeto:

| Acción | Partes |
|---|---|
| Pedir en la expendedora | teclear, esperar, coger de la bandeja |
| Abrir | tirar de la anilla de la lata, rasgar el sobre |
| Comer con cubierto | acercar a la boca, morder, masticar (en bucle), tragar, volver a cargar |
| Comer con la mano | coger, morder, masticar, tragar |
| Beber | levantar la taza o el vaso, sorbo (en bucle), bajar |
| Sentarse | sentarse en el banco y levantarse (las mesas del comedor ya existen) |
| Devolver | dejar los trastes en la boca de devolución |
| Reacciones | quemarse con el café, comida que no gusta, saciado, hambre |

- **Cara**: masticar y tragar con mandíbula y labios, parpadeo, y gestos de gusto y disgusto. Cada híbrido
  con hocico tiene su propia versión de la mandíbula.
- **Tercera persona**: el cuerpo entero sentado o de pie; las manos van por IK a los puntos de agarre.
- **Primera persona**: solo brazos y objeto, con la cámara bajando un poco al acercar la comida a la boca.
- **Duración inicial** (para probar y ajustar): unos 1,2 s por bocado, de 3 a 5 bocados por ración y
  4 s por bebida.
- Hechas a mano en Blender con keyframes sobre el rig de control y horneadas al esqueleto de deformación al
  exportar. Sin captura de movimiento de terceros.

## Fase 4: integración

1. Cargar en el motor la piel y las animaciones, con mezcla entre ellas (unos 0,2 s) e IK de mano al punto de
   agarre.
2. Interacción: mirar la expendedora, teclear el menú, que salga la ración por la banda, cogerla, sentarse y
   comer. Hace falta que la expendedora anime la banda y la cortina de plomo.
3. Sonido propio sintetizado: anilla, rasgado, masticar, sorber y dejar la bandeja.
4. Pruebas sin manos: una orden de consola para lanzar cada animación y capturas en primera y tercera
   persona.

## Orden propuesto

1. Fase 0, decidir.
2. Piel en el motor, si falta.
3. Malla base y rig.
4. Primera persona.
5. Objetos con agarre.
6. Animación de beber (la más sencilla, para validar toda la cadena).
7. Resto de animaciones.
8. Variantes de género e híbridos.
9. Integración y mecánica.
