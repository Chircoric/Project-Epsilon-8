---
name: heliosfera-y-color-planetas
description: "Diseño (2026-11-22) de heliosfera como burbuja en la nebulosa y color de planetas como indicador de elementos minables; documentado, sin implementar"
metadata:
  node_type: memory
  type: project
  originSessionId: 177fbddd-adb6-43d4-8f9e-ff96069e5cc3
  modified: 2026-11-29T22:50:20.205Z
---

Documento: `EpsilonEngine/docs/diseno-heliosfera-color.md` (creado 2026-11-22, nada implementado).

- Heliosfera: radio R = √(Ṁ·v / 4πP_ext), estático (no Weaver). Sol a 10⁴ K·cm⁻³ da 109 UA. Una estrella tipo Sol en nebulosa densa solo protege 1–10 UA; las O/B protegen sistemas enteros. Aísla materia, no luz.
- Color: se deriva de los mismos números que la minería (`AllElementsOf`). Dos capas: tono base (Materials) y manchas de veta (peso = log10(f)/log10(30), con umbral por elemento). Familias de pigmento; W, Re, Co, Nb, Pt, Pd, Ir, U, Th (armas humanas) tienen color propio.
- Decididos (2026-11-22): fuera de la burbuja sensores reducidos + abrasión; nebulosa gris y morada con degradados rojo→naranja→amarillo y la burbuja como hueco entre nubes opacas; presión continua; sí burbujas de cúmulo; múltiples según diseño; paleta de daltonismo + patrones; gases ligeros por recolección cerca de la atmósfera, elementos pesados con extractores que dependen de la habilidad del jugador, no naturales por acelerador, alienígenas o restos; se mantienen Ni/Cu/U; manchas solo al acercarse.
- Hecho (2026-11-29, sin commit): H1 (`WindOf`, `HeliosphereRadius` en `Astro`) y C1 (`Pigments`, `VeinsOfBody`, `TypicalElementsOf`) solo en el motor; vientos cotejados con resúmenes web. El juego aún no lo usa.
- Decidido (2026-11-29): umbral de veta 10, salvo Cr y Mn en 3 (con 10 no llegaban casi nunca); violeta solo Mn, sin lantánidos; vetas en el 40 % de los sólidos (Mn 3,9 %). El Ni nunca tiene veta: pendiente de decidir antes de C2, porque cambiarlo altera la minería. Abiertas además: habilidad de extractores, generación de cúmulos, paleta de la nebulosa y balance.
- C2 (dibujar las vetas): el usuario lo asignó el 2026-11-29 a la sesión «Lote 0: variantes y colores de planetas» (lote 5), que ya recibió el encargo en cola; no hacerlo desde otra sesión sin preguntar.

**Why:** el usuario quiere que el color sea pista visual de qué elemento hallar, y una zona aislada dentro de la nebulosa.
**How to apply:** al implementar, seguir las fases H1–H3 y C1–C3 del documento; antes de dar por buenas las cifras de viento, cotejarlas con una fuente. Relacionado con [[diseno-economia-armamento]].
